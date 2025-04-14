#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"

namespace VirtualLoopStationEffects
{

/**
 * @brief Transpose Effect.
 * Transposes the pitch of the input signal by semitones.
 *
 * @parameters
 * - Semitones: Number of semitones to transpose (-12 to +12).
 * - Mode: Transposition mode (1 or 2).
 * - FormantCorrection: Formant correction amount (0 - 1).
 * - DryWet: Dry/Wet mix (0 - 1).
 *
 * @usage
 * Use this effect to transpose the pitch of input signals.
 */
class TransposeEffect : public BaseEffect
{
public:
    TransposeEffect(juce::AudioProcessorValueTreeState& apvts)
        : BaseEffect(apvts)
    {
        // Store parameter pointers - don't copy atomic values
        semitonesParam = processorState.getRawParameterValue("TransposeSemitones");
        modeParam = processorState.getRawParameterValue("TransposeMode");
        formantCorrectionParam = processorState.getRawParameterValue("TransposeFormantCorrection");
        dryWetParam = processorState.getRawParameterValue("TransposeDryWet");
        
        // Initialize cached values with null checks
        updateLocalValues();
        
        // Register parameter listeners
        processorState.addParameterListener("TransposeSemitones", this);
        processorState.addParameterListener("TransposeMode", this);
        processorState.addParameterListener("TransposeFormantCorrection", this);
        processorState.addParameterListener("TransposeDryWet", this);
        
        juce::Logger::writeToLog("TransposeEffect initialized");
    }
    
    ~TransposeEffect() override = default;

    void prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn) override
    {
        sampleRate = sampleRateIn;
        numChannels = numChannelsIn;
        
        juce::Logger::writeToLog("TransposeEffect::prepareToPlay - sampleRate: " + 
                               juce::String(sampleRate) + ", channels: " + 
                               juce::String(numChannels));
        
        // Initialize delay buffer for pitch shifting
        const int bufferSize = static_cast<int>(sampleRate * 2.0); // 2 seconds max
        delayBuffer.setSize(numChannels, bufferSize);
        delayBuffer.clear();
        
        // Initialize grain buffer for mode 1
        grainBuffer.setSize(numChannels, static_cast<int>(sampleRate * 0.1)); // 100ms grain buffer
        grainBuffer.clear();
        
        // Initialize read positions for time-stretching
        writePos = 0;
        readPos.resize(numChannels, 0.0f);
        
        // Initialize crossfade parameters
        crossfadeLength = static_cast<int>(sampleRate * 0.005); // 5ms crossfade
        crossfadePos.resize(numChannels, 0);
        isCrossfading.resize(numChannels, false);
        crossfadeStartPos.resize(numChannels, 0);
        
        // Grain parameters for mode 1
        grainSizeSamples = static_cast<int>(sampleRate * 0.05); // 50ms grains
        grainOverlapSamples = static_cast<int>(grainSizeSamples * 0.5f); // 50% overlap
        grainPosition = 0;
        
        // Reset the state
        reset();
    }
    
    void processBlock(juce::AudioBuffer<float>& buffer) override
    {
        // Make a copy of the input for dry/wet mixing
        juce::AudioBuffer<float> dryBuffer;
        if (dryWetMixValue < 1.0f)
        {
            dryBuffer.makeCopyOf(buffer);
        }
        
        // Process based on selected mode
        if (currentMode == 1)
            processMode1(buffer);
        else
            processMode2(buffer);
        
        // Apply dry/wet mix
        if (dryWetMixValue < 1.0f)
        {
            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            {
                float* wetData = buffer.getWritePointer(channel);
                const float* dryData = dryBuffer.getReadPointer(channel);
                
                for (int i = 0; i < buffer.getNumSamples(); ++i)
                {
                    wetData[i] = dryData[i] * (1.0f - dryWetMixValue) + wetData[i] * dryWetMixValue;
                }
            }
        }
    }
    
    void reset() override
    {
        // Clear buffers
        delayBuffer.clear();
        grainBuffer.clear();
        
        // Reset positions
        writePos = 0;
        grainPosition = 0;
        
        // Reset read positions
        for (size_t i = 0; i < readPos.size(); ++i)
        {
            readPos[i] = 0.0f;
        }
        
        // Reset crossfade state
        for (size_t i = 0; i < crossfadePos.size() && 
                          i < isCrossfading.size() && 
                          i < crossfadeStartPos.size(); ++i)
        {
            crossfadePos[i] = 0;
            isCrossfading[i] = false;
            crossfadeStartPos[i] = 0;
        }
        
        // Reset formant correction
        highFreqContent.resize(numChannels);
        for (auto& hfc : highFreqContent)
        {
            hfc = 0.0f;
        }
    }

    void setParameterValue(int paramIndex, float normalizedValue) override
    {
        juce::Logger::writeToLog(
            "TransposeEffect::setParameterValue - Index: " +
            juce::String(paramIndex) + ", Value: " + juce::String(normalizedValue));

        try {
            if (paramIndex == 0) {
                // Semitones: -12 to 12
                semitonesValue = static_cast<int>(normalizedValue * 24.0f) - 12;
                juce::Logger::writeToLog("Semitones set to: " + juce::String(semitonesValue));
            } else if (paramIndex == 1) {
                // Mode: 1 or 2
                currentMode = static_cast<int>(normalizedValue) + 1; // Convert 0-1 range to 1-2
                juce::Logger::writeToLog("Mode set to: " + juce::String(currentMode));
            } else if (paramIndex == 2) {
                // FormantCorrection: 0.0 to 1.0
                formantCorrectionValue = normalizedValue;
                juce::Logger::writeToLog("FormantCorrection set to: " + juce::String(formantCorrectionValue));
            } else if (paramIndex == 3) {
                // DryWet: 0.0 to 1.0
                dryWetMixValue = normalizedValue;
                juce::Logger::writeToLog("DryWet mix set to: " + juce::String(dryWetMixValue));
            } else {
                juce::Logger::writeToLog("WARNING: Unknown parameter index: " + juce::String(paramIndex));
                return;
            }

            juce::Logger::writeToLog(
                "TransposeEffect::setParameterValue - END - Successfully set parameter");
        } catch (std::exception& e) {
            juce::Logger::writeToLog("ERROR in setParameterValue: " + juce::String(e.what()));
        }
    }

    float getParameterValue(int paramIndex) const override
    {
        switch (paramIndex)
        {
            case 0: return static_cast<float>(semitonesValue + 12) / 24.0f; // Convert from -12-12 to 0-1
            case 1: return static_cast<float>(currentMode - 1); // Convert from 1-2 to 0-1
            case 2: return formantCorrectionValue; // Already in range 0-1
            case 3: return dryWetMixValue; // Already in range 0-1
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
            "TransposeEffect::parameterChanged - ID: " + parameterID +
            ", Value: " + juce::String(newValue));

        if (parameterID == "TransposeSemitones")
        {
            semitonesValue = static_cast<int>(newValue);
        }
        else if (parameterID == "TransposeMode")
        {
            currentMode = static_cast<int>(newValue);
        }
        else if (parameterID == "TransposeFormantCorrection")
        {
            formantCorrectionValue = newValue;
        }
        else if (parameterID == "TransposeDryWet")
        {
            dryWetMixValue = newValue;
        }
    }

    void updateLocalValues()
    {
        // Safely update local cached values from atomic parameters with null checks
        if (semitonesParam) semitonesValue = static_cast<int>(*semitonesParam);
        if (modeParam) currentMode = static_cast<int>(*modeParam);
        if (formantCorrectionParam) formantCorrectionValue = *formantCorrectionParam;
        if (dryWetParam) dryWetMixValue = *dryWetParam;
    }
    
    // Process using mode 1 (granular time-domain algorithm)
    void processMode1(juce::AudioBuffer<float>& buffer)
    {
        // Calculate pitch ratio based on semitones
        // The formula is ratio = 2^(n/12) where n is the number of semitones
        float pitchRatio = std::pow(2.0f, semitonesValue / 12.0f);
        
        // Store input for grain processing
        for (int channel = 0; channel < buffer.getNumChannels() && channel < numChannels; ++channel)
        {
            const float* channelData = buffer.getReadPointer(channel);
            
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                // Store input in grain buffer at current write position
                int writeIdx = (writePos + sample) % grainBuffer.getNumSamples();
                grainBuffer.setSample(channel, writeIdx, channelData[sample]);
            }
        }
        
        // Process grains and write to output
        for (int channel = 0; channel < buffer.getNumChannels() && channel < numChannels; ++channel)
        {
            float* outputData = buffer.getWritePointer(channel);
            float currentReadPos = readPos[channel];
            
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                // Read from grain buffer with cubic interpolation for smoother pitch shifts
                float outputSample = 0.0f;
                
                int readPosInt = static_cast<int>(currentReadPos);
                float readPosFrac = currentReadPos - readPosInt;
                
                // Apply cubic interpolation for smoother pitch quality
                if (readPosInt >= 1 && readPosInt < grainBuffer.getNumSamples() - 2)
                {
                    float y0 = grainBuffer.getSample(channel, (readPosInt - 1) % grainBuffer.getNumSamples());
                    float y1 = grainBuffer.getSample(channel, readPosInt % grainBuffer.getNumSamples());
                    float y2 = grainBuffer.getSample(channel, (readPosInt + 1) % grainBuffer.getNumSamples());
                    float y3 = grainBuffer.getSample(channel, (readPosInt + 2) % grainBuffer.getNumSamples());
                    
                    // Cubic interpolation coefficients
                    float a0 = y3 - y2 - y0 + y1;
                    float a1 = y0 - y1 - a0;
                    float a2 = y2 - y0;
                    float a3 = y1;
                    
                    outputSample = ((a0 * readPosFrac + a1) * readPosFrac + a2) * readPosFrac + a3;
                }
                else if (readPosInt < grainBuffer.getNumSamples())
                {
                    // Fall back to linear interpolation at buffer edges
                    float sample1 = grainBuffer.getSample(channel, readPosInt % grainBuffer.getNumSamples());
                    float sample2 = grainBuffer.getSample(channel, (readPosInt + 1) % grainBuffer.getNumSamples());
                    outputSample = sample1 + readPosFrac * (sample2 - sample1);
                }
                
                // Apply formant correction if enabled
                if (formantCorrectionValue > 0.0f)
                {
                    // Simple high-shelf filter approximation for formant correction
                    // This is a very simplified approach; a real implementation would use more sophisticated techniques
                    if (channel < highFreqContent.size())
                    {
                        highFreqContent[channel] = 0.9f * highFreqContent[channel] + 0.1f * outputSample;
                        float formantFactor = 1.0f - (formantCorrectionValue * 0.5f * (1.0f - (1.0f / pitchRatio)));
                        outputSample = outputSample - (formantFactor * highFreqContent[channel]);
                    }
                }
                
                // Update read position for pitch shifting
                currentReadPos += pitchRatio;
                if (currentReadPos >= grainBuffer.getNumSamples())
                    currentReadPos -= grainBuffer.getNumSamples();
                
                // Write processed sample to output
                outputData[sample] = outputSample;
            }
            
            // Store updated read position
            readPos[channel] = currentReadPos;
        }
        
        // Update write position
        writePos = (writePos + buffer.getNumSamples()) % grainBuffer.getNumSamples();
    }
    
    // Process using mode 2 (using time-domain algorithm with improved quality)
    void processMode2(juce::AudioBuffer<float>& buffer)
    {
        // Calculate pitch ratio based on semitones
        float pitchRatio = std::pow(2.0f, semitonesValue / 12.0f);
        
        // Process each channel
        for (int channel = 0; channel < buffer.getNumChannels() && channel < numChannels; ++channel)
        {
            auto* channelData = buffer.getWritePointer(channel);
            
            // Process each sample
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                // Store input sample in delay buffer
                delayBuffer.setSample(channel, writePos, channelData[sample]);
                
                // Calculate read position for pitch shifting
                float currentReadPos = readPos[channel];
                
                // Read from delay buffer with linear interpolation
                float outputSample = 0.0f;
                int readPosInt = static_cast<int>(currentReadPos);
                float readPosFrac = currentReadPos - readPosInt;
                
                if (readPosInt < delayBuffer.getNumSamples() - 1)
                {
                    float sample1 = delayBuffer.getSample(channel, readPosInt);
                    float sample2 = delayBuffer.getSample(channel, readPosInt + 1);
                    outputSample = sample1 + readPosFrac * (sample2 - sample1);
                }
                
                // Apply crossfading if needed
                if (isCrossfading[channel])
                {
                    float fadePos = static_cast<float>(crossfadePos[channel]) / crossfadeLength;
                    // Linear crossfade
                    outputSample = outputSample * fadePos + 
                                  delayBuffer.getSample(channel, crossfadeStartPos[channel]) * (1.0f - fadePos);
                    
                    crossfadePos[channel]++;
                    if (crossfadePos[channel] >= crossfadeLength)
                    {
                        isCrossfading[channel] = false;
                    }
                }
                
                // Apply formant correction (mode 2 uses a slightly different approach)
                if (formantCorrectionValue > 0.0f && channel < highFreqContent.size())
                {
                    // Calculate formant shift factor
                    float formantShiftFactor = 1.0f - (formantCorrectionValue * 0.5f * (1.0f - (1.0f / pitchRatio)));
                    
                    // Apply a simple form of spectral envelope preservation
                    highFreqContent[channel] = 0.95f * highFreqContent[channel] + 0.05f * outputSample;
                    outputSample = outputSample - (formantShiftFactor * highFreqContent[channel] * 0.5f);
                }
                
                // Update read position
                currentReadPos += pitchRatio;
                
                // Handle buffer wrap-around and crossfading
                if (currentReadPos >= delayBuffer.getNumSamples() - crossfadeLength)
                {
                    // Start crossfade
                    crossfadeStartPos[channel] = static_cast<int>(currentReadPos);
                    crossfadePos[channel] = 0;
                    isCrossfading[channel] = true;
                    
                    // Reset read position to avoid buffer overrun
                    currentReadPos = 0.0f;
                }
                
                readPos[channel] = currentReadPos;
                
                // Apply the transposed sample to output
                channelData[sample] = outputSample;
            }
        }
        
        // Increment write position with wrap-around
        writePos = (writePos + buffer.getNumSamples()) % delayBuffer.getNumSamples();
    }

    // Parameter pointers
    std::atomic<float>* semitonesParam = nullptr;
    std::atomic<float>* modeParam = nullptr;
    std::atomic<float>* formantCorrectionParam = nullptr;
    std::atomic<float>* dryWetParam = nullptr;

    // Parameter values
    double sampleRate = 44100.0;
    int numChannels = 2;
    int semitonesValue = 0;
    int currentMode = 2; // Default to mode 2
    float formantCorrectionValue = 0.5f;
    float dryWetMixValue = 0.0f;

    // Internal state for pitch shifting
    juce::AudioBuffer<float> delayBuffer;  // Buffer for mode 2
    juce::AudioBuffer<float> grainBuffer;  // Buffer for mode 1
    int writePos = 0;
    std::vector<float> readPos;
    
    // Grain parameters for mode 1
    int grainSizeSamples = 0;
    int grainOverlapSamples = 0;
    int grainPosition = 0;
    
    // Crossfading to avoid clicks
    std::vector<int> crossfadePos;
    std::vector<int> crossfadeStartPos;
    std::vector<bool> isCrossfading;
    int crossfadeLength = 0;
    
    // Formant correction
    std::vector<float> highFreqContent;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TransposeEffect)
};

} // namespace VirtualLoopStationEffects