#pragma once

#include <JuceHeader.h>
#include <vector>
#include <cmath>
#include "../BaseEffect.h"

namespace VirtualLoopStationEffects
{

/**
 * @brief Electric Effect (Mechanical Voice)
 * Creates a 'mechanical' voice effect by adjusting the pitch in steps, mimicking the RC-505 Electric effect.
 * This effect introduces stepped pitch changes, formant manipulation for gender-like voice alteration,
 * and adjustable speed and stability for the pitch modulation. It can operate chromatically or within a 
 * specified musical key.
 *
 * @parameters
 * - Shift: Base pitch shift in semitones (-12 to +12)
 * - Formant: Formant manipulation for gender alteration (-50 to +50)
 * - Speed: Rate of pitch changes (0.0 to 10.0)
 * - Stability: Stability of pitch changes (-10.0 to +10.0)
 * - Scale: Chromatic or Key-based pitch quantization
 * - Key: Musical key when operating in key mode
 * - Dry/Wet: Blend between original and processed signal
 */
class ElectricEffect : public BaseEffect
{
public:
    ElectricEffect(juce::AudioProcessorValueTreeState& apvts)
        : BaseEffect(apvts)
    {
        // Store POINTERS to parameters (not copying atomic values)
        shiftParam = processorState.getRawParameterValue("ElectricShift");
        formantParam = processorState.getRawParameterValue("ElectricFormant");
        speedParam = processorState.getRawParameterValue("ElectricSpeed");
        stabilityParam = processorState.getRawParameterValue("ElectricStability");
        scaleParam = processorState.getRawParameterValue("ElectricScale");
        keyParam = processorState.getRawParameterValue("ElectricKey");
        dryWetParam = processorState.getRawParameterValue("ElectricDryWet");
        
        // Initialize local values from parameters (with null checks)
        updateLocalValues();
        
        // Register parameter listeners
        processorState.addParameterListener("ElectricShift", this);
        processorState.addParameterListener("ElectricFormant", this);
        processorState.addParameterListener("ElectricSpeed", this);
        processorState.addParameterListener("ElectricStability", this);
        processorState.addParameterListener("ElectricScale", this);
        processorState.addParameterListener("ElectricKey", this);
        processorState.addParameterListener("ElectricDryWet", this);
        
        juce::Logger::writeToLog("ElectricEffect initialized");
    }
    
    ~ElectricEffect() override
    {
        processorState.removeParameterListener("ElectricShift", this);
        processorState.removeParameterListener("ElectricFormant", this);
        processorState.removeParameterListener("ElectricSpeed", this);
        processorState.removeParameterListener("ElectricStability", this);
        processorState.removeParameterListener("ElectricScale", this);
        processorState.removeParameterListener("ElectricKey", this);
        processorState.removeParameterListener("ElectricDryWet", this);
    }

    void prepareToPlay(double sampleRateIn, int samplesPerBlockIn, int numChannelsIn) override
    {
        sampleRate = sampleRateIn;
        samplesPerBlock = samplesPerBlockIn;
        numChannels = numChannelsIn;
        
        juce::Logger::writeToLog("ElectricEffect::prepareToPlay - sampleRate: " + 
                               juce::String(sampleRate) + ", channels: " + 
                               juce::String(numChannels));
        
        // Initialize buffers for pitch shifting
        pitchBuffer.setSize(numChannels, samplesPerBlock * 2);  // Double size for safety
        
        // Make sure ringBuffers are initialized properly before first use
        const int bufferSize = static_cast<int>(sampleRate * 0.5); // 500ms buffer
        ringBuffers.clear();
        readPos.clear();
        
        // Ensure we allocate at least one channel (even if numChannels is invalid)
        int channelsToAllocate = juce::jmax(1, numChannels);
        
        for (int ch = 0; ch < channelsToAllocate; ++ch)
        {
            ringBuffers.push_back(std::vector<float>(bufferSize, 0.0f));
            readPos.push_back(0.0f);
        }
        
        // Reset write position
        writePos = 0;
        
        // Calculate derived values from parameters
        updateDerivedValues();
        
        // Initialize key frequencies based on current key setting
        updateKeyFrequencies();
        
        // Reset the effect state
        reset();
    }

    void processBlock(juce::AudioBuffer<float>& buffer) override
    {
        const int numSamples = buffer.getNumSamples();
        
        // Safety check - make sure our ring buffers are properly initialized
        if (ringBuffers.empty() || ringBuffers.size() != static_cast<size_t>(juce::jmax(1, buffer.getNumChannels())))
        {
            juce::Logger::writeToLog("Re-initializing ring buffers in processBlock - current size: " +
                                   juce::String(static_cast<int>(ringBuffers.size())) + 
                                   ", required: " + juce::String(buffer.getNumChannels()));
            
            // Re-initialize buffers
            const int bufferSize = static_cast<int>(sampleRate * 0.5); // 500ms buffer
            ringBuffers.clear();
            readPos.clear();
            
            // Ensure we allocate at least one channel
            int channelsToAllocate = juce::jmax(1, buffer.getNumChannels());
            
            for (int ch = 0; ch < channelsToAllocate; ++ch)
            {
                ringBuffers.push_back(std::vector<float>(bufferSize, 0.0f));
                readPos.push_back(0.0f);
            }
            
            // Reset write position
            writePos = 0;
        }
        
        // Make a copy of the input for dry/wet mixing
        juce::AudioBuffer<float> dryBuffer(buffer.getNumChannels(), buffer.getNumSamples());
        dryBuffer.makeCopyOf(buffer);
        
        // Check if we have an appropriate number of channels
        if (buffer.getNumChannels() < 1 || buffer.getNumChannels() > numChannels)
        {
            juce::Logger::writeToLog("ElectricEffect: Buffer has incorrect number of channels");
            return;
        }
        
        // Process each channel
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            float* channelData = buffer.getWritePointer(channel);
            
            for (int sample = 0; sample < numSamples; ++sample)
            {
                // Store the original (dry) sample
                float drySample = channelData[sample];
                float wetSample = drySample;
                
                // Stepped Pitch Modulation
                pitchStepCounter += 1.0;
                if (pitchStepCounter >= pitchStepIntervalSamples)
                {
                    pitchStepCounter -= pitchStepIntervalSamples;
                    
                    // Introduce stability variation
                    float currentShift = static_cast<float>(shiftValue);
                    float stabilityScaled = juce::jmap<float>(static_cast<float>(stabilityValue), -10.0f, 10.0f, -1.0f, 1.0f);
                    float stabilityDeviation = stabilityScaled * 2.0f; // Stability affects deviation range +/- 2 semitones
                    
                    // Apply random deviation based on stability
                    if (stabilityScaled < 0.0f) {
                        // Negative stability increases randomness
                        currentShift += stabilityDeviation * static_cast<float>(juce::Random::getSystemRandom().nextDouble() - 0.5);
                    }
                    
                    // Determine target pitch shift factor
                    targetPitchShiftFactor = calculatePitchShiftFactor(static_cast<int>(currentShift));
                    
                    // Apply quantization based on scale type
                    if (scaleTypeValue == 0) { // Chromatic
                        targetPitchShiftFactor = quantizePitch(targetPitchShiftFactor);
                    } else { // Key
                        targetPitchShiftFactor = quantizePitchToKey(targetPitchShiftFactor);
                    }
                }
                
                // Gradual pitch change for smoother stepping
                float speedFactor = juce::jmap(speedValue, 0.0f, 10.0f, 0.001f, 0.1f);
                currentPitchShiftFactor += (targetPitchShiftFactor - currentPitchShiftFactor) * speedFactor;
                
                // Apply pitch shifting - simple resampling approach for demonstration
                // Note: A real implementation would use a higher quality pitch shifting algorithm
                float pitchShiftedSample = applySimplePitchShift(drySample, currentPitchShiftFactor, channel);
                
                // Apply formant shifting
                float formantFactor = juce::jmap(static_cast<float>(formantValue), -50.0f, 50.0f, 0.5f, 2.0f);
                wetSample = applyFormantShift(pitchShiftedSample, formantFactor);
                
                // Write the processed sample
                channelData[sample] = wetSample;
            }
        }
        
        // Apply dry/wet mix
        const float dryWetRatio = dryWetValue;
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            float* wetData = buffer.getWritePointer(channel);
            const float* dryData = dryBuffer.getReadPointer(channel);
            
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                wetData[i] = dryData[i] * (1.0f - dryWetRatio) + wetData[i] * dryWetRatio;
            }
        }
    }

    void reset() override
    {
        // Reset all processing state variables
        pitchBuffer.clear();
        pitchStepCounter = 0.0;
        currentPitchShiftFactor = 1.0f;
        targetPitchShiftFactor = 1.0f;
        
        // Other processing state that should be reset
        for (auto& rBuffer : ringBuffers)
        {
            rBuffer.clear();
        }
        writePos = 0;
        for (auto& pos : readPos)
        {
            pos = 0.0f;
        }
    }

    void parameterChanged(const juce::String& parameterID, float newValue) override
    {
        juce::Logger::writeToLog(
            "ElectricEffect::parameterChanged - ID: " + parameterID +
            ", Value: " + juce::String(newValue));

        if (parameterID == "ElectricShift")
        {
            shiftValue = static_cast<int>(newValue);
            updateDerivedValues();
        }
        else if (parameterID == "ElectricFormant")
        {
            formantValue = static_cast<int>(newValue);
        }
        else if (parameterID == "ElectricSpeed")
        {
            speedValue = newValue;
            updateDerivedValues();
        }
        else if (parameterID == "ElectricStability")
        {
            stabilityValue = newValue;
        }
        else if (parameterID == "ElectricScale")
        {
            scaleTypeValue = static_cast<int>(newValue);
        }
        else if (parameterID == "ElectricKey")
        {
            keyValue = static_cast<int>(newValue);
            updateKeyFrequencies();
        }
        else if (parameterID == "ElectricDryWet")
        {
            dryWetValue = newValue;
        }
    }
    
    // Implement the parameter value methods
    void setParameterValue(int paramIndex, float normalizedValue) override
    {
        try 
        {
            switch (paramIndex)
            {
                case 0: // Shift
                    shiftValue = juce::jmap(normalizedValue, 0.0f, 1.0f, -12.0f, 12.0f);
                    updateDerivedValues();
                    break;
                    
                case 1: // Formant
                    formantValue = juce::jmap(normalizedValue, 0.0f, 1.0f, -50.0f, 50.0f);
                    break;
                    
                case 2: // Speed
                    speedValue = juce::jmap(normalizedValue, 0.0f, 1.0f, 0.0f, 10.0f);
                    updateDerivedValues();
                    break;
                    
                case 3: // Stability
                    stabilityValue = juce::jmap(normalizedValue, 0.0f, 1.0f, -10.0f, 10.0f);
                    break;
                    
                case 4: // Scale
                    scaleTypeValue = static_cast<int>(normalizedValue);
                    updateDerivedValues();
                    break;
                    
                case 5: // Key
                    {
                        // Add bounds checking for Key parameter
                        int newKeyValue = static_cast<int>(normalizedValue * 11.0f);
                        keyValue = juce::jlimit(0, 11, newKeyValue); // Ensure value is within valid range
                        juce::Logger::writeToLog("Setting key to index: " + juce::String(keyValue));
                        updateKeyFrequencies();
                    }
                    break;
                    
                case 6: // Dry/Wet
                    dryWetValue = normalizedValue;
                    break;
                    
                default:
                    return;
            }
        }
        catch (const std::exception& e)
        {
            // Log any exceptions that occur during parameter setting
            juce::Logger::writeToLog("ERROR in setParameterValue: " + juce::String(e.what()));
        }
    }
    
    float getParameterValue(int paramIndex) const override
    {
        switch (paramIndex)
        {
            case 0: // Shift
                return juce::jmap(static_cast<float>(shiftValue), -12.0f, 12.0f, 0.0f, 1.0f);
                
            case 1: // Formant
                return juce::jmap(static_cast<float>(formantValue), -50.0f, 50.0f, 0.0f, 1.0f);
                
            case 2: // Speed
                return juce::jmap(speedValue, 0.0f, 10.0f, 0.0f, 1.0f);
                
            case 3: // Stability
                // Fix: Add explicit input range (from -10.0f to 10.0f)
                return juce::jmap(stabilityValue, -10.0f, 10.0f, 0.0f, 1.0f);
                
            case 4: // Scale
                return static_cast<float>(scaleTypeValue);
                
            case 5: // Key
                return static_cast<float>(keyValue) / 11.0f; // Convert from 0-11 to 0-1
                
            case 6: // Dry/Wet
                return dryWetValue;
                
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
    void updateLocalValues()
    {
        // Safely update local values from atomic parameters with null checks
        if (shiftParam != nullptr)
            shiftValue = static_cast<int>(*shiftParam);
        
        if (formantParam != nullptr)
            formantValue = static_cast<int>(*formantParam);
        
        if (speedParam != nullptr)
            speedValue = *speedParam;
        
        if (stabilityParam != nullptr)
            stabilityValue = *stabilityParam;
        
        if (scaleParam != nullptr)
            scaleTypeValue = static_cast<int>(*scaleParam);
        
        if (keyParam != nullptr)
            keyValue = static_cast<int>(*keyParam);
        
        if (dryWetParam != nullptr)
            dryWetValue = *dryWetParam;
        
        // Update derived values
        updateDerivedValues();
    }
    
    void updateDerivedValues()
    {
        // Calculate the interval between pitch steps based on speed
        // Speed 0.0 - 10.0, lower = slower steps
        pitchStepIntervalSamples = sampleRate / (1.0 + speedValue * 2.0);
        
        // Initialize ring buffers with safety checks
        // FIRST check if we need to initialize (only if not already done or if channels changed)
        if (ringBuffers.empty() || ringBuffers.size() != static_cast<size_t>(numChannels))
        {
            const int bufferSize = static_cast<int>(sampleRate * 0.5); // 500ms buffer
            
            juce::Logger::writeToLog("Initializing ring buffers: " + juce::String(numChannels) + 
                                   " channels, size " + juce::String(bufferSize));
            
            ringBuffers.clear();
            readPos.clear();
            
            // Safety check to prevent invalid numChannels
            int channelsToAllocate = juce::jmax(1, numChannels);
            
            for (int ch = 0; ch < channelsToAllocate; ++ch)
            {
                ringBuffers.push_back(std::vector<float>(bufferSize, 0.0f));
                readPos.push_back(0.0f);
            }
            
            // Reset write position
            writePos = 0;
        }
    }
    
    float calculatePitchShiftFactor(int semitones)
    {
        return std::pow(2.0f, semitones / 12.0f);
    }
    
    float quantizePitch(float pitchFactor)
    {
        // Convert pitch factor to semitones
        float semitones = 12.0f * std::log2(pitchFactor);
        
        // Round to nearest semitone
        int quantizedSemitones = static_cast<int>(std::round(semitones));
        
        // Convert back to pitch factor
        return std::pow(2.0f, quantizedSemitones / 12.0f);
    }
    
    void updateKeyFrequencies()
    {
        // Define note names directly as a static array (safer than vector)
        static const char* noteNamesArray[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
        static const int majorScaleIntervals[7] = {0, 2, 4, 5, 7, 9, 11}; // Major scale intervals
        
        keyFrequencies.clear();
        
        // Bounds check for keyValue
        int safeKeyValue = juce::jlimit(0, 11, keyValue);
        if (safeKeyValue != keyValue)
        {
            juce::Logger::writeToLog("WARNING: KeyValue out of range, clamping from " + 
                                  juce::String(keyValue) + " to " + juce::String(safeKeyValue));
            keyValue = safeKeyValue;
        }
        
        try
        {
            // Calculate pitch factors for each note in the scale
            for (int i = 0; i < 7; ++i)
            {
                int interval = majorScaleIntervals[i];
                int noteIndex = (keyValue + interval) % 12; // Apply interval to selected key
                float pitchFactor = calculatePitchShiftFactor(interval); // Relative to key root
                keyFrequencies.push_back(pitchFactor);
            }
            
            // Add octaves above and below
            std::vector<float> originalFrequencies = keyFrequencies;
            for (float factor : originalFrequencies)
            {
                keyFrequencies.push_back(factor * 2.0f); // Octave above
                keyFrequencies.push_back(factor * 0.5f); // Octave below
            }
            
            // Sort for efficient lookup
            std::sort(keyFrequencies.begin(), keyFrequencies.end());
            
            // Log the generated frequencies and the key
            juce::String freqString = "Key frequencies for key ";
            if (keyValue >= 0 && keyValue < 12)
                freqString += juce::String(noteNamesArray[keyValue]);
            else
                freqString += "UNKNOWN(" + juce::String(keyValue) + ")";
                
            freqString += ": ";
            
            // Limit the number of values logged to avoid overwhelming the log
            const int maxValuesToLog = 10;
            int counter = 0;
            for (float freq : keyFrequencies)
            {
                if (counter++ < maxValuesToLog)
                    freqString += juce::String(freq) + ", ";
                else
                {
                    freqString += "... (" + juce::String(keyFrequencies.size() - maxValuesToLog) + " more)";
                    break;
                }
            }
            juce::Logger::writeToLog(freqString);
        }
        catch (const std::exception& e)
        {
            // Log any exceptions that occur during processing
            juce::Logger::writeToLog("ERROR in updateKeyFrequencies: " + juce::String(e.what()));
            
            // Ensure we have at least some values to work with
            if (keyFrequencies.empty())
            {
                keyFrequencies = {0.5f, 1.0f, 2.0f}; // Default to octave below, unity, octave above
                juce::Logger::writeToLog("Using fallback key frequencies due to error");
            }
        }
    }
    
    float quantizePitchToKey(float pitchFactor)
    {
        if (keyFrequencies.empty())
            return pitchFactor;
            
        // Find closest pitch in key
        float minDiff = std::numeric_limits<float>::max();
        float closestPitch = pitchFactor;
        
        for (float keyPitch : keyFrequencies)
        {
            float diff = std::abs(pitchFactor - keyPitch);
            if (diff < minDiff)
            {
                minDiff = diff;
                closestPitch = keyPitch;
            }
        }
        
        return closestPitch;
    }
    
    float applySimplePitchShift(float input, float pitchFactor, int channel)
    {
        // Safety checks to prevent crashes
        if (ringBuffers.empty() || channel < 0 || static_cast<size_t>(channel) >= ringBuffers.size())
        {
            juce::Logger::writeToLog("ERROR: Invalid channel in applySimplePitchShift: " + 
                                   juce::String(channel) + ", buffers size: " + 
                                   juce::String(static_cast<int>(ringBuffers.size())));
            return input; // Return unprocessed input if we can't safely process
        }
        
        try 
        {
            auto& buffer = ringBuffers[channel];
            if (buffer.empty())
            {
                juce::Logger::writeToLog("ERROR: Empty ring buffer in applySimplePitchShift");
                return input;
            }
            
            // Very simple ring buffer approach for pitch shifting
            // Store input sample in buffer
            buffer[writePos] = input;
            
            // Safety check for readPos array
            if (channel >= static_cast<int>(readPos.size()))
            {
                juce::Logger::writeToLog("ERROR: readPos array too small in applySimplePitchShift");
                return input;
            }
            
            // Calculate read position
            float readPosition = readPos[channel];
            
            // Calculate fractional read position
            int readIndex = static_cast<int>(readPosition);
            float fraction = readPosition - readIndex;
            
            // Get two adjacent samples for interpolation with bounds checking
            int bufferSize = static_cast<int>(buffer.size());
            int readIndex1 = readIndex % bufferSize;
            int readIndex2 = (readIndex + 1) % bufferSize;
            
            // Linear interpolation between adjacent samples
            float sample1 = buffer[readIndex1];
            float sample2 = buffer[readIndex2];
            float output = sample1 + fraction * (sample2 - sample1);
            
            // Update read position for next sample with pitch factor
            readPos[channel] = readPosition + pitchFactor;
            
            // Wrap read position if necessary
            while (readPos[channel] >= bufferSize)
                readPos[channel] -= bufferSize;
                
            // Update write position - same for all channels
            if (channel == 0)
            {
                writePos = (writePos + 1) % bufferSize;
            }
            
            return output;
        }
        catch (const std::exception& e)
        {
            // Log any exceptions and return the input unprocessed
            juce::Logger::writeToLog("ERROR in applySimplePitchShift: " + juce::String(e.what()));
            return input;
        }
    }
    
    float applyFormantShift(float input, float formantFactor)
    {
        // Simple approach using one-pole filters - not true formant shifting
        // A real implementation would separate source/filter or use phase vocoder
        
        // Store input in formant buffer
        formantBuffer.push_back(input);
        if (formantBuffer.size() > formantBufferSize)
            formantBuffer.pop_front();
            
        // Apply simple filtering based on formant factor
        float output = 0.0f;
        float weightSum = 0.0f;
        
        for (size_t i = 0; i < formantBuffer.size(); ++i)
        {
            float age = static_cast<float>(i) / formantBufferSize;
            float weight = std::exp(-age * formantFactor * 5.0f);
            
            output += formantBuffer[formantBuffer.size() - 1 - i] * weight;
            weightSum += weight;
        }
        
        if (weightSum > 0.0f)
            output /= weightSum;
            
        return output;
    }

    // Parameter pointers - APVTS parameter access
    std::atomic<float>* shiftParam = nullptr;
    std::atomic<float>* formantParam = nullptr;
    std::atomic<float>* speedParam = nullptr;
    std::atomic<float>* stabilityParam = nullptr;
    std::atomic<float>* scaleParam = nullptr;
    std::atomic<float>* keyParam = nullptr;
    std::atomic<float>* dryWetParam = nullptr;

    // Parameter values (non-atomic local copies)
    int shiftValue = 0;             // -12 to +12 semitones
    int formantValue = 0;           // -50 to +50
    float speedValue = 5.0f;        // 0.0 to 10.0
    float stabilityValue = 0.0f;    // -10.0 to +10.0
    int scaleTypeValue = 0;         // 0 = Chromatic, 1 = Key
    int keyValue = 0;               // 0-11 (C through B)
    float dryWetValue = 1.0f;       // 0.0 to 1.0

    // DSP state variables
    double sampleRate = 44100.0;
    int samplesPerBlock = 512;
    int numChannels = 2;
    double pitchStepIntervalSamples = 5000.0; // Samples between pitch changes
    double pitchStepCounter = 0.0;
    float currentPitchShiftFactor = 1.0f;
    float targetPitchShiftFactor = 1.0f;
    
    // Buffers for processing
    juce::AudioBuffer<float> pitchBuffer;
    std::vector<std::vector<float>> ringBuffers;
    std::vector<float> readPos;
    int writePos = 0;
    
    // Formant shifting
    std::deque<float> formantBuffer;
    const int formantBufferSize = 1024;
    
    // Key-based quantization
    std::vector<float> keyFrequencies;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ElectricEffect)
};

} // namespace VirtualLoopStationEffects
