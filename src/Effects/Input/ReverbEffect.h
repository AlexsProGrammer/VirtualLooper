#pragma once

#include <JuceHeader.h>
#include <cmath>
#include "../BaseEffect.h"

namespace VirtualLoopStationEffects {

/**
 * @brief Reverb Effect.
 * Uses JUCE's built-in Reverb class to simulate room acoustics.
 *
 * @parameters
 * - RoomSize: Room size (0 - 1).
 * - DecayTime: Reverb decay time in seconds (0.1s - 5s).
 * - Damping: High-frequency damping (0 - 1).
 * - PreDelay: Pre-delay in milliseconds (0ms - 100ms).
 * - DryWet: Dry/Wet mix (0 - 1).
 */
class ReverbEffect : public BaseEffect {
public:
    ReverbEffect(juce::AudioProcessorValueTreeState& apvts)
        : BaseEffect(apvts) {
        roomSizeParam = processorState.getRawParameterValue("ReverbRoomSize");
        decayTimeParam = processorState.getRawParameterValue("ReverbDecayTime");
        dampingParam = processorState.getRawParameterValue("ReverbDamping");
        preDelayParam = processorState.getRawParameterValue("ReverbPreDelay");
        dryWetParam = processorState.getRawParameterValue("ReverbDryWet");

        updateLocalValues();

        processorState.addParameterListener("ReverbRoomSize", this);
        processorState.addParameterListener("ReverbDecayTime", this);
        processorState.addParameterListener("ReverbDamping", this);
        processorState.addParameterListener("ReverbPreDelay", this);
        processorState.addParameterListener("ReverbDryWet", this);
    }
    
    ~ReverbEffect() override = default;

    void prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn) override {
        sampleRate = sampleRateIn;
        numChannels = numChannelsIn;
        
        juce::Logger::writeToLog("ReverbEffect::prepareToPlay - sampleRate: " + 
                                juce::String(sampleRate) + ", channels: " + 
                                juce::String(numChannels));
        
        // Set up reverb processor
        reverbProcessor.reset();
        reverbProcessor.prepare({sampleRate, static_cast<juce::uint32>(samplesPerBlock), 
                               static_cast<juce::uint32>(numChannels)});
        
        // Set up pre-delay line
        int maxPreDelaySamples = static_cast<int>(0.1 * sampleRate); // 100ms max
        preDelayLine.reset(new juce::dsp::DelayLine<float>(maxPreDelaySamples));
        preDelayLine->prepare({sampleRate, static_cast<juce::uint32>(samplesPerBlock), 
                             static_cast<juce::uint32>(numChannels)});
        
        // For accurate reverb processing, we use dry/wet mixing separately
        reverbProcessor.setParameters({
            roomSizeValue,   // Room size (0-1)
            dampingValue,    // Damping (0-1)
            1.0f,            // Wet level (full - we'll mix later)
            0.0f,            // Dry level (none - we'll mix later)
            decayTimeValue   // Width (set to decay time)
        });
        
        reset();
    }

    void processBlock(juce::AudioBuffer<float>& buffer) override {
        // Make a copy of the input for dry/wet mixing
        juce::AudioBuffer<float> dryBuffer(buffer.getNumChannels(), buffer.getNumSamples());
        dryBuffer.makeCopyOf(buffer);
        
        // Calculate pre-delay in samples
        float preDelaySamples = preDelayValue * sampleRate / 1000.0f;
        preDelayLine->setDelay(preDelaySamples);
        
        // Apply pre-delay to buffer (if needed)
        if (preDelayValue > 0.1f) { // Only process pre-delay if it's significant
            juce::AudioBuffer<float> delayedBuffer(buffer.getNumChannels(), buffer.getNumSamples());
            delayedBuffer.clear();
            
            for (int channel = 0; channel < buffer.getNumChannels(); ++channel) {
                float* channelData = buffer.getWritePointer(channel);
                float* delayedData = delayedBuffer.getWritePointer(channel);
                
                for (int sample = 0; sample < buffer.getNumSamples(); ++sample) {
                    // Push current sample into delay line
                    preDelayLine->pushSample(channel, channelData[sample]);
                    
                    // Get delayed sample
                    delayedData[sample] = preDelayLine->popSample(channel);
                }
            }
            
            // Copy delayed signal back to main buffer
            buffer.makeCopyOf(delayedBuffer);
        }
        
        // Update reverb parameters
        reverbProcessor.setParameters({
            roomSizeValue,   // Room size
            dampingValue,    // Damping
            1.0f,            // Wet level (full)
            0.0f,            // Dry level (none - we'll mix later)
            decayTimeValue   // Width (set to decay time)
        });
        
        // Process reverb
        juce::dsp::AudioBlock<float> block(buffer);
        juce::dsp::ProcessContextReplacing<float> context(block);
        reverbProcessor.process(context);
        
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
        if (++debugCounter >= 200) {
            debugCounter = 0;
            float maxLevel = 0.0f;
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch) {
                maxLevel = std::max(maxLevel, buffer.getMagnitude(ch, 0, buffer.getNumSamples()));
            }
            juce::Logger::writeToLog("Reverb output level: " + juce::String(maxLevel));
        }
    }

    void reset() override {
        // Reset the reverb processor
        reverbProcessor.reset();
        
        // Reset the pre-delay line if it exists
        if (preDelayLine != nullptr) {
            preDelayLine->reset();
        }
    }
    
    void setParameterValue(int paramIndex, float normalizedValue) override {
        juce::Logger::writeToLog(
            "ReverbEffect::setParameterValue - Index: " +
            juce::String(paramIndex) + ", Value: " + juce::String(normalizedValue));

        try {
            if (paramIndex == 0) {
                // RoomSize: normalized 0-1
                roomSizeValue = normalizedValue;
                juce::Logger::writeToLog("RoomSize set to: " + juce::String(roomSizeValue));
            } else if (paramIndex == 1) {
                // DecayTime: normalized 0-1 to float 0.1-5.0
                decayTimeValue = normalizedValue * 4.9f + 0.1f;
                juce::Logger::writeToLog("DecayTime set to: " + juce::String(decayTimeValue) + "s");
            } else if (paramIndex == 2) {
                // Damping: normalized 0-1
                dampingValue = normalizedValue;
                juce::Logger::writeToLog("Damping set to: " + juce::String(dampingValue));
            } else if (paramIndex == 3) {
                // PreDelay: normalized 0-1 to float 0-100
                preDelayValue = normalizedValue * 100.0f;
                juce::Logger::writeToLog("PreDelay set to: " + juce::String(preDelayValue) + "ms");
            } else if (paramIndex == 4) {
                // DryWet: normalized 0-1
                dryWetMix = normalizedValue;
                juce::Logger::writeToLog("DryWet mix set to: " + juce::String(dryWetMix));
            } else {
                juce::Logger::writeToLog("WARNING: Unknown parameter index: " + juce::String(paramIndex));
                return;
            }

            juce::Logger::writeToLog(
                "ReverbEffect::setParameterValue - END - Successfully set parameter");
        } catch (std::exception& e) {
            juce::Logger::writeToLog("ERROR in setParameterValue: " + juce::String(e.what()));
        }
    }

    float getParameterValue(int paramIndex) const override {
        switch (paramIndex) {
            case 0: return roomSizeValue;                                    // Already in range 0-1
            case 1: return (decayTimeValue - 0.1f) / 4.9f;                   // Convert from 0.1-5.0 to 0-1
            case 2: return dampingValue;                                     // Already in range 0-1
            case 3: return preDelayValue / 100.0f;                           // Convert from 0-100 to 0-1
            case 4: return dryWetMix;                                        // Already in range 0-1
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
    void parameterChanged(const juce::String& parameterID, float newValue) override {
        juce::Logger::writeToLog(
            "ReverbEffect::parameterChanged - ID: " + parameterID +
            ", Value: " + juce::String(newValue));

        if (parameterID == "ReverbRoomSize") {
            roomSizeValue = newValue;
        } else if (parameterID == "ReverbDecayTime") {
            decayTimeValue = newValue;
        } else if (parameterID == "ReverbDamping") {
            dampingValue = newValue;
        } else if (parameterID == "ReverbPreDelay") {
            preDelayValue = newValue;
        } else if (parameterID == "ReverbDryWet") {
            dryWetMix = newValue;
        }
    }

    void updateLocalValues() {
        // Update parameter values from APVTS
        if (roomSizeParam) roomSizeValue = *roomSizeParam;
        if (decayTimeParam) decayTimeValue = *decayTimeParam;
        if (dampingParam) dampingValue = *dampingParam;
        if (preDelayParam) preDelayValue = *preDelayParam;
        if (dryWetParam) dryWetMix = *dryWetParam;
    }

    // DSP components
    juce::dsp::Reverb reverbProcessor;
    std::unique_ptr<juce::dsp::DelayLine<float>> preDelayLine;

    // Parameter pointers
    std::atomic<float>* roomSizeParam = nullptr;
    std::atomic<float>* decayTimeParam = nullptr;
    std::atomic<float>* dampingParam = nullptr;
    std::atomic<float>* preDelayParam = nullptr;
    std::atomic<float>* dryWetParam = nullptr;

    // Parameter values
    double sampleRate = 44100.0;
    int numChannels = 2;
    float roomSizeValue = 0.5f;      // 0.0-1.0
    float decayTimeValue = 1.5f;     // 0.1-5.0 seconds
    float dampingValue = 0.5f;       // 0.0-1.0
    float preDelayValue = 20.0f;     // 0.0-100.0 ms
    float dryWetMix = 0.0f;          // 0.0-1.0

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ReverbEffect)
};

} // namespace VirtualLoopStationEffects