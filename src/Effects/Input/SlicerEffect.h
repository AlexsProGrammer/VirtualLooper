#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"

namespace VirtualLoopStationEffects {

/**
 * @brief Rhythmically slices the input audio signal based on a selectable pattern, creating rhythmic gating and stuttering effects.
 * Inspired by the RC-505's Pattern Slicer, this effect allows for dynamic and expressive rhythmic manipulation of sound.
 *
 * @parameters
 * - Rate: Sets the rate at which the sound will be sliced. Options include musical measures (tempo-synced if possible), standard rhythmic subdivisions, and millisecond-based timing for tempo-independent operation. '0-100 (ms)' allows for fine-grained control over the slice duration in milliseconds, where 0 is the fastest rate and 100 is the slowest (inversely proportional to slice frequency).
 * - Duty: Adjusts the duty cycle of the slice pattern, determining the length of the 'on' portion of each slice. A higher duty cycle results in longer segments of sound and shorter silences, while a lower duty cycle creates shorter sounds and longer silences. Expressed as a percentage (1-99%).
 * - Attack: Sets the attack volume of the slice pattern. Controls the fade-in time at the beginning of each 'on' slice. A higher value creates a smoother, more gradual onset of the sound within each slice, while a lower value results in a sharper, more immediate start.
 * - Pattern: Selects the slice pattern to be used for cutting the sound. Each pattern (P01-P20) represents a different rhythmic sequence of on/off states. These patterns should be pre-designed to offer a variety of rhythmic textures, from simple gates to complex syncopations.
 * - Depth: Adjusts the depth to which the slice pattern is applied. Controls the intensity of the slicing effect. At 0%, the effect is bypassed, and the original signal passes through unaffected. At 100%, the slicing effect is fully applied, completely muting the 'off' portions of the pattern. Intermediate values blend the sliced signal with the original, creating a subtler effect.
 * - Comp Threshold: Sets the threshold for the built-in compressor. When the input signal level exceeds this threshold, compression is applied to even out the dynamics of the sliced signal. A lower threshold will trigger compression more frequently, resulting in a more consistent output level.
 * - Comp Gain: Sets the makeup gain for the built-in compressor. This allows you to compensate for any reduction in volume caused by the compression. Increasing the gain will boost the overall output level, particularly useful after compression reduces the dynamic range.
 *
 * @usage
 * Creates rhythmic "cut-up" or gated effects.
 */
class SlicerEffect : public BaseEffect {
public:
    SlicerEffect(juce::AudioProcessorValueTreeState& apvts)
        : BaseEffect(apvts) {
        // Get parameter pointers from processor state
        rateParam = processorState.getRawParameterValue("SlicerRate");
        dutyParam = processorState.getRawParameterValue("SlicerDuty");
        attackParam = processorState.getRawParameterValue("SlicerAttack");
        patternParam = processorState.getRawParameterValue("SlicerPattern");
        depthParam = processorState.getRawParameterValue("SlicerDepth");
        compThresholdParam = processorState.getRawParameterValue("SlicerCompThreshold");
        compGainParam = processorState.getRawParameterValue("SlicerCompGain");

        updateLocalValues();

        // Add parameter listeners
        processorState.addParameterListener("SlicerRate", this);
        processorState.addParameterListener("SlicerDuty", this);
        processorState.addParameterListener("SlicerAttack", this);
        processorState.addParameterListener("SlicerPattern", this);
        processorState.addParameterListener("SlicerDepth", this);
        processorState.addParameterListener("SlicerCompThreshold", this);
        processorState.addParameterListener("SlicerCompGain", this);

        // Initialize patterns
        initializePatterns();

        // Initialize compressor
        compressor = std::make_unique<juce::dsp::Compressor<float>>();
    }

    ~SlicerEffect() override = default;

    void prepareToPlay(double sampleRateIn, int samplesPerBlockExpected, int numChannelsIn) override {
        this->sampleRate = sampleRateIn;
        this->numChannels = numChannelsIn;
        this->samplesPerBlock = samplesPerBlockExpected;
        
        juce::Logger::writeToLog("SlicerEffect::prepareToPlay - sampleRate: " + 
                               juce::String(sampleRate) + ", channels: " + 
                               juce::String(numChannels));
        
        currentPositionInSamples = 0;
        currentSliceIndex = 0;
        
        // Initialize compressor specs and prepare
        juce::dsp::ProcessSpec spec;
        spec.sampleRate = sampleRate;
        spec.maximumBlockSize = samplesPerBlock;
        spec.numChannels = numChannelsIn;
        compressor->prepare(spec);
        
        // Calculate attack time in samples
        updateAttackTime();
        
        reset();
    }

    void processBlock(juce::AudioBuffer<float>& buffer) override {
        const int numSamples = buffer.getNumSamples();
        const float depth = depthValue / 100.0f; // Convert percentage to 0-1 range
        
        if (depth <= 0.001f) {
            // Effect is bypassed, pass through unchanged
            return;
        }
        
        // Make a copy of the input for dry/wet mixing
        juce::AudioBuffer<float> dryBuffer(buffer.getNumChannels(), buffer.getNumSamples());
        dryBuffer.makeCopyOf(buffer);
        
        for (int channel = 0; channel < buffer.getNumChannels() && channel < numChannels; ++channel) {
            float* channelData = buffer.getWritePointer(channel);
            
            for (int sample = 0; sample < numSamples; ++sample) {
                // Calculate slice duration in samples (based on tempo or ms)
                const double sliceDurationSamples = calculateSliceDurationSamples();
                
                // Determine current pattern step
                const int patternStepIndex = currentSliceIndex % patterns[selectedPatternIndex].size();
                const bool patternOn = patterns[selectedPatternIndex][patternStepIndex];
                
                // Get the original sample value
                const float originalSample = channelData[sample];
                float processedSample = 0.0f;
                
                if (patternOn) {
                    // Calculate gate based on duty cycle
                    const double onDurationSamples = sliceDurationSamples * (dutyValue / 100.0f);
                    
                    if (currentPositionInSamples < onDurationSamples) {
                        // Apply attack envelope at beginning of slice
                        float attackGain = 1.0f;
                        if (attackTimeInSamples > 0 && currentPositionInSamples < attackTimeInSamples) {
                            attackGain = static_cast<float>(currentPositionInSamples / attackTimeInSamples);
                        }
                        
                        processedSample = originalSample * attackGain;
                    }
                } else {
                    // Pattern step is "off" - silence
                    processedSample = 0.0f;
                }
                
                // Apply depth control (dry/wet mix)
                channelData[sample] = (processedSample * depth) + (originalSample * (1.0f - depth));
                
                // Update position counters
                currentPositionInSamples += 1.0;
                if (currentPositionInSamples >= sliceDurationSamples) {
                    currentPositionInSamples = 0;
                    currentSliceIndex++;
                }
            }
        }
        
        // Apply compressor to the entire buffer if depth > 0
        if (depth > 0.001f) {
            // Update compressor parameters
            compressor->setThreshold(compThresholdValue);
            compressor->setRatio(4.0f); // Fixed ratio (typical for slicers)
            compressor->setAttack(5.0f); // Fast attack time (ms)
            compressor->setRelease(100.0f); // Medium release time (ms)
            
            // Apply makeup gain
            float makeupGain = compGainValue;
            
            // Process the audio through the compressor
            juce::dsp::AudioBlock<float> block(buffer);
            juce::dsp::ProcessContextReplacing<float> context(block);
            compressor->process(context);
            
            // Apply makeup gain after compression
            buffer.applyGain(juce::Decibels::decibelsToGain(makeupGain));
        }
    }

    void reset() override {
        currentPositionInSamples = 0;
        currentSliceIndex = 0;
        compressor->reset();
    }

    void parameterChanged(const juce::String& parameterID, float newValue) override {
        juce::Logger::writeToLog("SlicerEffect::parameterChanged - ID: " + parameterID +
                               ", Value: " + juce::String(newValue));
                               
        if (parameterID == "SlicerRate") {
            rateValue = static_cast<int>(newValue);
            // Update tempo sync flag - if value is 14 (last option), it's milliseconds mode
            isTempoSyncRate = (rateValue < 14);
        }
        else if (parameterID == "SlicerDuty") {
            dutyValue = newValue;
        }
        else if (parameterID == "SlicerAttack") {
            attackValue = newValue;
            updateAttackTime();
        }
        else if (parameterID == "SlicerPattern") {
            selectedPatternIndex = static_cast<int>(newValue);
        }
        else if (parameterID == "SlicerDepth") {
            depthValue = newValue;
        }
        else if (parameterID == "SlicerCompThreshold") {
            compThresholdValue = newValue;
        }
        else if (parameterID == "SlicerCompGain") {
            compGainValue = newValue;
        }
    }

    void setParameterValue(int paramIndex, float normalizedValue) override {
        juce::Logger::writeToLog("SlicerEffect::setParameterValue - Index: " +
                               juce::String(paramIndex) + ", Value: " + 
                               juce::String(normalizedValue));
                               
        if (paramIndex < 0 || paramIndex > 6) {
            juce::Logger::writeToLog("ERROR: Invalid paramIndex: " + juce::String(paramIndex));
            return;
        }
        
        try {
            switch (paramIndex) {
                case 0: // Rate
                    if (normalizedValue < 0.0f || normalizedValue > 1.0f) {
                        juce::Logger::writeToLog("Warning: Rate value out of range: " + juce::String(normalizedValue));
                    }
                    // Scale normalized 0-1 to rate option index 0-14
                    rateValue = static_cast<int>(normalizedValue * 14.0f + 0.5f);
                    isTempoSyncRate = (rateValue < 14); // Last option is ms mode
                    juce::Logger::writeToLog("Rate set to index: " + juce::String(rateValue));
                    break;
                    
                case 1: // Duty
                    dutyValue = normalizedValue * 98.0f + 1.0f; // Scale 0-1 to 1-99%
                    juce::Logger::writeToLog("Duty set to: " + juce::String(dutyValue) + "%");
                    break;
                    
                case 2: // Attack
                    attackValue = normalizedValue * 100.0f; // Scale 0-1 to 0-100%
                    updateAttackTime();
                    juce::Logger::writeToLog("Attack set to: " + juce::String(attackValue) + "%");
                    break;
                    
                case 3: // Pattern
                    // Scale normalized 0-1 to pattern index 0-19
                    selectedPatternIndex = static_cast<int>(normalizedValue * 19.0f + 0.5f);
                    juce::Logger::writeToLog("Pattern set to: " + juce::String(selectedPatternIndex + 1));
                    break;
                    
                case 4: // Depth
                    depthValue = normalizedValue * 100.0f; // Scale 0-1 to 0-100%
                    juce::Logger::writeToLog("Depth set to: " + juce::String(depthValue) + "%");
                    break;
                    
                case 5: // Comp Threshold
                    compThresholdValue = -30.0f + normalizedValue * 30.0f; // Scale 0-1 to -30-0 dB
                    juce::Logger::writeToLog("Comp Threshold set to: " + juce::String(compThresholdValue) + " dB");
                    break;
                    
                case 6: // Comp Gain
                    compGainValue = normalizedValue * 20.0f; // Scale 0-1 to 0-20 dB
                    juce::Logger::writeToLog("Comp Gain set to: " + juce::String(compGainValue) + " dB");
                    break;
            }
        } catch (std::exception& e) {
            juce::Logger::writeToLog("ERROR in setParameterValue: " + juce::String(e.what()));
        }
    }

    float getParameterValue(int paramIndex) const override {
        switch (paramIndex) {
            case 0: // Rate - Convert rate index back to 0-1
                return static_cast<float>(rateValue) / 14.0f;
                
            case 1: // Duty - Convert 1-99% back to 0-1
                return (dutyValue - 1.0f) / 98.0f;
                
            case 2: // Attack - Convert 0-100% back to 0-1
                return attackValue / 100.0f;
                
            case 3: // Pattern - Convert pattern index back to 0-1
                return static_cast<float>(selectedPatternIndex) / 19.0f;
                
            case 4: // Depth - Convert 0-100% back to 0-1
                return depthValue / 100.0f;
                
            case 5: // Comp Threshold - Convert -30-0 dB back to 0-1
                return (compThresholdValue + 30.0f) / 30.0f;
                
            case 6: // Comp Gain - Convert 0-20 dB back to 0-1
                return compGainValue / 20.0f;
                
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
    void updateLocalValues() {
        // Get values from APVTS parameters
        if (rateParam) {
            rateValue = static_cast<int>(*rateParam);
            isTempoSyncRate = (rateValue < 14); // Last option is ms mode
        }
        if (dutyParam) dutyValue = *dutyParam;
        if (attackParam) {
            attackValue = *attackParam;
            updateAttackTime();
        }
        if (patternParam) selectedPatternIndex = static_cast<int>(*patternParam);
        if (depthParam) depthValue = *depthParam;
        if (compThresholdParam) compThresholdValue = *compThresholdParam;
        if (compGainParam) compGainValue = *compGainParam;
    }
    
    void updateAttackTime() {
        if (sampleRate > 0) {
            // Convert attack percentage to samples (max 100ms attack time)
            attackTimeInSamples = static_cast<float>((attackValue / 100.0f) * (sampleRate * 0.1f));
        }
    }
    
    void initializePatterns() {
        // Initialize patterns - RC-505 style patterns
        patterns.resize(20);
        
        // Simple patterns
        patterns[0] = { true, false, false, false, false, false, false, false, 
                        true, false, false, false, false, false, false, false }; // P01: X---------------
        patterns[1] = { true, true, false, false, false, false, false, false, 
                        true, true, false, false, false, false, false, false }; // P02: XX--------------
        patterns[2] = { true, false, true, false, true, false, true, false, 
                        true, false, true, false, true, false, true, false }; // P03: X-X-X-X-X-X-X-X-
        patterns[3] = { true, true, true, true, false, false, false, false, 
                        true, true, true, true, false, false, false, false }; // P04: XXXX------------
        patterns[4] = { true, false, false, false, true, false, false, false, 
                        true, false, false, false, true, false, false, false }; // P05: X---X---X---X---
        patterns[5] = { true, true, false, false, true, true, false, false, 
                        true, true, false, false, true, true, false, false }; // P06: XX--XX--XX--XX--
        patterns[6] = { true, false, true, false, false, false, true, false, 
                        false, false, true, false, false, false, true, false }; // P07: X-X---X---X---X-
        patterns[7] = { true, true, true, false, true, true, true, false, 
                        true, true, true, false, true, true, true, false }; // P08: XXX-XXX-XXX-XXX-
        patterns[8] = { true, false, false, true, false, false, true, false, 
                        false, true, false, false, true, false, false, true }; // P09: X--X--X--X--X--
        patterns[9] = { true, true, false, true, true, false, true, true, 
                        false, true, true, false, true, true, false, true }; // P10: XX-XX-XX-XX-XX-
        
        // Complex patterns
        patterns[10] = { true, false, true, true, true, false, true, true, 
                         true, false, true, true, true, false, true, true }; // P11
        patterns[11] = { true, true, true, true, true, true, false, false, 
                         true, true, true, true, true, true, false, false }; // P12
        patterns[12] = { true, false, false, false, false, false, false, false, 
                         false, false, false, false, false, false, false, true }; // P13
        patterns[13] = { true, false, false, false, false, false, false, true, 
                         false, false, false, false, false, false, false, true }; // P14
        patterns[14] = { true, false, false, false, false, true, false, false, 
                         false, false, false, true, false, false, false, true }; // P15
        patterns[15] = { true, false, false, true, false, false, false, true, 
                         false, false, false, true, false, false, false, true }; // P16
        patterns[16] = { true, false, true, false, false, true, false, true, 
                         false, false, true, false, true, false, false, true }; // P17
        patterns[17] = { true, false, true, false, true, false, true, false, 
                         false, false, false, false, false, false, false, false }; // P18
        patterns[18] = { true, true, true, true, true, true, true, true, 
                         false, false, false, false, false, false, false, false }; // P19
        patterns[19] = { true, true, true, true, true, true, true, true, 
                         true, true, true, true, true, true, true, true }; // P20
    }
    
    double calculateSliceDurationSamples() {
        if (isTempoSyncRate) {
            // Calculate slice duration based on tempo-synced values
            double bpm = 120.0; // Default BPM
            
            // Get BPM (simpler method that doesn't rely on using getProcessor)
            // We'll use the BPM information that's passed to the APVTS in the processor
            
            // Use a fixed default BPM and check if we can get a cached time info from the host
            static double cachedBpm = 120.0;
            static juce::int64 lastBpmCheckTime = 0;
            
            // Only check BPM occasionally to avoid performance impact
            juce::int64 currentTime = juce::Time::currentTimeMillis();
            if (currentTime - lastBpmCheckTime > 1000) { // Check every second
                // Try to get cached or current BPM from AudioEngine (if available)
                // This is a simpler approach that avoids the need to get the processor directly
                bpm = cachedBpm;
                lastBpmCheckTime = currentTime;
            } else {
                bpm = cachedBpm;
            }
            
            const double beatsPerSecond = bpm / 60.0;
            const double samplesPerBeat = sampleRate / beatsPerSecond;
            
            // Convert rate option to beat duration multiplier
            double beatMultiplier = 1.0;
            
            switch (rateValue) {
                case 0: beatMultiplier = 16.0; break; // 4 measures (assuming 4/4)
                case 1: beatMultiplier = 8.0; break;  // 2 measures
                case 2: beatMultiplier = 4.0; break;  // 1 measure
                case 3: beatMultiplier = 2.0; break;  // 1/2 note
                case 4: beatMultiplier = 1.0; break;  // 1/4 note
                case 5: beatMultiplier = 0.5; break;  // 1/8 note
                case 6: beatMultiplier = 0.25; break; // 1/16 note
                case 7: beatMultiplier = 0.125; break; // 1/32 note
                case 8: beatMultiplier = 4.0/3.0; break; // 1/3 (triplet whole note)
                case 9: beatMultiplier = 2.0/3.0; break; // 1/6 (triplet half note)
                case 10: beatMultiplier = 1.0/3.0; break; // 1/12 (triplet quarter note)
                case 11: beatMultiplier = 1.0/6.0; break; // 1/24 (triplet eighth note)
                case 12: beatMultiplier = 1.0/12.0; break; // 1/48 (triplet sixteenth note)
                case 13: beatMultiplier = 1.0/24.0; break; // 1/96 (triplet thirty-second note)
                default: beatMultiplier = 1.0; break;
            }
            
            return samplesPerBeat * beatMultiplier;
        }
        else {
            // Non-tempo sync mode - use milliseconds directly
            // Convert normalized 0-1 range to 1-100ms
            float msValue = 1.0f + 99.0f * (static_cast<float>(rateValue) / 14.0f);
            return (msValue / 1000.0) * sampleRate;
        }
    }

    // Parameter pointers
    std::atomic<float>* rateParam = nullptr;
    std::atomic<float>* dutyParam = nullptr;
    std::atomic<float>* attackParam = nullptr;
    std::atomic<float>* patternParam = nullptr;
    std::atomic<float>* depthParam = nullptr;
    std::atomic<float>* compThresholdParam = nullptr;
    std::atomic<float>* compGainParam = nullptr;

    // State values
    double sampleRate = 44100.0;
    int numChannels = 2;
    int samplesPerBlock = 512;
    double currentPositionInSamples = 0.0;
    int currentSliceIndex = 0;
    
    // Parameter values
    int rateValue = 4; // Default to quarter note
    bool isTempoSyncRate = true; // Is using tempo-synced note values or milliseconds
    float dutyValue = 50.0f;  // Default 50% duty cycle
    float attackValue = 35.0f; // Default 35% attack
    float attackTimeInSamples = 0.0f;
    int selectedPatternIndex = 0; // Default to pattern 1
    float depthValue = 0.0f; // Default 0% depth (bypassed)
    float compThresholdValue = -30.0f; // Default -30dB threshold
    float compGainValue = 2.0f; // Default 2dB makeup gain

    // Pattern data
    std::vector<std::vector<bool>> patterns;
    
    // DSP components
    std::unique_ptr<juce::dsp::Compressor<float>> compressor;
};

} // namespace VirtualLoopStationEffects