#include "DelayEffect.h"
#include <cmath>

namespace VirtualLoopStationEffects
{

DelayEffect::DelayEffect(juce::AudioProcessorValueTreeState& apvts)
    : BaseEffect(apvts)
{
    // Initialize filters with default type
    lowCutFilter.setType(juce::dsp::StateVariableTPTFilter<float>::Type::highpass);
    highCutFilter.setType(juce::dsp::StateVariableTPTFilter<float>::Type::lowpass);

    // Store parameter pointers - don't copy atomic values
    delayTimeParam = processorState.getRawParameterValue("DelayTime");
    feedbackParam = processorState.getRawParameterValue("DelayFeedback");
    directLevelParam = processorState.getRawParameterValue("DelayDirectLevel");
    lowCutFreqParam = processorState.getRawParameterValue("DelayLowCutFreq");
    highCutFreqParam = processorState.getRawParameterValue("DelayHighCutFreq");
    effectLevelParam = processorState.getRawParameterValue("DelayEffectLevel");
    
    // Initialize cached values with null checks
    updateLocalValues();
    
    // Register parameter listeners
    processorState.addParameterListener("DelayTime", this);
    processorState.addParameterListener("DelayFeedback", this);
    processorState.addParameterListener("DelayDirectLevel", this);
    processorState.addParameterListener("DelayLowCutFreq", this);
    processorState.addParameterListener("DelayHighCutFreq", this);
    processorState.addParameterListener("DelayEffectLevel", this);
    
    juce::Logger::writeToLog("DelayEffect initialized");
}

void DelayEffect::prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn)
{
    sampleRate = sampleRateIn;
    numChannels = numChannelsIn;
    
    juce::Logger::writeToLog("DelayEffect::prepareToPlay - sampleRate: " + 
                           juce::String(sampleRate) + ", channels: " + 
                           juce::String(numChannels));
    
    // Maximum delay time is 2000ms (2 seconds)
    delayBufferLength = static_cast<int>(2.0 * sampleRate);
    delayBuffer.setSize(numChannels, delayBufferLength);
    
    // Calculate actual delay time in samples
    updateDelayTime(delayTimeMs);
    
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = samplesPerBlock;
    spec.numChannels = static_cast<juce::uint32>(numChannels);

    lowCutFilter.prepare(spec);
    highCutFilter.prepare(spec);

    updateLowCutFilter(lowCutFreqString);
    updateHighCutFilter(highCutFreqString);
    
    reset();
}

void DelayEffect::reset()
{
    delayBuffer.clear();
    writeHead = 0;
    lowCutFilter.reset();
    highCutFilter.reset();
}

void DelayEffect::processBlock(juce::AudioBuffer<float>& buffer)
{
    const int numSamples = buffer.getNumSamples();
    
    // Make a copy of the dry signal
    juce::AudioBuffer<float> dryBuffer(buffer.getNumChannels(), buffer.getNumSamples());
    dryBuffer.makeCopyOf(buffer);

    for (int channel = 0; channel < buffer.getNumChannels() && channel < numChannels; ++channel)
    {
        auto* channelData = buffer.getWritePointer(channel);

        for (int sample = 0; sample < numSamples; ++sample)
        {
            // Store the current input sample (before we change it)
            float inputSample = channelData[sample];
            
            // If we have a delay buffer set up
            if (delayBufferLength > 0)
            {
                // Calculate read position
                int readHead = (writeHead - delayTimeInSamples + delayBufferLength) % delayBufferLength;
                
                // Read delayed sample
                float delayedSample = delayBuffer.getSample(channel, readHead);

                // Apply filters to the delayed signal only
                if (lowCutFilterType == frequency)
                    delayedSample = lowCutFilter.processSample(channel, delayedSample);
                if (highCutFilterType == frequency)
                    delayedSample = highCutFilter.processSample(channel, delayedSample);

                // Write input plus feedback to delay buffer
                delayBuffer.setSample(channel, writeHead, inputSample + delayedSample * feedbackLevel);

                // Replace output with delay-processed version
                channelData[sample] = delayedSample * effectLevel;
            }
            else
            {
                // No delay processing if buffer not set up
                channelData[sample] = 0.0f;
            }
        }
    }
    
    // Apply direct level by mixing with dry buffer
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        float* wetData = buffer.getWritePointer(channel);
        const float* dryData = dryBuffer.getReadPointer(channel);
        
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            wetData[i] += dryData[i] * directLevel;
        }
    }
    
    // Advance write head - we do this once per block to avoid repeated modulo operations
    // which would create a performance hit if done in the inner loop
    writeHead = (writeHead + numSamples) % delayBufferLength;
}

void DelayEffect::parameterChanged(const juce::String& parameterID, float newValue)
{
    juce::Logger::writeToLog(
        "DelayEffect::parameterChanged - ID: " + parameterID +
        ", Value: " + juce::String(newValue));

    if (parameterID == "DelayTime")
    {
        delayTimeMs = newValue;
        updateDelayTime(delayTimeMs);
    }
    else if (parameterID == "DelayFeedback")
    {
        feedbackValue = static_cast<int>(newValue);
        updateFeedback(feedbackValue);
    }
    else if (parameterID == "DelayDirectLevel")
    {
        directLevel = getLinearGainFromPercentage(newValue);
    }
    else if (parameterID == "DelayEffectLevel")
    {
        effectLevel = getLinearGainFromPercentage(newValue);
    }
    else if (parameterID == "DelayLowCutFreq")
    {
        // For choice/enum parameters, we need to get the actual string value
        auto param = dynamic_cast<juce::AudioParameterChoice*>(processorState.getParameter(parameterID));
        if (param)
        {
            lowCutFreqString = param->getCurrentValueAsText();
            updateLowCutFilter(lowCutFreqString);
        }
    }
    else if (parameterID == "DelayHighCutFreq")
    {
        // For choice/enum parameters, we need to get the actual string value
        auto param = dynamic_cast<juce::AudioParameterChoice*>(processorState.getParameter(parameterID));
        if (param)
        {
            highCutFreqString = param->getCurrentValueAsText();
            updateHighCutFilter(highCutFreqString);
        }
    }
}

void DelayEffect::updateLocalValues()
{
    // Safely update local values from atomic parameters with null checks
    if (delayTimeParam) 
    {
        delayTimeMs = *delayTimeParam;
        updateDelayTime(delayTimeMs);
    }
    
    if (feedbackParam) 
    {
        feedbackValue = static_cast<int>(*feedbackParam);
        updateFeedback(feedbackValue);
    }
    
    if (directLevelParam) 
        directLevel = getLinearGainFromPercentage(*directLevelParam);
        
    if (effectLevelParam) 
        effectLevel = getLinearGainFromPercentage(*effectLevelParam);
        
    if (lowCutFreqParam)
    {
        auto param = dynamic_cast<juce::AudioParameterChoice*>(processorState.getParameter("DelayLowCutFreq"));
        if (param)
        {
            lowCutFreqString = param->getCurrentValueAsText();
            updateLowCutFilter(lowCutFreqString);
        }
    }
    
    if (highCutFreqParam)
    {
        auto param = dynamic_cast<juce::AudioParameterChoice*>(processorState.getParameter("DelayHighCutFreq"));
        if (param)
        {
            highCutFreqString = param->getCurrentValueAsText();
            updateHighCutFilter(highCutFreqString);
        }
    }
}

void DelayEffect::updateDelayTime(float timeInMilliseconds)
{
    delayTimeInSamples = static_cast<int>((timeInMilliseconds / 1000.0) * sampleRate);
    if (delayTimeInSamples > delayBufferLength)
        delayTimeInSamples = delayBufferLength; // Limit to buffer length
}

void DelayEffect::updateFeedback(int feedback)
{
    // Scale feedback (1-16) to a gain value (0.0 to ~0.95)
    feedbackLevel = juce::jmap(static_cast<float>(feedback), 1.0f, 16.0f, 0.0f, 0.95f);
}

void DelayEffect::updateLowCutFilter(const juce::String& frequencyString)
{
    if (frequencyString == "FLAT")
    {
        lowCutFilterType = flat;
    }
    else
    {
        lowCutFilterType = frequency;
        float cutoffFreq = getCutoffFrequencyFromString(frequencyString);
        lowCutFilter.setCutoffFrequency(cutoffFreq);
        lowCutFilter.setResonance(0.7f); // Standard Q value
    }
}

void DelayEffect::updateHighCutFilter(const juce::String& frequencyString)
{
    if (frequencyString == "FLAT")
    {
        highCutFilterType = flat;
    }
    else
    {
        highCutFilterType = frequency;
        float cutoffFreq = getCutoffFrequencyFromString(frequencyString);
        highCutFilter.setCutoffFrequency(cutoffFreq);
        highCutFilter.setResonance(0.7f); // Standard Q value
    }
}

float DelayEffect::getLinearGainFromPercentage(float percentage)
{
    return percentage / 100.0f;
}

float DelayEffect::getCutoffFrequencyFromString(const juce::String& frequencyString)
{
    // Parse strings like "100 Hz" or "1.0 kHz"
    juce::String freqString = frequencyString;
    
    if (freqString.containsIgnoreCase("kHz"))
    {
        freqString = freqString.upToLastOccurrenceOf(" kHz", false, true);
        return freqString.getFloatValue() * 1000.0f; // Convert kHz to Hz
    }
    else if (freqString.containsIgnoreCase("Hz"))
    {
        freqString = freqString.upToLastOccurrenceOf(" Hz", false, true);
        return freqString.getFloatValue();
    }
    
    // Default return if frequency cannot be parsed
    return 1000.0f;
}

void DelayEffect::setParameterValue(int paramIndex, float normalizedValue)
{
    juce::Logger::writeToLog(
        "DelayEffect::setParameterValue - Index: " +
        juce::String(paramIndex) + ", Value: " + juce::String(normalizedValue));

    switch (paramIndex)
    {
        case 0: // Time
            delayTimeMs = normalizedValue * 1999.0f + 1.0f; // Map to 1ms - 2000ms
            updateDelayTime(delayTimeMs);
            break;
            
        case 1: // Feedback
            feedbackValue = static_cast<int>(normalizedValue * 15.0f) + 1; // Map to 1-16
            updateFeedback(feedbackValue);
            break;
            
        case 2: // Direct Level
            directLevel = normalizedValue; // Already 0-100%
            break;
            
        case 3: // Low Cut Freq - handled through parameter selection
            {
                auto param = dynamic_cast<juce::AudioParameterChoice*>(processorState.getParameter("DelayLowCutFreq"));
                if (param)
                {
                    int index = static_cast<int>(normalizedValue * (param->choices.size() - 1));
                    param->setValueNotifyingHost(static_cast<float>(index) / (param->choices.size() - 1));
                    lowCutFreqString = param->getCurrentValueAsText();
                    updateLowCutFilter(lowCutFreqString);
                }
            }
            break;
            
        case 4: // High Cut Freq - handled through parameter selection
            {
                auto param = dynamic_cast<juce::AudioParameterChoice*>(processorState.getParameter("DelayHighCutFreq"));
                if (param)
                {
                    int index = static_cast<int>(normalizedValue * (param->choices.size() - 1));
                    param->setValueNotifyingHost(static_cast<float>(index) / (param->choices.size() - 1));
                    highCutFreqString = param->getCurrentValueAsText();
                    updateHighCutFilter(highCutFreqString);
                }
            }
            break;
            
        case 5: // Effect Level
            effectLevel = normalizedValue * 1.2f; // Map to 0-120%
            break;
            
        default:
            juce::Logger::writeToLog("WARNING: Unknown parameter index: " + juce::String(paramIndex));
            break;
    }
}

float DelayEffect::getParameterValue(int paramIndex) const
{
    switch (paramIndex)
    {
        case 0: // Time
            return (delayTimeMs - 1.0f) / 1999.0f; // Map from 1ms-2000ms to 0-1
            
        case 1: // Feedback
            return static_cast<float>(feedbackValue - 1) / 15.0f; // Map from 1-16 to 0-1
            
        case 2: // Direct Level
            return directLevel; // Already 0-1
            
        case 3: // Low Cut Freq
            {
                auto param = dynamic_cast<juce::AudioParameterChoice*>(processorState.getParameter("DelayLowCutFreq"));
                if (param)
                {
                    return param->getIndex() / static_cast<float>(param->choices.size() - 1);
                }
                return 0.0f;
            }
            
        case 4: // High Cut Freq
            {
                auto param = dynamic_cast<juce::AudioParameterChoice*>(processorState.getParameter("DelayHighCutFreq"));
                if (param)
                {
                    return param->getIndex() / static_cast<float>(param->choices.size() - 1);
                }
                return 0.0f;
            }
            
        case 5: // Effect Level
            return effectLevel / 1.2f; // Map from 0-120% to 0-1
            
        default:
            return 0.0f;
    }
}


} // namespace VirtualLoopStationEffects
