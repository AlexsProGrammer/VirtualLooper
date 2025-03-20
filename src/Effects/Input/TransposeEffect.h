#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"

namespace VirtualLoopStationEffects
{

/**
 * @brief Transpose Effect.
 * Transposes the pitch of the input signal by semitones.
 *
 * @parameters
 * - Semitones: Number of semitones to transpose (-24 to +24).
 * - FormantCorrection: Formant correction amount (0 - 1).
 * - DryWet: Dry/Wet mix (0 - 1).
 *
 * @usage
 * Use this effect to transpose the pitch of input signals.
 */
class TransposeEffect : public BaseEffect
{
public:
    TransposeEffect(juce::AudioProcessorValueTreeState& apvts)
        : BaseEffect(apvts)
    {
        // Store parameter pointers - don't copy atomic values
        semitonesParam = processorState.getRawParameterValue("TransposeSemitones");
        formantCorrectionParam = processorState.getRawParameterValue("TransposeFormantCorrection");
        dryWetParam = processorState.getRawParameterValue("TransposeDryWet");
        
        // Initialize cached values with null checks
        updateLocalValues();
        
        // Register parameter listeners
        processorState.addParameterListener("TransposeSemitones", this);
        processorState.addParameterListener("TransposeFormantCorrection", this);
        processorState.addParameterListener("TransposeDryWet", this);
        
        juce::Logger::writeToLog("TransposeEffect initialized");
    }
    
    ~TransposeEffect() override = default;

    void prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn) override
    {
        sampleRate = sampleRateIn;
        numChannels = numChannelsIn;
        
        juce::Logger::writeToLog("TransposeEffect::prepareToPlay - sampleRate: " + 
                               juce::String(sampleRate) + ", channels: " + 
                               juce::String(numChannels));
        
        // Initialize delay buffer for pitch shifting
        const int bufferSize = static_cast<int>(sampleRate * 2.0); // 2 seconds max
        delayBuffer.setSize(numChannels, bufferSize);
        delayBuffer.clear();
        
        // Initialize vector sizes before reset
        writePos = 0;
        readPos.resize(numChannels, 0.0f);
        
        // Initialize crossfade parameters
        crossfadeLength = static_cast<int>(sampleRate * 0.005); // 5ms crossfade
        crossfadePos.resize(numChannels, 0);
        isCrossfading.resize(numChannels, false);
        crossfadeStartPos.resize(numChannels, 0); // This was missing!
        
        // Reset the state
        reset();
    }
    
    void processBlock(juce::AudioBuffer<float>& buffer) override
    {
        // Make a copy of the input for dry/wet mixing
        juce::AudioBuffer<float> dryBuffer;
        if (dryWetMixValue < 1.0f)
        {
            dryBuffer.makeCopyOf(buffer);
        }
        
        // Calculate pitch ratio based on semitones
        // The formula is ratio = 2^(n/12) where n is the number of semitones
        float pitchRatio = std::pow(2.0f, semitonesValue / 12.0f);
        
        // Process each channel
        for (int channel = 0; channel < buffer.getNumChannels() && channel < numChannels; ++channel)
        {
            auto* channelData = buffer.getWritePointer(channel);
            
            // Process each sample
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                // Store input sample in delay buffer
                delayBuffer.setSample(channel, writePos, channelData[sample]);
                
                // Calculate read position for pitch shifting
                float currentReadPos = readPos[channel];
                
                // Read from delay buffer with linear interpolation
                float outputSample = 0.0f;
                int readPosInt = static_cast<int>(currentReadPos);
                float readPosFrac = currentReadPos - readPosInt;
                
                if (readPosInt < delayBuffer.getNumSamples() - 1)
                {
                    float sample1 = delayBuffer.getSample(channel, readPosInt);
                    float sample2 = delayBuffer.getSample(channel, readPosInt + 1);
                    outputSample = sample1 + readPosFrac * (sample2 - sample1);
                }
                
                // Apply crossfading if needed
                if (isCrossfading[channel])
                {
                    float fadePos = static_cast<float>(crossfadePos[channel]) / crossfadeLength;
                    // Linear crossfade
                    outputSample = outputSample * fadePos + 
                                  delayBuffer.getSample(channel, crossfadeStartPos[channel]) * (1.0f - fadePos);
                    
                    crossfadePos[channel]++;
                    if (crossfadePos[channel] >= crossfadeLength)
                    {
                        isCrossfading[channel] = false;
                    }
                }
                
                // Apply formant correction (simplified)
                if (formantCorrectionValue > 0.0f)
                {
                    // Simple high-shelf filter approximation
                    // In a real implementation, you'd use a more sophisticated formant correction approach
                    // This is just to demonstrate the concept
                    float formantAdjust = 1.0f - (formantCorrectionValue * 0.5f * (1.0f - (1.0f / pitchRatio)));
                    if (formantAdjust < 0.5f) formantAdjust = 0.5f;
                    if (formantAdjust > 2.0f) formantAdjust = 2.0f;
                    
                    // Very basic spectral tilt adjustment
                    highFreqContent = 0.95f * highFreqContent + 0.05f * outputSample;
                    outputSample = outputSample - formantAdjust * highFreqContent;
                }
                
                // Update read position
                currentReadPos += pitchRatio;
                
                // Handle buffer wrap-around and crossfading
                if (currentReadPos >= delayBuffer.getNumSamples() - crossfadeLength)
                {
                    // Start crossfade
                    crossfadeStartPos[channel] = static_cast<int>(currentReadPos);
                    crossfadePos[channel] = 0;
                    isCrossfading[channel] = true;
                    
                    // Reset read position to avoid buffer overrun
                    currentReadPos = 0.0f;
                }
                
                readPos[channel] = currentReadPos;
                
                // Apply the transposed sample to output
                channelData[sample] = outputSample;
            }
        }
        
        // Increment write position with wrap-around
        writePos = (writePos + buffer.getNumSamples()) % delayBuffer.getNumSamples();
        
        // Apply dry/wet mix
        if (dryWetMixValue < 1.0f)
        {
            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            {
                float* wetData = buffer.getWritePointer(channel);
                const float* dryData = dryBuffer.getReadPointer(channel);
                
                for (int i = 0; i < buffer.getNumSamples(); ++i)
                {
                    wetData[i] = dryData[i] * (1.0f - dryWetMixValue) + wetData[i] * dryWetMixValue;
                }
            }
        }
    }
    
    void reset() override
    {
        // Clear delay buffer
        delayBuffer.clear();
        
        // Reset read positions (with bounds check)
        for (size_t i = 0; i < readPos.size(); ++i)
        {
            readPos[i] = 0.0f;
        }
        
        // Reset crossfade state (with bounds check)
        for (size_t i = 0; i < crossfadePos.size() && i < isCrossfading.size() && i < crossfadeStartPos.size(); ++i)
        {
            crossfadePos[i] = 0;
            isCrossfading[i] = false;
            crossfadeStartPos[i] = 0;
        }
        
        // Reset write position
        writePos = 0;
        
        // Reset formant correction
        highFreqContent = 0.0f;
    }

    void setParameterValue(int paramIndex, float normalizedValue) override
    {
        juce::Logger::writeToLog(
            "TransposeEffect::setParameterValue - Index: " +
            juce::String(paramIndex) + ", Value: " + juce::String(normalizedValue));

        try {
            if (paramIndex == 0) {
                // Semitones: -24 to 24
                semitonesValue = static_cast<int>(normalizedValue * 48.0f) - 24;
                juce::Logger::writeToLog("Semitones set to: " + juce::String(semitonesValue));
            } else if (paramIndex == 1) {
                // FormantCorrection: 0.0 to 1.0
                formantCorrectionValue = normalizedValue;
                juce::Logger::writeToLog("FormantCorrection set to: " + juce::String(formantCorrectionValue));
            } else if (paramIndex == 2) {
                // DryWet: 0.0 to 1.0
                dryWetMixValue = normalizedValue;
                juce::Logger::writeToLog("DryWet mix set to: " + juce::String(dryWetMixValue));
            } else {
                juce::Logger::writeToLog("WARNING: Unknown parameter index: " + juce::String(paramIndex));
                return;
            }

            juce::Logger::writeToLog(
                "TransposeEffect::setParameterValue - END - Successfully set parameter");
        } catch (std::exception& e) {
            juce::Logger::writeToLog("ERROR in setParameterValue: " + juce::String(e.what()));
        }
    }

    float getParameterValue(int paramIndex) const override
    {
        switch (paramIndex)
        {
            case 0: return static_cast<float>(semitonesValue + 24) / 48.0f; // Convert from -24-24 to 0-1
            case 1: return formantCorrectionValue; // Already in range 0-1
            case 2: return dryWetMixValue; // Already in range 0-1
            default: return 0.0f;
        }
    }

private:
    void parameterChanged(const juce::String& parameterID, float newValue) override
    {
        juce::Logger::writeToLog(
            "TransposeEffect::parameterChanged - ID: " + parameterID +
            ", Value: " + juce::String(newValue));

        if (parameterID == "TransposeSemitones")
        {
            semitonesValue = static_cast<int>(newValue);
        }
        else if (parameterID == "TransposeFormantCorrection")
        {
            formantCorrectionValue = newValue;
        }
        else if (parameterID == "TransposeDryWet")
        {
            dryWetMixValue = newValue;
        }
    }

    void updateLocalValues()
    {
        // Safely update local cached values from atomic parameters with null checks
        if (semitonesParam) semitonesValue = static_cast<int>(*semitonesParam);
        if (formantCorrectionParam) formantCorrectionValue = *formantCorrectionParam;
        if (dryWetParam) dryWetMixValue = *dryWetParam;
    }

    // Parameter pointers
    std::atomic<float>* semitonesParam = nullptr;
    std::atomic<float>* formantCorrectionParam = nullptr;
    std::atomic<float>* dryWetParam = nullptr;

    // Parameter values
    double sampleRate = 44100.0;
    int numChannels = 2;
    int semitonesValue = 0;
    float formantCorrectionValue = 0.5f;
    float dryWetMixValue = 0.0f;

    // Internal state for pitch shifting
    juce::AudioBuffer<float> delayBuffer;
    int writePos = 0;
    std::vector<float> readPos;
    
    // Crossfading to avoid clicks
    std::vector<int> crossfadePos;
    std::vector<int> crossfadeStartPos; // Make sure we declare this!
    std::vector<bool> isCrossfading;
    int crossfadeLength = 0;
    
    // Formant correction
    float highFreqContent = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TransposeEffect)
};

} // namespace VirtualLoopStationEffects