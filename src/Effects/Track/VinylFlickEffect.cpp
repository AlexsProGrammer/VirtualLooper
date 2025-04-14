#include "VinylFlickEffect.h"

VinylFlickEffect::VinylFlickEffect(juce::AudioProcessorValueTreeState& apvts)
    : BaseEffect(apvts) // Call base class constructor
{
    // Get the initial value from the APVTS
    auto* param = processorState.getRawParameterValue(flickAmountParamID);
    if (param != nullptr)
    {
        flickAmount.store(param->load()); // Store initial value atomically
    }
    else
    {
         // Handle error: Parameter not found - set default?
         flickAmount.store(0.5f); // Default from JSON if not found
         DBG("WARNING: VinylFlickEffect - Parameter '" + flickAmountParamID + "' not found in APVTS. Using default.");
    }


    // Register as a listener for the specific parameter
    processorState.addParameterListener(flickAmountParamID, this);

    // Initial smoothing rate setup (will be reset in prepareToPlay)
    smoothedRate.setCurrentAndTargetValue(1.0f);
}

VinylFlickEffect::~VinylFlickEffect()
{
    // Unregister listener
    processorState.removeParameterListener(flickAmountParamID, this);
}

void VinylFlickEffect::prepareToPlay(double sampleRate, int samplesPerBlock, int numChannels)
{
    // Store current format
    currentSampleRate = sampleRate;
    currentNumChannels = numChannels;

    // Resize internal buffer
    internalBuffer.setSize(numChannels, samplesPerBlock);
    internalBuffer.clear();

    // Reset and configure SmoothedValue
    smoothedRate.reset(sampleRate, RATE_SMOOTHING_TIME_SECS);
    smoothedRate.setCurrentAndTargetValue(1.0f); // Start at normal speed

    // Create initial (empty) MemoryAudioSource and ResamplingAudioSource
    // We create new ones in processBlock as MemoryAudioSource holds pointer to data
    memorySource = nullptr; // Ensure it's cleared
    resampler = std::make_unique<juce::ResamplingAudioSource>(nullptr, false, numChannels); // Takes ownership later
    resampler->prepareToPlay(samplesPerBlock, sampleRate);

    // Calculate flick duration in samples
    flickHalfDurationSamples = static_cast<int>(std::ceil((FLICK_DURATION_MS / 2.0) * sampleRate / 1000.0));

    // Reset state machine
    currentState = FlickState::Idle;
    samplesInCurrentState = 0;

    reset(); // Ensure clean state
}

void VinylFlickEffect::reset()
{
    internalBuffer.clear();
    smoothedRate.setCurrentAndTargetValue(1.0f);
    currentState = FlickState::Idle;
    samplesInCurrentState = 0;

    // Resampler might hold internal state, resetting it is safer
    if (resampler) {
        resampler->reset();
    }
}

void VinylFlickEffect::parameterChanged(const juce::String& parameterID, float newValue)
{
    if (parameterID == flickAmountParamID)
    {
        flickAmount.store(newValue); // Update atomic value
    }
}

void VinylFlickEffect::processBlock(juce::AudioBuffer<float>& buffer)
{
    const int numSamples = buffer.getNumSamples();
    const int numChans = buffer.getNumChannels();

    // Ensure our internal buffer and components match channel count
    // This handles cases where channel count might change dynamically (less common)
    if (numChans != currentNumChannels || numSamples > internalBuffer.getNumSamples()) {
        prepareToPlay(currentSampleRate, numSamples, numChans);
    }

    // Load the current flick amount atomically
    const float currentFlickAmount = flickAmount.load();

    // --- State Machine Logic ---
    float targetSlowRate = 1.0f - (currentFlickAmount * FLICK_DEPTH_MULTIPLIER);
    targetSlowRate = juce::jmax(0.01f, targetSlowRate); // Prevent zero or negative rate

    switch (currentState)
    {
        case FlickState::Idle:
            if (currentFlickAmount >= MIN_FLICK_AMOUNT_THRESHOLD)
            {
                // Start the flick: transition to slowing down
                smoothedRate.setTargetValue(targetSlowRate);
                currentState = FlickState::SlowingDown;
                samplesInCurrentState = 0;
                // DBG("VinylFlick: -> SlowingDown (Target: " << targetSlowRate << ")");
            }
            else
            {
                // Ensure we stay (or return smoothly) to normal speed if flick amount is low
                smoothedRate.setTargetValue(1.0f);
            }
            break;

        case FlickState::SlowingDown:
            if (samplesInCurrentState >= flickHalfDurationSamples)
            {
                // Reached slowest point, start returning to normal
                smoothedRate.setTargetValue(1.0f);
                currentState = FlickState::Returning;
                samplesInCurrentState = 0;
                // DBG("VinylFlick: -> Returning");
            }
            // Allow flick to be cancelled/shortened if amount drops
            else if (currentFlickAmount < MIN_FLICK_AMOUNT_THRESHOLD)
            {
                smoothedRate.setTargetValue(1.0f);
                currentState = FlickState::Returning; // Go straight to returning phase
                samplesInCurrentState = 0; // Reset counter for return phase duration
                // DBG("VinylFlick: -> Returning (Cancelled)");
            }
            else
            {
                // Continue targeting the slow rate
                smoothedRate.setTargetValue(targetSlowRate);
                samplesInCurrentState += numSamples;
            }
            break;

        case FlickState::Returning:
            // Check if return phase is complete OR flick amount dropped low
             if (samplesInCurrentState >= flickHalfDurationSamples || currentFlickAmount < MIN_FLICK_AMOUNT_THRESHOLD)
            {
                // Check if we are close enough to 1.0 to transition back to Idle
                if (std::abs(smoothedRate.getCurrentValue() - 1.0f) < 0.001f || currentFlickAmount < MIN_FLICK_AMOUNT_THRESHOLD)
                {
                    smoothedRate.setCurrentAndTargetValue(1.0f); // Snap cleanly to 1.0
                    currentState = FlickState::Idle;
                    samplesInCurrentState = 0;
                    // DBG("VinylFlick: -> Idle");
                }
                 else
                 {
                     // Still returning, keep target at 1.0
                     smoothedRate.setTargetValue(1.0f);
                     samplesInCurrentState += numSamples;
                 }
            }
            else
            {
                // Still returning, keep target at 1.0
                smoothedRate.setTargetValue(1.0f);
                samplesInCurrentState += numSamples;
            }
            break;
    }

    // --- Audio Processing ---

    // Get the smoothed rate for this block
    // Using getCurrentValue() as getNextValue() advances internal state before skip()
    const float currentRate = smoothedRate.getCurrentValue();

    // OPTIMIZATION: If rate is very close to 1.0 and no flick is active, bypass resampling
    if (currentState == FlickState::Idle && std::abs(currentRate - 1.0f) < 0.0001f)
    {
        smoothedRate.skip(numSamples); // Still need to advance the smoother
        return; // No processing needed
    }


    // 1. Copy input buffer to internal buffer for the MemoryAudioSource
    for (int ch = 0; ch < numChans; ++ch)
    {
        internalBuffer.copyFrom(ch, 0, buffer, ch, 0, numSamples);
    }

    // 2. Create a MemoryAudioSource wrapping the internal buffer
    //    Using reset() on unique_ptr manages ownership correctly
    memorySource.reset(new juce::MemoryAudioSource(internalBuffer, false)); // false = don't delete buffer data


    // 3. Set the MemoryAudioSource as the input to the Resampler
    resampler->setSource(memorySource.get(), 0, nullptr, false); // Don't delete source, false=don't take ownership


    // 4. Set the resampling ratio for this block
    resampler->setResamplingRatio(currentRate);


    // 5. Prepare the output buffer structure
    juce::AudioSourceChannelInfo audioSourceChannelInfo;
    audioSourceChannelInfo.buffer = &buffer; // Process in place
    audioSourceChannelInfo.startSample = 0;
    audioSourceChannelInfo.numSamples = numSamples;
    // buffer.clear(); // Clear buffer ONLY if resampler guarantees filling it, safer not to clear


    // 6. Process the audio through the resampler
    resampler->getNextAudioBlock(audioSourceChannelInfo);

    // 7. Advance the SmoothedValue internal state
    smoothedRate.skip(numSamples);

     // Clean up source to release reference to internalBuffer before next block
    resampler->setSource(nullptr);
    memorySource.reset();
}


//==============================================================================
void VinylFlickEffect::processTrackBlock(const juce::AudioBuffer<float>& inputBuffer,
    juce::AudioBuffer<float>& outputBuffer,
    int numSamples,
    int trackPlayPosition, // Base playhead in inputBuffer for this block
    int loopLengthInSamples, // Total length of the inputBuffer loop
    double /*samplesPerBeat*/, // samplesPerBeat is now a member variable (samplesPerBeat_)
    const juce::AudioPlayHead::CurrentPositionInfo& posInfo) // Real-time timing info
{

}

void VinylFlickEffect::updateTempo(double bpm, double sampleRate, int loopLength)
{
// Empty not needed
}