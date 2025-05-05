#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h" // Assuming BaseEffect.h is in the same directory or include path

/**
 * @class VinylFlickEffect
 * @brief Implements a vinyl flick/scratch effect for a JUCE audio application.
 *
 * Simulates the sound of manipulating a vinyl record on a turntable by dynamically
 * adjusting the playback speed based on the 'FlickAmount' parameter. It creates
 * a transient slowdown followed by a return to normal speed.
 *
 * Inherits from BaseEffect to integrate with a potential effects framework.
 */
class VinylFlickEffect : public BaseEffect
{
public:
    /**
     * @brief Constructor.
     * @param apvts Reference to the application's AudioProcessorValueTreeState for parameter handling.
     */
    VinylFlickEffect(juce::AudioProcessorValueTreeState& apvts);

    /**
     * @brief Destructor. Cleans up resources and listeners.
     */
    ~VinylFlickEffect() override;

    //--------------------------------------------------------------------------
    // BaseEffect overrides
    //--------------------------------------------------------------------------

    /**
     * @brief Prepares the effect for playback.
     * Initializes internal buffers, resampling components, and state variables.
     * @param sampleRate The current sample rate.
     * @param samplesPerBlock The maximum number of samples expected per block.
     * @param numChannels The number of audio channels.
     */
    void prepareToPlay(double sampleRate, int samplesPerBlock, int numChannels) override;

    /**
     * @brief Processes a block of audio samples.
     * Applies the vinyl flick effect by dynamically adjusting the resampling ratio.
     * @param buffer The audio buffer to process in place.
     */
    void processBlock(juce::AudioBuffer<float>& buffer) override;

    /**
     * @brief Resets the internal state of the effect.
     * Clears buffers and resets the state machine and smoothed rate.
     */
    void reset() override;

    /**
     * @brief Callback invoked when a linked parameter changes.
     * Updates the internal 'flickAmount' when the "FlickAmount" parameter changes.
     * @param parameterID The ID string of the changed parameter.
     * @param newValue The new value of the parameter.
     */
    void parameterChanged(const juce::String& parameterID, float newValue) override;

    void processTrackBlock(const juce::AudioBuffer<float>& inputBuffer,
        juce::AudioBuffer<float>& outputBuffer,
        int numSamples,
        int trackPlayPosition,
        int loopLengthInSamples,
        double samplesPerBeat,
        const juce::AudioPlayHead::CurrentPositionInfo& posInfo) override;
    void updateTempo(double bpm, double sampleRate, int loopLength) override;

private:
    //--------------------------------------------------------------------------
    // Private Members
    //--------------------------------------------------------------------------

    // Parameter ID
    const juce::String flickAmountParamID = "FlickAmount";

    // Parameter Storage (Thread-safe)
    juce::Atomic<float> flickAmount { 0.0f };

    // Audio Processing Components
    std::unique_ptr<juce::MemoryAudioSource> memorySource;
    std::unique_ptr<juce::ResamplingAudioSource> resampler;
    juce::AudioBuffer<float> internalBuffer; // Temporary buffer for MemoryAudioSource

    // Playback Rate Smoothing
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedRate;
    static constexpr float RATE_SMOOTHING_TIME_SECS = 0.02f; // Short smoothing for responsiveness

    // Effect State Machine
    enum class FlickState
    {
        Idle,
        SlowingDown,
        Returning
    };
    FlickState currentState { FlickState::Idle };
    int samplesInCurrentState { 0 };
    int flickHalfDurationSamples { 0 }; // Calculated in prepareToPlay

    // Configuration
    static constexpr float FLICK_DURATION_MS = 100.0f; // Total duration of the flick effect (50ms down, 50ms up)
    static constexpr float FLICK_DEPTH_MULTIPLIER = 0.6f; // How much slowdown (0.0 to 1.0). 0.5 = half speed at max flickAmount.
    static constexpr float MIN_FLICK_AMOUNT_THRESHOLD = 0.01f; // Ignore flick amounts below this

    // Current Audio Format
    double currentSampleRate { 0.0 };
    int currentNumChannels { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VinylFlickEffect)
};