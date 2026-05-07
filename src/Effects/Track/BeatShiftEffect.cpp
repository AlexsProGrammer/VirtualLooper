#include "BeatShiftEffect.h"
#include <cmath>

namespace VirtualLoopStationTrackEffects {

BeatShiftEffect::BeatShiftEffect(juce::AudioProcessorValueTreeState& apvts)
    : BaseEffect(apvts)
{
    typeParam = processorState.getRawParameterValue("BeatShiftType");
    shiftParam = processorState.getRawParameterValue("BeatShiftAmount");
    mixParam = processorState.getRawParameterValue("BeatShiftMix");

    // Initialize local values from APVTS
    if (typeParam) typeValue = *typeParam;
    if (shiftParam) currentShiftIndex = juce::jlimit(0, (int)NumShiftAmounts - 1,
                                                      static_cast<int>(*shiftParam + 0.5f));

    // Register parameter listeners
    processorState.addParameterListener("BeatShiftType", this);
    processorState.addParameterListener("BeatShiftAmount", this);
    processorState.addParameterListener("BeatShiftMix", this);
}

BeatShiftEffect::~BeatShiftEffect()
{
    processorState.removeParameterListener("BeatShiftType", this);
    processorState.removeParameterListener("BeatShiftAmount", this);
    processorState.removeParameterListener("BeatShiftMix", this);
}

void BeatShiftEffect::prepareToPlay(double sampleRateIn, int /*samplesPerBlock*/, int numChannelsIn)
{
    sampleRate_ = sampleRateIn;
    numChannels_ = numChannelsIn;

    crossfadeSamples_ = std::max(1, static_cast<int>(kCrossfadeMs * 0.001 * sampleRate_));

    smoothedMix_.reset(sampleRate_, 0.02); // 20ms smoothing
    float mixVal = mixParam ? mixParam->load() : 100.0f;
    smoothedMix_.setCurrentAndTargetValue(mixVal * 0.01f);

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
        smoothedMix_.setTargetValue(newValue * 0.01f);
    }
}

void BeatShiftEffect::setParameterValue(int paramIndex, float normalizedValue)
{
    switch (paramIndex)
    {
        case TypeIdx:
            parameterChanged("BeatShiftType", normalizedValue);
            break;
        case ShiftIdx:
            parameterChanged("BeatShiftAmount", normalizedValue);
            break;
        case MixIdx:
            parameterChanged("BeatShiftMix", normalizedValue);
            break;
        default:
            break;
    }
}

float BeatShiftEffect::getParameterValue(int paramIndex) const
{
    switch (paramIndex)
    {
        case TypeIdx:
            return typeValue;
        case ShiftIdx:
            return static_cast<float>(currentShiftIndex);
        case MixIdx:
            return mixParam ? mixParam->load() : 100.0f;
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

//==============================================================================
void BeatShiftEffect::processTrackBlock(
    const juce::AudioBuffer<float>& fullLoopBuffer,
    juce::AudioBuffer<float>& outputBuffer,
    int numSamples,
    int trackPlayPosition,
    int loopLengthInSamples,
    double /*samplesPerBeat*/,
    const juce::AudioPlayHead::CurrentPositionInfo& /*posInfo*/)
{
    if (loopLengthInSamples <= 0 || numSamples <= 0)
        return;

    const int numOutputChannels = outputBuffer.getNumChannels();
    const int numInputChannels = fullLoopBuffer.getNumChannels();
    const int inputNumSamples = fullLoopBuffer.getNumSamples();

    if (numInputChannels <= 0 || inputNumSamples <= 0)
        return;

    // Calculate current shift in samples
    currentShiftInSamples_ = calculateShiftSamples(currentShiftIndex, loopLengthInSamples);

    // Direction sign: Future = +offset, Past = -offset
    const bool isFuture = (typeValue < 0.5f);
    const int directedShift = isFuture ? currentShiftInSamples_ : -currentShiftInSamples_;

    // Previous shift with the CURRENT direction (for crossfade source)
    const int directedPrevShift = isFuture ? previousShiftInSamples_ : -previousShiftInSamples_;

    for (int sample = 0; sample < numSamples; ++sample)
    {
        const int basePos = trackPlayPosition + sample;

        // Calculate dry position (no shift)
        const int dryPos = wrapPosition(basePos, loopLengthInSamples);

        // Calculate shifted position
        int shiftedPos = wrapPosition(basePos + directedShift, loopLengthInSamples);

        // Bounds-check against actual buffer size
        const int safeDryPos = juce::jlimit(0, inputNumSamples - 1, dryPos);
        int safeShiftedPos = juce::jlimit(0, inputNumSamples - 1, shiftedPos);

        // Handle crossfade between old and new shift positions
        if (isCrossfading_ && crossfadeCounter_ < crossfadeSamples_)
        {
            // Old position (from previous shift)
            int oldPos = wrapPosition(basePos + directedPrevShift, loopLengthInSamples);
            int safeOldPos = juce::jlimit(0, inputNumSamples - 1, oldPos);

            float fadeIn = static_cast<float>(crossfadeCounter_) / static_cast<float>(crossfadeSamples_);
            float fadeOut = 1.0f - fadeIn;

            for (int ch = 0; ch < numOutputChannels; ++ch)
            {
                int inCh = juce::jmin(ch, numInputChannels - 1);
                float oldSample = fullLoopBuffer.getSample(inCh, safeOldPos);
                float newSample = fullLoopBuffer.getSample(inCh, safeShiftedPos);
                float crossfaded = oldSample * fadeOut + newSample * fadeIn;

                // Mix: blend dry and shifted
                float mix = smoothedMix_.getNextValue();
                float drySample = fullLoopBuffer.getSample(inCh, safeDryPos);
                outputBuffer.setSample(ch, sample, drySample * (1.0f - mix) + crossfaded * mix);
            }

            crossfadeCounter_++;
            if (crossfadeCounter_ >= crossfadeSamples_)
            {
                isCrossfading_ = false;
                previousShiftInSamples_ = currentShiftInSamples_;
            }
        }
        else
        {
            float mix = smoothedMix_.getNextValue();

            for (int ch = 0; ch < numOutputChannels; ++ch)
            {
                int inCh = juce::jmin(ch, numInputChannels - 1);
                float drySample = fullLoopBuffer.getSample(inCh, safeDryPos);
                float wetSample = fullLoopBuffer.getSample(inCh, safeShiftedPos);
                outputBuffer.setSample(ch, sample, drySample * (1.0f - mix) + wetSample * mix);
            }
        }
    }
}

void BeatShiftEffect::updateTempo(double /*bpm*/, double /*sampleRate*/, int /*loopLength*/)
{
    // Not needed — shift is calculated as fraction of loopLengthInSamples
    // which is passed directly to processTrackBlock
}

} // namespace VirtualLoopStationTrackEffects