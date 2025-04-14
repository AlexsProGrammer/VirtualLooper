#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"
#include <juce_dsp/juce_dsp.h>

namespace VirtualLoopStationEffects
{

/**
 * @brief Delay Effect.
 * Adds a delayed sound to the direct sound, giving the sound greater depth or creating special effects.
 *
 * @parameters
 * - Time: Delay time in milliseconds (1ms - 2000ms).
 * - Feedback: Number of delay repeats (1-16).
 * - DirectLevel: Volume of original, undelayed sound (0-100%).
 * - LowCutFreq: Cutoff frequency for a low-cut filter (FLAT or frequency options).
 * - HighCutFreq: Cutoff frequency for a high-cut filter (FLAT or frequency options).
 * - EffectLevel: Volume of the delayed sound (0-120%).
 *
 * @usage
 * Creates echo-like repetitions of the audio signal with control over tone via filters.
 */
class DelayEffect : public BaseEffect
{
public:
    DelayEffect(juce::AudioProcessorValueTreeState& apvts);
    ~DelayEffect() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock, int numChannels) override;
    void processBlock(juce::AudioBuffer<float>& buffer) override;
    void reset() override;
    
    void setParameterValue(int paramIndex, float normalizedValue) override;
    float getParameterValue(int paramIndex) const override;

    void processTrackBlock(const juce::AudioBuffer<float>& inputBuffer,
        juce::AudioBuffer<float>& outputBuffer,
        int numSamples,
        int trackPlayPosition,
        int loopLengthInSamples,
        double samplesPerBeat,
        const juce::AudioPlayHead::CurrentPositionInfo& posInfo) override {};
    void updateTempo(double bpm, double sampleRate, int loopLength) override {};

private:
    void parameterChanged(const juce::String& parameterID, float newValue) override;
    void updateLocalValues();
    
    void updateDelayTime(float timeInMilliseconds);
    void updateFeedback(int feedback);
    void updateLowCutFilter(const juce::String& frequencyString);
    void updateHighCutFilter(const juce::String& frequencyString);
    float getLinearGainFromPercentage(float percentage);
    float getCutoffFrequencyFromString(const juce::String& frequencyString);

    // Parameter pointers
    std::atomic<float>* delayTimeParam = nullptr;
    std::atomic<float>* feedbackParam = nullptr;
    std::atomic<float>* directLevelParam = nullptr;
    std::atomic<float>* lowCutFreqParam = nullptr;
    std::atomic<float>* highCutFreqParam = nullptr;
    std::atomic<float>* effectLevelParam = nullptr;

    // Parameter values
    juce::AudioBuffer<float> delayBuffer;
    int writeHead = 0;
    double sampleRate = 44100.0;
    int numChannels = 2;
    int delayBufferLength = 0;
    int delayTimeInSamples = 0;
    
    float delayTimeMs = 200.0f;
    int feedbackValue = 8;
    float feedbackLevel = 0.5f;
    float directLevel = 1.0f;
    float effectLevel = 0.5f;
    
    juce::dsp::StateVariableTPTFilter<float> lowCutFilter;
    juce::dsp::StateVariableTPTFilter<float> highCutFilter;
    
    juce::String lowCutFreqString = "FLAT";
    juce::String highCutFreqString = "FLAT";

    enum FilterType
    {
        flat,
        frequency
    };

    FilterType lowCutFilterType = flat;
    FilterType highCutFilterType = flat;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DelayEffect)
};

} // namespace VirtualLoopStationEffects