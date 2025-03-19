#pragma once

#include <JuceHeader.h>
#include <cmath>
#include "../BaseEffect.h"

namespace VirtualLoopStationEffects {

/**
 * @brief LoFi Effect.
 * Degrades audio quality by reducing bit depth, sample rate, and adding noise.
 *
 * @parameters
 * - BitDepth: Target bit depth (1 - 16 bits).
 * - SampleRateReduction: Factor to reduce sample rate (0.1 - 1, 1 = no reduction).
 * - NoiseLevel: Amount of static noise (0 - 1).
 * - DryWet: Dry/Wet mix (0 - 1).
 */
class LoFiEffect : public BaseEffect {
public:
    LoFiEffect(juce::AudioProcessorValueTreeState& apvts)
        : BaseEffect(apvts) {
        bitDepthParam = processorState.getRawParameterValue("LoFiBitDepth");
        sampleRateReductionParam = processorState.getRawParameterValue("LoFiSampleRateReduction");
        noiseLevelParam = processorState.getRawParameterValue("LoFiNoiseLevel");
        dryWetParam = processorState.getRawParameterValue("LoFiDryWet");

        updateLocalValues();

        processorState.addParameterListener("LoFiBitDepth", this);
        processorState.addParameterListener("LoFiSampleRateReduction", this);
        processorState.addParameterListener("LoFiNoiseLevel", this);
        processorState.addParameterListener("LoFiDryWet", this);
    }
    
    ~LoFiEffect() override = default;

    void prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn) override {
        sampleRate = sampleRateIn;
        numChannels = numChannelsIn;
        
        juce::Logger::writeToLog("LoFiEffect::prepareToPlay - sampleRate: " + 
                                juce::String(sampleRate) + ", channels: " + 
                                juce::String(numChannels));
        
        reset();
    }

    void processBlock(juce::AudioBuffer<float>& buffer) override {
        // Make a copy of the input for dry/wet mixing
        juce::AudioBuffer<float> dryBuffer(buffer.getNumChannels(), buffer.getNumSamples());
        dryBuffer.makeCopyOf(buffer);
        
        // Calculate how many samples to skip for sample rate reduction
        int skipSamples = static_cast<int>(1.0f / sampleRateReductionFactor);
        if (skipSamples < 1) skipSamples = 1;
        
        // Calculate bit reduction quantization level
        float quantizationLevels = std::pow(2.0f, static_cast<float>(bitDepthValue)) - 1.0f;
        
        // Process each channel
        for (int channel = 0; channel < buffer.getNumChannels() && channel < numChannels; ++channel) {
            float* channelData = buffer.getWritePointer(channel);
            
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample) {
                float inputSample = channelData[sample];
                float processedSample = inputSample;
                
                // Sample rate reduction (only update the sample if we're at a multiple of skipSamples)
                if (skipSamples > 1) {
                    if (sampleCounter % skipSamples == 0) {
                        lastSampleValues[channel] = inputSample;
                    }
                    processedSample = lastSampleValues[channel];
                }
                // DBG("Test Lofi loop processBlock" << sample);
                // Bit depth reduction
                if (bitDepthValue < 16) {
                    // Scale to the range [-quantizationLevels/2, quantizationLevels/2]
                    float scaled = processedSample * (quantizationLevels / 2.0f);
                    // Round to the nearest integer (quantize)
                    scaled = std::floor(scaled + 0.5f);
                    // Scale back to [-1, 1]
                    processedSample = scaled / (quantizationLevels / 2.0f);
                }
                
                // Add noise if noise level > 0
                if (noiseLevel > 0.0f) {
                    float noise = random.nextFloat() * 2.0f - 1.0f; // Range -1 to 1
                    processedSample += noise * noiseLevel;
                }
                
                // Write the processed sample
                channelData[sample] = processedSample;
                
                // Update sample counter
                sampleCounter++;
                if (sampleCounter >= 1000000) sampleCounter = 0; // Prevent overflow
            }
        }
        juce::Logger::writeToLog("LoFiEffect::processBlock - END: drywet:" + juce::String(dryWetMix) + " noise: " + juce::String(noiseLevel) + " qantlvl: " + juce::String(quantizationLevels));
        // Apply dry/wet mix
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel) {
            float* wetData = buffer.getWritePointer(channel);
            const float* dryData = dryBuffer.getReadPointer(channel);
            
            for (int i = 0; i < buffer.getNumSamples(); ++i) {
                wetData[i] = wetData[i] * dryWetMix + dryData[i] * (1.0f - dryWetMix);
                // DBG("Test Lofi loop dryWetMix" << channel << i);
            }
        }
    }

    void reset() override {
        sampleCounter = 0;
        lastSampleValues.resize(numChannels);
        std::fill(lastSampleValues.begin(), lastSampleValues.end(), 0.0f);
        random.setSeedRandomly();
    }
    
    void setParameterValue(int paramIndex, float normalizedValue) override {
        juce::Logger::writeToLog(
            "LoFiEffect::setParameterValue - Index: " +
            juce::String(paramIndex) + ", Value: " + juce::String(normalizedValue));

        try {
            if (paramIndex == 0) {
                // BitDepth: normalized 0-1 to int 1-16
                bitDepthValue = static_cast<int>(normalizedValue * 15.0f + 1.0f);
                juce::Logger::writeToLog("BitDepth set to: " + juce::String(bitDepthValue) + " bits");
            } else if (paramIndex == 1) {
                // SampleRateReduction: normalized 0-1 to float 0.1-1.0
                sampleRateReductionFactor = normalizedValue * 0.9f + 0.1f;
                juce::Logger::writeToLog("SampleRateReduction set to: " + juce::String(sampleRateReductionFactor));
            } else if (paramIndex == 2) {
                // NoiseLevel: normalized 0-1 to float 0-1
                noiseLevel = normalizedValue;
                juce::Logger::writeToLog("NoiseLevel set to: " + juce::String(noiseLevel));
            } else if (paramIndex == 3) {
                // DryWet: normalized 0-1 to float 0-1
                dryWetMix = normalizedValue;
                juce::Logger::writeToLog("DryWet mix set to: " + juce::String(dryWetMix));
            } else {
                juce::Logger::writeToLog("WARNING: Unknown parameter index: " + juce::String(paramIndex));
                return;
            }

            juce::Logger::writeToLog(
                "LoFiEffect::setParameterValue - END - Successfully set parameter");
        } catch (std::exception& e) {
            juce::Logger::writeToLog("ERROR in setParameterValue: " + juce::String(e.what()));
        }
    }

    float getParameterValue(int paramIndex) const override {
        switch (paramIndex) {
            case 0: return static_cast<float>(bitDepthValue - 1) / 15.0f;  // Convert from 1-16 to 0-1
            case 1: return (sampleRateReductionFactor - 0.1f) / 0.9f;      // Convert from 0.1-1 to 0-1
            case 2: return noiseLevel;                                     // Already in range 0-1
            case 3: return dryWetMix;                                      // Already in range 0-1
            default: return 0.0f;
        }
    }

private:
    void parameterChanged(const juce::String& parameterID, float newValue) override {
        juce::Logger::writeToLog(
            "LoFiEffect::parameterChanged - ID: " + parameterID +
            ", Value: " + juce::String(newValue));

        if (parameterID == "LoFiBitDepth") {
            bitDepthValue = static_cast<int>(newValue);
        } else if (parameterID == "LoFiSampleRateReduction") {
            sampleRateReductionFactor = newValue;
        } else if (parameterID == "LoFiNoiseLevel") {
            noiseLevel = newValue;
        } else if (parameterID == "LoFiDryWet") {
            dryWetMix = newValue;
        }
    }

    void updateLocalValues() {
        // Update parameter values from APVTS
        if (bitDepthParam) bitDepthValue = static_cast<int>(*bitDepthParam);
        if (sampleRateReductionParam) sampleRateReductionFactor = *sampleRateReductionParam;
        if (noiseLevelParam) noiseLevel = *noiseLevelParam;
        if (dryWetParam) dryWetMix = *dryWetParam;
    }

    // Parameter pointers
    std::atomic<float>* bitDepthParam = nullptr;
    std::atomic<float>* sampleRateReductionParam = nullptr;
    std::atomic<float>* noiseLevelParam = nullptr;
    std::atomic<float>* dryWetParam = nullptr;

    // Parameter values
    double sampleRate = 44100.0;
    int numChannels = 2;
    int bitDepthValue = 8;           // 1-16 bits
    float sampleRateReductionFactor = 1.0f;  // 0.1-1.0 (1.0 = no reduction)
    float noiseLevel = 0.0f;         // 0.0-1.0
    float dryWetMix = 0.0f;          // 0.0-1.0

    // Internal state
    juce::Random random;
    int sampleCounter = 0;
    std::vector<float> lastSampleValues;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LoFiEffect);
};

} // namespace VirtualLoopStationEffects