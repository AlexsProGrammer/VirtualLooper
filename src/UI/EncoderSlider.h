#pragma once

#include <JuceHeader.h>

#include <cmath>
#include <functional>

// A juce::Slider subclass repurposed as a relative rotary encoder. Drag
// motion and the mouse wheel are converted to *pixel deltas* and forwarded
// via onPixelDelta(); the slider's own value is used purely for visual
// rotation. By default the rotation wraps freely (suits the menu valueKnob
// which is a virtual infinite encoder); callers that want the standard 270°
// rotary look (with bottom gap and a fill bar) just call
// setRotaryParameters(π·1.25, π·2.75, true) after construction — see the FX
// knobs in HeaderComponent.
//
// The class is intentionally header-only and lives outside HeaderComponent so
// other components (MainComponent's menuKnob1..4) can reuse it without
// pulling in HeaderComponent's full interface.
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
    const float dy = wheel.deltaY;
    if (dy == 0.0f) {
      juce::Slider::mouseWheelMove(e, wheel);
      return;
    }
    constexpr float WHEEL_PIXELS_PER_UNIT = 12.0f;
    if (onPixelDelta) onPixelDelta(dy * WHEEL_PIXELS_PER_UNIT);
  }

  // Spin the visual rotation by `pixelDelta`, wrapping into [0,1) so the
  // knob keeps turning forever in either direction. Used by the infinite
  // valueKnob; absolute knobs (FX, menuKnobs) call setValue() directly.
  void rotateVisualBy(float pixelDelta) {
    double v = getValue() + pixelDelta * 0.003;
    v -= std::floor(v);  // wrap to [0,1)
    setValue(v, juce::dontSendNotification);
  }

 private:
  float lastY_ = 0.0f;
};
