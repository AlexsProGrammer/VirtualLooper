#pragma once

#include <JuceHeader.h>
#include "../../LoopTrack.h" 
#include "../BaseEffect.h"
#include <map>
#include <vector>

namespace VirtualLoopStationTrackEffects {

/**
 * @brief BeatShift Effect.
 * Shifts the playback of the track forward or backward by a rhythmic division of the beat.
 *
 * @parameters
 * - Type: Sets the direction of the shift. 'Future' jumps forward in time, 'Past' jumps backward.
 * - Shift: Sets the rhythmic amount by which the playback position is shifted.
 *   'Thru' disables the effect. Other values represent note durations
 *   (quarter, eighth, sixteenth, thirty-second notes, and their triplet variations).
 */
class BeatShiftEffect : public BaseEffect
{
public:
    BeatShiftEffect(juce::AudioProcessorValueTreeState& apvts);
    
    void prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn) override;
    void processBlock(juce::AudioBuffer<float>& buffer) override;
    void reset() override;
    
    // Parameter handling
    void parameterChanged(const juce::String& parameterID, float newValue) override;
    void setParameterValue(int paramIndex, float normalizedValue) override;
    float getParameterValue(int paramIndex) const override;
    
    // BeatShift-specific methods
    void setTempo(double bpm);
    void setAssociatedTrack(LoopTrack* track, int index) { 
        associatedTrack = track; 
        trackIndex = index; 
    }

    void processTrackBlock(const juce::AudioBuffer<float>& inputBuffer,
        juce::AudioBuffer<float>& outputBuffer,
        int numSamples,
        int trackPlayPosition,
        int loopLengthInSamples,
        double samplesPerBeat,
        const juce::AudioPlayHead::CurrentPositionInfo& posInfo) override;
    void updateTempo(double bpm, double sampleRate, int loopLength) override;
    
private:
    void updateLocalValues();
    void updateBeatDivision();
    void updateSamplesPerBeat();
    double getBeatPosition() const;

    // --- Add these for buffer-based shifting ---
    int shiftInSamples = 0;           // How many samples to shift
    bool needsToApplyShift = false;   // Set true when enabling or changing params
    
    // Parameter pointers
    std::atomic<float>* typeParam = nullptr;
    std::atomic<float>* shiftParam = nullptr;
    
    // Parameter values
    float typeValue = 0.0f;
    float shiftValue = 0.0f;
    juce::String currentDivision = "Thru";
    
    // Beat division mappings
    std::map<juce::String, double> beatDivisionValues{
        {"Thru", 0.0},
        {"1/32", 1.0 / 32.0},
        {"1/16", 1.0 / 16.0},
        {"1/8",  1.0 / 8.0},
        {"1/4",  1.0 / 4.0},
        {"1/2",  1.0 / 2.0}
    };
    std::vector<juce::String> shiftAmountValues{
        "Thru", "1/32", "1/16", "1/8", "1/4", "1/2"
    };
    
    // DSP state
    double sampleRate = 44100.0;
    int numChannels = 2;
    double currentTempo = 120.0;
    int samplesPerBeat = 0;
    
    // Track reference
    LoopTrack* associatedTrack = nullptr;
    int trackIndex = -1;
    
    // Effect state tracking
    double lastBeatPosition = -1.0;
    bool lastShiftApplied = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BeatShiftEffect)
};

} // namespace VirtualLoopStationTrackEffects