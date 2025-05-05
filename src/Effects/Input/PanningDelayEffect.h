#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"

namespace VirtualLoopStationEffects
{

/**
 * @brief Panning Delay Effect.
 * Creates a stereo delay effect with panning between left and right channels for each delay tap.
 *
 * @parameters
 * - Time: Base delay time (1.0ms - 2000.0ms).
 * - Feedback: Number of delay repeats (1-16).
 * - DirectLevel: Volume of the original signal (0-100%).
 * - LowCutFreq: Low cut filter frequency (FLAT, 20Hz-12.5kHz).
 * - HighCutFreq: High cut filter frequency (FLAT, 20Hz-12.5kHz).
 * - EffectLevel: Volume of the delayed signal (0-120%).
 *
 * @usage
 * Adds spatial interest and rhythmic movement to sound by panning delay repeats.
 */
class PanningDelayEffect : public BaseEffect
{
public:
    PanningDelayEffect(juce::AudioProcessorValueTreeState& apvts);
    ~PanningDelayEffect() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock, int numChannels) override;
    void processBlock(juce::AudioBuffer<float>& buffer) override;
    void reset() override;
    void parameterChanged(const juce::String& parameterID, float newValue) override;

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
    void updateLocalValues();
    void updateFilterCoefficients();
    
    // Parameter pointers
    std::atomic<float>* delayTimeParam = nullptr;
    std::atomic<float>* feedbackParam = nullptr;
    std::atomic<float>* directLevelParam = nullptr;
    std::atomic<float>* lowCutFreqParam = nullptr;
    std::atomic<float>* highCutFreqParam = nullptr;
    std::atomic<float>* effectLevelParam = nullptr;

    // Delay lines for stereo channels
    std::unique_ptr<juce::dsp::DelayLine<float>> leftDelay;
    std::unique_ptr<juce::dsp::DelayLine<float>> rightDelay;

    // Filters for low and high cut
    juce::dsp::StateVariableTPTFilter<float> lowCutFilterLeft;
    juce::dsp::StateVariableTPTFilter<float> lowCutFilterRight;
    juce::dsp::StateVariableTPTFilter<float> highCutFilterLeft;
    juce::dsp::StateVariableTPTFilter<float> highCutFilterRight;

    // Parameter values
    double sampleRate = 44100.0;
    int numChannels = 2;
    
    float delayTimeMs = 200.0f;
    int numRepeats = 4;
    float directLevel = 1.0f;
    float effectLevel = 1.0f;
    juce::String lowCutFreqString = "FLAT";
    juce::String highCutFreqString = "FLAT";
    
    // Internal variables
    int delayTimeSamples = 0;
    int currentRepeat = 0;
    int delayBufferLength = 0;
    
    enum FilterType
    {
        flat,
        frequency
    };

    FilterType lowCutFilterType = flat;
    FilterType highCutFilterType = flat;
    
    float getCutoffFrequencyFromString(const juce::String& frequencyString);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PanningDelayEffect)
};

} // namespace VirtualLoopStationEffects