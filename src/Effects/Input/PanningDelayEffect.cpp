#include "PanningDelayEffect.h"
#include <cmath>

namespace VirtualLoopStationEffects
{

PanningDelayEffect::PanningDelayEffect(juce::AudioProcessorValueTreeState& apvts)
    : BaseEffect(apvts),
      leftDelay(std::make_unique<juce::dsp::DelayLine<float>>()),
      rightDelay(std::make_unique<juce::dsp::DelayLine<float>>())
{
    // Initialize filters with default type
    lowCutFilterLeft.setType(juce::dsp::StateVariableTPTFilter<float>::Type::highpass);
    lowCutFilterRight.setType(juce::dsp::StateVariableTPTFilter<float>::Type::highpass);
    highCutFilterLeft.setType(juce::dsp::StateVariableTPTFilter<float>::Type::lowpass);
    highCutFilterRight.setType(juce::dsp::StateVariableTPTFilter<float>::Type::lowpass);

    // Store parameter pointers
    delayTimeParam = processorState.getRawParameterValue("PanningDelayTime");
    feedbackParam = processorState.getRawParameterValue("PanningDelayFeedback");
    directLevelParam = processorState.getRawParameterValue("PanningDelayDirectLevel");
    lowCutFreqParam = processorState.getRawParameterValue("PanningDelayLowCutFreq");
    highCutFreqParam = processorState.getRawParameterValue("PanningDelayHighCutFreq");
    effectLevelParam = processorState.getRawParameterValue("PanningDelayEffectLevel");
    
    // Initialize cached values with null checks
    updateLocalValues();
    
    // Register parameter listeners
    processorState.addParameterListener("PanningDelayTime", this);
    processorState.addParameterListener("PanningDelayFeedback", this);
    processorState.addParameterListener("PanningDelayDirectLevel", this);
    processorState.addParameterListener("PanningDelayLowCutFreq", this);
    processorState.addParameterListener("PanningDelayHighCutFreq", this);
    processorState.addParameterListener("PanningDelayEffectLevel", this);
    
    juce::Logger::writeToLog("PanningDelayEffect initialized");
}

void PanningDelayEffect::prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn)
{
    sampleRate = sampleRateIn;
    numChannels = numChannelsIn;
    
    juce::Logger::writeToLog("PanningDelayEffect::prepareToPlay - sampleRate: " + 
                           juce::String(sampleRate) + ", channels: " + 
                           juce::String(numChannels));
    
    // Maximum delay time is 2000ms (2 seconds)
    delayBufferLength = static_cast<int>(2.0 * sampleRate);
    leftDelay->setMaximumDelayInSamples(delayBufferLength);
    rightDelay->setMaximumDelayInSamples(delayBufferLength);
    
    // Calculate actual delay time in samples
    delayTimeSamples = static_cast<int>(delayTimeMs / 1000.0 * sampleRate);
    
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = samplesPerBlock;
    spec.numChannels = 1; // Each filter handles 1 channel
    
    leftDelay->prepare(spec);
    rightDelay->prepare(spec);
    
    lowCutFilterLeft.prepare(spec);
    lowCutFilterRight.prepare(spec);
    highCutFilterLeft.prepare(spec);
    highCutFilterRight.prepare(spec);
    
    // Update filter settings based on current parameters
    updateFilterCoefficients();
    
    reset();
}

void PanningDelayEffect::reset()
{
    leftDelay->reset();
    rightDelay->reset();
    lowCutFilterLeft.reset();
    lowCutFilterRight.reset();
    highCutFilterLeft.reset();
    highCutFilterRight.reset();
    currentRepeat = 0;
}

void PanningDelayEffect::processBlock(juce::AudioBuffer<float>& buffer)
{
    const int numSamples = buffer.getNumSamples();
    
    // Ensure we have at least 2 channels
    if (buffer.getNumChannels() < 2) return;
    
    // Make a copy of the dry signal for direct level mixing
    juce::AudioBuffer<float> dryBuffer(buffer.getNumChannels(), buffer.getNumSamples());
    dryBuffer.makeCopyOf(buffer);
    
    float* leftChannelData = buffer.getWritePointer(0);
    float* rightChannelData = buffer.getWritePointer(1);
    
    // Apply delay processing
    for (int sample = 0; sample < numSamples; ++sample)
    {
        // Get the original input samples
        float inL = leftChannelData[sample];
        float inR = rightChannelData[sample];
        
        // Read from delay lines
        float delayedL = leftDelay->popSample(0);
        float delayedR = rightDelay->popSample(0);
        
        // Pan delay taps between left and right
        float pannedL = delayedL;
        float pannedR = delayedR;
        
        if (numRepeats > 0)
        {
            // Calculate pan amount based on current repeat
            float panAmount = ((currentRepeat % 2) == 0) ? 0.3f : -0.3f;  // Alternate left/right
            
            // Apply panning - positive panAmount means more right
            if (panAmount > 0.0f)
            {
                pannedL *= (1.0f - panAmount);
                pannedR *= 1.0f;
            }
            else // negative panAmount means more left
            {
                pannedL *= 1.0f;
                pannedR *= (1.0f + panAmount);
            }
        }
        
        // Apply filters to the delay signal
        float filteredL = pannedL;
        float filteredR = pannedR;
        
        // Apply low cut if enabled
        if (lowCutFilterType == frequency)
        {
            filteredL = lowCutFilterLeft.processSample(0, filteredL);
            filteredR = lowCutFilterRight.processSample(0, filteredR);
        }
        
        // Apply high cut if enabled
        if (highCutFilterType == frequency)
        {
            filteredL = highCutFilterLeft.processSample(0, filteredL);
            filteredR = highCutFilterRight.processSample(0, filteredR);
        }
        
        // Calculate feedback amount
        float feedbackAmount = numRepeats > 0 ? juce::jmap(static_cast<float>(numRepeats), 1.0f, 16.0f, 0.1f, 0.6f) : 0.0f;
        
        // Write back to delay lines with feedback
        leftDelay->pushSample(0, inL + filteredL * feedbackAmount);
        rightDelay->pushSample(0, inR + filteredR * feedbackAmount);
        
        // Clear original output to prepare for mixing
        leftChannelData[sample] = 0.0f;
        rightChannelData[sample] = 0.0f;
        
        // Mix direct signal and delayed/filtered signal with appropriate levels
        leftChannelData[sample] += dryBuffer.getSample(0, sample) * directLevel;
        rightChannelData[sample] += dryBuffer.getSample(1, sample) * directLevel;
        
        leftChannelData[sample] += filteredL * effectLevel;
        rightChannelData[sample] += filteredR * effectLevel;
    }
    
    // Advance repeat counter for next panning
    currentRepeat = (currentRepeat + 1) % (numRepeats > 0 ? numRepeats : 1);
}

void PanningDelayEffect::parameterChanged(const juce::String& parameterID, float newValue)
{
    juce::Logger::writeToLog(
        "PanningDelayEffect::parameterChanged - ID: " + parameterID +
        ", Value: " + juce::String(newValue));

    if (parameterID == "PanningDelayTime")
    {
        delayTimeMs = newValue;
        if (sampleRate > 0.0)
        {
            delayTimeSamples = static_cast<int>(delayTimeMs / 1000.0 * sampleRate);
        }
    }
    else if (parameterID == "PanningDelayFeedback")
    {
        numRepeats = static_cast<int>(newValue);
    }
    else if (parameterID == "PanningDelayDirectLevel")
    {
        directLevel = newValue / 100.0f; // Convert from percentage to 0-1 range
    }
    else if (parameterID == "PanningDelayEffectLevel")
    {
        effectLevel = newValue / 100.0f; // Convert from percentage to 0-1.2 range
    }
    else if (parameterID == "PanningDelayLowCutFreq")
    {
        // For choice/enum parameters, we need to get the actual string value
        auto param = dynamic_cast<juce::AudioParameterChoice*>(processorState.getParameter(parameterID));
        if (param)
        {
            lowCutFreqString = param->getCurrentValueAsText();
            updateFilterCoefficients();
        }
    }
    else if (parameterID == "PanningDelayHighCutFreq")
    {
        // For choice/enum parameters, we need to get the actual string value
        auto param = dynamic_cast<juce::AudioParameterChoice*>(processorState.getParameter(parameterID));
        if (param)
        {
            highCutFreqString = param->getCurrentValueAsText();
            updateFilterCoefficients();
        }
    }
}

void PanningDelayEffect::updateLocalValues()
{
    // Safely update local values from atomic parameters with null checks
    if (delayTimeParam) 
    {
        delayTimeMs = *delayTimeParam;
        if (sampleRate > 0.0)
        {
            delayTimeSamples = static_cast<int>(delayTimeMs / 1000.0 * sampleRate);
        }
    }
    
    if (feedbackParam) 
    {
        numRepeats = static_cast<int>(*feedbackParam);
    }
    
    if (directLevelParam) 
        directLevel = *directLevelParam / 100.0f;
        
    if (effectLevelParam) 
        effectLevel = *effectLevelParam / 100.0f;
        
    if (lowCutFreqParam)
    {
        auto param = dynamic_cast<juce::AudioParameterChoice*>(processorState.getParameter("PanningDelayLowCutFreq"));
        if (param)
        {
            lowCutFreqString = param->getCurrentValueAsText();
        }
    }
    
    if (highCutFreqParam)
    {
        auto param = dynamic_cast<juce::AudioParameterChoice*>(processorState.getParameter("PanningDelayHighCutFreq"));
        if (param)
        {
            highCutFreqString = param->getCurrentValueAsText();
        }
    }
    
    // Update filter coefficients based on the current parameters
    updateFilterCoefficients();
}

void PanningDelayEffect::updateFilterCoefficients()
{
    // Low cut filter setup
    if (lowCutFreqString == "FLAT")
    {
        lowCutFilterType = flat;
    }
    else
    {
        lowCutFilterType = frequency;
        float cutoffFreq = getCutoffFrequencyFromString(lowCutFreqString);
        
        lowCutFilterLeft.setCutoffFrequency(cutoffFreq);
        lowCutFilterRight.setCutoffFrequency(cutoffFreq);
        
        lowCutFilterLeft.setResonance(0.7f);
        lowCutFilterRight.setResonance(0.7f);
    }
    
    // High cut filter setup
    if (highCutFreqString == "FLAT")
    {
        highCutFilterType = flat;
    }
    else
    {
        highCutFilterType = frequency;
        float cutoffFreq = getCutoffFrequencyFromString(highCutFreqString);
        
        highCutFilterLeft.setCutoffFrequency(cutoffFreq);
        highCutFilterRight.setCutoffFrequency(cutoffFreq);
        
        highCutFilterLeft.setResonance(0.7f);
        highCutFilterRight.setResonance(0.7f);
    }
}

float PanningDelayEffect::getCutoffFrequencyFromString(const juce::String& frequencyString)
{
    // Parse strings like "100Hz" or "1.25kHz"
    juce::String freqString = frequencyString.trim();
    
    if (freqString.containsIgnoreCase("kHz"))
    {
        freqString = freqString.upToLastOccurrenceOf("kHz", false, true).trim();
        return freqString.getFloatValue() * 1000.0f; // Convert kHz to Hz
    }
    else if (freqString.containsIgnoreCase("Hz"))
    {
        freqString = freqString.upToLastOccurrenceOf("Hz", false, true).trim();
        return freqString.getFloatValue();
    }
    
    // Default return if frequency cannot be parsed
    return 1000.0f;
}

void PanningDelayEffect::setParameterValue(int paramIndex, float normalizedValue)
{
    juce::Logger::writeToLog(
        "PanningDelayEffect::setParameterValue - Index: " +
        juce::String(paramIndex) + ", Value: " + juce::String(normalizedValue));

    switch (paramIndex)
    {
        case 0: // Time
            delayTimeMs = juce::jmap(normalizedValue, 0.0f, 1.0f, 1.0f, 2000.0f);
            if (sampleRate > 0.0)
            {
                delayTimeSamples = static_cast<int>(delayTimeMs / 1000.0 * sampleRate);
            }
            break;
            
        case 1: // Feedback/Repeats
            // Fix: use explicit cast to avoid ambiguous jmap call
            numRepeats = static_cast<int>(juce::jmap(normalizedValue, 0.0f, 1.0f, 1.0f, 16.0f));
            break;
            
        case 2: // Direct Level
            directLevel = normalizedValue;
            break;
            
        case 3: // Low Cut Freq - handled through parameter selection
            {
                auto param = dynamic_cast<juce::AudioParameterChoice*>(processorState.getParameter("PanningDelayLowCutFreq"));
                if (param)
                {
                    int index = static_cast<int>(normalizedValue * (param->choices.size() - 1));
                    param->setValueNotifyingHost(static_cast<float>(index) / (param->choices.size() - 1));
                    lowCutFreqString = param->getCurrentValueAsText();
                    updateFilterCoefficients();
                }
            }
            break;
            
        case 4: // High Cut Freq - handled through parameter selection
            {
                auto param = dynamic_cast<juce::AudioParameterChoice*>(processorState.getParameter("PanningDelayHighCutFreq"));
                if (param)
                {
                    int index = static_cast<int>(normalizedValue * (param->choices.size() - 1));
                    param->setValueNotifyingHost(static_cast<float>(index) / (param->choices.size() - 1));
                    highCutFreqString = param->getCurrentValueAsText();
                    updateFilterCoefficients();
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

float PanningDelayEffect::getParameterValue(int paramIndex) const
{
    switch (paramIndex)
    {
        case 0: // Time
            return juce::jmap(delayTimeMs, 1.0f, 2000.0f, 0.0f, 1.0f);
            
        case 1: // Feedback
            // Fix: use explicit float cast for numRepeats to avoid ambiguity
            return juce::jmap(static_cast<float>(numRepeats), 1.0f, 16.0f, 0.0f, 1.0f);
            
        case 2: // Direct Level
            return directLevel;
            
        case 3: // Low Cut Freq
            {
                auto param = dynamic_cast<juce::AudioParameterChoice*>(processorState.getParameter("PanningDelayLowCutFreq"));
                if (param)
                {
                    return param->getIndex() / static_cast<float>(param->choices.size() - 1);
                }
                return 0.0f;
            }
            
        case 4: // High Cut Freq
            {
                auto param = dynamic_cast<juce::AudioParameterChoice*>(processorState.getParameter("PanningDelayHighCutFreq"));
                if (param)
                {
                    return param->getIndex() / static_cast<float>(param->choices.size() - 1);
                }
                return 0.0f;
            }
            
        case 5: // Effect Level
            return effectLevel / 1.2f;
            
        default:
            return 0.0f;
    }
}

} // namespace VirtualLoopStationEffects
