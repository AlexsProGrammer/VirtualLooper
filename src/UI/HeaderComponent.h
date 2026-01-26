/*
  ==============================================================================

    HeaderComponent.h
    Created: 26 Jan 2026
    Author:  VirtualLooper

    Header component containing top bar controls - matching reference implementation.

  ==============================================================================
*/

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
                        public juce::Slider::Listener,
                        private juce::Timer {
 public:
  //==============================================================================
  // Listener interface for communication back to MainComponent
  class Listener {
   public:
    virtual ~Listener() = default;

    // Button callbacks
    virtual void headerButtonClicked(juce::Button* button) = 0;

    // Slider callbacks
    virtual void headerSliderValueChanged(juce::Slider* slider) = 0;

    // Mouse event callbacks for button hold detection
    virtual void headerMouseDown(juce::Component* source, const juce::MouseEvent& event) = 0;
    virtual void headerMouseUp(juce::Component* source, const juce::MouseEvent& event) = 0;
    virtual void headerMouseExit(juce::Component* source, const juce::MouseEvent& event) = 0;
  };

  //==============================================================================
  HeaderComponent(AudioEngine& engine, MenuStateManager& menuStateManager,
                  SettingsManager& settings);
  ~HeaderComponent() override;

  //==============================================================================
  // Component overrides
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

  // Input FX buttons accessors
  juce::TextButton& getInputFxButtonA() { return inputFxButtonA; }
  juce::TextButton& getInputFxButtonB() { return inputFxButtonB; }
  juce::TextButton& getInputFxButtonC() { return inputFxButtonC; }
  juce::TextButton& getInputFxButtonD() { return inputFxButtonD; }

  // Metronome/Tap Tempo button accessors
  juce::TextButton& getTapTempoButton() { return tapTempoButton; }
  juce::TextButton& getMetronomeStartStopButton() { return metronomeStartStopButton; }

  juce::TextEditor& getDisplayBox() { return displayBox; }

  AdvancedAudioVisualizerComponent* getInputLevelVisualizer() {
    return inputLevelVisualizer.get();
  }
  AdvancedAudioVisualizerComponent* getOutputLevelVisualizer() {
    return outputLevelVisualizer.get();
  }

  //==============================================================================
  // Button hold state accessors - Input Edit Button
  bool& getIsInputEditButtonBeingHeld() { return isInputEditButtonBeingHeld; }
  void setIsInputEditButtonBeingHeld(bool held) {
    isInputEditButtonBeingHeld = held;
  }
  juce::int64& getInputEditButtonMouseDownTime() {
    return inputEditButtonMouseDownTime;
  }
  void setInputEditButtonMouseDownTime(juce::int64 time) {
    inputEditButtonMouseDownTime = time;
  }

  // Button hold state accessors - Track Edit Button
  bool& getIsTrackEditButtonBeingHeld() { return isTrackEditButtonBeingHeld; }
  void setIsTrackEditButtonBeingHeld(bool held) {
    isTrackEditButtonBeingHeld = held;
  }
  juce::int64& getTrackEditButtonMouseDownTime() {
    return trackEditButtonMouseDownTime;
  }
  void setTrackEditButtonMouseDownTime(juce::int64 time) {
    trackEditButtonMouseDownTime = time;
  }

  // Button hold state accessors - Exit Button
  bool& getIsExitButtonBeingHeld() { return isExitButtonBeingHeld; }
  void setIsExitButtonBeingHeld(bool held) { isExitButtonBeingHeld = held; }
  juce::int64& getExitButtonMouseDownTime() { return exitButtonMouseDownTime; }
  void setExitButtonMouseDownTime(juce::int64 time) {
    exitButtonMouseDownTime = time;
  }

  // Button hold state accessors - Input FX Buttons A B C D
  bool& getIsInputFxButtonABeingHeld() { return isInputFxButtonABeingHeld; }
  void setIsInputFxButtonABeingHeld(bool held) { isInputFxButtonABeingHeld = held; }
  juce::int64& getInputFxButtonAMouseDownTime() { return inputFxButtonAMouseDownTime; }
  void setInputFxButtonAMouseDownTime(juce::int64 time) { inputFxButtonAMouseDownTime = time; }

  bool& getIsInputFxButtonBBeingHeld() { return isInputFxButtonBBeingHeld; }
  void setIsInputFxButtonBBeingHeld(bool held) { isInputFxButtonBBeingHeld = held; }
  juce::int64& getInputFxButtonBMouseDownTime() { return inputFxButtonBMouseDownTime; }
  void setInputFxButtonBMouseDownTime(juce::int64 time) { inputFxButtonBMouseDownTime = time; }

  bool& getIsInputFxButtonCBeingHeld() { return isInputFxButtonCBeingHeld; }
  void setIsInputFxButtonCBeingHeld(bool held) { isInputFxButtonCBeingHeld = held; }
  juce::int64& getInputFxButtonCMouseDownTime() { return inputFxButtonCMouseDownTime; }
  void setInputFxButtonCMouseDownTime(juce::int64 time) { inputFxButtonCMouseDownTime = time; }

  bool& getIsInputFxButtonDBeingHeld() { return isInputFxButtonDBeingHeld; }
  void setIsInputFxButtonDBeingHeld(bool held) { isInputFxButtonDBeingHeld = held; }
  juce::int64& getInputFxButtonDMouseDownTime() { return inputFxButtonDMouseDownTime; }
  void setInputFxButtonDMouseDownTime(juce::int64 time) { inputFxButtonDMouseDownTime = time; }

  // Button hold state accessors - Tap Tempo and Metronome
  bool& getIsTapTempoButtonBeingHeld() { return isTapTempoButtonBeingHeld; }
  void setIsTapTempoButtonBeingHeld(bool held) { isTapTempoButtonBeingHeld = held; }
  juce::int64& getTapTempoButtonMouseDownTime() { return tapTempoButtonMouseDownTime; }
  void setTapTempoButtonMouseDownTime(juce::int64 time) { tapTempoButtonMouseDownTime = time; }

  bool& getIsMetronomeButtonBeingHeld() { return isMetronomeButtonBeingHeld; }
  void setIsMetronomeButtonBeingHeld(bool held) { isMetronomeButtonBeingHeld = held; }
  juce::int64& getMetronomeButtonMouseDownTime() { return metronomeButtonMouseDownTime; }
  void setMetronomeButtonMouseDownTime(juce::int64 time) { metronomeButtonMouseDownTime = time; }

  //==============================================================================
  // Audio visualization methods
  void pushInputAudioToVisualizer(const float** inputChannels, int numChannels,
                                  int numSamples);
  void pushOutputAudioToVisualizer(const float** outputChannels,
                                   int numChannels, int numSamples);

  //==============================================================================
  // State setters
  void setBPM(int bpm);
  void setMetronomeActive(bool active);
  void applySettings();
  void updateMetronomeButtonColor();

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

  // UI Components - Input FX Buttons (A B C D)
  juce::TextButton inputFxButtonA;
  juce::TextButton inputFxButtonB;
  juce::TextButton inputFxButtonC;
  juce::TextButton inputFxButtonD;

  // UI Components - Metronome/Tap Tempo Buttons
  juce::TextButton tapTempoButton;
  juce::TextButton metronomeStartStopButton;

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
  // Button hold state variables - Edit buttons
  juce::int64 inputEditButtonMouseDownTime = 0;
  bool isInputEditButtonBeingHeld = false;

  juce::int64 trackEditButtonMouseDownTime = 0;
  bool isTrackEditButtonBeingHeld = false;

  bool isExitButtonBeingHeld = false;
  juce::int64 exitButtonMouseDownTime = 0;

  // Button hold state variables - Input FX Buttons
  bool isInputFxButtonABeingHeld = false;
  bool isInputFxButtonBBeingHeld = false;
  bool isInputFxButtonCBeingHeld = false;
  bool isInputFxButtonDBeingHeld = false;
  juce::int64 inputFxButtonAMouseDownTime = 0;
  juce::int64 inputFxButtonBMouseDownTime = 0;
  juce::int64 inputFxButtonCMouseDownTime = 0;
  juce::int64 inputFxButtonDMouseDownTime = 0;

  // Button hold state variables - Tap Tempo and Metronome
  bool isTapTempoButtonBeingHeld = false;
  juce::int64 tapTempoButtonMouseDownTime = 0;
  bool isMetronomeButtonBeingHeld = false;
  juce::int64 metronomeButtonMouseDownTime = 0;

  //==============================================================================
  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HeaderComponent)
};
