#include <juce_audio_processors/juce_audio_processors.h>

namespace VirtualLoopStationEffects
{

/**
 * @brief Vocal Distortion Effect.
 * Creates a vocal distortion effect using overdrive, clipping, and static noise.
 *
 * @parameters
 * - Drive: Overdrive amount (1 - 10).
 * - ClippingThreshold: Hard clipping threshold (0 - 1).
 * - NoiseLevel: Static noise level (0 - 1).
 * - DryWet: Dry/Wet mix (0 - 1).
 *
 * @usage
 * Apply to vocal inputs to create aggressive, distorted sounds.
 */
class VocalDistortionEffect  : public juce::AudioProcessorValueTreeState::Listener
{
public:
    VocalDistortionEffect (juce::AudioProcessorValueTreeState& apvts);
    ~VocalDistortionEffect() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels) override;
    void processBlock (juce::AudioBuffer<float>& buffer) override;
    void reset() override;

    struct ParameterIDs
    {
        static juce::String Drive;
        static juce::String ClippingThreshold;
        static juce::String NoiseLevel;
        static juce::String DryWet;
    };

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;

    juce::Random random;
    double sampleRate = 44100.0;
    int numChannels = 2;

    float driveValue = 3.0f;
    float clippingThresholdValue = 0.8f;
    float noiseLevelValue = 0.1f;
    float dryWetMixValue = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAKS (VocalDistortionEffect)
};

//==============================================================================
// Parameter IDs - Initialize static members
juce::String VocalDistortionEffect::ParameterIDs::Drive             = "VocalDistortionDrive";
juce::String VocalDistortionEffect::ParameterIDs::ClippingThreshold = "VocalDistortionClipping";
juce::String VocalDistortionEffect::ParameterIDs::NoiseLevel        = "VocalDistortionNoise";
juce::String VocalDistortionEffect::ParameterIDs::DryWet            = "VocalDistortionDryWet";


//==============================================================================
VocalDistortionEffect::VocalDistortionEffect (juce::AudioProcessorValueTreeState& apvts)
{
    apvts.addParameterListener (ParameterIDs::Drive            , this);
    apvts.addParameterListener (ParameterIDs::ClippingThreshold, this);
    apvts.addParameterListener (ParameterIDs::NoiseLevel       , this);
    apvts.addParameterListener (ParameterIDs::DryWet           , this);

    driveValue            = *apvts.getRawParameterValue(ParameterIDs::Drive);
    clippingThresholdValue= *apvts.getRawParameterValue(ParameterIDs::ClippingThreshold);
    noiseLevelValue       = *apvts.getRawParameterValue(ParameterIDs::NoiseLevel);
    dryWetMixValue        = *apvts.getRawParameterValue(ParameterIDs::DryWet);
}

void VocalDistortionEffect::prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels)
{
    this->sampleRate = sampleRate;
    this->numChannels = numChannels;
    reset();
}

void VocalDistortionEffect::processBlock (juce::AudioBuffer<float>& buffer)
{
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* channelData = buffer.getWritePointer (channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            float inputSample = channelData[sample];
            float distortedOutput = 0.0f;

            // Overdrive
            float overdrivenSample = inputSample * driveValue;

            // Hard Clipping
            if (overdrivenSample > clippingThresholdValue)
                distortedOutput = clippingThresholdValue;
            else if (overdrivenSample < -clippingThresholdValue)
                distortedOutput = -clippingThresholdValue;
            else
                distortedOutput = overdrivenSample;

            // Add Noise
            float noise = random.nextFloat() * 2.0f - 1.0f;
            distortedOutput += noise * noiseLevelValue;


            channelData[sample] = inputSample * (1.0f - dryWetMixValue) + distortedOutput * dryWetMixValue;
        }
    }
}

void VocalDistortionEffect::reset()
{
    // No reset needed for this effect.
}

void VocalDistortionEffect::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (parameterID == ParameterIDs::Drive)
        driveValue = newValue;
    else if (parameterID == ParameterIDs::ClippingThreshold)
        clippingThresholdValue = newValue;
    else if (parameterID == ParameterIDs::NoiseLevel)
        noiseLevelValue = newValue;
    else if (parameterID == ParameterIDs::DryWet)
        dryWetMixValue = newValue;
}

} // namespace VirtualLoopStationEffects