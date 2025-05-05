#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"

namespace VirtualLoopStationEffects
{

/**
 * @brief Filter Effect (Low-pass, High-pass, Band-pass, Notch).
 * Applies a selectable filter type to the audio signal.
 *
 * @parameters
 * - FilterType: Type of filter (Low-pass, High-pass, Band-pass, Notch).
 * - CutoffFreq: Cutoff/Center frequency (20Hz - 20kHz).
 * - Resonance: Filter resonance (0.1 - 10).
 * - Gain: Gain for Band-pass and Notch filters (-24dB - +24dB).
 * - DryWet: Dry/Wet mix (0 - 1).
 *
 * @usage
 * Use this effect to shape the frequency spectrum of input audio.
 */
class FilterEffect : public BaseEffect
{
public:
    FilterEffect(juce::AudioProcessorValueTreeState& apvts)
        : BaseEffect(apvts)
    {
        // Store parameter pointers - don't copy atomic values
        filterTypeParam = processorState.getRawParameterValue("FilterType");
        cutoffFreqParam = processorState.getRawParameterValue("FilterCutoffFreq");
        resonanceParam = processorState.getRawParameterValue("FilterResonance");
        gainParam = processorState.getRawParameterValue("FilterGain");
        dryWetParam = processorState.getRawParameterValue("FilterDryWet");
        
        // Initialize cached values with null checks
        updateLocalValues();
        
        // Register parameter listeners
        processorState.addParameterListener("FilterType", this);
        processorState.addParameterListener("FilterCutoffFreq", this);
        processorState.addParameterListener("FilterResonance", this);
        processorState.addParameterListener("FilterGain", this);
        processorState.addParameterListener("FilterDryWet", this);
        
        // Initialize filters with default values
        updateFilterCoefficients();
    }
    
    ~FilterEffect() override = default;

    void prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn) override
    {
        sampleRate = sampleRateIn;
        numChannels = numChannelsIn;
        
        juce::Logger::writeToLog("FilterEffect::prepareToPlay - sampleRate: " + 
                                juce::String(sampleRate) + ", channels: " + 
                                juce::String(numChannels));
        
        // Create filters for each channel
        filters.clear();
        for (int ch = 0; ch < numChannels; ++ch)
        {
            filters.push_back(std::make_unique<juce::IIRFilter>());
        }
        
        // Update filter coefficients with current settings
        updateFilterCoefficients();
        
        // Reset all filters
        reset();
    }
    
    void processBlock(juce::AudioBuffer<float>& buffer) override
    {
        // Make a copy of the input for dry/wet mixing
        juce::AudioBuffer<float> dryBuffer;
        if (dryWetMix < 1.0f)
        {
            dryBuffer.makeCopyOf(buffer);
        }
        
        // Process each channel through its own filter
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            // Make sure we have a filter for this channel
            if (channel < static_cast<int>(filters.size()) && filters[channel])
            {
                float* channelData = buffer.getWritePointer(channel);
                
                // Process each sample
                for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
                {
                    channelData[sample] = filters[channel]->processSingleSampleRaw(channelData[sample]);
                }
            }
        }
        
        // Apply dry/wet mix
        if (dryWetMix < 1.0f)
        {
            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            {
                float* wetData = buffer.getWritePointer(channel);
                const float* dryData = dryBuffer.getReadPointer(channel);
                
                for (int i = 0; i < buffer.getNumSamples(); ++i)
                {
                    wetData[i] = dryData[i] * (1.0f - dryWetMix) + wetData[i] * dryWetMix;
                }
            }
        }
    }
    
    void reset() override
    {
        for (auto& filter : filters)
        {
            if (filter)
                filter->reset();
        }
    }

    void setParameterValue(int paramIndex, float normalizedValue) override
    {
        juce::Logger::writeToLog(
            "FilterEffect::setParameterValue - Index: " +
            juce::String(paramIndex) + ", Value: " + juce::String(normalizedValue));

        try {
            if (paramIndex == 0) {
                // FilterType: 0-3 (Low-pass, High-pass, Band-pass, Notch)
                filterTypeIndex = static_cast<int>(normalizedValue * 3.0f);
                juce::Logger::writeToLog("FilterType set to: " + juce::String(filterTypeIndex));
            } else if (paramIndex == 1) {
                // CutoffFreq: 20Hz - 20kHz (logarithmic scale)
                cutoffFreqHz = 20.0f * std::pow(1000.0f, normalizedValue);
                juce::Logger::writeToLog("CutoffFreq set to: " + juce::String(cutoffFreqHz) + " Hz");
            } else if (paramIndex == 2) {
                // Resonance: 0.1 - 10
                resonanceValue = normalizedValue * 9.9f + 0.1f;
                juce::Logger::writeToLog("Resonance set to: " + juce::String(resonanceValue));
            } else if (paramIndex == 3) {
                // Gain: -24dB - +24dB
                gainValueDb = normalizedValue * 48.0f - 24.0f;
                juce::Logger::writeToLog("Gain set to: " + juce::String(gainValueDb) + " dB");
            } else if (paramIndex == 4) {
                // DryWet: 0 - 1
                dryWetMix = normalizedValue;
                juce::Logger::writeToLog("DryWet mix set to: " + juce::String(dryWetMix));
            } else {
                juce::Logger::writeToLog("WARNING: Unknown parameter index: " + juce::String(paramIndex));
                return;
            }

            // Update filter coefficients when filter-related parameters change
            if (paramIndex >= 0 && paramIndex <= 3)
            {
                updateFilterCoefficients();
            }

            juce::Logger::writeToLog(
                "FilterEffect::setParameterValue - END - Successfully set parameter");
        } catch (std::exception& e) {
            juce::Logger::writeToLog("ERROR in setParameterValue: " + juce::String(e.what()));
        }
    }

    float getParameterValue(int paramIndex) const override
    {
        switch (paramIndex)
        {
            case 0: return static_cast<float>(filterTypeIndex) / 3.0f; // Convert from 0-3 to 0-1
            case 1: return std::log10(cutoffFreqHz / 20.0f) / 3.0f; // Convert from 20-20000 Hz to 0-1 logarithmically
            case 2: return (resonanceValue - 0.1f) / 9.9f; // Convert from 0.1-10 to 0-1
            case 3: return (gainValueDb + 24.0f) / 48.0f; // Convert from -24 to +24 dB to 0-1
            case 4: return dryWetMix; // Already in range 0-1
            default: return 0.0f;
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
        juce::Logger::writeToLog(
            "FilterEffect::parameterChanged - ID: " + parameterID +
            ", Value: " + juce::String(newValue));

        if (parameterID == "FilterType")
        {
            filterTypeIndex = static_cast<int>(newValue);
            updateFilterCoefficients();
        }
        else if (parameterID == "FilterCutoffFreq")
        {
            cutoffFreqHz = newValue;
            updateFilterCoefficients();
        }
        else if (parameterID == "FilterResonance")
        {
            resonanceValue = newValue;
            updateFilterCoefficients();
        }
        else if (parameterID == "FilterGain")
        {
            gainValueDb = newValue;
            updateFilterCoefficients();
        }
        else if (parameterID == "FilterDryWet")
        {
            dryWetMix = newValue;
        }
    }

    void updateLocalValues()
    {
        // Safely update local cached values from atomic parameters with null checks
        if (filterTypeParam) filterTypeIndex = static_cast<int>(*filterTypeParam);
        if (cutoffFreqParam) cutoffFreqHz = *cutoffFreqParam;
        if (resonanceParam) resonanceValue = *resonanceParam;
        if (gainParam) gainValueDb = *gainParam;
        if (dryWetParam) dryWetMix = *dryWetParam;
    }

    void updateFilterCoefficients()
    {
        if (sampleRate <= 0.0 || filters.empty())
            return;

        try {
            // Create appropriate coefficients based on filter type
            juce::IIRCoefficients coeffs;
            
            switch (filterTypeIndex)
            {
                case 0: // Low-pass
                    coeffs = juce::IIRCoefficients::makeLowPass(sampleRate, cutoffFreqHz, resonanceValue);
                    break;
                    
                case 1: // High-pass
                    coeffs = juce::IIRCoefficients::makeHighPass(sampleRate, cutoffFreqHz, resonanceValue);
                    break;
                    
                case 2: // Band-pass
                    coeffs = juce::IIRCoefficients::makeBandPass(sampleRate, cutoffFreqHz, resonanceValue);
                    break;
                    
                case 3: // Notch
                    coeffs = juce::IIRCoefficients::makeAllPass(sampleRate, cutoffFreqHz, resonanceValue);
                    break;
                    
                default: // Default to low-pass
                    coeffs = juce::IIRCoefficients::makeLowPass(sampleRate, cutoffFreqHz, resonanceValue);
                    break;
            }
            
            // Apply the coefficients to all filters
            for (auto& filter : filters)
            {
                if (filter)
                    filter->setCoefficients(coeffs);
            }
            
            juce::Logger::writeToLog("Filter coefficients updated successfully");
        }
        catch (std::exception& e) {
            juce::Logger::writeToLog("ERROR updating filter coefficients: " + juce::String(e.what()));
        }
    }

    // Parameter pointers
    std::atomic<float>* filterTypeParam = nullptr;
    std::atomic<float>* cutoffFreqParam = nullptr;
    std::atomic<float>* resonanceParam = nullptr;
    std::atomic<float>* gainParam = nullptr;
    std::atomic<float>* dryWetParam = nullptr;

    // Local cached parameter values
    double sampleRate = 44100.0;
    int numChannels = 2;
    int filterTypeIndex = 0; // 0=LowPass, 1=HighPass, 2=BandPass, 3=Notch
    float cutoffFreqHz = 1000.0f;
    float resonanceValue = 1.0f;
    float gainValueDb = 0.0f;
    float dryWetMix = 0.0f;

    // Filter processors - one per channel
    std::vector<std::unique_ptr<juce::IIRFilter>> filters;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FilterEffect)
};

} // namespace VirtualLoopStationEffects