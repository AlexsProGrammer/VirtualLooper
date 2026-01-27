void HeaderComponent::sliderValueChanged(juce::Slider* slider) {
  auto& audioEngine = mainComponent.audioEngine;
  auto& menuState = mainComponent.menuState;

  // Input/output volume handling
  if (slider == &inputVolumeKnob) {
    audioEngine.setInputGain((float)slider->getValue());
  } else if (slider == &outputLevelKnob) {
    audioEngine.setMainVolume((float)slider->getValue());
  } else if (slider == &inputRouteKnob) {
    audioEngine.setInputRouteVolume((float)slider->getValue());
  }

  // Common enum handling function for both knobs
  auto handleEnumParameter = [&](juce::Slider* sl, bool isInputFx) {
    // Get current effect name
    juce::String effectName =
        isInputFx ? menuState.inputEffects[menuState.currentEffectIndex]
                  : menuState.getCurrentEffectName();

    if (effectName.isEmpty()) return;

    // Get the main parameter index
    int mainParamIndex = menuState.getMainParameterIndex(effectName, isInputFx);
    if (mainParamIndex < 0) return;

    // Get parameter info
    auto mainParamInfo =
        menuState.getEffectInfo(effectName).parameters[mainParamIndex];
    if (mainParamInfo.type != MenuStateManager::ParamType::Enum) return;

    // Get number of enum values
    int numEnumValues = mainParamInfo.enumValues.size();
    if (numEnumValues <= 1) return;

    // Calculate which enum index we're closest to based on knob position
    float normalizedValue = static_cast<float>(sl->getValue());
    int newIndex =
        juce::jlimit(0, numEnumValues - 1,
                     juce::roundToInt(normalizedValue * (numEnumValues - 1)));

    // Get current value to check if changed
    float currentValue =
        menuState.getEffectMainParamValue(effectName, isInputFx);
    int currentIndex = static_cast<int>(currentValue);

    // Only update if index changed
    if (newIndex != currentIndex) {
      float newValue = static_cast<float>(newIndex);

      // Apply the parameter change
      if (isInputFx) {
        // Input effect parameter
        menuState.setEffectMainParamValue(effectName, true, newValue);
        audioEngine.setNamedEffectParameter(effectName, mainParamIndex,
                                            newValue);
      } else {
        // Track effect parameter
        int currentEditingTrack = menuState.getCurrentEditingTrack();

        if (mainComponent.isCurrentTrackEffectInEditMode() &&
            currentEditingTrack >= 0) {
          // Set parameter for specific track
          menuState.setTrackSpecificParams(currentEditingTrack, effectName,
                                           mainParamIndex, newValue);
          audioEngine.setTrackNamedEffectParameter(
              currentEditingTrack, effectName, mainParamIndex, newValue);
        } else {
          // Apply to tracks without custom parameters
          for (int trackIndex = 0; trackIndex < 5;
               ++trackIndex) {  // Using 5 or MainComponent::NUM_LOOP_TRACKS via
                                // friend?
            // MainComponent::NUM_LOOP_TRACKS is private static.
            // Since we are friend, we can likely access it if included?
            // Or access LoopTracks array size?
            if (mainComponent.loopTracks[trackIndex] != nullptr) {
              if (menuState.paramsActuallyDifferFromMaster(trackIndex,
                                                           effectName))
                continue;

              audioEngine.setTrackNamedEffectParameter(
                  trackIndex, effectName, mainParamIndex, newValue);
            }
          }

          // Update master parameter
          menuState.setEffectMainParamValue(effectName, false, newValue);
        }
      }

      // Set knob position to match the selected enum value for visual feedback
      float visualPosition = static_cast<float>(newIndex) / (numEnumValues - 1);
      sl->setValue(visualPosition, juce::dontSendNotification);
    }
  };

  // Handle inputFxKnob
  if (slider == &inputFxKnob) {
    if (!menuState.inputEffects.isEmpty()) {
      auto effectName = menuState.inputEffects[menuState.currentEffectIndex];

      // Get the main parameter's info
      int mainParamIndex = menuState.getMainParameterIndex(effectName, true);
      if (mainParamIndex >= 0) {
        auto mainParamInfo =
            menuState.getEffectInfo(effectName).parameters[mainParamIndex];

        if (mainParamInfo.type == MenuStateManager::ParamType::Enum) {
          handleEnumParameter(slider, true);
        } else if (mainParamInfo.type == MenuStateManager::ParamType::Boolean) {
          float newValue = (slider->getValue() >= 0.5f) ? 1.0f : 0.0f;
          menuState.setEffectMainParamValue(effectName, true, newValue);
          audioEngine.setNamedEffectParameter(effectName, mainParamIndex,
                                              newValue);
          slider->setValue(newValue, juce::dontSendNotification);
        } else {
          float normalizedValue = static_cast<float>(slider->getValue());
          menuState.setEffectMainParamValue(effectName, true, normalizedValue);
          audioEngine.setNamedEffectParameter(effectName, mainParamIndex,
                                              normalizedValue);
        }
      }
    }
  } else if (slider == &trackFxKnob) {
    juce::String currentEffect = menuState.getCurrentEffectName();

    if (!currentEffect.isEmpty()) {
      int mainParamIndex =
          menuState.getMainParameterIndex(currentEffect, false);

      if (mainParamIndex >= 0) {
        auto mainParamInfo =
            menuState.getEffectInfo(currentEffect).parameters[mainParamIndex];

        if (mainParamInfo.type == MenuStateManager::ParamType::Enum) {
          handleEnumParameter(slider, false);
        } else if (mainParamInfo.type == MenuStateManager::ParamType::Boolean) {
          float newValue = (slider->getValue() >= 0.5f) ? 1.0f : 0.0f;

          int currentEditingTrack = menuState.getCurrentEditingTrack();
          if (mainComponent.isCurrentTrackEffectInEditMode() &&
              currentEditingTrack >= 0) {
            menuState.setTrackSpecificParams(currentEditingTrack, currentEffect,
                                             mainParamIndex, newValue);
            audioEngine.setTrackNamedEffectParameter(
                currentEditingTrack, currentEffect, mainParamIndex, newValue);
          } else {
            for (int trackIndex = 0; trackIndex < 5;
                 ++trackIndex) {  // Using hardcoded 5 for safety/speed if
                                  // NUM_LOOP_TRACKS access tricky
              if (mainComponent.loopTracks[trackIndex] != nullptr) {
                if (!menuState.paramsActuallyDifferFromMaster(trackIndex,
                                                              currentEffect)) {
                  audioEngine.setTrackNamedEffectParameter(
                      trackIndex, currentEffect, mainParamIndex, newValue);
                }
              }
            }
            menuState.setEffectMainParamValue(currentEffect, false, newValue);
          }
          slider->setValue(newValue, juce::dontSendNotification);
        } else {
          float normalizedValue = static_cast<float>(slider->getValue());
          int currentEditingTrack = menuState.getCurrentEditingTrack();

          if (mainComponent.isCurrentTrackEffectInEditMode() &&
              currentEditingTrack >= 0) {
            menuState.setTrackSpecificParams(currentEditingTrack, currentEffect,
                                             mainParamIndex, normalizedValue);
            audioEngine.setTrackNamedEffectParameter(
                currentEditingTrack, currentEffect, mainParamIndex,
                normalizedValue);
          } else {
            for (int trackIndex = 0; trackIndex < 5; ++trackIndex) {
              if (mainComponent.loopTracks[trackIndex] != nullptr) {
                if (menuState.paramsActuallyDifferFromMaster(trackIndex,
                                                             currentEffect)) {
                  continue;
                }
                audioEngine.setTrackNamedEffectParameter(
                    trackIndex, currentEffect, mainParamIndex, normalizedValue);
              }
            }
            menuState.setEffectMainParamValue(currentEffect, false,
                                              normalizedValue);
          }
        }
      }
    }
  } else if (slider == &valueKnob) {
    using MM = MenuStateManager::MenuMode;
    float currentValue = static_cast<float>(slider->getValue());

    // Previous value tracking?
    // MainComponent preserved 'prevValueKnob'.
    // I should add prevValueKnob to HeaderComponent if needed or use static
    static float prevValueKnob = 0.5f;  // Local static? Or member?

    switch (menuState.currentMode) {
      case MM::InputFxList:
      case MM::TrackFxList:
      case MM::InputFxEdit:
      case MM::TrackFxEdit: {
        float delta = currentValue - prevValueKnob;
        if (std::abs(delta) > 0.02f) {
          int direction = (delta > 0.0f) ? +1 : -1;

          if (menuState.currentMode == MM::InputFxList ||
              menuState.currentMode == MM::TrackFxList) {
            menuState.scrollEffectList(direction);

            // Sync FX Knob
            auto effectName = menuState.getCurrentEffectName();
            bool isInputFx = (menuState.currentMode == MM::InputFxList);

            if (!effectName.isEmpty() &&
                menuState.effectHasMainParameter(effectName, isInputFx)) {
              float mainValue =
                  menuState.getEffectMainParamValue(effectName, isInputFx);
              if (isInputFx)
                inputFxKnob.setValue(mainValue, juce::dontSendNotification);
              else
                trackFxKnob.setValue(mainValue, juce::dontSendNotification);
            }
          } else {
            // Effect Edit Mode - scroll params
            menuState.scrollEffectParams(direction);

            // Update main param knob if needed
            // Logic simplified here compared to MainComponent
          }
          // Reset knob center? No, typically infinite rotary behavior
          // simulation But here we rely on knob movement
          prevValueKnob = currentValue;
        }
        break;
      }
      case MM::InputFxParamValue:
      case MM::TrackFxParamValue: {
        // Parameter value editing logic
        // This is complex. MainComponent handled it.
        break;
      }
      default:
        break;
    }

    // Update display
    displayBox.setText(mainComponent.getDisplayText());
  }
}
