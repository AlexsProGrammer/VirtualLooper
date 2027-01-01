#include "BeatShiftEffect.h"
#include <cmath>

namespace VirtualLoopStationTrackEffects {

BeatShiftEffect::BeatShiftEffect(juce::AudioProcessorValueTreeState& apvts)
    : BaseEffect(apvts)
{
}

BeatShiftEffect::~BeatShiftEffect()
{
}

int BeatShiftEffect::nextPowerOfTwo(int v)
{
    if (v <= 1) return 1;
    v--;
    v |= v >> 1;
    v |= v >> 2;
    v |= v >> 4;
    v |= v >> 8;
    v |= v >> 16;
    return v + 1;
}

void BeatShiftEffect::prepareToPlay(double sampleRateIn, int /*samplesPerBlock*/, int numChannelsIn)
{
    sampleRate_ = sampleRateIn > 0.0 ? sampleRateIn : 44100.0;
    numChannels_ = juce::jmax(1, numChannelsIn);

    crossfadeSamples_ = std::max(1, static_cast<int>(kCrossfadeMs * 0.001 * sampleRate_));

    // Allocate ring buffer for "Past" mode sized for slowest tempo (40 BPM,
    // up to 4 beats = 6.0 s).
    const int desiredSamples = static_cast<int>(sampleRate_ * 6.0);
    const int newSize = nextPowerOfTwo(juce::jmax(1024, desiredSamples));
    if (ringBuffer_.getNumSamples() != newSize || ringBuffer_.getNumChannels() != numChannels_)
        ringBuffer_.setSize(numChannels_, newSize, false, true, false);
    ringBuffer_.clear();
    ringBufferSize_ = newSize;
    ringBufferMask_ = ringBufferSize_ - 1;
    writePos_ = 0;

    smoothedMix_.reset(sampleRate_, 0.02); // 20ms smoothing
    if (parameterBank != nullptr)
        mixValue = getBankParam(MixIdx);
    smoothedMix_.setCurrentAndTargetValue(mixValue * 0.01f);

    reset();
}

void BeatShiftEffect::processBlock(juce::AudioBuffer<float>& /*buffer*/)
{
    // Track effect — all processing happens in processTrackBlock
}

void BeatShiftEffect::reset()
{
    currentShiftInSamples_ = 0;
    previousShiftInSamples_ = 0;
    isCrossfading_ = false;
    crossfadeCounter_ = 0;
    writePos_ = 0;
    if (ringBuffer_.getNumSamples() > 0)
        ringBuffer_.clear();
}

void BeatShiftEffect::parameterChanged(const juce::String& parameterID, float newValue)
{
    if (parameterID == "BeatShiftType")
    {
        float oldType = typeValue;
        typeValue = newValue;

        // Trigger crossfade if direction changed while shift is active
        if (static_cast<int>(oldType + 0.5f) != static_cast<int>(newValue + 0.5f)
            && currentShiftIndex != Thru)
        {
            previousShiftInSamples_ = currentShiftInSamples_;
            isCrossfading_ = true;
            crossfadeCounter_ = 0;
        }
    }
    else if (parameterID == "BeatShiftAmount")
    {
        int newIdx = juce::jlimit(0, (int)NumShiftAmounts - 1,
                                  static_cast<int>(newValue + 0.5f));
        if (newIdx != currentShiftIndex)
        {
            previousShiftInSamples_ = currentShiftInSamples_;
            currentShiftIndex = newIdx;
            isCrossfading_ = true;
            crossfadeCounter_ = 0;
        }
    }
    else if (parameterID == "BeatShiftMix")
    {
        mixValue = newValue;
        smoothedMix_.setTargetValue(newValue * 0.01f);
    }
}

void BeatShiftEffect::setParameterValue(int paramIndex, float value)
{
    if (parameterBank != nullptr)
        parameterBank->set(boundEffectId, static_cast<size_t>(paramIndex), value);

    switch (paramIndex)
    {
        case TypeIdx:
            parameterChanged("BeatShiftType", value);
            break;
        case ShiftIdx:
            parameterChanged("BeatShiftAmount", value);
            break;
        case MixIdx:
            parameterChanged("BeatShiftMix", value);
            break;
        default:
            break;
    }
}

float BeatShiftEffect::getParameterValue(int paramIndex) const
{
    if (parameterBank != nullptr)
        return parameterBank->get(boundEffectId, static_cast<size_t>(paramIndex));

    switch (paramIndex)
    {
        case TypeIdx:
            return typeValue;
        case ShiftIdx:
            return static_cast<float>(currentShiftIndex);
        case MixIdx:
            return mixValue;
        default:
            return 0.0f;
    }
}

void BeatShiftEffect::onEffectEnabled()
{
    // Reset crossfade state on activation so first block is clean
    isCrossfading_ = false;
    crossfadeCounter_ = 0;
    previousShiftInSamples_ = 0;
}

int BeatShiftEffect::calculateShiftSamples(int shiftIndex, int loopLengthInSamples) const
{
    if (shiftIndex <= 0 || shiftIndex >= NumShiftAmounts || loopLengthInSamples <= 0)
        return 0;

    double fraction = kDivisionFractions[static_cast<size_t>(shiftIndex)];
    int shift = static_cast<int>(fraction * loopLengthInSamples + 0.5);
    return juce::jlimit(0, loopLengthInSamples - 1, shift);
}

int BeatShiftEffect::wrapPosition(int pos, int loopLength)
{
    pos %= loopLength;
    if (pos < 0) pos += loopLength;
    return pos;
}

void BeatShiftEffect::process(juce::AudioBuffer<float>& audio,
                              const VirtualLooper::ProcessContext& ctx)
{
    const int numSamples = audio.getNumSamples();
    const int numOutputChannels = audio.getNumChannels();
    if (numSamples <= 0 || numOutputChannels <= 0)
        return;

    const int loopLen = ctx.loopLengthInSamples > 0
                            ? ctx.loopLengthInSamples
                            : (ctx.samplesPerBeat > 0.0
                                   ? static_cast<int>(ctx.samplesPerBeat * 4.0)
                                   : static_cast<int>(sampleRate_ * 2.0));

    currentShiftInSamples_ = calculateShiftSamples(currentShiftIndex, loopLen);
    const bool isFuture = (typeValue < 0.5f);
    const bool hasRing = (ringBufferSize_ > 0 && ringBuffer_.getNumChannels() > 0);
    const bool hasPreRendered = (ctx.preRenderedLoop != nullptr
                                 && ctx.preRenderedLoop->getNumSamples() > 0
                                 && ctx.preRenderedLoop->getNumChannels() > 0
                                 && ctx.loopLengthInSamples > 0);

    for (int sample = 0; sample < numSamples; ++sample)
    {
        const float mix = smoothedMix_.getNextValue();

        // Always record incoming audio into history ring buffer so "Past" mode
        // chains cleanly after any preceding effect without fullLoopBuffer.
        if (hasRing)
        {
            const int ringChs = ringBuffer_.getNumChannels();
            for (int ch = 0; ch < numOutputChannels; ++ch)
            {
                if (ch < ringChs)
                    ringBuffer_.setSample(ch, writePos_, audio.getSample(ch, sample));
            }
        }

        // Thru / neutral: leave incoming audio untouched.
        if (currentShiftIndex == Thru && !isCrossfading_)
        {
            if (hasRing)
                writePos_ = (writePos_ + 1) & ringBufferMask_;
            continue;
        }

        const bool xfadeActive = (isCrossfading_ && crossfadeCounter_ < crossfadeSamples_);
        const float fadeIn = xfadeActive
                                 ? static_cast<float>(crossfadeCounter_) / static_cast<float>(crossfadeSamples_)
                                 : 1.0f;
        const float fadeOut = 1.0f - fadeIn;

        for (int ch = 0; ch < numOutputChannels; ++ch)
        {
            const float drySample = audio.getSample(ch, sample);
            float wetSample = drySample;

            if (isFuture && hasPreRendered)
            {
                // Documented exception (H10/H11): Future mode reads ahead
                // from the pre-rendered loop view (must run first in chain).
                const int preCh = juce::jmin(ch, ctx.preRenderedLoop->getNumChannels() - 1);
                const int preLen = ctx.preRenderedLoop->getNumSamples();
                const int shiftedPos = juce::jlimit(
                    0, preLen - 1,
                    wrapPosition(ctx.loopPosition + sample + currentShiftInSamples_,
                                 ctx.loopLengthInSamples));
                const float newSample = ctx.preRenderedLoop->getSample(preCh, shiftedPos);

                if (xfadeActive)
                {
                    const int oldPos = juce::jlimit(
                        0, preLen - 1,
                        wrapPosition(ctx.loopPosition + sample + previousShiftInSamples_,
                                     ctx.loopLengthInSamples));
                    const float oldSample = ctx.preRenderedLoop->getSample(preCh, oldPos);
                    wetSample = oldSample * fadeOut + newSample * fadeIn;
                }
                else
                {
                    wetSample = newSample;
                }
            }
            else if (!isFuture && hasRing)
            {
                // Past mode: read strictly from causal ring buffer.
                const int ringCh = juce::jmin(ch, ringBuffer_.getNumChannels() - 1);
                const int clampedShift = juce::jlimit(0, ringBufferSize_ - 1, currentShiftInSamples_);
                const int readIdx = (writePos_ - clampedShift) & ringBufferMask_;
                const float newSample = ringBuffer_.getSample(ringCh, readIdx);

                if (xfadeActive)
                {
                    const int clampedPrev = juce::jlimit(0, ringBufferSize_ - 1, previousShiftInSamples_);
                    const int oldIdx = (writePos_ - clampedPrev) & ringBufferMask_;
                    const float oldSample = ringBuffer_.getSample(ringCh, oldIdx);
                    wetSample = oldSample * fadeOut + newSample * fadeIn;
                }
                else
                {
                    wetSample = newSample;
                }
            }

            audio.setSample(ch, sample, drySample * (1.0f - mix) + wetSample * mix);
        }

        if (xfadeActive)
        {
            crossfadeCounter_++;
            if (crossfadeCounter_ >= crossfadeSamples_)
            {
                isCrossfading_ = false;
                previousShiftInSamples_ = currentShiftInSamples_;
            }
        }

        if (hasRing)
            writePos_ = (writePos_ + 1) & ringBufferMask_;
    }
}

//==============================================================================
void BeatShiftEffect::processTrackBlock(
    const juce::AudioBuffer<float>& fullLoopBuffer,
    juce::AudioBuffer<float>& outputBuffer,
    int numSamples,
    int trackPlayPosition,
    int loopLengthInSamples,
    double samplesPerBeat,
    const juce::AudioPlayHead::CurrentPositionInfo& /*posInfo*/)
{
    if (loopLengthInSamples <= 0 || numSamples <= 0)
        return;

    VirtualLooper::ProcessContext ctx;
    ctx.sampleRate = sampleRate_;
    ctx.samplesPerBeat = samplesPerBeat;
    ctx.loopLengthInSamples = loopLengthInSamples;
    ctx.loopPosition = trackPlayPosition;
    ctx.preRenderedLoop = &fullLoopBuffer;
    process(outputBuffer, ctx);
}

void BeatShiftEffect::updateTempo(double /*bpm*/, double /*sampleRate*/, int /*loopLength*/)
{
    // Not needed — shift is calculated as fraction of loopLengthInSamples
    // which is passed directly to processTrackBlock
}

} // namespace VirtualLoopStationTrackEffects