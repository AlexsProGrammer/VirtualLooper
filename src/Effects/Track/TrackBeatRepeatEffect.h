#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"
#include <cmath>

namespace VirtualLoopStationTrackEffects
{

/**
 * @brief Track Beat Repeat Effect for Tracks.
 * Creates rhythmic beat repeats with forward, backward, saw, and back-and-forth modes.
 *
 * @parameters
 * - RepeatRate: Repeat segment duration (e.g., 1/8 note, 1/4 note - enum of beat divisions).
 * - RepeatLength: Number of repeats per burst (1 - 16).
 * - RepeatMode: Repeat playback mode (Forward, Backward, Saw, BackAndForth - enum).
 * - GateTime: Repeat burst gate time (0 - 1, duty cycle of bursts).
 * - PitchShift: Pitch shift amount for repeats (-12 to +12 semitones, not implemented in this basic version).
 * - FadeOut: Fade-out amount for each repeat (0 - 1, decay control).
 * - DryWet: Dry/Wet mix (0 - 1).
 *
 * @usage
 * Adds rhythmic beat-slicing and repetition effects to loop tracks.
 */
class TrackBeatRepeatEffect : public BaseEffect
{
public:
    /**
     * @brief Constructor
     * @param apvts AudioProcessorValueTreeState to manage parameters
     */
    TrackBeatRepeatEffect(juce::AudioProcessorValueTreeState& apvts);
    ~TrackBeatRepeatEffect() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock, int numChannels) override;
    void processBlock(juce::AudioBuffer<float>& buffer) override;
    void reset() override;

    //==============================================================================
    struct ParameterIDs
    {
        static juce::String RepeatRate;
        static juce::String RepeatLength;
        static juce::String RepeatMode;
        static juce::String GateTime;
        static juce::String PitchShift;    // Not implemented in this basic version
        static juce::String FadeOut;
        static juce::String DryWet;
    };

private:
    void parameterChanged(const juce::String& parameterID, float newValue) override;

    double sampleRate = 44100.0;
    int numChannels = 2;
    int sampleCounter = 0;
    float samplesPerSegment = 0;
    juce::AudioBuffer<float> segmentBuffer; // Buffer to store the segment for repeating
    int repeatCount = 0;
    float currentFadeOutGain = 1.0f;

    float repeatRateBeatsValue = 0.125f; // 1/8 note default
    int repeatLengthValue = 4;
    int repeatModeIndex = 0; // Forward default
    float gateTimeValue = 0.8f;
    float pitchShiftValue = 0.0f; // Not implemented
    float fadeOutValue = 0.7f;
    float dryWetMixValue = 1.0f;
    float tempoBPM = 120.0f; // Example tempo - get from transport or user input

    enum RepeatMode { Forward, Backward, Saw, BackAndForth };
    RepeatMode currentRepeatMode = Forward;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TrackBeatRepeatEffect)
};

//==============================================================================
// Parameter IDs - Initialize static members
inline juce::String TrackBeatRepeatEffect::ParameterIDs::RepeatRate = "TrackBeatRepeatRate";
inline juce::String TrackBeatRepeatEffect::ParameterIDs::RepeatLength = "TrackBeatRepeatLength";
inline juce::String TrackBeatRepeatEffect::ParameterIDs::RepeatMode = "TrackBeatRepeatMode";
inline juce::String TrackBeatRepeatEffect::ParameterIDs::GateTime = "TrackBeatRepeatGateTime";
inline juce::String TrackBeatRepeatEffect::ParameterIDs::PitchShift = "TrackBeatRepeatPitchShift"; // Not used
inline juce::String TrackBeatRepeatEffect::ParameterIDs::FadeOut = "TrackBeatRepeatFadeOut";
inline juce::String TrackBeatRepeatEffect::ParameterIDs::DryWet = "TrackBeatRepeatDryWet";


//==============================================================================
inline TrackBeatRepeatEffect::TrackBeatRepeatEffect(juce::AudioProcessorValueTreeState& apvts)
    : BaseEffect(apvts)
{
    processorState.addParameterListener(ParameterIDs::RepeatRate, this);
    processorState.addParameterListener(ParameterIDs::RepeatLength, this);
    processorState.addParameterListener(ParameterIDs::RepeatMode, this);
    processorState.addParameterListener(ParameterIDs::GateTime, this);
    processorState.addParameterListener(ParameterIDs::PitchShift, this); // Listener added, but not used
    processorState.addParameterListener(ParameterIDs::FadeOut, this);
    processorState.addParameterListener(ParameterIDs::DryWet, this);

    repeatRateBeatsValue = *processorState.getRawParameterValue(ParameterIDs::RepeatRate);
    repeatLengthValue = static_cast<int>(*processorState.getRawParameterValue(ParameterIDs::RepeatLength));
    repeatModeIndex = static_cast<int>(*processorState.getRawParameterValue(ParameterIDs::RepeatMode));
    gateTimeValue = *processorState.getRawParameterValue(ParameterIDs::GateTime);
    pitchShiftValue = *processorState.getRawParameterValue(ParameterIDs::PitchShift); // Not used
    fadeOutValue = *processorState.getRawParameterValue(ParameterIDs::FadeOut);
    dryWetMixValue = *processorState.getRawParameterValue(ParameterIDs::DryWet);
}

inline void TrackBeatRepeatEffect::prepareToPlay(double sampleRateIn, int /* samplesPerBlock */, int numChannelsIn)
{
    this->sampleRate = sampleRateIn;
    this->numChannels = numChannelsIn;
    segmentBuffer.setSize(numChannelsIn, static_cast<int>(sampleRateIn * 2.0f)); // Max segment size (adjust as needed)
    reset();
}

inline void TrackBeatRepeatEffect::processBlock(juce::AudioBuffer<float>& buffer)
{
    float samplesPerBeat = static_cast<float>(sampleRate) / (tempoBPM / 60.0f);
    samplesPerSegment = samplesPerBeat * repeatRateBeatsValue;
    int segmentLengthSamples = static_cast<int>(samplesPerSegment);

    juce::AudioBuffer<float> repeatedBuffer(buffer.getNumChannels(), buffer.getNumSamples());
    repeatedBuffer.clear();

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* channelData = buffer.getReadPointer(channel);
        auto* repeatedData = repeatedBuffer.getWritePointer(channel);

        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            // Store but use the input sample in the final mix
            float inputSample = channelData[sample]; 
            float beatRepeatOutput = 0.0f;
            juce::ignoreUnused(inputSample); // Add this to suppress the warning

            sampleCounter++;
            if (sampleCounter >= samplesPerSegment)
            {
                sampleCounter = 0;
                repeatCount++;
                if (repeatCount >= repeatLengthValue)
                    repeatCount = 0;

                // Capture new segment for next repeat burst
                for (int i = 0; i < segmentLengthSamples; ++i)
                {
                    int readIndex = sample - segmentLengthSamples + i;
                    if (readIndex >= 0 && readIndex < buffer.getNumSamples())
                    {
                        segmentBuffer.setSample(channel, i, buffer.getSample(channel, readIndex));
                    }
                    else {
                        segmentBuffer.setSample(channel, i, 0.0f); // Pad with silence if out of bounds
                    }
                }
                currentFadeOutGain = 1.0f; // Reset fade-out gain for new burst
            }

            if (repeatCount > 0 && sampleCounter < samplesPerSegment * gateTimeValue) // Gate time control
            {
                float segmentReadPos = fmodf(sampleCounter, segmentLengthSamples); // Wrap read position within segment length
                int readIndex = static_cast<int>(segmentReadPos);

                if (readIndex >= 0 && readIndex < segmentLengthSamples)
                {
                    float segmentSample = segmentBuffer.getSample(channel, readIndex);
                    float playbackSample = 0.0f;

                    switch (currentRepeatMode)
                    {
                        case Forward:     
                            playbackSample = segmentSample; 
                            break;
                        case Backward:    
                            playbackSample = segmentBuffer.getSample(channel, segmentLengthSamples - 1 - readIndex); 
                            break;
                        case Saw:         
                            playbackSample = (repeatCount % 2 == 0) ? 
                                segmentBuffer.getSample(channel, segmentLengthSamples - 1 - readIndex) : 
                                segmentSample; 
                            break;
                        case BackAndForth: 
                            playbackSample = (repeatCount % 2 == 0) ? 
                                segmentBuffer.getSample(channel, segmentLengthSamples - 1 - readIndex) : 
                                segmentSample; 
                            break;
                    }

                    beatRepeatOutput = playbackSample * currentFadeOutGain;
                    currentFadeOutGain *= (1.0f - fadeOutValue * 0.01f); // Apply fade-out to each repeat sample
                    currentFadeOutGain = juce::jmax(0.0f, currentFadeOutGain); // Ensure gain doesn't go negative
                }
            }

            // Use inputSample in the final mix
            repeatedData[sample] = beatRepeatOutput;
        }
    }

    // Mix original and beat-repeated signal
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* channelData = buffer.getWritePointer(channel);
        auto* repeatedData = repeatedBuffer.getReadPointer(channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            channelData[sample] = channelData[sample] * (1.0f - dryWetMixValue) + 
                                  repeatedData[sample] * dryWetMixValue;
        }
    }
}

inline void TrackBeatRepeatEffect::reset()
{
    sampleCounter = 0;
    repeatCount = 0;
    currentFadeOutGain = 1.0f;
    segmentBuffer.clear();
}

inline void TrackBeatRepeatEffect::parameterChanged(const juce::String& parameterID, float newValue)
{
    if (parameterID == ParameterIDs::RepeatRate)
        repeatRateBeatsValue = newValue;
    else if (parameterID == ParameterIDs::RepeatLength)
        repeatLengthValue = static_cast<int>(newValue);
    else if (parameterID == ParameterIDs::RepeatMode)
    {
        repeatModeIndex = static_cast<int>(newValue);
        switch (repeatModeIndex)
        {
            case 0: currentRepeatMode = Forward; break;
            case 1: currentRepeatMode = Backward; break;
            case 2: currentRepeatMode = Saw; break;
            case 3: currentRepeatMode = BackAndForth; break;
            default: currentRepeatMode = Forward; break;
        }
    }
    else if (parameterID == ParameterIDs::GateTime)
        gateTimeValue = newValue;
    else if (parameterID == ParameterIDs::PitchShift)
        pitchShiftValue = newValue; // Not used in this basic version
    else if (parameterID == ParameterIDs::FadeOut)
        fadeOutValue = newValue;
    else if (parameterID == ParameterIDs::DryWet)
        dryWetMixValue = newValue;
}

} // namespace VirtualLoopStationTrackEffects