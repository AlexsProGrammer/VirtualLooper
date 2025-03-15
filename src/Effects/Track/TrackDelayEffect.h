#include <juce_audio_processors/juce_audio_processors.h>

namespace VirtualLoopStationTrackEffects
{

/**
 * @brief Track Delay Effect (Echo-like) for Tracks.
 * A simplified delay effect for track processing.
 *
 * @parameters
 * - DelayTime: Delay time in seconds (0.01s - 2s).
 * - Feedback: Delay feedback (0 - 1).
 * - DryWet: Dry/Wet mix (0 - 1).
 *
 * @usage
 * Adds echo or delay to individual loop tracks.
 */
class TrackDelayEffect  : public juce::AudioProcessorValueTreeState::Listener
{
public:
    TrackDelayEffect (juce::AudioProcessorValueTreeState& apvts);
    ~TrackDelayEffect() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels) override;
    void processBlock (juce::AudioBuffer<float>& buffer) override;
    void reset() override;

    struct ParameterIDs
    {
        static juce::String DelayTime;
        static juce::String Feedback;
        static juce::String DryWet;
    };

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;

    std::unique_ptr<juce::dsp::DelayLine<float>> delayLine;
    double sampleRate = 44100.0;
    int numChannels = 2;

    float delayTimeSecValue = 0.2f;
    float feedbackValue = 0.5f;
    float dryWetMixValue = 0.5f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAKS (TrackDelayEffect)
};

//==============================================================================
// Parameter IDs - Initialize static members
juce::String TrackDelayEffect::ParameterIDs::DelayTime    = "TrackDelayTime";
juce::String TrackDelayEffect::ParameterIDs::Feedback     = "TrackDelayFeedback";
juce::String TrackDelayEffect::ParameterIDs::DryWet       = "TrackDelayDryWet";


//==============================================================================
TrackDelayEffect::TrackDelayEffect (juce::AudioProcessorValueTreeState& apvts)
    : delayLine (std::make_unique<juce::dsp::DelayLine<float>>())
{
    apvts.addParameterListener (ParameterIDs::DelayTime   , this);
    apvts.addParameterListener (ParameterIDs::Feedback    , this);
    apvts.addParameterListener (ParameterIDs::DryWet      , this);

    delayTimeSecValue   = *apvts.getRawParameterValue(ParameterIDs::DelayTime);
    feedbackValue       = *apvts.getRawParameterValue(ParameterIDs::Feedback);
    dryWetMixValue      = *apvts.getRawParameterValue(ParameterIDs::DryWet);
}

void TrackDelayEffect::prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels)
{
    this->sampleRate = sampleRate;
    this->numChannels = numChannels;
    delayLine->setMaximumDelayInSamples (static_cast<int> (2.0 * sampleRate)); // Max 2s delay
    delayLine->prepare ({ sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) numChannels });
    reset();
}

void TrackDelayEffect::processBlock (juce::AudioBuffer<float>& buffer)
{
    delayLine->setDelay (delayTimeSecValue * sampleRate);

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* channelData = buffer.getWritePointer (channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            float inputSample = channelData[sample];
            float delayedSample = delayLine->popSample (channel);
            float delayOutput = delayedSample;

            delayLine->pushSample (channel, inputSample + delayedSample * feedbackValue);

            channelData[sample] = inputSample * (1.0f - dryWetMixValue) + delayOutput * dryWetMixValue;
        }
    }
}

void TrackDelayEffect::reset()
{
    delayLine->reset();
}

void TrackDelayEffect::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (parameterID == ParameterIDs::DelayTime)
        delayTimeSecValue = newValue;
    else if (parameterID == ParameterIDs::Feedback)
        feedbackValue = newValue;
    else if (parameterID == ParameterIDs::DryWet)
        dryWetMixValue = newValue;
}

} // namespace VirtualLoopStationTrackEffects