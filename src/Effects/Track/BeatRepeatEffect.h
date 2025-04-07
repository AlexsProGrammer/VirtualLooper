#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"
#include "../../LoopTrack.h"

namespace VirtualLoopStationTrackEffects
{

/**
 * @brief Implements a Beat Repeat audio effect inspired by the Roland RC-505.
 *
 * Creates rhythmic stuttering or glitching effects by repeating short segments
 * of the audio signal in time with the beat. Offers forward, reverse,
 * mix, and saw repeat modes, with adjustable repeat lengths synchronized to
 * musical note values.
 */
class BeatRepeatEffect : public BaseEffect
{
public:
    /**
     * @brief Constructor.
     * @param apvts Reference to the AudioProcessorValueTreeState managing parameters.
     */
    BeatRepeatEffect(juce::AudioProcessorValueTreeState& apvts);

    /**
     * @brief Destructor.
     */
    ~BeatRepeatEffect() override;

    //==============================================================================
    // BaseEffect overrides
    //==============================================================================

    /** @brief Prepares the effect for playback. */
    void prepareToPlay(double sampleRate, int samplesPerBlock, int numChannels) override;

    /** @brief Processes an audio buffer through the effect. */
    void processBlock(juce::AudioBuffer<float>& buffer) override;

    /** @brief Resets the internal state of the effect. */
    void reset() override;

    /** @brief Called when a registered parameter changes. */
    void parameterChanged(const juce::String& parameterID, float newValue) override;

    /** @brief Set parameter value (overridden from BaseEffect) */
    void setParameterValue(int paramIndex, float normalizedValue) override;
    
    /** @brief Get parameter value (overridden from BaseEffect) */
    float getParameterValue(int paramIndex) const override;

    //==============================================================================
    // Custom BeatRepeatEffect Methods
    //==============================================================================

    /**
     * @brief Sets the LoopTrack object that this effect will manipulate
     * @param track Pointer to the loop track to manipulate
     * @param trackIndex Index of the track 
     */
    void setAssociatedTrack(LoopTrack* track, int trackIndex);
    
    /**
     * @brief Sets the current playhead position from the host
     * @param position Current playhead position in samples
     */
    void setPlayheadPosition(juce::int64 position);
    
    /**
     * @brief Sets the current tempo for beat calculations
     * @param bpm Tempo in Beats Per Minute
     */
    void setTempo(double bpm);
    
    /**
     * @brief Process track effects directly
     * This method allows direct track manipulation before audio processing
     */
    void processTrack();

private:
    //==============================================================================
    // Internal State & Buffers
    //==============================================================================

    double sampleRate_ { 44100.0 };
    int numChannels_ { 2 };
    double tempoBPM_ { 120.0 }; // Default tempo

    juce::AudioBuffer<float> audioBuffer_;          // Circular buffer for recent audio
    int bufferSizeSamples_ { 0 };                   // Actual size of audioBuffer_ in samples
    int currentBufferWritePosition_ { 0 };          // Write index for the circular buffer
    int currentRepeatReadPosition_ { 0 };           // Read index used during repetition
    long long hostSampleCounter_ { 0 };             // Counter synced to host playback start, used for phase alignment

    int samplesPerBeat_ { 0 };                      // Samples per beat at current tempo
    int repeatLengthInSamples_ { 0 };               // Length of the repeat segment in samples
    int repeatCounter_ { 0 };                       // Sample counter within the current repeat cycle

    bool isRepeating_ { false };                    // Flag indicating if the effect is active (Length != "Thru")
    bool mixForward_ { true };                      // Flag for alternating direction in Mix mode

    // Parameter pointers
    std::atomic<float>* typeParam = nullptr;
    std::atomic<float>* lengthParam = nullptr;

    // Parameter values and enums
    enum BeatRepeatType { Forward, Reverse, Mix, Saw };
    enum BeatRepeatLength { Thru, Half, Quarter, Eighth, Sixteenth, ThirtySecond };

    BeatRepeatType currentType_ = Forward;
    BeatRepeatLength currentLength_ = Quarter;
    
    int typeValue = 0;                // Default to "Forward"
    int lengthValue = 0;              // Default to "Thru"

    // Parameter string values from AudioEngine
    const juce::StringArray typeValueStrings = { "Forward", "Reverse", "Mix", "Saw" };
    const juce::StringArray lengthValueStrings = { "Thru", "1/2", "1/4", "1/8", "1/16", "1/32" };

    //==============================================================================
    // Helper Functions
    //==============================================================================

    /** @brief Updates local parameter values from APVTS */
    void updateLocalValues();
    
    /** @brief Updates internal tempo and calculates tempo-dependent values. */
    void updateTempoAndRelated(juce::Optional<double> hostBpm = juce::Optional<double>());

    /** @brief Calculates samplesPerBeat_ based on tempo and sample rate. */
    void calculateSamplesPerBeat();

    /** @brief Calculates repeatLengthInSamples_ based on currentLength_ and samplesPerBeat_. */
    void calculateRepeatLength();

    /** @brief Fetches current parameter values from APVTS and updates internal state. */
    void updateParameters();

    /** @brief Safely wraps an index around the buffer size. */
    int wrapBufferIndex(int index) const;

    /** @brief Gets the current playhead info if available. */
    juce::Optional<juce::AudioPlayHead::PositionInfo> getPositionInfo() const;

    //==============================================================================
    // Non-destructive processing callback
    void applyBeatRepeatEffect(juce::AudioBuffer<float>& buffer, int currentPosition, int loopLengthInSamples);
    
    // Helper methods for each repeat mode
    void applyForwardRepeat(juce::AudioBuffer<float>& buffer, int segmentIndex, 
                          int segmentStartSample, int repeatSegmentLength, int loopLengthInSamples);
    void applyReverseRepeat(juce::AudioBuffer<float>& buffer, int segmentIndex, 
                           int segmentStartSample, int repeatSegmentLength, int loopLengthInSamples);
    void applyMixRepeat(juce::AudioBuffer<float>& buffer, int segmentIndex, 
                       int segmentStartSample, int repeatSegmentLength, int loopLengthInSamples);
    void applySawRepeat(juce::AudioBuffer<float>& buffer, int segmentIndex, 
                       int segmentStartSample, int repeatSegmentLength, int loopLengthInSamples);

    //==============================================================================
    // Custom BeatRepeatEffect Members
    //==============================================================================
    LoopTrack* associatedTrack = nullptr;
    int currentTrackIndex = -1;
    juce::int64 hostPlayheadPosition = 0;

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BeatRepeatEffect)
};

} // namespace VirtualLoopStationTrackEffects