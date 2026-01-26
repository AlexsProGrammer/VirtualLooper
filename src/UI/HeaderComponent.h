/*
  ==============================================================================

    HeaderComponent.h
    Created: 26 Jan 2026
    Author:  VirtualLooper Agent

    Header component containing top bar controls:
    - Input/Output level visualizers
    - Input FX controls (knobs, buttons, labels)
    - Output level control
    - Metronome and tap tempo controls

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "AdvancedAudioVisualizerComponent.h"

// Forward declarations
class AudioEngine;
class SettingsManager;
class MenuStateManager;

class HeaderComponent : public juce::Component,
                       public juce::Button::Listener,
                       public juce::Slider::Listener,
                       private juce::Timer {
public:
    HeaderComponent(AudioEngine& engine, 
                   SettingsManager& settings,
                   MenuStateManager& menuState);
    ~HeaderComponent() override;

    //==============================================================================
    void paint(juce::Graphics& g) override;
    void resized() override;
    void timerCallback() override;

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
    // Public methods for external control
    void updateDisplay(const juce::String& text);
    void updateEffectControls();
    void applySettings();
    
    // Audio processing for visualizers
    void pushInputAudioToVisualizer(const float** inputChannels, int numChannels, int numSamples);
    void pushOutputAudioToVisualizer(const float** outputChannels, int numChannels, int numSamples);

    // Getters for state
    int getCurrentBPM() const { return currentBPM; }
    bool isMetronomeActive() const { return metronomeActive; }
    float getMetronomeVolume() const { return metronomeVolume; }

    // Method to update knob position when a main parameter changes
    void updateMainParameterKnob(const juce::String& effectName, bool isInputFX, float normalizedValue);

    // Helper to check if we're in edit mode for the current effect
    bool isCurrentTrackEffectInEditMode() const;

    // Setters for external updates
    void setBPM(int bpm);
    void setMetronomeActive(bool active);

private:
    //==============================================================================
    // UI Components - Top Section
    juce::Slider inputFxKnob;
    juce::Label inputFxLabel;
    juce::TextButton inputEditButton;
    juce::Label inputEditLabel;
    juce::Slider inputVolumeKnob;
    juce::Label inputVolumeLabel;
    std::unique_ptr<AdvancedAudioVisualizerComponent> inputLevelVisualizer;

    juce::Slider outputLevelKnob;
    juce::Label outputLevelLabel;
    std::unique_ptr<AdvancedAudioVisualizerComponent> outputLevelVisualizer;

    //==============================================================================
    // UI Components - Middle Section (Input FX buttons)
    juce::TextButton inputFxButtonA;
    juce::TextButton inputFxButtonB;
    juce::TextButton inputFxButtonC;
    juce::TextButton inputFxButtonD;

    // Metronome/Tap Tempo controls
    juce::TextButton tapTempoButton;
    juce::TextButton metronomeStartStopButton;
    juce::ToggleButton metronomeButton;

    //==============================================================================
    // References to shared components
    AudioEngine& audioEngine;
    SettingsManager& settingsManager;
    MenuStateManager& menuState;

    //==============================================================================
    // State variables
    int currentBPM;
    bool metronomeActive;
    float metronomeVolume;

    //==============================================================================
    // Input FX Button Hold Tracking
    bool isInputFxButtonABeingHeld = false;
    bool isInputFxButtonBBeingHeld = false;
    bool isInputFxButtonCBeingHeld = false;
    bool isInputFxButtonDBeingHeld = false;
    juce::int64 inputFxButtonAMouseDownTime = 0;
    juce::int64 inputFxButtonBMouseDownTime = 0;
    juce::int64 inputFxButtonCMouseDownTime = 0;
    juce::int64 inputFxButtonDMouseDownTime = 0;

    // Input Edit Button Hold Tracking
    juce::int64 inputEditButtonMouseDownTime = 0;
    bool isInputEditButtonBeingHeld = false;

    // Tap Tempo Tracking
    bool isTapTempoButtonBeingHeld = false;
    juce::int64 tapTempoButtonMouseDownTime = 0;
    std::vector<juce::int64> tapTimes;
    juce::int64 lastTapTime = 0;
    const juce::int64 tapTempoTimeoutMs = 2000;  // 2 seconds timeout
    const int minTapsRequired = 3;

    // Metronome Button Hold Tracking
    bool isMetronomeButtonBeingHeld = false;
    juce::int64 metronomeButtonMouseDownTime = 0;

    //==============================================================================
    // Effect indices for Input FX buttons (A, B, C, D)
    static const int inputFxButtonAIndex = 0;
    static const int inputFxButtonBIndex = 1;
    static const int inputFxButtonCIndex = 2;
    static const int inputFxButtonDIndex = 3;

    // Effect indices for Input FX buttons when held
    static const int inputFxButtonAHoldIndex = 4;
    static const int inputFxButtonBHoldIndex = 5;
    static const int inputFxButtonCHoldIndex = 6;
    static const int inputFxButtonDHoldIndex = 7;

    // Standard BPM values for tap tempo
    const std::vector<int> standardBPMs = {
        60,  70,  72,  75,  80,  84,  88,  90,  92,  96,  100, 104, 108,
        112, 116, 120, 124, 126, 128, 132, 136, 138, 140, 144, 148, 152,
        156, 160, 164, 168, 172, 174, 176, 180, 184, 188, 192};

    //==============================================================================
    // Private helper methods
    void setupUIComponents();
    
    // Button hold methods
    void handleInputEditButtonHold();
    void handleInputFxButtonHold(juce::Button* button, int effectIndex);
    void handleInputFxButtonClick(juce::Button* button, int effectIndex);
    void handleTapTempoButtonHold();
    void handleMetronomeButtonHold();

    // Tap tempo methods
    void handleTapTempo();
    int roundToStandardBPM(int calculatedBPM);

    // Metronome methods
    void updateMetronomeButtonColor();

    // Effect helper methods
    juce::String getInputEffectNameForIndex(int index) const;
    bool isEffectActive(const juce::String& effectName) const;

    // Visual update methods
    void updateButtonAppearanceFromState();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HeaderComponent)
};
