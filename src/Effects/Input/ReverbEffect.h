#include <juce_audio_processors/juce_audio_processors.h>

namespace VirtualLoopStationEffects
{

/**
 * @brief Reverb Effect.
 * Uses JUCE's built-in Reverb class to simulate room acoustics.
 *
 * @parameters
 * - RoomSize: Room size (0 - 1).
 * - DecayTime: Reverb decay time in seconds (0.1s - 5s).
 * - Damping: High-frequency damping (0 - 1).
 * - PreDelay: Pre-delay in milliseconds (0ms - 100ms).
 * - DryWet: Dry/Wet mix (0 - 1).
 *
 * @usage
 * Adds ambience and spatial depth to the audio signal.
 */
class ReverbEffect  : public juce::AudioProcessorValueTreeState::Listener
{
public:
    ReverbEffect (juce::AudioProcessorValueTreeState& apvts);
    ~ReverbEffect() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels) override;
    void processBlock (juce::AudioBuffer<float>& buffer) override;
    void reset() override;

    struct ParameterIDs
    {
        static juce::String RoomSize;
        static juce::String DecayTime;
        static juce::String Damping;
        static juce::String PreDelay;
        static juce::String DryWet;
    };

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;

    juce::Reverb reverbProcessor;
    std::unique_ptr<juce::dsp::DelayLine<float>> preDelayLine; // For pre-delay
    double sampleRate = 44100.0;
    int numChannels = 2;

    float roomSizeValue = 0.5f;
    float decayTimeSecValue = 1.5f;
    float dampingValue = 0.5f;
    float preDelayMsValue = 20.0f;
    float dryWetMixValue = 0.5f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAKS (ReverbEffect)
};

//==============================================================================
// Parameter IDs - Initialize static members
juce::String ReverbEffect::ParameterIDs::RoomSize   = "ReverbRoomSize";
juce::String ReverbEffect::ParameterIDs::DecayTime  = "ReverbDecayTime";
juce::String ReverbEffect::ParameterIDs::Damping    = "ReverbDamping";
juce::String ReverbEffect::ParameterIDs::PreDelay   = "ReverbPreDelay";
juce::String ReverbEffect::ParameterIDs::DryWet     = "ReverbDryWet";


//==============================================================================
ReverbEffect::ReverbEffect (juce::AudioProcessorValueTreeState& apvts)
    : preDelayLine(std::make_unique<juce::dsp::DelayLine<float>>())
{
    apvts.addParameterListener (ParameterIDs::RoomSize  , this);
    apvts.addParameterListener (ParameterIDs::DecayTime , this);
    apvts.addParameterListener (ParameterIDs::Damping   , this);
    apvts.addParameterListener (ParameterIDs::PreDelay  , this);
    apvts.addParameterListener (ParameterIDs::DryWet    , this);

    roomSizeValue   = *apvts.getRawParameterValue(ParameterIDs::RoomSize);
    decayTimeSecValue = *apvts.getRawParameterValue(ParameterIDs::DecayTime);
    dampingValue    = *apvts.getRawParameterValue(ParameterIDs::Damping);
    preDelayMsValue   = *apvts.getRawParameterValue(ParameterIDs::PreDelay);
    dryWetMixValue    = *apvts.getRawParameterValue(ParameterIDs::DryWet);
}

void ReverbEffect::prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels)
{
    this->sampleRate = sampleRate;
    this->numChannels = numChannels;
    reverbProcessor.reset();
    reverbProcessor.parameters.dryLevel = 0.0f; // Dry level handled externally
    reverbProcessor.parameters.wetLevel = 1.0f; // Reverb is always full wet internally
    reverbProcessor.prepare ({ sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) numChannels });

    preDelayLine->setMaximumDelayInSamples(static_cast<int>(0.1 * sampleRate)); // Max 100ms pre-delay
    preDelayLine->prepare ({ sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) numChannels });

    reset();
}

void ReverbEffect::processBlock (juce::AudioBuffer<float>& buffer)
{
    reverbProcessor.parameters.roomSize = roomSizeValue;
    reverbProcessor.parameters.decayTime = decayTimeSecValue;
    reverbProcessor.parameters.damping = dampingValue;

    float preDelaySamples = preDelayMsValue / 1000.0f * sampleRate;
    preDelayLine->setDelay(preDelaySamples);

    juce::AudioBuffer<float> preDelayedBuffer(buffer); // Create a copy for pre-delay processing

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* channelData = preDelayedBuffer.getWritePointer (channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            float inputSample = buffer.getSample(channel, sample);
            float delayedSample = preDelayLine->popSample(channel);
            preDelayLine->pushSample(channel, inputSample);
            channelData[sample] = delayedSample; // Pre-delayed signal in preDelayedBuffer
        }
    }

    juce::dsp::AudioBlock<float> block { preDelayedBuffer }; // Use pre-delayed buffer for reverb processing
    juce::dsp::ProcessContextReplacing<float> contextReplacing { block };
    reverbProcessor.process(contextReplacing);

    // Dry/Wet mix - blend original (buffer) with processed (preDelayedBuffer, which now contains reverb output)
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* channelData = buffer.getWritePointer (channel);
        auto* reverbData = preDelayedBuffer.getReadPointer(channel); // Reverb output is in preDelayedBuffer
        auto* originalData = buffer.getReadPointer(channel); // Get original signal for dry mix

        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            channelData[sample] = originalData[sample] * (1.0f - dryWetMixValue) + reverbData[sample] * dryWetMixValue;
        }
    }
}

void ReverbEffect::reset()
{
    reverbProcessor.reset();
    preDelayLine->reset();
}

void ReverbEffect::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (parameterID == ParameterIDs::RoomSize)
        roomSizeValue = newValue;
    else if (parameterID == ParameterIDs::DecayTime)
        decayTimeSecValue = newValue;
    else if (parameterID == ParameterIDs::Damping)
        dampingValue = newValue;
    else if (parameterID == ParameterIDs::PreDelay)
        preDelayMsValue = newValue;
    else if (parameterID == ParameterIDs::DryWet)
        dryWetMixValue = newValue;
}

} // namespace VirtualLoopStationEffects