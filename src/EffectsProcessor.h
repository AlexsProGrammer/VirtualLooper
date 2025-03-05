/*
  ==============================================================================

    EffectsProcessor.h
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Handles effects processing for input and track channels

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

// Effect types available in the loop station
enum class EffectType
{
    Reverb,
    Delay,
    PitchShift,
    Filter,
    Distortion,
    Chorus
};

//==============================================================================
/**
    EffectsProcessor handles a chain of audio effects that can be applied
    to either input or track signals.
*/
class EffectsProcessor
{
public:
    //==============================================================================
    EffectsProcessor();
    ~EffectsProcessor();

    //==============================================================================
    // Audio processing
    void prepareToPlay(int samplesPerBlockExpected, double sampleRate);
    void process(juce::AudioBuffer<float>& buffer);
    void releaseResources();

    //==============================================================================
    // Effects management
    void enableEffect(EffectType effect, bool enable);
    bool isEffectEnabled(EffectType effect) const;
    void setEffectParameter(EffectType effect, int paramIndex, float value);
    float getEffectParameter(EffectType effect, int paramIndex) const;

    //==============================================================================
    // XML serialization
    void saveToXml(juce::XmlElement* xml) const;
    void loadFromXml(const juce::XmlElement* xml);

private:
    //==============================================================================
    // Helper methods
    juce::String getEffectName(EffectType effect) const;
    EffectType getEffectTypeFromName(const juce::String& name) const;

    //==============================================================================
    // Effect processors
    
    // Reverb effect
    struct ReverbEffect
    {
        bool enabled = false;
        juce::Reverb processor;
        juce::Reverb::Parameters params;
    };
    
    // Delay effect
    struct DelayEffect
    {
        bool enabled = false;
        float delayTime = 0.5f;       // in seconds
        float feedback = 0.4f;        // 0-1
        float mix = 0.5f;             // 0-1 (dry/wet)
        
        juce::AudioBuffer<float> delayBuffer;
        int delayBufferLength = 0;
        int delayWritePosition = 0;
        double sampleRate = 44100.0;
    };
    
    // Pitch shift effect
    struct PitchShiftEffect
    {
        bool enabled = false;
        float semitones = 0.0f;       // -12 to +12 semitones
        
        // JUCE doesn't have a built-in pitch shifter, so using a simple implementation
        juce::dsp::ProcessorChain<juce::dsp::WaveShaper<float>> processor;
        double sampleRate = 44100.0;
    };
    
    // Filter effect
    struct FilterEffect
    {
        bool enabled = false;
        juce::dsp::StateVariableTPTFilter<float> filter;
        float frequency = 1000.0f;    // 20-20000 Hz
        float resonance = 0.7f;       // 0.1-8.0
        int type = 0;                 // 0=lowpass, 1=highpass, 2=bandpass
    };
    
    // Distortion effect
    struct DistortionEffect
    {
        bool enabled = false;
        float drive = 0.5f;           // 0-1
        float mix = 0.5f;             // 0-1 (dry/wet)
        
        float processSample(float sample) const
        {
            // Simple waveshaping distortion
            float processedSample = std::tanh(sample * (1.0f + 10.0f * drive));
            return sample * (1.0f - mix) + processedSample * mix;
        }
    };
    
    // Chorus effect
    struct ChorusEffect
    {
        bool enabled = false;
        juce::dsp::Chorus<float> processor;
        float rate = 1.0f;            // 0.1-10 Hz
        float depth = 0.25f;          // 0-1
        float centreDelay = 7.0f;     // 1-100 ms
        float feedback = 0.0f;        // 0-0.9
        float mix = 0.5f;             // 0-1
    };

    ReverbEffect reverb;
    DelayEffect delay;
    PitchShiftEffect pitchShifter;
    FilterEffect filter;
    DistortionEffect distortion;
    ChorusEffect chorus;
    
    // Processing context for DSP module effects
    juce::dsp::ProcessSpec processSpec;

    // For a simple resampling-based pitch shifter:
    // juce::ResamplingAudioSource resampler { nullptr, false };
    float pitchRatio = 1.0f; // 1.0 means no pitch shift
    
    // Audio processing helpers
    void applyReverb(juce::AudioBuffer<float>& buffer);
    void applyDelay(juce::AudioBuffer<float>& buffer);
    void applyPitchShift(juce::AudioBuffer<float>& buffer);
    void applyFilter(juce::AudioBuffer<float>& buffer);
    void applyDistortion(juce::AudioBuffer<float>& buffer);
    void applyChorus(juce::AudioBuffer<float>& buffer);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EffectsProcessor)
};