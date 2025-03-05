/*
  ==============================================================================

    EffectsPanel.h
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    UI component for displaying and controlling audio effects

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "../EffectsProcessor.h"
#include "../AudioEngine.h"

class AudioEngine;

//==============================================================================
/**
    EffectsPanel displays a row of effect buttons that can be toggled
    and provides dialogs for adjusting effect parameters.
*/
class EffectsPanel  : public juce::Component,
                     public juce::Button::Listener
{
public:
    //==============================================================================
    EffectsPanel(const juce::String& title, bool isInputEffects);
    ~EffectsPanel() override;

    //==============================================================================
    void paint(juce::Graphics& g) override;
    void resized() override;
    
    //==============================================================================
    // Button::Listener
    void buttonClicked(juce::Button* button) override;
    
    //==============================================================================
    // Connect this panel to an audio engine
    void connectToAudioEngine(AudioEngine* engine);
    
    //==============================================================================
    // Update the effect button states from the audio engine
    void updateEffectStates();

private:
    //==============================================================================
    // Helper methods
    void showEffectParametersDialog(EffectType effectType);
    
    //==============================================================================
    // Effect buttons
    struct EffectButton
    {
        std::unique_ptr<juce::TextButton> button;
        EffectType effectType;
    };
    
    std::vector<EffectButton> effectButtons;
    
    //==============================================================================
    // Panel data
    juce::String panelTitle;
    bool isForInputEffects;
    AudioEngine* audioEngine;
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EffectsPanel);
};