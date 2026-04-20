#include "VinylFlickEffect.h"
#include <cmath>
#include <numeric>

namespace VirtualLoopStationTrackEffects {

//==============================================================================
VinylFlickEffect::VinylFlickEffect(juce::AudioProcessorValueTreeState& apvts)
    : BaseEffect(apvts)
{
    velocityParam = processorState.getRawParameterValue("VinylFlickVelocity");
    frictionParam = processorState.getRawParameterValue("VinylFlickFriction");
    brakeParam    = processorState.getRawParameterValue("VinylFlickBrake");
    mixParam      = processorState.getRawParameterValue("VinylFlickMix");

    if (velocityParam) velocityValue = velocityParam->load();
    if (frictionParam) frictionValue = frictionParam->load();
    if (brakeParam)    brakeValue    = brakeParam->load();

    processorState.addParameterListener("VinylFlickVelocity", this);
    processorState.addParameterListener("VinylFlickFriction", this);
    processorState.addParameterListener("VinylFlickBrake",    this);
    processorState.addParameterListener("VinylFlickMix",      this);
}

VinylFlickEffect::~VinylFlickEffect()
{
    processorState.removeParameterListener("VinylFlickVelocity", this);
    processorState.removeParameterListener("VinylFlickFriction", this);
    processorState.removeParameterListener("VinylFlickBrake",    this);
    processorState.removeParameterListener("VinylFlickMix",      this);
}

//==============================================================================
void VinylFlickEffect::prepareToPlay(double sampleRate, int samplesPerBlock, int numChannels)
{
    sampleRate_ = sampleRate;
    numChannels_ = numChannels;

    // Ring buffer: ~4 seconds, power-of-2 for fast wrapping
    int desiredSize = static_cast<int>(sampleRate * 4.0);
    int newSize = nextPowerOfTwo(desiredSize);

    // Only (re)allocate the ring buffer if size / channel count actually
    // changed. prepareToPlay may be invoked by the audio device on each
    // start; avoiding the setSize() call here keeps the audio thread free
    // of heap work and large memset's during routine starts.
    if (ringBuffer_.getNumSamples() != newSize
        || ringBuffer_.getNumChannels() != numChannels)
    {
        ringBuffer_.setSize(numChannels, newSize, false, true, true);
    }
    ringBuffer_.clear();
    ringBufferSize_ = newSize;
    ringBufferMask_ = ringBufferSize_ - 1;
    writePos_ = 0;
    readPos_ = 0.0;

    // Pre-allocate rate buffer only when it needs to grow.
    const size_t neededRates = static_cast<size_t>(samplesPerBlock);
    if (ratesBuffer_.size() < neededRates)
        ratesBuffer_.resize(neededRates);

    // Physics
    physics_.reset();

    // Smoothed mix (20ms ramp)
    smoothedMix_.reset(sampleRate, 0.02);
    float mixVal = mixParam ? mixParam->load() : 100.0f;
    smoothedMix_.setCurrentAndTargetValue(mixVal * 0.01f);

    // DC blockers — one per channel (only grow, never shrink, to avoid
    // reallocation on the audio thread).
    if (dcBlockers_.size() < static_cast<size_t>(numChannels))
        dcBlockers_.resize(static_cast<size_t>(numChannels));
    for (auto& dc : dcBlockers_)
    {
        dc.prepare(sampleRate);
        dc.reset();
    }
}

void VinylFlickEffect::processBlock(juce::AudioBuffer<float>& /*buffer*/)
{
    // Track effect — all processing in processTrackBlock
}

void VinylFlickEffect::reset()
{
    ringBuffer_.clear();
    writePos_ = 0;
    readPos_ = 0.0;
    physics_.reset();
    smoothedMix_.setCurrentAndTargetValue(1.0f);

    for (auto& dc : dcBlockers_)
        dc.reset();
}

//==============================================================================
void VinylFlickEffect::parameterChanged(const juce::String& parameterID, float newValue)
{
    if (parameterID == "VinylFlickVelocity")
    {
        velocityValue = newValue;
        physics_.applyFlick(newValue);
    }
    else if (parameterID == "VinylFlickFriction")
    {
        frictionValue = newValue;
    }
    else if (parameterID == "VinylFlickBrake")
    {
        brakeValue = newValue;
    }
    else if (parameterID == "VinylFlickMix")
    {
        smoothedMix_.setTargetValue(newValue * 0.01f);
    }
}

void VinylFlickEffect::setParameterValue(int paramIndex, float normalizedValue)
{
    switch (paramIndex)
    {
        case VelocityIdx: parameterChanged("VinylFlickVelocity", normalizedValue); break;
        case FrictionIdx: parameterChanged("VinylFlickFriction", normalizedValue); break;
        case BrakeIdx:    parameterChanged("VinylFlickBrake",    normalizedValue); break;
        case MixIdx:      parameterChanged("VinylFlickMix",      normalizedValue); break;
        default: break;
    }
}

float VinylFlickEffect::getParameterValue(int paramIndex) const
{
    switch (paramIndex)
    {
        case VelocityIdx: return velocityValue;
        case FrictionIdx: return frictionValue;
        case BrakeIdx:    return brakeValue;
        case MixIdx:      return mixParam ? mixParam->load() : 100.0f;
        default: return 0.0f;
    }
}

//==============================================================================
void VinylFlickEffect::processTrackBlock(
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
    const int numInputChannels  = fullLoopBuffer.getNumChannels();
    const int inputNumSamples   = fullLoopBuffer.getNumSamples();

    if (numInputChannels <= 0 || inputNumSamples <= 0)
        return;

    // Ensure rate buffer is large enough. In practice prepareToPlay() sized
    // it to the host block size, so this branch should be cold. If it ever
    // fires we clamp to the pre-allocated capacity rather than allocating
    // on the audio thread.
    const int maxRates = static_cast<int>(ratesBuffer_.size());
    if (maxRates < numSamples)
    {
        // Process only what we can safely handle without reallocating.
        numSamples = maxRates;
        if (numSamples <= 0)
            return;
    }

    // Load current parameter values
    float friction = frictionValue;
    float brake    = brakeValue;

    // Pre-compute per-sample rates (once for all channels — L/R phase coherent)
    for (int i = 0; i < numSamples; ++i)
        ratesBuffer_[static_cast<size_t>(i)] = physics_.getNextRate(friction, brake);

    // Save readPos start for consistent multi-channel processing
    double startReadPos = readPos_;
    int startWritePos = writePos_;

    for (int ch = 0; ch < numOutputChannels; ++ch)
    {
        int inCh = juce::jmin(ch, numInputChannels - 1);
        const float* loopData = fullLoopBuffer.getReadPointer(inCh);

        float* rbData = ringBuffer_.getWritePointer(ch);
        const float* rbReadData = ringBuffer_.getReadPointer(ch);

        // Reset to start positions for this channel (all channels see same state)
        double chReadPos = startReadPos;
        int chWritePos = startWritePos;

        auto& dc = dcBlockers_[static_cast<size_t>(juce::jmin(ch, static_cast<int>(dcBlockers_.size()) - 1))];

        for (int i = 0; i < numSamples; ++i)
        {
            // A. Always-on recording: write loop sample into ring buffer
            int loopIdx = (trackPlayPosition + i) % loopLengthInSamples;
            if (loopIdx < 0) loopIdx += loopLengthInSamples;
            loopIdx = juce::jmin(loopIdx, inputNumSamples - 1);

            rbData[chWritePos & ringBufferMask_] = loopData[loopIdx];
            chWritePos++;

            // B. Read from ring buffer at fractional readPos (Lagrange interpolation)
            float wetSample = getInterpolatedSample(rbReadData, ringBufferSize_, ringBufferMask_, chReadPos);

            // C. DC blocker on wet signal (prevents DC at rate=0)
            wetSample = dc.process(wetSample);

            // D. Advance read head by current rate
            float rate = ratesBuffer_[static_cast<size_t>(i)];
            chReadPos += static_cast<double>(rate);

            // Wrap read position into ring buffer range
            while (chReadPos >= ringBufferSize_) chReadPos -= ringBufferSize_;
            while (chReadPos < 0.0) chReadPos += ringBufferSize_;

            // E. Mix dry/wet
            float mix = smoothedMix_.getNextValue();
            float drySample = loopData[loopIdx];

            outputBuffer.setSample(ch, i, drySample * (1.0f - mix) + wetSample * mix);
        }
    }

    // Update global state from first channel pass
    readPos_ = startReadPos;
    for (int i = 0; i < numSamples; ++i)
    {
        readPos_ += static_cast<double>(ratesBuffer_[static_cast<size_t>(i)]);
    }
    while (readPos_ >= ringBufferSize_) readPos_ -= ringBufferSize_;
    while (readPos_ < 0.0) readPos_ += ringBufferSize_;

    writePos_ = startWritePos + numSamples;
}

void VinylFlickEffect::updateTempo(double /*bpm*/, double /*sampleRate*/, int /*loopLength*/)
{
    // Not tempo-dependent
}

//==============================================================================
float VinylFlickEffect::getInterpolatedSample(const float* data, int bufSize,
                                               int bufMask, double pos) const
{
    // 4-point Lagrange interpolation
    int i0 = static_cast<int>(std::floor(pos)) - 1;
    double frac = pos - std::floor(pos);

    // Get 4 samples with ring buffer wrapping
    float s[4];
    for (int k = 0; k < 4; ++k)
    {
        int idx = (i0 + k) & bufMask;
        s[k] = data[idx];
    }

    // Lagrange basis polynomials for points at x = -1, 0, 1, 2
    // evaluated at x = frac
    double f = frac;
    double fm1 = f - 1.0;
    double fm2 = f - 2.0;
    double fp1 = f + 1.0;

    float result = static_cast<float>(
        s[0] * (-f * fm1 * fm2 / 6.0) +
        s[1] * (fp1 * fm1 * fm2 / 2.0) +
        s[2] * (-fp1 * f * fm2 / 2.0) +
        s[3] * (fp1 * f * fm1 / 6.0)
    );

    return result;
}

int VinylFlickEffect::nextPowerOfTwo(int v)
{
    v--;
    v |= v >> 1;
    v |= v >> 2;
    v |= v >> 4;
    v |= v >> 8;
    v |= v >> 16;
    v++;
    return v;
}

} // namespace VirtualLoopStationTrackEffects