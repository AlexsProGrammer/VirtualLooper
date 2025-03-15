#include <juce_audio_processors/juce_audio_processors.h>

namespace VirtualLoopStationEffects
{

/**
 * @brief 3-Band EQ Effect.
 * A 3-band equalizer with Low, Mid, and High bands.
 *
 * @parameters
 * - LowFreq: Crossover frequency for the Low band (20Hz - 500Hz).
 * - LowGain: Gain for the Low band (-24dB to +24dB).
 * - MidFreq: Center frequency for the Mid band (200Hz - 5kHz).
 * - MidGain: Gain for the Mid band (-24dB to +24dB).
 * - HighFreq: Crossover frequency for the High band (1kHz - 20kHz).
 * - HighGain: Gain for the High band (-24dB to +24dB).
 * - DryWet: Dry/Wet mix (0 - 1).
 *
 * @usage
 * Use to shape the frequency spectrum, adjust tonal balance, and sculpt the sound.
 */
class EQEffect  : public juce::AudioProcessorValueTreeState::Listener
{
public:
    EQEffect (juce::AudioProcessorValueTreeState& apvts);
    ~EQEffect() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels) override;
    void processBlock (juce::AudioBuffer<float>& buffer) override;
    void reset() override;

    struct ParameterIDs
    {
        static juce::String LowFreq;
        static juce::String LowGain;
        static juce::String MidFreq;
        static juce::String MidGain;
        static juce::String HighFreq;
        static juce::String HighGain;
        static juce::String DryWet;
    };

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;

    std::unique_ptr<juce::dsp::IIRFilter> lowFilter, midFilter, highFilter;
    double sampleRate = 44100.0;
    int numChannels = 2;

    float lowFreqValueHz = 100.0f;
    float lowGainValueDb = 0.0f;
    float midFreqValueHz = 1000.0f;
    float midGainValueDb = 0.0f;
    float highFreqValueHz = 10000.0f;
    float highGainValueDb = 0.0f;
    float dryWetMixValue = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAKS (EQEffect)
};

//==============================================================================
// Parameter IDs - Initialize static members
juce::String EQEffect::ParameterIDs::LowFreq   = "EQLowFreq";
juce::String EQEffect::ParameterIDs::LowGain   = "EQLowGain";
juce::String EQEffect::ParameterIDs::MidFreq   = "EQMidFreq";
juce::String EQEffect::ParameterIDs::MidGain   = "EQMidGain";
juce::String EQEffect::ParameterIDs::HighFreq  = "EQHighFreq";
juce::String EQEffect::ParameterIDs::HighGain  = "EQHighGain";
juce::String EQEffect::ParameterIDs::DryWet    = "EQDryWet";


//==============================================================================
EQEffect::EQEffect (juce::AudioProcessorValueTreeState& apvts)
    : lowFilter (std::make_unique<juce::dsp::IIRFilter>())
    , midFilter (std::make_unique<juce::dsp::IIRFilter>())
    , highFilter (std::make_unique<juce::dsp::IIRFilter>())
{
    apvts.addParameterListener (ParameterIDs::LowFreq   , this);
    apvts.addParameterListener (ParameterIDs::LowGain   , this);
    apvts.addParameterListener (ParameterIDs::MidFreq   , this);
    apvts.addParameterListener (ParameterIDs::MidGain   , this);
    apvts.addParameterListener (ParameterIDs::HighFreq  , this);
    apvts.addParameterListener (ParameterIDs::HighGain  , this);
    apvts.addParameterListener (ParameterIDs::DryWet    , this);

    lowFreqValueHz    = *apvts.getRawParameterValue(ParameterIDs::LowFreq);
    lowGainValueDb    = *apvts.getRawParameterValue(ParameterIDs::LowGain);
    midFreqValueHz    = *apvts.getRawParameterValue(ParameterIDs::MidFreq);
    midGainValueDb    = *apvts.getRawParameterValue(ParameterIDs::MidGain);
    highFreqValueHz   = *apvts.getRawParameterValue(ParameterIDs::HighFreq);
    highGainValueDb   = *apvts.getRawParameterValue(ParameterIDs::HighGain);
    dryWetMixValue    = *apvts.getRawParameterValue(ParameterIDs::DryWet);
}

void EQEffect::prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels)
{
    this->sampleRate = sampleRate;
    this->numChannels = numChannels;
    lowFilter->prepare ({ sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) numChannels });
    midFilter->prepare ({ sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) numChannels });
    highFilter->prepare ({ sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) numChannels });
    reset();
}

void EQEffect::processBlock (juce::AudioBuffer<float>& buffer)
{
    juce::dsp::AudioBlock<float> block { buffer };
    juce::dsp::ProcessContextReplacing<float> contextReplacing { block };

    lowFilter->process(contextReplacing);
    midFilter->process(contextReplacing);
    highFilter->process(contextReplacing);

    if (dryWetMixValue < 1.0f)
    {
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            auto* channelData = buffer.getWritePointer (channel);
            auto* originalData = buffer.getReadPointer (channel);
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                channelData[sample] = originalData[sample] * (1.0f - dryWetMixValue) + channelData[sample] * dryWetMixValue;
            }
        }
    }
}

void EQEffect::reset()
{
    lowFilter->reset();
    midFilter->reset();
    highFilter->reset();
}

void EQEffect::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (parameterID == ParameterIDs::LowFreq)
        lowFreqValueHz = newValue;
    else if (parameterID == ParameterIDs::LowGain)
        lowGainValueDb = newValue;
    else if (parameterID == ParameterIDs::MidFreq)
        midFreqValueHz = newValue;
    else if (parameterID == ParameterIDs::MidGain)
        midGainValueDb = newValue;
    else if (parameterID == ParameterIDs::HighFreq)
        highFreqValueHz = newValue;
    else if (parameterID == ParameterIDs::HighGain)
        highGainValueDb = newValue;
    else if (parameterID == ParameterIDs::DryWet)
        dryWetMixValue = newValue;

    // Update Filter Coefficients
    lowFilter->coefficients  = juce::dsp::IIRFilter::Coefficients<float>::makeLowShelf (sampleRate, lowFreqValueHz, 1.0f, juce::Decibels::decibelsToGain(lowGainValueDb));
    midFilter->coefficients  = juce::dsp::IIRFilter::Coefficients<float>::makePeakFilter (sampleRate, midFreqValueHz, 1.0f, juce::Decibels::decibelsToGain(midGainValueDb));
    highFilter->coefficients = juce::dsp::IIRFilter::Coefficients<float>::makeHighShelf(sampleRate, highFreqValueHz, 1.0f, juce::Decibels::decibelsToGain(highGainValueDb));
}

} // namespace VirtualLoopStationEffects