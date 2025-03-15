#include <juce_audio_processors/juce_audio_processors.h>

namespace VirtualLoopStationEffects
{

/**
 * @brief Slow Gear Effect.
 * Creates a volume swell effect, similar to a violin's attack.
 *
 * @parameters
 * - AttackTime: Volume swell attack time (0.01s - 2s).
 * - ReleaseTime: Volume swell release time (0.01s - 2s, optional).
 * - Threshold: Input level threshold to trigger swell (-inf dB to 0 dB, optional - not implemented in this basic version).
 * - DryWet: Dry/Wet mix (0 - 1).
 *
 * @usage
 * Apply to input to create a slow attack effect, useful for pads or violin-like swells.
 */
class SlowGearEffect  : public juce::AudioProcessorValueTreeState::Listener
{
public:
    SlowGearEffect (juce::AudioProcessorValueTreeState& apvts);
    ~SlowGearEffect() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels) override;
    void processBlock (juce::AudioBuffer<float>& buffer) override;
    void reset() override;

    struct ParameterIDs
    {
        static juce::String AttackTime;
        static juce::String ReleaseTime; // Not fully implemented in this basic version
        static juce::String Threshold;   // Not implemented in this basic version
        static juce::String DryWet;
    };

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;

    juce::SmoothedValue<float> gainEnvelope;
    double sampleRate = 44100.0;
    int numChannels = 2;

    float attackTimeSec = 0.2f;
    float releaseTimeSec = 0.05f; // Not fully implemented
    float thresholdDb = -40.0f;     // Not implemented
    float dryWetMixValue = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAKS (SlowGearEffect)
};

//==============================================================================
// Parameter IDs - Initialize static members
juce::String SlowGearEffect::ParameterIDs::AttackTime    = "SlowGearAttackTime";
juce::String SlowGearEffect::ParameterIDs::ReleaseTime   = "SlowGearReleaseTime"; // Not fully used
juce::String SlowGearEffect::ParameterIDs::Threshold     = "SlowGearThreshold";     // Not used
juce::String SlowGearEffect::ParameterIDs::DryWet        = "SlowGearDryWet";


//==============================================================================
SlowGearEffect::SlowGearEffect (juce::AudioProcessorValueTreeState& apvts)
    : gainEnvelope (0.0f)
{
    apvts.addParameterListener (ParameterIDs::AttackTime   , this);
    apvts.addParameterListener (ParameterIDs::ReleaseTime  , this); // Listener added, but release not fully implemented
    apvts.addParameterListener (ParameterIDs::Threshold    , this);   // Listener added, but threshold not implemented
    apvts.addParameterListener (ParameterIDs::DryWet       , this);

    attackTimeSec     = *apvts.getRawParameterValue(ParameterIDs::AttackTime);
    releaseTimeSec    = *apvts.getRawParameterValue(ParameterIDs::ReleaseTime); // Not fully used
    thresholdDb       = *apvts.getRawParameterValue(ParameterIDs::Threshold);     // Not used
    dryWetMixValue    = *apvts.getRawParameterValue(ParameterIDs::DryWet);
}

void SlowGearEffect::prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels)
{
    this->sampleRate = sampleRate;
    this->numChannels = numChannels;
    reset();
}

void SlowGearEffect::processBlock (juce::AudioBuffer<float>& buffer)
{
    float attackTimeSamples = attackTimeSec * static_cast<float>(sampleRate);
    float gainIncrement = 1.0f / attackTimeSamples; // Linear ramp increment

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* channelData = buffer.getWritePointer (channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            float inputSample = channelData[sample];
            float slowGearOutput = 0.0f;

            gainEnvelope.setTargetValue(1.0f); // Always target full gain
            gainEnvelope.setRate(gainIncrement);
            gainEnvelope.processNextValue();

            float currentGain = gainEnvelope.getCurrentValue();
            currentGain = juce::jlimit(0.0f, 1.0f, currentGain); // Ensure gain is within 0-1 range

            slowGearOutput = inputSample * currentGain;

            channelData[sample] = inputSample * (1.0f - dryWetMixValue) + slowGearOutput * dryWetMixValue;
        }
    }
}

void SlowGearEffect::reset()
{
    gainEnvelope.reset(0.0f); // Reset gain envelope to 0
}

void SlowGearEffect::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (parameterID == ParameterIDs::AttackTime)
        attackTimeSec = newValue;
    else if (parameterID == ParameterIDs::ReleaseTime)
        releaseTimeSec = newValue; // Not fully used
    else if (parameterID == ParameterIDs::Threshold)
        thresholdDb = newValue;     // Not used
    else if (parameterID == ParameterIDs::DryWet)
        dryWetMixValue = newValue;
}

} // namespace VirtualLoopStationEffects