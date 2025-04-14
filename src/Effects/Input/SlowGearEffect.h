#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"

namespace VirtualLoopStationEffects
{

/**
 * @brief Slow Gear Effect.
 * Creates a volume swell effect, similar to a violin's attack.
 *
 * @parameters
 * - Sensitivity: Sets the effect's sensitivity to input (0-100).
 * - RiseTime: Duration of the volume swell (0-100).
 * - Level: Overall output volume (0-100).
 * - Mode: Operating mode (1 or 2).
 * - DryWet: Dry/Wet mix (0-1).
 *
 * @usage
 * Apply to input to create a slow attack effect, useful for pads or violin-like swells.
 */
class SlowGearEffect : public BaseEffect
{
public:
    SlowGearEffect(juce::AudioProcessorValueTreeState& apvts)
        : BaseEffect(apvts)
    {
        // Store parameter pointers - don't copy atomic values
        sensitivityParam = processorState.getRawParameterValue("SlowGearSensitivity");
        riseTimeParam = processorState.getRawParameterValue("SlowGearRiseTime");
        levelParam = processorState.getRawParameterValue("SlowGearLevel");
        modeParam = processorState.getRawParameterValue("SlowGearMode");
        dryWetParam = processorState.getRawParameterValue("SlowGearDryWet");
        
        // Initialize cached values with null checks
        updateLocalValues();
        
        // Register parameter listeners
        processorState.addParameterListener("SlowGearSensitivity", this);
        processorState.addParameterListener("SlowGearRiseTime", this);
        processorState.addParameterListener("SlowGearLevel", this);
        processorState.addParameterListener("SlowGearMode", this);
        processorState.addParameterListener("SlowGearDryWet", this);
        
        juce::Logger::writeToLog("SlowGearEffect initialized");
    }
    
    ~SlowGearEffect() override = default;

    void prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn) override
    {
        sampleRate = sampleRateIn;
        numChannels = numChannelsIn;
        
        juce::Logger::writeToLog("SlowGearEffect::prepareToPlay - sampleRate: " + 
                               juce::String(sampleRate) + ", channels: " + 
                               juce::String(numChannels));
        
        // Initialize envelope followers for each channel
        envelopeFollowers.clear();
        for (int ch = 0; ch < numChannels; ++ch)
        {
            envelopeFollowers.push_back(0.0f);
        }
        
        // Calculate derived values
        triggerThreshold = mapSensitivityToThreshold(sensitivity);
        riseTimeInSamples = calculateRiseTimeInSamples(riseTime, sampleRate);
        
        // Reset the effect state
        reset();
    }
    
    void processBlock(juce::AudioBuffer<float>& buffer) override
    {
        // Make a copy of the input for dry/wet mixing
        juce::AudioBuffer<float> dryBuffer;
        if (dryWetMixValue <= 1.0f)
        {
            dryBuffer.makeCopyOf(buffer);
        }
        
        // Process each channel
        for (int channel = 0; channel < buffer.getNumChannels() && channel < numChannels; ++channel)
        {
            auto* channelData = buffer.getWritePointer(channel);
            
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                float inputSample = channelData[sample];
                float outputSample = 0.0f;
                
                // Onset Detection
                bool onsetDetected = false;
                
                // Update envelope follower
                float envValue = std::abs(inputSample);
                envelopeFollowers[channel] = envelopeFollowers[channel] * 0.9f + envValue * 0.1f;
                
                if (currentMode == 1) // Mode 1: Simple threshold-based
                {
                    if (!isSwelling && std::abs(inputSample) > triggerThreshold)
                    {
                        onsetDetected = true;
                    }
                }
                else // Mode 2: Envelope-based
                {
                    if (!isSwelling && envelopeFollowers[channel] > triggerThreshold)
                    {
                        onsetDetected = true;
                    }
                }
                
                // Handle onset detection
                if (onsetDetected)
                {
                    resetSwellState();
                    isSwelling = true;
                }
                
                // Process volume swell
                if (isSwelling)
                {
                    samplesProcessedSinceTrigger++;
                    float normalizedRiseTime = static_cast<float>(samplesProcessedSinceTrigger) / riseTimeInSamples;
                    
                    if (normalizedRiseTime >= 1.0f)
                    {
                        normalizedRiseTime = 1.0f;
                        isSwelling = false;
                    }
                    
                    // Apply envelope shape based on mode
                    if (currentMode == 1)
                    {
                        // Mode 1: Linear ramp
                        currentVolumeMultiplier = normalizedRiseTime;
                    }
                    else
                    {
                        // Mode 2: Exponential curve for more natural sound
                        currentVolumeMultiplier = juce::jlimit(0.0f, 1.0f, std::pow(normalizedRiseTime, 2.0f));
                    }
                }
                
                // Apply volume swell and level
                outputSample = inputSample * currentVolumeMultiplier * (level / 100.0f);
                
                // Write the processed sample
                channelData[sample] = outputSample;
            }
        }
        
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
        // Reset envelope followers
        for (auto& follower : envelopeFollowers)
        {
            follower = 0.0f;
        }
        
        // Reset swell state
        resetSwellState();
    }

    void setParameterValue(int paramIndex, float normalizedValue) override
    {
        juce::Logger::writeToLog(
            "SlowGearEffect::setParameterValue - Index: " +
            juce::String(paramIndex) + ", Value: " + juce::String(normalizedValue));

        try {
            if (paramIndex == 0) {
                // Sensitivity: 0 to 100
                sensitivity = static_cast<int>(normalizedValue * 100.0f);
                triggerThreshold = mapSensitivityToThreshold(sensitivity);
                juce::Logger::writeToLog("Sensitivity set to: " + juce::String(sensitivity));
            } else if (paramIndex == 1) {
                // RiseTime: 0 to 100
                riseTime = static_cast<int>(normalizedValue * 100.0f);
                riseTimeInSamples = calculateRiseTimeInSamples(riseTime, sampleRate);
                juce::Logger::writeToLog("RiseTime set to: " + juce::String(riseTime));
            } else if (paramIndex == 2) {
                // Level: 0 to 100
                level = static_cast<int>(normalizedValue * 100.0f);
                juce::Logger::writeToLog("Level set to: " + juce::String(level));
            } else if (paramIndex == 3) {
                // Mode: 1 or 2
                currentMode = static_cast<int>(normalizedValue) + 1; // Convert 0-1 range to 1-2
                juce::Logger::writeToLog("Mode set to: " + juce::String(currentMode));
            } else if (paramIndex == 4) {
                // DryWet: 0.0 to 1.0
                dryWetMixValue = normalizedValue;
                juce::Logger::writeToLog("DryWet mix set to: " + juce::String(dryWetMixValue));
            } else {
                juce::Logger::writeToLog("WARNING: Unknown parameter index: " + juce::String(paramIndex));
                return;
            }

            juce::Logger::writeToLog(
                "SlowGearEffect::setParameterValue - END - Successfully set parameter");
        } catch (std::exception& e) {
            juce::Logger::writeToLog("ERROR in setParameterValue: " + juce::String(e.what()));
        }
    }

    float getParameterValue(int paramIndex) const override
    {
        switch (paramIndex)
        {
            case 0: return static_cast<float>(sensitivity) / 100.0f; // Convert from 0-100 to 0-1
            case 1: return static_cast<float>(riseTime) / 100.0f; // Convert from 0-100 to 0-1
            case 2: return static_cast<float>(level) / 100.0f; // Convert from 0-100 to 0-1
            case 3: return static_cast<float>(currentMode - 1); // Convert from 1-2 to 0-1
            case 4: return dryWetMixValue; // Already in range 0-1
            default: return 0.0f;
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
            "SlowGearEffect::parameterChanged - ID: " + parameterID +
            ", Value: " + juce::String(newValue));

        if (parameterID == "SlowGearSensitivity")
        {
            sensitivity = static_cast<int>(newValue);
            triggerThreshold = mapSensitivityToThreshold(sensitivity);
        }
        else if (parameterID == "SlowGearRiseTime")
        {
            riseTime = static_cast<int>(newValue);
            riseTimeInSamples = calculateRiseTimeInSamples(riseTime, sampleRate);
        }
        else if (parameterID == "SlowGearLevel")
        {
            level = static_cast<int>(newValue);
        }
        else if (parameterID == "SlowGearMode")
        {
            currentMode = static_cast<int>(newValue);
        }
        else if (parameterID == "SlowGearDryWet")
        {
            dryWetMixValue = newValue;
        }
    }

    void updateLocalValues()
    {
        // Safely update local cached values from atomic parameters with null checks
        if (sensitivityParam) sensitivity = static_cast<int>(*sensitivityParam);
        if (riseTimeParam) riseTime = static_cast<int>(*riseTimeParam);
        if (levelParam) level = static_cast<int>(*levelParam);
        if (modeParam) currentMode = static_cast<int>(*modeParam);
        if (dryWetParam) dryWetMixValue = *dryWetParam;
        
        // Update derived values
        triggerThreshold = mapSensitivityToThreshold(sensitivity);
        riseTimeInSamples = calculateRiseTimeInSamples(riseTime, sampleRate);
    }
    
    float mapSensitivityToThreshold(int sensitivityValue)
    {
        // Map sensitivity (0-100) to a trigger threshold value in linear amplitude
        float normalizedValue = static_cast<float>(sensitivityValue) / 100.0f;
        float dbThreshold = juce::jmap(normalizedValue, -60.0f, -6.0f); // Map to dB range
        return juce::Decibels::decibelsToGain(dbThreshold);
    }
    
    int calculateRiseTimeInSamples(int riseTimeValue, double sampleRate)
    {
        // Map rise time (0-100) to a duration in seconds and convert to samples
        float normalizedValue = static_cast<float>(riseTimeValue) / 100.0f;
        float riseDuration = mapToLogarithmic(normalizedValue, 0.01f, 2.0f); // Map to 10ms - 2s
        return static_cast<int>(riseDuration * sampleRate);
    }
    
    float mapToLogarithmic(float value, float minLog, float maxLog)
    {
        // Ensure value is within the 0-1 range
        value = juce::jlimit(0.0f, 1.0f, value);
        
        // Calculate the logarithmic range (in log10 scale)
        float logMin = std::log10(minLog);
        float logMax = std::log10(maxLog);
        float logRange = logMax - logMin;
        
        // Map the linear value to a logarithmic scale
        float logValue = std::pow(10.0f, logMin + value * logRange);
        
        return logValue;
    }
    
    void resetSwellState()
    {
        currentVolumeMultiplier = 0.0f;
        samplesProcessedSinceTrigger = 0;
        isSwelling = false;
    }

    // Parameter pointers
    std::atomic<float>* sensitivityParam = nullptr;
    std::atomic<float>* riseTimeParam = nullptr;
    std::atomic<float>* levelParam = nullptr;
    std::atomic<float>* modeParam = nullptr;
    std::atomic<float>* dryWetParam = nullptr;

    // Parameter values
    double sampleRate = 44100.0;
    int numChannels = 2;
    int sensitivity = 50;       // 0-100
    int riseTime = 50;          // 0-100
    int level = 50;             // 0-100
    int currentMode = 2;        // 1 or 2
    float dryWetMixValue = 0.0f; // 0.0-1.0

    // Internal state
    std::vector<float> envelopeFollowers;
    float triggerThreshold = 0.01f;       // Linear amplitude threshold
    float currentVolumeMultiplier = 0.0f; // Current volume envelope
    int riseTimeInSamples = 0;            // Rise time in samples
    int samplesProcessedSinceTrigger = 0; // Counter for tracking swell
    bool isSwelling = false;              // Is a swell currently in progress

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SlowGearEffect)
};

} // namespace VirtualLoopStationEffects