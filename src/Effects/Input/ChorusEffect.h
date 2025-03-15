#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>

namespace VirtualLoopStationEffects
{

/**
 * @brief Chorus Effect.
 * Creates a chorus effect by duplicating and modulating the audio signal.
 *
 * @parameters
 * - Depth: Modulation depth (0 - 1).
 * - Rate: Modulation rate in Hz (0.1Hz - 5Hz).
 * - DelayTime: Base delay time in milliseconds (5ms - 30ms).
 * - Feedback: Chorus feedback (0 - 1).
 * - Voices: Number of chorus voices/stages (1 - 4).
 * - StereoSpread: Stereo spread amount (0 - 1).
 * - DryWet: Dry/Wet mix (0 - 1).
 *
 * @usage
 * Adds richness and thickness to the sound, simulating multiple voices or instruments.
 */
class ChorusEffect  : public juce::AudioProcessorValueTreeState::Listener
{
public:
    ChorusEffect (juce::AudioProcessorValueTreeState& apvts);
    ~ChorusEffect() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels) override;
    void processBlock (juce::AudioBuffer<float>& buffer) override;
    void reset() override;

    struct ParameterIDs
    {
        static juce::String Depth;
        static juce::String Rate;
        static juce::String DelayTime;
        static juce::String Feedback;
        static juce::String Voices;
        static juce::String StereoSpread;
        static juce::String DryWet;
    };

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;

    std::vector<std::unique_ptr<juce::dsp::DelayLine<float>>> delayLines;
    std::vector<std::unique_ptr<juce::dsp::Oscillator<float>>> lfos;
    double sampleRate = 44100.0;
    int numChannels = 2;
    int numVoices = 2; // Default 2 voices

    float depthValue = 0.5f;
    float rateValueHz = 1.0f;
    float delayTimeMsValue = 15.0f;
    float feedbackValue = 0.2f;
    float stereoSpreadValue = 0.7f;
    float dryWetMixValue = 0.5f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAKS (ChorusEffect)
};

//==============================================================================
// Parameter IDs - Initialize static members
juce::String ChorusEffect::ParameterIDs::Depth        = "ChorusDepth";
juce::String ChorusEffect::ParameterIDs::Rate         = "ChorusRate";
juce::String ChorusEffect::ParameterIDs::DelayTime    = "ChorusDelayTime";
juce::String ChorusEffect::ParameterIDs::Feedback     = "ChorusFeedback";
juce::String ChorusEffect::ParameterIDs::Voices       = "ChorusVoices";
juce::String ChorusEffect::ParameterIDs::StereoSpread = "ChorusStereoSpread";
juce::String ChorusEffect::ParameterIDs::DryWet       = "ChorusDryWet";


//==============================================================================
ChorusEffect::ChorusEffect (juce::AudioProcessorValueTreeState& apvts)
{
    apvts.addParameterListener (ParameterIDs::Depth       , this);
    apvts.addParameterListener (ParameterIDs::Rate        , this);
    apvts.addParameterListener (ParameterIDs::DelayTime   , this);
    apvts.addParameterListener (ParameterIDs::Feedback    , this);
    apvts.addParameterListener (ParameterIDs::Voices      , this);
    apvts.addParameterListener (ParameterIDs::StereoSpread, this);
    apvts.addParameterListener (ParameterIDs::DryWet      , this);

    depthValue        = *apvts.getRawParameterValue(ParameterIDs::Depth);
    rateValueHz         = *apvts.getRawParameterValue(ParameterIDs::Rate);
    delayTimeMsValue    = *apvts.getRawParameterValue(ParameterIDs::DelayTime);
    feedbackValue       = *apvts.getRawParameterValue(ParameterIDs::Feedback);
    numVoices           = *apvts.getRawParameterValue(ParameterIDs::Voices);
    stereoSpreadValue = *apvts.getRawParameterValue(ParameterIDs::StereoSpread);
    dryWetMixValue        = *apvts.getRawParameterValue(ParameterIDs::DryWet);

    // Initialize LFO waveform (sine)
    auto lfoInitialiser = [](float phase){ return std::sin(phase * juce::MathConstants<float>::twoPi); };

    // Initialize delay lines and LFOs based on default voice count
    for (int i = 0; i < numVoices; ++i)
    {
        delayLines.push_back (std::make_unique<juce::dsp::DelayLine<float>>());
        lfos.push_back (std::make_unique<juce::dsp::Oscillator<float>>());
        lfos.back()->initialise(lfoInitialiser);
    }
}

void ChorusEffect::prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels)
{
    this->sampleRate = sampleRate;
    this->numChannels = numChannels;

    for (auto& delayLine : delayLines)
    {
        delayLine->setMaximumDelayInSamples (static_cast<int> (0.03 * sampleRate)); // Max 30ms delay
        delayLine->prepare ({ sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) numChannels });
    }
    for (auto& lfo : lfos)
        lfo->prepare ({ sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) numChannels });

    reset();
}

void ChorusEffect::processBlock (juce::AudioBuffer<float>& buffer)
{
    float baseDelaySec = delayTimeMsValue / 1000.0f;

    for (int i = 0; i < numVoices; ++i)
    {
        lfos[i]->setFrequency(rateValueHz);
    }

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        float leftInputSample = buffer.getSample(0, sample); // Assuming stereo
        float rightInputSample = buffer.getSample(1, sample);

        float chorusOutputLeft = 0.0f;
        float chorusOutputRight = 0.0f;

        for (int i = 0; i < numVoices; ++i)
        {
            float lfoValue = lfos[i]->processSample(0.0f);
            float delayModulation = lfoValue * depthValue * 0.005f; // Modulation range
            float delayTimeSec = baseDelaySec + delayModulation;
            delayLines[i]->setDelay (delayTimeSec * sampleRate);

            float delayedSampleLeft = delayLines[i]->popSample(0); // Mono delay lines for simplicity here
            float delayedSampleRight = delayLines[i]->popSample(1);

            float voiceStereoPan = juce::jmap ((float)i / (numVoices - 1), 0.0f, 1.0f, 0.5f - stereoSpreadValue * 0.5f, 0.5f + stereoSpreadValue * 0.5f); // Example stereo spread

            chorusOutputLeft  += delayedSampleLeft  * voiceStereoPan;
            chorusOutputRight += delayedSampleRight * (1.0f - voiceStereoPan);

            delayLines[i]->pushSample (0, leftInputSample + delayedSampleLeft * feedbackValue); // Mono feedback for simplicity
            delayLines[i]->pushSample (1, rightInputSample + delayedSampleRight * feedbackValue);
        }

        buffer.setSample(0, sample, leftInputSample * (1.0f - dryWetMixValue) + chorusOutputLeft * dryWetMixValue);
        buffer.setSample(1, sample, rightInputSample * (1.0f - dryWetMixValue) + chorusOutputRight * dryWetMixValue);
    }
}

void ChorusEffect::reset()
{
    for (auto& delayLine : delayLines)
        delayLine->reset();
    for (auto& lfo : lfos)
        lfo->reset();
}

void ChorusEffect::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (parameterID == ParameterIDs::Depth)
        depthValue = newValue;
    else if (parameterID == ParameterIDs::Rate)
        rateValueHz = newValue;
    else if (parameterID == ParameterIDs::DelayTime)
        delayTimeMsValue = newValue;
    else if (parameterID == ParameterIDs::Feedback)
        feedbackValue = newValue;
    else if (parameterID == ParameterIDs::Voices)
    {
        int newNumVoices = static_cast<int>(newValue);
        if (newNumVoices != numVoices)
        {
            numVoices = newNumVoices;
            delayLines.clear();
            lfos.clear();
            auto lfoInitialiser = [](float phase){ return std::sin(phase * juce::MathConstants<float>::twoPi); };
            for (int i = 0; i < numVoices; ++i)
            {
                delayLines.push_back (std::make_unique<juce::dsp::DelayLine<float>>());
                lfos.push_back (std::make_unique<juce::dsp::Oscillator<float>>());
                lfos.back()->initialise(lfoInitialiser);
            }
            prepareToPlay(sampleRate, 512, numChannels); // Re-prepare with new voice count (using a default block size)
        }
    }
    else if (parameterID == ParameterIDs::StereoSpread)
        stereoSpreadValue = newValue;
    else if (parameterID == ParameterIDs::DryWet)
        dryWetMixValue = newValue;
}

} // namespace VirtualLoopStationEffects