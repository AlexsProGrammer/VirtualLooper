#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"

namespace VirtualLoopStationEffects
{

/**
 * @brief Dynamics Effect (Compressor/Limiter).
 * Applies dynamic range compression to the audio signal.
 *
 * @parameters
 * - Threshold: Level threshold for compression (-60dB - 0dB).
 * - Ratio: Compression ratio (1:1 - 20:1).
 * - Attack: Attack time (0.1ms - 100ms).
 * - Release: Release time (10ms - 1000ms).
 * - Gain: Makeup gain (-12dB - +12dB).
 *
 * @usage
 * Use this effect to control dynamic range and add punch to audio.
 */
class DynamicsEffect : public BaseEffect
{
public:
    DynamicsEffect(juce::AudioProcessorValueTreeState& apvts)
        : BaseEffect(apvts)
    {
        // Store POINTERS to parameters, not the atomic values themselves
        thresholdParam = processorState.getRawParameterValue("Dyn_Threshold");
        ratioParam = processorState.getRawParameterValue("Dyn_Ratio");
        attackParam = processorState.getRawParameterValue("Dyn_Attack");
        releaseParam = processorState.getRawParameterValue("Dyn_Release");
        gainParam = processorState.getRawParameterValue("Dyn_Gain");
        
        // Initialize values from parameters (with null checks)
        updateLocalValues();
        
        // Register parameter listeners
        processorState.addParameterListener("Dyn_Threshold", this);
        processorState.addParameterListener("Dyn_Ratio", this);
        processorState.addParameterListener("Dyn_Attack", this);
        processorState.addParameterListener("Dyn_Release", this);
        processorState.addParameterListener("Dyn_Gain", this);
        
        // Initialize compressor
        updateCompressorSettings();
    }
    
    ~DynamicsEffect() override = default;

    void prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn) override
    {
        sampleRate = sampleRateIn;
        numChannels = numChannelsIn;
        
        compressor.reset();
        compressor.prepare({sampleRateIn, (juce::uint32)samplesPerBlock, (juce::uint32)numChannelsIn});
        updateCompressorSettings();
    }
    
    void processBlock(juce::AudioBuffer<float>& buffer) override
    {
        // Update local values from parameters before processing
        updateLocalValues();
        
        // Process through compressor
        juce::dsp::AudioBlock<float> block(buffer);
        juce::dsp::ProcessContextReplacing<float> context(block);
        compressor.process(context);
        
        // Apply makeup gain
        if (gainValueDb != 0.0f)
        {
            float gainFactor = juce::Decibels::decibelsToGain(gainValueDb);
            buffer.applyGain(gainFactor);
        }
    }
    
    void reset() override
    {
        compressor.reset();
    }

private:
    void parameterChanged(const juce::String& parameterID, float newValue) override
    {
        if (parameterID == "Dyn_Threshold")
            thresholdValueDb = newValue;
        else if (parameterID == "Dyn_Ratio")
            ratioValue = newValue;
        else if (parameterID == "Dyn_Attack")
            attackTimeMs = newValue;
        else if (parameterID == "Dyn_Release")
            releaseTimeMs = newValue;
        else if (parameterID == "Dyn_Gain")
            gainValueDb = newValue;
        
        updateCompressorSettings();
    }
    
    void updateLocalValues()
    {
        // Safely update local values from atomic parameters with null checks
        if (thresholdParam != nullptr) thresholdValueDb = *thresholdParam;
        if (ratioParam != nullptr) ratioValue = *ratioParam;
        if (attackParam != nullptr) attackTimeMs = *attackParam;
        if (releaseParam != nullptr) releaseTimeMs = *releaseParam;
        if (gainParam != nullptr) gainValueDb = *gainParam;
    }
    
    void updateCompressorSettings()
    {
        compressor.setThreshold(thresholdValueDb);
        compressor.setRatio(ratioValue);
        compressor.setAttack(attackTimeMs);
        compressor.setRelease(releaseTimeMs);
    }

    // Pointers to APVTS parameters (not copying atomics)
    std::atomic<float>* thresholdParam = nullptr;
    std::atomic<float>* ratioParam = nullptr;
    std::atomic<float>* attackParam = nullptr;
    std::atomic<float>* releaseParam = nullptr;
    std::atomic<float>* gainParam = nullptr;

    juce::dsp::Compressor<float> compressor;
    double sampleRate = 44100.0;
    int numChannels = 2;

    // Local cached copies of parameter values (non-atomic)
    float thresholdValueDb = -12.0f;
    float ratioValue = 4.0f;
    float attackTimeMs = 10.0f;
    float releaseTimeMs = 100.0f;
    float gainValueDb = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DynamicsEffect)
};

} // namespace VirtualLoopStationEffects