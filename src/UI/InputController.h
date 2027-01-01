/*
  ==============================================================================

    InputController.h
    Created: 25 Jan 2026
    Author:  VirtualLooper Agent

    Handles keyboard input processing, forwarding events, and managing
    hold detection logic.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include <vector>

#include "../Input/LooperAction.h"
#include "../utils/ShortHoldKeyDetector.h"

// Forward declaration
class MainComponent;

class InputController : public juce::KeyListener,
                        public VirtualLooper::ActionDispatcher {
 public:
  explicit InputController(MainComponent& mainComp);
  ~InputController() override;

  //==============================================================================
  // juce::KeyListener implementation
  bool keyPressed(const juce::KeyPress& key,
                  juce::Component* originatingComponent) override;
  bool keyStateChanged(bool isKeyDown,
                       juce::Component* originatingComponent) override;

  // VirtualLooper::ActionDispatcher
  void dispatch(const VirtualLooper::LooperAction& action) override;

  // Clear all tracked pressed keys without firing actions (A2: focus loss /
  // dialog open)
  void clearPressedKeys();
  size_t getPressedKeyCount() const { return pressedKeys.size(); }
  bool isKeyTracked(int keyCode) const;

  //==============================================================================
  // Handler methods moved from MainComponent
  void handleInputEditAction(bool isKeyDown);
  void handleTrackEditAction(bool isKeyDown);
  void handleMenuAction(bool isKeyDown);
  void handleLoopMenuAction(bool isKeyDown);
  void handleEnterAction(bool isKeyDown);
  void handleExitAction(bool isKeyDown);

  // Perform actions (triggered by button click or key press)
  void performInputFxToggle();
  void performTrackFxToggle();
  void performMenuAction();
  void performLoopMenuAction();
  void performEnterAction();
  void performExitAction();

  // Perform hold actions (opening menus)
  void performInputEditMenu();
  void performTrackEditMenu();

  // FX Parameter adjustments
  void handleInputFXIncAction(bool isKeyDown);
  void handleInputFXDecAction(bool isKeyDown);
  void handleTrackFXIncAction(bool isKeyDown);
  void handleTrackFXDecAction(bool isKeyDown);

  // Volume adjustments
  void handleInputVolumeIncAction(bool isKeyDown);
  void handleInputVolumeDecAction(bool isKeyDown);
  void handleRouteVolumeIncAction(bool isKeyDown);
  void handleRouteVolumeDecAction(bool isKeyDown);
  void handleOutputVolumeIncAction(bool isKeyDown);
  void handleOutputVolumeDecAction(bool isKeyDown);

  // Menu value adjustments
  void handleValueIncAction(bool isKeyDown);
  void handleValueDecAction(bool isKeyDown);

  // Menu & Settings
  void handleSettingsMenuAction(bool isKeyDown);
  void handleTrackSettingsAction(bool isKeyDown);

  // Helper used by callbacks
  void adjustEffectParameterValue(bool isInputFX, bool increment);
  void adjustMenuEffectParameterValue(bool isInputFX, bool increment);

  // Access to hold detector configuration
  void setHoldTime(double seconds);

 private:
  struct PressedKeyEntry {
    int keyCode = 0;
    juce::CommandID commandID = 0;
  };

  bool isTextEditorFocused() const;

  MainComponent& mainComponent;
  ShortHoldKeyDetector shortHoldDetector;
  std::vector<PressedKeyEntry> pressedKeys;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(InputController)
};
