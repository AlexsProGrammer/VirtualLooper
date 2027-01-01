#pragma once

#include <JuceHeader.h>
#include <memory>

#include "ParameterBank.h"
#include "ProcessContext.h"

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
     * @brief Process an audio buffer in place with full timing/routing context
     * (Plan 06, A1/A2).
     *
     * Default implementation delegates to processBlock(audio) so existing
     * effects keep working while timing/tempo/carrier effects override it to
     * consume ProcessContext directly.
     */
    virtual void process(juce::AudioBuffer<float>& audio,
                         const VirtualLooper::ProcessContext& ctx)
    {
        juce::ignoreUnused(ctx);
        processBlock(audio);
    }
    
    /**
     * @brief Process an audio block for a specific track (non-destructive).
     * Reads from inputBuffer (original track audio) and writes to outputBuffer.
     *
     * @param fullLoopBuffer Read-only buffer containing the *entire* original track loop audio.
     * @param outputBuffer Buffer to write the processed audio into.
     * @param numSamples Number of samples in the buffers.
     * @param trackPlayPosition The current playback position within the track's loop buffer.
     * @param loopLengthInSamples The total length of the track's loop buffer in samples.
     * @param samplesPerBeat The number of samples per beat at the current tempo.
     * @param posInfo Current timing information from the host/playhead. // <-- ADDED
     */
    virtual void processTrackBlock(const juce::AudioBuffer<float>& fullLoopBuffer, 
        juce::AudioBuffer<float>& outputBuffer,
        int numSamples,
        int trackPlayPosition,
        int loopLengthInSamples,
        double samplesPerBeat,
        const juce::AudioPlayHead::CurrentPositionInfo& posInfo) = 0; // <-- ADDED posInfo

    /**
     * @brief Updates the effect's internal tempo-related calculations.
     *
     * @param bpm The current tempo in beats per minute.
     * @param sampleRate The current sample rate in Hz.
     * @param loopLength The current loop length in samples (optional, might be redundant).
     */
    virtual void updateTempo(double bpm, double sampleRate, int loopLength) = 0;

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
    
    /**
     * @brief Bind this effect to its owning processor's ParameterBank (H9/C9).
     * Each EffectsProcessor owns an isolated ParameterBank storing real values.
     */
    void bindParameterBank(VirtualLooper::ParameterBank* bank,
                           VirtualLooper::EffectId id) noexcept
    {
        parameterBank = bank;
        boundEffectId = id;
    }

    VirtualLooper::ParameterBank* getParameterBank() const noexcept
    {
        return parameterBank;
    }

    VirtualLooper::EffectId getBoundEffectId() const noexcept
    {
        return boundEffectId;
    }

    float getBankParam(size_t paramIndex) const noexcept
    {
        return (parameterBank != nullptr)
                   ? parameterBank->get(boundEffectId, paramIndex)
                   : 0.0f;
    }

    int getBankParamInt(size_t paramIndex) const noexcept
    {
        return juce::roundToInt(getBankParam(paramIndex));
    }

    bool getBankParamBool(size_t paramIndex) const noexcept
    {
        return getBankParam(paramIndex) >= 0.5f;
    }

protected:
    juce::AudioProcessorValueTreeState& processorState;
    VirtualLooper::ParameterBank* parameterBank = nullptr;
    VirtualLooper::EffectId boundEffectId = VirtualLooper::EffectId::GranDelay;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BaseEffect)
};
