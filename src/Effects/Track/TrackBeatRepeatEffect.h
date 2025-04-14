#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"
#include "../../LoopTrack.h"  // Include LoopTrack header for track manipulation

namespace VirtualLoopStationTrackEffects
{
/**
 * @brief Implements a Beat Repeat audio effect inspired by the Roland RC-505.
 *
 * Creates rhythmic stuttering or glitching effects by repeating short segments
 * of the input audio signal in time with the beat. Offers forward, reverse,
 * mix, and saw repeat modes, with adjustable repeat lengths synchronized to
 * musical note values.
 */
class TrackBeatRepeatEffect : public BaseEffect
{
public:
    /**
     * @brief Constructor.
     * @param apvts Reference to the AudioProcessorValueTreeState managing parameters.
     */
    TrackBeatRepeatEffect(juce::AudioProcessorValueTreeState& apvts);

    /**
     * @brief Destructor.
     */
    ~TrackBeatRepeatEffect() override;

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
    // Custom TrackBeatRepeatEffect Methods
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
    void processTrack(){};

    void processTrackBlock(const juce::AudioBuffer<float>& inputBuffer,
        juce::AudioBuffer<float>& outputBuffer,
        int numSamples,
        int trackPlayPosition,
        int loopLengthInSamples,
        double samplesPerBeat,
        const juce::AudioPlayHead::CurrentPositionInfo& posInfo) override;
    void updateTempo(double bpm, double sampleRate, int loopLength) override;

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

    bool isRepeating_ { false };                    // Flag indicating if the effect is active (Length != Thru)
    bool mixForward_ { true };                      // Flag for alternating direction in Mix mode

    // Parameter pointers
    std::atomic<float>* typeParam = nullptr;
    std::atomic<float>* lengthParam = nullptr;

    // Parameter values
    int typeValue = 0;                // Default to Forward
    int lengthValue = 2;              // Default to 1/4

    //==============================================================================
    // Parameter Enum Definitions & Current Values
    //==============================================================================
    enum BeatRepeatType { Forward, Reverse, Mix, Saw };
    enum BeatRepeatLength { Thru, Half, Quarter, Eighth, Sixteenth, ThirtySecond };

    BeatRepeatType currentType_ = Forward;
    BeatRepeatLength currentLength_ = Quarter;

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
    // Custom TrackBeatRepeatEffect Members
    //==============================================================================
    LoopTrack* associatedTrack = nullptr;
    int currentTrackIndex = -1;
    juce::int64 hostPlayheadPosition = 0;

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TrackBeatRepeatEffect)
};

} // namespace VirtualLoopStationTrackEffects