#pragma once

#include <JuceHeader.h>

#include "AdvancedAudioVisualizerComponent.h"
#include "EncoderSlider.h"

// Forward references
class MainComponent;

class HeaderComponent : public juce::Component,
                        public juce::Button::Listener,
                        public juce::Slider::Listener,
                        public juce::Timer {
 public:
  // EncoderSlider was previously nested here; it's been promoted to its own
  // header so MainComponent's menuKnob1..4 can reuse the same type without
  // depending on HeaderComponent's full interface. The alias keeps existing
  // code that referred to HeaderComponent::EncoderSlider working.
  using EncoderSlider = ::EncoderSlider;

  explicit HeaderComponent(MainComponent& mainComponent);
  ~HeaderComponent() override;

  void timerCallback() override;

  void paint(juce::Graphics& g) override;
  void resized() override;

  // Listener methods
  void buttonClicked(juce::Button* button) override;
  void buttonStateChanged(juce::Button* button) override;
  void sliderValueChanged(juce::Slider* slider) override;
  void sliderDragStarted(juce::Slider* slider) override;
  void sliderDragEnded(juce::Slider* slider) override;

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
  // Virtual encoder state for valueKnob:
  //  - The slider is reconfigured as a wide-range, recentred-on-drag rotary
  //    so it never clamps mid-gesture.
  //  - prevValueKnob holds the slider value at the previous callback so we
  //    can compute a per-callback delta. rotationAccumulator_ accumulates
  //    those deltas; whole "ticks" are consumed by consumeTicks() while the
  //    sub-tick remainder is preserved (so slow rotation never gets lost
  //    and direction reversals are immediate).
  float prevValueKnob = 0.0f;
  float rotationAccumulator_ = 0.0f;
  bool valueKnobDragging_ = false;

 public:
  // Helper for param updates
  void updateMainParameterKnob(const juce::String& effectName, bool isInputFx,
                               float value);

  // Update effect button visual state (blinking etc)
  void updateTrackEditButtonBlinking(bool enable);

  void handleSettingKnobStepping(float currentValue, bool isTrackSetting);

  // Single entry point for valueKnob encoder events (drag and mouse wheel).
  // pixelDelta is signed; positive = "up / clockwise / value-up".
  void onValueKnobEncoderDelta(float pixelDelta);

  // Encoder handler for the inputFxKnob / trackFxKnob, which are mapped to
  // the *main* parameter of the currently-selected effect. Like valueKnob,
  // these are EncoderSliders so drag and wheel deliver pixel deltas; this
  // method accumulates them and dispatches per-parameter-type (Enum / Bool
  // / Int / Float) using the same tick logic as valueKnob.
  void onFxKnobEncoderDelta(bool isInputFx, float pixelDelta);

  // Encoder handler for menuKnob1..4 (owned by MainComponent for layout
  // reasons). Each knob is bound to the next non-main parameter of the
  // currently-active effect: knob 1 → first non-main param, knob 2 →
  // second, etc. Slots without a matching parameter are visually disabled.
  // Knob index is 0..3.
  void onMenuKnobEncoderDelta(int knobIndex, float pixelDelta);

  // Refresh menuKnob1..4 visual position, label, and enabled state from
  // the current menu mode + selected effect. Called by updateEffectControls.
  void updateMenuKnobControls();

  void setMenuButtonColor(juce::Colour colour);

 private:
  // --- valueKnob virtual-encoder helpers ---
  // Pull whole signed steps out of the rotation accumulator. Returns the
  // number of completed steps (positive or negative) and subtracts that many
  // ticksPerStep from the accumulator so the remainder is kept.
  int consumeTicks(float ticksPerStep);

  // Apply a single Float-typed FX parameter change, handling both input and
  // track effects (per-track override or master + propagate). normalizedValue
  // is in [0,1].
  void applyEffectParamValue(const juce::String& effectName, int paramIndex,
                             float normalizedValue, bool isInputFx);

  // Quantise a normalized [0,1] value using a SettingInfo/ParameterInfo's
  // min/max/step grid, returning a normalized [0,1] value snapped to the grid.
  static float snapNormalizedToStep(float normalized, float minValue,
                                    float maxValue, float stepValue);

  // Reset the encoder accumulator and visual position. Called on drag start
  // and after external setNavValue() so the next gesture starts cleanly.
  void resetValueKnobEncoder();

  // Sensitivity multiplier from current modifier keys (Shift = fine, Ctrl =
  // coarse).
  static float currentEncoderSensitivity();

 private:
  MainComponent& mainComponent;

  // --- Components moved from MainComponent ---

  // Input Input Section
  EncoderSlider inputFxKnob;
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
  EncoderSlider valueKnob;

  // Output / Track Section
  juce::Slider outputLevelKnob;
  juce::Label outputLevelLabel;
  EncoderSlider trackFxKnob;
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
