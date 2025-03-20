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
 * - AttackTime: Volume swell attack time (0.01s - 2s).
 * - ReleaseTime: Volume swell release time (0.01s - 2s).
 * - Threshold: Input level threshold to trigger swell (-60 dB to 0 dB).
 * - DryWet: Dry/Wet mix (0 - 1).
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
        attackTimeParam = processorState.getRawParameterValue("SlowGearAttackTime");
        releaseTimeParam = processorState.getRawParameterValue("SlowGearReleaseTime");
        thresholdParam = processorState.getRawParameterValue("SlowGearThreshold");
        dryWetParam = processorState.getRawParameterValue("SlowGearDryWet");
        
        // Initialize cached values with null checks
        updateLocalValues();
        
        // Register parameter listeners
        processorState.addParameterListener("SlowGearAttackTime", this);
        processorState.addParameterListener("SlowGearReleaseTime", this);
        processorState.addParameterListener("SlowGearThreshold", this);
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
        
        // Initialize gain envelope
        gainEnvelope.reset(sampleRate, 0.01); // Start with fast response for proper initialization
        gainEnvelope.setCurrentAndTargetValue(0.0f); // Start with zero gain
        
        // Reset state variables
        isSwelling = false;
        silenceCounter = 0;
        silenceThreshold = static_cast<int>(sampleRate * 0.05); // 50ms of silence to reset
        
        // Initialize per-channel envelope followers
        envelopeFollowers.clear();
        for (int ch = 0; ch < numChannels; ++ch)
        {
            envelopeFollowers.push_back(std::make_unique<juce::SmoothedValue<float>>());
            envelopeFollowers.back()->reset(sampleRate, 0.01); // 10ms release time for envelope follower
            envelopeFollowers.back()->setCurrentAndTargetValue(0.0f);
        }
        
        // Convert threshold from dB to linear amplitude
        currentThresholdLevel = juce::Decibels::decibelsToGain(thresholdDb);
        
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
        
        // Convert threshold from dB to linear
        currentThresholdLevel = juce::Decibels::decibelsToGain(thresholdDb);
        
        // Update attack/release time
        gainEnvelope.reset(sampleRate, attackTimeSec);
        
        // Process each channel
        bool noteDetected = false;
        
        for (int channel = 0; channel < buffer.getNumChannels() && channel < numChannels; ++channel)
        {
            auto* channelData = buffer.getWritePointer(channel);
            
            // First pass: analyze the audio to detect onsets
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                float inputSample = std::abs(channelData[sample]);
                
                // Update the envelope follower for this channel
                envelopeFollowers[channel]->setTargetValue(inputSample);
                float envelopeValue = envelopeFollowers[channel]->getNextValue();
                
                // Check if we've detected a note onset
                if (!isSwelling && envelopeValue > currentThresholdLevel)
                {
                    noteDetected = true;
                    break;
                }
                
                // Check if we've reached silence
                if (isSwelling && envelopeValue < currentThresholdLevel * 0.5f)
                {
                    silenceCounter++;
                    if (silenceCounter > silenceThreshold)
                    {
                        // Reset for the next note
                        isSwelling = false;
                        silenceCounter = 0;
                        gainEnvelope.setCurrentAndTargetValue(0.0f);
                    }
                }
                else
                {
                    silenceCounter = 0;
                }
            }
            
            if (noteDetected)
            {
                // Start the volume swell
                isSwelling = true;
                silenceCounter = 0;
                gainEnvelope.setCurrentAndTargetValue(0.0f); // Reset
                gainEnvelope.setTargetValue(1.0f); // Target full volume
                noteDetected = false; // Reset for next channel
            }
            
            // Second pass: apply the volume swell
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                float inputSample = channelData[sample];
                float currentGain = gainEnvelope.getNextValue();
                
                // Apply the volume swell
                channelData[sample] = inputSample * currentGain;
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
        // Reset gain envelope
        gainEnvelope.setCurrentAndTargetValue(0.0f);
        
        // Reset envelope followers
        for (auto& follower : envelopeFollowers)
        {
            if (follower)
                follower->setCurrentAndTargetValue(0.0f);
        }
        
        // Reset state
        isSwelling = false;
        silenceCounter = 0;
    }

    void setParameterValue(int paramIndex, float normalizedValue) override
    {
        juce::Logger::writeToLog(
            "SlowGearEffect::setParameterValue - Index: " +
            juce::String(paramIndex) + ", Value: " + juce::String(normalizedValue));

        try {
            if (paramIndex == 0) {
                // AttackTime: 0.01 to 2.0 seconds
                attackTimeSec = 0.01f + normalizedValue * 1.99f;
                juce::Logger::writeToLog("AttackTime set to: " + juce::String(attackTimeSec) + "s");
            } else if (paramIndex == 1) {
                // ReleaseTime: 0.01 to 2.0 seconds (not fully implemented)
                releaseTimeSec = 0.01f + normalizedValue * 1.99f;
                juce::Logger::writeToLog("ReleaseTime set to: " + juce::String(releaseTimeSec) + "s");
            } else if (paramIndex == 2) {
                // Threshold: -60 to 0 dB
                thresholdDb = -60.0f + normalizedValue * 60.0f;
                currentThresholdLevel = juce::Decibels::decibelsToGain(thresholdDb);
                juce::Logger::writeToLog("Threshold set to: " + juce::String(thresholdDb) + "dB");
            } else if (paramIndex == 3) {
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
            case 0: return (attackTimeSec - 0.01f) / 1.99f; // Convert from 0.01-2.0 to 0-1
            case 1: return (releaseTimeSec - 0.01f) / 1.99f; // Convert from 0.01-2.0 to 0-1
            case 2: return (thresholdDb + 60.0f) / 60.0f; // Convert from -60-0 to 0-1
            case 3: return dryWetMixValue; // Already in range 0-1
            default: return 0.0f;
        }
    }

private:
    void parameterChanged(const juce::String& parameterID, float newValue) override
    {
        juce::Logger::writeToLog(
            "SlowGearEffect::parameterChanged - ID: " + parameterID +
            ", Value: " + juce::String(newValue));

        if (parameterID == "SlowGearAttackTime")
        {
            attackTimeSec = newValue;
            if (gainEnvelope.isSmoothing())
            {
                // Update the attack time while maintaining current position
                float currentValue = gainEnvelope.getCurrentValue();
                gainEnvelope.reset(sampleRate, attackTimeSec);
                gainEnvelope.setCurrentAndTargetValue(currentValue);
                gainEnvelope.setTargetValue(isSwelling ? 1.0f : 0.0f);
            }
        }
        else if (parameterID == "SlowGearReleaseTime")
        {
            releaseTimeSec = newValue;
            // Release time is used for the silence detection threshold
            silenceThreshold = static_cast<int>(sampleRate * releaseTimeSec);
        }
        else if (parameterID == "SlowGearThreshold")
        {
            thresholdDb = newValue;
            currentThresholdLevel = juce::Decibels::decibelsToGain(thresholdDb);
        }
        else if (parameterID == "SlowGearDryWet")
        {
            dryWetMixValue = newValue;
        }
    }

    void updateLocalValues()
    {
        // Safely update local cached values from atomic parameters with null checks
        if (attackTimeParam) attackTimeSec = *attackTimeParam;
        if (releaseTimeParam) releaseTimeSec = *releaseTimeParam;
        if (thresholdParam) thresholdDb = *thresholdParam;
        if (dryWetParam) dryWetMixValue = *dryWetParam;
        
        // Update computed values
        currentThresholdLevel = juce::Decibels::decibelsToGain(thresholdDb);
    }

    // Parameter pointers
    std::atomic<float>* attackTimeParam = nullptr;
    std::atomic<float>* releaseTimeParam = nullptr;
    std::atomic<float>* thresholdParam = nullptr;
    std::atomic<float>* dryWetParam = nullptr;

    // Parameter values
    double sampleRate = 44100.0;
    int numChannels = 2;
    float attackTimeSec = 0.2f;    // Default 200ms attack
    float releaseTimeSec = 0.05f;  // Default 50ms release
    float thresholdDb = -40.0f;    // Default -40dB threshold
    float dryWetMixValue = 0.0f;   // Default fully dry

    // Internal state
    juce::SmoothedValue<float> gainEnvelope;
    std::vector<std::unique_ptr<juce::SmoothedValue<float>>> envelopeFollowers;
    float currentThresholdLevel = 0.01f; // Linear amplitude threshold
    bool isSwelling = false;
    int silenceCounter = 0;
    int silenceThreshold = 2205; // Default: ~50ms at 44.1kHz

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SlowGearEffect)
};

} // namespace VirtualLoopStationEffects