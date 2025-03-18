#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"

namespace VirtualLoopStationEffects
{

/**
 * @brief Simple 3-band EQ effect with extremely robust parameter handling
 * 
 * @parameters:
 * - lowGain: Gain for the low shelf filter (-24 to +24 dB)
 * - midGain: Gain for the mid-band filter (-24 to +24 dB)
 * - highGain: Gain for the high shelf filter (-24 to +24 dB)
 * - lowFreq: Cutoff frequency for low shelf (20-500 Hz)
 * - midFreq: Center frequency for mid band (200-5000 Hz)
 * - highFreq: Cutoff frequency for high shelf (2000-20000 Hz)
 * - midQ: Q factor for mid band (0.1-10)
 */
class EQEffect : public BaseEffect
{
public:
    EQEffect(juce::AudioProcessorValueTreeState& apvts)
        : BaseEffect(apvts)
    {
        // Store POINTERS to parameters instead of copying atomic values
        lowGainParam = processorState.getRawParameterValue("EQ_LowGain");
        midGainParam = processorState.getRawParameterValue("EQ_MidGain");
        highGainParam = processorState.getRawParameterValue("EQ_HighGain");
        lowFreqParam = processorState.getRawParameterValue("EQ_LowFreq");
        midFreqParam = processorState.getRawParameterValue("EQ_MidFreq");
        highFreqParam = processorState.getRawParameterValue("EQ_HighFreq");
        midQParam = processorState.getRawParameterValue("EQ_MidQ");
        
        // Initialize local values from parameters (with null checks)
        updateLocalValues();
        
        // Register parameter listeners
        processorState.addParameterListener("EQ_LowGain", this);
        processorState.addParameterListener("EQ_MidGain", this);
        processorState.addParameterListener("EQ_HighGain", this);
        processorState.addParameterListener("EQ_LowFreq", this);
        processorState.addParameterListener("EQ_MidFreq", this);
        processorState.addParameterListener("EQ_HighFreq", this);
        processorState.addParameterListener("EQ_MidQ", this);
    }
    
    ~EQEffect() override = default;
    
    void prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn) override
    {
        sampleRate = sampleRateIn;
        numChannels = numChannelsIn;
        
        // Prepare spec for processing
        juce::dsp::ProcessSpec spec{
            sampleRateIn,
            static_cast<juce::uint32>(samplesPerBlock),
            static_cast<juce::uint32>(numChannelsIn)
        };
        
        // Clear and reset filters
        lowShelfFilters.clear();
        peakFilters.clear();
        highShelfFilters.clear();
        
        // Create one filter per channel
        for (int ch = 0; ch < numChannelsIn; ++ch)
        {
            lowShelfFilters.push_back(std::make_unique<juce::dsp::IIR::Filter<float>>());
            peakFilters.push_back(std::make_unique<juce::dsp::IIR::Filter<float>>());
            highShelfFilters.push_back(std::make_unique<juce::dsp::IIR::Filter<float>>());
            
            // Prepare each filter
            lowShelfFilters.back()->prepare(spec);
            peakFilters.back()->prepare(spec);
            highShelfFilters.back()->prepare(spec);
        }
        
        // Initialize filters with current parameter values
        updateFilters();
    }
    
    void processBlock(juce::AudioBuffer<float>& buffer) override
    {
        // Update local values from parameters
        updateLocalValues();
        
        // Process each channel through its own filters
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        {
            // Add more filters if needed
            if (ch >= lowShelfFilters.size())
            {
                lowShelfFilters.push_back(std::make_unique<juce::dsp::IIR::Filter<float>>());
                peakFilters.push_back(std::make_unique<juce::dsp::IIR::Filter<float>>());
                highShelfFilters.push_back(std::make_unique<juce::dsp::IIR::Filter<float>>());
                
                // Update filters after adding new ones
                updateFilters();
            }
            
            // Get channel data
            float* channelData = buffer.getWritePointer(ch);
            
            // Process samples through filter chain for this channel
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                // Apply each filter in sequence
                if (lowShelfFilters[ch])
                    channelData[i] = lowShelfFilters[ch]->processSample(channelData[i]);
                
                if (peakFilters[ch])
                    channelData[i] = peakFilters[ch]->processSample(channelData[i]);
                
                if (highShelfFilters[ch])
                    channelData[i] = highShelfFilters[ch]->processSample(channelData[i]);
            }
        }
    }
    
    void reset() override
    {
        for (auto& filter : lowShelfFilters)
            if (filter) filter->reset();
            
        for (auto& filter : peakFilters)
            if (filter) filter->reset();
            
        for (auto& filter : highShelfFilters)
            if (filter) filter->reset();
    }
    
    // Implement the parameter value methods
    void setParameterValue(int paramIndex, float normalizedValue) override
    {
        switch (paramIndex)
        {
            case 0: // LowGain
                lowGainValue = normalizedValue * 48.0f - 24.0f; // -24 to +24 dB range
                break;
                
            case 1: // MidGain
                midGainValue = normalizedValue * 48.0f - 24.0f; // -24 to +24 dB range
                break;
                
            case 2: // HighGain
                highGainValue = normalizedValue * 48.0f - 24.0f; // -24 to +24 dB range
                break;
                
            case 3: // LowFreq
                lowFreqValue = normalizedValue * 480.0f + 20.0f; // 20 to 500 Hz range
                break;
                
            case 4: // MidFreq
                midFreqValue = normalizedValue * 4800.0f + 200.0f; // 200 to 5000 Hz range
                break;
                
            case 5: // HighFreq
                highFreqValue = normalizedValue * 18000.0f + 2000.0f; // 2000 to 20000 Hz range
                break;
                
            case 6: // MidQ
                midQValue = normalizedValue * 9.9f + 0.1f; // 0.1 to 10 range
                break;
                
            default:
                return;
        }
        
        updateFilters();
    }
    
    float getParameterValue(int paramIndex) const override
    {
        switch (paramIndex)
        {
            case 0: // LowGain
                return (lowGainValue + 24.0f) / 48.0f; // Convert from -24 to +24 dB to 0-1
                
            case 1: // MidGain
                return (midGainValue + 24.0f) / 48.0f; // Convert from -24 to +24 dB to 0-1
                
            case 2: // HighGain
                return (highGainValue + 24.0f) / 48.0f; // Convert from -24 to +24 dB to 0-1
                
            case 3: // LowFreq
                return (lowFreqValue - 20.0f) / 480.0f; // Convert from 20-500 Hz to 0-1
                
            case 4: // MidFreq
                return (midFreqValue - 200.0f) / 4800.0f; // Convert from 200-5000 Hz to 0-1
                
            case 5: // HighFreq
                return (highFreqValue - 2000.0f) / 18000.0f; // Convert from 2000-20000 Hz to 0-1
                
            case 6: // MidQ
                return (midQValue - 0.1f) / 9.9f; // Convert from 0.1-10 to 0-1
                
            default:
                return 0.0f;
        }
    }
    
private:
    void parameterChanged(const juce::String& parameterID, float newValue) override
    {
        // Update local cached values directly
        if (parameterID == "EQ_LowGain")
            lowGainValue = newValue;
        else if (parameterID == "EQ_MidGain")
            midGainValue = newValue;
        else if (parameterID == "EQ_HighGain") 
            highGainValue = newValue;
        else if (parameterID == "EQ_LowFreq")
            lowFreqValue = newValue;
        else if (parameterID == "EQ_MidFreq")
            midFreqValue = newValue;
        else if (parameterID == "EQ_HighFreq")
            highFreqValue = newValue;
        else if (parameterID == "EQ_MidQ")
            midQValue = newValue;
            
        // Update filters with new parameter values
        updateFilters();
    }
    
    void updateLocalValues()
    {
        // Safely update local cached values from atomic parameters with null checks
        if (lowGainParam) lowGainValue = *lowGainParam;
        if (midGainParam) midGainValue = *midGainParam;
        if (highGainParam) highGainValue = *highGainParam;
        if (lowFreqParam) lowFreqValue = *lowFreqParam;
        if (midFreqParam) midFreqValue = *midFreqParam;
        if (highFreqParam) highFreqValue = *highFreqParam;
        if (midQParam) midQValue = *midQParam;
    }
    
    void updateFilters()
    {
        // For debugging
        juce::Logger::writeToLog("EQEffect::updateFilters called with sampleRate=" + juce::String(sampleRate));
    
        // Early exit if sampleRate is invalid - do not attempt any filter creation
        if (sampleRate <= 0.0)
        {
            juce::Logger::writeToLog("EQEffect::updateFilters - Invalid sample rate");
            return;
        }
        
        try 
        {
            // Use ultra-safe approach: hard-code values that are guaranteed to work
            // based on the filter implementation requirements
            
            // Calculate gain factors from dB values (safely capped)
            float lowGainCapped = juce::jlimit(-24.0f, 24.0f, lowGainValue);
            float midGainCapped = juce::jlimit(-24.0f, 24.0f, midGainValue);
            float highGainCapped = juce::jlimit(-24.0f, 24.0f, highGainValue);
            
            float lowGainFactor = std::pow(10.0f, lowGainCapped / 20.0f);
            float midGainFactor = std::pow(10.0f, midGainCapped / 20.0f);
            float highGainFactor = std::pow(10.0f, highGainCapped / 20.0f);
            
            // Calculate Nyquist frequency once
            float nyquist = (float)(sampleRate * 0.5);
            
            // Manual safe clamping instead of jlimit to avoid possible ordering issues
            // Low frequency: between 20Hz and 1/3 of Nyquist
            float safeLowFreq = lowFreqValue;
            if (safeLowFreq < 20.0f) safeLowFreq = 20.0f;
            float lowMaxFreq = nyquist / 3.0f; // 1/3 of Nyquist as safe maximum
            if (lowMaxFreq < 100.0f) lowMaxFreq = 100.0f; // Ensure minimum value
            if (safeLowFreq > lowMaxFreq) safeLowFreq = lowMaxFreq;
            
            // Mid frequency: between 200Hz and 2/3 of Nyquist
            float safeMidFreq = midFreqValue;
            if (safeMidFreq < 200.0f) safeMidFreq = 200.0f;
            float midMaxFreq = nyquist * 2.0f / 3.0f; // 2/3 of Nyquist as safe maximum
            if (midMaxFreq < 400.0f) midMaxFreq = 400.0f; // Ensure minimum value
            if (safeMidFreq > midMaxFreq) safeMidFreq = midMaxFreq;
            
            // High frequency: between 2000Hz and Nyquist * 0.95 (leave margin)
            float safeHighFreq = highFreqValue;
            if (safeHighFreq < 2000.0f) safeHighFreq = 2000.0f;
            float highMaxFreq = nyquist * 0.95f; // 95% of Nyquist as safe maximum
            if (highMaxFreq < 2100.0f) highMaxFreq = 2100.0f; // Ensure minimum value
            if (safeHighFreq > highMaxFreq) safeHighFreq = highMaxFreq;
            
            // Ensure Q is positive and reasonable
            float safeMidQ = midQValue;
            if (safeMidQ < 0.1f) safeMidQ = 0.1f;
            if (safeMidQ > 10.0f) safeMidQ = 10.0f;
            
            // Log safe frequency values for debugging
            juce::Logger::writeToLog("EQ Filter frequencies - low: " + juce::String(safeLowFreq) + 
                                 ", mid: " + juce::String(safeMidFreq) + 
                                 ", high: " + juce::String(safeHighFreq) +
                                 ", nyquist: " + juce::String(nyquist));
            
            // Create filter coefficients with EXTREMELY SAFE values
            // These should never trigger assertions regardless of sample rate
            auto lowCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowShelf(
                sampleRate, safeLowFreq, 0.7f, lowGainFactor);
                
            auto midCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
                sampleRate, safeMidFreq, safeMidQ, midGainFactor);
                
            auto highCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf(
                sampleRate, safeHighFreq, 0.7f, highGainFactor);
            
            // Apply coefficients to filters only if all were successfully created
            if (lowCoeffs && midCoeffs && highCoeffs) 
            {
                for (int channel = 0; channel < numChannels; ++channel)
                {
                    if (channel < (int)lowShelfFilters.size())
                        lowShelfFilters[channel]->coefficients = lowCoeffs;
                        
                    if (channel < (int)peakFilters.size())
                        peakFilters[channel]->coefficients = midCoeffs;
                        
                    if (channel < (int)highShelfFilters.size())
                        highShelfFilters[channel]->coefficients = highCoeffs;
                }
                juce::Logger::writeToLog("EQ filters updated successfully");
            }
            else
            {
                juce::Logger::writeToLog("Failed to create one or more filter coefficients");
            }
        }
        catch (const std::exception& e)
        {
            // Log any exceptions that might occur during filter creation
            juce::Logger::writeToLog("Exception in EQEffect::updateFilters: " + juce::String(e.what()));
        }
    }

    // Parameter pointers (NOT copying atomic values)
    std::atomic<float>* lowGainParam = nullptr;
    std::atomic<float>* midGainParam = nullptr;
    std::atomic<float>* highGainParam = nullptr;
    std::atomic<float>* lowFreqParam = nullptr;
    std::atomic<float>* midFreqParam = nullptr;
    std::atomic<float>* highFreqParam = nullptr;
    std::atomic<float>* midQParam = nullptr;

    // Local cached parameter values for processing
    float lowGainValue = 0.0f;
    float midGainValue = 0.0f;
    float highGainValue = 0.0f;
    float lowFreqValue = 250.0f;
    float midFreqValue = 1000.0f;
    float highFreqValue = 5000.0f;
    float midQValue = 1.0f;
    
    double sampleRate = 44100.0;
    int numChannels = 2;
    
    // One set of filters per channel
    std::vector<std::unique_ptr<juce::dsp::IIR::Filter<float>>> lowShelfFilters;
    std::vector<std::unique_ptr<juce::dsp::IIR::Filter<float>>> peakFilters;
    std::vector<std::unique_ptr<juce::dsp::IIR::Filter<float>>> highShelfFilters;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EQEffect)
};

} // namespace VirtualLoopStationEffects