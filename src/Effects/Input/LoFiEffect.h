#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"

namespace VirtualLoopStationEffects {

/**
 * @brief LoFi Effect.
 * Intentionally degrades the sound to create a distinctive lo-fidelity character, reminiscent of vintage samplers and lo-fi recordings.
 * This effect introduces bit depth reduction and sample rate reduction, along with a balance control to blend the degraded signal with the original.
 *
 * @parameters
 * - BitDepth: Sets the bit depth of the processed audio (OFF, 8, 3, 1).
 * - SampleRate: Reduces the sample rate of the processed audio (OFF, 1/2, 1/4, 1/8, 1/16, 1/32).
 * - Balance: Adjusts the balance between the original (direct) sound and the processed (effect) sound (0-100%).
 */
class LoFiEffect : public BaseEffect {
public:
    LoFiEffect(juce::AudioProcessorValueTreeState& apvts)
        : BaseEffect(apvts)
    {
        // Store parameter pointers - don't copy atomic values
        bitDepthParam = processorState.getRawParameterValue("BitDepth");
        sampleRateParam = processorState.getRawParameterValue("SampleRate");
        balanceParam = processorState.getRawParameterValue("Balance");
        
        // Initialize cached values with null checks
        updateLocalValues();
        
        // Register parameter listeners
        processorState.addParameterListener("BitDepth", this);
        processorState.addParameterListener("SampleRate", this);
        processorState.addParameterListener("Balance", this);
        
        juce::Logger::writeToLog("LoFiEffect initialized");
    }
    
    ~LoFiEffect() override
    {
        processorState.removeParameterListener("BitDepth", this);
        processorState.removeParameterListener("SampleRate", this);
        processorState.removeParameterListener("Balance", this);
    }

    void prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn) override
    {
        sampleRate = sampleRateIn;
        numChannels = numChannelsIn;
        
        juce::Logger::writeToLog("LoFiEffect::prepareToPlay - sampleRate: " + 
                                juce::String(sampleRate) + ", channels: " + 
                                juce::String(numChannels));
        
        // Initialize last sample values array for sample rate reduction
        lastSampleValues.resize(numChannels, 0.0f);
        
        // Calculate reduction interval based on current sample rate factor
        updateReductionInterval();
        
        reset();
    }

    void processBlock(juce::AudioBuffer<float>& buffer) override
    {
        // Make a copy of the input for dry/wet mixing
        juce::AudioBuffer<float> dryBuffer(buffer.getNumChannels(), buffer.getNumSamples());
        dryBuffer.makeCopyOf(buffer);
        
        // Process each channel
        for (int channel = 0; channel < buffer.getNumChannels() && channel < numChannels; ++channel)
        {
            float* channelData = buffer.getWritePointer(channel);
            
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                float inputSample = channelData[sample];
                float processedSample = inputSample;
                
                // Apply sample rate reduction if enabled
                if (sampleRateFactor < 1.0f)
                {
                    if (sampleCounter % reductionInterval == 0)
                    {
                        // Update stored sample on reduction interval boundaries
                        lastSampleValues[channel] = inputSample;
                    }
                    else
                    {
                        // Hold the last sample for all other samples in the interval
                        processedSample = lastSampleValues[channel];
                    }
                }
                
                // Apply bit depth reduction if enabled (bitDepth is not OFF/-1)
                if (bitDepth > 0)
                {
                    // Calculate number of quantization levels based on bit depth
                    float numLevels = std::pow(2.0f, static_cast<float>(bitDepth));
                    
                    // Quantize to the specified number of levels
                    processedSample = std::round(processedSample * (numLevels - 1.0f)) / (numLevels - 1.0f);
                }
                
                // Write the processed sample back to the buffer
                channelData[sample] = processedSample;
            }
        }
        
        // Increment and reset sample counter for sample rate reduction
        sampleCounter++;
        if (sampleCounter >= reductionInterval)
            sampleCounter = 0;
        
        // Apply balance (dry/wet mix)
        float dryMix = 1.0f - (balance / 100.0f);
        float wetMix = balance / 100.0f;
        
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            float* wetData = buffer.getWritePointer(channel);
            const float* dryData = dryBuffer.getReadPointer(channel);
            
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                wetData[i] = dryData[i] * dryMix + wetData[i] * wetMix;
            }
        }
    }

    void reset() override
    {
        sampleCounter = 0;
        std::fill(lastSampleValues.begin(), lastSampleValues.end(), 0.0f);
    }

    void setParameterValue(int paramIndex, float normalizedValue) override
    {
        juce::Logger::writeToLog(
            "LoFiEffect::setParameterValue - Index: " +
            juce::String(paramIndex) + ", Value: " + juce::String(normalizedValue));

        try {
            switch (paramIndex) {
                case 0: // BitDepth parameter
                    {
                        // Convert normalized value (0-1) to BitDepth enum index (0-3)
                        int enumIndex = static_cast<int>(normalizedValue * 3.0f);
                        switch (enumIndex) {
                            case 0: bitDepth = -1; break; // OFF
                            case 1: bitDepth = 8; break;  // 8-bit
                            case 2: bitDepth = 3; break;  // 3-bit
                            case 3: bitDepth = 1; break;  // 1-bit
                            default: bitDepth = -1; break; // Default to OFF
                        }
                        juce::Logger::writeToLog("BitDepth set to: " + (bitDepth == -1 ? juce::String("OFF") : juce::String(bitDepth)));
                    }
                    break;
                    
                case 1: // SampleRate parameter
                    {
                        // Convert normalized value (0-1) to SampleRate enum index (0-5)
                        int enumIndex = static_cast<int>(normalizedValue * 5.0f);
                        switch (enumIndex) {
                            case 0: sampleRateFactor = 1.0f; break;    // OFF
                            case 1: sampleRateFactor = 0.5f; break;    // 1/2
                            case 2: sampleRateFactor = 0.25f; break;   // 1/4
                            case 3: sampleRateFactor = 0.125f; break;  // 1/8
                            case 4: sampleRateFactor = 0.0625f; break; // 1/16
                            case 5: sampleRateFactor = 0.03125f; break;// 1/32
                            default: sampleRateFactor = 1.0f; break;   // Default to OFF
                        }
                        updateReductionInterval();
                        juce::Logger::writeToLog("SampleRate factor set to: " + juce::String(sampleRateFactor));
                    }
                    break;
                    
                case 2: // Balance parameter
                    balance = normalizedValue * 100.0f; // Convert 0-1 to 0-100
                    juce::Logger::writeToLog("Balance set to: " + juce::String(balance) + "%");
                    break;
                    
                default:
                    juce::Logger::writeToLog("WARNING: Unknown parameter index: " + juce::String(paramIndex));
                    return;
            }

            juce::Logger::writeToLog(
                "LoFiEffect::setParameterValue - END - Successfully set parameter");
        } catch (std::exception& e) {
            juce::Logger::writeToLog("ERROR in setParameterValue: " + juce::String(e.what()));
        }
    }

    float getParameterValue(int paramIndex) const override
    {
        switch (paramIndex) {
            case 0: // BitDepth parameter
                {
                    // Convert BitDepth to normalized value (0-1)
                    if (bitDepth == -1) return 0.0f; // OFF
                    if (bitDepth == 8) return 0.33f; // 8-bit
                    if (bitDepth == 3) return 0.67f; // 3-bit
                    if (bitDepth == 1) return 1.0f;  // 1-bit
                    return 0.0f; // Default to OFF
                }
                
            case 1: // SampleRate parameter
                {
                    // Convert SampleRate factor to normalized value (0-1)
                    if (sampleRateFactor >= 1.0f) return 0.0f;     // OFF
                    if (sampleRateFactor == 0.5f) return 0.2f;     // 1/2
                    if (sampleRateFactor == 0.25f) return 0.4f;    // 1/4
                    if (sampleRateFactor == 0.125f) return 0.6f;   // 1/8
                    if (sampleRateFactor == 0.0625f) return 0.8f;  // 1/16
                    if (sampleRateFactor == 0.03125f) return 1.0f; // 1/32
                    return 0.0f; // Default to OFF
                }
                
            case 2: // Balance parameter
                return balance / 100.0f; // Convert from 0-100 to 0-1
                
            default:
                return 0.0f;
        }
    }

    void processTrackBlock(const juce::AudioBuffer<float>& inputBuffer,
        juce::AudioBuffer<float>& outputBuffer,
        int numSamples,
        int trackPlayPosition,
        int loopLengthInSamples,
        double samplesPerBeat,
        const juce::AudioPlayHead::CurrentPositionInfo& posInfo) override {};
    void updateTempo(double bpm, double sampleRate, int loopLength) override {};

private:
    void parameterChanged(const juce::String& parameterID, float newValue) override
    {
        juce::Logger::writeToLog(
            "LoFiEffect::parameterChanged - ID: " + parameterID +
            ", Value: " + juce::String(newValue));

        if (parameterID == "BitDepth")
        {
            // Convert enum index to bit depth value
            int enumIndex = static_cast<int>(newValue);
            switch (enumIndex) {
                case 0: bitDepth = -1; break; // OFF
                case 1: bitDepth = 8; break;  // 8-bit
                case 2: bitDepth = 3; break;  // 3-bit
                case 3: bitDepth = 1; break;  // 1-bit
                default: bitDepth = -1; break; // Default to OFF
            }
        }
        else if (parameterID == "SampleRate")
        {
            // Convert enum index to sample rate factor
            int enumIndex = static_cast<int>(newValue);
            switch (enumIndex) {
                case 0: sampleRateFactor = 1.0f; break;    // OFF
                case 1: sampleRateFactor = 0.5f; break;    // 1/2
                case 2: sampleRateFactor = 0.25f; break;   // 1/4
                case 3: sampleRateFactor = 0.125f; break;  // 1/8
                case 4: sampleRateFactor = 0.0625f; break; // 1/16
                case 5: sampleRateFactor = 0.03125f; break;// 1/32
                default: sampleRateFactor = 1.0f; break;   // Default to OFF
            }
            updateReductionInterval();
        }
        else if (parameterID == "Balance")
        {
            balance = newValue;
        }
    }

    void updateLocalValues()
    {
        // Safely update cached values from atomic parameters with null checks
        if (bitDepthParam) {
            int enumIndex = static_cast<int>(*bitDepthParam);
            switch (enumIndex) {
                case 0: bitDepth = -1; break; // OFF
                case 1: bitDepth = 8; break;  // 8-bit
                case 2: bitDepth = 3; break;  // 3-bit
                case 3: bitDepth = 1; break;  // 1-bit
                default: bitDepth = -1; break; // Default to OFF
            }
        }
        
        if (sampleRateParam) {
            int enumIndex = static_cast<int>(*sampleRateParam);
            switch (enumIndex) {
                case 0: sampleRateFactor = 1.0f; break;    // OFF
                case 1: sampleRateFactor = 0.5f; break;    // 1/2
                case 2: sampleRateFactor = 0.25f; break;   // 1/4
                case 3: sampleRateFactor = 0.125f; break;  // 1/8
                case 4: sampleRateFactor = 0.0625f; break; // 1/16
                case 5: sampleRateFactor = 0.03125f; break;// 1/32
                default: sampleRateFactor = 1.0f; break;   // Default to OFF
            }
            updateReductionInterval();
        }
        
        if (balanceParam) balance = *balanceParam;
    }
    
    void updateReductionInterval()
    {
        // Calculate reduction interval based on sample rate factor
        reductionInterval = (sampleRateFactor >= 1.0f) ? 1 : static_cast<int>(1.0f / sampleRateFactor);
        if (reductionInterval < 1) reductionInterval = 1; // Safety check
        
        juce::Logger::writeToLog("Sample rate reduction interval updated: " + juce::String(reductionInterval));
    }

    // Parameter pointers
    std::atomic<float>* bitDepthParam = nullptr;
    std::atomic<float>* sampleRateParam = nullptr;
    std::atomic<float>* balanceParam = nullptr;

    // Parameter values
    double sampleRate = 44100.0;
    int numChannels = 2;
    int bitDepth = -1;               // -1 means OFF, otherwise 8, 3, or 1
    float sampleRateFactor = 1.0f;   // 1.0 means OFF, otherwise 0.5, 0.25, etc.
    float balance = 50.0f;           // 0-100 range

    // Internal state for sample rate reduction
    int sampleCounter = 0;
    int reductionInterval = 1;
    std::vector<float> lastSampleValues;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LoFiEffect);
};

} // namespace VirtualLoopStationEffects