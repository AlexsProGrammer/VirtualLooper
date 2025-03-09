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
#include <array>

//==============================================================================
enum class EffectType
{
    Reverb,
    Delay,
    PitchShift,
    Filter, 
    Distortion,
    Chorus,
    Count
};

//==============================================================================
class EffectsProcessor
{
public:
    //==============================================================================
    EffectsProcessor();
    ~EffectsProcessor();

    //==============================================================================
    void prepareToPlay(int samplesPerBlockExpected, double sampleRate);
    void process(juce::AudioBuffer<float>& buffer);
    void releaseResources();

    //==============================================================================
    void enableEffect(EffectType effect, bool enable);
    bool isEffectEnabled(EffectType effect) const;
    void setEffectParameter(EffectType effect, int paramIndex, float value);
    float getEffectParameter(EffectType effect, int paramIndex) const;

    //==============================================================================
    void saveToXml(juce::XmlElement* xml) const;
    void loadFromXml(const juce::XmlElement* xml);

private:
    //==============================================================================
    // Effect processors
    juce::Reverb reverb;
    juce::dsp::DelayLine<float> delay { 192000 }; // Max 4 seconds at 48kHz
    juce::dsp::Gain<float> delayFeedback;
    float delayTime { 0.5f }; // 500ms default
    float delayFeedbackGain { 0.3f };
    float pitchShiftSemitones { 0.0f };
    juce::AudioBuffer<float> pitchBuffer;

    // Filter and modulation effects
    juce::dsp::IIR::Filter<float> filter;
    juce::dsp::WaveShaper<float> distortion;
    std::unique_ptr<juce::dsp::Chorus<float>> chorus;

    // Effect states
    std::array<bool, static_cast<size_t>(EffectType::Count)> effectEnabled;
    double currentSampleRate { 44100.0 };
    int currentBlockSize { 512 };
    
    // Helper methods
    void updateReverbSettings();
    void updateDelaySettings();
    void updatePitchSettings();
    void updateFilterSettings();
    void updateDistortionSettings();
    void updateChorusSettings();
    void pitchShiftAudio(juce::AudioBuffer<float>& buffer);
    void setShiftSemitones(float semitones) { pitchShiftSemitones = semitones; }

    //==============================================================================
    // Audio buffer for internal processing
    juce::AudioBuffer<float> workBuffer;

    // Added member for chorus mix value
    float chorusMixValue = 0.5f;
    
    // Added member variables to store actual parameter values
    float filterCutoffValue = 0.5f;    // Normalized filter cutoff (0-1)
    float distortionDriveValue = 0.0f; // Normalized distortion drive (0-1)
    
    // Fix: Make distortionDriveAmount non-static so each instance has its own value
    float distortionDriveAmount = 2.0f;
    
    // Add a static member that can be used as a function pointer
    static float currentDriveAmount; // Global drive amount used by the static function
    static float staticDistortionFunction(float input); // Static function with no capture
    
    // Make the instance-specific version non-static
    float distortionFunction(float input, float driveAmount);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EffectsProcessor)
};