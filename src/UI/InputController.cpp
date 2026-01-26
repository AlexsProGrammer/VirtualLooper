/*
  ==============================================================================

    InputController.cpp
    Created: 25 Jan 2026
    Author:  VirtualLooper Agent

  ==============================================================================
*/

#include "InputController.h"

#include "../KeybindingManager.h"
#include "../MainComponent.h"
#include "../UI/MenuStateManager.h"  // For access to enums

InputController::InputController(MainComponent& mainComp)
    : mainComponent(mainComp) {
  // Setup hold detector logic
  shortHoldDetector.onShortPress = [this](const juce::KeyPress& key,
                                          double duration) {
    int keyCode = key.getKeyCode();

    switch (keyCode) {
      case KeybindingManager::inputEdit:
        mainComponent.headerComponent->buttonClicked(
            &mainComponent.headerComponent->getInputEditButton());
        break;

      case KeybindingManager::trackEdit:
        mainComponent.buttonClicked(&mainComponent.headerComponent->getTrackEditButton());
        break;

      case KeybindingManager::menuButton:
        mainComponent.buttonClicked(&mainComponent.headerComponent->getMenuButtonLeft());
        break;

      case KeybindingManager::loopMenuButton:
        mainComponent.buttonClicked(&mainComponent.headerComponent->getTrackButtonLeft());
        break;

      case KeybindingManager::enterMenuButton:
        mainComponent.buttonClicked(&mainComponent.headerComponent->getEnterButton());
        break;

      case KeybindingManager::exitMenuButton:
        mainComponent.buttonClicked(&mainComponent.headerComponent->getExitButton());
        break;
    }
  };

  // Configure hold press handlers
  shortHoldDetector.onHoldPress = [this](const juce::KeyPress& key,
                                         double duration) {
    int keyCode = key.getKeyCode();

    // Trigger appropriate hold action based on command
    switch (keyCode) {
      case KeybindingManager::inputEdit:
        mainComponent.handleInputEditButtonHold();
        break;

      case KeybindingManager::trackEdit:
        mainComponent.handleTrackEditButtonHold();
        break;

      case KeybindingManager::menuButton:
        mainComponent.buttonClicked(&mainComponent.headerComponent->getMenuButtonLeft());
        break;

      case KeybindingManager::loopMenuButton:
        mainComponent.buttonClicked(&mainComponent.headerComponent->getTrackButtonLeft());
        break;

      case KeybindingManager::enterMenuButton:
        mainComponent.buttonClicked(&mainComponent.headerComponent->getEnterButton());
        break;

      case KeybindingManager::exitMenuButton:
        mainComponent.buttonClicked(&mainComponent.headerComponent->getExitButton());
        break;
    }
  };
}

InputController::~InputController() {}

void InputController::setHoldTime(double seconds) {
  shortHoldDetector.setHoldTimeSeconds(seconds);
}

// Key handling
bool InputController::keyPressed(const juce::KeyPress& key,
                                 juce::Component* originatingComponent) {
  // First check if it's one of our known commands
  auto* kb = mainComponent.getKeybindingManager();
  if (!kb) return false;

  auto cmdID = kb->getCommandForKeyPress(key);
  if (cmdID != 0) {
    // We'll use our own logic to determine if this is a keyDown event
    juce::ApplicationCommandTarget::InvocationInfo info(cmdID);
    info.isKeyDown = true;

    // Perform via keybinding manager or directly
    kb->perform(info);

    // For main component keys also handle with shortHoldDetector
    if (cmdID == KeybindingManager::inputEdit ||
        cmdID == KeybindingManager::trackEdit ||
        cmdID == KeybindingManager::menuButton ||
        cmdID == KeybindingManager::loopMenuButton ||
        cmdID == KeybindingManager::enterMenuButton ||
        cmdID == KeybindingManager::exitMenuButton) {
      shortHoldDetector.handleKeyDown(key);
    }

    return true;
  }

  return false;
}

bool InputController::keyStateChanged(
    bool isKeyDown, juce::Component* /*originatingComponent*/) {
  // When keys are released, check if they were any of our tracked keys
  if (!isKeyDown) {
    auto* kb = mainComponent.getKeybindingManager();
    if (!kb) return false;

    // Check for main component keys
    auto checkKeyUp = [this, kb](int keyCode, const juce::String& name) {
      if (!juce::KeyPress::isKeyCurrentlyDown(keyCode)) {
        juce::KeyPress key(keyCode);
        shortHoldDetector.handleKeyUp(key);

        // Also trigger command release
        auto cmdID = kb->getCommandForKeyPress(key);
        if (cmdID != 0) {
          juce::ApplicationCommandTarget::InvocationInfo info(cmdID);
          info.isKeyDown = false;
          kb->perform(info);
        }
      }
    };

    // Check the global keys
    checkKeyUp(
        KeybindingManager::getDefaultKeyPress(KeybindingManager::inputEdit)
            .getKeyCode(),
        "Input Edit");
    checkKeyUp(
        KeybindingManager::getDefaultKeyPress(KeybindingManager::trackEdit)
            .getKeyCode(),
        "Track Edit");
    checkKeyUp(
        KeybindingManager::getDefaultKeyPress(KeybindingManager::menuButton)
            .getKeyCode(),
        "Menu");

    // Check each track's keys (logic copied from MainComponent)
    // Note: NUM_LOOP_TRACKS is constant in MainComponent, we access it via
    // MainComponent::NUM_LOOP_TRACKS
    const int numTracks =
        5;  // Hardcoded or exposed? MainComponent::NUM_LOOP_TRACKS is private
            // static.
    // We need to verify if we can access it. It's a static const int inside
    // MainComponent private section. Since InputController is a friend, we CAN
    // access it.

    for (int i = 0; i < MainComponent::NUM_LOOP_TRACKS; i++) {
      int editKey =
          KeybindingManager::getDefaultKeyPress(
              (KeybindingManager::CommandIDs)(KeybindingManager::track1Edit +
                                              (i * 16)))
              .getKeyCode();

      int fxKey =
          KeybindingManager::getDefaultKeyPress(
              (KeybindingManager::CommandIDs)(KeybindingManager::track1FX +
                                              (i * 16)))
              .getKeyCode();

      int loopKey =
          KeybindingManager::getDefaultKeyPress(
              (KeybindingManager::CommandIDs)(KeybindingManager::track1Loop +
                                              (i * 16)))
              .getKeyCode();

      int stopKey =
          KeybindingManager::getDefaultKeyPress(
              (KeybindingManager::CommandIDs)(KeybindingManager::track1Stop +
                                              (i * 16)))
              .getKeyCode();

      int undoKey =
          KeybindingManager::getDefaultKeyPress(
              (KeybindingManager::CommandIDs)(KeybindingManager::track1Undo +
                                              (i * 16)))
              .getKeyCode();

      checkKeyUp(editKey, "Track " + juce::String(i + 1) + " Edit");
      checkKeyUp(fxKey, "Track " + juce::String(i + 1) + " FX");
      checkKeyUp(loopKey, "Track " + juce::String(i + 1) + " Loop");
      checkKeyUp(stopKey, "Track " + juce::String(i + 1) + " Stop");
      checkKeyUp(undoKey, "Track " + juce::String(i + 1) + " Undo");
    }
  }
  return false;
}

// Handlers moved from MainComponent
void InputController::handleInputEditAction(bool isKeyDown) {
  if (isKeyDown) {
    mainComponent.headerComponent->getIsInputEditButtonBeingHeld() = true;
    mainComponent.headerComponent->getInputEditButtonMouseDownTime() =
        juce::Time::getMillisecondCounterHiRes();
    shortHoldDetector.handleKeyDown(
        juce::KeyPress(KeybindingManager::inputEdit));
    mainComponent.repaint();
  } else {
    shortHoldDetector.handleKeyUp(juce::KeyPress(KeybindingManager::inputEdit));
    mainComponent.headerComponent->getIsInputEditButtonBeingHeld() = false;
    mainComponent.repaint();
  }
}

void InputController::handleTrackEditAction(bool isKeyDown) {
  if (isKeyDown) {
    mainComponent.headerComponent->setIsTrackEditButtonBeingHeld(true);
    mainComponent.headerComponent->setTrackEditButtonMouseDownTime(
        juce::Time::getMillisecondCounterHiRes());
    shortHoldDetector.handleKeyDown(
        juce::KeyPress(KeybindingManager::trackEdit));
    mainComponent.repaint();
  } else {
    shortHoldDetector.handleKeyUp(juce::KeyPress(KeybindingManager::trackEdit));
    mainComponent.headerComponent->setIsTrackEditButtonBeingHeld(false);
    mainComponent.repaint();
  }
}

void InputController::handleMenuAction(bool isKeyDown) {
  if (isKeyDown) mainComponent.buttonClicked(&mainComponent.headerComponent->getMenuButtonLeft());
}

void InputController::handleLoopMenuAction(bool isKeyDown) {
  if (isKeyDown) mainComponent.buttonClicked(&mainComponent.headerComponent->getTrackButtonLeft());
}

void InputController::handleEnterAction(bool isKeyDown) {
  if (isKeyDown) mainComponent.buttonClicked(&mainComponent.headerComponent->getEnterButton());
}

void InputController::handleExitAction(bool isKeyDown) {
  if (isKeyDown) mainComponent.buttonClicked(&mainComponent.headerComponent->getExitButton());
}

// FX Inc/Dec handlers
void InputController::handleInputFXIncAction(bool isKeyDown) {
  if (isKeyDown) {
    using MM = MenuStateManager::MenuMode;
    auto& menu = mainComponent.menuState;
    bool validMode = (menu.currentMode == MM::InputFxList ||
                      menu.currentMode == MM::InputFxEdit ||
                      menu.currentMode == MM::InputFxParamValue);
    if (validMode) adjustEffectParameterValue(true, true);
  }
}

void InputController::handleInputFXDecAction(bool isKeyDown) {
  if (isKeyDown) {
    using MM = MenuStateManager::MenuMode;
    auto& menu = mainComponent.menuState;
    bool validMode = (menu.currentMode == MM::InputFxList ||
                      menu.currentMode == MM::InputFxEdit ||
                      menu.currentMode == MM::InputFxParamValue);
    if (validMode) adjustEffectParameterValue(true, false);
  }
}

void InputController::handleTrackFXIncAction(bool isKeyDown) {
  if (isKeyDown) {
    using MM = MenuStateManager::MenuMode;
    auto& menu = mainComponent.menuState;
    bool validMode = (menu.currentMode == MM::TrackFxList ||
                      menu.currentMode == MM::TrackFxEdit ||
                      menu.currentMode == MM::TrackFxParamValue);
    if (validMode) adjustEffectParameterValue(false, true);
  }
}

void InputController::handleTrackFXDecAction(bool isKeyDown) {
  if (isKeyDown) {
    using MM = MenuStateManager::MenuMode;
    auto& menu = mainComponent.menuState;
    bool validMode = (menu.currentMode == MM::TrackFxList ||
                      menu.currentMode == MM::TrackFxEdit ||
                      menu.currentMode == MM::TrackFxParamValue);
    if (validMode) adjustEffectParameterValue(false, false);
  }
}

void InputController::adjustEffectParameterValue(bool isInputFX,
                                                 bool increment) {
  // Need access to MainComponent internal methods or replicate logic.
  // The exact logic was provided in MainComponent.cpp. I will check
  // MainComponent.cpp again. Actually, I can replicate the logic since it
  // mostly uses menuState and audioEngine which are members of MainComponent
  // that I can access.

  // Replicating logic from MainComponent::adjustEffectParameterValue

  auto& menu = mainComponent.menuState;
  auto& audioEngine = mainComponent.audioEngine;

  juce::String effectName;

  if (isInputFX) {
    if (menu.inputEffects.isEmpty() ||
        menu.currentEffectIndex >= menu.inputEffects.size())
      return;
    effectName = menu.inputEffects[menu.currentEffectIndex];
  } else {
    effectName = menu.getCurrentEffectName();
    if (effectName.isEmpty()) return;
  }

  int mainParamIndex = menu.getMainParameterIndex(effectName, isInputFX);
  if (mainParamIndex < 0) return;

  auto paramInfo = menu.getEffectInfo(effectName)
                       .parameters[static_cast<size_t>(mainParamIndex)];
  float currentValue;

  if (isInputFX) {
    currentValue = menu.getEffectParams(effectName, true)
                       .params[static_cast<size_t>(mainParamIndex)];
  } else {
    int currentEditingTrack = menu.getCurrentEditingTrack();
    if (currentEditingTrack >= 0) {
      currentValue = menu.getEffectParams(effectName, false)
                         .params[static_cast<size_t>(mainParamIndex)];
    } else {
      currentValue = menu.getEffectParams(effectName, false)
                         .params[static_cast<size_t>(mainParamIndex)];
    }
  }

  float newValue = currentValue;
  if (paramInfo.type == MenuStateManager::ParamType::Enum) {
    int numOptions = paramInfo.enumValues.size();
    if (numOptions <= 0) return;

    int currentEnumIndex;
    if (isInputFX) {
      currentEnumIndex = static_cast<int>(
          audioEngine.getNamedEffectParameter(effectName, mainParamIndex) *
              (numOptions - 1) +
          0.5f);
    } else {
      int trackIndex = menu.getCurrentEditingTrack();
      if (trackIndex >= 0) {
        currentEnumIndex =
            static_cast<int>(audioEngine.getTrackNamedEffectParameter(
                                 trackIndex, effectName, mainParamIndex) *
                                 (numOptions - 1) +
                             0.5f);
      } else {
        float val = menu.getEffectMainParamValue(effectName, isInputFX);
        currentEnumIndex = static_cast<int>(val);  // approximate
      }
    }
    currentEnumIndex = juce::jlimit(0, numOptions - 1, currentEnumIndex);

    int newEnumIndex;
    if (increment) {
      newEnumIndex = (currentEnumIndex + 1) % numOptions;
    } else {
      newEnumIndex =
          (currentEnumIndex > 0) ? currentEnumIndex - 1 : numOptions - 1;
    }

    if (numOptions > 1) {
      newValue =
          static_cast<float>(newEnumIndex) / static_cast<float>(numOptions - 1);
    } else {
      newValue = 0.0f;
    }
  } else if (paramInfo.type == MenuStateManager::ParamType::Boolean) {
    newValue = (currentValue >= 0.5f) ? 0.0f : 1.0f;
  } else {
    float step = 0.05f;
    newValue =
        juce::jlimit(0.0f, 1.0f, currentValue + (increment ? step : -step));
  }

  if (isInputFX) {
    mainComponent.headerComponent->getInputFxKnob().setValue(
        newValue, juce::sendNotificationAsync);
    menu.setEffectMainParamValue(effectName, true, newValue);
    audioEngine.setNamedEffectParameter(effectName, mainParamIndex, newValue);
  } else {
    mainComponent.headerComponent->getTrackFxKnob().setValue(newValue, juce::sendNotificationAsync);
    int currentEditingTrack = menu.getCurrentEditingTrack();

    if (mainComponent.isCurrentTrackEffectInEditMode() &&
        currentEditingTrack >= 0) {
      menu.setTrackSpecificParams(currentEditingTrack, effectName,
                                  mainParamIndex, newValue);
      audioEngine.setTrackNamedEffectParameter(currentEditingTrack, effectName,
                                               mainParamIndex, newValue);
    } else {
      for (int trackIndex = 0; trackIndex < MainComponent::NUM_LOOP_TRACKS;
           ++trackIndex) {
        if (menu.paramsActuallyDifferFromMaster(trackIndex, effectName))
          continue;
        audioEngine.setTrackNamedEffectParameter(trackIndex, effectName,
                                                 mainParamIndex, newValue);
      }
      menu.setEffectMainParamValue(effectName, false, newValue);
    }
  }

  mainComponent.headerComponent->getDisplayBox().setText(mainComponent.getDisplayText());
}

// Volume Controls
void InputController::handleInputVolumeIncAction(bool isKeyDown) {
  if (!isKeyDown) return;
  double val = mainComponent.headerComponent->getInputVolumeKnob().getValue();
  mainComponent.headerComponent->getInputVolumeKnob().setValue(
      val + 0.05, juce::sendNotificationAsync);
}

void InputController::handleInputVolumeDecAction(bool isKeyDown) {
  if (!isKeyDown) return;
  double val = mainComponent.headerComponent->getInputVolumeKnob().getValue();
  mainComponent.headerComponent->getInputVolumeKnob().setValue(
      val - 0.05, juce::sendNotificationAsync);
}

void InputController::handleRouteVolumeIncAction(bool isKeyDown) {
  if (!isKeyDown) return;
  double val = mainComponent.headerComponent->getInputRouteKnob().getValue();
  mainComponent.headerComponent->getInputRouteKnob().setValue(val + 0.05,
                                        juce::sendNotificationAsync);
}

void InputController::handleRouteVolumeDecAction(bool isKeyDown) {
  if (!isKeyDown) return;
  double val = mainComponent.headerComponent->getInputRouteKnob().getValue();
  mainComponent.headerComponent->getInputRouteKnob().setValue(val - 0.05,
                                        juce::sendNotificationAsync);
}

void InputController::handleOutputVolumeIncAction(bool isKeyDown) {
  if (!isKeyDown) return;
  double val = mainComponent.headerComponent->getOutputLevelKnob().getValue();
  mainComponent.headerComponent->getOutputLevelKnob().setValue(
      val + 0.05, juce::sendNotificationAsync);
}

void InputController::handleOutputVolumeDecAction(bool isKeyDown) {
  if (!isKeyDown) return;
  double val = mainComponent.headerComponent->getOutputLevelKnob().getValue();
  mainComponent.headerComponent->getOutputLevelKnob().setValue(
      val - 0.05, juce::sendNotificationAsync);
}

void InputController::handleValueIncAction(bool isKeyDown) {
  if (isKeyDown) {
    using MM = MenuStateManager::MenuMode;
    auto& menu = mainComponent.menuState;

    bool validMode = (menu.currentMode == MM::InputFxList ||
                      menu.currentMode == MM::InputFxEdit ||
                      menu.currentMode == MM::InputFxParamValue ||
                      menu.currentMode == MM::TrackFxList ||
                      menu.currentMode == MM::TrackFxEdit ||
                      menu.currentMode == MM::TrackFxParamValue);
    if (validMode) {
      bool isInputFX = (menu.currentMode == MM::InputFxList ||
                        menu.currentMode == MM::InputFxEdit ||
                        menu.currentMode == MM::InputFxParamValue);
      adjustMenuEffectParameterValue(isInputFX, true);
    }
  }
}

void InputController::handleValueDecAction(bool isKeyDown) {
  if (isKeyDown) {
    using MM = MenuStateManager::MenuMode;
    auto& menu = mainComponent.menuState;

    bool validMode = (menu.currentMode == MM::InputFxList ||
                      menu.currentMode == MM::InputFxEdit ||
                      menu.currentMode == MM::InputFxParamValue ||
                      menu.currentMode == MM::TrackFxList ||
                      menu.currentMode == MM::TrackFxEdit ||
                      menu.currentMode == MM::TrackFxParamValue);
    if (validMode) {
      bool isInputFX = (menu.currentMode == MM::InputFxList ||
                        menu.currentMode == MM::InputFxEdit ||
                        menu.currentMode == MM::InputFxParamValue);
      adjustMenuEffectParameterValue(isInputFX, false);
    }
  }
}

void InputController::adjustMenuEffectParameterValue(bool /*isInputFX*/,
                                                     bool increment) {
  // Replicating logic from MainComponent::adjustMenuEffectParameterValue
  auto& menu = mainComponent.menuState;
  using MM = MenuStateManager::MenuMode;
  auto& audioEngine = mainComponent.audioEngine;

  switch (menu.currentMode) {
    case MM::InputFxList:
    case MM::TrackFxList: {
      int direction = increment ? +1 : -1;
      menu.scrollEffectList(direction);

      auto effectName = menu.getCurrentEffectName();
      bool isCurrentInputFx = (menu.currentMode == MM::InputFxList);

      if (!effectName.isEmpty() &&
          menu.effectHasMainParameter(effectName, isCurrentInputFx)) {
        float mainValue =
            menu.getEffectMainParamValue(effectName, isCurrentInputFx);
        mainComponent.updateMainParameterKnob(effectName, isCurrentInputFx,
                                              mainValue);
      }
      break;
    }
    case MM::InputFxEdit:
    case MM::TrackFxEdit: {
      int direction = increment ? +1 : -1;
      int oldParamIndex = menu.currentParamIndex;
      menu.scrollEffectParams(direction);

      if (oldParamIndex != menu.currentParamIndex) {
        auto effectName = menu.getCurrentEffectName();
        bool isCurrentInputFx = (menu.currentMode == MM::InputFxEdit);
        if (!effectName.isEmpty()) {
          float val = menu.getEffectParams(effectName, isCurrentInputFx)
                          .params[static_cast<size_t>(menu.currentParamIndex)];
          mainComponent.headerComponent->getValueKnob().setValue(val, juce::dontSendNotification);
          mainComponent.updateMainParameterKnob(effectName, isCurrentInputFx,
                                                val);
        }
      }
      break;
    }
    case MM::InputFxParamValue:
    case MM::TrackFxParamValue: {
      auto paramInfo = menu.getCurrentParameterInfo();
      auto effectName = menu.getCurrentEffectName();
      if (effectName.isEmpty()) return;

      bool isCurrentInputFx = (menu.currentMode == MM::InputFxParamValue);
      auto& params = menu.getEffectParamsMutable(effectName, isCurrentInputFx);
      float currentValue =
          params.params[static_cast<size_t>(menu.currentParamIndex)];
      float newValue = currentValue;

      if (paramInfo.type == MenuStateManager::ParamType::Enum) {
        int numEnumValues = paramInfo.enumValues.size();
        if (numEnumValues <= 0) return;
        int currentIndex = static_cast<int>(currentValue);
        if (currentIndex >= numEnumValues) currentIndex = numEnumValues - 1;

        int direction = increment ? +1 : -1;
        int newIndex =
            (currentIndex + direction + numEnumValues) % numEnumValues;
        newValue = static_cast<float>(newIndex);
      } else if (paramInfo.type == MenuStateManager::ParamType::Boolean) {
        newValue = (currentValue >= 0.5f) ? 0.0f : 1.0f;
      } else {
        float step = 0.05f;
        float delta = increment ? step : -step;
        newValue = juce::jlimit(0.0f, 1.0f, currentValue + delta);
      }

      if (isCurrentInputFx) {
        audioEngine.setNamedEffectParameter(effectName, menu.currentParamIndex,
                                            newValue);
      } else {
        int currentEditingTrack = menu.getCurrentEditingTrack();
        if (currentEditingTrack >= 0) {
          audioEngine.setTrackNamedEffectParameter(
              currentEditingTrack, effectName, menu.currentParamIndex,
              newValue);
        } else {
          for (int trackIndex = 0; trackIndex < MainComponent::NUM_LOOP_TRACKS;
               ++trackIndex) {
            if (menu.paramsActuallyDifferFromMaster(trackIndex, effectName))
              continue;
            // Set param for track (audio engine checks compatibility)
            audioEngine.setTrackNamedEffectParameter(
                trackIndex, effectName, menu.currentParamIndex, newValue);
          }
        }
      }

      // Update local menu state
      params.params[static_cast<size_t>(menu.currentParamIndex)] = newValue;

      // Visual updates
      mainComponent.headerComponent->getValueKnob().setValue(newValue, juce::dontSendNotification);
      mainComponent.updateMainParameterKnob(effectName, isCurrentInputFx,
                                            newValue);
      break;
    }
    case MM::SettingsCategories:
    case MM::SettingsList:
    case MM::SettingsValue:
    case MM::TrackSettings:
    case MM::TrackSettingsValue:
      // Settings menu value adjustment logic if relevant?
      // For now, break.
      break;
    case MM::None:
      // No menu active, no action needed
      break;
    default:
      break;
  }
  mainComponent.headerComponent->getDisplayBox().setText(mainComponent.getDisplayText());
}

void InputController::handleSettingsMenuAction(bool isKeyDown) {
  // Was mostly placeholder, but if needed:
  if (isKeyDown &&
      mainComponent.menuState.currentMode != MenuStateManager::MenuMode::None) {
    // Maybe shortcut to settings?
  }
}

void InputController::handleTrackSettingsAction(bool /*isKeyDown*/) {
  // Placeholder
}
