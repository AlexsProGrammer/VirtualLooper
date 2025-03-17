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
    
protected:
    juce::AudioProcessorValueTreeState& processorState;
    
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
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BaseEffect)
};
