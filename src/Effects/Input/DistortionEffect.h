#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"

namespace VirtualLoopStationEffects
{

/**
 * @brief Distortion Effect.
 * Simulates various types of distortion effects, ranging from subtle overdrive to heavy metal and fuzz.
 *
 * @parameters
 * - Type: Distortion algorithm type (VOCAL, BOOST, OD, DS, METAL, FUZZ)
 * - Tone: Tonal character adjustment (-50 to 50)
 * - Distortion: Amount of distortion/drive (0.0 - 1.0)
 * - Direct Level: Volume of dry signal (0.0 - 1.0)
 * - Effect Level: Volume of wet signal (0.0 - 1.0)
 *
 * @usage
 * Use to add distortion and character to audio signals.
 */
class DistortionEffect : public BaseEffect
{
public:
    DistortionEffect(juce::AudioProcessorValueTreeState& apvts)
        : BaseEffect(apvts)
    {
        // Store POINTERS to parameters, not the atomic values themselves
        typeParam = processorState.getRawParameterValue("DistortionType");
        toneParam = processorState.getRawParameterValue("DistortionTone");
        distortionAmountParam = processorState.getRawParameterValue("DistortionAmount");
        directLevelParam = processorState.getRawParameterValue("DistortionDirectLevel");
        effectLevelParam = processorState.getRawParameterValue("DistortionEffectLevel");
        
        // Initialize values from parameters (with null checks)
        updateLocalValues();
        
        // Register parameter listeners
        processorState.addParameterListener("DistortionType", this);
        processorState.addParameterListener("DistortionTone", this);
        processorState.addParameterListener("DistortionAmount", this);
        processorState.addParameterListener("DistortionDirectLevel", this);
        processorState.addParameterListener("DistortionEffectLevel", this);
    }
    
    ~DistortionEffect() override
    {
        processorState.removeParameterListener("DistortionType", this);
        processorState.removeParameterListener("DistortionTone", this);
        processorState.removeParameterListener("DistortionAmount", this);
        processorState.removeParameterListener("DistortionDirectLevel", this);
        processorState.removeParameterListener("DistortionEffectLevel", this);
    }

    void prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn) override
    {
        sampleRate = sampleRateIn;
        numChannels = numChannelsIn;
        
        juce::dsp::ProcessSpec spec;
        spec.sampleRate = sampleRate;
        spec.maximumBlockSize = samplesPerBlock;
        spec.numChannels = numChannels;
        
        dryGain.prepare(spec);
        wetGain.prepare(spec);
        preGain.prepare(spec);
        
        toneFilter.reset(new juce::dsp::IIR::Filter<float>());
        toneFilter->prepare(spec);
        
        // Instead of using WaveShaper directly, we'll use our own distortion functions
        updateFilter(); // Initialize filter with current tone value
    }
    
    void processBlock(juce::AudioBuffer<float>& buffer) override
    {
        // Make a copy of the dry signal for mixing later
        juce::AudioBuffer<float> dryBuffer(buffer.getNumChannels(), buffer.getNumSamples());
        dryBuffer.makeCopyOf(buffer);
        
        // Apply drive/distortion to each sample
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            float* channelData = buffer.getWritePointer(channel);
            
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                float input = channelData[i];
                
                // Apply pre-gain
                float driveGainValue = juce::jmap(distortionAmount, 0.0f, 1.0f, 1.0f, 20.0f);
                float drivenSample = input * driveGainValue;
                
                // Apply different distortion types based on selected type
                float distortedSample = 0.0f;
                
                switch (distortionType)
                {
                    case VOCAL:
                        distortedSample = softClipShaper(drivenSample, 0.6f);
                        break;
                    case BOOST:
                        distortedSample = subtleSoftClipShaper(drivenSample);
                        break;
                    case OD:
                        distortedSample = tanhShaper(drivenSample);
                        break;
                    case DS:
                        distortedSample = hardClipShaper(drivenSample);
                        break;
                    case METAL:
                        distortedSample = metalShaper(drivenSample);
                        break;
                    case FUZZ:
                        distortedSample = fuzzShaper(drivenSample);
                        break;
                    default:
                        distortedSample = tanhShaper(drivenSample);
                        break;
                }
                
                channelData[i] = distortedSample;
            }
        }
        
        // Apply tone filter 
        juce::dsp::AudioBlock<float> block(buffer);
        toneFilter->process(juce::dsp::ProcessContextReplacing<float>(block));
        
        // Apply dry/wet mix
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            float* wetData = buffer.getWritePointer(channel);
            const float* dryData = dryBuffer.getReadPointer(channel);
            
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                // Apply direct level (dry) and effect level (wet)
                wetData[i] = dryData[i] * directLevel + wetData[i] * effectLevel;
            }
        }
    }
    
    void reset() override
    {
        dryGain.reset();
        wetGain.reset();
        preGain.reset();
        if (toneFilter != nullptr)
            toneFilter->reset();
    }

    // Parameter IDs as string constants (optional but good practice)
    struct ParameterIDs
    {
        static const juce::String Type;
        static const juce::String Tone;
        static const juce::String Amount;
        static const juce::String DirectLevel;
        static const juce::String EffectLevel;
    };

    // Implement the parameter value methods
    void setParameterValue(int paramIndex, float normalizedValue) override
    {
        switch (paramIndex)
        {
            case 0: // Type
                distortionType = static_cast<int>(normalizedValue * 5.0f); // 0-5 for the 6 types
                break;
                
            case 1: // Tone
                toneValue = static_cast<int>(normalizedValue * 100.0f - 50.0f); // -50 to 50
                updateFilter();
                break;
                
            case 2: // Distortion Amount
                distortionAmount = normalizedValue; // 0.0 to 1.0
                break;
                
            case 3: // Direct Level
                directLevel = normalizedValue; // 0.0 to 1.0
                break;
                
            case 4: // Effect Level
                effectLevel = normalizedValue; // 0.0 to 1.0
                break;
                
            default:
                return;
        }
    }
    
    float getParameterValue(int paramIndex) const override
    {
        switch (paramIndex)
        {
            case 0: // Type
                return static_cast<float>(distortionType) / 5.0f; // Convert from 0-5 to 0-1
                
            case 1: // Tone
                return (toneValue + 50.0f) / 100.0f; // Convert from -50 to 50 to 0-1
                
            case 2: // Distortion Amount
                return distortionAmount; // Already 0.0-1.0
                
            case 3: // Direct Level
                return directLevel; // Already 0.0-1.0
                
            case 4: // Effect Level
                return effectLevel; // Already 0.0-1.0
                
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
    enum DistortionTypeEnum
    {
        VOCAL = 0,
        BOOST,
        OD,
        DS,
        METAL,
        FUZZ
    };

    void parameterChanged(const juce::String& parameterID, float newValue) override
    {
        if (parameterID == "DistortionType")
        {
            distortionType = static_cast<int>(newValue);
        }
        else if (parameterID == "DistortionTone")
        {
            toneValue = static_cast<int>(newValue);
            updateFilter();
        }
        else if (parameterID == "DistortionAmount")
        {
            distortionAmount = newValue;
        }
        else if (parameterID == "DistortionDirectLevel")
        {
            directLevel = newValue;
        }
        else if (parameterID == "DistortionEffectLevel")
        {
            effectLevel = newValue;
        }
    }
    
    void updateLocalValues()
    {
        // Safely update local values from atomic parameters with null checks
        if (typeParam != nullptr) distortionType = static_cast<int>(*typeParam);
        if (toneParam != nullptr) toneValue = static_cast<int>(*toneParam);
        if (distortionAmountParam != nullptr) distortionAmount = *distortionAmountParam;
        if (directLevelParam != nullptr) directLevel = *directLevelParam;
        if (effectLevelParam != nullptr) effectLevel = *effectLevelParam;
        
        updateFilter();
    }
    
    void updateFilter()
    {
        if (toneFilter == nullptr || sampleRate <= 0.0)
            return;
            
        // Map tone from -50/+50 to actual filter values (e.g., -20dB to +20dB)
        float toneMapped = juce::jmap(static_cast<float>(toneValue), -50.0f, 50.0f, -20.0f, 20.0f);
        
        // Create a high shelf filter to adjust tone
        *toneFilter = juce::dsp::IIR::Filter<float>(
            juce::dsp::IIR::Coefficients<float>::makeHighShelf(
                sampleRate, 5000.0f, 0.7f, std::pow(10.0f, toneMapped / 20.0f)));
    }
    
    // Waveshaping functions - Directly implement these without using juce::dsp::WaveShaper
    float tanhShaper(float input) const
    {
        return std::tanh(input * 2.0f);
    }
    
    float hardClipShaper(float input) const
    {
        return std::clamp(input, -0.8f, 0.8f);
    }
    
    float softClipShaper(float input, float threshold = 0.5f) const
    {
        if (input > threshold)
            return threshold + (1.0f - threshold) * std::tanh((input - threshold) / (1.0f - threshold));
        else if (input < -threshold)
            return -softClipShaper(-input, threshold);
        return input;
    }
    
    float subtleSoftClipShaper(float input) const
    {
        return softClipShaper(input, 0.8f); // Higher threshold for more subtle effect
    }
    
    float metalShaper(float input) const
    {
        // More aggressive asymmetric distortion for metal sounds
        input *= 3.0f; // More drive
        float sign = (input > 0.0f) ? 1.0f : -1.0f;
        return sign * (1.0f - std::exp(-std::abs(input)));
    }
    
    float fuzzShaper(float input) const
    {
        // Aggressive fuzz with asymmetric response
        input *= 5.0f; // Lots of drive for fuzz
        return (std::tanh(input) + 0.1f * std::sin(input * 8.0f)) * 0.9f;
    }

    // Pointers to APVTS parameters (not copying atomics)
    std::atomic<float>* typeParam = nullptr;
    std::atomic<float>* toneParam = nullptr;
    std::atomic<float>* distortionAmountParam = nullptr;
    std::atomic<float>* directLevelParam = nullptr;
    std::atomic<float>* effectLevelParam = nullptr;

    // Local cached copies of parameter values (non-atomic)
    double sampleRate = 44100.0;
    int numChannels = 2;
    int distortionType = 2; // Default to OD
    int toneValue = 0;      // -50 to 50
    float distortionAmount = 0.5f;
    float directLevel = 0.0f;
    float effectLevel = 0.5f;
    
    // DSP objects
    juce::dsp::Gain<float> dryGain;
    juce::dsp::Gain<float> wetGain;
    juce::dsp::Gain<float> preGain;
    std::unique_ptr<juce::dsp::IIR::Filter<float>> toneFilter;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DistortionEffect)
};

} // namespace VirtualLoopStationEffects
