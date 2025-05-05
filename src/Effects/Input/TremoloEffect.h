#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"

namespace VirtualLoopStationEffects
{

/**
 * @brief Tremolo Effect.
 * Creates a cyclic change in volume, adding rhythmic pulsing or chopping effects to the audio signal.
 * Inspired by the Roland RC-505 Tremolo, this effect replicates its distinctive character,
 * particularly the 'abrupt' waveform shaping.
 *
 * @parameters
 * - Rate: Modulation rate in tempo-sync (measures) or Hz (0-100%).
 * - Depth: Modulation depth (0-1).
 * - Waveform: Modulation waveform shape (0-1, smooth to abrupt).
 *
 * @usage
 * Adds rhythmic volume pulsation to the audio signal. Higher waveform values create
 * more pronounced rhythmic cuts in the audio.
 */
class TremoloEffect : public BaseEffect
{
public:
    TremoloEffect(juce::AudioProcessorValueTreeState& apvts)
        : BaseEffect(apvts)
    {
        // Store parameter pointers - don't copy atomic values
        rateParam = processorState.getRawParameterValue("TremoloRate");
        depthParam = processorState.getRawParameterValue("TremoloDepth");
        waveformParam = processorState.getRawParameterValue("TremoloWaveform");
        
        // Initialize cached values with null checks
        updateLocalValues();
        
        // Register parameter listeners
        processorState.addParameterListener("TremoloRate", this);
        processorState.addParameterListener("TremoloDepth", this);
        processorState.addParameterListener("TremoloWaveform", this);
        
        juce::Logger::writeToLog("TremoloEffect initialized");
    }
    
    ~TremoloEffect() override
    {
        processorState.removeParameterListener("TremoloRate", this);
        processorState.removeParameterListener("TremoloDepth", this);
        processorState.removeParameterListener("TremoloWaveform", this);
    }

    void prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn) override
    {
        sampleRate = sampleRateIn;
        this->samplesPerBlock = samplesPerBlock;
        numChannels = numChannelsIn;
        
        juce::Logger::writeToLog("TremoloEffect::prepareToPlay - sampleRate: " + 
                             juce::String(sampleRate) + ", channels: " + 
                             juce::String(numChannels));
        
        // Initialize oscillator
        lfo.reset(new juce::dsp::Oscillator<float>());
        
        // Initialize smoothed values
        smoothedDepth.reset(sampleRate, 0.05); // 50ms smoothing
        smoothedWaveformShape.reset(sampleRate, 0.05); // 50ms smoothing
        
        // Set default values
        smoothedDepth.setTargetValue(depth);
        smoothedWaveformShape.setTargetValue(waveformShape);
        
        // Update LFO frequency based on current mode
        updateRateFromParameter();
        updateLFOFrequency();
        
        reset();
    }
    
    void processBlock(juce::AudioBuffer<float>& buffer) override
    {
        if (sampleRate <= 0.0) return;
        
        // Make a copy of the input for dry/wet mixing if needed (not used in RC-505 Tremolo)
        
        // Update smoothed values
        smoothedDepth.setTargetValue(depth);
        smoothedWaveformShape.setTargetValue(waveformShape);
        
        // Update tempo information if available (in a real app, get this from the host)
        samplesPerBeat = (sampleRate * 60.0) / tempoBPM;
        updateLFOFrequency();
        
        // Process each channel
        for (int channel = 0; channel < buffer.getNumChannels() && channel < numChannels; ++channel)
        {
            float* channelData = buffer.getWritePointer(channel);
            
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                float inputSample = channelData[sample];
                
                // Generate LFO output based on current waveform shape and phase
                float lfoOutput = generateLFOOutput();
                
                // Apply depth to determine volume modulation
                float currentDepth = smoothedDepth.getNextValue();
                float gain = 1.0f - currentDepth + currentDepth * lfoOutput;
                
                // Apply tremolo effect
                channelData[sample] = inputSample * gain;
                
                // Advance phase
                currentPhase += lfo->getFrequency() / sampleRate;
                while (currentPhase >= 1.0)
                    currentPhase -= 1.0;
            }
        }
    }
    
    void reset() override
    {
        // Reset phase and LFO
        currentPhase = 0.0;
        if (lfo != nullptr)
            lfo->reset();
        
        // Reset smoothed values
        smoothedDepth.reset(sampleRate, 0.05);
        smoothedWaveformShape.reset(sampleRate, 0.05);
    }

    void setParameterValue(int paramIndex, float normalizedValue) override
    {
        juce::Logger::writeToLog(
            "TremoloEffect::setParameterValue - Index: " +
            juce::String(paramIndex) + ", Value: " + juce::String(normalizedValue));

        switch (paramIndex)
        {
            case 0: // Rate
                if (rateValueString == "0-100")
                    ratePercentage = normalizedValue;
                else
                    rateIndex = static_cast<int>(normalizedValue * 3.999f); // Map 0-1 to 0-3 for rate modes
                
                updateRateFromParameter();
                updateLFOFrequency();
                break;
                
            case 1: // Depth
                depth = normalizedValue;
                break;
                
            case 2: // Waveform
                waveformShape = normalizedValue;
                break;
                
            default:
                juce::Logger::writeToLog("WARNING: Unknown parameter index: " + juce::String(paramIndex));
                return;
        }
    }

    float getParameterValue(int paramIndex) const override
    {
        switch (paramIndex)
        {
            case 0: // Rate
                if (rateValueString == "0-100")
                    return ratePercentage;
                else
                    return static_cast<float>(rateIndex) / 4.0f; // Convert from 0-3 to 0-1
                
            case 1: // Depth
                return depth;
                
            case 2: // Waveform
                return waveformShape;
                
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
            "TremoloEffect::parameterChanged - ID: " + parameterID +
            ", Value: " + juce::String(newValue));

        if (parameterID == "TremoloRate")
        {
            // For string parameters, we need to handle them differently
            // In a real implementation, you'd get the string value from the parameter
            rateValueString = getStringParameterValue(processorState, parameterID);
            
            if (rateValueString == "4MEAS")
            {
                rateIndex = 0;
                currentRateMode = FourMeasures;
            }
            else if (rateValueString == "2MEAS")
            {
                rateIndex = 1;
                currentRateMode = TwoMeasures;
            }
            else if (rateValueString == "1MEAS")
            {
                rateIndex = 2;
                currentRateMode = OneMeasure;
            }
            else if (rateValueString == "DOTTED_QUARTER_NOTE")
            {
                rateIndex = 3;
                currentRateMode = DottedQuarterNote;
            }
            else // "0-100" case
            {
                currentRateMode = Percentage;
                ratePercentage = newValue;
            }
            
            updateRateFromParameter();
            updateLFOFrequency();
        }
        else if (parameterID == "TremoloDepth")
        {
            depth = newValue;
        }
        else if (parameterID == "TremoloWaveform")
        {
            waveformShape = newValue;
        }
    }
    
    void updateLocalValues()
    {
        // Update parameter values from APVTS
        if (rateParam)
        {
            // For string parameters, we need special handling
            rateValueString = getStringParameterValue(processorState, "TremoloRate");
            
            if (rateValueString == "4MEAS")
                currentRateMode = FourMeasures;
            else if (rateValueString == "2MEAS")
                currentRateMode = TwoMeasures;
            else if (rateValueString == "1MEAS")
                currentRateMode = OneMeasure;
            else if (rateValueString == "DOTTED_QUARTER_NOTE")
                currentRateMode = DottedQuarterNote;
            else
                currentRateMode = Percentage;
            
            if (currentRateMode == Percentage)
                ratePercentage = *rateParam;
        }
        
        if (depthParam) depth = *depthParam;
        if (waveformParam) waveformShape = *waveformParam;
    }
    
    // Helper to get string parameter value
    juce::String getStringParameterValue(juce::AudioProcessorValueTreeState& apvts, const juce::String& paramID) const
    {
        // In a real implementation, you'd access the parameter's string value
        // This is a simplification
        auto* param = apvts.getParameter(paramID);
        if (param != nullptr)
            return param->getCurrentValueAsText();
        
        // Default values based on rate index
        if (rateIndex == 0) return "4MEAS";
        if (rateIndex == 1) return "2MEAS";
        if (rateIndex == 2) return "1MEAS";
        if (rateIndex == 3) return "DOTTED_QUARTER_NOTE";
        return "0-100";
    }
    
    void updateRateFromParameter()
    {
        if (lfo == nullptr || sampleRate <= 0.0) return;
        
        if (currentRateMode == Percentage)
        {
            // Map 0-1 percentage to frequency range
            float minFreq = 0.1f;
            float maxFreq = 20.0f;
            float frequency = minFreq + ratePercentage * (maxFreq - minFreq);
            lfo->setFrequency(frequency);
        }
        // Tempo-synced rates are handled in updateLFOFrequency
    }
    
    void updateLFOFrequency()
    {
        if (lfo == nullptr || sampleRate <= 0.0 || samplesPerBeat <= 0.0) return;
        
        switch (currentRateMode)
        {
            case FourMeasures:
                lfo->setFrequency(static_cast<float>(sampleRate / (samplesPerBeat * 16.0))); // 4 measures = 16 beats
                break;
                
            case TwoMeasures:
                lfo->setFrequency(static_cast<float>(sampleRate / (samplesPerBeat * 8.0))); // 2 measures = 8 beats
                break;
                
            case OneMeasure:
                lfo->setFrequency(static_cast<float>(sampleRate / (samplesPerBeat * 4.0))); // 1 measure = 4 beats
                break;
                
            case DottedQuarterNote:
                lfo->setFrequency(static_cast<float>(sampleRate / (samplesPerBeat * 1.5))); // Dotted quarter = 1.5 beats
                break;
                
            case Percentage:
                // Already set in updateRateFromParameter
                break;
        }
    }
    
    float generateLFOOutput()
    {
        float shape = smoothedWaveformShape.getNextValue();
        
        if (shape < 0.33f) // Sine wave
        {
            return generateSineWave();
        }
        else if (shape < 0.66f) // Triangle wave
        {
            return generateTriangleWave();
        }
        else // Square/Pulse wave
        {
            return generatePulseWave(shape);
        }
    }
    
    float generateSineWave()
    {
        return 0.5f + 0.5f * std::sin(currentPhase * juce::MathConstants<float>::twoPi);
    }
    
    float generateTriangleWave()
    {
        float phase = static_cast<float>(std::fmod(currentPhase, 1.0));
        if (phase < 0.5f)
            return juce::jmap(phase, 0.0f, 0.5f, 0.0f, 1.0f);
        else
            return juce::jmap(phase, 0.5f, 1.0f, 1.0f, 0.0f);
    }
    
    float generatePulseWave(float shape)
    {
        // Map shape 0.66-1.0 to duty cycle 0.5-0.01 (more abrupt at higher values)
        float dutyCycle = juce::jmap(shape, 0.66f, 1.0f, 0.5f, 0.01f);
        return (std::fmod(currentPhase, 1.0) < dutyCycle) ? 1.0f : 0.0f;
    }

    // Rate parameter mode enum
    enum RateMode
    {
        FourMeasures,
        TwoMeasures,
        OneMeasure,
        DottedQuarterNote,
        Percentage
    };

    // Parameter pointers
    std::atomic<float>* rateParam = nullptr;
    std::atomic<float>* depthParam = nullptr;
    std::atomic<float>* waveformParam = nullptr;

    // Parameter values
    double sampleRate = 44100.0;
    int samplesPerBlock = 512;
    int numChannels = 2;
    RateMode currentRateMode = FourMeasures;
    juce::String rateValueString = "4MEAS";
    int rateIndex = 0;
    float ratePercentage = 0.5f;
    float depth = 0.5f;
    float waveformShape = 0.5f;
    float tempoBPM = 120.0f;

    // Internal state
    std::unique_ptr<juce::dsp::Oscillator<float>> lfo;
    double currentPhase = 0.0;
    double samplesPerBeat = 44100.0 * 60.0 / 120.0; // At 120 BPM
    juce::SmoothedValue<float> smoothedDepth;
    juce::SmoothedValue<float> smoothedWaveformShape;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TremoloEffect)
};

} // namespace VirtualLoopStationEffects