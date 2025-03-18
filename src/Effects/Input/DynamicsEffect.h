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

    // Implement the parameter value methods
    void setParameterValue(int paramIndex, float normalizedValue) override
    {
        switch (paramIndex)
        {
            case 0: // Threshold
                thresholdValueDb = normalizedValue * (-60.0f) + 0.0f; // -60 to 0 dB range
                break;
                
            case 1: // Ratio
                ratioValue = normalizedValue * 19.0f + 1.0f; // 1:1 to 20:1 range
                break;
                
            case 2: // Attack
                attackTimeMs = normalizedValue * 99.9f + 0.1f; // 0.1 to 100 ms
                break;
                
            case 3: // Release
                releaseTimeMs = normalizedValue * 990.0f + 10.0f; // 10 to 1000 ms
                break;
                
            case 4: // Gain
                gainValueDb = normalizedValue * 24.0f - 12.0f; // -12 to +12 dB
                break;
                
            default:
                return;
        }
        
        updateCompressorSettings();
    }
    
    float getParameterValue(int paramIndex) const override
    {
        switch (paramIndex)
        {
            case 0: // Threshold
                return (thresholdValueDb - 0.0f) / (-60.0f); // Convert from -60 to 0 dB to 0-1
                
            case 1: // Ratio
                return (ratioValue - 1.0f) / 19.0f; // Convert from 1-20 to 0-1
                
            case 2: // Attack
                return (attackTimeMs - 0.1f) / 99.9f; // Convert from 0.1-100 to 0-1
                
            case 3: // Release
                return (releaseTimeMs - 10.0f) / 990.0f; // Convert from 10-1000 to 0-1
                
            case 4: // Gain
                return (gainValueDb + 12.0f) / 24.0f; // Convert from -12 to +12 dB to 0-1
                
            default:
                return 0.0f;
        }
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