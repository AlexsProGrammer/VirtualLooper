#include "BeatRepeatEffect.h"
#include <cmath>

namespace VirtualLoopStationTrackEffects
{

//==============================================================================
BeatRepeatEffect::BeatRepeatEffect(juce::AudioProcessorValueTreeState& apvts)
    : BaseEffect(apvts)
{
    updateLocalValues();
}

BeatRepeatEffect::~BeatRepeatEffect()
{
}

//==============================================================================
int BeatRepeatEffect::nextPowerOfTwo(int v)
{
    v--;
    v |= v >> 1;
    v |= v >> 2;
    v |= v >> 4;
    v |= v >> 8;
    v |= v >> 16;
    return v + 1;
}

//==============================================================================
void BeatRepeatEffect::prepareToPlay(double sampleRate, int /*samplesPerBlock*/, int numChannels)
{
    sampleRate_ = sampleRate;
    numChannels_ = numChannels;

    // Allocate ring buffer once as power-of-2 (enough for ~10 seconds)
    int desired = static_cast<int>(sampleRate_ * 10.0);
    if (desired <= 0) desired = 441000;
    ringBufferSize_ = nextPowerOfTwo(desired);
    ringBufferMask_ = ringBufferSize_ - 1;

    ringBuffer_.setSize(numChannels_, ringBufferSize_, false, true, false);
    ringBuffer_.clear();

    // Crossfade samples
    crossfadeSamples_ = std::max(1, static_cast<int>(kCrossfadeMs * 0.001 * sampleRate_));

    // Smoothed params
    smoothedGate_.reset(sampleRate_, 0.02);  // 20ms smoothing
    smoothedMix_.reset(sampleRate_, 0.02);
    if (parameterBank != nullptr)
    {
        gateValue_ = getBankParam(GateIdx);
        mixValue_  = getBankParam(MixIdx);
    }
    smoothedGate_.setCurrentAndTargetValue(gateValue_ / 100.0f);
    smoothedMix_.setCurrentAndTargetValue(mixValue_ / 100.0f);

    reset();
}

void BeatRepeatEffect::reset()
{
    writePos_ = 0;
    repeatStartWritePos_ = 0;
    phasor_ = 0.0f;
    phaseStep_ = 0.0f;
    loopStartPosInOriginal_ = 0;
    isRepeating_ = false;
    needsToSnap_ = false;
    snapReferencePos_ = -1;
    cycleCount_ = 0;
    if (ringBuffer_.getNumSamples() > 0)
        ringBuffer_.clear();
}

//==============================================================================
void BeatRepeatEffect::updateTempo(double bpm, double sampleRate, int loopLength)
{
    if (bpm <= 0.0 || sampleRate <= 0.0)
        return;

    sampleRate_ = sampleRate;
    tempoBPM_ = bpm;
    loopLengthInSamples_ = loopLength;

    calculateRepeatLength();

    // Update crossfade for new sample rate
    crossfadeSamples_ = std::max(1, static_cast<int>(kCrossfadeMs * 0.001 * sampleRate_));

    // If currently repeating, trigger re-snap
    if (currentLength_ != BeatRepeatLength::Thru && isRepeating_)
        needsToSnap_ = true;
}

//==============================================================================
void BeatRepeatEffect::parameterChanged(const juce::String& parameterID, float newValue)
{
    if (parameterID == "BeatRepeatType")
    {
        currentType_ = static_cast<BeatRepeatType>(static_cast<int>(newValue));
    }
    else if (parameterID == "BeatRepeatLength")
    {
        auto newLen = static_cast<BeatRepeatLength>(static_cast<int>(newValue));
        if (newLen != currentLength_)
        {
            // If already repeating, compute current read position from phasor
            // so the snap uses the position within the current segment, not the
            // original playhead (which has moved on).
            if (isRepeating_ && repeatLengthInSamples_ > 0 && newLen != BeatRepeatLength::Thru)
            {
                int currentReadPos = loopStartPosInOriginal_
                    + static_cast<int>(phasor_ * static_cast<float>(repeatLengthInSamples_));
                if (loopLengthInSamples_ > 0)
                    currentReadPos = currentReadPos % loopLengthInSamples_;
                snapReferencePos_ = currentReadPos;
            }

            currentLength_ = newLen;
            calculateRepeatLength();
            if (currentLength_ != BeatRepeatLength::Thru)
                needsToSnap_ = true;
            else
            {
                isRepeating_ = false;
                cycleCount_ = 0;
                snapReferencePos_ = -1;
            }
        }
    }
    else if (parameterID == "BeatRepeatGate")
    {
        gateValue_ = newValue;
        smoothedGate_.setTargetValue(newValue / 100.0f);
    }
    else if (parameterID == "BeatRepeatMix")
    {
        mixValue_ = newValue;
        smoothedMix_.setTargetValue(newValue / 100.0f);
    }
}

void BeatRepeatEffect::updateLocalValues()
{
    if (parameterBank == nullptr) return;
    currentType_ = static_cast<BeatRepeatType>(getBankParamInt(TypeIdx));
    currentLength_ = static_cast<BeatRepeatLength>(getBankParamInt(LengthIdx));
    gateValue_ = getBankParam(GateIdx);
    mixValue_ = getBankParam(MixIdx);
}

void BeatRepeatEffect::setParameterValue(int paramIndex, float value)
{
    if (parameterBank != nullptr)
        parameterBank->set(boundEffectId, static_cast<size_t>(paramIndex), value);

    switch (paramIndex)
    {
        case TypeIdx:
            parameterChanged("BeatRepeatType", value);
            break;
        case LengthIdx:
            parameterChanged("BeatRepeatLength", value);
            break;
        case GateIdx:
            parameterChanged("BeatRepeatGate", value);
            break;
        case MixIdx:
            parameterChanged("BeatRepeatMix", value);
            break;
        default:
            break;
    }
}

float BeatRepeatEffect::getParameterValue(int paramIndex) const
{
    if (parameterBank != nullptr)
        return parameterBank->get(boundEffectId, static_cast<size_t>(paramIndex));

    switch (paramIndex)
    {
        case TypeIdx:
            return static_cast<float>(currentType_);
        case LengthIdx:
            return static_cast<float>(currentLength_);
        case GateIdx:
            return gateValue_;
        case MixIdx:
            return mixValue_;
        default:
            return 0.0f;
    }
}

//==============================================================================
void BeatRepeatEffect::process(juce::AudioBuffer<float>& audio,
                               const VirtualLooper::ProcessContext& ctx)
{
    const int numSamples = audio.getNumSamples();
    const int numOutputCh = audio.getNumChannels();
    if (numSamples <= 0 || numOutputCh <= 0 || ringBufferSize_ <= 0)
        return;

    const int ringChs = ringBuffer_.getNumChannels();

    // Update internal loop length if changed
    if (ctx.loopLengthInSamples > 0 && ctx.loopLengthInSamples != loopLengthInSamples_)
    {
        loopLengthInSamples_ = ctx.loopLengthInSamples;
        calculateRepeatLength();
        if (isRepeating_)
            needsToSnap_ = true;
    }

    // Handle snap trigger — capture the most recent repeatLengthInSamples_ from
    // the causal ring buffer so BeatRepeat chains cleanly after prior effects
    // (H10/H11).
    if (needsToSnap_ && currentLength_ != BeatRepeatLength::Thru && repeatLengthInSamples_ > 0)
    {
        const int clampedLen = juce::jlimit(1, ringBufferSize_ - 1, repeatLengthInSamples_);
        repeatStartWritePos_ = (writePos_ - clampedLen) & ringBufferMask_;
        phasor_ = 0.0f;
        phaseStep_ = 1.0f / static_cast<float>(clampedLen);
        isRepeating_ = true;
        needsToSnap_ = false;
        snapReferencePos_ = -1;
        cycleCount_ = 0;
    }

    const float xfadeFrac = (repeatLengthInSamples_ > 0)
                                ? static_cast<float>(crossfadeSamples_) / static_cast<float>(repeatLengthInSamples_)
                                : 0.05f;
    const float xfade = std::min(xfadeFrac, 0.25f);

    for (int s = 0; s < numSamples; ++s)
    {
        // 1. Always write incoming audio (previous effect output) into ring buffer
        for (int ch = 0; ch < numOutputCh; ++ch)
        {
            if (ch < ringChs)
                ringBuffer_.setSample(ch, writePos_, audio.getSample(ch, s));
        }

        // 2. If repeating, blend captured segment from ring buffer with dry input
        if (isRepeating_ && currentLength_ != BeatRepeatLength::Thru && repeatLengthInSamples_ > 0)
        {
            float effectivePhasor = phasor_;
            switch (currentType_)
            {
                case Forward:
                    break;
                case Reverse:
                    effectivePhasor = 1.0f - phasor_;
                    break;
                case Mix:
                    effectivePhasor = (cycleCount_ & 1) ? (1.0f - phasor_) : phasor_;
                    break;
                case Saw:
                    effectivePhasor = (phasor_ <= 0.5f) ? (phasor_ * 2.0f) : (2.0f - phasor_ * 2.0f);
                    break;
            }

            const int clampedLen = juce::jlimit(1, ringBufferSize_ - 1, repeatLengthInSamples_);
            const int offset = juce::jlimit(0, clampedLen - 1,
                                            static_cast<int>(effectivePhasor * static_cast<float>(clampedLen)));
            const int readIdx = (repeatStartWritePos_ + offset) & ringBufferMask_;

            float window = 1.0f;
            if (xfade > 0.0f)
            {
                if (phasor_ < xfade)
                    window = phasor_ / xfade;
                else if (phasor_ > (1.0f - xfade))
                    window = (1.0f - phasor_) / xfade;
            }

            const float gate = smoothedGate_.getNextValue();
            if (phasor_ > gate)
                window = 0.0f;

            const float mix = smoothedMix_.getNextValue();
            for (int ch = 0; ch < numOutputCh; ++ch)
            {
                const float drySample = audio.getSample(ch, s);
                const float wetSample = (ch < ringChs)
                                            ? ringBuffer_.getSample(ch, readIdx) * window
                                            : drySample * window;
                audio.setSample(ch, s, drySample * (1.0f - mix) + wetSample * mix);
            }

            phasor_ += phaseStep_;
            if (phasor_ >= 1.0f)
            {
                phasor_ -= 1.0f;
                cycleCount_++;
            }
        }
        else
        {
            // Advance smoothers while Thru so changes don't lag behind
            (void)smoothedGate_.getNextValue();
            (void)smoothedMix_.getNextValue();
        }

        // 3. Advance ring buffer write position
        writePos_ = (writePos_ + 1) & ringBufferMask_;
    }
}

void BeatRepeatEffect::processTrackBlock(const juce::AudioBuffer<float>& fullLoopBuffer,
                                         juce::AudioBuffer<float>& outputBuffer,
                                         int numSamples,
                                         int trackPlayPosition,
                                         int loopLengthInSamplesFromEngine,
                                         double /*samplesPerBeatFromEngine*/,
                                         const juce::AudioPlayHead::CurrentPositionInfo& /*posInfo*/)
{
    const int numOutputCh = outputBuffer.getNumChannels();
    const int numInputCh  = fullLoopBuffer.getNumChannels();
    const int loopLen     = fullLoopBuffer.getNumSamples();

    // Update internal loop length if changed
    if (loopLengthInSamplesFromEngine != loopLengthInSamples_ && loopLengthInSamplesFromEngine > 0)
    {
        loopLengthInSamples_ = loopLengthInSamplesFromEngine;
        calculateRepeatLength();
        if (isRepeating_)
            needsToSnap_ = true;
    }

    // Sanity: if loop is invalid, pass through
    if (loopLen <= 0 || loopLengthInSamples_ <= 0)
    {
        for (int ch = 0; ch < numOutputCh; ++ch)
            outputBuffer.copyFrom(ch, 0, fullLoopBuffer,
                                  std::min(ch, numInputCh - 1), trackPlayPosition,
                                  std::min(numSamples, loopLen - trackPlayPosition));
        return;
    }

    // --- Handle snap trigger ---
    if (needsToSnap_ && currentLength_ != BeatRepeatLength::Thru && repeatLengthInSamples_ > 0)
    {
        // Use snapReferencePos_ (phasor-derived) when available, otherwise trackPlayPosition.
        // This ensures that when length changes mid-repeat, we subdivide the
        // *current* segment rather than jumping to a different one.
        int snapPos = (snapReferencePos_ >= 0) ? snapReferencePos_ : trackPlayPosition;
        snapReferencePos_ = -1;  // consumed

        // Snap: quantize to the grid
        int segmentIndex = snapPos / repeatLengthInSamples_;
        loopStartPosInOriginal_ = segmentIndex * repeatLengthInSamples_;
        if (loopStartPosInOriginal_ >= loopLengthInSamples_)
            loopStartPosInOriginal_ = 0;

        // Phasor starts at the offset within the current segment
        int offsetInSegment = snapPos - loopStartPosInOriginal_;
        if (offsetInSegment < 0) offsetInSegment = 0;
        phasor_ = (repeatLengthInSamples_ > 0)
                      ? static_cast<float>(offsetInSegment) / static_cast<float>(repeatLengthInSamples_)
                      : 0.0f;
        phaseStep_ = (repeatLengthInSamples_ > 0)
                         ? 1.0f / static_cast<float>(repeatLengthInSamples_)
                         : 0.0f;
        isRepeating_ = true;
        needsToSnap_ = false;
        cycleCount_ = 0;
    }

    // Pre-compute crossfade threshold (as fraction of phasor 0..1)
    const float xfadeFrac = (repeatLengthInSamples_ > 0)
                                ? static_cast<float>(crossfadeSamples_) / static_cast<float>(repeatLengthInSamples_)
                                : 0.05f;
    // Clamp so crossfade doesn't exceed half the segment
    const float xfade = std::min(xfadeFrac, 0.25f);

    // --- Sample-by-sample loop ---
    for (int s = 0; s < numSamples; ++s)
    {
        // Current position in the original loop buffer
        int origPos = (trackPlayPosition + s) % loopLengthInSamples_;
        if (origPos < 0) origPos += loopLengthInSamples_;

        // 1. Always write to ring buffer (history)
        for (int ch = 0; ch < numOutputCh; ++ch)
        {
            int inCh = std::min(ch, numInputCh - 1);
            float sample = (origPos < loopLen) ? fullLoopBuffer.getSample(inCh, origPos) : 0.0f;
            ringBuffer_.setSample(ch, writePos_, sample);
        }

        // 2. Read output
        if (isRepeating_ && currentLength_ != BeatRepeatLength::Thru && repeatLengthInSamples_ > 0)
        {
            // Compute effective phasor based on mode
            float effectivePhasor = phasor_;
            switch (currentType_)
            {
                case Forward:
                    // effectivePhasor = phasor_ (already)
                    break;
                case Reverse:
                    effectivePhasor = 1.0f - phasor_;
                    break;
                case Mix: // PingPong: alternate fwd/rev per cycle
                    effectivePhasor = (cycleCount_ & 1) ? (1.0f - phasor_) : phasor_;
                    break;
                case Saw: // Triangular phasor
                    effectivePhasor = (phasor_ <= 0.5f) ? (phasor_ * 2.0f) : (2.0f - phasor_ * 2.0f);
                    break;
            }

            // Compute read position in original loop buffer
            int readPos = loopStartPosInOriginal_ + static_cast<int>(effectivePhasor * static_cast<float>(repeatLengthInSamples_));
            // Wrap within loop bounds
            readPos = readPos % loopLengthInSamples_;
            if (readPos < 0) readPos += loopLengthInSamples_;

            // Read wet sample from original loop buffer
            float wetSample[8] = {}; // max 8 channels
            for (int ch = 0; ch < numOutputCh; ++ch)
            {
                int inCh = std::min(ch, numInputCh - 1);
                wetSample[ch] = (readPos < loopLen) ? fullLoopBuffer.getSample(inCh, readPos) : 0.0f;
            }

            // Crossfade window (trapezoidal: fade-in at start, fade-out at end)
            float window = 1.0f;
            if (xfade > 0.0f)
            {
                if (phasor_ < xfade)
                    window = phasor_ / xfade;
                else if (phasor_ > (1.0f - xfade))
                    window = (1.0f - phasor_) / xfade;
            }

            // Gate: silence when phasor > gateLength
            float gate = smoothedGate_.getNextValue();
            if (phasor_ > gate)
                window = 0.0f;

            // Apply window
            for (int ch = 0; ch < numOutputCh; ++ch)
                wetSample[ch] *= window;

            // Mix wet/dry
            float mix = smoothedMix_.getNextValue();
            for (int ch = 0; ch < numOutputCh; ++ch)
            {
                int inCh = std::min(ch, numInputCh - 1);
                float drySample = (origPos < loopLen) ? fullLoopBuffer.getSample(inCh, origPos) : 0.0f;
                outputBuffer.setSample(ch, s, drySample * (1.0f - mix) + wetSample[ch] * mix);
            }

            // Advance phasor
            phasor_ += phaseStep_;
            if (phasor_ >= 1.0f)
            {
                phasor_ -= 1.0f;
                cycleCount_++;
            }
        }
        else
        {
            // Thru: pass through original audio
            for (int ch = 0; ch < numOutputCh; ++ch)
            {
                int inCh = std::min(ch, numInputCh - 1);
                float sample = (origPos < loopLen) ? fullLoopBuffer.getSample(inCh, origPos) : 0.0f;
                outputBuffer.setSample(ch, s, sample);
            }
        }

        // 3. Advance ring buffer write position (bitmask wrap)
        writePos_ = (writePos_ + 1) & ringBufferMask_;
    }
}

// Placeholder — track effects use processTrackBlock
void BeatRepeatEffect::processBlock(juce::AudioBuffer<float>& /*buffer*/)
{
}

//==============================================================================
void BeatRepeatEffect::calculateRepeatLength()
{
    if (loopLengthInSamples_ <= 0)
    {
        repeatLengthInSamples_ = 0;
        return;
    }

    double fraction = 0.0;
    switch (currentLength_)
    {
        case BeatRepeatLength::Thru:         fraction = 0.0;     break;
        case BeatRepeatLength::Half:         fraction = 0.5;     break;
        case BeatRepeatLength::Quarter:      fraction = 0.25;    break;
        case BeatRepeatLength::Eighth:       fraction = 0.125;   break;
        case BeatRepeatLength::Sixteenth:    fraction = 0.0625;  break;
        case BeatRepeatLength::ThirtySecond: fraction = 0.03125; break;
        case BeatRepeatLength::SixtyFourth:  fraction = 0.015625; break;
        case BeatRepeatLength::OneTwentyEighth: fraction = 0.0078125; break;
        case BeatRepeatLength::TwoFiftySixth: fraction = 0.00390625; break;
        default:                             fraction = 0.0;     break;
    }

    repeatLengthInSamples_ = juce::roundToInt(static_cast<double>(loopLengthInSamples_) * fraction);

    // Minimum 1 sample when active
    if (currentLength_ != BeatRepeatLength::Thru && repeatLengthInSamples_ <= 0)
        repeatLengthInSamples_ = 1;

    // Clamp to loop length
    if (repeatLengthInSamples_ > loopLengthInSamples_)
        repeatLengthInSamples_ = loopLengthInSamples_;

    // Update phase step
    phaseStep_ = (repeatLengthInSamples_ > 0)
                     ? 1.0f / static_cast<float>(repeatLengthInSamples_)
                     : 0.0f;
}

void BeatRepeatEffect::onEffectEnabled()
{
    needsToSnap_ = true;
    isRepeating_ = false;
    cycleCount_ = 0;
}

} // namespace VirtualLoopStationTrackEffects