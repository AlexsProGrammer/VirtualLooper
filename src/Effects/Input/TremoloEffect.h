#include <juce_audio_processors/juce_audio_processors.h>

namespace VirtualLoopStationEffects
{

/**
 * @brief Tremolo Effect.
 * Creates periodic volume modulation.
 *
 * @parameters
 * - Rate: Modulation rate in Hz (0.1Hz - 20Hz).
 * - Depth: Modulation depth (0 - 1).
 * - Waveform: Modulation waveform (Sine, Square, Triangle, Sawtooth - enum).
 * - StereoPhase: Stereo phase offset in degrees (0 - 180).
 * - DryWet: Dry/Wet mix (0 - 1).
 *
 * @usage
 * Adds rhythmic volume pulsation to the audio signal.
 */
class TremoloEffect  : public juce::AudioProcessorValueTreeState::Listener
{
public:
    TremoloEffect (juce::AudioProcessorValueTreeState& apvts);
    ~TremoloEffect() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels) override;
    void processBlock (juce::AudioBuffer<float>& buffer) override;
    void reset() override;

    struct ParameterIDs
    {
        static juce::String Rate;
        static juce::String Depth;
        static juce::String Waveform;
        static juce::String StereoPhase;
        static juce::String DryWet;
    };

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;

    std::unique_ptr<juce::dsp::Oscillator<float>> lfoLeft, lfoRight;
    double sampleRate = 44100.0;
    int numChannels = 2;

    float rateValueHz = 5.0f;
    float depthValue = 0.5f;
    int waveformIndex = 0; // Sine default
    float stereoPhaseValueDegrees = 0.0f;
    float dryWetMixValue = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAKS (TremoloEffect)
};

//==============================================================================
// Parameter IDs - Initialize static members
juce::String TremoloEffect::ParameterIDs::Rate        = "TremoloRate";
juce::String TremoloEffect::ParameterIDs::Depth       = "TremoloDepth";
juce::String TremoloEffect::ParameterIDs::Waveform    = "TremoloWaveform";
juce::String TremoloEffect::ParameterIDs::StereoPhase = "TremoloStereoPhase";
juce::String TremoloEffect::ParameterIDs::DryWet      = "TremoloDryWet";


//==============================================================================
TremoloEffect::TremoloEffect (juce::AudioProcessorValueTreeState& apvts)
    : lfoLeft (std::make_unique<juce::dsp::Oscillator<float>>())
    , lfoRight (std::make_unique<juce::dsp::Oscillator<float>>())
{
    apvts.addParameterListener (ParameterIDs::Rate       , this);
    apvts.addParameterListener (ParameterIDs::Depth      , this);
    apvts.addParameterListener (ParameterIDs::Waveform   , this);
    apvts.addParameterListener (ParameterIDs::StereoPhase, this);
    apvts.addParameterListener (ParameterIDs::DryWet     , this);

    rateValueHz           = *apvts.getRawParameterValue(ParameterIDs::Rate);
    depthValue          = *apvts.getRawParameterValue(ParameterIDs::Depth);
    waveformIndex       = *apvts.getRawParameterValue(ParameterIDs::Waveform);
    stereoPhaseValueDegrees = *apvts.getRawParameterValue(ParameterIDs::StereoPhase);
    dryWetMixValue        = *apvts.getRawParameterValue(ParameterIDs::DryWet);
}

void TremoloEffect::prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels)
{
    this->sampleRate = sampleRate;
    this->numChannels = numChannels;
    lfoLeft->prepare ({ sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) numChannels });
    lfoRight->prepare ({ sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) numChannels });
    reset();
}

void TremoloEffect::processBlock (juce::AudioBuffer<float>& buffer)
{
    lfoLeft->setFrequency(rateValueHz);
    lfoRight->setFrequency(rateValueHz);
    float phaseOffsetRad = juce::DegreesToRadians(stereoPhaseValueDegrees);
    lfoRight->setPhase (phaseOffsetRad);

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* channelData = buffer.getWritePointer (channel);
        auto* lfo = (channel == 0) ? lfoLeft.get() : lfoRight.get(); // Select LFO based on channel

        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            float inputSample = channelData[sample];
            float tremoloOutput = 0.0f;

            float lfoValue = lfo->processSample(0.0f);
            float gain = 1.0f + lfoValue * depthValue; // Gain modulation

            tremoloOutput = inputSample * gain;

            channelData[sample] = inputSample * (1.0f - dryWetMixValue) + tremoloOutput * dryWetMixValue;
        }
    }
}

void TremoloEffect::reset()
{
    lfoLeft->reset();
    lfoRight->reset();
}

void TremoloEffect::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (parameterID == ParameterIDs::Rate)
        rateValueHz = newValue;
    else if (parameterID == ParameterIDs::Depth)
        depthValue = newValue;
    else if (parameterID == ParameterIDs::Waveform)
    {
        waveformIndex = static_cast<int>(newValue);
        switch (waveformIndex)
        {
            case 0: lfoLeft->initialise([](float phase){ return std::sin(phase * juce::MathConstants<float>::twoPi); }); // Sine
                    lfoRight->initialise([](float phase){ return std::sin(phase * juce::MathConstants<float>::twoPi); }); break; // Sine
            case 1: lfoLeft->initialise([](float phase){ return phase < 0.5f ? 1.0f : -1.0f; }); // Square
                    lfoRight->initialise([](float phase){ return phase < 0.5f ? 1.0f : -1.0f; }); break; // Square
            case 2: lfoLeft->initialise([](float phase){ return 2.0f * std::fabsf(phase - 0.5f) - 1.0f; }); // Triangle
                    lfoRight->initialise([](float phase){ return 2.0f * std::fabsf(phase - 0.5f) - 1.0f; }); break; // Triangle
            case 3: lfoLeft->initialise([](float phase){ return phase - std::floorf(phase); }); // Sawtooth
                    lfoRight->initialise([](float phase){ return phase - std::floorf(phase); }); break; // Sawtooth
        }
    }
    else if (parameterID == ParameterIDs::StereoPhase)
        stereoPhaseValueDegrees = newValue;
    else if (parameterID == ParameterIDs::DryWet)
        dryWetMixValue = newValue;
}

} // namespace VirtualLoopStationEffects