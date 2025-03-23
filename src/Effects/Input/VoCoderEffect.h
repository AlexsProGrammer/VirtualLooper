#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"

namespace VirtualLoopStationEffects
{

/**
 * @brief Vocoder-style effect
 * 
 * @parameters
 * - Bands: Number of frequency bands (4-32)
 * - Depth: Effect intensity (0-1)
 * - Character: Modulation character (0-1)
 * - DryWet: Dry/Wet mix (0-1)
 * 
 * @usage
 * Creates vocoder-like effects for input audio
 */
class VCoderEffect : public BaseEffect
{
public:
    VCoderEffect(juce::AudioProcessorValueTreeState& apvts);
    ~VCoderEffect() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock, int numChannels) override;
    void processBlock(juce::AudioBuffer<float>& buffer) override;
    void reset() override;

    //==============================================================================
    struct ParameterIDs
    {
        static const juce::String Bands;
        static const juce::String Depth;
        static const juce::String Character;
        static const juce::String DryWet;
    };

private:
    void parameterChanged(const juce::String& parameterID, float newValue) override;
    void updateFilters();

    //==============================================================================
    double sampleRate = 44100.0;
    int numChannels = 2;
    
    // Effect parameters
    int numBands = 16;
    float depthValue = 0.8f;
    float characterValue = 0.5f;
    float dryWetMix = 0.5f;
    
    // Filter banks for vocoder effect
    std::vector<juce::IIRFilter> bandpassFilters;
    std::vector<juce::IIRFilter> envelopeFilterers;
    std::vector<float> envelopes;
    
    // Oscillator for modulation
    float oscillatorPhase = 0.0f;
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VCoderEffect)
};

// Parameter IDs definition
inline const juce::String VCoderEffect::ParameterIDs::Bands = "VCoderBands";
inline const juce::String VCoderEffect::ParameterIDs::Depth = "VCoderDepth";
inline const juce::String VCoderEffect::ParameterIDs::Character = "VCoderCharacter";
inline const juce::String VCoderEffect::ParameterIDs::DryWet = "VCoderDryWet";

//==============================================================================
inline VCoderEffect::VCoderEffect(juce::AudioProcessorValueTreeState& apvts)
    : BaseEffect(apvts)
{
    processorState.addParameterListener(ParameterIDs::Bands, this);
    processorState.addParameterListener(ParameterIDs::Depth, this);
    processorState.addParameterListener(ParameterIDs::Character, this);
    processorState.addParameterListener(ParameterIDs::DryWet, this);
    
    numBands = static_cast<int>(*apvts.getRawParameterValue(ParameterIDs::Bands));
    depthValue = *apvts.getRawParameterValue(ParameterIDs::Depth);
    characterValue = *apvts.getRawParameterValue(ParameterIDs::Character);
    dryWetMix = *apvts.getRawParameterValue(ParameterIDs::DryWet);
    
    // Initialize filter banks and envelopes
    bandpassFilters.resize(numBands);
    envelopeFilterers.resize(numBands);
    envelopes.resize(numBands, 0.0f);
}

inline void VCoderEffect::prepareToPlay(double sampleRate, int samplesPerBlock, int numChannels)
{
    this->sampleRate = sampleRate;
    this->numChannels = numChannels;
    
    // Update filters based on current parameters
    updateFilters();
    
    reset();
}

inline void VCoderEffect::processBlock(juce::AudioBuffer<float>& buffer)
{
    juce::AudioBuffer<float> dryBuffer(buffer.getNumChannels(), buffer.getNumSamples());
    dryBuffer.makeCopyOf(buffer);
    
    // Create a buffer for the vocoded output
    juce::AudioBuffer<float> vocodedBuffer(buffer.getNumChannels(), buffer.getNumSamples());
    vocodedBuffer.clear();
    
    // Process each channel
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        float* vocodedData = vocodedBuffer.getWritePointer(channel);
        
        // Analyze the input through filter bank and extract envelopes
        for (int band = 0; band < numBands; ++band)
        {
            juce::AudioBuffer<float> bandBuffer(1, buffer.getNumSamples());
            bandBuffer.clear();
            bandBuffer.copyFrom(0, 0, buffer, channel, 0, buffer.getNumSamples());
            
            // Apply bandpass filter
            float* bandData = bandBuffer.getWritePointer(0);
            for (int i = 0; i < bandBuffer.getNumSamples(); ++i)
            {
                bandData[i] = bandpassFilters[band].processSingleSampleRaw(bandData[i]);
                
                // Extract envelope (absolute value + simple averaging)
                float envelope = std::abs(bandData[i]);
                envelopes[band] = envelopeFilterers[band].processSingleSampleRaw(envelope);
            }
        }
        
        // Generate vocoded output
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            // Character modulation
            oscillatorPhase += 0.001f;
            if (oscillatorPhase > 1.0f) oscillatorPhase -= 1.0f;
            float modulation = std::sin(2.0f * juce::MathConstants<float>::pi * oscillatorPhase);
            
            // Sum all bands with their envelopes
            float vocodedSample = 0.0f;
            for (int band = 0; band < numBands; ++band)
            {
                // Generate a carrier signal (sine wave)
                float frequency = 200.0f * std::pow(2.0f, static_cast<float>(band) / numBands * 4.0f);
                float carrier = std::sin(2.0f * juce::MathConstants<float>::pi * 
                                       (static_cast<float>(i) / sampleRate * frequency + 
                                        band * 0.1f + modulation * characterValue * 0.1f));
                
                // Apply envelope to carrier
                vocodedSample += carrier * envelopes[band] * depthValue;
            }
            
            vocodedData[i] = vocodedSample;
        }
    }
    
    // Apply dry/wet mix
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        float* outputData = buffer.getWritePointer(channel);
        const float* dryData = dryBuffer.getReadPointer(channel);
        const float* wetData = vocodedBuffer.getReadPointer(channel);
        
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            outputData[i] = dryData[i] * (1.0f - dryWetMix) + wetData[i] * dryWetMix;
        }
    }
}

inline void VCoderEffect::reset()
{
    for (auto& filter : bandpassFilters)
        filter.reset();
    
    for (auto& filter : envelopeFilterers)
        filter.reset();
    
    std::fill(envelopes.begin(), envelopes.end(), 0.0f);
    oscillatorPhase = 0.0f;
}

inline void VCoderEffect::updateFilters()
{
    // Calculate frequency range (logarithmically spaced bands)
    const float minFreq = 100.0f;
    const float maxFreq = 8000.0f;
    
    bandpassFilters.resize(numBands);
    envelopeFilterers.resize(numBands);
    envelopes.resize(numBands, 0.0f);
    
    for (int i = 0; i < numBands; ++i)
    {
        // Calculate band frequencies logarithmically
        float bandFreq = minFreq * std::pow(maxFreq / minFreq, static_cast<float>(i) / (numBands - 1));
        float q = 1.5f; // Q factor - higher values = narrower bands
        
        // Set bandpass filter
        bandpassFilters[i].setCoefficients(juce::IIRCoefficients::makeBandPass(sampleRate, bandFreq, q));
        
        // Set envelope follower lowpass filter
        // (creates a smoother envelope - smaller value = smoother transitions)
        float envelopeFreq = 10.0f + (30.0f * characterValue);
        envelopeFilterers[i].setCoefficients(juce::IIRCoefficients::makeLowPass(sampleRate, envelopeFreq));
    }
}

inline void VCoderEffect::parameterChanged(const juce::String& parameterID, float newValue)
{
    if (parameterID == ParameterIDs::Bands)
    {
        numBands = static_cast<int>(newValue);
        updateFilters();
    }
    else if (parameterID == ParameterIDs::Depth)
        depthValue = newValue;
    else if (parameterID == ParameterIDs::Character)
    {
        characterValue = newValue;
        updateFilters(); // Character affects envelope follower filter
    }
    else if (parameterID == ParameterIDs::DryWet)
        dryWetMix = newValue;
}

} // namespace VirtualLoopStationEffects