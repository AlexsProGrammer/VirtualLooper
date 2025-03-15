#include <juce_audio_processors/juce_audio_processors.h>

namespace VirtualLoopStationEffects
{

/**
 * @brief Panning Delay Effect.
 * Stereo delay with panning between channels.
 *
 * @parameters
 * - BaseDelayTime: Base delay time in seconds (0.01s - 1s).
 * - PanAmount: Panning amount (0 - 1, 0 = no pan, 1 = full pan).
 * - Feedback: Delay feedback (0 - 1).
 * - DryWet: Dry/Wet mix (0 - 1).
 *
 * @usage
 * Creates a stereo delay effect with delay repeats panning across the stereo field.
 */
class PanningDelayEffect  : public juce::AudioProcessorValueTreeState::Listener
{
public:
    PanningDelayEffect (juce::AudioProcessorValueTreeState& apvts);
    ~PanningDelayEffect() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels) override;
    void processBlock (juce::AudioBuffer<float>& buffer) override;
    void reset() override;

    struct ParameterIDs
    {
        static juce::String BaseDelayTime;
        static juce::String PanAmount;
        static juce::String Feedback;
        static juce::String DryWet;
    };

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;

    std::unique_ptr<juce::dsp::DelayLine<float>> leftDelayLine, rightDelayLine;
    double sampleRate = 44100.0;
    int numChannels = 2;

    float baseDelayTimeSecValue = 0.1f;
    float panAmountValue = 0.5f;
    float feedbackValue = 0.5f;
    float dryWetMixValue = 0.5f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAKS (PanningDelayEffect)
};

//==============================================================================
// Parameter IDs - Initialize static members
juce::String PanningDelayEffect::ParameterIDs::BaseDelayTime = "PanningDelayBaseTime";
juce::String PanningDelayEffect::ParameterIDs::PanAmount     = "PanningDelayPanAmount";
juce::String PanningDelayEffect::ParameterIDs::Feedback      = "PanningDelayFeedback";
juce::String PanningDelayEffect::ParameterIDs::DryWet        = "PanningDelayDryWet";


//==============================================================================
PanningDelayEffect::PanningDelayEffect (juce::AudioProcessorValueTreeState& apvts)
    : leftDelayLine (std::make_unique<juce::dsp::DelayLine<float>>())
    , rightDelayLine (std::make_unique<juce::dsp::DelayLine<float>>())
{
    apvts.addParameterListener (ParameterIDs::BaseDelayTime, this);
    apvts.addParameterListener (ParameterIDs::PanAmount    , this);
    apvts.addParameterListener (ParameterIDs::Feedback     , this);
    apvts.addParameterListener (ParameterIDs::DryWet       , this);

    baseDelayTimeSecValue = *apvts.getRawParameterValue(ParameterIDs::BaseDelayTime);
    panAmountValue      = *apvts.getRawParameterValue(ParameterIDs::PanAmount);
    feedbackValue       = *apvts.getRawParameterValue(ParameterIDs::Feedback);
    dryWetMixValue        = *apvts.getRawParameterValue(ParameterIDs::DryWet);
}

void PanningDelayEffect::prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels)
{
    this->sampleRate = sampleRate;
    this->numChannels = numChannels;
    leftDelayLine->setMaximumDelayInSamples (static_cast<int> (1.0 * sampleRate)); // Max 1s delay
    rightDelayLine->setMaximumDelayInSamples (static_cast<int> (1.0 * sampleRate));
    leftDelayLine->prepare ({ sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) numChannels });
    rightDelayLine->prepare ({ sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) numChannels });
    reset();
}

void PanningDelayEffect::processBlock (juce::AudioBuffer<float>& buffer)
{
    float delayDifferenceSec = baseDelayTimeSecValue * panAmountValue * 0.5f;
    float leftDelayTimeSec = juce::jmax(0.01f, baseDelayTimeSecValue - delayDifferenceSec);
    float rightDelayTimeSec = juce::jmax(0.01f, baseDelayTimeSecValue + delayDifferenceSec);

    leftDelayLine->setDelay (leftDelayTimeSec * sampleRate);
    rightDelayLine->setDelay (rightDelayTimeSec * sampleRate);

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        float leftInputSample = buffer.getSample(0, sample); // Assuming stereo
        float rightInputSample = buffer.getSample(1, sample);

        float leftDelayedSample = leftDelayLine->popSample(0);
        float rightDelayedSample = rightDelayLine->popSample(1);

        float leftDelayOutput = leftDelayedSample;
        float rightDelayOutput = rightDelayedSample;

        leftDelayLine->pushSample (0, leftInputSample + leftDelayedSample * feedbackValue);
        rightDelayLine->pushSample (1, rightInputSample + rightDelayedSample * feedbackValue);

        buffer.setSample(0, sample, leftInputSample * (1.0f - dryWetMixValue) + leftDelayOutput * dryWetMixValue);
        buffer.setSample(1, sample, rightInputSample * (1.0f - dryWetMixValue) + rightDelayOutput * dryWetMixValue);
    }
}

void PanningDelayEffect::reset()
{
    leftDelayLine->reset();
    rightDelayLine->reset();
}

void PanningDelayEffect::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (parameterID == ParameterIDs::BaseDelayTime)
        baseDelayTimeSecValue = newValue;
    else if (parameterID == ParameterIDs::PanAmount)
        panAmountValue = newValue;
    else if (parameterID == ParameterIDs::Feedback)
        feedbackValue = newValue;
    else if (parameterID == ParameterIDs::DryWet)
        dryWetMixValue = newValue;
}

} // namespace VirtualLoopStationEffects