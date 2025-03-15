#include <juce_audio_processors/juce_audio_processors.h>

namespace VirtualLoopStationTrackEffects
{

/**
 * @brief Track Vinyl Flick Effect for Tracks.
 * Simulates a vinyl record scratch effect.
 *
 * @parameters
 * - ScratchSpeed: Scratch playback speed (-2 to +2, negative for reverse).
 * - ScratchDepth: Scratch intensity/depth (0 - 1).
 * - StartTrigger: Trigger button for scratch event (boolean parameter - use a button in UI).
 * - DryWet: Dry/Wet mix (0 - 1).
 *
 * @usage
 * Allows for creating vinyl scratch effects on loop tracks. Trigger scratch events using the StartTrigger parameter.
 */
class TrackVinylFlickEffect  : public juce::AudioProcessorValueTreeState::Listener
{
public:
    TrackVinylFlickEffect (juce::AudioProcessorValueTreeState& apvts);
    ~TrackVinylFlickEffect() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels) override;
    void processBlock (juce::AudioBuffer<float>& buffer) override;
    void reset() override;

    struct ParameterIDs
    {
        static juce::String ScratchSpeed;
        static juce::String ScratchDepth;
        static juce::String StartTrigger;
        static juce::String DryWet;
    };

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;

    double sampleRate = 44100.0;
    int numChannels = 2;
    float readPosition = 0.0f;
    bool isScratching = false;
    float scratchEnvelopeValue = 0.0f;

    float scratchSpeedValue = 0.5f;
    float scratchDepthValue = 0.7f;
    bool startTriggerValue = false;
    float dryWetMixValue = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAKS (TrackVinylFlickEffect)
};

//==============================================================================
// Parameter IDs - Initialize static members
juce::String TrackVinylFlickEffect::ParameterIDs::ScratchSpeed   = "TrackVinylFlickSpeed";
juce::String TrackVinylFlickEffect::ParameterIDs::ScratchDepth   = "TrackVinylFlickDepth";
juce::String TrackVinylFlickEffect::ParameterIDs::StartTrigger   = "TrackVinylFlickTrigger";
juce::String TrackVinylFlickEffect::ParameterIDs::DryWet       = "TrackVinylFlickDryWet";


//==============================================================================
TrackVinylFlickEffect::TrackVinylFlickEffect (juce::AudioProcessorValueTreeState& apvts)
{
    apvts.addParameterListener (ParameterIDs::ScratchSpeed   , this);
    apvts.addParameterListener (ParameterIDs::ScratchDepth   , this);
    apvts.addParameterListener (ParameterIDs::StartTrigger   , this);
    apvts.addParameterListener (ParameterIDs::DryWet       , this);

    scratchSpeedValue   = *apvts.getRawParameterValue(ParameterIDs::ScratchSpeed);
    scratchDepthValue   = *apvts.getRawParameterValue(ParameterIDs::ScratchDepth);
    startTriggerValue   = *apvts.getRawParameterValue(ParameterIDs::StartTrigger);
    dryWetMixValue        = *apvts.getRawParameterValue(ParameterIDs::DryWet);
}

void TrackVinylFlickEffect::prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels)
{
    this->sampleRate = sampleRate;
    this->numChannels = numChannels;
    reset();
}

void TrackVinylFlickEffect::processBlock (juce::AudioBuffer<float>& buffer)
{
    juce::AudioBuffer<float> scratchedBuffer(buffer.getNumChannels(), buffer.getNumSamples());
    scratchedBuffer.clear();

    bool currentStartTrigger = *apvts.getRawParameterValue(ParameterIDs::StartTrigger) > 0.5f; // Button parameter is float 0.0 or 1.0

    if (currentStartTrigger && !isScratching)
    {
        isScratching = true; // Start scratch on button press
        scratchEnvelopeValue = 1.0f; // Start envelope
    }
    if (!currentStartTrigger)
        isScratching = false; // Stop if button released

    if (isScratching)
    {
        // Scratch Envelope - simple linear fade-out
        scratchEnvelopeValue -= 0.01f;
        scratchEnvelopeValue = juce::jmax(0.0f, scratchEnvelopeValue);
        if (scratchEnvelopeValue == 0.0f) isScratching = false; // Auto-stop when envelope fades out (optional, you might want to control stop with button release only)
    }


    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* channelData = buffer.getReadPointer (channel);
        auto* scratchedData = scratchedBuffer.getWritePointer (channel);

        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            float inputSample = channelData[sample];
            float vinylFlickOutput = 0.0f;

            if (isScratching)
            {
                // Speed Modulation
                float speedMultiplier = 1.0f + scratchSpeedValue * scratchDepthValue * scratchEnvelopeValue;
                readPosition += speedMultiplier;
                readPosition = juce::jlimit(0.0f, (float)buffer.getNumSamples() - 1.0f, readPosition);

                int readIndex = static_cast<int>(readPosition);
                vinylFlickOutput = buffer.getSample(channel, readIndex);
            }
            else
            {
                vinylFlickOutput = inputSample; // Normal playback when not scratching
            }

            scratchedData[sample] = vinylFlickOutput;
        }
    }

    // Mix original and vinyl flicked signal
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* channelData = buffer.getWritePointer (channel);
        auto* scratchedData = scratchedBuffer.getReadPointer(channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            channelData[sample] = channelData[sample] * (1.0f - dryWetMixValue) + scratchedData[sample] * dryWetMixValue;
        }
    }
}

void TrackVinylFlickEffect::reset()
{
    readPosition = 0.0f;
    isScratching = false;
    scratchEnvelopeValue = 0.0f;
}

void TrackVinylFlickEffect::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (parameterID == ParameterIDs::ScratchSpeed)
        scratchSpeedValue = newValue;
    else if (parameterID == ParameterIDs::ScratchDepth)
        scratchDepthValue = newValue;
    else if (parameterID == ParameterIDs::StartTrigger)
        startTriggerValue = newValue > 0.5f; // Button parameter is float 0.0 or 1.0
    else if (parameterID == ParameterIDs::DryWet)
        dryWetMixValue = newValue;
}

} // namespace VirtualLoopStationTrackEffects