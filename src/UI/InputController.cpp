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
#include "../UI/HeaderComponent.h"
#include "../UI/MenuStateManager.h"

InputController::InputController(MainComponent& mainComp)
    : mainComponent(mainComp) {
  // Short-press callbacks (triggered on release only if hold has not fired)
  shortHoldDetector.onShortPress = [this](const juce::KeyPress& key,
                                          double /*duration*/) {
    const int cmdId = key.getKeyCode();
    switch (cmdId) {
      case KeybindingManager::inputEdit:
        performInputFxToggle();
        break;
      case KeybindingManager::trackEdit:
        performTrackFxToggle();
        break;
      case KeybindingManager::menuButton:
        performMenuAction();
        break;
      case KeybindingManager::loopMenuButton:
        performLoopMenuAction();
        break;
      case KeybindingManager::enterMenuButton:
        performEnterAction();
        break;
      case KeybindingManager::exitMenuButton:
        performExitAction();
        break;
      default:
        break;
    }
  };

  // Hold callbacks (triggered immediately when threshold is reached - M8)
  shortHoldDetector.onHoldPress = [this](const juce::KeyPress& key,
                                         double /*duration*/) {
    const int cmdId = key.getKeyCode();
    switch (cmdId) {
      case KeybindingManager::inputEdit:
        performInputEditMenu();
        break;
      case KeybindingManager::trackEdit:
        performTrackEditMenu();
        break;
      case KeybindingManager::menuButton:
        performMenuAction();
        break;
      case KeybindingManager::loopMenuButton:
        performLoopMenuAction();
        break;
      case KeybindingManager::enterMenuButton:
        performEnterAction();
        break;
      case KeybindingManager::exitMenuButton:
        performExitAction();
        break;
      default:
        break;
    }
  };
}

InputController::~InputController() { clearPressedKeys(); }

void InputController::setHoldTime(double seconds) {
  shortHoldDetector.setHoldTimeSeconds(seconds);
}

bool InputController::isTextEditorFocused() const {
  if (auto* focused = juce::Component::getCurrentlyFocusedComponent())
    return dynamic_cast<juce::TextEditor*>(focused) != nullptr;
  return false;
}

bool InputController::isKeyTracked(int keyCode) const {
  for (const auto& entry : pressedKeys) {
    if (entry.keyCode == keyCode) return true;
  }
  return false;
}

void InputController::clearPressedKeys() {
  pressedKeys.clear();
  shortHoldDetector.clearActiveKeys();
}

void InputController::dispatch(const VirtualLooper::LooperAction& action) {
  using VirtualLooper::ActionId;
  using Phase = VirtualLooper::LooperAction::Phase;

  switch (action.id) {
    case ActionId::StartStopAll:
      if (action.phase == Phase::Press) mainComponent.toggleStartStopAll();
      break;
    case ActionId::TapTempo:
      if (action.phase == Phase::Press) mainComponent.handleTapTempo();
      break;
    case ActionId::MetronomeToggle:
      if (action.phase == Phase::Press) mainComponent.toggleMetronome();
      break;
    case ActionId::Panic:
      if (action.phase == Phase::Press) mainComponent.triggerPanic();
      break;
    case ActionId::SaveProject:
      if (action.phase == Phase::Press) mainComponent.saveCurrentProject();
      break;
    case ActionId::SaveProjectAs:
      if (action.phase == Phase::Press) mainComponent.saveProjectAs();
      break;
    case ActionId::OpenProject:
      if (action.phase == Phase::Press) mainComponent.openProjectDialog();
      break;
    case ActionId::UndoLast:
      if (action.phase == Phase::Press) mainComponent.undoLastAction();
      break;
    case ActionId::RedoLast:
      if (action.phase == Phase::Press) mainComponent.redoLastAction();
      break;
    case ActionId::ShowShortcuts:
      if (action.phase == Phase::Press) mainComponent.showShortcutsOverview();
      break;
    case ActionId::TrackMute:
      if (action.phase == Phase::Press && action.index >= 0)
        mainComponent.toggleTrackMute(action.index);
      break;
    case ActionId::InputFxSlot:
      mainComponent.handleFxSlotAction(true, action.index,
                                       action.phase == Phase::Press);
      break;
    case ActionId::TrackFxSlot:
      mainComponent.handleFxSlotAction(false, action.index,
                                       action.phase == Phase::Press);
      break;
    default:
      break;
  }
}

// Key handling (H21: track actual pressed keyCode -> commandID)
bool InputController::keyPressed(const juce::KeyPress& key,
                                 juce::Component* /*originatingComponent*/) {
  // Never steal keystrokes while typing into a text editor (A3)
  if (isTextEditorFocused()) return false;

  auto* kb = mainComponent.getKeybindingManager();
  if (!kb) return false;

  const auto cmdID = kb->getCommandForKeyPress(key);
  if (cmdID == 0) return false;

  const int keyCode = key.getKeyCode();
  const bool alreadyDown = isKeyTracked(keyCode);

  // Ignore automatic key repeat except for value and volume keys (A1)
  if (alreadyDown && !KeybindingManager::isRepeatableCommand(cmdID))
    return true;

  if (!alreadyDown) {
    pressedKeys.push_back({keyCode, cmdID});
  }

  juce::ApplicationCommandTarget::InvocationInfo info(cmdID);
  info.isKeyDown = true;
  return kb->perform(info);
}

bool InputController::keyStateChanged(
    bool /*isKeyDown*/, juce::Component* /*originatingComponent*/) {
  auto* kb = mainComponent.getKeybindingManager();
  if (!kb || pressedKeys.empty()) return false;

  std::vector<juce::CommandID> releasedCommands;
  for (auto it = pressedKeys.begin(); it != pressedKeys.end();) {
    if (!juce::KeyPress::isKeyCurrentlyDown(it->keyCode)) {
      releasedCommands.push_back(it->commandID);
      it = pressedKeys.erase(it);
    } else {
      ++it;
    }
  }

  for (auto cmdID : releasedCommands) {
    juce::ApplicationCommandTarget::InvocationInfo info(cmdID);
    info.isKeyDown = false;
    kb->perform(info);
  }

  return !releasedCommands.empty();
}

// Handlers
void InputController::handleInputEditAction(bool isKeyDown) {
  if (isKeyDown) {
    shortHoldDetector.handleKeyDown(
        juce::KeyPress(KeybindingManager::inputEdit));
  } else {
    shortHoldDetector.handleKeyUp(juce::KeyPress(KeybindingManager::inputEdit));
  }
}

void InputController::handleTrackEditAction(bool isKeyDown) {
  if (isKeyDown) {
    shortHoldDetector.handleKeyDown(
        juce::KeyPress(KeybindingManager::trackEdit));
  } else {
    shortHoldDetector.handleKeyUp(juce::KeyPress(KeybindingManager::trackEdit));
  }
}

void InputController::handleMenuAction(bool isKeyDown) {
  if (isKeyDown)
    mainComponent.buttonClicked(
        &mainComponent.getHeaderComponent()->getMenuButtonLeft());
}

void InputController::handleLoopMenuAction(bool isKeyDown) {
  if (isKeyDown)
    mainComponent.buttonClicked(
        &mainComponent.getHeaderComponent()->getTrackButtonLeft());
}

void InputController::handleEnterAction(bool isKeyDown) {
  if (isKeyDown)
    mainComponent.buttonClicked(
        &mainComponent.getHeaderComponent()->getEnterButton());
}

void InputController::handleExitAction(bool isKeyDown) {
  if (isKeyDown)
    mainComponent.buttonClicked(
        &mainComponent.getHeaderComponent()->getExitButton());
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

  auto paramInfo = menu.getEffectInfo(effectName).parameters[mainParamIndex];
  float currentValue =
      menu.getEffectParams(effectName, isInputFX).params[mainParamIndex];

  const int fxIdx =
      VirtualLooper::EffectSpecRegistry::findEffectIndex(effectName);
  const auto* spec = VirtualLooper::EffectSpecRegistry::instance().getParamSpec(
      static_cast<size_t>(fxIdx >= 0 ? fxIdx : 0),
      static_cast<size_t>(mainParamIndex));

  float newValue = currentValue;
  float newEngineValue = currentValue;
  if (paramInfo.type == MenuStateManager::ParamType::Enum) {
    int numOptions = paramInfo.enumValues.size();
    if (numOptions <= 0) return;

    int currentEnumIndex;
    if (isInputFX) {
      currentEnumIndex = juce::roundToInt(
          audioEngine.getNamedEffectParameter(effectName, mainParamIndex));
    } else {
      int trackIndex = menu.getCurrentEditingTrack();
      if (trackIndex >= 0) {
        currentEnumIndex = juce::roundToInt(
            audioEngine.getTrackNamedEffectParameter(trackIndex, effectName,
                                                     mainParamIndex));
      } else {
        currentEnumIndex = juce::roundToInt(
            menu.getEffectMainParamValue(effectName, isInputFX));
      }
    }
    const int delta = increment ? 1 : -1;
    int newEnumIndex = (spec != nullptr)
                           ? juce::roundToInt(spec->stepReal(
                                 static_cast<float>(currentEnumIndex), delta,
                                 true))
                           : ((juce::jlimit(0, numOptions - 1,
                                            currentEnumIndex) +
                               delta + numOptions) %
                              numOptions);
    newValue = static_cast<float>(newEnumIndex);
    newEngineValue = static_cast<float>(newEnumIndex);
  } else if (paramInfo.type == MenuStateManager::ParamType::Boolean) {
    newValue = (currentValue >= 0.5f) ? 0.0f : 1.0f;
    newEngineValue = newValue;
  } else {
    float step = 0.05f;
    newValue =
        juce::jlimit(0.0f, 1.0f, currentValue + (increment ? step : -step));
    newEngineValue =
        (spec != nullptr) ? spec->fromNormalised(newValue) : newValue;
  }

  const float knobVis =
      (paramInfo.type == MenuStateManager::ParamType::Enum && spec != nullptr)
          ? spec->toNormalised(newValue)
          : newValue;

  if (isInputFX) {
    mainComponent.getHeaderComponent()->getInputFxKnob().setValue(
        knobVis, juce::dontSendNotification);
    menu.setEffectMainParamValue(effectName, true, newValue);
    audioEngine.setNamedEffectParameter(effectName, mainParamIndex,
                                        newEngineValue);
  } else {
    mainComponent.getHeaderComponent()->getTrackFxKnob().setValue(
        knobVis, juce::dontSendNotification);
    int currentEditingTrack = menu.getCurrentEditingTrack();

    if (mainComponent.isCurrentTrackEffectInEditMode() &&
        currentEditingTrack >= 0) {
      menu.setTrackSpecificParams(currentEditingTrack, effectName,
                                  mainParamIndex, newValue);
      audioEngine.setTrackNamedEffectParameter(currentEditingTrack, effectName,
                                               mainParamIndex, newEngineValue);
    } else {
      for (int trackIndex = 0; trackIndex < MainComponent::NUM_LOOP_TRACKS;
           ++trackIndex) {
        if (menu.paramsActuallyDifferFromMaster(trackIndex, effectName))
          continue;
        audioEngine.setTrackNamedEffectParameter(trackIndex, effectName,
                                                 mainParamIndex,
                                                 newEngineValue);
      }
      menu.setEffectMainParamValue(effectName, false, newValue);
    }
  }

  mainComponent.getHeaderComponent()->updateDisplay();
}

// Volume Controls
void InputController::handleInputVolumeIncAction(bool isKeyDown) {
  if (!isKeyDown) return;
  auto& slider = mainComponent.getHeaderComponent()->getInputVolumeSlider();
  slider.setValue(slider.getValue() + 0.05, juce::sendNotificationAsync);
}

void InputController::handleInputVolumeDecAction(bool isKeyDown) {
  if (!isKeyDown) return;
  auto& slider = mainComponent.getHeaderComponent()->getInputVolumeSlider();
  slider.setValue(slider.getValue() - 0.05, juce::sendNotificationAsync);
}

void InputController::handleRouteVolumeIncAction(bool isKeyDown) {
  if (!isKeyDown) return;
  auto& slider = mainComponent.getHeaderComponent()->getInputRouteSlider();
  slider.setValue(slider.getValue() + 0.05, juce::sendNotificationAsync);
}

void InputController::handleRouteVolumeDecAction(bool isKeyDown) {
  if (!isKeyDown) return;
  auto& slider = mainComponent.getHeaderComponent()->getInputRouteSlider();
  slider.setValue(slider.getValue() - 0.05, juce::sendNotificationAsync);
}

void InputController::handleOutputVolumeIncAction(bool isKeyDown) {
  if (!isKeyDown) return;
  auto& slider = mainComponent.getHeaderComponent()->getOutputLevelSlider();
  slider.setValue(slider.getValue() + 0.05, juce::sendNotificationAsync);
}

void InputController::handleOutputVolumeDecAction(bool isKeyDown) {
  if (!isKeyDown) return;
  auto& slider = mainComponent.getHeaderComponent()->getOutputLevelSlider();
  slider.setValue(slider.getValue() - 0.05, juce::sendNotificationAsync);
}

void InputController::handleValueIncAction(bool isKeyDown) {
  if (!isKeyDown) return;
  using MM = MenuStateManager::MenuMode;
  auto& menu = mainComponent.menuState;

  if (menu.currentMode == MM::None) return;
  const bool isInputFX = (menu.currentMode == MM::InputFxList ||
                          menu.currentMode == MM::InputFxEdit ||
                          menu.currentMode == MM::InputFxParamValue);
  adjustMenuEffectParameterValue(isInputFX, true);
}

void InputController::handleValueDecAction(bool isKeyDown) {
  if (!isKeyDown) return;
  using MM = MenuStateManager::MenuMode;
  auto& menu = mainComponent.menuState;

  if (menu.currentMode == MM::None) return;
  const bool isInputFX = (menu.currentMode == MM::InputFxList ||
                          menu.currentMode == MM::InputFxEdit ||
                          menu.currentMode == MM::InputFxParamValue);
  adjustMenuEffectParameterValue(isInputFX, false);
}

void InputController::adjustMenuEffectParameterValue(bool /*isInputFX*/,
                                                     bool increment) {
  auto& menu = mainComponent.menuState;
  using MM = MenuStateManager::MenuMode;
  auto& audioEngine = mainComponent.audioEngine;
  const int direction = increment ? +1 : -1;

  switch (menu.currentMode) {
    case MM::InputFxList:
    case MM::TrackFxList: {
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
      int oldParamIndex = menu.currentParamIndex;
      menu.scrollEffectParams(direction);

      if (oldParamIndex != menu.currentParamIndex) {
        auto effectName = menu.getCurrentEffectName();
        bool isCurrentInputFx = (menu.currentMode == MM::InputFxEdit);
        if (!effectName.isEmpty()) {
          float val = menu.getEffectParams(effectName, isCurrentInputFx)
                          .params[menu.currentParamIndex];
          mainComponent.getHeaderComponent()->getValueKnob().setValue(
              val, juce::dontSendNotification);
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
      float currentValue = params.params[menu.currentParamIndex];
      float newValue = currentValue;

      if (paramInfo.type == MenuStateManager::ParamType::Enum) {
        int numEnumValues = paramInfo.enumValues.size();
        if (numEnumValues <= 0) return;
        int currentIndex = static_cast<int>(currentValue);
        if (currentIndex >= numEnumValues) currentIndex = numEnumValues - 1;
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

      const int fxIdx =
          VirtualLooper::EffectSpecRegistry::findEffectIndex(effectName);
      const auto* spec =
          VirtualLooper::EffectSpecRegistry::instance().getParamSpec(
              static_cast<size_t>(fxIdx >= 0 ? fxIdx : 0),
              static_cast<size_t>(menu.currentParamIndex));
      const float newEngineValue =
          (paramInfo.type == MenuStateManager::ParamType::Enum ||
           spec == nullptr)
              ? newValue
              : spec->fromNormalised(newValue);

      if (isCurrentInputFx) {
        audioEngine.setNamedEffectParameter(effectName, menu.currentParamIndex,
                                            newEngineValue);
      } else {
        int currentEditingTrack = menu.getCurrentEditingTrack();
        if (currentEditingTrack >= 0) {
          audioEngine.setTrackNamedEffectParameter(
              currentEditingTrack, effectName, menu.currentParamIndex,
              newEngineValue);
        } else {
          for (int trackIndex = 0; trackIndex < MainComponent::NUM_LOOP_TRACKS;
               ++trackIndex) {
            if (menu.paramsActuallyDifferFromMaster(trackIndex, effectName))
              continue;
            audioEngine.setTrackNamedEffectParameter(
                trackIndex, effectName, menu.currentParamIndex, newEngineValue);
          }
        }
      }

      params.params[menu.currentParamIndex] = newValue;

      mainComponent.getHeaderComponent()->getValueKnob().setValue(
          newValue, juce::dontSendNotification);
      if (menu.currentParamIndex ==
          menu.getMainParameterIndex(effectName, isCurrentInputFx)) {
        mainComponent.updateMainParameterKnob(effectName, isCurrentInputFx,
                                              newValue);
      }
      break;
    }

    // A4: Connect + and # with settings and track settings menus
    case MM::SettingsCategories:
      menu.scrollSettingsCategories(direction);
      break;
    case MM::SettingsList:
      menu.scrollSettingsList(direction);
      break;
    case MM::TrackSettings:
      menu.scrollTrackSettings(direction);
      break;
    case MM::SettingsValue:
    case MM::TrackSettingsValue: {
      if (auto* header = mainComponent.getHeaderComponent()) {
        auto& valueKnob = header->getValueKnob();
        const double step = 0.05;
        const double next = juce::jlimit(valueKnob.getMinimum(),
                                         valueKnob.getMaximum(),
                                         valueKnob.getValue() +
                                             (increment ? step : -step));
        valueKnob.setValue(next, juce::sendNotificationSync);
      }
      break;
    }

    default:
      break;
  }

  if (auto* header = mainComponent.getHeaderComponent())
    header->updateDisplay(mainComponent.getDisplayText());
}

void InputController::handleSettingsMenuAction(bool isKeyDown) {
  if (isKeyDown &&
      mainComponent.menuState.currentMode != MenuStateManager::MenuMode::None) {
    performMenuAction();
  }
}

void InputController::handleTrackSettingsAction(bool isKeyDown) {
  if (isKeyDown) performLoopMenuAction();
}

void InputController::performInputFxToggle() {
  auto& menu = mainComponent.menuState;
  auto& audioEngine = mainComponent.audioEngine;

  if (menu.currentMode == MenuStateManager::MenuMode::InputFxList ||
      menu.currentMode == MenuStateManager::MenuMode::InputFxEdit ||
      menu.currentMode == MenuStateManager::MenuMode::InputFxParamValue) {
    if (!menu.inputEffects.isEmpty()) {
      auto effectName = menu.inputEffects[menu.currentEffectIndex];
      bool isCurrentlyEnabled = audioEngine.isNamedEffectEnabled(effectName);
      audioEngine.enableNamedEffect(effectName, !isCurrentlyEnabled);

      if (auto* header = mainComponent.getHeaderComponent()) {
        header->updateEffectControls();
      }
    }
  }
}

void InputController::performTrackFxToggle() {
  auto& menu = mainComponent.menuState;
  if (menu.currentMode == MenuStateManager::MenuMode::TrackFxList ||
      menu.currentMode == MenuStateManager::MenuMode::TrackFxEdit ||
      menu.currentMode == MenuStateManager::MenuMode::TrackFxParamValue) {
    juce::String currentEffect = menu.getCurrentEffectName();
    if (!currentEffect.isEmpty()) {
      mainComponent.toggleTrackEffectEditMode(currentEffect);
      mainComponent.updateTrackCompatibilityForCurrentEffect();
    }
  }
}

void InputController::performMenuAction() {
  auto& menu = mainComponent.menuState;
  menu.currentMode = MenuStateManager::MenuMode::SettingsCategories;
  menu.currentSettingsCategoryIndex = menu.lastCurrentSettingsCategoryIndex;

  if (auto* header = mainComponent.getHeaderComponent()) {
    header->updateDisplay(mainComponent.getDisplayText());
  }

  mainComponent.updateEffectControls();
}

void InputController::performLoopMenuAction() {
  auto& menu = mainComponent.menuState;
  menu.currentMode = MenuStateManager::MenuMode::TrackSettings;
  menu.setCurrentEditingTrack(-1);
  menu.currentTrackSettingIndex = menu.lastCurrentTrackSettingIndex;

  if (auto* header = mainComponent.getHeaderComponent()) {
    header->updateDisplay(mainComponent.getDisplayText());
  }

  mainComponent.updateEffectControls();
}

void InputController::performEnterAction() {
  auto& menu = mainComponent.menuState;
  using MM = MenuStateManager::MenuMode;

  if (menu.currentMode == MM::InputFxList ||
      menu.currentMode == MM::TrackFxList) {
    menu.enterEffectEdit();
  } else if (menu.currentMode == MM::InputFxEdit ||
             menu.currentMode == MM::TrackFxEdit) {
    menu.enterParameterValueEdit();
  } else if (menu.currentMode == MM::InputFxParamValue ||
             menu.currentMode == MM::TrackFxParamValue ||
             menu.currentMode == MM::SettingsValue ||
             menu.currentMode == MM::TrackSettingsValue) {
    menu.confirmParameterValue();
  } else if (menu.currentMode == MM::SettingsList ||
             menu.currentMode == MM::TrackSettings) {
    menu.enterParameterValueEdit();
  } else if (menu.currentMode == MM::SettingsCategories) {
    menu.enterSettingsCategory();
  }

  if (auto* header = mainComponent.getHeaderComponent()) {
    header->updateDisplay(mainComponent.getDisplayText());
  }
}

void InputController::performExitAction() {
  auto& menu = mainComponent.menuState;

  if (menu.currentMode == MenuStateManager::MenuMode::InputFxParamValue ||
      menu.currentMode == MenuStateManager::MenuMode::TrackFxParamValue ||
      menu.currentMode == MenuStateManager::MenuMode::SettingsValue ||
      menu.currentMode == MenuStateManager::MenuMode::TrackSettingsValue) {
    menu.cancelParameterValue();
  } else {
    menu.exitMenu();
  }

  mainComponent.updateEffectControls();

  if (auto* header = mainComponent.getHeaderComponent()) {
    header->updateEffectControls();
    header->updateDisplay(mainComponent.getDisplayText());
  }
}

void InputController::performInputEditMenu() {
  auto& menu = mainComponent.menuState;

  if (menu.currentMode == MenuStateManager::MenuMode::InputFxList ||
      menu.currentMode == MenuStateManager::MenuMode::InputFxEdit ||
      menu.currentMode == MenuStateManager::MenuMode::InputFxParamValue) {
    return;
  }

  if (menu.currentMode == MenuStateManager::MenuMode::TrackFxList ||
      menu.currentMode == MenuStateManager::MenuMode::TrackFxEdit ||
      menu.currentMode == MenuStateManager::MenuMode::TrackFxParamValue) {
    menu.lastTrackEffectIndex = menu.currentEffectIndex;
  }

  menu.currentMode = MenuStateManager::MenuMode::InputFxList;
  menu.currentEffectIndex = menu.lastInputEffectIndex;

  menu.scrollEffectCallback = [this]() {
    if (auto* header = mainComponent.getHeaderComponent())
      header->updateEffectControls();
  };

  if (auto* header = mainComponent.getHeaderComponent()) {
    header->updateEffectControls();
    header->updateDisplay(mainComponent.getDisplayText());
  }
}

void InputController::performTrackEditMenu() {
  auto& menu = mainComponent.menuState;

  if (menu.currentMode == MenuStateManager::MenuMode::TrackFxList ||
      menu.currentMode == MenuStateManager::MenuMode::TrackFxEdit ||
      menu.currentMode == MenuStateManager::MenuMode::TrackFxParamValue) {
    return;
  }

  if (menu.currentMode == MenuStateManager::MenuMode::InputFxList ||
      menu.currentMode == MenuStateManager::MenuMode::InputFxEdit ||
      menu.currentMode == MenuStateManager::MenuMode::InputFxParamValue) {
    menu.lastInputEffectIndex = menu.currentEffectIndex;
  }

  menu.currentMode = MenuStateManager::MenuMode::TrackFxList;
  menu.currentEffectIndex = menu.lastTrackEffectIndex;

  menu.scrollEffectCallback = [this]() {
    auto& menuRef = mainComponent.menuState;
    juce::String currentEffect = menuRef.getCurrentEffectName();

    if (!currentEffect.isEmpty()) {
      mainComponent.trackEffectSelectionMode[currentEffect] = true;
    }

    if (auto* header = mainComponent.getHeaderComponent())
      header->updateEffectControls();
    mainComponent.updateTrackCompatibilityForCurrentEffect();
  };

  juce::String currentEffect = menu.getCurrentEffectName();
  if (!currentEffect.isEmpty()) {
    mainComponent.trackEffectSelectionMode[currentEffect] = true;
  }

  if (auto* header = mainComponent.getHeaderComponent()) {
    header->updateEffectControls();
    header->updateDisplay(mainComponent.getDisplayText());
  }

  mainComponent.updateTrackCompatibilityForCurrentEffect();
  mainComponent.statusChanged = true;
}
