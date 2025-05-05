#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"

namespace VirtualLoopStationEffects
{

/**
 * @brief Robot Voice Effect.
 * Creates a cyber-robot voice effect that transforms input voice to sound like a robot.
 * Inspired by the Roland RC-505, this effect provides pitch control, formant manipulation,
 * and two different algorithm modes.
 *
 * @parameters
 * - Note: The fixed pitch for the robot voice (C to B)
 * - Formant: Adjustment for vocal characteristics (-1.0 to 1.0)
 * - Mode: Algorithm selection (Mode 1: Classic, Mode 2: Modern)
 * - Dry/Wet: Mix between original and processed signal (0.0 to 1.0)
 */
class RobotEffect : public BaseEffect
{
public:
    RobotEffect(juce::AudioProcessorValueTreeState& apvts)
        : BaseEffect(apvts)
    {
        // Store parameter pointers - don't copy atomic values
        noteParam = processorState.getRawParameterValue("RobotNote");
        formantParam = processorState.getRawParameterValue("RobotFormant");
        modeParam = processorState.getRawParameterValue("RobotMode");
        dryWetParam = processorState.getRawParameterValue("RobotDryWet");
        
        // Initialize cached values with null checks
        updateLocalValues(false); // Important: pass false to avoid calling updateFilters before prepareToPlay
        
        // Register parameter listeners
        processorState.addParameterListener("RobotNote", this);
        processorState.addParameterListener("RobotFormant", this);
        processorState.addParameterListener("RobotMode", this);
        processorState.addParameterListener("RobotDryWet", this);
        
        juce::Logger::writeToLog("RobotEffect initialized");
    }
    
    ~RobotEffect() override
    {
        processorState.removeParameterListener("RobotNote", this);
        processorState.removeParameterListener("RobotFormant", this);
        processorState.removeParameterListener("RobotMode", this);
        processorState.removeParameterListener("RobotDryWet", this);
    }

    void prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn) override
    {
        sampleRate = sampleRateIn;
        numChannels = numChannelsIn;
        
        juce::Logger::writeToLog("RobotEffect::prepareToPlay - sampleRate: " + 
                               juce::String(sampleRate) + ", channels: " + 
                               juce::String(numChannels));
        
        // Create and prepare the filter that will be used for processing
        bandpassFilters.clear();
        for (int i = 0; i < numChannels; ++i)
        {
            bandpassFilters.add(new juce::IIRFilter());
            bandpassFilters[i]->reset();
        }
        
        // Initialize the formant filters
        formantFilters.clear();
        for (int i = 0; i < 3; ++i)
        {
            formantFilters.add(new juce::IIRFilter());
            formantFilters[i]->reset();
        }
        
        // Create an oscillator for pitch control
        oscillator = std::make_unique<juce::dsp::Oscillator<float>>(
            [](float x) { return std::sin(x); }  // Sine wave function
        );
        
        juce::dsp::ProcessSpec spec;
        spec.sampleRate = sampleRate;
        spec.maximumBlockSize = samplesPerBlock;
        spec.numChannels = numChannels;
        oscillator->prepare(spec);
        
        // Initialize the delay buffer for formant processing
        delayBufferSize = static_cast<int>(sampleRate * 0.05); // 50ms delay buffer
        delayBuffer.setSize(numChannels, delayBufferSize);
        delayBuffer.clear();
        delayWritePosition = 0;
        
        // Initialize the ring modulator for robot effect
        modulator = std::make_unique<juce::dsp::Oscillator<float>>(
            [](float x) { return std::sin(x); }  // Sine wave function
        );
        modulator->prepare(spec);
        
        // Now it's safe to update the filters with the current parameter values
        updateFilters();
        
        // Reset the effect
        reset();
    }
    
    void processBlock(juce::AudioBuffer<float>& buffer) override
    {
        // Make a copy of the dry signal for later mixing
        juce::AudioBuffer<float> dryBuffer(buffer.getNumChannels(), buffer.getNumSamples());
        dryBuffer.makeCopyOf(buffer);
        
        // Get the target frequency for the selected note
        float targetFrequency = getFrequencyForNote(currentNoteIndex);
        
        // Process according to the current mode
        if (currentMode == 0) // Mode 1: Classic robot voice
        {
            processMode1(buffer, targetFrequency);
        }
        else // Mode 2: Modern robot voice
        {
            processMode2(buffer, targetFrequency);
        }
        
        // Apply dry/wet mix
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            float* wetData = buffer.getWritePointer(channel);
            const float* dryData = dryBuffer.getReadPointer(channel);
            
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                wetData[sample] = dryData[sample] * (1.0f - dryWetValue) + 
                                 wetData[sample] * dryWetValue;
            }
        }
    }
    
    void reset() override
    {
        // Reset all filters
        for (auto filter : bandpassFilters)
        {
            if (filter != nullptr) {
                filter->reset();
            }
        }
        
        for (auto filter : formantFilters)
        {
            if (filter != nullptr) {
                filter->reset();
            }
        }
        
        // Reset the oscillator and modulator
        if (oscillator)
            oscillator->reset();
        
        if (modulator)
            modulator->reset();
        
        // Clear delay buffer
        delayBuffer.clear();
        delayWritePosition = 0;
    }

    void setParameterValue(int paramIndex, float normalizedValue) override
    {
        juce::Logger::writeToLog(
            "RobotEffect::setParameterValue - Index: " +
            juce::String(paramIndex) + ", Value: " + juce::String(normalizedValue));

        try {
            switch (paramIndex) {
                case 0: // Note parameter
                    currentNoteIndex = static_cast<int>(normalizedValue); // Already in 0-11 for C-B   // old: * 11.0f + 0.5f); // 0-11 for C-B
                    juce::Logger::writeToLog("Note index set to: " + juce::String(currentNoteIndex));
                    updateFilters();
                    break;
                    
                case 1: // Formant parameter
                    formantValue = juce::jmap(normalizedValue, -1.0f, 1.0f); // Map 0-1 to -1 to 1
                    juce::Logger::writeToLog("Formant value set to: " + juce::String(formantValue));
                    updateFilters();
                    break;
                    
                case 2: // Mode parameter
                    currentMode = static_cast<int>(normalizedValue + 0.5f); // 0 or 1
                    juce::Logger::writeToLog("Mode set to: " + juce::String(currentMode));
                    break;
                    
                case 3: // Dry/Wet parameter
                    dryWetValue = normalizedValue; // Already 0-1 range
                    juce::Logger::writeToLog("Dry/Wet set to: " + juce::String(dryWetValue));
                    break;
                    
                default:
                    juce::Logger::writeToLog("WARNING: Unknown parameter index: " + juce::String(paramIndex));
                    return;
            }

            juce::Logger::writeToLog(
                "RobotEffect::setParameterValue - END - Successfully set parameter");
        } catch (std::exception& e) {
            juce::Logger::writeToLog("ERROR in setParameterValue: " + juce::String(e.what()));
        }
    }

    float getParameterValue(int paramIndex) const override
    {
        switch (paramIndex) {
            case 0: // Note parameter
                return static_cast<float>(currentNoteIndex) / 11.0f; // Convert from 0-11 to 0-1
                
            case 1: // Formant parameter
                return juce::jmap(formantValue, -1.0f, 1.0f, 0.0f, 1.0f); // Convert from -1-1 to 0-1
                
            case 2: // Mode parameter
                return static_cast<float>(currentMode); // Already 0-1 (0 or 1)
                
            case 3: // Dry/Wet parameter
                return dryWetValue; // Already 0-1 range
                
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
            "RobotEffect::parameterChanged - ID: " + parameterID +
            ", Value: " + juce::String(newValue));

        if (parameterID == "RobotNote")
        {
            currentNoteIndex = static_cast<int>(newValue);
            updateFilters();
        }
        else if (parameterID == "RobotFormant")
        {
            formantValue = newValue;
            updateFilters();
        }
        else if (parameterID == "RobotMode")
        {
            currentMode = static_cast<int>(newValue);
        }
        else if (parameterID == "RobotDryWet")
        {
            dryWetValue = newValue;
        }
    }

    void updateLocalValues(bool updateFiltersFlag = true)
    {
        // Safely update local values from atomic parameters with null checks
        if (noteParam) currentNoteIndex = static_cast<int>(*noteParam);
        if (formantParam) formantValue = *formantParam;
        if (modeParam) currentMode = static_cast<int>(*modeParam);
        if (dryWetParam) dryWetValue = *dryWetParam;
        
        // Update derived values only if requested and we're ready
        if (updateFiltersFlag && sampleRate > 0.0)
        {
            updateFilters();
        }
    }
    
    void updateFilters()
    {
        if (sampleRate <= 0.0 || bandpassFilters.isEmpty() || formantFilters.isEmpty())
            return;
        
        // Get the target frequency for the selected note
        float targetFrequency = getFrequencyForNote(currentNoteIndex);
        
        // Update bandpass filters for the robot effect
        for (auto filter : bandpassFilters)
        {
            if (filter != nullptr) {
                filter->setCoefficients(juce::IIRCoefficients::makeBandPass(
                    sampleRate, targetFrequency, 1.0f));
            }
        }
        
        // Define formant frequencies based on formantValue
        // Higher formantValue = higher formants (more feminine)
        // Lower formantValue = lower formants (more masculine)
        float formantShift = juce::jmap(formantValue, -1.0f, 1.0f, 0.7f, 1.3f);
        
        // Set up formant filters for different vowel sounds
        // These are simplified formant regions for robotic speech
        float f1 = 500.0f * formantShift;  // First formant region
        float f2 = 1500.0f * formantShift; // Second formant region
        float f3 = 2500.0f * formantShift; // Third formant region
        
        if (formantFilters[0] != nullptr)
            formantFilters[0]->setCoefficients(juce::IIRCoefficients::makeBandPass(sampleRate, f1, 0.5f));
        
        if (formantFilters[1] != nullptr)
            formantFilters[1]->setCoefficients(juce::IIRCoefficients::makeBandPass(sampleRate, f2, 0.5f));
        
        if (formantFilters[2] != nullptr)
            formantFilters[2]->setCoefficients(juce::IIRCoefficients::makeBandPass(sampleRate, f3, 0.5f));
        
        // Set oscillator frequency for the selected note
        if (oscillator)
            oscillator->setFrequency(targetFrequency);
        
        // Set modulator frequency for the robot effect
        if (modulator)
            modulator->setFrequency(targetFrequency * 0.5f); // Modulate at half the note frequency
    }
    
    void processMode1(juce::AudioBuffer<float>& buffer, float targetFrequency)
    {
        // Mode 1: Classic robot voice - Ring modulation + bandpass
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            float* channelData = buffer.getWritePointer(channel);
            
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                // Apply ring modulation for the robotic quality
                float modulationValue = modulator->processSample(0.0f); // Generate carrier signal
                channelData[sample] *= modulationValue; // Multiply with the carrier
                
                // Apply bandpass filter for the fixed pitch
                if (channel < bandpassFilters.size() && bandpassFilters[channel] != nullptr)
                    channelData[sample] = bandpassFilters[channel]->processSingleSampleRaw(channelData[sample]);
            }
        }
        
        // Apply formant filtering (same for both modes)
        applyFormantFiltering(buffer);
    }
    
    void processMode2(juce::AudioBuffer<float>& buffer, float targetFrequency)
    {
        // Mode 2: Modern robot voice - Oscillator-based synthesis with formant preservation
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            float* channelData = buffer.getWritePointer(channel);
            
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                // Extract envelope of the input signal
                float inputLevel = std::abs(channelData[sample]);
                envelopeFollower = 0.9f * envelopeFollower + 0.1f * inputLevel;
                
                // Generate carrier at the target frequency
                float carrierValue = oscillator->processSample(0.0f);
                
                // Modulate the carrier with the input envelope
                channelData[sample] = carrierValue * envelopeFollower * 1.5f;
            }
        }
        
        // Apply formant filtering (same for both modes)
        applyFormantFiltering(buffer);
    }
    
    void applyFormantFiltering(juce::AudioBuffer<float>& buffer)
    {
        // Create a temporary buffer for formant processing
        juce::AudioBuffer<float> tempBuffer(buffer.getNumChannels(), buffer.getNumSamples());
        tempBuffer.clear();
        
        // Apply parallel formant filters
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            float* outputData = tempBuffer.getWritePointer(channel);
            const float* inputData = buffer.getReadPointer(channel);
            
            for (int formantIndex = 0; formantIndex < formantFilters.size(); ++formantIndex)
            {
                auto filter = formantFilters[formantIndex];
                if (filter != nullptr) {
                    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
                    {
                        // Process through each formant filter and add to output
                        outputData[sample] += filter->processSingleSampleRaw(inputData[sample]) / formantFilters.size();
                    }
                }
            }
        }
        
        // Copy the formant-processed signal back to the main buffer
        buffer.makeCopyOf(tempBuffer);
    }
    
    float getFrequencyForNote(int noteIndex) const
    {
        // Convert note index (0-11) to frequency
        // A4 = 440Hz, note 9 (A)
        const float A4 = 440.0f;
        const float semitoneRatio = std::pow(2.0f, 1.0f / 12.0f);
        
        // Calculate semitones from A4
        int semitonesFromA4 = noteIndex - 9;
        
        // Calculate frequency
        return A4 * std::pow(semitoneRatio, semitonesFromA4);
    }

    // Parameter pointers
    std::atomic<float>* noteParam = nullptr;
    std::atomic<float>* formantParam = nullptr;
    std::atomic<float>* modeParam = nullptr;
    std::atomic<float>* dryWetParam = nullptr;

    // Parameter values
    int currentNoteIndex = 0;      // 0-11 (C to B)
    float formantValue = 0.0f;     // -1.0 to 1.0
    int currentMode = 0;           // 0 or 1 (Mode 1 or Mode 2)
    float dryWetValue = 1.0f;      // 0.0 to 1.0

    // DSP components
    double sampleRate = 44100.0;
    int numChannels = 2;
    juce::OwnedArray<juce::IIRFilter> bandpassFilters;
    juce::OwnedArray<juce::IIRFilter> formantFilters;
    std::unique_ptr<juce::dsp::Oscillator<float>> oscillator;
    std::unique_ptr<juce::dsp::Oscillator<float>> modulator;
    
    // State variables
    float envelopeFollower = 0.0f;
    
    // Delay buffer for formant processing
    juce::AudioBuffer<float> delayBuffer;
    int delayBufferSize = 0;
    int delayWritePosition = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RobotEffect)
};

} // namespace VirtualLoopStationEffects
