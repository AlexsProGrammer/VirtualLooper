#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"

namespace VirtualLoopStationTrackEffects
{

enum BeatRepeatType
{
    Forward = 0,
    Reverse,
    Mix,
    Saw
};

enum BeatRepeatLength
{
    Thru = 0,
    Half,
    Quarter,
    Eighth,
    Sixteenth,
    ThirtySecond
};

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
    BeatRepeatEffect(juce::AudioProcessorValueTreeState& apvts);
    ~BeatRepeatEffect() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock, int numChannels) override;

    void processBlock(juce::AudioBuffer<float>& buffer) override;

    // Matches the MODIFIED BaseEffect signature
    void processTrackBlock(const juce::AudioBuffer<float>& fullLoopBuffer,
        juce::AudioBuffer<float>& outputBuffer,
        int numSamples,
        int trackPlayPosition,
        int loopLengthInSamples,
        double samplesPerBeat, // samplesPerBeat is now passed directly
        const juce::AudioPlayHead::CurrentPositionInfo& posInfo) override; // Added posInfo

    // Implement updateTempo from BaseEffect
    void updateTempo(double bpm, double sampleRate, int loopLength) override;

    void reset() override;
    void parameterChanged(const juce::String& parameterID, float newValue) override;
    void setParameterValue(int paramIndex, float normalizedValue) override;
    float getParameterValue(int paramIndex) const override;
    
    void onEffectEnabled();

private:
    void updateLocalValues();
    void calculateRepeatLength(); // Still needed based on currentLength_ and samplesPerBeat_
    int wrapBufferIndex(int index, int bufferSize) const;

    // Parameter pointers
    std::atomic<float>* typeParam = nullptr;
    std::atomic<float>* lengthParam = nullptr;

    // Local parameter values
    BeatRepeatType currentType_ = Forward;
    BeatRepeatLength currentLength_ = Thru;

    // Local copies of parameter values
    int typeValue = 0;
    int lengthValue = 0;
    
    // DSP State
    double sampleRate_ = 44100.0;
    int numChannels_ = 2;
    double tempoBPM_ = 120.0;
    int samplesPerBeat_ = 0; // Updated by updateTempo
    int loopLengthInSamples_ = 0; // Store track's loop length
    int repeatLengthInSamples_ = 0; // Calculated based on loopLengthInSamples_ & fraction
    int activeRepeatLengthInSamples_ = 0; // Stores the length *before* a snap change

    // Circular buffer (for history/snapping)
    juce::AudioBuffer<float> effectBuffer_;
    int effectBufferSize_ = 0;
    int writePos_ = 0;
    int readPos_ = 0;        // Still tracks position in history buffer for snapping
    int repeatStartPos_ = 0; // Start position in history buffer

    // --- State for Direct Original Buffer Reading ---
    int originalLoopPosForRepeatStart_ = 0; // Start position in the original loop buffer
    int currentOffsetInRepeatSegment_ = 0; // Current offset from the start pos


    // --- Parameter Change Tracking ---
    BeatRepeatLength previousLength_ = Thru; // To detect changes

    // Snapping Logic State
    bool needsToSnap_ = false; // Flag to indicate snapping is required
    // Parameter strings for display
    static const inline std::vector<juce::String> typeValueStrings = 
        {"Forward", "Reverse", "Mix", "Saw"};
    static const inline std::vector<juce::String> lengthValueStrings = 
        {"Thru", "1/2", "1/4", "1/8", "1/16", "1/32"};

    // --- Debugging ---
    juce::int64 blockCount_ = 0; // Counter for logging periodically

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BeatRepeatEffect)
};

} // namespace VirtualLoopStationTrackEffects