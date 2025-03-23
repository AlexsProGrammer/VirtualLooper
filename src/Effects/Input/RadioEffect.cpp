#include "RadioEffect.h"
#include <cmath>

namespace VirtualLoopStationEffects
{

RadioEffect::RadioEffect(juce::AudioProcessorValueTreeState& apvts)
    : BaseEffect(apvts)
{
    // Store parameter pointers - don't copy atomic values
    loFiParam = processorState.getRawParameterValue("RadioLoFi");
    levelParam = processorState.getRawParameterValue("RadioLevel");
    
    // Initialize cached values with null checks
    updateLocalValues();
    
    // Initialize gain
    gain.setGainLinear(levelValue);
    
    // Register parameter listeners
    processorState.addParameterListener("RadioLoFi", this);
    processorState.addParameterListener("RadioLevel", this);
    
    juce::Logger::writeToLog("RadioEffect initialized");
}

void RadioEffect::prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn)
{
    sampleRate = sampleRateIn;
    numChannels = numChannelsIn;
    
    juce::Logger::writeToLog("RadioEffect::prepareToPlay - sampleRate: " + 
                           juce::String(sampleRate) + ", channels: " + 
                           juce::String(numChannels));
    
    // Prepare spec for processing
    juce::dsp::ProcessSpec spec{
        sampleRateIn,
        static_cast<juce::uint32>(samplesPerBlock),
        static_cast<juce::uint32>(numChannelsIn)
    };
    
    // Clear and resize filters for each channel
    lowPassFilters.clear();
    for (int ch = 0; ch < numChannelsIn; ++ch)
    {
        lowPassFilters.push_back(std::make_unique<juce::dsp::IIR::Filter<float>>());
        lowPassFilters.back()->prepare(spec);
    }
    
    // Prepare gain processor
    gain.prepare(spec);
    gain.setGainLinear(levelValue);
    
    // Update filter coefficients
    updateFilter();
    
    reset();
}

void RadioEffect::processBlock(juce::AudioBuffer<float>& buffer)
{
    // Process each channel through its own filter
    for (int ch = 0; ch < buffer.getNumChannels() && ch < numChannels; ++ch)
    {
        // Create more filters if needed (in case channels changed)
        if (ch >= lowPassFilters.size())
        {
            lowPassFilters.push_back(std::make_unique<juce::dsp::IIR::Filter<float>>());
            
            // Need to update filters again
            updateFilter();
        }
        
        // Get channel data
        float* channelData = buffer.getWritePointer(ch);
        
        // Process each sample through the filter
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            if (lowPassFilters[ch])
                channelData[i] = lowPassFilters[ch]->processSample(channelData[i]);
        }
    }
    
    // Apply gain to all channels at once
    juce::dsp::AudioBlock<float> block(buffer);
    juce::dsp::ProcessContextReplacing<float> context(block);
    gain.process(context);
}

void RadioEffect::reset()
{
    // Reset all filters
    for (auto& filter : lowPassFilters)
    {
        if (filter)
            filter->reset();
    }
    
    // Reset gain
    gain.reset();
}

void RadioEffect::parameterChanged(const juce::String& parameterID, float newValue)
{
    juce::Logger::writeToLog(
        "RadioEffect::parameterChanged - ID: " + parameterID +
        ", Value: " + juce::String(newValue));

    if (parameterID == "RadioLoFi")
    {
        loFiValue = static_cast<int>(newValue);
        updateFilter();
    }
    else if (parameterID == "RadioLevel")
    {
        levelValue = newValue;
        gain.setGainLinear(levelValue);
    }
}

void RadioEffect::updateLocalValues()
{
    // Safely update local values from atomic parameters with null checks
    if (loFiParam) loFiValue = static_cast<int>(*loFiParam);
    if (levelParam) levelValue = *levelParam;
}

void RadioEffect::updateFilter()
{
    // Map lo-fi parameter (1-10) to cutoff frequency range
    // Higher lo-fi value = lower cutoff = more blurry sound
    float minFreq = 500.0f;   // Most blurry (lo-fi = 10)
    float maxFreq = 10000.0f; // Least blurry (lo-fi = 1)
    
    // Exponential mapping (sounds more natural for frequency perception)
    float normalized = (11.0f - loFiValue) / 9.0f; // Convert 1-10 to 1.0-0.1 (inverted)
    cutoffFrequency = minFreq * std::pow(maxFreq / minFreq, normalized);
    
    juce::Logger::writeToLog("RadioEffect: Updated cutoff frequency to " + 
                         juce::String(cutoffFrequency) + " Hz (loFi = " + 
                         juce::String(loFiValue) + ")");
    
    // Create coefficients for a low-pass filter
    auto coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass(
        sampleRate, cutoffFrequency, 0.707f); // Standard Q value
    
    // Apply to all filters
    if (coefficients)
    {
        for (auto& filter : lowPassFilters)
        {
            if (filter)
                filter->coefficients = coefficients;
        }
    }
}

void RadioEffect::setParameterValue(int paramIndex, float normalizedValue)
{
    juce::Logger::writeToLog(
        "RadioEffect::setParameterValue - Index: " +
        juce::String(paramIndex) + ", Value: " + juce::String(normalizedValue));

    switch (paramIndex)
    {
        case 0: // Lo-Fi parameter
            loFiValue = static_cast<int>(normalizedValue * 9.0f) + 1; // Map 0-1 to 1-10
            updateFilter();
            juce::Logger::writeToLog("Lo-Fi set to: " + juce::String(loFiValue));
            break;
            
        case 1: // Level parameter
            levelValue = normalizedValue; // Already 0-1 range
            gain.setGainLinear(levelValue);
            juce::Logger::writeToLog("Level set to: " + juce::String(levelValue));
            break;
            
        default:
            juce::Logger::writeToLog("WARNING: Unknown parameter index: " + juce::String(paramIndex));
            break;
    }
}

float RadioEffect::getParameterValue(int paramIndex) const
{
    switch (paramIndex)
    {
        case 0: // Lo-Fi parameter
            return (loFiValue - 1.0f) / 9.0f; // Convert from 1-10 to 0-1
            
        case 1: // Level parameter
            return levelValue; // Already 0-1 range
            
        default:
            return 0.0f;
    }
}

} // namespace VirtualLoopStationEffects
