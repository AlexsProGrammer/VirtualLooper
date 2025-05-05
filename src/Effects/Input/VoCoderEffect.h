#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"

namespace VirtualLoopStationEffects
{

/**
 * @brief Vocoder Effect.
 * Modulates the sound of a specified carrier track with the input audio signal,
 * creating a robotic or synthesized voice-like sound similar to classic vocoder effects.
 *
 * @parameters
 * - Carrier Source: Specifies the audio source to be used as the carrier signal.
 * - Tone: Adjusts the tonal character of the vocoder sound.
 * - Attack: Sets the attack time of the vocoder effect.
 * - Modulation Sensitivity: Controls the sensitivity of the vocoder to the input audio signal.
 * - Balance: Adjusts the balance between direct and vocoder sound.
 * - Carrier Thru: When ON, the original carrier signal is passed through to the output.
 */
class VoCoderEffect : public BaseEffect
{
public:
    VoCoderEffect(juce::AudioProcessorValueTreeState& apvts);
    ~VoCoderEffect() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock, int numChannels) override;
    void processBlock(juce::AudioBuffer<float>& buffer) override;
    void reset() override;
    
    void setParameterValue(int paramIndex, float normalizedValue) override;
    float getParameterValue(int paramIndex) const override;
    
    // Special method for passing track audio to the vocoder
    void setTrackAudioBuffer(int trackIndex, const juce::AudioBuffer<float>& trackBuffer);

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
    void updateFilters();
    void applyBandpassFilters(juce::AudioBuffer<float>& buffer, std::vector<std::unique_ptr<juce::IIRFilter>>& filters);
    void calculateEnvelopeFollowers(const juce::AudioBuffer<float>& modulatorBuffer);
    void applyGainStages(juce::AudioBuffer<float>& carrierBuffer);
    void applyToneFilter(juce::AudioBuffer<float>& buffer);
    bool isCarrierSourceTracks() const;
    
    enum CarrierSourceType
    {
        MIC1,
        MIC2,
        INST1_L,
        INST1_R,
        INST2_L,
        INST2_R,
        TRACK1,
        TRACK2,
        TRACK3,
        TRACK4,
        TRACK5
    };
    
    // Parameter pointers
    std::atomic<float>* carrierSourceParam = nullptr;
    std::atomic<float>* toneParam = nullptr;
    std::atomic<float>* attackParam = nullptr;
    std::atomic<float>* modSensitivityParam = nullptr;
    std::atomic<float>* balanceParam = nullptr;
    std::atomic<float>* carrierThruParam = nullptr;
    
    // Parameter values
    int carrierSourceValue = TRACK1;
    int toneValue = 0;             // -50 to 50
    int attackValue = 50;          // 0 to 100
    int modSensitivityValue = 0;   // -50 to 50
    int balanceValue = 50;         // 0 to 100
    bool carrierThruEnabled = false;
    
    // DSP components
    double sampleRate = 44100.0;
    int numChannels = 2;
    int numBands = 16;
    std::vector<std::unique_ptr<juce::IIRFilter>> bandpassFiltersModulator;
    std::vector<std::unique_ptr<juce::IIRFilter>> bandpassFiltersCarrier;
    std::vector<float> envelopeFollowers;
    std::vector<float> envelopeSmoothing;
    std::unique_ptr<juce::IIRFilter> toneFilter;
    
    // Audio buffers
    juce::AudioBuffer<float> carrierBuffer;
    juce::AudioBuffer<float> modulatorBuffer;
    
    // Track audio buffers for carrier source
    std::array<juce::AudioBuffer<float>, 5> trackBuffers;
    std::array<bool, 5> trackBufferReady;
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VoCoderEffect)
};

} // namespace VirtualLoopStationEffects