#pragma once

#include <JuceHeader.h>
#include "AdvancedAudioVisualizerComponent.h"

// Forward declarations
class AudioEngine;
class MenuStateManager;
class SettingsManager;

/**
 * HeaderComponent - Extracted top section from MainComponent
 * Contains all header UI elements (knobs, buttons, display, visualizers)
 */
class HeaderComponent : public juce::Component,
                       public juce::Button::Listener,
                       public juce::Slider::Listener
{
public:
    //==============================================================================
    // Listener interface for communication back to MainComponent
    class Listener
    {
    public:
        virtual ~Listener() = default;
        
        // Button callbacks
        virtual void headerButtonClicked(juce::Button* button) = 0;
        
        // Slider callbacks
        virtual void headerSliderValueChanged(juce::Slider* slider) = 0;
        
        // Mouse event callbacks for button hold detection
        virtual void headerMouseDown(const juce::MouseEvent& event) = 0;
        virtual void headerMouseUp(const juce::MouseEvent& event) = 0;
        virtual void headerMouseExit(const juce::MouseEvent& event) = 0;
    };
    
    //==============================================================================
    HeaderComponent(AudioEngine& engine, 
                   MenuStateManager& menuStateManager,
                   SettingsManager& settings);
    ~HeaderComponent() override;
    
    //==============================================================================
    // Component overrides
    void paint(juce::Graphics& g) override;
    void resized() override;
    
    //==============================================================================
    // Button and Slider event handlers
    void buttonClicked(juce::Button* button) override;
    void sliderValueChanged(juce::Slider* slider) override;
    
    //==============================================================================
    // Mouse handlers for button hold detection
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;
    void mouseExit(const juce::MouseEvent& event) override;
    
    //==============================================================================
    // Listener management
    void setListener(Listener* newListener) { listener = newListener; }
    
    //==============================================================================
    // Public accessors for UI components (for MainComponent to update them)
    juce::Slider& getInputFxKnob() { return inputFxKnob; }
    juce::Slider& getInputVolumeKnob() { return inputVolumeKnob; }
    juce::Slider& getOutputLevelKnob() { return outputLevelKnob; }
    juce::Slider& getTrackFxKnob() { return trackFxKnob; }
    juce::Slider& getInputRouteKnob() { return inputRouteKnob; }
    juce::Slider& getValueKnob() { return valueKnob; }
    
    juce::TextButton& getInputEditButton() { return inputEditButton; }
    juce::TextButton& getTrackEditButton() { return trackEditButton; }
    juce::TextButton& getMenuButtonLeft() { return menuButtonLeft; }
    juce::TextButton& getTrackButtonLeft() { return trackButtonLeft; }
    juce::TextButton& getEnterButton() { return enterButton; }
    juce::TextButton& getExitButton() { return exitButton; }
    
    juce::TextEditor& getDisplayBox() { return displayBox; }
    
    AdvancedAudioVisualizerComponent* getInputLevelVisualizer() { return inputLevelVisualizer.get(); }
    AdvancedAudioVisualizerComponent* getOutputLevelVisualizer() { return outputLevelVisualizer.get(); }
    
    //==============================================================================
    // Button hold state accessors
    bool getIsInputEditButtonBeingHeld() const { return isInputEditButtonBeingHeld; }
    void setIsInputEditButtonBeingHeld(bool held) { isInputEditButtonBeingHeld = held; }
    juce::int64 getInputEditButtonMouseDownTime() const { return inputEditButtonMouseDownTime; }
    void setInputEditButtonMouseDownTime(juce::int64 time) { inputEditButtonMouseDownTime = time; }
    
    bool getIsTrackEditButtonBeingHeld() const { return isTrackEditButtonBeingHeld; }
    void setIsTrackEditButtonBeingHeld(bool held) { isTrackEditButtonBeingHeld = held; }
    juce::int64 getTrackEditButtonMouseDownTime() const { return trackEditButtonMouseDownTime; }
    void setTrackEditButtonMouseDownTime(juce::int64 time) { trackEditButtonMouseDownTime = time; }
    
    bool getIsExitButtonBeingHeld() const { return isExitButtonBeingHeld; }
    void setIsExitButtonBeingHeld(bool held) { isExitButtonBeingHeld = held; }
    juce::int64 getExitButtonMouseDownTime() const { return exitButtonMouseDownTime; }
    void setExitButtonMouseDownTime(juce::int64 time) { exitButtonMouseDownTime = time; }
    
private:
    //==============================================================================
    // References to shared resources
    AudioEngine& audioEngine;
    MenuStateManager& menuState;
    SettingsManager& settingsManager;
    
    // Listener for callbacks
    Listener* listener = nullptr;
    
    //==============================================================================
    // UI Components - Knobs
    juce::Slider inputFxKnob;
    juce::Slider inputVolumeKnob;
    juce::Slider outputLevelKnob;
    juce::Slider trackFxKnob;
    juce::Slider inputRouteKnob;
    juce::Slider valueKnob;
    
    // UI Components - Buttons
    juce::TextButton inputEditButton;
    juce::TextButton trackEditButton;
    juce::TextButton menuButtonLeft;
    juce::TextButton trackButtonLeft;
    juce::TextButton enterButton;
    juce::TextButton exitButton;
    
    // UI Components - Display
    juce::TextEditor displayBox;
    
    // UI Components - Visualizers
    std::unique_ptr<AdvancedAudioVisualizerComponent> inputLevelVisualizer;
    std::unique_ptr<AdvancedAudioVisualizerComponent> outputLevelVisualizer;
    
    // UI Components - Labels
    juce::Label inputFxLabel;
    juce::Label inputEditLabel;
    juce::Label inputVolumeLabel;
    juce::Label outputLevelLabel;
    juce::Label trackFxLabel;
    juce::Label trackEditLabel;
    juce::Label inputRouteLabel;
    
    //==============================================================================
    // Button hold state variables
    juce::int64 inputEditButtonMouseDownTime = 0;
    bool isInputEditButtonBeingHeld = false;
    
    juce::int64 trackEditButtonMouseDownTime = 0;
    bool isTrackEditButtonBeingHeld = false;
    
    bool isExitButtonBeingHeld = false;
    juce::int64 exitButtonMouseDownTime = 0;
    
    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HeaderComponent)
};
