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
    readPosInitialized_ = false;

    // Pre-allocate work buffers only when they need to grow.
    const size_t neededRates = static_cast<size_t>(juce::jmax(1, samplesPerBlock));
    if (ratesBuffer_.size() < neededRates) ratesBuffer_.resize(neededRates);
    if (mixBuffer_.size()   < neededRates) mixBuffer_.resize(neededRates);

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
    readPos_            = 0.0;
    readPosInitialized_ = false;
    physics_.reset();
    smoothedMix_.setCurrentAndTargetValue(mixParam ? mixParam->load() * 0.01f : 1.0f);

    for (auto& dc : dcBlockers_)
        dc.reset();
}

//==============================================================================
void VinylFlickEffect::parameterChanged(const juce::String& parameterID, float newValue)
{
    if      (parameterID == "VinylFlickVelocity") velocityValue = newValue;
    else if (parameterID == "VinylFlickFriction") frictionValue = newValue;
    else if (parameterID == "VinylFlickBrake")    brakeValue    = newValue;
    else if (parameterID == "VinylFlickMix")
        smoothedMix_.setTargetValue(newValue * 0.01f);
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

    // --- Read latest param values directly from APVTS atomics each block.
    //     This guarantees we never miss a knob move regardless of when
    //     parameterChanged fires relative to processTrackBlock. ---
    const float velocity = velocityParam ? velocityParam->load() : velocityValue;
    const float friction = frictionParam ? frictionParam->load() : frictionValue;
    const float brake    = brakeParam    ? brakeParam->load()    : brakeValue;
    velocityValue = velocity;
    frictionValue = friction;
    brakeValue    = brake;

    // --- Neutral re-sync ---
    // When the knob is at 1.0 and the rate has fully settled, re-lock the
    // scratch head to the transport. Any knob movement immediately scratches
    // the audio at exactly the current play position.
    const bool isNeutral = (std::abs(velocity - 1.0f) < 0.005f
                            && brake < 0.01f
                            && std::abs(physics_.currentRate - 1.0f) < 0.005f);
    if (!readPosInitialized_ || isNeutral)
    {
        readPos_             = static_cast<double>(trackPlayPosition);
        physics_.currentRate = 1.0f;
        physics_.targetRate  = 1.0f;
        readPosInitialized_  = true;
    }

    // --- Set physics target = velocity param (direct speed control).
    //     Brake overrides to 0 (tape stop). ---
    physics_.setTargetRate((brake > 0.01f) ? 0.0f : velocity);

    // friction 0.01..1.0 maps to alpha 0.005..0.5 per sample.
    // Higher friction = faster response; lower = heavy platter inertia.
    const float alpha = juce::jlimit(0.005f, 0.5f, friction * 0.5f);

    // --- Pre-compute per-sample rate array (once for L/R phase coherence) ---
    for (int i = 0; i < numSamples; ++i)
        ratesBuffer_[(size_t)i] = physics_.getNextRate(alpha);

    // --- Pre-compute per-sample mix values outside the channel loop.
    //     This avoids double-advancing the SmoothedValue for stereo signals. ---
    for (int i = 0; i < numSamples; ++i)
        mixBuffer_[(size_t)i] = smoothedMix_.getNextValue();

    // Save readPos start for consistent multi-channel processing
    const double startReadPos = readPos_;

    for (int ch = 0; ch < numOutputChannels; ++ch)
    {
        const int    inCh  = juce::jmin(ch, numInputChannels - 1);
        const float* loopData = fullLoopBuffer.getReadPointer(inCh);
        const int    dcIdx = juce::jmin(ch, (int)dcBlockers_.size() - 1);
        auto& dc = dcBlockers_[(size_t)dcIdx];

        double chReadPos = startReadPos;

        for (int i = 0; i < numSamples; ++i)
        {
            // Read loop audio at fractional scratch position
            float wet = getInterpolatedSample(loopData, loopLengthInSamples, chReadPos);
            wet = dc.process(wet);

            // Advance scratch head at current rate
            chReadPos += static_cast<double>(ratesBuffer_[(size_t)i]);
            while (chReadPos >= static_cast<double>(loopLengthInSamples))
                chReadPos -= static_cast<double>(loopLengthInSamples);
            while (chReadPos < 0.0)
                chReadPos += static_cast<double>(loopLengthInSamples);

            // Blend: dry = prior-effect output, wet = scratch output
            const float mix = mixBuffer_[(size_t)i];
            const float dry = outputBuffer.getSample(ch, i);
            outputBuffer.setSample(ch, i, dry * (1.0f - mix) + wet * mix);
        }
    }

    // Advance global readPos using the same pre-computed rate array
    readPos_ = startReadPos;
    for (int i = 0; i < numSamples; ++i)
        readPos_ += static_cast<double>(ratesBuffer_[(size_t)i]);
    while (readPos_ >= static_cast<double>(loopLengthInSamples))
        readPos_ -= static_cast<double>(loopLengthInSamples);
    while (readPos_ < 0.0)
        readPos_ += static_cast<double>(loopLengthInSamples);
}

void VinylFlickEffect::updateTempo(double /*bpm*/, double /*sampleRate*/, int /*loopLength*/)
{
    // Not tempo-dependent
}

//==============================================================================
float VinylFlickEffect::getInterpolatedSample(const float* data, int loopLen, double pos) const
{
    const int wrapSize = juce::jmax(1, loopLen);

    // 4-point Lagrange interpolation
    int i0 = static_cast<int>(std::floor(pos)) - 1;
    double frac = pos - std::floor(pos);

    // Get 4 samples with loop wrap
    float s[4];
    for (int k = 0; k < 4; ++k)
    {
        int idx = (i0 + k) % wrapSize;
        if (idx < 0)
            idx += wrapSize;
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