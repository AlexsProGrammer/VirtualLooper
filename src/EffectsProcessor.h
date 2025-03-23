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
#include <map>
#include <string>
#include <memory>
#include "EffectTypes.h" // Include this for VLEffectType definition // TODO: remove legacy effect states
#include "UI/MenuStateManager.h"

// Forward declare the effect classes
class BaseEffect;
namespace VirtualLoopStationEffects
{
    class GranularDelayEffect;
    class LoFiEffect;
    class ReverbEffect;
    class FilterEffect;
    class DynamicsEffect;
    class EQEffect;
    class VocalDistortionEffect;
    class DistortionEffect; // Add this line
    class G2BEffect;
    class SlowGearEffect;
    class TransposeEffect;
    class PitchBendEffect;
    class TremoloEffect; // Add this line
    class SlicerEffect; // Add this line
    class DelayEffect; // Add this line
    class PanningDelayEffect;  // Add this line
    class ChorusEffect; // Add this line
    class RadioEffect; // Add this line for RadioEffect
    // class VCoderEffect;
}

namespace VirtualLoopStationTrackEffects
{
    // class TrackBeatRepeatEffect;
}

/**
 * @brief Processor class that handles audio effects in a processing chain
 */
class EffectsProcessor
{
public:
    EffectsProcessor(juce::AudioProcessorValueTreeState& apvts);
    ~EffectsProcessor();

    // Add static member for distortion
    static float currentDriveAmount;
    
    // Add static distortion function
    static float staticDistortionFunction(float input);
    
    // Add instance method for distortion
    float distortionFunction(float input, float driveAmount);

    //==============================================================================
    // Main processing methods
    void prepareToPlay(int samplesPerBlockExpected, double sampleRate);
    void process(juce::AudioBuffer<float>& buffer);
    void releaseResources();

    //==============================================================================
    // Effect control methods
    void enableEffect(VLEffectType effect, bool enable);
    bool isEffectEnabled(VLEffectType effect) const;
    
    void enableNamedEffect(const juce::String& effectName, bool enable);
    bool isNamedEffectEnabled(const juce::String& effectName) const;
    
    // Add methods for handling named effect parameters
    void setNamedEffectParameter(const juce::String& effectName, int paramIndex, float value);
    float getNamedEffectParameter(const juce::String& effectName, int paramIndex) const;

    // Initialize parameters from MenuStateManager defaults
    void initializeDefaultParameters(MenuStateManager* menuManager);

    //==============================================================================
    // XML state saving/loading
    void saveToXml(juce::XmlElement* xml) const;
    void loadFromXml(const juce::XmlElement* xml);

    // Get a list of available effect names
    juce::StringArray getAvailableEffectNames() const;

private:
    juce::AudioProcessorValueTreeState& apvts;
    double currentSampleRate;
    int currentBlockSize;
    int numChannels;

    // Map of named effects
    std::map<juce::String, bool> effectEnabled;
    
    // Legacy effect enablement states (for backward compatibility)
    // Fix: Use a constant size instead of enum value to avoid compiler errors
    std::array<bool, 6> effectStates{}; // 6 is the number of VLEffectType values before Count

    // Modern effects
    std::unique_ptr<VirtualLoopStationEffects::GranularDelayEffect> granularDelayEffect;
    std::unique_ptr<VirtualLoopStationEffects::LoFiEffect> loFiEffect;
    std::unique_ptr<VirtualLoopStationEffects::ReverbEffect> reverbEffect;
    std::unique_ptr<VirtualLoopStationEffects::DynamicsEffect> dynamicsEffect;
    std::unique_ptr<VirtualLoopStationEffects::EQEffect> eqEffect;
    std::unique_ptr<VirtualLoopStationEffects::VocalDistortionEffect> vocalDistortionEffect;
    std::unique_ptr<VirtualLoopStationEffects::DistortionEffect> distortionEffect;
    std::unique_ptr<VirtualLoopStationEffects::FilterEffect> filterEffect;
    std::unique_ptr<VirtualLoopStationEffects::G2BEffect> g2bEffect;
    std::unique_ptr<VirtualLoopStationEffects::SlowGearEffect> slowGearEffect;
    std::unique_ptr<VirtualLoopStationEffects::TransposeEffect> transposeEffect;
    std::unique_ptr<VirtualLoopStationEffects::PitchBendEffect> pitchBendEffect;
    std::unique_ptr<VirtualLoopStationEffects::SlicerEffect> slicerEffect; // Add this line
    std::unique_ptr<VirtualLoopStationEffects::TremoloEffect> tremoloEffect; // Add this line
    std::unique_ptr<VirtualLoopStationEffects::DelayEffect> delayEffect; // Add this line
    std::unique_ptr<VirtualLoopStationEffects::PanningDelayEffect> panningDelayEffect; // Add this line
    std::unique_ptr<VirtualLoopStationEffects::ChorusEffect> chorusEffect; // Add this line
    std::unique_ptr<VirtualLoopStationEffects::RadioEffect> radioEffect; // Add this line for RadioEffect
    
    // Placeholder pointers for effects that aren't fully implemented yet
    BaseEffect* vcoderEffect;
    BaseEffect* trackBeatRepeatEffect;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectsProcessor)
};