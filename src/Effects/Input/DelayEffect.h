#include <juce_audio_processors/juce_audio_processors.h>

namespace VirtualLoopStationEffects
{

/**
 * @brief Delay Effect.
 * Classic delay effect with feedback and optional filtering.
 *
 * @parameters
 * - DelayTime: Delay time in seconds (0.01s - 2s).
 * - Feedback: Delay feedback (0 - 1).
 * - FilterType: Filter type for delayed signal (None, Low-pass, High-pass - enum).
 * - FilterCutoff: Cutoff frequency for the delay filter (20Hz - 20kHz).
 * - DryWet: Dry/Wet mix (0 - 1).
 *
 * @usage
 * Creates echo-like repetitions of the audio signal.
 */
class DelayEffect  : public juce::AudioProcessorValueTreeState::Listener
{
public:
    DelayEffect (juce::AudioProcessorValueTreeState& apvts);
    ~DelayEffect() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels) override;
    void processBlock (juce::AudioBuffer<float>& buffer) override;
    void reset() override;

    struct ParameterIDs
    {
        static juce::String DelayTime;
        static juce::String Feedback;
        static juce::String FilterType;
        static juce::String FilterCutoff;
        static juce::String DryWet;
    };

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;

    std::unique_ptr<juce::dsp::DelayLine<float>> delayLine;
    std::unique_ptr<juce::dsp::IIRFilter> delayFilter;
    double sampleRate = 44100.0;
    int numChannels = 2;

    float delayTimeSecValue = 0.2f;
    float feedbackValue = 0.5f;
    int filterTypeIndex = 0; // None default
    float filterCutoffFreqHz = 2000.0f;
    float dryWetMixValue = 0.5f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAKS (DelayEffect)
};

//==============================================================================
// Parameter IDs - Initialize static members
juce::String DelayEffect::ParameterIDs::DelayTime    = "DelayTime";
juce::String DelayEffect::ParameterIDs::Feedback     = "DelayFeedback";
juce::String DelayEffect::ParameterIDs::FilterType   = "DelayFilterType";
juce::String DelayEffect::ParameterIDs::FilterCutoff = "DelayFilterCutoff";
juce::String DelayEffect::ParameterIDs::DryWet       = "DelayDryWet";


//==============================================================================
DelayEffect::DelayEffect (juce::AudioProcessorValueTreeState& apvts)
    : delayLine (std::make_unique<juce::dsp::DelayLine<float>>())
    , delayFilter (std::make_unique<juce::dsp::IIRFilter>())
{
    apvts.addParameterListener (ParameterIDs::DelayTime   , this);
    apvts.addParameterListener (ParameterIDs::Feedback    , this);
    apvts.addParameterListener (ParameterIDs::FilterType  , this);
    apvts.addParameterListener (ParameterIDs::FilterCutoff, this);
    apvts.addParameterListener (ParameterIDs::DryWet      , this);

    delayTimeSecValue   = *apvts.getRawParameterValue(ParameterIDs::DelayTime);
    feedbackValue       = *apvts.getRawParameterValue(ParameterIDs::Feedback);
    filterTypeIndex     = *apvts.getRawParameterValue(ParameterIDs::FilterType);
    filterCutoffFreqHz  = *apvts.getRawParameterValue(ParameterIDs::FilterCutoff);
    dryWetMixValue      = *apvts.getRawParameterValue(ParameterIDs::DryWet);
}

void DelayEffect::prepareToPlay (double sampleRate, int samplesPerBlock, int numChannels)
{
    this->sampleRate = sampleRate;
    this->numChannels = numChannels;
    delayLine->setMaximumDelayInSamples (static_cast<int> (2.0 * sampleRate)); // Max 2s delay
    delayLine->prepare ({ sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) numChannels });
    delayFilter->prepare ({ sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) numChannels });
    reset();
}

void DelayEffect::processBlock (juce::AudioBuffer<float>& buffer)
{
    delayLine->setDelay (delayTimeSecValue * sampleRate);

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* channelData = buffer.getWritePointer (channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            float inputSample = channelData[sample];
            float delayedSample = delayLine->popSample (channel);
            float delayOutput = delayedSample;

            // Apply filter to delayed signal before feedback (if filter is enabled)
            if (filterTypeIndex != 0) // 0 is "None" filter
            {
                juce::AudioBuffer<float> filterBuffer(1, 1);
                filterBuffer.getWritePointer(0)[0] = delayedSample;
                juce::dsp::AudioBlock<float> filterBlock(filterBuffer);
                juce::dsp::ProcessContextReplacing<float> filterContext(filterBlock);
                delayFilter->process(filterContext);
                delayOutput = filterBuffer.getReadPointer(0)[0];
            }

            delayLine->pushSample (channel, inputSample + delayOutput * feedbackValue);

            channelData[sample] = inputSample * (1.0f - dryWetMixValue) + delayOutput * dryWetMixValue;
        }
    }
}

void DelayEffect::reset()
{
    delayLine->reset();
    delayFilter->reset();
}

void DelayEffect::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (parameterID == ParameterIDs::DelayTime)
        delayTimeSecValue = newValue;
    else if (parameterID == ParameterIDs::Feedback)
        feedbackValue = newValue;
    else if (parameterID == ParameterIDs::FilterType)
        filterTypeIndex = static_cast<int>(newValue);
    else if (parameterID == ParameterIDs::FilterCutoff)
        filterCutoffFreqHz = newValue;
    else if (parameterID == ParameterIDs::DryWet)
        dryWetMixValue = newValue;

    // Update Delay Filter Coefficients
    if (parameterID == ParameterIDs::FilterType || parameterID == ParameterIDs::FilterCutoff)
    {
        juce::dsp::IIRFilter::Coefficients<float>::Ptr coefficients;
        if (filterTypeIndex == 1) // Low-pass
            coefficients = juce::dsp::IIRFilter::Coefficients<float>::makeLowPass (sampleRate, filterCutoffFreqHz, 1.0f);
        else if (filterTypeIndex == 2) // High-pass
            coefficients = juce::dsp::IIRFilter::Coefficients<float>::makeHighPass (sampleRate, filterCutoffFreqHz, 1.0f);
        else // None (or default to no filter)
            coefficients = juce::dsp::IIRFilter::Coefficients<float>::makeAllPass(); // All-pass for "no filter" effect
        delayFilter->coefficients = coefficients;
    }
}

} // namespace VirtualLoopStationEffects