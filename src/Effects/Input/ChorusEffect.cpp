#include "ChorusEffect.h"
#include <cmath>

namespace VirtualLoopStationEffects
{

ChorusEffect::ChorusEffect(juce::AudioProcessorValueTreeState& apvts)
    : BaseEffect(apvts)
{
    // Store parameter pointers - don't copy atomic values
    rateParam = processorState.getRawParameterValue("ChorusRate");
    depthParam = processorState.getRawParameterValue("ChorusDepth");
    directLevelParam = processorState.getRawParameterValue("ChorusDirectLevel");
    effectLevelParam = processorState.getRawParameterValue("ChorusEffectLevel");
    
    // Initialize cached values with null checks
    updateLocalValues();
    
    // Setup phase offsets for stereo effect
    lfoPhaseOffset = { 0.0f, juce::MathConstants<float>::pi }; // 180-degree phase difference
    
    // Register parameter listeners
    processorState.addParameterListener("ChorusRate", this);
    processorState.addParameterListener("ChorusDepth", this);
    processorState.addParameterListener("ChorusDirectLevel", this);
    processorState.addParameterListener("ChorusLowCutFreq", this);
    processorState.addParameterListener("ChorusHighCutFreq", this);
    processorState.addParameterListener("ChorusEffectLevel", this);
    
    juce::Logger::writeToLog("ChorusEffect initialized");
}

void ChorusEffect::prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn)
{
    sampleRate = sampleRateIn;
    numChannels = numChannelsIn;
    
    juce::Logger::writeToLog("ChorusEffect::prepareToPlay - sampleRate: " + 
                           juce::String(sampleRate) + ", channels: " + 
                           juce::String(numChannels));
    
    // Setup process spec
    processSpec.sampleRate = sampleRate;
    processSpec.maximumBlockSize = samplesPerBlock;
    processSpec.numChannels = numChannels;
    
    // Initialize internal DSP components
    delayLines.resize(numChannels);
    lfos.resize(numChannels);
    lowCutFilters.resize(numChannels);
    highCutFilters.resize(numChannels);
    
    for (int channel = 0; channel < numChannels; ++channel)
    {
        // Create and prepare delay lines
        delayLines[channel] = std::make_unique<juce::dsp::DelayLine<float>>(maxDelayInSeconds * sampleRate);
        delayLines[channel]->prepare(processSpec);
        
        // Create and prepare LFOs with sine wave function
        lfos[channel] = std::make_unique<juce::dsp::Oscillator<float>>();
        lfos[channel]->initialise([](float x) { return std::sin(x); });
        
        // Set initial phase based on channel index - fixed to avoid using setPhase()
        // Instead, we'll adjust the phase offset during processing
        lfos[channel]->prepare(processSpec);
    }
    
    // Initial setup of parameters
    updateLFOFrequency();
    updateFilters();
    
    reset();
}

void ChorusEffect::processBlock(juce::AudioBuffer<float>& buffer)
{
    juce::ScopedNoDenormals noDenormals;
    
    const int numSamples = buffer.getNumSamples();
    
    // Convert percentage values to useful ranges
    float normalizedRate = rateValue / 100.0f;
    float normalizedDepth = depthValue / 100.0f;
    float normalizedDirectLevel = directLevelValue / 100.0f;
    float normalizedEffectLevel = effectLevelValue / 100.0f;
    
    // Make a copy of the dry signal for mixing
    juce::AudioBuffer<float> dryBuffer;
    dryBuffer.makeCopyOf(buffer);
    
    // Process each channel
    for (int channel = 0; channel < buffer.getNumChannels() && channel < numChannels; ++channel)
    {
        auto* channelData = buffer.getWritePointer(channel);
        
        // Apply phase offset based on channel for stereo effect
        float phaseOffset = (channel % 2 == 0) ? 0.0f : juce::MathConstants<float>::pi;
        
        for (int sample = 0; sample < numSamples; ++sample)
        {
            // Get input sample
            float inputSample = channelData[sample];
            
            // Generate LFO value for modulating delay time, applying the channel's phase offset
            float lfoValue = std::sin(lfos[channel]->processSample(0.0f) + phaseOffset);
            
            // Calculate modulated delay time: base delay (10ms) + modulation
            float delayTimeSec = 0.01f * (1.0f + lfoValue * normalizedDepth);
            float delayTimeSamples = delayTimeSec * sampleRate;
            
            // Set delay time
            delayLines[channel]->setDelay(delayTimeSamples);
            
            // Process through delay line
            delayLines[channel]->pushSample(0, inputSample);
            float delayedSample = delayLines[channel]->popSample(0);
            
            // Apply filters to the delayed (wet) signal only if they exist
            if (lowCutFilters[channel] != nullptr && lowCutFilters[channel]->coefficients != nullptr) {
                delayedSample = lowCutFilters[channel]->processSample(delayedSample);
            }
            
            if (highCutFilters[channel] != nullptr && highCutFilters[channel]->coefficients != nullptr) {
                delayedSample = highCutFilters[channel]->processSample(delayedSample);
            }
            
            // Apply effect level to the processed sample
            channelData[sample] = delayedSample * normalizedEffectLevel;
        }
    }
    
    // Mix with dry signal according to direct level
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        float* wetData = buffer.getWritePointer(channel);
        const float* dryData = dryBuffer.getReadPointer(channel);
        
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            // Add dry signal according to direct level
            wetData[i] += dryData[i] * normalizedDirectLevel;
        }
    }
}

void ChorusEffect::reset()
{
    // Reset all internal processors
    for (int channel = 0; channel < numChannels; ++channel)
    {
        if (delayLines[channel]) delayLines[channel]->reset();
        if (lfos[channel]) lfos[channel]->reset();
        if (lowCutFilters[channel]) lowCutFilters[channel]->reset();
        if (highCutFilters[channel]) highCutFilters[channel]->reset();
    }
}

void ChorusEffect::parameterChanged(const juce::String& parameterID, float newValue)
{
    juce::Logger::writeToLog(
        "ChorusEffect::parameterChanged - ID: " + parameterID +
        ", Value: " + juce::String(newValue));

    if (parameterID == "ChorusRate")
    {
        rateValue = newValue;
        updateLFOFrequency();
    }
    else if (parameterID == "ChorusDepth")
    {
        depthValue = newValue;
    }
    else if (parameterID == "ChorusDirectLevel")
    {
        directLevelValue = newValue;
    }
    else if (parameterID == "ChorusEffectLevel")
    {
        effectLevelValue = newValue;
    }
    else if (parameterID == "ChorusLowCutFreq")
    {
        // For choice parameters, get the string value
        auto param = dynamic_cast<juce::AudioParameterChoice*>(processorState.getParameter(parameterID));
        if (param)
        {
            lowCutFreqString = param->getCurrentValueAsText();
            updateFilters();
        }
    }
    else if (parameterID == "ChorusHighCutFreq")
    {
        // For choice parameters, get the string value
        auto param = dynamic_cast<juce::AudioParameterChoice*>(processorState.getParameter(parameterID));
        if (param)
        {
            highCutFreqString = param->getCurrentValueAsText();
            updateFilters();
        }
    }
}

void ChorusEffect::updateLocalValues()
{
    // Safely update local values from atomic parameters with null checks
    if (rateParam) rateValue = *rateParam;
    if (depthParam) depthValue = *depthParam;
    if (directLevelParam) directLevelValue = *directLevelParam;
    if (effectLevelParam) effectLevelValue = *effectLevelParam;
    
    // For choice parameters, get the string values
    auto lowCutParam = dynamic_cast<juce::AudioParameterChoice*>(processorState.getParameter("ChorusLowCutFreq"));
    if (lowCutParam) lowCutFreqString = lowCutParam->getCurrentValueAsText();
    
    auto highCutParam = dynamic_cast<juce::AudioParameterChoice*>(processorState.getParameter("ChorusHighCutFreq"));
    if (highCutParam) highCutFreqString = highCutParam->getCurrentValueAsText();
}

float ChorusEffect::getFrequencyFromString(const juce::String& freqString) const
{
    if (freqString == "FLAT")
        return 0.0f;
    
    if (freqString.containsIgnoreCase("kHz"))
    {
        juce::String valueStr = freqString.upToLastOccurrenceOf(" kHz", false, true);
        return valueStr.getFloatValue() * 1000.0f; // Convert kHz to Hz
    }
    else if (freqString.containsIgnoreCase("Hz"))
    {
        juce::String valueStr = freqString.upToLastOccurrenceOf(" Hz", false, true);
        return valueStr.getFloatValue();
    }
    
    return 0.0f; // Default if parsing fails
}

void ChorusEffect::updateFilters()
{
    float lowCutFreqHz = getFrequencyFromString(lowCutFreqString);
    float highCutFreqHz = getFrequencyFromString(highCutFreqString);
    
    // Set coefficients for each channel's filters
    for (int channel = 0; channel < numChannels; ++channel)
    {
        // Create filters if they don't exist yet
        if (lowCutFilters[channel] == nullptr) {
            lowCutFilters[channel] = std::make_unique<juce::dsp::IIR::Filter<float>>();
        }
        
        if (highCutFilters[channel] == nullptr) {
            highCutFilters[channel] = std::make_unique<juce::dsp::IIR::Filter<float>>();
        }
        
        // Low cut (high-pass) filter
        auto* lowFilter = lowCutFilters[channel].get();
        if (lowFilter != nullptr) {
            if (lowCutFreqHz > 0.0f) {
                // Create high-pass filter coefficients
                auto coeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, lowCutFreqHz);
                lowFilter->coefficients = coeffs; // This will correctly increment the reference count
            } else {
                // For "FLAT" response - use allpass filter at a high frequency
                auto coeffs = juce::dsp::IIR::Coefficients<float>::makeAllPass(sampleRate, 1000.0f);
                lowFilter->coefficients = coeffs; // This will correctly increment the reference count
            }
        }
        
        // High cut (low-pass) filter
        auto* highFilter = highCutFilters[channel].get();
        if (highFilter != nullptr) {
            if (highCutFreqHz > 0.0f) {
                // Create low-pass filter coefficients
                auto coeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, highCutFreqHz);
                highFilter->coefficients = coeffs; // This will correctly increment the reference count
            } else {
                // For "FLAT" response - use allpass filter at a high frequency
                auto coeffs = juce::dsp::IIR::Coefficients<float>::makeAllPass(sampleRate, 1000.0f);
                highFilter->coefficients = coeffs; // This will correctly increment the reference count
            }
        }
    }
}

void ChorusEffect::updateLFOFrequency()
{
    // Map rate (0-100) to LFO frequency range (0.1Hz - 5Hz)
    float rateNormalized = rateValue / 100.0f;
    float lfoFreq = 0.1f + rateNormalized * 4.9f; // 0.1Hz to 5Hz
    
    // Set frequency for all LFOs
    for (auto& lfo : lfos)
    {
        if (lfo) lfo->setFrequency(lfoFreq);
    }
}

void ChorusEffect::setParameterValue(int paramIndex, float normalizedValue)
{
    juce::Logger::writeToLog(
        "ChorusEffect::setParameterValue - Index: " +
        juce::String(paramIndex) + ", Value: " + juce::String(normalizedValue));

    switch (paramIndex)
    {
        case 0: // Rate
            rateValue = normalizedValue;
            updateLFOFrequency();
            break;
            
        case 1: // Depth
            depthValue = normalizedValue;
            break;
            
        case 2: // Direct Level
            directLevelValue = normalizedValue;
            break;
            
        case 3: // Low Cut Freq - special handling for choice parameters
            {
                auto param = dynamic_cast<juce::AudioParameterChoice*>(processorState.getParameter("ChorusLowCutFreq"));
                if (param)
                {
                    int index = static_cast<int>(normalizedValue * (param->choices.size() - 1));
                    param->setValueNotifyingHost(static_cast<float>(index) / (param->choices.size() - 1));
                    lowCutFreqString = param->getCurrentValueAsText();
                    updateFilters();
                }
            }
            break;
            
        case 4: // High Cut Freq - special handling for choice parameters
            {
                auto param = dynamic_cast<juce::AudioParameterChoice*>(processorState.getParameter("ChorusHighCutFreq"));
                if (param)
                {
                    int index = static_cast<int>(normalizedValue * (param->choices.size() - 1));
                    param->setValueNotifyingHost(static_cast<float>(index) / (param->choices.size() - 1));
                    highCutFreqString = param->getCurrentValueAsText();
                    updateFilters();
                }
            }
            break;
            
        case 5: // Effect Level
            effectLevelValue = normalizedValue;
            break;
            
        default:
            juce::Logger::writeToLog("WARNING: Unknown parameter index: " + juce::String(paramIndex));
            break;
    }
}

float ChorusEffect::getParameterValue(int paramIndex) const
{
    switch (paramIndex)
    {
        case 0: // Rate
            return rateValue / 100.0f; // Normalize to 0-1
            
        case 1: // Depth
            return depthValue / 100.0f; // Normalize to 0-1
            
        case 2: // Direct Level
            return directLevelValue / 100.0f; // Normalize to 0-1
            
        case 3: // Low Cut Freq
            {
                auto param = dynamic_cast<juce::AudioParameterChoice*>(processorState.getParameter("ChorusLowCutFreq"));
                if (param)
                    return static_cast<float>(param->getIndex()) / (param->choices.size() - 1);
                return 0.0f;
            }
            
        case 4: // High Cut Freq
            {
                auto param = dynamic_cast<juce::AudioParameterChoice*>(processorState.getParameter("ChorusHighCutFreq"));
                if (param)
                    return static_cast<float>(param->getIndex()) / (param->choices.size() - 1);
                return 0.0f;
            }
            
        case 5: // Effect Level
            return effectLevelValue / 100.0f; // Normalize to 0-1
            
        default:
            return 0.0f;
    }
}

} // namespace VirtualLoopStationEffects
