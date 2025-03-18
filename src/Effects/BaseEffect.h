#pragma once

#include <JuceHeader.h>

/**
 * @brief Base class for all audio effects in the virtual looper
 * 
 * This provides a common interface for all effect types and handles
 * parameter value tree state listening
 */
class BaseEffect : public juce::AudioProcessorValueTreeState::Listener
{
public:
    BaseEffect(juce::AudioProcessorValueTreeState& apvts)
        : processorState(apvts) {}
    
    virtual ~BaseEffect() = default;
    
    /**
     * @brief Prepares the effect for playback
     * 
     * @param sampleRate The sample rate in Hz
     * @param samplesPerBlock Maximum number of samples in process block
     * @param numChannels Number of audio channels
     */
    virtual void prepareToPlay(double sampleRate, int samplesPerBlock, int numChannels) = 0;
    
    /**
     * @brief Process an audio buffer through this effect
     * 
     * @param buffer The audio buffer to process
     */
    virtual void processBlock(juce::AudioBuffer<float>& buffer) = 0;
    
    /**
     * @brief Reset the internal state of the effect
     */
    virtual void reset() = 0;
    
    /**
     * @brief Audio parameter change callback
     * 
     * This is called when a parameter is changed in the AudioProcessorValueTreeState.
     * Override in derived classes to handle parameter changes.
     * 
     * @param parameterID The ID of the parameter that changed
     * @param newValue The new value of the parameter
     */
    virtual void parameterChanged(const juce::String& parameterID, float newValue) override = 0;
    
    /**
     * @brief Set the value of a parameter
     * 
     * @param paramIndex The index of the parameter
     * @param normalizedValue The new value of the parameter (normalized)
     */
    virtual void setParameterValue(int paramIndex, float normalizedValue)
    {
        // Default implementation - override in subclasses if needed
        (void)paramIndex;       // Silence unused parameter warning
        (void)normalizedValue;  // Silence unused parameter warning
    }
    
    /**
     * @brief Get the value of a parameter
     * 
     * @param paramIndex The index of the parameter
     * @return The value of the parameter (normalized)
     */
    virtual float getParameterValue(int paramIndex) const
    {
        // Default implementation - override in subclasses if needed
        (void)paramIndex;  // Silence unused parameter warning
        return 0.0f;
    }
    
protected:
    juce::AudioProcessorValueTreeState& processorState;
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BaseEffect)
};
