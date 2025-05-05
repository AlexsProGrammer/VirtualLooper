#pragma once

#include <JuceHeader.h>
#include <vector>
#include "../BaseEffect.h"

namespace VirtualLoopStationEffects
{

/**
 * @brief Chorus Effect.
 * Adds a slightly detuned sound to the original signal to create depth and breadth,
 * emulating the classic chorus effect found in the Boss RC-505 Loop Station.
 *
 * @parameters
 * - Rate: Speed of modulation (0-100%)
 * - Depth: Amount of pitch modulation (0-100%)
 * - Direct Level: Volume of original signal (0-100%)
 * - Low Cut: High-pass filter frequency (FLAT or frequency options)
 * - High Cut: Low-pass filter frequency (FLAT or frequency options)
 * - Effect Level: Volume of chorus effect (0-100%)
 *
 * @usage
 * Adds richness and thickness to the sound by creating subtle variations in timing and pitch.
 */
class ChorusEffect : public BaseEffect
{
public:
    ChorusEffect(juce::AudioProcessorValueTreeState& apvts);
    ~ChorusEffect() override = default;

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
    
    float getFrequencyFromString(const juce::String& freqString) const;
    void updateFilters();
    void updateLFOFrequency();
    bool areFiltersInitialized() const;

    // Parameter pointers
    std::atomic<float>* rateParam = nullptr;
    std::atomic<float>* depthParam = nullptr;
    std::atomic<float>* directLevelParam = nullptr;
    std::atomic<float>* effectLevelParam = nullptr;
    
    // Parameter values
    double sampleRate = 44100.0;
    int numChannels = 2;
    float rateValue = 50.0f;
    float depthValue = 50.0f;
    float directLevelValue = 100.0f;
    float effectLevelValue = 50.0f;
    
    juce::String lowCutFreqString = "FLAT";
    juce::String highCutFreqString = "FLAT";
    
    // Internal state
    std::vector<std::unique_ptr<juce::dsp::DelayLine<float>>> delayLines;
    std::vector<std::unique_ptr<juce::dsp::Oscillator<float>>> lfos;
    std::vector<std::unique_ptr<juce::dsp::IIR::Filter<float>>> lowCutFilters;
    std::vector<std::unique_ptr<juce::dsp::IIR::Filter<float>>> highCutFilters;
    
    std::vector<float> lfoPhaseOffset;
    float maxDelayInSeconds = 0.05f; // 50ms max delay
    juce::dsp::ProcessSpec processSpec;
    bool filtersReady = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChorusEffect)
};

} // namespace VirtualLoopStationEffects