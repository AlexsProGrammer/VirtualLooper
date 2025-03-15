#include <juce_audio_processors/juce_audio_processors.h>

namespace VirtualLoopStationEffects
{

/**
 * @brief LoFi Effect.
 * Degrades audio quality by reducing bit depth and optionally sample rate and adding noise.
 *
 * @parameters
 * - BitDepth: Target bit depth (1 - 16 bits).
 * - SampleRateReduction: Factor to reduce sample rate (0.1 - 1, 1 = no reduction).
 * - NoiseLevel: Amount of static noise (0 - 1).
 * - DryWet: Dry/Wet mix (0 - 1).
 *
 * @usage
 * Apply this effect to input or track signals to achieve a low-fidelity sound.
 */
class LoFiEffect  : public juce::AudioProcessorValueTreeState::Listener
{
public:
    LoFiEffect (juce::AudioProcessorValueTreeState& apvts);
    ~LoFiEffect() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels) override;
    void processBlock (juce::AudioBuffer<float>& buffer) override;
    void reset() override;

    struct ParameterIDs
    {
        static juce::String BitDepth;
        static juce::String SampleRateReduction;
        static juce::String NoiseLevel;
        static juce::String DryWet;
    };

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;

    juce::Random random;
    double sampleRate = 44100.0;
    int numChannels = 2;

    int bitDepthValue = 8;
    float sampleRateReductionFactor = 1.0f;
    float noiseLevelValue = 0.0f;
    float dryWetMixValue = 0.5f;
    int sampleCounter = 0;
    float lastOutputSample = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAKS (LoFiEffect)
};

//==============================================================================
// Parameter IDs - Initialize static members
juce::String LoFiEffect::ParameterIDs::BitDepth            = "LoFiBitDepth";
juce::String LoFiEffect::ParameterIDs::SampleRateReduction = "LoFiSampleRateReduction";
juce::String LoFiEffect::ParameterIDs::NoiseLevel        = "LoFiNoiseLevel";
juce::String LoFiEffect::ParameterIDs::DryWet            = "LoFiDryWet";


//==============================================================================
LoFiEffect::LoFiEffect (juce::AudioProcessorValueTreeState& apvts)
{
    apvts.addParameterListener (ParameterIDs::BitDepth           , this);
    apvts.addParameterListener (ParameterIDs::SampleRateReduction, this);
    apvts.addParameterListener (ParameterIDs::NoiseLevel       , this);
    apvts.addParameterListener (ParameterIDs::DryWet           , this);

    bitDepthValue             = *apvts.getRawParameterValue(ParameterIDs::BitDepth);
    sampleRateReductionFactor = *apvts.getRawParameterValue(ParameterIDs::SampleRateReduction);
    noiseLevelValue         = *apvts.getRawParameterValue(ParameterIDs::NoiseLevel);
    dryWetMixValue          = *apvts.getRawParameterValue(ParameterIDs::DryWet);
}

void LoFiEffect::prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels)
{
    this->sampleRate = sampleRate;
    this->numChannels = numChannels;
    reset();
}

void LoFiEffect::processBlock (juce::AudioBuffer<float>& buffer)
{
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* channelData = buffer.getWritePointer (channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            float inputSample = channelData[sample];
            float lofiOutput = 0.0f;

            // Sample Rate Reduction (Decimation)
            sampleCounter++;
            if (sampleRateReductionFactor < 1.0f)
            {
                int reductionInterval = static_cast<int>(1.0f / sampleRateReductionFactor);
                if (sampleCounter % reductionInterval == 0)
                {
                    lastOutputSample = inputSample; // Process sample
                }
                lofiOutput = lastOutputSample; // Repeat last sample
            }
            else
            {
                lofiOutput = inputSample; // No sample rate reduction
            }

            // Bit Depth Reduction
            if (bitDepthValue < 16)
            {
                int maxAmplitude = (1 << (bitDepthValue - 1)) - 1;
                float scaledSample = lofiOutput * maxAmplitude;
                scaledSample = std::round (scaledSample);
                lofiOutput = scaledSample / maxAmplitude;
            }

            // Add Noise
            float noise = random.nextFloat() * 2.0f - 1.0f;
            lofiOutput += noise * noiseLevelValue;

            channelData[sample] = inputSample * (1.0f - dryWetMixValue) + lofiOutput * dryWetMixValue;
        }
    }
}

void LoFiEffect::reset()
{
    sampleCounter = 0;
    lastOutputSample = 0.0f;
}

void LoFiEffect::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (parameterID == ParameterIDs::BitDepth)
        bitDepthValue = static_cast<int>(newValue);
    else if (parameterID == ParameterIDs::SampleRateReduction)
        sampleRateReductionFactor = newValue;
    else if (parameterID == ParameterIDs::NoiseLevel)
        noiseLevelValue = newValue;
    else if (parameterID == ParameterIDs::DryWet)
        dryWetMixValue = newValue;
}

} // namespace VirtualLoopStationEffects