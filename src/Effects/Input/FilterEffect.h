#include <juce_audio_processors/juce_audio_processors.h>

namespace VirtualLoopStationEffects
{

/**
 * @brief Filter Effect (Low-pass, High-pass, Band-pass, Notch).
 * Applies a selectable filter type to the audio signal.
 *
 * @parameters
 * - FilterType: Type of filter (Low-pass, High-pass, Band-pass, Notch).
 * - CutoffFreq: Cutoff/Center frequency (20Hz - 20kHz).
 * - Resonance: Filter resonance (0.1 - 10).
 * - Gain: Gain for Band-pass and Notch filters (-24dB - +24dB).
 * - DryWet: Dry/Wet mix (0 - 1).
 *
 * @usage
 * Use this effect to shape the frequency spectrum of input or track audio.
 */
class FilterEffect  : public juce::AudioProcessorValueTreeState::Listener
{
public:
    FilterEffect (juce::AudioProcessorValueTreeState& apvts);
    ~FilterEffect() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels) override;
    void processBlock (juce::AudioBuffer<float>& buffer) override;
    void reset() override;

    struct ParameterIDs
    {
        static juce::String FilterType;
        static juce::String CutoffFreq;
        static juce::String Resonance;
        static juce::String Gain;
        static juce::String DryWet;
    };

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;

    std::unique_ptr<juce::dsp::IIRFilter> filter;
    double sampleRate = 44100.0;
    int numChannels = 2;

    int filterTypeIndex = 0; // Low-pass default
    float cutoffFreqHz = 1000.0f;
    float resonanceValue = 1.0f;
    float gainValueDb = 0.0f;
    float dryWetMixValue = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAKS (FilterEffect)
};

//==============================================================================
// Parameter IDs - Initialize static members
juce::String FilterEffect::ParameterIDs::FilterType  = "FilterType";
juce::String FilterEffect::ParameterIDs::CutoffFreq  = "FilterCutoffFreq";
juce::String FilterEffect::ParameterIDs::Resonance   = "FilterResonance";
juce::String FilterEffect::ParameterIDs::Gain        = "FilterGain";
juce::String FilterEffect::ParameterIDs::DryWet      = "FilterDryWet";


//==============================================================================
FilterEffect::FilterEffect (juce::AudioProcessorValueTreeState& apvts)
    : filter (std::make_unique<juce::dsp::IIRFilter>())
{
    apvts.addParameterListener (ParameterIDs::FilterType , this);
    apvts.addParameterListener (ParameterIDs::CutoffFreq , this);
    apvts.addParameterListener (ParameterIDs::Resonance  , this);
    apvts.addParameterListener (ParameterIDs::Gain       , this);
    apvts.addParameterListener (ParameterIDs::DryWet     , this);

    filterTypeIndex   = *apvts.getRawParameterValue(ParameterIDs::FilterType);
    cutoffFreqHz      = *apvts.getRawParameterValue(ParameterIDs::CutoffFreq);
    resonanceValue    = *apvts.getRawParameterValue(ParameterIDs::Resonance);
    gainValueDb       = *apvts.getRawParameterValue(ParameterIDs::Gain);
    dryWetMixValue    = *apvts.getRawParameterValue(ParameterIDs::DryWet);
}

void FilterEffect::prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels)
{
    this->sampleRate = sampleRate;
    this->numChannels = numChannels;
    filter->prepare ({ sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) numChannels });
    reset();
}

void FilterEffect::processBlock (juce::AudioBuffer<float>& buffer)
{
    juce::dsp::AudioBlock<float> block { buffer };
    juce::dsp::ProcessContextReplacing<float> contextReplacing { block };
    filter->process(contextReplacing);

    if (dryWetMixValue < 1.0f)
    {
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            auto* channelData = buffer.getWritePointer (channel);
            auto* originalData = buffer.getReadPointer (channel); // Get original data for dry mix
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                channelData[sample] = originalData[sample] * (1.0f - dryWetMixValue) + channelData[sample] * dryWetMixValue;
            }
        }
    }
}

void FilterEffect::reset()
{
    filter->reset();
}

void FilterEffect::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (parameterID == ParameterIDs::FilterType)
        filterTypeIndex = static_cast<int>(newValue);
    else if (parameterID == ParameterIDs::CutoffFreq)
        cutoffFreqHz = newValue;
    else if (parameterID == ParameterIDs::Resonance)
        resonanceValue = newValue;
    else if (parameterID == ParameterIDs::Gain)
        gainValueDb = newValue;
    else if (parameterID == ParameterIDs::DryWet)
        dryWetMixValue = newValue;

    // Update Filter Coefficients
    juce::dsp::IIRFilter::Coefficients<float>::Ptr coefficients;
    switch (filterTypeIndex)
    {
        case 0: coefficients = juce::dsp::IIRFilter::Coefficients<float>::makeLowPass (sampleRate, cutoffFreqHz, resonanceValue); break;
        case 1: coefficients = juce::dsp::IIRFilter::Coefficients<float>::makeHighPass (sampleRate, cutoffFreqHz, resonanceValue); break;
        case 2: coefficients = juce::dsp::IIRFilter::Coefficients<float>::makeBandPass (sampleRate, cutoffFreqHz, resonanceValue, juce::Decibels::decibelsToGain(gainValueDb)); break;
        case 3: coefficients = juce::dsp::IIRFilter::Coefficients<float>::makeNotch (sampleRate, cutoffFreqHz, resonanceValue, juce::Decibels::decibelsToGain(gainValueDb)); break;
        default: coefficients = juce::dsp::IIRFilter::Coefficients<float>::makeLowPass (sampleRate, cutoffFreqHz, resonanceValue); break;
    }
    filter->coefficients = coefficients;
}

} // namespace VirtualLoopStationEffects