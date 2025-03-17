/*
  ==============================================================================

    EffectsProcessor.cpp
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Implementation of the effects processor

  ==============================================================================
*/

#include "EffectsProcessor.h"
#include "Effects/Input/DynamicsEffect.h"
#include "Effects/Input/EQEffect.h"
#include "Effects/Input/VocalDistortionEffect.h"
// #include "Effects/Input/VCoderEffect.h"
#include "Effects/Input/GranularDelayEffect.h"
// #include "Effects/Track/TrackBeatRepeatEffect.h"

// Initialize the static member for distortion
float EffectsProcessor::currentDriveAmount = 2.0f;

// Static distortion function that can be used as a function pointer
float EffectsProcessor::staticDistortionFunction(float input)
{
    return std::tanh(input * currentDriveAmount) / std::tanh(currentDriveAmount);
}

// Instance method for distortion
float EffectsProcessor::distortionFunction(float input, float driveAmount)
{
    return std::tanh(input * driveAmount) / std::tanh(driveAmount);
}

//==============================================================================
EffectsProcessor::EffectsProcessor(juce::AudioProcessorValueTreeState& apvts)
    : apvts(apvts),
      currentSampleRate(44100.0),
      currentBlockSize(512),
      numChannels(2)
{
    // Initialize legacy effect states
    effectStates.fill(false);
    
    // Initialize effect enablement map
    effectEnabled["Dynamics"] = false;
    effectEnabled["EQ"] = false;
    effectEnabled["VocalDist"] = false;
    effectEnabled["VCoder"] = false;
    effectEnabled["GranDelay"] = false;
    effectEnabled["BeatRepeat"] = false;
    
    // Create new effect instances
    dynamicsEffect = std::make_unique<VirtualLoopStationEffects::DynamicsEffect>(apvts);
    eqEffect = std::make_unique<VirtualLoopStationEffects::EQEffect>(apvts);
    // vocalDistortionEffect = std::make_unique<VirtualLoopStationEffects::VocalDistortionEffect>(apvts);
    // vcoderEffect = std::make_unique<VirtualLoopStationEffects::VCoderEffect>(apvts);
    // granularDelayEffect = std::make_unique<VirtualLoopStationEffects::GranularDelayEffect>(apvts);
    // trackBeatRepeatEffect = std::make_unique<VirtualLoopStationTrackEffects::TrackBeatRepeatEffect>(apvts);
}

EffectsProcessor::~EffectsProcessor()
{
    releaseResources();
}

//==============================================================================
void EffectsProcessor::prepareToPlay(int samplesPerBlockExpected, double sampleRate)
{
    currentSampleRate = sampleRate;
    currentBlockSize = samplesPerBlockExpected;
    numChannels = 2;
    
    // Prepare new effect instances
    if (dynamicsEffect != nullptr)
        dynamicsEffect->prepareToPlay(sampleRate, samplesPerBlockExpected, numChannels);
    
    if (eqEffect != nullptr)
        eqEffect->prepareToPlay(sampleRate, samplesPerBlockExpected, numChannels);
    
    // if (vocalDistortionEffect != nullptr)
    //     vocalDistortionEffect->prepareToPlay(sampleRate, samplesPerBlockExpected, numChannels);
    
    // if (vcoderEffect != nullptr)
    //     vcoderEffect->prepareToPlay(sampleRate, samplesPerBlockExpected, numChannels);
    
    // if (granularDelayEffect != nullptr)
    //     granularDelayEffect->prepareToPlay(sampleRate, samplesPerBlockExpected, numChannels);
    
    // if (trackBeatRepeatEffect != nullptr)
    //     trackBeatRepeatEffect->prepareToPlay(sampleRate, samplesPerBlockExpected, numChannels);
}

void EffectsProcessor::process(juce::AudioBuffer<float>& buffer)
{
    // Apply new effect instances if enabled
    if (effectEnabled["Dynamics"] && dynamicsEffect != nullptr)
        dynamicsEffect->processBlock(buffer);
        
    if (effectEnabled["EQ"] && eqEffect != nullptr)
        eqEffect->processBlock(buffer);
        
    // if (effectEnabled["VocalDist"] && vocalDistortionEffect != nullptr)
    //     vocalDistortionEffect->processBlock(buffer);
    
    // if (effectEnabled["VCoder"] && vcoderEffect != nullptr)
    //     vcoderEffect->processBlock(buffer);
        
    // if (effectEnabled["GranDelay"] && granularDelayEffect != nullptr)
    //     granularDelayEffect->processBlock(buffer);
        
    // if (effectEnabled["BeatRepeat"] && trackBeatRepeatEffect != nullptr)
    //     trackBeatRepeatEffect->processBlock(buffer);
}

void EffectsProcessor::releaseResources()
{
    // Release new effect resources
    if (dynamicsEffect != nullptr)
        dynamicsEffect->reset();
        
    if (eqEffect != nullptr)
        eqEffect->reset();
        
    // if (vocalDistortionEffect != nullptr)
    //     vocalDistortionEffect->reset();
        
    // if (vcoderEffect != nullptr)
    //     vcoderEffect->reset();
        
    // if (granularDelayEffect != nullptr)
    //     granularDelayEffect->reset();
        
    // if (trackBeatRepeatEffect != nullptr)
    //     trackBeatRepeatEffect->reset();
}

//==============================================================================
void EffectsProcessor::enableEffect(VLEffectType effect, bool enable)
{
    auto index = static_cast<size_t>(effect);
    if (index < effectStates.size())
    {
        effectStates[index] = enable;
    }
}

bool EffectsProcessor::isEffectEnabled(VLEffectType effect) const
{
    auto index = static_cast<size_t>(effect);
    if (index < effectStates.size())
    {
        return effectStates[index];
    }
    return false;
}

void EffectsProcessor::enableNamedEffect(const juce::String& effectName, bool enable)
{
    if (effectEnabled.find(effectName) != effectEnabled.end())
    {
        effectEnabled[effectName] = enable;
        
        // Log the effect state change
        juce::Logger::writeToLog("Effect '" + effectName + "' " + 
                              (enable ? "enabled" : "disabled"));
    }
    else
    {
        juce::Logger::writeToLog("Unknown effect: " + effectName);
    }
}

bool EffectsProcessor::isNamedEffectEnabled(const juce::String& effectName) const
{
    auto it = effectEnabled.find(effectName);
    if (it != effectEnabled.end())
    {
        return it->second;
    }
    return false;
}

void EffectsProcessor::setEffectParameter(VLEffectType effect, int paramIndex, float value)
{
    // Legacy parameter setting - could be adapted for new effect types
    // or kept for backward compatibility
    switch (effect)
    {
        case VLEffectType::Reverb:
        case VLEffectType::Delay:
        case VLEffectType::PitchShift:
        case VLEffectType::Filter:
        case VLEffectType::Distortion:
        case VLEffectType::Chorus:
        default:
            break;
    }
}

float EffectsProcessor::getEffectParameter(VLEffectType effect, int paramIndex) const
{
    // Default implementation - return 0 for legacy effects
    return 0.0f;
}

//==============================================================================
void EffectsProcessor::saveToXml(juce::XmlElement* xml) const
{
    if (xml == nullptr)
        return;
        
    // Save legacy effect states
    for (size_t i = 0; i < effectStates.size(); ++i)
    {
        xml->setAttribute("effect" + juce::String(i) + "Enabled", effectStates[i]);
    }
    
    // Save new effect enablement states
    auto* newEffectsXml = xml->createNewChildElement("NamedEffects");
    for (const auto& [name, enabled] : effectEnabled)
    {
        newEffectsXml->setAttribute(name + "Enabled", enabled);
    }
}

void EffectsProcessor::loadFromXml(const juce::XmlElement* xml)
{
    if (xml == nullptr)
        return;
        
    // Load legacy effect states
    for (size_t i = 0; i < effectStates.size(); ++i)
    {
        enableEffect(static_cast<VLEffectType>(i), 
                    xml->getBoolAttribute("effect" + juce::String(i) + "Enabled", false));
    }
    
    // Load new effect states
    if (auto* newEffectsXml = xml->getChildByName("NamedEffects"))
    {
        for (auto& [name, enabled] : effectEnabled)
        {
            enableNamedEffect(name, newEffectsXml->getBoolAttribute(name + "Enabled", false));
        }
    }
}

//==============================================================================
juce::StringArray EffectsProcessor::getAvailableEffectNames() const
{
    juce::StringArray names;
    for (const auto& [name, enabled] : effectEnabled)
    {
        names.add(name);
    }
    return names;
}