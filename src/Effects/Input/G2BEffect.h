#pragma once

#include <JuceHeader.h>
#include <cmath>
#include "../BaseEffect.h"

namespace VirtualLoopStationEffects
{

/**
 * @brief Guitar to Bass (G2B) Effect.
 * Transforms guitar audio to sound like a bass by pitch shifting and filtering.
 *
 * @parameters
 * - OctaveShift: Number of octaves to shift down (-2 to 0).
 * - SemitoneShift: Fine-tune semitone shift (-12 to +12).
 * - FormantCorrection: Formant correction amount (0 - 1, placeholder for future implementation).
 * - DryWet: Dry/Wet mix (0 - 1).
 *
 * @usage
 * Apply to guitar input to create bass guitar sounds.
 */
class G2BEffect : public BaseEffect
{
public:
    G2BEffect(juce::AudioProcessorValueTreeState& apvts)
        : BaseEffect(apvts)
    {
        // Store parameter pointers - don't copy atomic values
        octaveShiftParam = processorState.getRawParameterValue("G2BOctaveShift");
        semitoneShiftParam = processorState.getRawParameterValue("G2BSemitoneShift");
        formantCorrectionParam = processorState.getRawParameterValue("G2BFormantCorrection");
        dryWetParam = processorState.getRawParameterValue("G2BDryWet");
        
        // Initialize cached values with null checks
        updateLocalValues();
        
        // Register parameter listeners
        processorState.addParameterListener("G2BOctaveShift", this);
        processorState.addParameterListener("G2BSemitoneShift", this);
        processorState.addParameterListener("G2BFormantCorrection", this);
        processorState.addParameterListener("G2BDryWet", this);
    }
    
    ~G2BEffect() override = default;

    void prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn) override
    {
        sampleRate = sampleRateIn;
        numChannels = numChannelsIn;
        
        juce::Logger::writeToLog("G2BEffect::prepareToPlay - sampleRate: " + 
                                juce::String(sampleRate) + ", channels: " + 
                                juce::String(numChannels));
        
        // Initialize pitch shifter
        const int maxDelayLength = static_cast<int>(sampleRate * 2.0); // 2 seconds max delay
        delayBuffer.setSize(numChannels, maxDelayLength);
        delayBuffer.clear();
        
        // Initialize filters - one per channel
        lowpassFilters.clear();
        for (int ch = 0; ch < numChannels; ++ch)
        {
            lowpassFilters.push_back(std::make_unique<juce::IIRFilter>());
        }
        
        // Update filters with current settings
        updateFilters();
        
        // Clear processing state
        writePos = 0;
        readPos.resize(numChannels, 0.0f);
        
        reset();
    }
    
    void processBlock(juce::AudioBuffer<float>& buffer) override
    {
        // Make a copy of the input for dry/wet mixing
        juce::AudioBuffer<float> dryBuffer;
        if (dryWetMix < 1.0f)
        {
            dryBuffer.makeCopyOf(buffer);
        }
        
        // Calculate pitch shift related values
        // Combine octave and semitone shift to get total semitones
        int totalSemitones = (octaveShift * 12) + semitoneShift;
        float pitchRatio = std::pow(2.0f, totalSemitones / 12.0f);
        
        // Process each channel
        for (int channel = 0; channel < buffer.getNumChannels() && channel < numChannels; ++channel)
        {
            float* channelData = buffer.getWritePointer(channel);
            
            // Process each sample
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                // Get the input sample
                float inputSample = channelData[sample];
                
                // Store in delay buffer
                delayBuffer.setSample(channel, writePos, inputSample);
                
                // Calculate read position for pitch shifting
                float currentReadPos = readPos[channel];
                
                // Read from delay buffer with linear interpolation
                float delayedSample = 0.0f;
                int readPosInt = static_cast<int>(currentReadPos);
                float readPosFrac = currentReadPos - readPosInt;
                
                if (readPosInt < delayBuffer.getNumSamples() - 1)
                {
                    float sample1 = delayBuffer.getSample(channel, readPosInt);
                    float sample2 = delayBuffer.getSample(channel, readPosInt + 1);
                    delayedSample = sample1 + readPosFrac * (sample2 - sample1);
                }
                
                // Apply low-pass filter for bass-like tone shaping
                if (channel < lowpassFilters.size() && lowpassFilters[channel])
                {
                    delayedSample = lowpassFilters[channel]->processSingleSampleRaw(delayedSample);
                }
                
                // Update pitch-shifted read position
                currentReadPos += pitchRatio;
                if (currentReadPos >= delayBuffer.getNumSamples() - 2)
                {
                    // Reset read position if we're too close to the write position
                    // This creates a "timbral discontinuity" but prevents delay buffer overrun
                    currentReadPos = 0.0f;
                }
                readPos[channel] = currentReadPos;
                
                // Apply the pitch-shifted sample to output
                channelData[sample] = delayedSample;
            }
        }
        
        // Update write position
        writePos = (writePos + buffer.getNumSamples()) % delayBuffer.getNumSamples();
        
        // Apply dry/wet mix
        if (dryWetMix < 1.0f)
        {
            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            {
                float* wetData = buffer.getWritePointer(channel);
                const float* dryData = dryBuffer.getReadPointer(channel);
                
                for (int i = 0; i < buffer.getNumSamples(); ++i)
                {
                    wetData[i] = dryData[i] * (1.0f - dryWetMix) + wetData[i] * dryWetMix;
                }
            }
        }
    }
    
    void reset() override
    {
        // Clear delay buffer
        delayBuffer.clear();
        
        // Reset read positions
        for (auto& pos : readPos)
        {
            pos = 0.0f;
        }
        
        // Reset write position
        writePos = 0;
        
        // Reset filters
        for (auto& filter : lowpassFilters)
        {
            if (filter)
                filter->reset();
        }
    }

    void setParameterValue(int paramIndex, float normalizedValue) override
    {
        juce::Logger::writeToLog(
            "G2BEffect::setParameterValue - Index: " +
            juce::String(paramIndex) + ", Value: " + juce::String(normalizedValue));

        try {
            if (paramIndex == 0) {
                // OctaveShift: -2 to 0
                octaveShift = static_cast<int>(normalizedValue * 2.0f) - 2;
                juce::Logger::writeToLog("OctaveShift set to: " + juce::String(octaveShift));
            } else if (paramIndex == 1) {
                // SemitoneShift: -12 to 12
                semitoneShift = static_cast<int>(normalizedValue * 24.0f) - 12;
                juce::Logger::writeToLog("SemitoneShift set to: " + juce::String(semitoneShift));
            } else if (paramIndex == 2) {
                // FormantCorrection: 0 to 1 (currently not fully implemented)
                formantCorrection = normalizedValue;
                juce::Logger::writeToLog("FormantCorrection set to: " + juce::String(formantCorrection));
            } else if (paramIndex == 3) {
                // DryWet: 0 to 1
                dryWetMix = normalizedValue;
                juce::Logger::writeToLog("DryWet mix set to: " + juce::String(dryWetMix));
            } else {
                juce::Logger::writeToLog("WARNING: Unknown parameter index: " + juce::String(paramIndex));
                return;
            }

            // Update filter cutoff based on octave shift
            updateFilters();

            juce::Logger::writeToLog(
                "G2BEffect::setParameterValue - END - Successfully set parameter");
        } catch (std::exception& e) {
            juce::Logger::writeToLog("ERROR in setParameterValue: " + juce::String(e.what()));
        }
    }

    float getParameterValue(int paramIndex) const override
    {
        switch (paramIndex)
        {
            case 0: return static_cast<float>(octaveShift + 2) / 2.0f; // Convert from -2-0 to 0-1
            case 1: return static_cast<float>(semitoneShift + 12) / 24.0f; // Convert from -12-12 to 0-1
            case 2: return formantCorrection; // Already in range 0-1
            case 3: return dryWetMix; // Already in range 0-1
            default: return 0.0f;
        }
    }

private:
    void parameterChanged(const juce::String& parameterID, float newValue) override
    {
        juce::Logger::writeToLog(
            "G2BEffect::parameterChanged - ID: " + parameterID +
            ", Value: " + juce::String(newValue));

        if (parameterID == "G2BOctaveShift")
        {
            octaveShift = static_cast<int>(newValue);
            updateFilters();
        }
        else if (parameterID == "G2BSemitoneShift")
        {
            semitoneShift = static_cast<int>(newValue);
        }
        else if (parameterID == "G2BFormantCorrection")
        {
            formantCorrection = newValue;
        }
        else if (parameterID == "G2BDryWet")
        {
            dryWetMix = newValue;
        }
    }

    void updateLocalValues()
    {
        // Safely update local cached values from atomic parameters with null checks
        if (octaveShiftParam) octaveShift = static_cast<int>(*octaveShiftParam);
        if (semitoneShiftParam) semitoneShift = static_cast<int>(*semitoneShiftParam);
        if (formantCorrectionParam) formantCorrection = *formantCorrectionParam;
        if (dryWetParam) dryWetMix = *dryWetParam;
        
        // Update filters based on new values
        updateFilters();
    }

    void updateFilters()
    {
        if (sampleRate <= 0.0 || lowpassFilters.empty())
            return;

        try {
            // Calculate filter cutoff frequency based on octave shift
            // Lower cutoff for deeper shifts to sound more bass-like
            float baseCutoff = 800.0f;
            float cutoffFreq = baseCutoff * std::pow(2.0f, octaveShift * 0.5f);
            
            // Limit cutoff to reasonable range
            cutoffFreq = juce::jlimit(100.0f, 2000.0f, cutoffFreq);
            
            // Apply to all filters
            juce::IIRCoefficients coeffs = juce::IIRCoefficients::makeLowPass(sampleRate, cutoffFreq, 0.7f);
            
            for (auto& filter : lowpassFilters)
            {
                if (filter)
                    filter->setCoefficients(coeffs);
            }
            
            juce::Logger::writeToLog("G2B filters updated with cutoff: " + juce::String(cutoffFreq) + " Hz");
        }
        catch (std::exception& e) {
            juce::Logger::writeToLog("ERROR updating G2B filters: " + juce::String(e.what()));
        }
    }

    // Parameter pointers
    std::atomic<float>* octaveShiftParam = nullptr;
    std::atomic<float>* semitoneShiftParam = nullptr;
    std::atomic<float>* formantCorrectionParam = nullptr;
    std::atomic<float>* dryWetParam = nullptr;

    // Local cached parameter values
    double sampleRate = 44100.0;
    int numChannels = 2;
    int octaveShift = -1;         // -2 to 0 (default -1)
    int semitoneShift = 0;        // -12 to 12
    float formantCorrection = 0.5f; // 0.0 to 1.0 (not yet fully implemented)
    float dryWetMix = 0.0f;       // 0.0 to 1.0

    // Audio processing state
    juce::AudioBuffer<float> delayBuffer;
    int writePos = 0;
    std::vector<float> readPos;
    std::vector<std::unique_ptr<juce::IIRFilter>> lowpassFilters;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(G2BEffect)
};

} // namespace VirtualLoopStationEffects