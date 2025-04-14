#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"

namespace VirtualLoopStationEffects
{

/**
 * @brief Warp Effect.
 * Produces a dream-like sound by subtly manipulating pitch, time, and spectral characteristics of the audio.
 * It creates an ethereal, slightly unstable, and evolving texture, often described as 'warped' or 'dreamy'.
 * The effect is designed to add a unique character to loops, transforming them into something more atmospheric and less static.
 *
 * @parameters
 * - Level: Adjusts the intensity of the warp effect. At 0, the effect is bypassed. Higher values increase 
 *   the depth and prominence of the warping, making the sound more dream-like and distorted (0.0-1.0).
 *
 * @usage
 * Used to create dreamy, ethereal textures from normal audio sources.
 */
class WarpEffect : public BaseEffect
{
public:
    WarpEffect(juce::AudioProcessorValueTreeState& apvts)
        : BaseEffect(apvts)
    {
        // Store parameter pointers - don't copy atomic values
        levelParam = processorState.getRawParameterValue("WarpLevel");
        
        // Initialize cached values with null checks
        updateLocalValues();
        
        // Register parameter listeners
        processorState.addParameterListener("WarpLevel", this);
        
        // Initialize LFOs
        pitchLFO.initialise([](float phase) { return std::sin(phase * juce::MathConstants<float>::twoPi); });
        delayLFO.initialise([](float phase) { return std::sin(phase * juce::MathConstants<float>::twoPi); });
        timeLFO.initialise([](float phase) { return std::sin(phase * juce::MathConstants<float>::twoPi); });

        // Set initial LFO frequencies
        pitchLFO.setFrequency(2.0f);
        delayLFO.setFrequency(1.5f);
        timeLFO.setFrequency(0.3f);
        
        juce::Logger::writeToLog("WarpEffect initialized");
    }
    
    ~WarpEffect() override
    {
        processorState.removeParameterListener("WarpLevel", this);
    }

    void prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn) override
    {
        sampleRate = sampleRateIn;
        numChannels = numChannelsIn;
        
        juce::Logger::writeToLog("WarpEffect::prepareToPlay - sampleRate: " + 
                               juce::String(sampleRate) + ", channels: " + 
                               juce::String(numChannels));
        
        // Initialize grain buffer
        const int grainBufferSize = static_cast<int>(sampleRate * 1.0); // 1 second buffer
        grainBuffer.setSize(numChannels, grainBufferSize);
        grainBuffer.clear();
        
        // Set up delay lines
        juce::dsp::ProcessSpec spec;
        spec.sampleRate = sampleRate;
        spec.maximumBlockSize = samplesPerBlock;
        spec.numChannels = numChannels;
        
        delayLine.prepare(spec);
        delayLine.setMaximumDelayInSamples(sampleRate * 0.1); // Max 100ms delay
        
        // Set up smoothed values
        levelSmoothing.reset(sampleRate, 0.05); // 50ms smoothing
        levelSmoothing.setTargetValue(levelValue);
        
        // Calculate grain parameters based on sample rate
        grainSizeInSamples = static_cast<int>(sampleRate * 0.03); // 30ms grains
        grainOverlapInSamples = static_cast<int>(grainSizeInSamples * 0.5f); // 50% overlap
        
        // Reset the effect state
        reset();
    }
    
    void processBlock(juce::AudioBuffer<float>& buffer) override
    {
        const int numSamples = buffer.getNumSamples();
        
        // Skip processing if level is 0
        if (levelValue < 0.01f)
            return;
        
        // Make a copy of the input for dry/wet mixing
        juce::AudioBuffer<float> dryBuffer(buffer.getNumChannels(), buffer.getNumSamples());
        dryBuffer.makeCopyOf(buffer);
        
        // Update smoothed level value
        levelSmoothing.setTargetValue(levelValue);
        float currentLevel = levelSmoothing.getNextValue();
        
        // Apply warping effects based on level intensity
        if (currentLevel > 0.01f)
        {
            applyGranularWarp(buffer, currentLevel);
            applyPitchModulation(buffer, currentLevel);
            applyModulatedDelay(buffer, currentLevel);
            applySpectralWarping(buffer, currentLevel);
        }
        
        // Apply dry/wet mix based on level
        for (int channel = 0; channel < buffer.getNumChannels() && channel < numChannels; ++channel)
        {
            float* wetData = buffer.getWritePointer(channel);
            const float* dryData = dryBuffer.getReadPointer(channel);
            
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                // Current level determines mix amount
                wetData[i] = dryData[i] * (1.0f - currentLevel) + wetData[i] * currentLevel;
            }
        }
    }
    
    void reset() override
    {
        // Reset all processing components
        grainBuffer.clear();
        grainPlayhead = 0;
        inputPlayhead = 0;
        pitchLFO.reset();
        delayLFO.reset();
        timeLFO.reset();
        delayLine.reset();
        levelSmoothing.reset(sampleRate, 0.05);
    }

    void setParameterValue(int paramIndex, float normalizedValue) override
    {
        juce::Logger::writeToLog(
            "WarpEffect::setParameterValue - Index: " +
            juce::String(paramIndex) + ", Value: " + juce::String(normalizedValue));

        try {
            if (paramIndex == 0) { // Level parameter
                levelValue = normalizedValue; // Already in 0-1 range
                juce::Logger::writeToLog("Level set to: " + juce::String(levelValue));
            } else {
                juce::Logger::writeToLog("WARNING: Unknown parameter index: " + juce::String(paramIndex));
                return;
            }

            juce::Logger::writeToLog(
                "WarpEffect::setParameterValue - END - Successfully set parameter");
        } catch (std::exception& e) {
            juce::Logger::writeToLog("ERROR in setParameterValue: " + juce::String(e.what()));
        }
    }

    float getParameterValue(int paramIndex) const override
    {
        switch (paramIndex) {
            case 0: // Level parameter
                return levelValue; // Already in 0-1 range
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
        juce::Logger::writeToLog(
            "WarpEffect::parameterChanged - ID: " + parameterID +
            ", Value: " + juce::String(newValue));

        if (parameterID == "WarpLevel")
        {
            levelValue = newValue;
        }
    }

    void updateLocalValues()
    {
        // Safely update local values from atomic parameters with null checks
        if (levelParam) levelValue = *levelParam;
    }
    
    void applyGranularWarp(juce::AudioBuffer<float>& buffer, float intensity)
    {
        int bufferLength = buffer.getNumSamples();
        
        // Calculate grain parameters influenced by level intensity
        int currentGrainSize = static_cast<int>(grainSizeInSamples * (1.0f - intensity * 0.5f)); // Smaller grains at high intensity
        if (currentGrainSize < 10) currentGrainSize = 10; // Minimum grain size
        
        float grainProbability = intensity * 0.15f; // Higher probability at high intensity
        
        for (int channel = 0; channel < buffer.getNumChannels() && channel < numChannels; ++channel)
        {
            float* channelData = buffer.getWritePointer(channel);
            
            for (int sample = 0; sample < bufferLength; ++sample)
            {
                // Store input in grain buffer
                int writeIdx = (inputPlayhead + sample) % grainBuffer.getNumSamples();
                grainBuffer.setSample(channel, writeIdx, channelData[sample]);
                
                // Randomly trigger grain manipulations based on intensity
                if (random.nextFloat() < grainProbability)
                {
                    // Determine grain window
                    int startSample = (grainPlayhead - currentGrainSize + grainBuffer.getNumSamples()) % grainBuffer.getNumSamples();
                    
                    // Apply grain manipulation (time-stretching, reversal, or stutter)
                    float manipulationType = random.nextFloat();
                    
                    if (manipulationType < 0.33f)
                    {
                        // Time-stretch grain
                        float stretchFactor = 1.0f + (random.nextFloat() * intensity);
                        
                        for (int i = 0; i < currentGrainSize; ++i)
                        {
                            float phase = static_cast<float>(i) / currentGrainSize;
                            float envelope = 0.5f - 0.5f * std::cos(2.0f * juce::MathConstants<float>::pi * phase);
                            
                            // Stretched sample position
                            float stretchedPos = i / stretchFactor;
                            int readPos = (startSample + static_cast<int>(stretchedPos)) % grainBuffer.getNumSamples();
                            
                            float grainSample = grainBuffer.getSample(channel, readPos) * envelope;
                            int writePos = (sample + i) % bufferLength;
                            
                            if (writePos < bufferLength)
                                channelData[writePos] = channelData[writePos] * 0.7f + grainSample * 0.3f;
                        }
                    }
                    else if (manipulationType < 0.66f)
                    {
                        // Reverse grain
                        for (int i = 0; i < currentGrainSize; ++i)
                        {
                            float phase = static_cast<float>(i) / currentGrainSize;
                            float envelope = 0.5f - 0.5f * std::cos(2.0f * juce::MathConstants<float>::pi * phase);
                            
                            int readPos = (startSample + currentGrainSize - i) % grainBuffer.getNumSamples();
                            float grainSample = grainBuffer.getSample(channel, readPos) * envelope;
                            int writePos = (sample + i) % bufferLength;
                            
                            if (writePos < bufferLength)
                                channelData[writePos] = channelData[writePos] * 0.7f + grainSample * 0.3f;
                        }
                    }
                    else
                    {
                        // Stutter (repeat a smaller section)
                        int stutterSize = currentGrainSize / 4;
                        int stutterStart = startSample + random.nextInt(currentGrainSize - stutterSize);
                        
                        for (int i = 0; i < currentGrainSize; ++i)
                        {
                            float phase = static_cast<float>(i) / currentGrainSize;
                            float envelope = 0.5f - 0.5f * std::cos(2.0f * juce::MathConstants<float>::pi * phase);
                            
                            // Repeat the stutter segment
                            int stutterPos = stutterStart + (i % stutterSize);
                            int readPos = stutterPos % grainBuffer.getNumSamples();
                            
                            float grainSample = grainBuffer.getSample(channel, readPos) * envelope;
                            int writePos = (sample + i) % bufferLength;
                            
                            if (writePos < bufferLength)
                                channelData[writePos] = channelData[writePos] * 0.7f + grainSample * 0.3f;
                        }
                    }
                    
                    // Advance grain playhead with some randomization
                    grainPlayhead = (grainPlayhead + currentGrainSize + random.nextInt(grainOverlapInSamples)) % grainBuffer.getNumSamples();
                }
            }
        }
        
        // Update input playhead for next block
        inputPlayhead = (inputPlayhead + bufferLength) % grainBuffer.getNumSamples();
    }
    
    void applyPitchModulation(juce::AudioBuffer<float>& buffer, float intensity)
    {
        // Update LFO rates based on intensity
        pitchLFO.setFrequency(1.0f + intensity * 2.0f);
        
        for (int channel = 0; channel < buffer.getNumChannels() && channel < numChannels; ++channel)
        {
            float* channelData = buffer.getWritePointer(channel);
            
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                // Get LFO output for this sample
                float lfoValue = pitchLFO.processSample(0.0f); // No input needed
                
                // Calculate pitch modulation amount
                float pitchMod = lfoValue * intensity * 0.03f; // Max 3% pitch shift
                
                // Apply simple pitch shift using time-domain resampling
                float timeStretch = 1.0f + pitchMod;
                float readPos = pitchReadPos[channel];
                
                // Read from the grain buffer with interpolation
                int readPosInt = static_cast<int>(readPos);
                float readPosFrac = readPos - readPosInt;
                
                if (readPosInt >= 0 && readPosInt < grainBuffer.getNumSamples() - 1)
                {
                    float sample1 = grainBuffer.getSample(channel, readPosInt);
                    float sample2 = grainBuffer.getSample(channel, readPosInt + 1);
                    
                    // Linear interpolation between adjacent samples
                    float interpolatedSample = sample1 + readPosFrac * (sample2 - sample1);
                    
                    // Mix with original sample
                    channelData[sample] = channelData[sample] * (1.0f - intensity * 0.3f) + 
                                         interpolatedSample * intensity * 0.3f;
                }
                
                // Update read position with time stretching
                pitchReadPos[channel] = (readPos + timeStretch);
                
                // Wrap around if needed
                if (pitchReadPos[channel] >= grainBuffer.getNumSamples())
                    pitchReadPos[channel] -= grainBuffer.getNumSamples();
            }
        }
    }
    
    void applyModulatedDelay(juce::AudioBuffer<float>& buffer, float intensity)
    {
        // Update LFO and delay parameters based on intensity
        delayLFO.setFrequency(0.5f + intensity * 1.5f);
        float baseDelay = 0.01f + intensity * 0.05f; // 10ms to 60ms delay
        float modDepth = intensity * 0.02f; // Up to 20ms modulation
        
        for (int channel = 0; channel < buffer.getNumChannels() && channel < numChannels; ++channel)
        {
            float* channelData = buffer.getWritePointer(channel);
            
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                // Calculate modulated delay time
                float lfoValue = delayLFO.processSample(0.0f);
                float delayTime = baseDelay + lfoValue * modDepth;
                delayLine.setDelay(delayTime * sampleRate);
                
                // Process through delay line - fix: use pushSample and popSample instead of processSample
                delayLine.pushSample(channel, channelData[sample]);
                float delayedSample = delayLine.popSample(channel);
                
                // Mix with original sample
                channelData[sample] = channelData[sample] * (1.0f - intensity * 0.4f) + 
                                     delayedSample * intensity * 0.4f;
            }
        }
    }
    
    void applySpectralWarping(juce::AudioBuffer<float>& buffer, float intensity)
    {
        // This is a simpler approximation of spectral warping using time-domain techniques
        // A full spectral implementation would use FFT/IFFT
        
        float lfoValue = timeLFO.processSample(0.0f);
        float timeWarp = lfoValue * intensity * 0.01f; // Subtle time warping
        
        for (int channel = 0; channel < buffer.getNumChannels() && channel < numChannels; ++channel)
        {
            float* channelData = buffer.getWritePointer(channel);
            juce::AudioBuffer<float> tempBuffer(1, buffer.getNumSamples());
            tempBuffer.copyFrom(0, 0, channelData, buffer.getNumSamples());
            
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                // Calculate warped read position
                float warpedPos = sample + (sample * timeWarp);
                int warpedPosInt = static_cast<int>(warpedPos);
                float warpedPosFrac = warpedPos - warpedPosInt;
                
                if (warpedPosInt >= 0 && warpedPosInt < buffer.getNumSamples() - 1)
                {
                    // Linear interpolation
                    float sample1 = tempBuffer.getSample(0, warpedPosInt);
                    float sample2 = tempBuffer.getSample(0, warpedPosInt + 1);
                    float warpedSample = sample1 + warpedPosFrac * (sample2 - sample1);
                    
                    // Apply subtle phase rotation (creates spectral shifts)
                    float phaseShift = (sample % 8) / 8.0f * juce::MathConstants<float>::pi * intensity;
                    float phasedSample = std::cos(phaseShift) * warpedSample;
                    
                    // Mix back into the output
                    channelData[sample] = channelData[sample] * (1.0f - intensity * 0.2f) + 
                                         phasedSample * intensity * 0.2f;
                }
            }
        }
    }

    // Parameter pointers
    std::atomic<float>* levelParam = nullptr;

    // Parameter values
    float levelValue = 0.5f; // 0.0-1.0 range

    // Internal state
    double sampleRate = 44100.0;
    int numChannels = 2;
    juce::Random random;
    
    // LFOs for various modulations
    juce::dsp::Oscillator<float> pitchLFO;
    juce::dsp::Oscillator<float> delayLFO;
    juce::dsp::Oscillator<float> timeLFO;
    
    // Delay line for modulated delay
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delayLine{44100};
    
    // Grain processing
    juce::AudioBuffer<float> grainBuffer;
    int grainPlayhead = 0;
    int inputPlayhead = 0;
    int grainSizeInSamples = 0;
    int grainOverlapInSamples = 0;
    
    // Pitch modulation state
    std::vector<float> pitchReadPos = std::vector<float>(2, 0.0f);
    
    // Parameter smoothing
    juce::SmoothedValue<float> levelSmoothing;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WarpEffect)
};

} // namespace VirtualLoopStationEffects
