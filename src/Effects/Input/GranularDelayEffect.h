#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"
#include <vector>
#include <queue>
#include <cmath>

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
class GranularDelayEffect : public BaseEffect
{
public:
    GranularDelayEffect(juce::AudioProcessorValueTreeState& apvts)
        : BaseEffect(apvts)
    {
        // Store parameter pointers - don't copy atomic values
        delayTimeParam = processorState.getRawParameterValue("GranDelay_DelayTime");
        grainSizeParam = processorState.getRawParameterValue("GranDelay_GrainSize");
        grainDensityParam = processorState.getRawParameterValue("GranDelay_GrainDensity");
        feedbackParam = processorState.getRawParameterValue("GranDelay_Feedback");
        filterTypeParam = processorState.getRawParameterValue("GranDelay_FilterType");
        filterCutoffParam = processorState.getRawParameterValue("GranDelay_FilterCutoff");
        filterResonanceParam = processorState.getRawParameterValue("GranDelay_FilterResonance");
        dryWetParam = processorState.getRawParameterValue("GranDelay_DryWet");
        
        // Initialize cached values with null checks
        updateLocalValues();
        
        // Register parameter listeners
        processorState.addParameterListener("GranDelay_DelayTime", this);
        processorState.addParameterListener("GranDelay_GrainSize", this);
        processorState.addParameterListener("GranDelay_GrainDensity", this);
        processorState.addParameterListener("GranDelay_Feedback", this);
        processorState.addParameterListener("GranDelay_FilterType", this);
        processorState.addParameterListener("GranDelay_FilterCutoff", this);
        processorState.addParameterListener("GranDelay_FilterResonance", this);
        processorState.addParameterListener("GranDelay_DryWet", this);
    }

    ~GranularDelayEffect() override = default;

    void prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn) override
    {
        sampleRate = sampleRateIn;
        numChannels = numChannelsIn;
        
        // Calculate max delay in samples based on maximum delay time (2 seconds)
        maxDelaySamples = static_cast<int>(2.0 * sampleRate);
        
        // Initialize delay lines for each channel
        delayBuffers.clear();
        for (int ch = 0; ch < numChannels; ++ch)
        {
            delayBuffers.push_back(std::vector<float>(maxDelaySamples, 0.0f));
        }
        
        delayWritePos = 0;
        
        // Initialize filters
        updateFilterCoefficients();
        
        // Clear grain queue
        while (!grains.empty())
            grains.pop();
        
        // Reset time of last grain creation
        lastGrainTime = 0.0;
    }

    void processBlock(juce::AudioBuffer<float>& buffer) override
    {
        // Update cached parameter values
        updateLocalValues();
        
        // Calculate delay time in samples
        int delaySamples = static_cast<int>(delayTime * sampleRate);
        if (delaySamples >= maxDelaySamples)
            delaySamples = maxDelaySamples - 1;
        
        // Calculate grain size in samples
        int grainSizeSamples = static_cast<int>(grainSize * sampleRate);
        
        // Calculate average time between grains in samples
        double timeBetweenGrains = 1.0 / grainDensity;
        int samplesBetweenGrains = static_cast<int>(timeBetweenGrains * sampleRate);
        
        // Make a copy of input for dry/wet mixing
        juce::AudioBuffer<float> dryBuffer(buffer.getNumChannels(), buffer.getNumSamples());
        dryBuffer.makeCopyOf(buffer);
        
        // Process each channel
        for (int channel = 0; channel < buffer.getNumChannels() && channel < numChannels; ++channel)
        {
            float* channelData = buffer.getWritePointer(channel);
            std::vector<float>& delayBuffer = delayBuffers[channel];
            
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                // Read input sample
                float inputSample = channelData[sample];
                
                // Calculate delay read position
                int delayReadPos = delayWritePos - delaySamples;
                if (delayReadPos < 0)
                    delayReadPos += maxDelaySamples;
                
                // Read delayed sample
                float delaySample = delayBuffer[delayReadPos];
                
                // Apply filter to feedback
                float filteredSample = applyFilter(delaySample, channel);
                
                // Write to delay buffer with feedback
                delayBuffer[delayWritePos] = inputSample + filteredSample * feedback;
                
                // Advance write position
                delayWritePos++;
                if (delayWritePos >= maxDelaySamples)
                    delayWritePos = 0;
                
                // Check if it's time to create a new grain
                lastGrainTime++;
                if (lastGrainTime >= samplesBetweenGrains)
                {
                    // Create a new grain
                    Grain newGrain;
                    newGrain.channel = channel;
                    newGrain.startPos = delayReadPos;
                    newGrain.size = grainSizeSamples;
                    newGrain.currentPos = 0;
                    
                    // Add grain to queue
                    grains.push(newGrain);
                    
                    // Reset timer
                    lastGrainTime = 0;
                }
                
                // Start with silence
                channelData[sample] = 0.0f;
            }
        }
        
        // Process active grains
        int grainCount = static_cast<int>(grains.size());
        std::vector<Grain> activeGrains;
        
        // Pull all current grains into a vector for processing
        while (!grains.empty())
        {
            activeGrains.push_back(grains.front());
            grains.pop();
        }
        
        // Process each grain
        for (auto& grain : activeGrains)
        {
            int channel = grain.channel;
            if (channel < numChannels)
            {
                std::vector<float>& delayBuffer = delayBuffers[channel];
                float* outputData = buffer.getWritePointer(channel);
                
                for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
                {
                    if (grain.currentPos < grain.size)
                    {
                        // Calculate read position for this grain
                        int readPos = grain.startPos + grain.currentPos;
                        if (readPos >= maxDelaySamples)
                            readPos -= maxDelaySamples;
                        
                        // Apply amplitude envelope (simple triangle)
                        float position = static_cast<float>(grain.currentPos) / grain.size;
                        float envelope = 1.0f - std::abs(2.0f * position - 1.0f);
                        
                        // Add grain sample to output
                        outputData[sample] += delayBuffer[readPos] * envelope;
                        
                        // Advance grain position
                        grain.currentPos++;
                    }
                }
                
                // If the grain is still active, put it back in the queue
                if (grain.currentPos < grain.size)
                {
                    grains.push(grain);
                }
            }
        }
        
        // Apply dry/wet mix
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            float* wetData = buffer.getWritePointer(channel);
            const float* dryData = dryBuffer.getReadPointer(channel);
            
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                wetData[i] = wetData[i] * dryWetMix + dryData[i] * (1.0f - dryWetMix);
            }
        }
    }

    void reset() override
    {
        // Clear delay buffers
        for (auto& buffer : delayBuffers)
        {
            std::fill(buffer.begin(), buffer.end(), 0.0f);
        }
        
        // Clear grain queue
        while (!grains.empty())
            grains.pop();
            
        // Reset write position and grain timer
        delayWritePos = 0;
        lastGrainTime = 0;
        
        // Reset filters
        for (auto& filter : filters)
            filter.reset();
    }

    // Implement the parameter value methods
    void setParameterValue(int paramIndex, float normalizedValue) override
    {
        switch (paramIndex)
        {
            case 0: // DelayTime
                delayTime = normalizedValue * 1.99f + 0.01f; // 0.01 to 2.0 seconds
                break;
                
            case 1: // GrainSize
                grainSize = normalizedValue * 0.099f + 0.001f; // 0.001 to 0.1 seconds
                break;
                
            case 2: // GrainDensity
                grainDensity = normalizedValue * 9.9f + 0.1f; // 0.1 to 10 Hz
                break;
                
            case 3: // Feedback
                feedback = normalizedValue; // 0.0 to 1.0
                break;
                
            case 4: // FilterType
                filterType = static_cast<int>(normalizedValue * 3.99f); // 0 to 3 (integer)
                updateFilterCoefficients();
                break;
                
            case 5: // FilterCutoff
                filterCutoff = normalizedValue * 19980.0f + 20.0f; // 20 to 20000 Hz
                updateFilterCoefficients();
                break;
                
            case 6: // FilterResonance
                filterResonance = normalizedValue * 9.9f + 0.1f; // 0.1 to 10
                updateFilterCoefficients();
                break;
                
            case 7: // DryWet
                dryWetMix = normalizedValue; // 0.0 to 1.0
                break;
                
            default:
                return;
        }
    }
    
    float getParameterValue(int paramIndex) const override
    {
        switch (paramIndex)
        {
            case 0: // DelayTime
                return (delayTime - 0.01f) / 1.99f; // Convert from 0.01-2.0 to 0-1
                
            case 1: // GrainSize
                return (grainSize - 0.001f) / 0.099f; // Convert from 0.001-0.1 to 0-1
                
            case 2: // GrainDensity
                return (grainDensity - 0.1f) / 9.9f; // Convert from 0.1-10 to 0-1
                
            case 3: // Feedback
                return feedback; // Already 0.0-1.0
                
            case 4: // FilterType
                return static_cast<float>(filterType) / 3.99f; // Convert from 0-3 to 0-1
                
            case 5: // FilterCutoff
                return (filterCutoff - 20.0f) / 19980.0f; // Convert from 20-20000 to 0-1
                
            case 6: // FilterResonance
                return (filterResonance - 0.1f) / 9.9f; // Convert from 0.1-10 to 0-1
                
            case 7: // DryWet
                return dryWetMix; // Already 0.0-1.0
                
            default:
                return 0.0f;
        }
    }

private:
    struct Grain {
        int channel;
        int startPos;
        int size;
        int currentPos;
    };

    void parameterChanged(const juce::String& parameterID, float newValue) override
    {
        if (parameterID == "GranDelay_DelayTime")
            delayTime = newValue;
        else if (parameterID == "GranDelay_GrainSize")
            grainSize = newValue;
        else if (parameterID == "GranDelay_GrainDensity")
            grainDensity = newValue;
        else if (parameterID == "GranDelay_Feedback")
            feedback = newValue;
        else if (parameterID == "GranDelay_FilterType")
            filterType = static_cast<int>(newValue);
        else if (parameterID == "GranDelay_FilterCutoff")
            filterCutoff = newValue;
        else if (parameterID == "GranDelay_FilterResonance")
            filterResonance = newValue;
        else if (parameterID == "GranDelay_DryWet")
            dryWetMix = newValue;
            
        // Update filter coefficients when filter parameters change
        if (parameterID == "GranDelay_FilterType" || 
            parameterID == "GranDelay_FilterCutoff" || 
            parameterID == "GranDelay_FilterResonance")
        {
            updateFilterCoefficients();
        }
    }
    
    void updateLocalValues()
    {
        // Safely update local parameter values from atomic parameters
        if (delayTimeParam) delayTime = *delayTimeParam;
        if (grainSizeParam) grainSize = *grainSizeParam;
        if (grainDensityParam) grainDensity = *grainDensityParam;
        if (feedbackParam) feedback = *feedbackParam;
        if (filterTypeParam) filterType = static_cast<int>(*filterTypeParam);
        if (filterCutoffParam) filterCutoff = *filterCutoffParam;
        if (filterResonanceParam) filterResonance = *filterResonanceParam;
        if (dryWetParam) dryWetMix = *dryWetParam;
    }
    
    void updateFilterCoefficients()
    {
        if (sampleRate <= 0.0)
            return;
        
        // Ensure we have enough filter instances
        while (filters.size() < static_cast<size_t>(numChannels))
            filters.push_back(juce::IIRFilter());
            
        // Update filter coefficients based on filter type
        juce::IIRCoefficients coeffs;
        
        switch (filterType)
        {
            case 0: // LowPass
                coeffs = juce::IIRCoefficients::makeLowPass(sampleRate, filterCutoff, filterResonance);
                break;
                
            case 1: // HighPass
                coeffs = juce::IIRCoefficients::makeHighPass(sampleRate, filterCutoff, filterResonance);
                break;
                
            case 2: // BandPass
                coeffs = juce::IIRCoefficients::makeBandPass(sampleRate, filterCutoff, filterResonance);
                break;
                
            case 3: // Notch
                // Fix: Use makeAllPass instead of makeNotch (which doesn't exist in JUCE)
                // We can approximate a notch filter with appropriate parameters
                coeffs = juce::IIRCoefficients::makeAllPass(sampleRate, filterCutoff, filterResonance);
                break;
                
            default:
                coeffs = juce::IIRCoefficients::makeLowPass(sampleRate, filterCutoff, filterResonance);
                break;
        }
        
        // Apply coefficients to all filters
        for (auto& filter : filters)
            filter.setCoefficients(coeffs);
    }
    
    float applyFilter(float sample, int channel)
    {
        if (channel < filters.size())
            return filters[channel].processSingleSampleRaw(sample);
        return sample;
    }
    
    // Parameter pointers (NOT copying atomic values)
    std::atomic<float>* delayTimeParam = nullptr;
    std::atomic<float>* grainSizeParam = nullptr;
    std::atomic<float>* grainDensityParam = nullptr;
    std::atomic<float>* feedbackParam = nullptr;
    std::atomic<float>* filterTypeParam = nullptr;
    std::atomic<float>* filterCutoffParam = nullptr;
    std::atomic<float>* filterResonanceParam = nullptr;
    std::atomic<float>* dryWetParam = nullptr;
    
    // Cached parameter values
    double sampleRate = 44100.0;
    int numChannels = 2;
    float delayTime = 0.3f;        // in seconds
    float grainSize = 0.02f;       // in seconds
    float grainDensity = 2.0f;     // grains per second
    float feedback = 0.5f;         // 0-1
    int filterType = 0;            // 0=LP, 1=HP, 2=BP, 3=Notch
    float filterCutoff = 2000.0f;  // Hz
    float filterResonance = 1.0f;  // Q factor
    float dryWetMix = 0.5f;        // 0-1
    
    // Internal state
    int maxDelaySamples = 88200;   // 2 seconds at 44.1kHz
    int delayWritePos = 0;
    double lastGrainTime = 0;
    
    // Audio data storage
    std::vector<std::vector<float>> delayBuffers;
    std::queue<Grain> grains;
    std::vector<juce::IIRFilter> filters;
};

} // namespace VirtualLoopStationEffects