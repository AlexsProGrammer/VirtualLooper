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
#include "../AudioEngine.h"
#include "../EffectsProcessor.h"
#include <vector>

// Use forward declaration of LoopTrackComponent to avoid circular includes
class LoopTrackComponent;

//==============================================================================
// Custom rotary knob that can be toggled by clicking
class ToggleableRotarySlider : public juce::Slider
{
public:
    ToggleableRotarySlider()
    {
        setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 20);
        setRotaryParameters(juce::MathConstants<float>::pi * 1.2f,
                           juce::MathConstants<float>::pi * 2.8f,
                           true);
        setColour(juce::Slider::rotarySliderFillColourId, juce::Colours::orange);
        setColour(juce::Slider::textBoxTextColourId, juce::Colours::white);
        setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::darkgrey);
    }
    
    bool isActive() const { return active; }
    void setActive(bool shouldBeActive) 
    { 
        active = shouldBeActive;
        if (active) {
            setColour(juce::Slider::rotarySliderFillColourId, juce::Colours::orange);
            setAlpha(1.0f);
        } else {
            setColour(juce::Slider::rotarySliderFillColourId, juce::Colours::darkgrey);
            setAlpha(0.7f);
        }
        repaint();
    }
    
    void mouseDown(const juce::MouseEvent& event) override
    {
        // If right-click or double-click, toggle active state
        if (event.mods.isRightButtonDown() || event.getNumberOfClicks() >= 2)
        {
            active = !active;
            if (onActiveChange != nullptr)
                onActiveChange(active);
            setActive(active);
            return;
        }
        
        // Otherwise, proceed with normal slider behavior
        juce::Slider::mouseDown(event);
    }
    
    std::function<void(bool)> onActiveChange;
    
private:
    bool active = false;
};

//==============================================================================
class EffectsPanel : public juce::Component,
                    public juce::Timer,
                    public juce::Button::Listener,
                    public juce::Slider::Listener
{
public:
    EffectsPanel(const juce::String& name, bool isInputEffects);
    ~EffectsPanel() override;
    
    //==============================================================================
    void paint(juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;
    void buttonClicked(juce::Button*) override;
    void sliderValueChanged(juce::Slider*) override;
    
    //==============================================================================
    void connectToAudioEngine(AudioEngine* engine);
    void clearTrackSelection();
    void setSelectedTracks(const std::vector<int>& trackIndices);
    bool hasSelectedTracks() const;
    std::vector<int> getSelectedTracks() const;
    bool hasActiveEffects() const;
    bool areTracksCompatible() const;
    void updateEffectStates();
    void updateSelectedTracksCompatiblity();
    void resetEffectsToDefault();
    void requestTrackCompatibilityRefresh();
    void updateOverlayVisibility();
    
private:
    //==============================================================================
    // Define the struct to hold effect UI elements
    struct EffectControl
    {
        EffectControl() = default;

        EffectType type;
        int parameterIndex;
        float defaultValue;
        ToggleableRotarySlider knob;
        juce::Label label;
    };

    // Member variables
    juce::String panelTitle;
    bool isForInputEffects;
    AudioEngine* audioEngine;
    std::vector<int> selectedTrackIndices;
    std::vector<std::unique_ptr<EffectControl>> effectControls;
    juce::Label trackSelectionLabel;
    juce::TextButton resetButton;

    //==============================================================================
    // Private methods
    void setupEffectControls();
    void updateTrackSelectionLabel();
    void updateEffectControl(EffectControl& control);
    void loadSelectedTrackEffects();
    void updateTrackEffectsFromPanel();

    // Overlay component to block interaction when no tracks are selected
    class DisabledOverlay : public juce::Component
    {
    public:
        DisabledOverlay() 
        {
            setInterceptsMouseClicks(true, true);
        }
        
        void paint(juce::Graphics& g) override
        {
            g.fillAll(juce::Colours::black.withAlpha(0.5f));
            
            g.setColour(juce::Colours::white.withAlpha(0.8f));
            g.setFont(juce::Font(18.0f, juce::Font::bold));
            g.drawText("Select a track to edit effects",
                      getLocalBounds(),
                      juce::Justification::centred,
                      true);
        }
    };
    
    std::unique_ptr<DisabledOverlay> overlayComponent;
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EffectsPanel)
};