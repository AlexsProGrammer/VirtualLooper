#include "HeaderComponent.h"

#include "../MainComponent.h"
#include "InputController.h"

HeaderComponent::HeaderComponent(MainComponent& main) : mainComponent(main) {
  setupUIComponents();
  startTimer(50);  // check every 50ms for hold status
}

HeaderComponent::~HeaderComponent() {}

void HeaderComponent::setupUIComponents() {
  // --- Input Side ---
  inputFxKnob.setSliderStyle(juce::Slider::RotaryVerticalDrag);
  inputFxKnob.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
  inputFxKnob.setRange(0.0, 1.0, 0.01);
  inputFxKnob.setValue(0.5);
  inputFxKnob.setEnabled(false);
  inputFxKnob.addListener(this);
  addAndMakeVisible(inputFxKnob);

  inputFxLabel.setText("INPUT FX", juce::dontSendNotification);
  inputFxLabel.setJustificationType(juce::Justification::centred);
  inputFxLabel.attachToComponent(
      &inputFxKnob,
      false);  // Cleaner attachment? No, sticking to resized logic
  addAndMakeVisible(inputFxLabel);

  inputEditButton.setButtonText("EDIT");
  inputEditButton.addListener(this);
  addAndMakeVisible(inputEditButton);

  inputEditLabel.setText("(FX BANK: HOLD)", juce::dontSendNotification);
  inputEditLabel.setJustificationType(juce::Justification::centred);
  inputEditLabel.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(),
                                    10.0f, juce::Font::plain));
  addAndMakeVisible(inputEditLabel);

  // Access SettingsManager via MainComponent (requires getter or friend access)
  // Assuming MainComponent logic for now or raw values if getters unavailable.
  // For now, let's use default values and let syncAudioEngineSettingsToMenu
  // handle updates.
  inputVolumeKnob.setSliderStyle(juce::Slider::RotaryVerticalDrag);
  inputVolumeKnob.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
  inputVolumeKnob.setRange(0.0, 1.0, 0.01);
  inputVolumeKnob.setValue(0.5f,
                           juce::dontSendNotification);  // Will be synced later
  inputVolumeKnob.addListener(this);
  addAndMakeVisible(inputVolumeKnob);

  inputVolumeLabel.setText(" INPUT\nVOLUME", juce::dontSendNotification);
  inputVolumeLabel.setJustificationType(juce::Justification::centred);
  inputVolumeLabel.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(),
                                      10.0f, juce::Font::plain));
  addAndMakeVisible(inputVolumeLabel);

  // --- Center Section ---
  displayBox.setMultiLine(true);
  displayBox.setReadOnly(true);
  displayBox.setColour(juce::TextEditor::backgroundColourId,
                       juce::Colour::fromFloatRGBA(0.1f, 0.1f, 0.3f, 1.0f));
  displayBox.setColour(juce::TextEditor::textColourId, juce::Colours::white);
  displayBox.setText("Memory01\nEffect Settings");
  displayBox.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(),
                                14.0f, juce::Font::plain));
  displayBox.setJustification(juce::Justification::centred);
  addAndMakeVisible(displayBox);

  inputRouteKnob.setSliderStyle(juce::Slider::RotaryVerticalDrag);
  inputRouteKnob.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
  inputRouteKnob.setRange(0.0, 1.0, 0.01);
  inputRouteKnob.setValue(0.5f, juce::dontSendNotification);
  inputRouteKnob.addListener(this);
  addAndMakeVisible(inputRouteKnob);

  inputRouteLabel.setText("INPUT\nROUTE", juce::dontSendNotification);
  inputRouteLabel.setJustificationType(juce::Justification::centred);
  inputRouteLabel.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(),
                                     10.0f, juce::Font::plain));
  addAndMakeVisible(inputRouteLabel);

  menuButtonLeft.setButtonText("MENU");
  menuButtonLeft.addListener(this);
  addAndMakeVisible(menuButtonLeft);

  trackButtonLeft.setButtonText("TRACK");
  trackButtonLeft.addListener(this);
  addAndMakeVisible(trackButtonLeft);

  enterButton.setButtonText("ENTER");
  enterButton.addListener(this);
  addAndMakeVisible(enterButton);

  exitButton.setButtonText("EXIT");
  exitButton.addListener(this);
  addAndMakeVisible(exitButton);

  valueKnob.setSliderStyle(juce::Slider::RotaryVerticalDrag);
  valueKnob.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
  valueKnob.setRange(0.0, 1.0, 0.01);
  valueKnob.setRotaryParameters(0.0f, 2.0f * juce::MathConstants<float>::pi,
                                false);
  valueKnob.setValue(0.8);
  valueKnob.addListener(this);
  addAndMakeVisible(valueKnob);

  // --- Output Side ---
  outputLevelKnob.setSliderStyle(juce::Slider::RotaryVerticalDrag);
  outputLevelKnob.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
  outputLevelKnob.setRange(0.0, 1.0, 0.01);
  outputLevelKnob.setValue(0.5f, juce::dontSendNotification);
  outputLevelKnob.addListener(this);
  addAndMakeVisible(outputLevelKnob);

  outputLevelLabel.setText(" OUTPUT\nVOLUME", juce::dontSendNotification);
  outputLevelLabel.setJustificationType(juce::Justification::centred);
  outputLevelLabel.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(),
                                      10.0f, juce::Font::plain));
  addAndMakeVisible(outputLevelLabel);

  trackFxKnob.setSliderStyle(juce::Slider::RotaryVerticalDrag);
  trackFxKnob.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
  trackFxKnob.setRange(0.0, 1.0, 0.01);
  trackFxKnob.setValue(0.5);
  trackFxKnob.setEnabled(false);
  trackFxKnob.addListener(this);
  addAndMakeVisible(trackFxKnob);

  trackFxLabel.setText("TRACK FX", juce::dontSendNotification);
  trackFxLabel.setJustificationType(juce::Justification::centred);
  addAndMakeVisible(trackFxLabel);

  trackEditButton.setButtonText("EDIT");
  trackEditButton.addListener(this);
  addAndMakeVisible(trackEditButton);

  trackEditLabel.setText("(FX BANK: HOLD)", juce::dontSendNotification);
  trackEditLabel.setJustificationType(juce::Justification::centred);
  trackEditLabel.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(),
                                    10.0f, juce::Font::plain));
  addAndMakeVisible(trackEditLabel);

  // Visualizers
  inputLevelVisualizer = std::make_unique<AdvancedAudioVisualizerComponent>();
  inputLevelVisualizer->setNumBars(6);
  inputLevelVisualizer->setThresholds(0.65f, 0.85f);
  addAndMakeVisible(*inputLevelVisualizer);

  outputLevelVisualizer = std::make_unique<AdvancedAudioVisualizerComponent>();
  outputLevelVisualizer->setNumBars(6);
  outputLevelVisualizer->setThresholds(0.65f, 0.85f);
  addAndMakeVisible(*outputLevelVisualizer);
}

void HeaderComponent::timerCallback() {
  double currentTime = juce::Time::getMillisecondCounterHiRes();
  constexpr double holdTimeMs = 500.0;

  auto updateButtonColor = [&](juce::Button& button, double mouseDownTime) {
    if (button.isDown()) {
      double elapsed = currentTime - mouseDownTime;
      float percentComplete =
          juce::jmin(1.0f, static_cast<float>(elapsed / holdTimeMs));

      if (percentComplete < 1.0f) {
        button.setColour(juce::TextButton::buttonColourId,
                         juce::Colour(16, 16, 23)
                             .interpolatedWith(juce::Colours::orange.darker(),
                                               percentComplete));
        repaint();
      } else {
        button.setColour(juce::TextButton::buttonColourId,
                         juce::Colours::orange.darker());
        repaint();  // Ensure border is drawn
      }
    }
  };

  updateButtonColor(inputEditButton, inputEditMouseDownTime);
  updateButtonColor(trackEditButton, trackEditMouseDownTime);
  updateButtonColor(exitButton, exitButtonMouseDownTime);
}

void HeaderComponent::paint(juce::Graphics& g) {
  // Minimal painting if needed, mostly handled by child components
  double currentTime = juce::Time::getMillisecondCounterHiRes();
  constexpr double holdTimeMs = 500.0;

  auto drawHoldBorder = [&](juce::Button& button, double mouseDownTime) {
    if (button.isDown()) {
      double elapsed = currentTime - mouseDownTime;
      float percentComplete =
          juce::jmin(1.0f, static_cast<float>(elapsed / holdTimeMs));

      juce::Colour flashColor;
      if (percentComplete >= 1.0f) {
        flashColor = juce::Colours::orange.withAlpha(0.7f);
      } else {
        flashColor = juce::Colours::orange.withAlpha(percentComplete * 0.7f);
      }

      g.setColour(flashColor);
      g.drawRoundedRectangle(button.getBounds().expanded(2).toFloat(), 8.0f,
                             2.0f);
    }
  };

  drawHoldBorder(inputEditButton, inputEditMouseDownTime);
  drawHoldBorder(trackEditButton, trackEditMouseDownTime);
  drawHoldBorder(exitButton, exitButtonMouseDownTime);
}

void HeaderComponent::resized() {
  // Extracted from MainComponent::resized() "Top Section Layout"

  juce::Rectangle<int> totalArea = getLocalBounds();
  int topSectionHeight =
      getHeight();  // This component represents the top section
  int margin = 10;
  int knobSizeLarge = 100;
  int knobSizeSmall = 50;
  int buttonSizeSmall = 40;
  int displayWidth = 200;
  int displayHeight = 80;

  // Responsive scaling logic from MainComponent (simplified/copied)
  int windowWidth = getParentWidth();
  int windowHeight = getParentHeight();

  if (windowHeight < 600 || windowWidth < 900) {
    margin = 5;
    knobSizeLarge = 60;
    knobSizeSmall = 44;
    buttonSizeSmall = 26;
    displayWidth = 150;
    displayHeight = 40;
  } else if (windowHeight > 1000 || windowWidth > 1600) {
    margin = 18;
    knobSizeLarge = 140;
    knobSizeSmall = 80;
    buttonSizeSmall = 60;
    displayWidth = 320;
    displayHeight = 120;
  }

  juce::Rectangle<int> topSectionBounds = totalArea.reduced(margin);

  // Left side components
  inputFxKnob.setBounds(topSectionBounds.removeFromLeft(knobSizeLarge));
  inputFxLabel.setBounds(inputFxKnob.getX(), inputFxKnob.getBottom() - 20,
                         inputFxKnob.getWidth(), 20);

  juce::Rectangle<int> inputAreaRight =
      topSectionBounds.removeFromLeft(buttonSizeSmall + knobSizeSmall + margin);

  inputEditButton.setBounds(
      inputAreaRight.removeFromTop(buttonSizeSmall).reduced(0, 5));
  inputEditLabel.setBounds(inputEditButton.getX(), inputEditButton.getBottom(),
                           inputEditButton.getWidth(), 15);

  inputVolumeKnob.setBounds(inputAreaRight.reduced(0, 5));
  inputVolumeLabel.setBounds(inputVolumeKnob.getX(),
                             inputVolumeKnob.getBottom() - 10,
                             inputVolumeKnob.getWidth(), 20);

  // Right side components
  juce::Rectangle<int> rightArea = topSectionBounds.removeFromRight(
      knobSizeLarge + buttonSizeSmall + knobSizeSmall + margin * 2);

  trackFxKnob.setBounds(rightArea.removeFromRight(knobSizeLarge));
  trackFxLabel.setBounds(trackFxKnob.getX(), trackFxKnob.getBottom() - 20,
                         trackFxKnob.getWidth(), 20);

  juce::Rectangle<int> trackAreaLeft =
      rightArea.removeFromRight(buttonSizeSmall + knobSizeSmall + margin);

  trackEditButton.setBounds(
      trackAreaLeft.removeFromTop(buttonSizeSmall).reduced(0, 5));
  trackEditLabel.setBounds(trackEditButton.getX(), trackEditButton.getBottom(),
                           trackEditButton.getWidth(), 15);

  outputLevelKnob.setBounds(trackAreaLeft.reduced(0, 5));
  outputLevelLabel.setBounds(outputLevelKnob.getX(),
                             outputLevelKnob.getBottom() - 10,
                             outputLevelKnob.getWidth(), 20);

  // Center components
  int centerX = getWidth() / 2;

  // Display area
  displayBox.setBounds(centerX - displayWidth / 2,
                       topSectionBounds.getCentreY() - displayHeight / 2 - 20,
                       displayWidth, displayHeight);

  // Buttons around display
  int button_spacing = 10;
  menuButtonLeft.setBounds(displayBox.getX() - buttonSizeSmall - margin,
                           displayBox.getY() + button_spacing + 4,
                           buttonSizeSmall, buttonSizeSmall / 2);
  trackButtonLeft.setBounds(displayBox.getX() - buttonSizeSmall - margin,
                            menuButtonLeft.getBottom() + button_spacing,
                            buttonSizeSmall, buttonSizeSmall / 2);

  inputRouteKnob.setBounds(menuButtonLeft.getX() - knobSizeSmall - margin + 5,
                           displayBox.getY() + button_spacing - 10,
                           knobSizeSmall, displayHeight);
  inputRouteLabel.setBounds(inputRouteKnob.getX(),
                            inputRouteKnob.getBottom() - 10,
                            inputRouteKnob.getWidth(), 20);

  enterButton.setBounds(displayBox.getRight() + margin,
                        displayBox.getY() + button_spacing + 4, buttonSizeSmall,
                        buttonSizeSmall / 2);
  exitButton.setBounds(displayBox.getRight() + margin,
                       enterButton.getBottom() + button_spacing,
                       buttonSizeSmall, buttonSizeSmall / 2);

  // Value Knob
  valueKnob.setBounds(enterButton.getRight() + margin - 5,
                      displayBox.getY() + button_spacing - 10, knobSizeSmall,
                      displayHeight);

  // Visualizers
  if (inputLevelVisualizer != nullptr)
    inputLevelVisualizer->setBounds(inputVolumeKnob.getRight() - 15,
                                    inputVolumeKnob.getY() + 10, 40,
                                    inputVolumeKnob.getHeight());

  if (outputLevelVisualizer != nullptr)
    outputLevelVisualizer->setBounds(outputLevelKnob.getX() - 25,
                                     outputLevelKnob.getY() + 10, 40,
                                     outputLevelKnob.getHeight());
}

void HeaderComponent::buttonStateChanged(juce::Button* button) {
  if (button == &inputEditButton) {
    if (button->isDown()) {
      inputEditMouseDownTime = juce::Time::getMillisecondCounterHiRes();
    } else {
      // Reset color on release
      button->setColour(juce::TextButton::buttonColourId,
                        juce::Colour(16, 16, 23));
      repaint();
    }
  } else if (button == &trackEditButton) {
    if (button->isDown()) {
      trackEditMouseDownTime = juce::Time::getMillisecondCounterHiRes();
    } else {
      // Reset color on release
      button->setColour(juce::TextButton::buttonColourId,
                        juce::Colour(16, 16, 23));
      repaint();
    }
  } else if (button == &exitButton) {
    if (button->isDown()) {
      exitButtonMouseDownTime = juce::Time::getMillisecondCounterHiRes();
    } else {
      // Reset color
      button->setColour(juce::TextButton::buttonColourId,
                        juce::Colour(16, 16, 23));
      repaint();
    }
  }
}

void HeaderComponent::buttonClicked(juce::Button* button) {
  // Delegate to InputController logic
  if (auto* controller = mainComponent.getInputController()) {
    if (button == &inputEditButton) {
      double duration =
          juce::Time::getMillisecondCounterHiRes() - inputEditMouseDownTime;
      if (duration >= 500.0) {
        controller->performInputEditMenu();
      } else {
        controller->performInputFxToggle();
      }
    } else if (button == &trackEditButton) {
      double duration =
          juce::Time::getMillisecondCounterHiRes() - trackEditMouseDownTime;
      if (duration >= 500.0) {
        controller->performTrackEditMenu();
      } else {
        controller->performTrackFxToggle();
      }
    } else if (button == &menuButtonLeft) {
      controller->performMenuAction();
    } else if (button == &trackButtonLeft) {
      controller->performLoopMenuAction();
    } else if (button == &enterButton) {
      controller->performEnterAction();
    } else if (button == &exitButton) {
      controller->performExitAction();
    }
  }
}

// Old sliderValueChanged removed - correct implementation appended at end of
// file

void HeaderComponent::updateDisplay(const juce::String& text) {
  displayBox.setText(text);
}

void HeaderComponent::setInputVolume(float value, bool sendNotification) {
  inputVolumeKnob.setValue(value, sendNotification
                                      ? juce::sendNotification
                                      : juce::dontSendNotification);
}

void HeaderComponent::setOutputVolume(float value, bool sendNotification) {
  outputLevelKnob.setValue(value, sendNotification
                                      ? juce::sendNotification
                                      : juce::dontSendNotification);
}

void HeaderComponent::setInputRouteVolume(float value, bool sendNotification) {
  inputRouteKnob.setValue(value, sendNotification ? juce::sendNotification
                                                  : juce::dontSendNotification);
}

void HeaderComponent::updateTrackEditButtonBlinking(bool enable) {
  // Basic implementation - color toggling might be handled elsewhere via Timer
  // For now, this helper exists if we need it.
}

void HeaderComponent::updateEffectControls() {
  auto& menu = mainComponent.getMenuStateManager();
  auto& engine = mainComponent.getAudioEngine();

  // --- Input Edit Button & Knob ---
  bool isInInputFxMenu =
      (menu.currentMode == MenuStateManager::MenuMode::InputFxList ||
       menu.currentMode == MenuStateManager::MenuMode::InputFxEdit ||
       menu.currentMode == MenuStateManager::MenuMode::InputFxParamValue);

  if (isInInputFxMenu) {
    if (!menu.inputEffects.isEmpty()) {
      auto effectName = menu.inputEffects[menu.currentEffectIndex];
      bool isEnabled = engine.isNamedEffectEnabled(effectName);

      if (!inputEditButton.isDown()) {
        inputEditButton.setColour(
            juce::TextButton::buttonColourId,
            isEnabled ? juce::Colours::lime.darker() : juce::Colours::darkblue);
      }

      inputFxKnob.setEnabled(true);

      if (menu.effectHasMainParameter(effectName, true)) {
        float mainValue = menu.getEffectMainParamValue(effectName, true);
        inputFxKnob.setValue(mainValue, juce::dontSendNotification);
      }
    }
  } else {
    if (!inputEditButton.isDown()) {
      inputEditButton.setColour(juce::TextButton::buttonColourId,
                                juce::Colour(16, 16, 23));
    }
    inputFxKnob.setEnabled(false);
  }

  // --- Track Edit Button & Knob ---
  bool isInTrackFxMenu =
      (menu.currentMode == MenuStateManager::MenuMode::TrackFxList ||
       menu.currentMode == MenuStateManager::MenuMode::TrackFxEdit ||
       menu.currentMode == MenuStateManager::MenuMode::TrackFxParamValue);

  if (isInTrackFxMenu) {
    juce::String currentEffect = menu.getCurrentEffectName();
    if (currentEffect.isNotEmpty()) {
      bool isEditMode = mainComponent.isCurrentTrackEffectInEditMode();

      if (isEditMode) {
        if (!trackEditButton.isDown()) {
          trackEditButton.setColour(juce::TextButton::buttonColourId,
                                    juce::Colours::lime.darker());
        }
        trackFxKnob.setEnabled(true);

        if (menu.effectHasMainParameter(currentEffect, false)) {
          float mainParamVal =
              menu.getEffectMainParamValue(currentEffect, false);
          trackFxKnob.setValue(mainParamVal, juce::dontSendNotification);
        }
      } else {
        // Selection mode (dark green)
        if (!trackEditButton.isDown()) {
          trackEditButton.setColour(juce::TextButton::buttonColourId,
                                    juce::Colours::green.darker().darker());
        }
        trackFxKnob.setEnabled(false);
      }
    }
  } else {
    if (!trackEditButton.isDown()) {
      trackEditButton.setColour(juce::TextButton::buttonColourId,
                                juce::Colour(16, 16, 23));
    }
    trackFxKnob.setEnabled(false);
  }

  // --- Menu Button Left Highlighting ---
  bool isInSettingsBaseM =
      (menu.currentMode == MenuStateManager::MenuMode::SettingsCategories ||
       menu.currentMode == MenuStateManager::MenuMode::SettingsList ||
       menu.currentMode == MenuStateManager::MenuMode::SettingsValue);

  if (isInSettingsBaseM) {
    menuButtonLeft.setColour(juce::TextButton::buttonColourId,
                             juce::Colours::orange.darker());
  } else {
    menuButtonLeft.setColour(juce::TextButton::buttonColourId,
                             juce::Colour(16, 16, 23));
  }

  // --- Track Button Left Highlighting ---
  bool isInTrackSettingsM =
      (menu.currentMode == MenuStateManager::MenuMode::TrackSettings ||
       menu.currentMode == MenuStateManager::MenuMode::TrackSettingsValue);

  if (isInTrackSettingsM) {
    trackButtonLeft.setColour(juce::TextButton::buttonColourId,
                              juce::Colours::orange.darker());
  } else {
    trackButtonLeft.setColour(juce::TextButton::buttonColourId,
                              juce::Colour(16, 16, 23));
  }
}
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

    // Use member prevValueKnob

    switch (menuState.currentMode) {
      case MM::None:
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
          }
          prevValueKnob = currentValue;
        }
        break;
      }
      case MM::InputFxParamValue:
      case MM::TrackFxParamValue: {
        auto paramInfo = menuState.getCurrentParameterInfo();
        auto effectName = menuState.getCurrentEffectName();

        if (paramInfo.type == MenuStateManager::ParamType::Enum ||
            paramInfo.type == MenuStateManager::ParamType::Boolean) {
          float delta = currentValue - prevValueKnob;

          if (std::abs(delta) > 0.02f) {
            int direction = (delta > 0.0f) ? +1 : -1;
            bool isInputFx = (menuState.currentMode == MM::InputFxParamValue);

            if (!effectName.isEmpty()) {
              auto& params =
                  menuState.getEffectParamsMutable(effectName, isInputFx);
              float currentNormalizedValue =
                  params.params[menuState.currentParamIndex];
              float newNormalizedValue = currentNormalizedValue;

              if (paramInfo.type == MenuStateManager::ParamType::Enum) {
                int numEnumValues = paramInfo.enumValues.size();
                if (numEnumValues > 0) {
                  int currentIndex = static_cast<int>(currentNormalizedValue);
                  if (currentIndex >= numEnumValues)
                    currentIndex = numEnumValues - 1;
                  currentIndex = (currentIndex + direction + numEnumValues) %
                                 numEnumValues;
                  newNormalizedValue = static_cast<float>(currentIndex);

                  // Update Logic (AudioEngine etc, same as before)
                  // Update AudioEngine
                  if (isInputFx) {
                    audioEngine.setNamedEffectParameter(
                        effectName, menuState.currentParamIndex,
                        newNormalizedValue);
                  } else {
                    int currentEditingTrack =
                        menuState.getCurrentEditingTrack();
                    if (currentEditingTrack >= 0) {
                      audioEngine.setTrackNamedEffectParameter(
                          currentEditingTrack, effectName,
                          menuState.currentParamIndex, newNormalizedValue);
                    } else {
                      for (int trackIndex = 0; trackIndex < 5; ++trackIndex) {
                        if (mainComponent.loopTracks[trackIndex] != nullptr) {
                          if (menuState.paramsActuallyDifferFromMaster(
                                  trackIndex, effectName))
                            continue;
                          audioEngine.setTrackNamedEffectParameter(
                              trackIndex, effectName,
                              menuState.currentParamIndex, newNormalizedValue);
                        }
                      }
                    }
                  }

                  menuState.adjustEffectParam(newNormalizedValue);
                }
              } else if (paramInfo.type ==
                         MenuStateManager::ParamType::Boolean) {
                newNormalizedValue =
                    (currentNormalizedValue >= 0.5f) ? 0.0f : 1.0f;
                // Update AudioEngine
                if (isInputFx) {
                  audioEngine.setNamedEffectParameter(
                      effectName, menuState.currentParamIndex,
                      newNormalizedValue);
                } else {
                  int currentEditingTrack = menuState.getCurrentEditingTrack();
                  if (currentEditingTrack >= 0) {
                    audioEngine.setTrackNamedEffectParameter(
                        currentEditingTrack, effectName,
                        menuState.currentParamIndex, newNormalizedValue);
                  } else {
                    for (int trackIndex = 0; trackIndex < 5; ++trackIndex) {
                      if (mainComponent.loopTracks[trackIndex] != nullptr) {
                        if (menuState.paramsActuallyDifferFromMaster(
                                trackIndex, effectName))
                          continue;
                        audioEngine.setTrackNamedEffectParameter(
                            trackIndex, effectName, menuState.currentParamIndex,
                            newNormalizedValue);
                      }
                    }
                  }
                }
                menuState.adjustEffectParam(newNormalizedValue);
              }

              updateMainParameterKnob(effectName, isInputFx,
                                      newNormalizedValue);
            }
            prevValueKnob = currentValue;
          } else {
            prevValueKnob = currentValue;
          }
        } else {
          // Numeric
          float newNormalizedVal =
              juce::jlimit<float>(0.0f, 1.0f, currentValue);
          if (!effectName.isEmpty()) {
            bool isInputFx = (menuState.currentMode == MM::InputFxParamValue);
            if (isInputFx) {
              audioEngine.setNamedEffectParameter(
                  effectName, menuState.currentParamIndex, newNormalizedVal);
            } else {
              int currentEditingTrack = menuState.getCurrentEditingTrack();
              if (currentEditingTrack >= 0) {
                audioEngine.setTrackNamedEffectParameter(
                    currentEditingTrack, effectName,
                    menuState.currentParamIndex, newNormalizedVal);
              } else {
                for (int trackIndex = 0; trackIndex < 5; ++trackIndex) {
                  if (mainComponent.loopTracks[trackIndex] != nullptr) {
                    if (menuState.paramsActuallyDifferFromMaster(trackIndex,
                                                                 effectName))
                      continue;
                    audioEngine.setTrackNamedEffectParameter(
                        trackIndex, effectName, menuState.currentParamIndex,
                        newNormalizedVal);
                  }
                }
              }
            }
            menuState.adjustEffectParam(newNormalizedVal);
          }
          updateMainParameterKnob(
              effectName, (menuState.currentMode == MM::InputFxParamValue),
              newNormalizedVal);
          prevValueKnob = currentValue;
        }
        break;
      }

      // Global Settings
      case MM::SettingsCategories: {
        float delta = currentValue - prevValueKnob;
        if (std::abs(delta) > 0.1f) {
          menuState.scrollSettingsCategories(delta > 0 ? 1 : -1);
          prevValueKnob = currentValue;
        }
        break;
      }
      case MM::SettingsList: {
        float delta = currentValue - prevValueKnob;
        if (std::abs(delta) > 0.1f) {
          menuState.scrollSettingsList(delta > 0 ? 1 : -1);
          prevValueKnob = currentValue;
        }
        break;
      }
      case MM::SettingsValue: {
        handleSettingKnobStepping(currentValue, false);
        break;
      }

      // Track Settings
      case MM::TrackSettings: {
        float delta = currentValue - prevValueKnob;
        if (std::abs(delta) > 0.1f) {
          menuState.scrollTrackSettings(delta > 0 ? 1 : -1);
          prevValueKnob = currentValue;
        }
        break;
      }
      case MM::TrackSettingsValue: {
        handleSettingKnobStepping(currentValue, true);
        break;
      }

      default:
        prevValueKnob = currentValue;
        break;
    }

    // Update display
    displayBox.setText(mainComponent.getDisplayText());
  }
}

void HeaderComponent::setNavValue(float value, bool sendNotification) {
  valueKnob.setValue(value, sendNotification ? juce::sendNotification
                                             : juce::dontSendNotification);
}

void HeaderComponent::updateMainParameterKnob(
    const juce::String& /*effectName*/, bool isInputFx, float value) {
  if (isInputFx) {
    inputFxKnob.setValue(value, juce::dontSendNotification);
  } else {
    trackFxKnob.setValue(value, juce::dontSendNotification);
  }
}

void HeaderComponent::handleSettingKnobStepping(float currentValue,
                                                bool isTrackSetting) {
  auto& menu = mainComponent.menuState;
  auto settingInfo = menu.getCurrentSettingInfo();
  int trackIndex =
      isTrackSetting ? menu.getCurrentEditingTrackForSettings() : -1;

  // Only handle in value edit mode
  using MM = MenuStateManager::MenuMode;
  if ((isTrackSetting && menu.currentMode != MM::TrackSettingsValue) ||
      (!isTrackSetting && menu.currentMode != MM::SettingsValue))
    return;

  if (settingInfo.type == MenuStateManager::ParamType::Enum ||
      settingInfo.type == MenuStateManager::ParamType::Boolean) {
    float delta = currentValue - prevValueKnob;
    if (std::abs(delta) > 0.02f) {
      int direction = (delta > 0.0f) ? +1 : -1;

      if (settingInfo.type == MenuStateManager::ParamType::Enum) {
        int numEnumValues = settingInfo.enumValues.size();
        if (numEnumValues > 0) {
          int currentIndex = 0;
          if (isTrackSetting)
            currentIndex = static_cast<int>(
                menu.getTrackSettingValue(trackIndex, settingInfo.parameterID));
          else
            currentIndex =
                static_cast<int>(menu.getSettingValue(settingInfo.parameterID));
          int newIndex =
              (currentIndex + direction + numEnumValues) % numEnumValues;

          float newValue = static_cast<float>(newIndex);
          if (isTrackSetting)
            menu.adjustTrackSettingValue(newValue);
          else
            menu.adjustSettingValue(newValue);
        }
      } else {  // Boolean
        float currentBool =
            isTrackSetting
                ? menu.getTrackSettingValue(trackIndex, settingInfo.parameterID)
                : menu.getSettingValue(settingInfo.parameterID);
        float newValue = (currentBool >= 0.5f) ? 0.0f : 1.0f;

        if (isTrackSetting)
          menu.adjustTrackSettingValue(newValue);
        else
          menu.adjustSettingValue(newValue);
      }

      prevValueKnob = currentValue;
    } else {
      prevValueKnob = currentValue;
    }
  } else {
    // Float/Int: direct mapping
    if (isTrackSetting)
      menu.adjustTrackSettingValue(currentValue);
    else
      menu.adjustSettingValue(currentValue);
  }
}

void HeaderComponent::updateDisplay() {
  displayBox.setText(mainComponent.getDisplayText());
}

void HeaderComponent::setMenuButtonColor(juce::Colour colour) {
  menuButtonLeft.setColour(juce::TextButton::buttonColourId, colour);
}
