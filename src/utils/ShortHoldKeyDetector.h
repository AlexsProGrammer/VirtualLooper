#pragma once

#include <JuceHeader.h>
#include <functional>

/**
 * Detects short vs. hold presses using a single high-resolution monotonic clock.
 *
 * Hold callbacks fire immediately when the threshold is reached (M8), while
 * short-press callbacks fire only on release if the hold callback has not yet
 * fired (M5). The internal timer runs only while at least one key is pressed.
 */
class ShortHoldKeyDetector {
 public:
  class HoldTimer : public juce::Timer {
   public:
    explicit HoldTimer(ShortHoldKeyDetector& parent) : detector(parent) {}

    void timerCallback() override { detector.checkHoldStatus(); }

   private:
    ShortHoldKeyDetector& detector;
  };

  ShortHoldKeyDetector() : holdTimer(*this) {}
  ~ShortHoldKeyDetector() { holdTimer.stopTimer(); }

  void setHoldTimeSeconds(double seconds) {
    holdTimeSeconds = juce::jlimit(0.1, 5.0, seconds);
  }
  double getHoldTimeSeconds() const { return holdTimeSeconds; }

  /** Optional clock override for deterministic unit testing (returns seconds). */
  void setClockFunction(std::function<double()> clockFn) {
    clockOverride = std::move(clockFn);
  }

  /** Call when a key or button is first pressed down. */
  void handleKeyDown(const juce::KeyPress& key) {
    const int keyCode = key.getKeyCode();

    // Skip if already tracked to ignore automatic key repeat
    if (activeKeys.contains(keyCode)) return;

    const double currentTime = nowSeconds();
    KeyState newState;
    newState.keyPress = key;
    newState.pressStartTime = currentTime;
    newState.holdEventFired = false;
    activeKeys.set(keyCode, newState);

    if (!holdTimer.isTimerRunning()) holdTimer.startTimer(20);
  }

  /** Call when a key or button is released. */
  void handleKeyUp(const juce::KeyPress& key) {
    const int keyCode = key.getKeyCode();
    if (!activeKeys.contains(keyCode)) return;

    const KeyState state = activeKeys[keyCode];
    const double pressDuration = nowSeconds() - state.pressStartTime;

    // Remove before invoking callback so re-entrant queries see updated state
    activeKeys.remove(keyCode);
    if (activeKeys.size() == 0) holdTimer.stopTimer();

    if (!state.holdEventFired) {
      if (pressDuration >= holdTimeSeconds) {
        if (onHoldPress) onHoldPress(state.keyPress, pressDuration);
      } else {
        if (onShortPress) onShortPress(state.keyPress, pressDuration);
      }
    }
  }

  /** Clear all active keys without firing callbacks (e.g. on focus loss). */
  void clearActiveKeys() {
    activeKeys.clear();
    holdTimer.stopTimer();
  }

  /** Check whether any tracked key has reached the hold threshold. */
  void checkHoldStatus() {
    if (activeKeys.size() == 0) {
      holdTimer.stopTimer();
      return;
    }

    const double currentTime = nowSeconds();
    juce::Array<juce::KeyPress> toFire;
    juce::Array<double> durations;

    for (auto i = activeKeys.begin(); i != activeKeys.end(); ++i) {
      KeyState& state = activeKeys.getReference(i.getKey());
      if (!state.holdEventFired) {
        const double pressDuration = currentTime - state.pressStartTime;
        if (pressDuration >= holdTimeSeconds) {
          state.holdEventFired = true;
          toFire.add(state.keyPress);
          durations.add(pressDuration);
        }
      }
    }

    for (int i = 0; i < toFire.size(); ++i) {
      if (onHoldPress) onHoldPress(toFire[i], durations[i]);
    }
  }

  /** Returns normalized hold progress in [0.0, 1.0], or 0.0 if not active. */
  float getHoldProgress(int keyCode) const {
    if (!activeKeys.contains(keyCode) || holdTimeSeconds <= 0.0) return 0.0f;
    const KeyState state = activeKeys[keyCode];
    if (state.holdEventFired) return 1.0f;
    const double elapsed = juce::jmax(0.0, nowSeconds() - state.pressStartTime);
    return juce::jlimit(0.0f, 1.0f,
                        static_cast<float>(elapsed / holdTimeSeconds));
  }

  float getHoldProgress(const juce::KeyPress& key) const {
    return getHoldProgress(key.getKeyCode());
  }

  bool isKeyHeld(int keyCode) const { return activeKeys.contains(keyCode); }
  bool hasActiveKeys() const { return activeKeys.size() > 0; }
  bool isTimerRunning() const { return holdTimer.isTimerRunning(); }

  std::function<void(const juce::KeyPress&, double)> onShortPress;
  std::function<void(const juce::KeyPress&, double)> onHoldPress;

 private:
  struct KeyState {
    juce::KeyPress keyPress;
    double pressStartTime = 0.0;
    bool holdEventFired = false;
  };

  double nowSeconds() const {
    if (clockOverride) return clockOverride();
    return juce::Time::getMillisecondCounterHiRes() / 1000.0;
  }

  HoldTimer holdTimer;
  double holdTimeSeconds = 0.5;
  std::function<double()> clockOverride;
  juce::HashMap<int, KeyState> activeKeys;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ShortHoldKeyDetector)
};
