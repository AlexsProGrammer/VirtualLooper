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
  // A juce::Slider subclass repurposed as a relative rotary encoder. Drag
  // motion and the mouse wheel are converted to *pixel deltas* and forwarded
  // via onPixelDelta(); the slider's own value is used purely for visual
  // rotation and wraps freely so the knob keeps spinning regardless of how
  // the host interprets the deltas. This avoids the wide-range / clamping /
  // dead-zone problems we hit when the slider value tried to double as both
  // visual and logical state.
  class EncoderSlider : public juce::Slider {
   public:
    std::function<void(float pixelDelta)> onPixelDelta;

    EncoderSlider() {
      setSliderStyle(juce::Slider::RotaryVerticalDrag);
      setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
      setRange(0.0, 1.0, 0.0);
      setRotaryParameters(0.0f, juce::MathConstants<float>::twoPi, false);
      setVelocityBasedMode(false);
      setScrollWheelEnabled(true);
    }

    void mouseDown(const juce::MouseEvent& e) override {
      lastY_ = e.position.y;
      // Intentionally do NOT call juce::Slider::mouseDown — we don't want the
      // base class to anchor a value-from-drag relationship.
    }

    void mouseDrag(const juce::MouseEvent& e) override {
      const float dy = lastY_ - e.position.y;  // up = positive
      lastY_ = e.position.y;
      if (dy != 0.0f && onPixelDelta) onPixelDelta(dy);
    }

    void mouseUp(const juce::MouseEvent&) override {
      // No base call — see mouseDown comment.
    }

    void mouseWheelMove(const juce::MouseEvent& e,
                        const juce::MouseWheelDetails& wheel) override {
      // Treat one wheel notch (~|deltaY| = 1.0 on most platforms) as a
      // ~12-pixel encoder rotation. This keeps wheel feel consistent with
      // dragging.
      const float dy = wheel.deltaY;
      if (dy == 0.0f) {
        juce::Slider::mouseWheelMove(e, wheel);
        return;
      }
      constexpr float WHEEL_PIXELS_PER_UNIT = 12.0f;
      if (onPixelDelta) onPixelDelta(dy * WHEEL_PIXELS_PER_UNIT);
    }

    // Spin the visual rotation by `pixelDelta`, wrapping into [0,1) so the
    // knob keeps turning forever in either direction (no clamp). Caller is
    // responsible for invoking this when it wants the visual to follow the
    // encoder gesture (vs. tracking a parameter value).
    void rotateVisualBy(float pixelDelta) {
      double v = getValue() + pixelDelta * 0.003;
      v -= std::floor(v);  // wrap to [0,1)
      setValue(v, juce::dontSendNotification);
    }

   private:
    float lastY_ = 0.0f;
  };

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
