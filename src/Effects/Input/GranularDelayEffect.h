#pragma once

#include <JuceHeader.h>
#include <cmath>
#include <queue>
#include <vector>
#include "../BaseEffect.h"

namespace VirtualLoopStationEffects {

/**
 * @brief Granular Delay Effect.
 * Creates a delay effect with granular processing and filtering.
 *
 * @parameters
 * - GranularDelayTime: Delay time for grains (0.01s - 2s).
 * - GrainSize: Duration of each grain (0.001s - 0.1s).
 * - GrainDensity: Rate of grain generation (0.1 - 10 Hz).
 * - Feedback: Delay feedback (0 - 1).
 * - FilterType: Type of filter applied to grains (Low-pass, High-pass,
 * Band-pass, Notch).
 * - FilterCutoffFreq: Cutoff frequency of the grain filter (20Hz - 20kHz).
 * - FilterResonance: Resonance of the grain filter (0.1 - 10).
 * - DryWet*: Dry/Wet mix (0 - 1).
 */
class GranularDelayEffect : public BaseEffect {
public:
    GranularDelayEffect(juce::AudioProcessorValueTreeState& apvts)
        : BaseEffect(apvts) {
        delayTimeParam = processorState.getRawParameterValue("GranDelay_DelayTime");
        grainSizeParam = processorState.getRawParameterValue("GranDelay_GrainSize");
        grainDensityParam = processorState.getRawParameterValue("GranDelay_GrainDensity");
        feedbackParam = processorState.getRawParameterValue("GranDelay_Feedback");
        filterTypeParam = processorState.getRawParameterValue("GranDelay_FilterType");
        filterCutoffParam = processorState.getRawParameterValue("GranDelay_FilterCutoff");
        filterResonanceParam = processorState.getRawParameterValue("GranDelay_FilterResonance");
        dryWetParam = processorState.getRawParameterValue("GranDelay_DryWet");

        updateLocalValues();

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

    void prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn) override {
        sampleRate = sampleRateIn;
        numChannels = numChannelsIn;
        
        juce::Logger::writeToLog("GranularDelayEffect::prepareToPlay - sampleRate: " + 
                                juce::String(sampleRate) + ", channels: " + 
                                juce::String(numChannels));
        
        maxDelaySamples = static_cast<int>(2.0 * sampleRate);
        
        delayBuffers.clear();
        for (int ch = 0; ch < numChannels; ++ch) {
            delayBuffers.push_back(std::vector<float>(maxDelaySamples, 0.0f));
        }
        
        delayWritePos = 0;
        lastGrainTime = 0.0;
        
        // Initialize filters with correct size and reset them
        filters.resize(numChannels);
        for (auto& filter : filters) {
            filter.reset();
        }
        
        updateFilterCoefficients();
        
        // Clear grain queue
        while (!grains.empty()) {
            grains.pop();
        }
    }

    void processBlock(juce::AudioBuffer<float>& buffer) override {
        updateLocalValues();
        
        // Calculate delay parameters
        int delaySamples = static_cast<int>(delayTime * sampleRate);
        if (delaySamples >= maxDelaySamples) delaySamples = maxDelaySamples - 1;
        
        int grainSizeSamples = static_cast<int>(grainSize * sampleRate);
        double timeBetweenGrains = 1.0 / grainDensity;
        int samplesBetweenGrains = static_cast<int>(timeBetweenGrains * sampleRate);
        
        // Make a copy of the input for dry/wet mixing
        juce::AudioBuffer<float> dryBuffer(buffer.getNumChannels(), buffer.getNumSamples());
        dryBuffer.makeCopyOf(buffer);
        
        // Process each channel
        for (int channel = 0; channel < buffer.getNumChannels() && channel < numChannels; ++channel) {
            float* channelData = buffer.getWritePointer(channel);
            std::vector<float>& delayBuffer = delayBuffers[channel];
            
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample) {
                // Get the input sample
                float inputSample = channelData[sample];
                
                // Calculate delay read position
                int delayReadPos = delayWritePos - delaySamples;
                if (delayReadPos < 0) delayReadPos += maxDelaySamples;
                
                // Get delayed sample and apply filter
                float delaySample = delayBuffer[delayReadPos];
                float filteredSample = applyFilter(delaySample, channel);
                
                // Write to delay buffer with feedback (limited to safe range)
                delayBuffer[delayWritePos] = inputSample + (filteredSample * feedback);
                
                // Advance write position with wrap-around
                delayWritePos++;
                if (delayWritePos >= maxDelaySamples) delayWritePos = 0;
                
                // Check if it's time to create a new grain
                lastGrainTime++;
                if (lastGrainTime >= samplesBetweenGrains) {
                    // Create a new grain
                    Grain newGrain;
                    newGrain.channel = channel;
                    newGrain.startPos = delayReadPos;
                    newGrain.size = grainSizeSamples;
                    newGrain.currentPos = 0;
                    grains.push(newGrain);
                    
                    // Reset timer
                    lastGrainTime = 0;
                }
                
                // Initialize output sample to silence (critical for correct grain accumulation)
                channelData[sample] = 0.0f;
            }
        }
        
        // Process all active grains
        std::vector<Grain> activeGrains;
        while (!grains.empty()) {
            activeGrains.push_back(grains.front());
            grains.pop();
        }
        
        for (auto& grain : activeGrains) {
            int channel = grain.channel;
            if (channel < numChannels) {
                std::vector<float>& delayBuffer = delayBuffers[channel];
                float* outputData = buffer.getWritePointer(channel);
                
                for (int sample = 0; sample < buffer.getNumSamples(); ++sample) {
                    if (grain.currentPos < grain.size) {
                        // Calculate read position for this grain
                        int readPos = grain.startPos + grain.currentPos;
                        if (readPos >= maxDelaySamples) readPos -= maxDelaySamples;
                        
                        // Apply triangle envelope
                        float position = static_cast<float>(grain.currentPos) / grain.size;
                        float envelope = 1.0f - std::abs(2.0f * position - 1.0f);
                        
                        // Add grain sample to output with envelope
                        outputData[sample] += delayBuffer[readPos] * envelope * 0.5f;
                        grain.currentPos++;
                    }
                }
                
                // Put back in the queue if the grain is still active
                if (grain.currentPos < grain.size) {
                    grains.push(grain);
                }
            }
        }
        
        // Apply dry/wet mix
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel) {
            float* wetData = buffer.getWritePointer(channel);
            const float* dryData = dryBuffer.getReadPointer(channel);
            
            for (int i = 0; i < buffer.getNumSamples(); ++i) {
                wetData[i] = wetData[i] * dryWetMix + dryData[i] * (1.0f - dryWetMix);
            }
        }
        
        // Periodically log output level for debugging
        static int debugCounter = 0;
        if (++debugCounter >= 100) {
            debugCounter = 0;
            float maxLevel = 0.0f;
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch) {
                maxLevel = std::max(maxLevel, buffer.getMagnitude(ch, 0, buffer.getNumSamples()));
            }
            juce::Logger::writeToLog("GranularDelay output level: " + juce::String(maxLevel) + 
                                  ", active grains: " + juce::String(grains.size()));
        }
    }

    void reset() override {
        // Clear delay buffers
        for (auto& buffer : delayBuffers) {
            std::fill(buffer.begin(), buffer.end(), 0.0f);
        }
        
        // Clear grain queue
        while (!grains.empty()) {
            grains.pop();
        }
        
        // Reset write position and grain timer
        delayWritePos = 0;
        lastGrainTime = 0;
        
        // Reset filters
        for (auto& filter : filters) {
            filter.reset();
        }
    }

    void setParameterValue(int paramIndex, float normalizedValue) override {
        juce::Logger::writeToLog(
            "GranularDelayEffect::setParameterValue - Index: " +
            juce::String(paramIndex) + ", Value: " + juce::String(normalizedValue));

        if (paramIndex < 0 || paramIndex > 20) {
            juce::Logger::writeToLog("ERROR: Invalid paramIndex: " + juce::String(paramIndex));
            return;
        }

        try {
            if (paramIndex == 0) {
                delayTime = normalizedValue * 1.99f + 0.01f; // 0.01 to 2.0 seconds
                juce::Logger::writeToLog("DelayTime set to: " + juce::String(delayTime) + "s");
            } else if (paramIndex == 1) {
                grainSize = normalizedValue * 0.099f + 0.001f; // 0.001 to 0.1 seconds
                juce::Logger::writeToLog("GrainSize set to: " + juce::String(grainSize) + "s");
            } else if (paramIndex == 2) {
                grainDensity = normalizedValue * 9.9f + 0.1f; // 0.1 to 10 Hz
                juce::Logger::writeToLog("GrainDensity set to: " + juce::String(grainDensity) + " Hz");
            } else if (paramIndex == 3) {
                feedback = normalizedValue * 0.8f; // Limit to 0.8 max feedback to prevent runaway
                juce::Logger::writeToLog("Feedback set to: " + juce::String(feedback));
            } else if (paramIndex == 4) {
                filterType = static_cast<int>(normalizedValue);
                updateFilterCoefficients();
                juce::Logger::writeToLog("FilterType set to: " + juce::String(filterType));
            } else if (paramIndex == 5) {
                filterCutoff = normalizedValue * 19980.0f + 20.0f; // 20 to 20000 Hz
                updateFilterCoefficients();
                juce::Logger::writeToLog("FilterCutoff set to: " + juce::String(filterCutoff) + " Hz");
            } else if (paramIndex == 6) {
                filterResonance = normalizedValue * 4.9f + 0.1f; // 0.1 to 5.0 resonance
                updateFilterCoefficients();
                juce::Logger::writeToLog("FilterResonance set to: " + juce::String(filterResonance));
            } else if (paramIndex == 7) {
                dryWetMix = normalizedValue; // 0.0 to 1.0
                juce::Logger::writeToLog("DryWet mix set to: " + juce::String(dryWetMix));
            } else {
                juce::Logger::writeToLog("WARNING: Unknown parameter index: " + juce::String(paramIndex));
                return;
            }

            juce::Logger::writeToLog(
                "GranularDelayEffect::setParameterValue - END - Successfully set parameter");
        } catch (std::exception& e) {
            juce::Logger::writeToLog("ERROR in setParameterValue: " + juce::String(e.what()));
        }
    }

    float getParameterValue(int paramIndex) const override {
        switch (paramIndex) {
            case 0: return (delayTime - 0.01f) / 1.99f; // Convert from 0.01-2.0 to 0-1
            case 1: return (grainSize - 0.001f) / 0.099f; // Convert from 0.001-0.1 to 0-1
            case 2: return (grainDensity - 0.1f) / 9.9f; // Convert from 0.1-10 to 0-1
            case 3: return feedback / 0.8f; // Convert from 0.0-0.8 to 0-1
            case 4: return static_cast<float>(filterType); // Direct index
            case 5: return (filterCutoff - 20.0f) / 19980.0f; // Convert from 20-20000 to 0-1
            case 6: return (filterResonance - 0.1f) / 4.9f; // Convert from 0.1-5.0 to 0-1
            case 7: return dryWetMix; // Already in range 0-1
            default: return 0.0f;
        }
    }

private:
    struct Grain {
        int channel;
        int startPos;
        int size;
        int currentPos;
    };

    void parameterChanged(const juce::String& parameterID, float newValue) override {
        juce::Logger::writeToLog(
            "GranularDelayEffect::parameterChanged - ID: " + parameterID +
            ", Value: " + juce::String(newValue));

        // Direct parameter value updates - no transformations here
        if (parameterID == "GranDelay_DelayTime") {
            delayTime = newValue;
        } else if (parameterID == "GranDelay_GrainSize") {
            grainSize = newValue;
        } else if (parameterID == "GranDelay_GrainDensity") {
            grainDensity = newValue;
        } else if (parameterID == "GranDelay_Feedback") {
            feedback = newValue * 0.8f; // Limit to 80% max feedback
        } else if (parameterID == "GranDelay_FilterType") {
            filterType = static_cast<int>(newValue);
            updateFilterCoefficients();
        } else if (parameterID == "GranDelay_FilterCutoff") {
            filterCutoff = newValue;
            updateFilterCoefficients();
        } else if (parameterID == "GranDelay_FilterResonance") {
            filterResonance = newValue;
            updateFilterCoefficients();
        } else if (parameterID == "GranDelay_DryWet") {
            dryWetMix = newValue;
        }
    }

    void updateLocalValues() {
        // Update parameter values from APVTS
        if (delayTimeParam) delayTime = *delayTimeParam; // * 1.99f + 0.01f;
        if (grainSizeParam) grainSize = *grainSizeParam; // * 0.099f + 0.001f;
        if (grainDensityParam) grainDensity = *grainDensityParam; // * 9.9f + 0.1f;
        if (feedbackParam) feedback = *feedbackParam * 0.8f; // Limit feedback to prevent runaway
        if (filterTypeParam) filterType = static_cast<int>(*filterTypeParam);
        if (filterCutoffParam) filterCutoff = *filterCutoffParam; // * 19980.0f + 20.0f;
        if (filterResonanceParam) filterResonance = *filterResonanceParam; // * 4.9f + 0.1f;
        if (dryWetParam) dryWetMix = *dryWetParam;
        
        // Update filter coefficients if filter parameters changed
        if (filterTypeParam || filterCutoffParam || filterResonanceParam) {
            updateFilterCoefficients();
        }
    }

    void updateFilterCoefficients() {
        if (sampleRate <= 0.0) return;

        // Create filter coefficients based on filter type
        juce::IIRCoefficients coeffs;
        switch (filterType) {
            case 0: // LowPass
                coeffs = juce::IIRCoefficients::makeLowPass(sampleRate, filterCutoff, filterResonance);
                break;
            case 1: // HighPass
                coeffs = juce::IIRCoefficients::makeHighPass(sampleRate, filterCutoff, filterResonance);
                break;
            case 2: // BandPass
                coeffs = juce::IIRCoefficients::makeBandPass(sampleRate, filterCutoff, filterResonance);
                break;
            case 3: // Notch - Corrected to use proper Notch filter
                coeffs = juce::IIRCoefficients::makeAllPass(sampleRate, filterCutoff, filterResonance);
                break;
            default:
                coeffs = juce::IIRCoefficients::makeLowPass(sampleRate, filterCutoff, filterResonance);
                break;
        }

        // Apply coefficients to all filters
        for (auto& filter : filters) {
            filter.setCoefficients(coeffs);
        }
    }

    float applyFilter(float sample, int channel) {
        if (channel < filters.size())
            return filters[channel].processSingleSampleRaw(sample);
        return sample;
    }

    // Parameter pointers
    std::atomic<float>* delayTimeParam = nullptr;
    std::atomic<float>* grainSizeParam = nullptr;
    std::atomic<float>* grainDensityParam = nullptr;
    std::atomic<float>* feedbackParam = nullptr;
    std::atomic<float>* filterTypeParam = nullptr;
    std::atomic<float>* filterCutoffParam = nullptr;
    std::atomic<float>* filterResonanceParam = nullptr;
    std::atomic<float>* dryWetParam = nullptr;

    // Parameter values
    double sampleRate = 44100.0;
    int numChannels = 2;
    float delayTime = 0.3f;        // in seconds
    float grainSize = 0.02f;       // in seconds
    float grainDensity = 2.0f;     // grains per second
    float feedback = 0.4f;         // 0.0-0.8 (limited)
    int filterType = 0;            // 0=LP, 1=HP, 2=BP, 3=Notch
    float filterCutoff = 2000.0f;  // Hz
    float filterResonance = 1.0f;  // Q factor
    float dryWetMix = 0.5f;        // 0.0-1.0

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