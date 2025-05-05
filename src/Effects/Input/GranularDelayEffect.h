#pragma once

#include <JuceHeader.h>
#include <cmath>
#include <queue>
#include <vector>
#include "../BaseEffect.h"

namespace VirtualLoopStationEffects {

/**
 * @brief Granular Delay Effect.
 * Repeats short portions of the input sound, giving it a buzzy character or producing the effect of playing a roll.
 * This effect emulates the granular delay found in the RC-505 Loop Station, known for its unique textural and rhythmic capabilities.
 *
 * @parameters
 * - Time: Sets the spacing or interval between the start of each grain repetition (0-100).
 * - Feedback: Determines the length or duration of each individual grain that is repeated (0-100).
 * - E.Level: Controls the output volume or mix level of the granular delay effect (0.0-1.0).
 */
class GranularDelayEffect : public BaseEffect
{
public:
    GranularDelayEffect(juce::AudioProcessorValueTreeState& apvts)
        : BaseEffect(apvts)
    {
        // Store parameter pointers - don't copy atomic values
        timeParam = processorState.getRawParameterValue("GranularDelayTime");
        feedbackParam = processorState.getRawParameterValue("GranularDelayFeedback");
        effectLevelParam = processorState.getRawParameterValue("GranularDelayEffectLevel");
        
        // Initialize cached values with null checks
        updateLocalValues();
        
        // Register parameter listeners
        processorState.addParameterListener("GranularDelayTime", this);
        processorState.addParameterListener("GranularDelayFeedback", this);
        processorState.addParameterListener("GranularDelayEffectLevel", this);
        
        juce::Logger::writeToLog("GranularDelayEffect initialized");
    }
    
    ~GranularDelayEffect() override = default;

    void prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn) override
    {
        sampleRate = sampleRateIn;
        numChannels = numChannelsIn;
        
        juce::Logger::writeToLog("GranularDelayEffect::prepareToPlay - sampleRate: " + 
                                juce::String(sampleRate) + ", channels: " + 
                                juce::String(numChannels));
        
        // Determine a reasonable maximum delay time (e.g., 5 seconds)
        maxDelaySamples = static_cast<int>(sampleRate * 5.0);
        
        // Initialize delay buffer
        delayBuffer.setSize(numChannels, maxDelaySamples);
        delayBuffer.clear();
        
        // Initialize grain buffers
        grainBuffers.clear();
        for (int ch = 0; ch < numChannels; ++ch) {
            grainBuffers.push_back(std::vector<float>(maxDelaySamples, 0.0f));
        }
        
        writePosition = 0;
        lastGrainTime = 0;
        
        // Calculate derived values
        updateGrainParameters();
        
        // Reset the effect state
        reset();
    }

    void processBlock(juce::AudioBuffer<float>& buffer) override
    {
        const int numSamples = buffer.getNumSamples();
        
        // Make a copy of the input for dry/wet mixing
        juce::AudioBuffer<float> dryBuffer(buffer.getNumChannels(), buffer.getNumSamples());
        dryBuffer.makeCopyOf(buffer);
        
        // Clear the output buffer - we'll add grains to it
        buffer.clear();
        
        // Process each channel
        for (int channel = 0; channel < buffer.getNumChannels() && channel < numChannels; ++channel)
        {
            float* outData = buffer.getWritePointer(channel);
            const float* inData = dryBuffer.getReadPointer(channel);
            auto& grainBuffer = grainBuffers[channel];
            
            for (int sample = 0; sample < numSamples; ++sample)
            {
                // Store the input sample in grain buffer
                grainBuffer[writePosition] = inData[sample];
                
                // Check if it's time to create a new grain
                lastGrainTime++;
                if (lastGrainTime >= grainIntervalSamples)
                {
                    // Create a new grain (playback of stored audio)
                    int grainReadPos = writePosition - grainIntervalSamples;
                    if (grainReadPos < 0) grainReadPos += maxDelaySamples;
                    
                    float grainOutput = 0.0f;
                    
                    // Average samples over the grain size for a smoother sound
                    for (int i = 0; i < grainSizeSamples; ++i)
                    {
                        int pos = grainReadPos - i;
                        if (pos < 0) pos += maxDelaySamples;
                        
                        // Apply triangular envelope
                        float envelope = 1.0f - std::abs((2.0f * i / grainSizeSamples) - 1.0f);
                        grainOutput += grainBuffer[pos] * envelope;
                    }
                    
                    // Normalize and apply to output
                    if (grainSizeSamples > 0)
                        grainOutput /= grainSizeSamples;
                    
                    // Add grain to the output with feedback
                    float feedbackAmount = feedbackValue / 100.0f * 0.9f; // Limit to 90% to prevent runaway
                    grainBuffer[writePosition] += grainOutput * feedbackAmount;
                    
                    // Add to output buffer
                    outData[sample] += grainOutput;
                    
                    // Reset timer
                    lastGrainTime = 0;
                }
                
                // Advance write position
                writePosition = (writePosition + 1) % maxDelaySamples;
            }
        }
        
        // Apply dry/wet mixing using the effect level parameter
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            float* wetData = buffer.getWritePointer(channel);
            const float* dryData = dryBuffer.getReadPointer(channel);
            
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                wetData[i] = dryData[i] * (1.0f - effectLevelValue) + wetData[i] * effectLevelValue;
            }
        }
    }

    void reset() override
    {
        // Clear the delay buffer
        delayBuffer.clear();
        
        // Clear grain buffers
        for (auto& buffer : grainBuffers) {
            std::fill(buffer.begin(), buffer.end(), 0.0f);
        }
        
        // Reset positions and timers
        writePosition = 0;
        lastGrainTime = 0;
    }

    void setParameterValue(int paramIndex, float normalizedValue) override
    {
        juce::Logger::writeToLog(
            "GranularDelayEffect::setParameterValue - Index: " +
            juce::String(paramIndex) + ", Value: " + juce::String(normalizedValue));

        try {
            switch (paramIndex) {
                case 0: // Time parameter
                    timeValue = static_cast<int>(normalizedValue * 100.0f); // 0-100 range
                    updateGrainParameters();
                    juce::Logger::writeToLog("Time set to: " + juce::String(timeValue));
                    break;
                    
                case 1: // Feedback parameter
                    feedbackValue = static_cast<int>(normalizedValue * 100.0f); // 0-100 range
                    updateGrainParameters(); 
                    juce::Logger::writeToLog("Feedback set to: " + juce::String(feedbackValue));
                    break;
                    
                case 2: // Effect Level parameter
                    effectLevelValue = normalizedValue; // Already 0.0-1.0 range
                    juce::Logger::writeToLog("Effect Level set to: " + juce::String(effectLevelValue));
                    break;
                    
                default:
                    juce::Logger::writeToLog("WARNING: Unknown parameter index: " + juce::String(paramIndex));
                    return;
            }

            juce::Logger::writeToLog(
                "GranularDelayEffect::setParameterValue - END - Successfully set parameter");
        } catch (std::exception& e) {
            juce::Logger::writeToLog("ERROR in setParameterValue: " + juce::String(e.what()));
        }
    }

    float getParameterValue(int paramIndex) const override
    {
        switch (paramIndex) {
            case 0: // Time parameter
                return static_cast<float>(timeValue) / 100.0f; // Convert from 0-100 to 0-1
                
            case 1: // Feedback parameter
                return static_cast<float>(feedbackValue) / 100.0f; // Convert from 0-100 to 0-1
                
            case 2: // Effect Level parameter
                return effectLevelValue; // Already 0-1 range
                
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
            "GranularDelayEffect::parameterChanged - ID: " + parameterID +
            ", Value: " + juce::String(newValue));

        if (parameterID == "GranularDelayTime")
        {
            timeValue = static_cast<int>(newValue);
            updateGrainParameters();
        }
        else if (parameterID == "GranularDelayFeedback")
        {
            feedbackValue = static_cast<int>(newValue);
            updateGrainParameters();
        }
        else if (parameterID == "GranularDelayEffectLevel")
        {
            effectLevelValue = newValue;
        }
    }

    void updateLocalValues()
    {
        // Safely update local values from atomic parameters with null checks
        if (timeParam) timeValue = static_cast<int>(*timeParam);
        if (feedbackParam) feedbackValue = static_cast<int>(*feedbackParam);
        if (effectLevelParam) effectLevelValue = *effectLevelParam;
        
        // Update derived values
        updateGrainParameters();
    }
    
    void updateGrainParameters()
    {
        // Convert time parameter (spacing) from 0-100 to actual grain interval in samples
        // Lower time values = faster grains = smaller intervals
        float minIntervalMs = 10.0f;  // Minimum interval (dense grains)
        float maxIntervalMs = 500.0f; // Maximum interval (sparse grains)
        float intervalMs = juce::jmap(static_cast<float>(timeValue), 0.0f, 100.0f, minIntervalMs, maxIntervalMs);
        grainIntervalSamples = static_cast<int>((intervalMs / 1000.0f) * sampleRate);
        if (grainIntervalSamples < 1) grainIntervalSamples = 1;
        
        // Convert feedback parameter (grain duration) from 0-100 to actual grain size in samples
        // Higher feedback = longer grains
        float minSizeMs = 5.0f;   // Minimum grain size (choppy)
        float maxSizeMs = 100.0f; // Maximum grain size (smooth)
        float sizeMs = juce::jmap(static_cast<float>(feedbackValue), 0.0f, 100.0f, minSizeMs, maxSizeMs);
        grainSizeSamples = static_cast<int>((sizeMs / 1000.0f) * sampleRate);
        if (grainSizeSamples < 1) grainSizeSamples = 1;
        
        juce::Logger::writeToLog("Grain parameters updated: interval=" + 
                              juce::String(grainIntervalSamples) + 
                              " samples, size=" + 
                              juce::String(grainSizeSamples) + 
                              " samples");
    }

    // Parameter pointers
    std::atomic<float>* timeParam = nullptr;
    std::atomic<float>* feedbackParam = nullptr;
    std::atomic<float>* effectLevelParam = nullptr;

    // Parameter values
    int timeValue = 50;              // 0-100 range
    int feedbackValue = 70;          // 0-100 range
    float effectLevelValue = 0.5f;   // 0.0-1.0 range

    // Derived parameter values
    int grainIntervalSamples = 0;    // Interval between grains in samples
    int grainSizeSamples = 0;        // Size of each grain in samples

    // Internal state
    double sampleRate = 44100.0;
    int numChannels = 2;
    int maxDelaySamples = 44100 * 5; // 5 seconds at 44.1 kHz
    int writePosition = 0;
    int lastGrainTime = 0;

    // Audio data storage
    juce::AudioBuffer<float> delayBuffer;
    std::vector<std::vector<float>> grainBuffers;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GranularDelayEffect)
};

} // namespace VirtualLoopStationEffects