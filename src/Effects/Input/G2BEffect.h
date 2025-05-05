#pragma once

#include <JuceHeader.h>
#include <cmath>
#include "../BaseEffect.h"

namespace VirtualLoopStationEffects
{

/**
 * @brief Guitar to Bass (G2B) Effect.
 * Transforms guitar audio to sound like a bass by pitch shifting and filtering.
 *
 * @parameters
 * - Balance: Mix between dry guitar and bass sound (0 - 1).
 * - Mode: Operating mode (1 or 2) for different bass algorithms.
 *
 * @usage
 * Apply to guitar input to create bass guitar sounds.
 */
class G2BEffect : public BaseEffect
{
public:
    G2BEffect(juce::AudioProcessorValueTreeState& apvts)
        : BaseEffect(apvts)
    {
        // Store parameter pointers - don't copy atomic values
        balanceParam = processorState.getRawParameterValue("G2BBalance");
        modeParam = processorState.getRawParameterValue("G2BMode");
        
        // Initialize cached values with null checks
        updateLocalValues();
        
        // Register parameter listeners
        processorState.addParameterListener("G2BBalance", this);
        processorState.addParameterListener("G2BMode", this);
        
        juce::Logger::writeToLog("G2BEffect initialized");
    }
    
    ~G2BEffect() override = default;

    void prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn) override
    {
        sampleRate = sampleRateIn;
        numChannels = numChannelsIn;
        
        juce::Logger::writeToLog("G2BEffect::prepareToPlay - sampleRate: " + 
                               juce::String(sampleRate) + ", channels: " + 
                               juce::String(numChannels));
        
        // Initialize delay buffer for pitch shifting
        const int bufferSize = static_cast<int>(sampleRate * 2.0); // 2 seconds max
        delayBuffer.setSize(numChannels, bufferSize);
        delayBuffer.clear();
        
        // Initialize read positions
        writePos = 0;
        readPos.resize(numChannels, 0.0f);
        
        // Initialize filters - one per channel for each mode
        lowpassFilters.clear();
        subHarmonicFilters.clear();
        
        for (int ch = 0; ch < numChannels; ++ch)
        {
            // Main low-pass filters
            lowpassFilters.push_back(std::make_unique<juce::IIRFilter>());
            
            // Mode 2 sub-harmonic filters
            subHarmonicFilters.push_back(std::make_unique<juce::IIRFilter>());
        }
        
        // Initialize crossfade parameters for smoother sound
        crossfadeLength = static_cast<int>(sampleRate * 0.01); // 10ms crossfade
        crossfadePos.resize(numChannels, 0);
        isCrossfading.resize(numChannels, false);
        crossfadeStartPos.resize(numChannels, 0);
        
        // Update filters with current settings
        updateFilters();
        
        // Reset state
        reset();
    }
    
    void processBlock(juce::AudioBuffer<float>& buffer) override
    {
        // Choose the right processing method based on mode
        if (mode == 1)
            processMode1(buffer);
        else
            processMode2(buffer);
    }
    
    void reset() override
    {
        // Clear delay buffer
        delayBuffer.clear();
        
        // Reset read positions
        for (size_t i = 0; i < readPos.size(); ++i)
        {
            readPos[i] = 0.0f;
        }
        
        // Reset crossfade states
        for (size_t i = 0; i < crossfadePos.size() && i < isCrossfading.size() && i < crossfadeStartPos.size(); ++i)
        {
            crossfadePos[i] = 0;
            isCrossfading[i] = false;
            crossfadeStartPos[i] = 0;
        }
        
        // Reset write position
        writePos = 0;
        
        // Reset all filters
        for (auto& filter : lowpassFilters)
        {
            if (filter)
                filter->reset();
        }
        
        for (auto& filter : subHarmonicFilters)
        {
            if (filter)
                filter->reset();
        }
        
        // Reset sub-harmonic detection
        for (auto& rectifier : subHarmonicRectifiers)
        {
            rectifier = 0.0f;
        }
    }

    void setParameterValue(int paramIndex, float normalizedValue) override
    {
        juce::Logger::writeToLog(
            "G2BEffect::setParameterValue - Index: " +
            juce::String(paramIndex) + ", Value: " + juce::String(normalizedValue));

        try {
            if (paramIndex == 0) {
                // Balance: 0.0 to 1.0
                balance = normalizedValue;
                juce::Logger::writeToLog("Balance set to: " + juce::String(balance));
            } else if (paramIndex == 1) {
                // Mode: 1 or 2
                mode = static_cast<int>(normalizedValue) + 1; // Convert 0-1 range to 1-2
                updateFilters(); // Update filters when mode changes
                juce::Logger::writeToLog("Mode set to: " + juce::String(mode));
            } else {
                juce::Logger::writeToLog("WARNING: Unknown parameter index: " + juce::String(paramIndex));
                return;
            }

            juce::Logger::writeToLog(
                "G2BEffect::setParameterValue - END - Successfully set parameter");
        } catch (std::exception& e) {
            juce::Logger::writeToLog("ERROR in setParameterValue: " + juce::String(e.what()));
        }
    }

    float getParameterValue(int paramIndex) const override
    {
        switch (paramIndex)
        {
            case 0: return balance; // Already in range 0-1
            case 1: return static_cast<float>(mode - 1); // Convert from 1-2 to 0-1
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
            "G2BEffect::parameterChanged - ID: " + parameterID +
            ", Value: " + juce::String(newValue));

        if (parameterID == "G2BBalance")
        {
            balance = newValue;
        }
        else if (parameterID == "G2BMode")
        {
            mode = static_cast<int>(newValue);
            updateFilters(); // Update filters when mode changes
        }
    }

    void updateLocalValues()
    {
        // Safely update local cached values from atomic parameters with null checks
        if (balanceParam) balance = *balanceParam;
        if (modeParam) mode = static_cast<int>(*modeParam);
        
        // Initialize sub-harmonic rectifiers
        subHarmonicRectifiers.resize(numChannels, 0.0f);
        
        // Update filters based on new values
        updateFilters();
    }

    void updateFilters()
    {
        if (sampleRate <= 0.0)
            return;

        try {
            // Create filter coefficients based on mode
            if (mode == 1)
            {
                // Mode 1: Basic low-pass filter
                float cutoffFreq = 250.0f;
                float resonance = 0.7f;
                
                juce::IIRCoefficients coeffs = juce::IIRCoefficients::makeLowPass(sampleRate, cutoffFreq, resonance);
                
                for (auto& filter : lowpassFilters)
                {
                    if (filter)
                        filter->setCoefficients(coeffs);
                }
            }
            else // Mode 2
            {
                // Mode 2: Different cutoff for main low-pass
                float cutoffFreq = 200.0f;
                float resonance = 0.7f;
                
                juce::IIRCoefficients coeffs = juce::IIRCoefficients::makeLowPass(sampleRate, cutoffFreq, resonance);
                
                for (auto& filter : lowpassFilters)
                {
                    if (filter)
                        filter->setCoefficients(coeffs);
                }
                
                // Sub-harmonic filter (lower cutoff to isolate fundamental)
                float subCutoffFreq = 100.0f;
                juce::IIRCoefficients subCoeffs = juce::IIRCoefficients::makeLowPass(sampleRate, subCutoffFreq, resonance);
                
                for (auto& filter : subHarmonicFilters)
                {
                    if (filter)
                        filter->setCoefficients(subCoeffs);
                }
            }
            
            juce::Logger::writeToLog("G2B filters updated for mode: " + juce::String(mode));
        }
        catch (std::exception& e) {
            juce::Logger::writeToLog("ERROR updating G2B filters: " + juce::String(e.what()));
        }
    }
    
    void processMode1(juce::AudioBuffer<float>& buffer)
    {
        // Make a copy of the input for dry/wet mixing
        juce::AudioBuffer<float> dryBuffer;
        dryBuffer.makeCopyOf(buffer);
        
        // Calculate pitch ratio for octave down (2^(-12/12) = 0.5)
        float pitchRatio = 0.5f;
        
        // Process each channel
        for (int channel = 0; channel < buffer.getNumChannels() && channel < numChannels; ++channel)
        {
            auto* channelData = buffer.getWritePointer(channel);
            float currentReadPos = readPos[channel];
            
            // Process each sample
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                float inputSample = channelData[sample];
                
                // Store input in delay buffer
                delayBuffer.setSample(channel, writePos, inputSample);
                
                // Read from delay buffer with linear interpolation
                float outputSample = 0.0f;
                int readPosInt = static_cast<int>(currentReadPos);
                float readPosFrac = currentReadPos - readPosInt;
                
                // Wrap read position
                int wrappedReadPos = readPosInt % delayBuffer.getNumSamples();
                int wrappedReadPosNext = (wrappedReadPos + 1) % delayBuffer.getNumSamples();
                
                if (wrappedReadPos >= 0 && wrappedReadPosNext < delayBuffer.getNumSamples())
                {
                    float sample1 = delayBuffer.getSample(channel, wrappedReadPos);
                    float sample2 = delayBuffer.getSample(channel, wrappedReadPosNext);
                    outputSample = sample1 + readPosFrac * (sample2 - sample1);
                }
                
                // Apply crossfading if needed
                if (isCrossfading[channel])
                {
                    float fadePos = static_cast<float>(crossfadePos[channel]) / crossfadeLength;
                    outputSample = outputSample * fadePos + 
                                  delayBuffer.getSample(channel, crossfadeStartPos[channel]) * (1.0f - fadePos);
                    
                    crossfadePos[channel]++;
                    if (crossfadePos[channel] >= crossfadeLength)
                    {
                        isCrossfading[channel] = false;
                    }
                }
                
                // Apply low-pass filter (for bass tone)
                if (channel < lowpassFilters.size() && lowpassFilters[channel])
                {
                    outputSample = lowpassFilters[channel]->processSingleSampleRaw(outputSample);
                }
                
                // Update read position
                currentReadPos += pitchRatio;
                
                // Handle buffer wrap-around with crossfading
                if (currentReadPos >= delayBuffer.getNumSamples() - crossfadeLength)
                {
                    crossfadeStartPos[channel] = wrappedReadPos;
                    crossfadePos[channel] = 0;
                    isCrossfading[channel] = true;
                    currentReadPos = 0.0f;
                }
                
                readPos[channel] = currentReadPos;
                
                // Store processed sample
                channelData[sample] = outputSample;
            }
        }
        
        // Update write position with wrap-around
        writePos = (writePos + buffer.getNumSamples()) % delayBuffer.getNumSamples();
        
        // Apply balance mixing
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            float* wetData = buffer.getWritePointer(channel);
            const float* dryData = dryBuffer.getReadPointer(channel);
            
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                wetData[i] = dryData[i] * (1.0f - balance) + wetData[i] * balance;
            }
        }
    }
    
    void processMode2(juce::AudioBuffer<float>& buffer)
    {
        // Make a copy of the input for dry/wet mixing
        juce::AudioBuffer<float> dryBuffer;
        dryBuffer.makeCopyOf(buffer);
        
        // Process bass signal similar to Mode 1, but with additional sub-harmonic generation
        float pitchRatio = 0.5f;
        
        // Process each channel
        for (int channel = 0; channel < buffer.getNumChannels() && channel < numChannels; ++channel)
        {
            auto* channelData = buffer.getWritePointer(channel);
            float currentReadPos = readPos[channel];
            
            // Process each sample for pitch shifting
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                float inputSample = channelData[sample];
                
                // Store input in delay buffer
                delayBuffer.setSample(channel, writePos, inputSample);
                
                // Read from delay buffer with linear interpolation
                float outputSample = 0.0f;
                int readPosInt = static_cast<int>(currentReadPos);
                float readPosFrac = currentReadPos - readPosInt;
                
                // Wrap read position
                int wrappedReadPos = readPosInt % delayBuffer.getNumSamples();
                int wrappedReadPosNext = (wrappedReadPos + 1) % delayBuffer.getNumSamples();
                
                if (wrappedReadPos >= 0 && wrappedReadPosNext < delayBuffer.getNumSamples())
                {
                    float sample1 = delayBuffer.getSample(channel, wrappedReadPos);
                    float sample2 = delayBuffer.getSample(channel, wrappedReadPosNext);
                    outputSample = sample1 + readPosFrac * (sample2 - sample1);
                }
                
                // Apply crossfading if needed
                if (isCrossfading[channel])
                {
                    float fadePos = static_cast<float>(crossfadePos[channel]) / crossfadeLength;
                    outputSample = outputSample * fadePos + 
                                  delayBuffer.getSample(channel, crossfadeStartPos[channel]) * (1.0f - fadePos);
                    
                    crossfadePos[channel]++;
                    if (crossfadePos[channel] >= crossfadeLength)
                    {
                        isCrossfading[channel] = false;
                    }
                }
                
                // Apply low-pass filter for basic bass tone
                if (channel < lowpassFilters.size() && lowpassFilters[channel])
                {
                    outputSample = lowpassFilters[channel]->processSingleSampleRaw(outputSample);
                }
                
                // Update read position
                currentReadPos += pitchRatio;
                
                // Handle buffer wrap-around with crossfading
                if (currentReadPos >= delayBuffer.getNumSamples() - crossfadeLength)
                {
                    crossfadeStartPos[channel] = wrappedReadPos;
                    crossfadePos[channel] = 0;
                    isCrossfading[channel] = true;
                    currentReadPos = 0.0f;
                }
                
                readPos[channel] = currentReadPos;
                
                // Store processed sample (will enhance with sub-harmonic later)
                channelData[sample] = outputSample;
            }
            
            // Enhanced Mode 2: Add sub-harmonic content
            // First isolate low frequencies
            float* data = channelData;
            float& rectifier = subHarmonicRectifiers[channel];
            
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                // Filter to get low-frequency content
                float lowFreqSample = 0.0f;
                if (channel < subHarmonicFilters.size() && subHarmonicFilters[channel])
                {
                    lowFreqSample = subHarmonicFilters[channel]->processSingleSampleRaw(data[sample]);
                }
                
                // Generate sub-harmonic by rectification and filtering
                rectifier = 0.9f * rectifier + 0.1f * std::abs(lowFreqSample);
                
                // Mix in the sub-harmonic
                data[sample] = data[sample] + (rectifier * 0.3f); // 30% mix of sub-harmonic
            }
        }
        
        // Update write position with wrap-around
        writePos = (writePos + buffer.getNumSamples()) % delayBuffer.getNumSamples();
        
        // Apply balance mixing
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            float* wetData = buffer.getWritePointer(channel);
            const float* dryData = dryBuffer.getReadPointer(channel);
            
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                wetData[i] = dryData[i] * (1.0f - balance) + wetData[i] * balance;
            }
        }
    }

    // Parameter pointers
    std::atomic<float>* balanceParam = nullptr;
    std::atomic<float>* modeParam = nullptr;

    // Parameter values
    double sampleRate = 44100.0;
    int numChannels = 2;
    float balance = 0.5f;         // 0.0 to 1.0
    int mode = 2;                 // 1 or 2

    // Audio processing state - pitch shifting
    juce::AudioBuffer<float> delayBuffer;
    int writePos = 0;
    std::vector<float> readPos;
    
    // Crossfading to avoid clicks on wrap-around
    std::vector<int> crossfadePos;
    std::vector<int> crossfadeStartPos;
    std::vector<bool> isCrossfading;
    int crossfadeLength = 0;
    
    // DSP filters
    std::vector<std::unique_ptr<juce::IIRFilter>> lowpassFilters;
    std::vector<std::unique_ptr<juce::IIRFilter>> subHarmonicFilters;
    std::vector<float> subHarmonicRectifiers;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(G2BEffect)
};

} // namespace VirtualLoopStationEffects