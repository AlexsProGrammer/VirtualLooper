#pragma once

#include <JuceHeader.h>

#include "AdvancedAudioVisualizerComponent.h"

// Forward references
class MainComponent;

class HeaderComponent : public juce::Component,
                        public juce::Button::Listener,
                        public juce::Slider::Listener,
                        public juce::Timer {
 public:
  explicit HeaderComponent(MainComponent& mainComponent);
  ~HeaderComponent() override;

  void timerCallback() override;

  void paint(juce::Graphics& g) override;
  void resized() override;

  // Listener methods
  void buttonClicked(juce::Button* button) override;
  void buttonStateChanged(juce::Button* button) override;
  void sliderValueChanged(juce::Slider* slider) override;

  // UI Helpers
  void updateEffectControls();
  void updateDisplay(const juce::String& text);

  // Accessors for visualizers to update their state
  AdvancedAudioVisualizerComponent* getInputLevelVisualizer() const {
    return inputLevelVisualizer.get();
  }
  AdvancedAudioVisualizerComponent* getOutputLevelVisualizer() const {
    return outputLevelVisualizer.get();
  }

  // Public access for MainComponent to control/query these
  // In a cleaner design, these would be abstracted, but for extraction we keep
  // access
  juce::TextEditor& getDisplayBox() { return displayBox; }

  // Helper for updating knob values from outside (e.g. from AudioEngine)
  void setInputVolume(float value, bool sendNotification);
  void setOutputVolume(float value, bool sendNotification);
  void setInputRouteVolume(float value, bool sendNotification);

  // Getters for InputController
  float getInputVolume() const {
    return static_cast<float>(inputVolumeKnob.getValue());
  }
  float getOutputVolume() const {
    return static_cast<float>(outputLevelKnob.getValue());
  }
  float getInputRouteVolume() const {
    return static_cast<float>(inputRouteKnob.getValue());
  }
  float getNavValue() const { return static_cast<float>(valueKnob.getValue()); }

  // Direct access for InputController (friendship or setters preferred but
  // getters work)
  void setNavValue(float value, bool sendNotification);

  void updateDisplay();

  // Component Accessors for InputController
  juce::TextButton& getMenuButtonLeft() { return menuButtonLeft; }
  juce::TextButton& getTrackButtonLeft() { return trackButtonLeft; }
  juce::TextButton& getEnterButton() { return enterButton; }
  juce::TextButton& getExitButton() { return exitButton; }
  juce::Slider& getInputFxKnob() { return inputFxKnob; }
  juce::Slider& getTrackFxKnob() { return trackFxKnob; }
  juce::Slider& getInputVolumeSlider() { return inputVolumeKnob; }
  juce::Slider& getOutputLevelSlider() { return outputLevelKnob; }
  juce::Slider& getInputRouteSlider() { return inputRouteKnob; }
  juce::Slider& getValueKnob() {
    return valueKnob;
  }  // Exposed as valueKnob or similar usage in InputController?
     // InputController uses valueKnob.

 private:
  float prevValueKnob = 0.5f;

 public:
  // Helper for param updates
  void updateMainParameterKnob(const juce::String& effectName, bool isInputFx,
                               float value);

  // Update effect button visual state (blinking etc)
  void updateTrackEditButtonBlinking(bool enable);

  void handleSettingKnobStepping(float currentValue, bool isTrackSetting);

  void setMenuButtonColor(juce::Colour colour);

 private:
  MainComponent& mainComponent;

  // --- Components moved from MainComponent ---

  // Input Input Section
  juce::Slider inputFxKnob;
  juce::Label inputFxLabel;
  juce::TextButton inputEditButton;
  juce::Label inputEditLabel;
  juce::Slider inputVolumeKnob;
  juce::Label inputVolumeLabel;
  std::unique_ptr<AdvancedAudioVisualizerComponent> inputLevelVisualizer;

  // Center Display / Menu Section
  juce::TextEditor displayBox;
  juce::TextButton menuButtonLeft;
  juce::TextButton trackButtonLeft;
  juce::Slider inputRouteKnob;
  juce::Label inputRouteLabel;
  juce::TextButton enterButton;
  juce::TextButton exitButton;
  juce::Slider valueKnob;

  // Output / Track Section
  juce::Slider outputLevelKnob;
  juce::Label outputLevelLabel;
  juce::Slider trackFxKnob;
  juce::Label trackFxLabel;
  juce::TextButton trackEditButton;
  juce::Label trackEditLabel;
  std::unique_ptr<AdvancedAudioVisualizerComponent> outputLevelVisualizer;

  // Setup helper
  void setupUIComponents();

  // Time tracking for hold actions
  double inputEditMouseDownTime = 0.0;
  double trackEditMouseDownTime = 0.0;
  double exitButtonMouseDownTime = 0.0;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HeaderComponent)
};
