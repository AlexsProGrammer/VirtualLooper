#include <juce_audio_processors/juce_audio_processors.h>

namespace VirtualLoopStationEffects
{

/**
 * @brief Granular Delay Effect.
 * Creates a delay effect with granular processing and filtering.
 *
 * @parameters
 * - GranularDelayTime: Delay time for grains (0.01s - 2s).
 * - GrainSize: Duration of each grain (0.001s - 0.1s).
 * - GrainDensity: Rate of grain generation (0.1 - 10 Hz).
 * - Feedback: Delay feedback (0 - 1).
 * - FilterType: Type of filter applied to grains (Low-pass, High-pass, Band-pass, Notch).
 * - FilterCutoffFreq: Cutoff frequency of the grain filter (20Hz - 20kHz).
 * - FilterResonance: Resonance of the grain filter (0.1 - 10).
 * - DryWet: Dry/Wet mix (0 - 1).
 *
 * @usage
 * Add this effect to your input processing chain. Adjust parameters to create granular textures and rhythmic delays.
 */
class GranularDelayEffect  : public juce::AudioProcessorValueTreeState::Listener
{
public:
    /**
     * @brief Constructor
     * @param apvts AudioProcessorValueTreeState to manage parameters
     */
    GranularDelayEffect (juce::AudioProcessorValueTreeState& apvts);
    ~GranularDelayEffect() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels) override;
    void processBlock (juce::AudioBuffer<float>& buffer) override;
    void reset() override;

    //==============================================================================
    struct ParameterIDs
    {
        static juce::String DelayTime        ;
        static juce::String GrainSize        ;
        static juce::String GrainDensity     ;
        static juce::String Feedback         ;
        static juce::String FilterType       ;
        static juce::String FilterCutoffFreq ;
        static juce::String FilterResonance  ;
        static juce::String DryWet           ;
    };

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;

    //==============================================================================
    std::unique_ptr<juce::dsp::DelayLine<float>> delayLine;
    std::unique_ptr<juce::dsp::IIRFilter> grainFilter;
    juce::Random random;
    float grainTriggerTimer = 0.0f;
    float currentGrainSizeSamples = 0.0f;
    int grainSampleCounter = 0;

    double sampleRate = 44100.0;
    int numChannels = 2;

    float delayTimeSec = 0.2f;
    float grainSizeSec = 0.02f;
    float grainDensityHz = 2.0f;
    float feedbackAmount = 0.5f;
    int filterTypeIndex = 0; // Low-pass default
    float filterCutoffFreqHz = 2000.0f;
    float filterResonanceValue = 1.0f;
    float dryWetMixValue = 0.5f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAKS (GranularDelayEffect)
};

//==============================================================================
// Parameter IDs - Initialize static members
juce::String GranularDelayEffect::ParameterIDs::DelayTime        = "GranularDelayTime";
juce::String GranularDelayEffect::ParameterIDs::GrainSize        = "GrainSize";
juce::String GranularDelayEffect::ParameterIDs::GrainDensity     = "GrainDensity";
juce::String GranularDelayEffect::ParameterIDs::Feedback         = "GranularFeedback";
juce::String GranularDelayEffect::ParameterIDs::FilterType       = "GranularFilterType";
juce::String GranularDelayEffect::ParameterIDs::FilterCutoffFreq = "GranularFilterCutoff";
juce::String GranularDelayEffect::ParameterIDs::FilterResonance  = "GranularFilterResonance";
juce::String GranularDelayEffect::ParameterIDs::DryWet           = "GranularDryWet";


//==============================================================================
GranularDelayEffect::GranularDelayEffect (juce::AudioProcessorValueTreeState& apvts)
    : delayLine (std::make_unique<juce::dsp::DelayLine<float>>())
    , grainFilter (std::make_unique<juce::dsp::IIRFilter>())
{
    apvts.addParameterListener (ParameterIDs::DelayTime       , this);
    apvts.addParameterListener (ParameterIDs::GrainSize       , this);
    apvts.addParameterListener (ParameterIDs::GrainDensity    , this);
    apvts.addParameterListener (ParameterIDs::Feedback        , this);
    apvts.addParameterListener (ParameterIDs::FilterType      , this);
    apvts.addParameterListener (ParameterIDs::FilterCutoffFreq, this);
    apvts.addParameterListener (ParameterIDs::FilterResonance , this);
    apvts.addParameterListener (ParameterIDs::DryWet          , this);

    delayTimeSec      = *apvts.getRawParameterValue(ParameterIDs::DelayTime);
    grainSizeSec      = *apvts.getRawParameterValue(ParameterIDs::GrainSize);
    grainDensityHz    = *apvts.getRawParameterValue(ParameterIDs::GrainDensity);
    feedbackAmount    = *apvts.getRawParameterValue(ParameterIDs::Feedback);
    filterTypeIndex   = *apvts.getRawParameterValue(ParameterIDs::FilterType);
    filterCutoffFreqHz= *apvts.getRawParameterValue(ParameterIDs::FilterCutoffFreq);
    filterResonanceValue = *apvts.getRawParameterValue(ParameterIDs::FilterResonance);
    dryWetMixValue    = *apvts.getRawParameterValue(ParameterIDs::DryWet);
}

void GranularDelayEffect::prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels)
{
    this->sampleRate = sampleRate;
    this->numChannels = numChannels;
    delayLine->setMaximumDelayInSamples (static_cast<int> (2.0 * sampleRate)); // Max 2s delay
    delayLine->prepare ({ sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) numChannels });
    grainFilter->prepare ({ sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) numChannels });
    reset();
}

void GranularDelayEffect::processBlock (juce::AudioBuffer<float>& buffer)
{
    float grainDensitySamples = static_cast<float>(sampleRate) / grainDensityHz;
    currentGrainSizeSamples = grainSizeSec * static_cast<float>(sampleRate);

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* channelData = buffer.getWritePointer (channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            float inputSample = channelData[sample];
            float granularOutput = 0.0f;

            grainTriggerTimer += 1.0f;
            if (grainTriggerTimer >= grainDensitySamples)
            {
                grainTriggerTimer = 0.0f;
                grainSampleCounter = currentGrainSizeSamples;
            }

            if (grainSampleCounter > 0)
            {
                grainSampleCounter--;
                float grainReadPos = delayLine->getCurrentDelayInSamples() - (currentGrainSizeSamples - grainSampleCounter);
                grainReadPos = juce::jlimit(0.0f, delayLine->getMaximumDelayInSamples() - 1.0f, grainReadPos); // Clamp

                float grainSample = delayLine->getInterpolatedSample(channel, grainReadPos);

                // Apply filter to grain
                juce::AudioBuffer<float> grainBuffer(1, 1);
                grainBuffer.getWritePointer(0)[0] = grainSample;
                juce::dsp::AudioBlock<float> grainBlock(grainBuffer);
                juce::dsp::ProcessContextReplacing<float> grainContext(grainBlock);
                grainFilter->process(grainContext);
                granularOutput = grainBuffer.getReadPointer(0)[0];
            }


            float delayedSample = delayLine->popSample (channel);
            delayLine->pushSample (channel, inputSample + delayedSample * feedbackAmount);

            channelData[sample] = inputSample * (1.0f - dryWetMixValue) + (granularOutput + delayedSample) * dryWetMixValue;
        }
    }
}

void GranularDelayEffect::reset()
{
    delayLine->reset();
    grainFilter->reset();
    grainTriggerTimer = 0.0f;
    grainSampleCounter = 0;
}

void GranularDelayEffect::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (parameterID == ParameterIDs::DelayTime)
        delayTimeSec = newValue;
    else if (parameterID == ParameterIDs::GrainSize)
        grainSizeSec = newValue;
    else if (parameterID == ParameterIDs::GrainDensity)
        grainDensityHz = newValue;
    else if (parameterID == ParameterIDs::Feedback)
        feedbackAmount = newValue;
    else if (parameterID == ParameterIDs::FilterType)
        filterTypeIndex = static_cast<int>(newValue);
    else if (parameterID == ParameterIDs::FilterCutoffFreq)
        filterCutoffFreqHz = newValue;
    else if (parameterID == ParameterIDs::FilterResonance)
        filterResonanceValue = newValue;
    else if (parameterID == ParameterIDs::DryWet)
        dryWetMixValue = newValue;

    // Update Filter Coefficients when filter parameters change
    if (parameterID == ParameterIDs::FilterType || parameterID == ParameterIDs::FilterCutoffFreq || parameterID == ParameterIDs::FilterResonance)
    {
        juce::dsp::IIRFilter::Coefficients<float>::Ptr coefficients;
        switch (filterTypeIndex)
        {
            case 0: coefficients = juce::dsp::IIRFilter::Coefficients<float>::makeLowPass (sampleRate, filterCutoffFreqHz, filterResonanceValue); break;
            case 1: coefficients = juce::dsp::IIRFilter::Coefficients<float>::makeHighPass (sampleRate, filterCutoffFreqHz, filterResonanceValue); break;
            case 2: coefficients = juce::dsp::IIRFilter::Coefficients<float>::makeBandPass (sampleRate, filterCutoffFreqHz, filterResonanceValue); break;
            case 3: coefficients = juce::dsp::IIRFilter::Coefficients<float>::makeNotch (sampleRate, filterCutoffFreqHz, filterResonanceValue); break;
            default: coefficients = juce::dsp::IIRFilter::Coefficients<float>::makeLowPass (sampleRate, filterCutoffFreqHz, filterResonanceValue); break;
        }
        grainFilter->coefficients = coefficients;
    }
}


} // namespace VirtualLoopStationEffects