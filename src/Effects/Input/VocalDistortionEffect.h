#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"

namespace VirtualLoopStationEffects
{

/**
 * @brief Vocal Distortion Effect with formant filtering.
 * 
 * @parameters
 * - DriveAmount: Amount of distortion applied (0.0-10.0)
 * - ToneShift: Spectral balancing (-1.0 to +1.0)
 * - FormantShift: Formant frequency shift (-1.0 to +1.0)
 * - FMAmount: Amount of frequency modulation (0.0-1.0)
 * - DryWet: Dry/Wet mix (0-1)
 * 
 * @usage
 * Use for vocal processing effects from subtle drive to extreme vocal manipulation.
 */
class VocalDistortionEffect : public BaseEffect
{
public:
    VocalDistortionEffect(juce::AudioProcessorValueTreeState& apvts)
        : BaseEffect(apvts)
    {
        // Store parameter pointers - don't copy atomic values
        driveAmountParam = processorState.getRawParameterValue("VocalDist_Drive");
        toneShiftParam = processorState.getRawParameterValue("VocalDist_Tone");
        formantShiftParam = processorState.getRawParameterValue("VocalDist_Formant");
        fmAmountParam = processorState.getRawParameterValue("VocalDist_FM");
        dryWetParam = processorState.getRawParameterValue("VocalDist_DryWet");
        
        // Initialize cached values with null checks
        updateLocalValues();
        
        // Register parameter listeners
        processorState.addParameterListener("VocalDist_Drive", this);
        processorState.addParameterListener("VocalDist_Tone", this);
        processorState.addParameterListener("VocalDist_Formant", this);
        processorState.addParameterListener("VocalDist_FM", this);
        processorState.addParameterListener("VocalDist_DryWet", this);
    }
    
    ~VocalDistortionEffect() override = default;

    void prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn) override
    {
        sampleRate = sampleRateIn;
        numChannels = numChannelsIn;
        
        // Initialize filters
        lowFilter.setCoefficients(juce::IIRCoefficients::makeLowPass(sampleRate, 1000.0f, 0.7f));
        highFilter.setCoefficients(juce::IIRCoefficients::makeHighPass(sampleRate, 500.0f, 0.7f));
        
        // Formant filters - simulate vowel sounds
        formantFilter1.setCoefficients(juce::IIRCoefficients::makePeakFilter(sampleRate, 500.0f, 5.0f, 5.0f));
        formantFilter2.setCoefficients(juce::IIRCoefficients::makePeakFilter(sampleRate, 1500.0f, 5.0f, 3.0f));
        formantFilter3.setCoefficients(juce::IIRCoefficients::makePeakFilter(sampleRate, 2500.0f, 5.0f, 1.0f));
        
        reset();
    }
    
    void processBlock(juce::AudioBuffer<float>& buffer) override
    {
        // Update cached parameter values before processing
        updateLocalValues();
        
        juce::AudioBuffer<float> dryBuffer(buffer.getNumChannels(), buffer.getNumSamples());
        dryBuffer.makeCopyOf(buffer);
        
        // Process each channel
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            float* channelData = buffer.getWritePointer(channel);
            
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                float input = channelData[sample];
                
                // Apply FM modulation to drive
                float modulatedDrive = driveAmount;
                if (fmAmount > 0.0f)
                {
                    oscillatorPhase += oscillatorFreq / sampleRate;
                    if (oscillatorPhase > 1.0f) oscillatorPhase -= 1.0f;
                    
                    float modulation = 0.5f * (1.0f + std::sin(2.0f * juce::MathConstants<float>::pi * oscillatorPhase));
                    modulatedDrive = driveAmount * (1.0f + modulation * fmAmount * 0.5f);
                }
                
                // Apply distortion
                float distorted = distortionFunction(input, modulatedDrive);
                
                // Apply tone filters
                float tonallyBalanced = distorted;
                if (toneShift > 0.0f) // Boost highs
                {
                    tonallyBalanced = highFilter.processSingleSampleRaw(distorted) * toneShift + 
                                     distorted * (1.0f - toneShift);
                }
                else if (toneShift < 0.0f) // Boost lows
                {
                    tonallyBalanced = lowFilter.processSingleSampleRaw(distorted) * -toneShift + 
                                     distorted * (1.0f + toneShift);
                }
                
                // Apply formant filtering
                float formantFiltered = tonallyBalanced;
                if (formantShift != 0.0f)
                {
                    float f1 = formantFilter1.processSingleSampleRaw(tonallyBalanced);
                    float f2 = formantFilter2.processSingleSampleRaw(tonallyBalanced);
                    float f3 = formantFilter3.processSingleSampleRaw(tonallyBalanced);
                    
                    // Mix formant filters based on formant shift
                    if (formantShift > 0.0f)
                        formantFiltered = f1 * (1.0f - formantShift) + f2 * formantShift;
                    else
                        formantFiltered = f2 * (1.0f + formantShift) + f3 * -formantShift;
                }
                
                // Final output
                channelData[sample] = formantFiltered;
            }
        }
        
        // Apply dry/wet mix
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
        // Reset filters
        lowFilter.reset();
        highFilter.reset();
        formantFilter1.reset();
        formantFilter2.reset();
        formantFilter3.reset();
        
        // Reset oscillator phase
        oscillatorPhase = 0.0f;
    }

    // Parameter IDs as string constants for backward compatibility
    struct ParameterIDs
    {
        static const juce::String DriveAmount;
        static const juce::String ToneShift;
        static const juce::String FormantShift;
        static const juce::String FMAmount;
        static const juce::String DryWet;
    };

    // Implement the parameter value methods
    void setParameterValue(int paramIndex, float normalizedValue) override
    {
        switch (paramIndex)
        {
            case 0: // Drive
                driveAmount = normalizedValue * 10.0f; // 0.0 to 10.0
                break;
                
            case 1: // Tone
                toneShift = normalizedValue * 2.0f - 1.0f; // -1.0 to +1.0
                break;
                
            case 2: // Formant
                formantShift = normalizedValue * 2.0f - 1.0f; // -1.0 to +1.0
                break;
                
            case 3: // FM
                fmAmount = normalizedValue; // 0.0 to 1.0
                break;
                
            case 4: // DryWet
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
            case 0: // Drive
                return driveAmount / 10.0f; // Convert from 0-10 to 0-1
                
            case 1: // Tone
                return (toneShift + 1.0f) / 2.0f; // Convert from -1 to +1 to 0-1
                
            case 2: // Formant
                return (formantShift + 1.0f) / 2.0f; // Convert from -1 to +1 to 0-1
                
            case 3: // FM
                return fmAmount; // Already 0.0-1.0
                
            case 4: // DryWet
                return dryWetMix; // Already 0.0-1.0
                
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
        if (parameterID == "VocalDist_Drive")
            driveAmount = newValue;
        else if (parameterID == "VocalDist_Tone")
            toneShift = newValue;
        else if (parameterID == "VocalDist_Formant")
            formantShift = newValue;
        else if (parameterID == "VocalDist_FM")
            fmAmount = newValue;
        else if (parameterID == "VocalDist_DryWet")
            dryWetMix = newValue;
    }
    
    void updateLocalValues()
    {
        // Safely update cached values with null checks
        if (driveAmountParam) driveAmount = *driveAmountParam;
        if (toneShiftParam) toneShift = *toneShiftParam;
        if (formantShiftParam) formantShift = *formantShiftParam;
        if (fmAmountParam) fmAmount = *fmAmountParam;
        if (dryWetParam) dryWetMix = *dryWetParam;
    }
    
    float distortionFunction(float input, float drive) const
    {
        // Tanh distortion with drive control
        return std::tanh(input * drive) / std::tanh(drive);
    }

    // Parameter pointers (NOT copying atomic values)
    std::atomic<float>* driveAmountParam = nullptr;
    std::atomic<float>* toneShiftParam = nullptr;
    std::atomic<float>* formantShiftParam = nullptr;
    std::atomic<float>* fmAmountParam = nullptr;
    std::atomic<float>* dryWetParam = nullptr;
    
    // Local cached parameter values
    double sampleRate = 44100.0;
    int numChannels = 2;
    float driveAmount = 2.0f;
    float toneShift = 0.0f;
    float formantShift = 0.0f;
    float fmAmount = 0.0f;
    float dryWetMix = 0.5f;
    
    // Filters for tone shaping
    juce::IIRFilter lowFilter;
    juce::IIRFilter highFilter;
    juce::IIRFilter formantFilter1;
    juce::IIRFilter formantFilter2;
    juce::IIRFilter formantFilter3;
    
    // Oscillator for frequency modulation
    float oscillatorPhase = 0.0f;
    float oscillatorFreq = 5.0f; // 5 Hz modulation
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VocalDistortionEffect)
};

} // namespace VirtualLoopStationEffects