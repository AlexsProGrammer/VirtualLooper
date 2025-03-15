#include <juce_audio_processors/juce_audio_processors.h>

namespace VirtualLoopStationEffects
{

/**
 * @brief Slicer Effect.
 * Creates rhythmic slicing/gating of the audio signal.
 *
 * @parameters
 * - Rate: Slicing rate (e.g., 1/4 note, 1/8 note - enum of beat divisions).
 * - DutyCycle: Slice duty cycle (0.1 - 0.9, ratio of on/off time).
 * - Pattern: Slicing pattern (enum of predefined patterns - not implemented in this basic version, using simple square wave gating).
 * - Smoothness: Smoothing amount for slice edges (0 - 1, not implemented in this basic version, using hard gating).
 * - DryWet: Dry/Wet mix (0 - 1).
 *
 * @usage
 * Creates rhythmic "cut-up" or gated effects.
 */
class SlicerEffect  : public juce::AudioProcessorValueTreeState::Listener
{
public:
    SlicerEffect (juce::AudioProcessorValueTreeState& apvts);
    ~SlicerEffect() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels) override;
    void processBlock (juce::AudioBuffer<float>& buffer) override;
    void reset() override;

    struct ParameterIDs
    {
        static juce::String Rate;
        static juce::String DutyCycle;
        static juce::String Pattern;     // Not implemented in this basic version
        static juce::String Smoothness;  // Not implemented in this basic version
        static juce::String DryWet;
    };

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;

    double sampleRate = 44100.0;
    int numChannels = 2;
    int sampleCounter = 0;
    float samplesPerSlice = 0; // Updated based on rate

    float rateValueBeats = 0.25f; // 1/4 note default
    float dutyCycleValue = 0.5f;
    int patternIndex = 0;       // Not used in this basic version
    float smoothnessValue = 0.0f; // Not used in this basic version
    float dryWetMixValue = 1.0f;
    float tempoBPM = 120.0f; // Example tempo - in a real app, get tempo from transport or user input

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAKS (SlicerEffect)
};

//==============================================================================
// Parameter IDs - Initialize static members
juce::String SlicerEffect::ParameterIDs::Rate       = "SlicerRate";
juce::String SlicerEffect::ParameterIDs::DutyCycle  = "SlicerDutyCycle";
juce::String SlicerEffect::ParameterIDs::Pattern    = "SlicerPattern";    // Not used
juce::String SlicerEffect::ParameterIDs::Smoothness = "SlicerSmoothness"; // Not used
juce::String SlicerEffect::ParameterIDs::DryWet     = "SlicerDryWet";


//==============================================================================
SlicerEffect::SlicerEffect (juce::AudioProcessorValueTreeState& apvts)
{
    apvts.addParameterListener (ParameterIDs::Rate      , this);
    apvts.addParameterListener (ParameterIDs::DutyCycle , this);
    apvts.addParameterListener (ParameterIDs::Pattern   , this);    // Listener added, but not used
    apvts.addParameterListener (ParameterIDs::Smoothness, this); // Listener added, but not used
    apvts.addParameterListener (ParameterIDs::DryWet    , this);

    rateValueBeats    = *apvts.getRawParameterValue(ParameterIDs::Rate);
    dutyCycleValue    = *apvts.getRawParameterValue(ParameterIDs::DutyCycle);
    patternIndex      = *apvts.getRawParameterValue(ParameterIDs::Pattern);    // Not used
    smoothnessValue   = *apvts.getRawParameterValue(ParameterIDs::Smoothness); // Not used
    dryWetMixValue    = *apvts.getRawParameterValue(ParameterIDs::DryWet);
}

void SlicerEffect::prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels)
{
    this->sampleRate = sampleRate;
    this->numChannels = numChannels;
    reset();
}

void SlicerEffect::processBlock (juce::AudioBuffer<float>& buffer)
{
    float samplesPerBeat = static_cast<float>(sampleRate) / (tempoBPM / 60.0f);
    samplesPerSlice = samplesPerBeat * rateValueBeats;
    float onTimeSamples = samplesPerSlice * dutyCycleValue;

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* channelData = buffer.getWritePointer (channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            float inputSample = channelData[sample];
            float slicedOutput = 0.0f;

            sampleCounter++;
            if (sampleCounter >= samplesPerSlice)
                sampleCounter = 0;

            if (sampleCounter < onTimeSamples)
                slicedOutput = inputSample; // On - pass through
            else
                slicedOutput = 0.0f;       // Off - mute

            channelData[sample] = inputSample * (1.0f - dryWetMixValue) + slicedOutput * dryWetMixValue;
        }
    }
}

void SlicerEffect::reset()
{
    sampleCounter = 0;
}

void SlicerEffect::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (parameterID == ParameterIDs::Rate)
        rateValueBeats = newValue;
    else if (parameterID == ParameterIDs::DutyCycle)
        dutyCycleValue = newValue;
    else if (parameterID == ParameterIDs::Pattern)
        patternIndex = static_cast<int>(newValue); // Not used in this basic version
    else if (parameterID == ParameterIDs::Smoothness)
        smoothnessValue = newValue; // Not used in this basic version
    else if (parameterID == ParameterIDs::DryWet)
        dryWetMixValue = newValue;
}

} // namespace VirtualLoopStationEffects