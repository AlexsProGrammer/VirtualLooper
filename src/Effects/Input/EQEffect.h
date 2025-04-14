#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"

namespace VirtualLoopStationEffects
{

/**
 * @brief Advanced 4-band EQ effect similar to a Roland RC-505 Loopstation EQ
 * 
 * @parameters:
 * - LO: Low shelf gain (-20 to +20 dB)
 * - LO-MID: Low-mid peak gain (-20 to +20 dB)
 * - LO-MID FREQ: Low-mid center frequency (20 to 10000 Hz)
 * - LO-MID Q: Low-mid Q factor (0.5 to 16, in 6 steps)
 * - HI-MID: High-mid peak gain (-20 to +20 dB)
 * - HI-MID FREQ: High-mid center frequency (20 to 10000 Hz)
 * - HI-MID Q: High-mid Q factor (0.5 to 16, in 6 steps)
 * - HIGH: High shelf gain (-20 to +20 dB)
 * - LEVEL: Overall output level (0-100%)
 */
class EQEffect : public BaseEffect
{
public:
    EQEffect(juce::AudioProcessorValueTreeState& apvts)
        : BaseEffect(apvts)
    {
        // Store POINTERS to parameters instead of copying atomic values
        loGainParam = processorState.getRawParameterValue("EQ_LO");
        loMidGainParam = processorState.getRawParameterValue("EQ_LO_MID");
        loMidFreqParam = processorState.getRawParameterValue("EQ_LO_MID_FREQ");
        loMidQParam = processorState.getRawParameterValue("EQ_LO_MID_Q");
        hiMidGainParam = processorState.getRawParameterValue("EQ_HI_MID");
        hiMidFreqParam = processorState.getRawParameterValue("EQ_HI_MID_FREQ");
        hiMidQParam = processorState.getRawParameterValue("EQ_HI_MID_Q");
        highGainParam = processorState.getRawParameterValue("EQ_HIGH");
        levelParam = processorState.getRawParameterValue("EQ_LEVEL");
        
        // Initialize local values from parameters (with null checks)
        updateLocalValues();
        
        // Register parameter listeners
        processorState.addParameterListener("EQ_LO", this);
        processorState.addParameterListener("EQ_LO_MID", this);
        processorState.addParameterListener("EQ_LO_MID_FREQ", this);
        processorState.addParameterListener("EQ_LO_MID_Q", this);
        processorState.addParameterListener("EQ_HI_MID", this);
        processorState.addParameterListener("EQ_HI_MID_FREQ", this);
        processorState.addParameterListener("EQ_HI_MID_Q", this);
        processorState.addParameterListener("EQ_HIGH", this);
        processorState.addParameterListener("EQ_LEVEL", this);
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
        loMidPeakFilters.clear();
        hiMidPeakFilters.clear();
        highShelfFilters.clear();
        
        // Create one filter per channel
        for (int ch = 0; ch < numChannelsIn; ++ch)
        {
            lowShelfFilters.push_back(std::make_unique<juce::dsp::IIR::Filter<float>>());
            loMidPeakFilters.push_back(std::make_unique<juce::dsp::IIR::Filter<float>>());
            hiMidPeakFilters.push_back(std::make_unique<juce::dsp::IIR::Filter<float>>());
            highShelfFilters.push_back(std::make_unique<juce::dsp::IIR::Filter<float>>());
            
            // Prepare each filter
            lowShelfFilters.back()->prepare(spec);
            loMidPeakFilters.back()->prepare(spec);
            hiMidPeakFilters.back()->prepare(spec);
            highShelfFilters.back()->prepare(spec);
        }
        
        // Initialize filters with current parameter values
        updateFilters();
    }
    
    void processBlock(juce::AudioBuffer<float>& buffer) override
    {        
        // Process each channel through its own filters
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        {
            // Add more filters if needed
            if (ch >= lowShelfFilters.size())
            {
                lowShelfFilters.push_back(std::make_unique<juce::dsp::IIR::Filter<float>>());
                loMidPeakFilters.push_back(std::make_unique<juce::dsp::IIR::Filter<float>>());
                hiMidPeakFilters.push_back(std::make_unique<juce::dsp::IIR::Filter<float>>());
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
                
                if (loMidPeakFilters[ch])
                    channelData[i] = loMidPeakFilters[ch]->processSample(channelData[i]);
                
                if (hiMidPeakFilters[ch])
                    channelData[i] = hiMidPeakFilters[ch]->processSample(channelData[i]);
                
                if (highShelfFilters[ch])
                    channelData[i] = highShelfFilters[ch]->processSample(channelData[i]);
                
                // Apply level (output gain)
                channelData[i] *= levelValue / 100.0f;
            }
        }
    }
    
    void reset() override
    {
        for (auto& filter : lowShelfFilters)
            if (filter) filter->reset();
            
        for (auto& filter : loMidPeakFilters)
            if (filter) filter->reset();
            
        for (auto& filter : hiMidPeakFilters)
            if (filter) filter->reset();
            
        for (auto& filter : highShelfFilters)
            if (filter) filter->reset();
    }
    
    // Implement the parameter value methods
    void setParameterValue(int paramIndex, float normalizedValue) override
    {
        switch (paramIndex)
        {
            case 0: // LO
                loGainValue = normalizedValue * 40.0f - 20.0f; // -20 to +20 dB range
                break;
                
            case 1: // LO-MID
                loMidGainValue = normalizedValue * 40.0f - 20.0f; // -20 to +20 dB range
                break;
                
            case 2: // LO-MID FREQ
                loMidFreqValue = normalizedValue * 9980.0f + 20.0f; // 20 to 10000 Hz range
                break;
                
            case 3: // LO-MID Q
                loMidQIndex = static_cast<int>(normalizedValue * 5.0f); // 0 to 5 index
                break;
                
            case 4: // HI-MID
                hiMidGainValue = normalizedValue * 40.0f - 20.0f; // -20 to +20 dB range
                break;
                
            case 5: // HI-MID FREQ
                hiMidFreqValue = normalizedValue * 9980.0f + 20.0f; // 20 to 10000 Hz range
                break;
                
            case 6: // HI-MID Q
                hiMidQIndex = static_cast<int>(normalizedValue * 5.0f); // 0 to 5 index
                break;
                
            case 7: // HIGH
                highGainValue = normalizedValue * 40.0f - 20.0f; // -20 to +20 dB range
                break;
                
            case 8: // LEVEL
                levelValue = normalizedValue * 100.0f; // 0 to 100% range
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
            case 0: // LO
                return (loGainValue + 20.0f) / 40.0f; // Convert from -20 to +20 dB to 0-1
                
            case 1: // LO-MID
                return (loMidGainValue + 20.0f) / 40.0f; // Convert from -20 to +20 dB to 0-1
                
            case 2: // LO-MID FREQ
                return (loMidFreqValue - 20.0f) / 9980.0f; // Convert from 20-10000 Hz to 0-1
                
            case 3: // LO-MID Q
                return static_cast<float>(loMidQIndex) / 5.0f; // Convert from 0-5 index to 0-1
                
            case 4: // HI-MID
                return (hiMidGainValue + 20.0f) / 40.0f; // Convert from -20 to +20 dB to 0-1
                
            case 5: // HI-MID FREQ
                return (hiMidFreqValue - 20.0f) / 9980.0f; // Convert from 20-10000 Hz to 0-1
                
            case 6: // HI-MID Q
                return static_cast<float>(hiMidQIndex) / 5.0f; // Convert from 0-5 index to 0-1
                
            case 7: // HIGH
                return (highGainValue + 20.0f) / 40.0f; // Convert from -20 to +20 dB to 0-1
                
            case 8: // LEVEL
                return levelValue / 100.0f; // Convert from 0-100% to 0-1
                
            default:
                return 0.0f;
        }
    }

    void processTrackBlock(const juce::AudioBuffer<float>& inputBuffer,
        juce::AudioBuffer<float>& outputBuffer,
        int numSamples,
        int trackPlayPosition,
        int loopLengthInSamples,
        double samplesPerBeat,
        const juce::AudioPlayHead::CurrentPositionInfo& posInfo) override {};
    void updateTempo(double bpm, double sampleRate, int loopLength) override {};
    
private:
    void parameterChanged(const juce::String& parameterID, float newValue) override
    {
        // Update local cached values directly
        if (parameterID == "EQ_LO")
            loGainValue = newValue;
        else if (parameterID == "EQ_LO_MID")
            loMidGainValue = newValue;
        else if (parameterID == "EQ_LO_MID_FREQ") 
            loMidFreqValue = newValue;
        else if (parameterID == "EQ_LO_MID_Q")
            loMidQIndex = static_cast<int>(newValue);
        else if (parameterID == "EQ_HI_MID")
            hiMidGainValue = newValue;
        else if (parameterID == "EQ_HI_MID_FREQ")
            hiMidFreqValue = newValue;
        else if (parameterID == "EQ_HI_MID_Q")
            hiMidQIndex = static_cast<int>(newValue);
        else if (parameterID == "EQ_HIGH")
            highGainValue = newValue;
        else if (parameterID == "EQ_LEVEL")
            levelValue = newValue;
            
        // Update filters with new parameter values
        updateFilters();
    }
    
    void updateLocalValues()
    {
        // Safely update local cached values from atomic parameters with null checks
        if (loGainParam) loGainValue = *loGainParam;
        if (loMidGainParam) loMidGainValue = *loMidGainParam;
        if (loMidFreqParam) loMidFreqValue = *loMidFreqParam;
        if (loMidQParam) loMidQIndex = static_cast<int>(*loMidQParam);
        if (hiMidGainParam) hiMidGainValue = *hiMidGainParam;
        if (hiMidFreqParam) hiMidFreqValue = *hiMidFreqParam;
        if (hiMidQParam) hiMidQIndex = static_cast<int>(*hiMidQParam);
        if (highGainParam) highGainValue = *highGainParam;
        if (levelParam) levelValue = *levelParam;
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
            // Get the current Q values from our lookup table (safe index access)
            float loMidQ = qValues[juce::jlimit(0, 5, loMidQIndex)];
            float hiMidQ = qValues[juce::jlimit(0, 5, hiMidQIndex)];
            
            // Calculate gain factors from dB values (safely capped)
            float loGainCapped = juce::jlimit(-20.0f, 20.0f, loGainValue);
            float loMidGainCapped = juce::jlimit(-20.0f, 20.0f, loMidGainValue);
            float hiMidGainCapped = juce::jlimit(-20.0f, 20.0f, hiMidGainValue);
            float highGainCapped = juce::jlimit(-20.0f, 20.0f, highGainValue);
            
            float loGainFactor = std::pow(10.0f, loGainCapped / 20.0f);
            float loMidGainFactor = std::pow(10.0f, loMidGainCapped / 20.0f);
            float hiMidGainFactor = std::pow(10.0f, hiMidGainCapped / 20.0f);
            float highGainFactor = std::pow(10.0f, highGainCapped / 20.0f);
            
            // Ensure frequencies are in valid range
            float nyquist = static_cast<float>(sampleRate * 0.5);
            float safeLoMidFreq = juce::jlimit(20.0f, nyquist * 0.95f, loMidFreqValue);
            float safeHiMidFreq = juce::jlimit(20.0f, nyquist * 0.95f, hiMidFreqValue);
            
            // Use default cutoff frequencies for shelf filters
            float lowShelfFreq = 150.0f; // From RC-505 specs
            float highShelfFreq = 10000.0f; // From RC-505 specs
            
            // Make sure shelf frequencies are in valid range
            if (lowShelfFreq >= nyquist) lowShelfFreq = nyquist * 0.25f;
            if (highShelfFreq >= nyquist) highShelfFreq = nyquist * 0.75f;
            
            // Log filter parameters for debugging
            juce::Logger::writeToLog("EQ Filter parameters: LowShelf=" + juce::String(lowShelfFreq) + 
                                 "Hz, LoMid=" + juce::String(safeLoMidFreq) + 
                                 "Hz (Q=" + juce::String(loMidQ) + "), HiMid=" + 
                                 juce::String(safeHiMidFreq) + "Hz (Q=" + 
                                 juce::String(hiMidQ) + "), HighShelf=" + 
                                 juce::String(highShelfFreq) + "Hz");
            
            // Create filter coefficients
            auto lowCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowShelf(
                sampleRate, lowShelfFreq, 0.7071f, loGainFactor);
                
            auto loMidCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
                sampleRate, safeLoMidFreq, loMidQ, loMidGainFactor);
                
            auto hiMidCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
                sampleRate, safeHiMidFreq, hiMidQ, hiMidGainFactor);
                
            auto highCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf(
                sampleRate, highShelfFreq, 0.7071f, highGainFactor);
            
            // Apply coefficients to filters only if all were successfully created
            if (lowCoeffs && loMidCoeffs && hiMidCoeffs && highCoeffs) 
            {
                for (int channel = 0; channel < numChannels; ++channel)
                {
                    if (channel < (int)lowShelfFilters.size())
                        lowShelfFilters[channel]->coefficients = lowCoeffs;
                        
                    if (channel < (int)loMidPeakFilters.size())
                        loMidPeakFilters[channel]->coefficients = loMidCoeffs;
                        
                    if (channel < (int)hiMidPeakFilters.size())
                        hiMidPeakFilters[channel]->coefficients = hiMidCoeffs;
                        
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
    std::atomic<float>* loGainParam = nullptr;
    std::atomic<float>* loMidGainParam = nullptr;
    std::atomic<float>* loMidFreqParam = nullptr;
    std::atomic<float>* loMidQParam = nullptr;
    std::atomic<float>* hiMidGainParam = nullptr;
    std::atomic<float>* hiMidFreqParam = nullptr;
    std::atomic<float>* hiMidQParam = nullptr;
    std::atomic<float>* highGainParam = nullptr;
    std::atomic<float>* levelParam = nullptr;

    // Local cached parameter values for processing
    float loGainValue = 0.0f;
    float loMidGainValue = 0.0f;
    float loMidFreqValue = 800.0f;
    int loMidQIndex = 1;
    float hiMidGainValue = 0.0f;
    float hiMidFreqValue = 3150.0f;
    int hiMidQIndex = 1;
    float highGainValue = 0.0f;
    float levelValue = 50.0f;
    
    // Q value lookup table
    const std::array<float, 6> qValues = { 0.5f, 1.0f, 2.0f, 4.0f, 8.0f, 16.0f };
    
    double sampleRate = 44100.0;
    int numChannels = 2;
    
    // One set of filters per channel
    std::vector<std::unique_ptr<juce::dsp::IIR::Filter<float>>> lowShelfFilters;
    std::vector<std::unique_ptr<juce::dsp::IIR::Filter<float>>> loMidPeakFilters;
    std::vector<std::unique_ptr<juce::dsp::IIR::Filter<float>>> hiMidPeakFilters;
    std::vector<std::unique_ptr<juce::dsp::IIR::Filter<float>>> highShelfFilters;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EQEffect)
};

} // namespace VirtualLoopStationEffects