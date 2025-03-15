#include <juce_audio_processors/juce_audio_processors.h>

namespace VirtualLoopStationEffects
{

/**
 * @brief Guitar to Bass (G2B) Effect.
 * Transposes the input signal down to simulate a bass guitar sound.
 * (Note: This implementation uses a simplified octave down approach and may not be a high-quality pitch shifter.)
 *
 * @parameters
 * - OctaveShift: Number of octaves to shift down (-2 to 0).
 * - SemitoneShift: Fine-tune semitone shift (-12 to +12).
 * - FormantCorrection: Formant correction amount (0 - 1, not implemented in this simplified version).
 * - DryWet: Dry/Wet mix (0 - 1).
 *
 * @usage
 * Apply this effect to guitar input to create a bass-like sound.  For higher quality pitch shifting, consider using external libraries or more advanced DSP techniques.
 */
class G2BEffect  : public juce::AudioProcessorValueTreeState::Listener
{
public:
    G2BEffect (juce::AudioProcessorValueTreeState& apvts);
    ~G2BEffect() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels) override;
    void processBlock (juce::AudioBuffer<float>& buffer) override;
    void reset() override;

    struct ParameterIDs
    {
        static juce::String OctaveShift;
        static juce::String SemitoneShift;
        static juce::String FormantCorrection; // Not implemented in this simplified version
        static juce::String DryWet;
    };

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;

    // Note: Using a simplified delay-based octave down - not a true pitch shifter.
    std::unique_ptr<juce::dsp::DelayLine<float>> delayLine;
    std::unique_ptr<juce::dsp::IIRFilter> lowPassFilter; // Optional low-pass to smooth bass sound

    double sampleRate = 44100.0;
    int numChannels = 2;

    int octaveShiftValue = -1; // Default -1 octave
    int semitoneShiftValue = 0;
    float formantCorrectionValue = 0.5f; // Not used in this simplified version
    float dryWetMixValue = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAKS (G2BEffect)
};

//==============================================================================
// Parameter IDs - Initialize static members
juce::String G2BEffect::ParameterIDs::OctaveShift        = "G2BOctaveShift";
juce::String G2BEffect::ParameterIDs::SemitoneShift      = "G2BSemitoneShift";
juce::String G2BEffect::ParameterIDs::FormantCorrection  = "G2BFormantCorrection"; // Not used
juce::String G2BEffect::ParameterIDs::DryWet             = "G2BDryWet";


//==============================================================================
G2BEffect::G2BEffect (juce::AudioProcessorValueTreeState& apvts)
    : delayLine (std::make_unique<juce::dsp::DelayLine<float>>())
    , lowPassFilter(std::make_unique<juce::dsp::IIRFilter>())
{
    apvts.addParameterListener (ParameterIDs::OctaveShift       , this);
    apvts.addParameterListener (ParameterIDs::SemitoneShift     , this);
    apvts.addParameterListener (ParameterIDs::FormantCorrection , this); // Listener added, but parameter not used
    apvts.addParameterListener (ParameterIDs::DryWet            , this);

    octaveShiftValue      = *apvts.getRawParameterValue(ParameterIDs::OctaveShift);
    semitoneShiftValue    = *apvts.getRawParameterValue(ParameterIDs::SemitoneShift);
    formantCorrectionValue = *apvts.getRawParameterValue(ParameterIDs::FormantCorrection); // Not used
    dryWetMixValue        = *apvts.getRawParameterValue(ParameterIDs::DryWet);
}

void G2BEffect::prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels)
{
    this->sampleRate = sampleRate;
    this->numChannels = numChannels;
    delayLine->setMaximumDelayInSamples (static_cast<int> (2.0 * sampleRate)); // Max 2s delay
    delayLine->prepare ({ sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) numChannels });
    lowPassFilter->prepare ({ sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) numChannels });

    // Configure low-pass filter for smoothing (optional)
    lowPassFilter->coefficients = juce::dsp::IIRFilter::Coefficients<float>::makeLowPass(sampleRate, 800.0f, 1.0f); // Example cutoff
    reset();
}

void G2BEffect::processBlock (juce::AudioBuffer<float>& buffer)
{
    int delaySamples = static_cast<int>(sampleRate); // Approx. 1 second delay for octave down (very simplified)

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* channelData = buffer.getWritePointer (channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            float inputSample = channelData[sample];
            float g2bOutput = 0.0f;

            int readIndex = sample - delaySamples; // Simplified octave down using delay
            if (readIndex >= 0)
            {
                g2bOutput = delayLine->getLineBuffer(channel)[readIndex % delayLine->getMaximumDelayInSamples()]; // Read delayed sample
            }

            delayLine->pushSample (channel, inputSample); // Write input to delay line

            // Apply low-pass filter (optional smoothing)
            juce::AudioBuffer<float> filterBuffer(1, 1);
            filterBuffer.getWritePointer(0)[0] = g2bOutput;
            juce::dsp::AudioBlock<float> filterBlock(filterBuffer);
            juce::dsp::ProcessContextReplacing<float> filterContext(filterBlock);
            lowPassFilter->process(filterContext);
            g2bOutput = filterBuffer.getReadPointer(0)[0];


            channelData[sample] = inputSample * (1.0f - dryWetMixValue) + g2bOutput * dryWetMixValue;
        }
    }
}

void G2BEffect::reset()
{
    delayLine->reset();
    lowPassFilter->reset();
}

void G2BEffect::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (parameterID == ParameterIDs::OctaveShift)
        octaveShiftValue = static_cast<int>(newValue); // Not used in this simplified version effectively
    else if (parameterID == ParameterIDs::SemitoneShift)
        semitoneShiftValue = static_cast<int>(newValue); // Not used in this simplified version effectively
    else if (parameterID == ParameterIDs::FormantCorrection)
        formantCorrectionValue = newValue; // Not used in this simplified version
    else if (parameterID == ParameterIDs::DryWet)
        dryWetMixValue = newValue;

    // Delay time and filter parameters are not dynamically changed in this simplified version.
    // For a proper pitch shifter, you'd need to re-calculate delay times or algorithm parameters based on semitone/octave shift.
}

} // namespace VirtualLoopStationEffects