#include <juce_audio_processors/juce_audio_processors.h>

namespace VirtualLoopStationEffects
{

/**
 * @brief Dynamics Compressor Effect.
 * Basic compressor to reduce dynamic range.
 *
 * @parameters
 * - Threshold: Compression threshold in dB (-60dB to 0dB).
 * - Ratio: Compression ratio (1:1 to 20:1).
 * - AttackTime: Attack time in milliseconds (0.01ms - 100ms).
 * - ReleaseTime: Release time in milliseconds (50ms - 1000ms).
 * - MakeupGain: Makeup gain in dB (0dB to +24dB).
 * - DryWet: Dry/Wet mix (0 - 1).
 *
 * @usage
 * Use to even out levels and add punch to audio signals.
 */
class DynamicsEffect  : public juce::AudioProcessorValueTreeState::Listener
{
public:
    DynamicsEffect (juce::AudioProcessorValueTreeState& apvts);
    ~DynamicsEffect() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels) override;
    void processBlock (juce::AudioBuffer<float>& buffer) override;
    void reset() override;

    struct ParameterIDs
    {
        static juce::String Threshold;
        static juce::String Ratio;
        static juce::String AttackTime;
        static juce::String ReleaseTime;
        static juce::String MakeupGain;
        static juce::String DryWet;
    };

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;

    juce::LinearSmoothedValue<float> gainReductionSmoother;
    double sampleRate = 44100.0;
    int numChannels = 2;

    float thresholdDbValue = -12.0f;
    float ratioValue = 4.0f;
    float attackTimeMsValue = 10.0f;
    float releaseTimeMsValue = 200.0f;
    float makeupGainDbValue = 0.0f;
    float dryWetMixValue = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAKS (DynamicsEffect)
};

//==============================================================================
// Parameter IDs - Initialize static members
juce::String DynamicsEffect::ParameterIDs::Threshold     = "DynamicsThreshold";
juce::String DynamicsEffect::ParameterIDs::Ratio         = "DynamicsRatio";
juce::String DynamicsEffect::ParameterIDs::AttackTime    = "DynamicsAttackTime";
juce::String DynamicsEffect::ParameterIDs::ReleaseTime   = "DynamicsReleaseTime";
juce::String DynamicsEffect::ParameterIDs::MakeupGain    = "DynamicsMakeupGain";
juce::String DynamicsEffect::ParameterIDs::DryWet        = "DynamicsDryWet";


//==============================================================================
DynamicsEffect::DynamicsEffect (juce::AudioProcessorValueTreeState& apvts)
    : gainReductionSmoother (1.0f) // Initial gain reduction is 1.0 (no reduction)
{
    apvts.addParameterListener (ParameterIDs::Threshold    , this);
    apvts.addParameterListener (ParameterIDs::Ratio        , this);
    apvts.addParameterListener (ParameterIDs::AttackTime   , this);
    apvts.addParameterListener (ParameterIDs::ReleaseTime  , this);
    apvts.addParameterListener (ParameterIDs::MakeupGain   , this);
    apvts.addParameterListener (ParameterIDs::DryWet       , this);

    thresholdDbValue    = *apvts.getRawParameterValue(ParameterIDs::Threshold);
    ratioValue        = *apvts.getRawParameterValue(ParameterIDs::Ratio);
    attackTimeMsValue   = *apvts.getRawParameterValue(ParameterIDs::AttackTime);
    releaseTimeMsValue  = *apvts.getRawParameterValue(ParameterIDs::ReleaseTime);
    makeupGainDbValue   = *apvts.getRawParameterValue(ParameterIDs::MakeupGain);
    dryWetMixValue      = *apvts.getRawParameterValue(ParameterIDs::DryWet);
}

void DynamicsEffect::prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels)
{
    this->sampleRate = sampleRate;
    this->numChannels = numChannels;
    reset();
}

void DynamicsEffect::processBlock (juce::AudioBuffer<float>& buffer)
{
    float thresholdLinear = juce::Decibels::decibelsToGain(thresholdDbValue);
    float makeupGainLinear = juce::Decibels::decibelsToGain(makeupGainDbValue);
    float attackRate = 1.0f / (attackTimeMsValue / 1000.0f * sampleRate);
    float releaseRate = 1.0f / (releaseTimeMsValue / 1000.0f * sampleRate);

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* channelData = buffer.getWritePointer (channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            float inputSample = channelData[sample];
            float compressedOutput = 0.0f;

            float level = std::abs(inputSample); // Simple level detection (absolute value)
            float gainReduction = 1.0f;

            if (level > thresholdLinear)
            {
                float overshootDb = juce::Decibels::gainToDecibels(level / thresholdLinear);
                float gainReductionDb = overshootDb / ratioValue;
                gainReduction = juce::Decibels::decibelsToGain(-gainReductionDb);
            }

            if (level > thresholdLinear)
            {
                gainReductionSmoother.setTargetValue(gainReduction);
                gainReductionSmoother.setRate(attackRate);
            }
            else
            {
                gainReductionSmoother.setTargetValue(1.0f);
                gainReductionSmoother.setRate(releaseRate);
            }
            gainReductionSmoother.processNextValue();
            float currentGainReduction = gainReductionSmoother.getCurrentValue();

            compressedOutput = inputSample * currentGainReduction * makeupGainLinear;

            channelData[sample] = inputSample * (1.0f - dryWetMixValue) + compressedOutput * dryWetMixValue;
        }
    }
}

void DynamicsEffect::reset()
{
    gainReductionSmoother.reset(1.0f); // Reset gain reduction to 1.0
}

void DynamicsEffect::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (parameterID == ParameterIDs::Threshold)
        thresholdDbValue = newValue;
    else if (parameterID == ParameterIDs::Ratio)
        ratioValue = newValue;
    else if (parameterID == ParameterIDs::AttackTime)
        attackTimeMsValue = newValue;
    else if (parameterID == ParameterIDs::ReleaseTime)
        releaseTimeMsValue = newValue;
    else if (parameterID == ParameterIDs::MakeupGain)
        makeupGainDbValue = newValue;
    else if (parameterID == ParameterIDs::DryWet)
        dryWetMixValue = newValue;
}

} // namespace VirtualLoopStationEffects