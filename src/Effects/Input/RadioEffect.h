#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"

namespace VirtualLoopStationEffects
{

/**
 * @brief Radio Effect.
 * Simulates the lo-fi, compressed sound of a radio broadcast. This effect adds blurring 
 * and reduces the dynamic range, creating a vintage radio voice effect.
 *
 * @parameters
 * - LO-FI: Sets the amount of blurring (1-10).
 * - LEVEL: Sets the output volume of the effect (0.0-1.0).
 */
class RadioEffect : public BaseEffect
{
public:
    RadioEffect(juce::AudioProcessorValueTreeState& apvts);
    ~RadioEffect() override = default;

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
    void updateFilter();

    // Parameter pointers
    std::atomic<float>* loFiParam = nullptr;
    std::atomic<float>* levelParam = nullptr;

    // Parameter values
    int loFiValue = 5;              // 1-10 range
    float levelValue = 0.5f;        // 0.0-1.0 range

    // DSP components
    std::vector<std::unique_ptr<juce::dsp::IIR::Filter<float>>> lowPassFilters;
    juce::dsp::Gain<float> gain;

    // Internal state
    double sampleRate = 44100.0;
    int numChannels = 2;
    float cutoffFrequency = 10000.0f;
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RadioEffect)
};

} // namespace VirtualLoopStationEffects
