#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"
#include <vector>
#include "../Extra/OLAPitchShifter.h"
#include "../Extra/PhaseVocoderPitchShifter.h"

namespace VirtualLoopStationEffects
{

/**
 * @brief Pitch Bend Effect.
 * Creates a pitch bend effect, allowing for octave-based pitch shifting with adjustable bend range.
 *
 * @parameters
 * - Pitch: Amount of pitch shift in octave steps (-3 to +4 octaves).
 * - Bend: Range of pitch bend effect (0.0 - 1.0).
 * - Mode: Operating mode (1-4) for different pitch shifting algorithms.
 * - DryWet: Dry/Wet mix (0 - 1).
 *
 * @usage
 * Use for creative pitch shifting effects from subtle modulation to extreme pitch changes.
 *
 * @algorithms
 * - Mode 1: Simple time-domain pitch shifting (RC-505 style)
 * - Mode 2: SOLA (Synchronized Overlap-Add) pitch shifting
 * - Mode 3: OLA (Overlap-Add) pitch shifting
 * - Mode 4: Phase Vocoder pitch shifting
 */
class PitchBendEffect : public BaseEffect
{
public:
    PitchBendEffect(juce::AudioProcessorValueTreeState& apvts)
        : BaseEffect(apvts)
    {
        // Store parameter pointers - don't copy atomic values
        pitchParam = processorState.getRawParameterValue("PitchBendPitch");
        bendParam = processorState.getRawParameterValue("PitchBendBend");
        modeParam = processorState.getRawParameterValue("PitchBendMode");
        dryWetParam = processorState.getRawParameterValue("PitchBendDryWet");
        
        // Initialize cached values with null checks
        updateLocalValues();
        
        // Register parameter listeners
        processorState.addParameterListener("PitchBendPitch", this);
        processorState.addParameterListener("PitchBendBend", this);
        processorState.addParameterListener("PitchBendMode", this);
        processorState.addParameterListener("PitchBendDryWet", this);
        
        // Initialize the OLA and Phase Vocoder pitch shifters
        olaPitchShifter = std::make_unique<OLAPitchShifter>();
        phaseVocoderPitchShifter = std::make_unique<PhaseVocoderPitchShifter>();
        
        juce::Logger::writeToLog("PitchBendEffect initialized");
    }
    
    ~PitchBendEffect() override = default;

    void prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn) override
    {
        sampleRate = sampleRateIn;
        numChannels = numChannelsIn;
        
        juce::Logger::writeToLog("PitchBendEffect::prepareToPlay - sampleRate: " + 
                               juce::String(sampleRate) + ", channels: " + 
                               juce::String(numChannels));
        
        // Initialize delay buffer for pitch shifting
        maxBufferSize = static_cast<int>(sampleRate * 2.0); // 2 seconds max
        circularBuffer.resize(numChannels, std::vector<float>(maxBufferSize, 0.0f));
        
        // Initialize read positions and write head
        writePos = 0;
        readPos.resize(numChannels, 0.0);
        
        // Initialize crossfade parameters for smoother sound
        crossfadeLength = static_cast<int>(sampleRate * 0.01); // 10ms crossfade
        crossfadePos.resize(numChannels, 0);
        isCrossfading.resize(numChannels, false);
        crossfadeStartPos.resize(numChannels, 0);
        
        // Prepare the advanced pitch shifters
        if (olaPitchShifter != nullptr)
            olaPitchShifter->prepareToPlay(sampleRate, samplesPerBlock, numChannels);
        
        if (phaseVocoderPitchShifter != nullptr)
            phaseVocoderPitchShifter->prepareToPlay(sampleRate, samplesPerBlock, numChannels);
        
        // Reset state
        reset();
    }
    
    void processBlock(juce::AudioBuffer<float>& buffer) override
    {
        // Create a copy of the input for dry/wet mixing
        juce::AudioBuffer<float> dryBuffer;
        dryBuffer.makeCopyOf(buffer);
        
        // Calculate actual pitch factor based on parameters
        float pitchFactor = calculatePitchFactor();
        
        // Process based on selected mode
        switch (mode) {
            case 1: processMode1(buffer, pitchFactor); break; // RC-505 style (simple)
            case 2: processMode2(buffer, pitchFactor); break; // SOLA (simplified)
            case 3: processMode3(buffer, pitchFactor); break; // OLA
            case 4: processMode4(buffer, pitchFactor); break; // Phase Vocoder
            default: processMode1(buffer, pitchFactor); break; // Default to mode 1
        }
        
        // Apply dry/wet mix if needed
        if (dryWetMix < 1.0f)
        {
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
    }
    
    void reset() override
    {
        // Clear circular buffer
        for (auto& channelBuffer : circularBuffer)
        {
            std::fill(channelBuffer.begin(), channelBuffer.end(), 0.0f);
        }
        
        // Reset positions
        writePos = 0;
        for (auto& pos : readPos)
        {
            pos = 0.0;
        }
        
        // Reset crossfade state
        for (int i = 0; i < crossfadePos.size() && i < isCrossfading.size() && i < crossfadeStartPos.size(); ++i)
        {
            crossfadePos[i] = 0;
            isCrossfading[i] = false;
            crossfadeStartPos[i] = 0;
        }
        
        // Reset pitch shifters
        if (olaPitchShifter != nullptr)
            olaPitchShifter->reset();
        
        if (phaseVocoderPitchShifter != nullptr)
            phaseVocoderPitchShifter->reset();
    }

    void setParameterValue(int paramIndex, float normalizedValue) override
    {
        juce::Logger::writeToLog(
            "PitchBendEffect::setParameterValue - Index: " +
            juce::String(paramIndex) + ", Value: " + juce::String(normalizedValue));

        try {
            if (paramIndex == 0) {
                // Pitch: -3 to +4 octaves
                pitchOctaves = static_cast<int>(normalizedValue * 7.0f) - 3;
                juce::Logger::writeToLog("Pitch set to: " + juce::String(pitchOctaves) + " octaves");
            } else if (paramIndex == 1) {
                // Bend: 0.0 to 1.0
                bendAmount = normalizedValue;
                juce::Logger::writeToLog("Bend amount set to: " + juce::String(bendAmount));
            } else if (paramIndex == 2) {
                // Mode: 1 to 4
                mode = static_cast<int>(normalizedValue * 3.0f) + 1;
                juce::Logger::writeToLog("Mode set to: " + juce::String(mode));
            } else if (paramIndex == 3) {
                // DryWet: 0.0 to 1.0
                dryWetMix = normalizedValue;
                juce::Logger::writeToLog("DryWet mix set to: " + juce::String(dryWetMix));
            } else {
                juce::Logger::writeToLog("WARNING: Unknown parameter index: " + juce::String(paramIndex));
                return;
            }

            juce::Logger::writeToLog(
                "PitchBendEffect::setParameterValue - END - Successfully set parameter");
        } catch (std::exception& e) {
            juce::Logger::writeToLog("ERROR in setParameterValue: " + juce::String(e.what()));
        }
    }

    float getParameterValue(int paramIndex) const override
    {
        switch (paramIndex)
        {
            case 0: return static_cast<float>(pitchOctaves + 3) / 7.0f; // Convert from -3 to +4 to 0-1
            case 1: return bendAmount; // Already in range 0-1
            case 2: return static_cast<float>(mode - 1) / 3.0f; // Convert from 1-4 to 0-1
            case 3: return dryWetMix; // Already in range 0-1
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
            "PitchBendEffect::parameterChanged - ID: " + parameterID +
            ", Value: " + juce::String(newValue));

        if (parameterID == "PitchBendPitch")
        {
            pitchOctaves = static_cast<int>(newValue);
        }
        else if (parameterID == "PitchBendBend")
        {
            bendAmount = newValue;
        }
        else if (parameterID == "PitchBendMode")
        {
            mode = static_cast<int>(newValue);
        }
        else if (parameterID == "PitchBendDryWet")
        {
            dryWetMix = newValue;
        }
    }
    
    void updateLocalValues()
    {
        // Safely update local cached values from atomic parameters with null checks
        if (pitchParam) pitchOctaves = static_cast<int>(*pitchParam);
        if (bendParam) bendAmount = *bendParam;
        if (modeParam) mode = static_cast<int>(*modeParam);
        if (dryWetParam) dryWetMix = *dryWetParam;
    }
    
    // Calculate pitch factor from octaves and bend amount
    float calculatePitchFactor() const
    {
        // Convert octaves to pitch factor (2^octave)
        // Scale by bend amount (0-1)
        return std::pow(2.0f, static_cast<float>(pitchOctaves) * bendAmount);
    }
    
    // Basic time-domain pitch shifting (RC-505 style)
    void processMode1(juce::AudioBuffer<float>& buffer, float pitchFactor)
    {
        juce::Logger::writeToLog("Using Mode 1: Simple time-domain pitch shifting");
        
        const int numSamples = buffer.getNumSamples();
        
        // Process each channel
        for (int channel = 0; channel < buffer.getNumChannels() && channel < numChannels; ++channel)
        {
            auto* channelData = buffer.getWritePointer(channel);
            double currentReadPos = readPos[channel];
            
            // Process each sample
            for (int sample = 0; sample < numSamples; ++sample)
            {
                // Store input sample in circular buffer
                circularBuffer[channel][writePos] = channelData[sample];
                
                // Read position with linear interpolation
                int readPosInt = static_cast<int>(currentReadPos);
                float readPosFrac = static_cast<float>(currentReadPos - readPosInt);
                
                // Wrap read position to buffer size
                int readPosWrapped = readPosInt % maxBufferSize;
                int readPosNextWrapped = (readPosWrapped + 1) % maxBufferSize;
                
                // Linear interpolation between samples
                float output = circularBuffer[channel][readPosWrapped] * (1.0f - readPosFrac) + 
                               circularBuffer[channel][readPosNextWrapped] * readPosFrac;
                
                // Apply crossfading if needed to avoid clicks on buffer wraparound
                if (isCrossfading[channel])
                {
                    float crossfadeRatio = static_cast<float>(crossfadePos[channel]) / crossfadeLength;
                    output = output * crossfadeRatio + 
                            circularBuffer[channel][crossfadeStartPos[channel]] * (1.0f - crossfadeRatio);
                    
                    // Update crossfade position
                    crossfadePos[channel]++;
                    if (crossfadePos[channel] >= crossfadeLength)
                    {
                        isCrossfading[channel] = false;
                    }
                }
                
                // Store output
                channelData[sample] = output;
                
                // Update read position based on pitch factor
                currentReadPos += pitchFactor;
                
                // Check if we need to start crossfading (near buffer end)
                if (currentReadPos >= maxBufferSize - crossfadeLength)
                {
                    // Start crossfade to buffer beginning
                    isCrossfading[channel] = true;
                    crossfadePos[channel] = 0;
                    crossfadeStartPos[channel] = readPosWrapped;
                    currentReadPos = 0;
                }
            }
            
            // Store read position for next buffer
            readPos[channel] = currentReadPos;
        }
        
        // Update write position
        writePos = (writePos + numSamples) % maxBufferSize;
    }
    
    // SOLA (Synchronized Overlap-Add) pitch shifting - simplified version
    void processMode2(juce::AudioBuffer<float>& buffer, float pitchFactor)
    {
        juce::Logger::writeToLog("Using Mode 2: Simplified SOLA");
        
        // Simplified SOLA (a modified version of Mode 1 with smarter crossfading)
        const int numSamples = buffer.getNumSamples();
        
        // Calculate SOLA parameters
        const int analysisHopSize = static_cast<int>(sampleRate * 0.01); // 10ms fixed analysis hop
        const int synthesisHopSize = static_cast<int>(analysisHopSize * pitchFactor);
        
        // Process each channel
        for (int channel = 0; channel < buffer.getNumChannels() && channel < numChannels; ++channel)
        {
            auto* channelData = buffer.getWritePointer(channel);
            double currentReadPos = readPos[channel];
            
            // Store input samples in circular buffer
            for (int sample = 0; sample < numSamples; ++sample)
            {
                circularBuffer[channel][(writePos + sample) % maxBufferSize] = channelData[sample];
            }
            
            // SOLA processing with correlation-based crossfading
            for (int sample = 0; sample < numSamples; ++sample)
            {
                // Read from buffer with linear interpolation
                int readPosInt = static_cast<int>(currentReadPos);
                float readPosFrac = static_cast<float>(currentReadPos - readPosInt);
                
                int readPosWrapped = readPosInt % maxBufferSize;
                int readPosNextWrapped = (readPosWrapped + 1) % maxBufferSize;
                
                float output = circularBuffer[channel][readPosWrapped] * (1.0f - readPosFrac) + 
                               circularBuffer[channel][readPosNextWrapped] * readPosFrac;
                
                // Apply crossfading if active
                if (isCrossfading[channel])
                {
                    float crossfadeRatio = static_cast<float>(crossfadePos[channel]) / crossfadeLength;
                    
                    // Smoothed crossfade with Hann window shape for better quality
                    float windowFactor = 0.5f * (1.0f - std::cos(juce::MathConstants<float>::pi * crossfadeRatio));
                    
                    // Cross-correlate to find the best match point (simplified)
                    int bestMatchPos = crossfadeStartPos[channel];
                    
                    output = output * windowFactor + 
                             circularBuffer[channel][bestMatchPos] * (1.0f - windowFactor);
                    
                    // Update crossfade position
                    crossfadePos[channel]++;
                    if (crossfadePos[channel] >= crossfadeLength)
                    {
                        isCrossfading[channel] = false;
                    }
                }
                
                // Store output
                channelData[sample] = output;
                
                // Update read position based on synthesis hop size
                currentReadPos += static_cast<double>(synthesisHopSize) / analysisHopSize;
                
                // Check if we need to start crossfading
                if (currentReadPos >= maxBufferSize - crossfadeLength)
                {
                    isCrossfading[channel] = true;
                    crossfadePos[channel] = 0;
                    crossfadeStartPos[channel] = readPosWrapped;
                    
                    // SOLA typically jumps back to do the overlap
                    currentReadPos = findBestCorrelation(channel, currentReadPos, synthesisHopSize);
                }
            }
            
            // Store read position for next buffer
            readPos[channel] = currentReadPos;
        }
        
        // Update write position
        writePos = (writePos + numSamples) % maxBufferSize;
    }
    
    // Find best correlation point for SOLA crossfading
    int findBestCorrelation(int channel, double currentPos, int hopSize)
    {
        // In a full implementation, this would find the best matching point
        // by cross-correlating segments of audio. For simplicity, we'll just
        // return a sensible position for now.
        return (currentPos - hopSize) < 0 ? maxBufferSize - hopSize : static_cast<int>(currentPos - hopSize);
    }
    
    // OLA (Overlap-Add) pitch shifting using our OLAPitchShifter class
    void processMode3(juce::AudioBuffer<float>& buffer, float pitchFactor)
    {
        juce::Logger::writeToLog("Using Mode 3: OLA pitch shifting");
        
        if (olaPitchShifter != nullptr)
        {
            olaPitchShifter->processBlock(buffer, pitchFactor);
        }
        else
        {
            // Fallback if OLA pitch shifter is unavailable
            juce::Logger::writeToLog("WARNING: OLA Pitch Shifter unavailable, falling back to Mode 1");
            processMode1(buffer, pitchFactor);
        }
    }
    
    // Phase Vocoder pitch shifting using our PhaseVocoderPitchShifter class
    void processMode4(juce::AudioBuffer<float>& buffer, float pitchFactor)
    {
        juce::Logger::writeToLog("Using Mode 4: Phase Vocoder pitch shifting");
        
        if (phaseVocoderPitchShifter != nullptr)
        {
            phaseVocoderPitchShifter->processBlock(buffer, pitchFactor);
        }
        else
        {
            // Fallback if Phase Vocoder pitch shifter is unavailable
            juce::Logger::writeToLog("WARNING: Phase Vocoder Pitch Shifter unavailable, falling back to Mode 1");
            processMode1(buffer, pitchFactor);
        }
    }
    
    // Linear interpolation helper
    float linearInterpolate(float sample1, float sample2, float ratio)
    {
        return sample1 * (1.0f - ratio) + sample2 * ratio;
    }

    // Parameter pointers (NOT copying atomic values)
    std::atomic<float>* pitchParam = nullptr;
    std::atomic<float>* bendParam = nullptr;
    std::atomic<float>* modeParam = nullptr;
    std::atomic<float>* dryWetParam = nullptr;

    // Local cached parameter values
    double sampleRate = 44100.0;
    int numChannels = 2;
    int pitchOctaves = 0;     // -3 to +4 octaves
    float bendAmount = 0.5f;  // 0.0 to 1.0
    int mode = 1;             // 1 to 4
    float dryWetMix = 0.0f;   // 0.0 to 1.0
    
    // Audio processing state - circular buffer for pitch shifting
    std::vector<std::vector<float>> circularBuffer;
    int writePos = 0;
    std::vector<double> readPos;
    int maxBufferSize = 0;
    
    // Crossfading to avoid clicks
    std::vector<int> crossfadePos;
    std::vector<int> crossfadeStartPos;
    std::vector<bool> isCrossfading;
    int crossfadeLength = 0;
    
    // Advanced pitch shifters
    std::unique_ptr<OLAPitchShifter> olaPitchShifter;
    std::unique_ptr<PhaseVocoderPitchShifter> phaseVocoderPitchShifter;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PitchBendEffect)
};

} // namespace VirtualLoopStationEffects