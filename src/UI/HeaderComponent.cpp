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

  // valueKnob is an EncoderSlider — its visual value (0..1) is decoupled from
  // the encoder logic. Drag and mouse-wheel events are forwarded as pixel
  // deltas to onValueKnobEncoderDelta(), which advances an accumulator and
  // produces tick-quantised actions. The visual rotation wraps freely so the
  // user always sees the knob turning, regardless of parameter range.
  valueKnob.setDoubleClickReturnValue(false, 0.0);
  valueKnob.setValue(0.0, juce::dontSendNotification);
  valueKnob.onPixelDelta = [this](float dy) { onValueKnobEncoderDelta(dy); };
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
  // Only repaint while a HOLD-sensitive button is actually being held.
  // The paint() override draws the animated hold-border based on
  // mouseDownTime — we just need to keep redrawing while any button is down.
  // This avoids a per-tick repaint() storm when the UI is idle (primary
  // cause of UI lag when many timers are active).
  const bool anyHeld = inputEditButton.isDown() || trackEditButton.isDown() ||
                       exitButton.isDown();

  if (anyHeld)
    repaint();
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
  }
  // Note: valueKnob is an EncoderSlider — drag and wheel events are routed
  // through onValueKnobEncoderDelta() (set as its onPixelDelta callback).
  // The slider's value notifications are only fired by our own visual
  // rotateVisualBy() with juce::dontSendNotification, so this listener never
  // sees valueKnob events.
}

void HeaderComponent::setNavValue(float value, bool sendNotification) {
  // The valueKnob is now a relative encoder — its visual rotation is purely
  // for feedback and is decoupled from any parameter value. External callers
  // that want to "reset" the knob just clear the accumulator; the visual
  // rotation is left where it is so the user has continuity.
  juce::ignoreUnused(value, sendNotification);
  resetValueKnobEncoder();
}

void HeaderComponent::onValueKnobEncoderDelta(float pixelDelta) {
  if (pixelDelta == 0.0f) return;

  using MM = MenuStateManager::MenuMode;
  auto& menuState = mainComponent.menuState;

  // Always rotate the visual so the user sees the knob spinning regardless
  // of whether the current mode consumes the delta.
  valueKnob.rotateVisualBy(pixelDelta);

  // Encoder accumulator: 1 pixel of drag (or ~0.08 of a wheel notch) builds
  // 0.01 of accumulator. Modifier keys scale this (Shift = fine,
  // Ctrl/Cmd = coarse).
  constexpr float PIXELS_TO_TICKS = 0.01f;
  const float sensitivity = currentEncoderSensitivity();
  rotationAccumulator_ += pixelDelta * sensitivity * PIXELS_TO_TICKS;

  // Tick sizes (in accumulator units) for discrete actions. With
  // PIXELS_TO_TICKS = 0.01, a value of 0.05 means "5 pixels per tick".
  constexpr float LIST_TICKS_PER_ITEM = 0.05f;     // ~5 px per menu item
  constexpr float ENUM_TICKS_PER_STEP = 0.07f;     // ~7 px per enum value
  constexpr float BOOL_TICKS_PER_TOGGLE = 0.20f;   // ~20 px to toggle

  // The MenuStateManager scroll helpers wrap with `(idx + dir + size) % size`
  // which only behaves for |dir| <= size. Calling them in a ±1 loop guarantees
  // correct wrap regardless of how many ticks accumulated in this callback.
  auto applyDiscreteScroll = [](int steps, auto&& stepFn) {
    const int direction = (steps > 0) ? 1 : -1;
    const int magnitude = std::abs(steps);
    for (int i = 0; i < magnitude; ++i) stepFn(direction);
  };

  auto syncMainKnobForCurrentEffect = [&]() {
    auto effectName = menuState.getCurrentEffectName();
    if (effectName.isEmpty()) return;
    const bool isInputFx = (menuState.currentMode == MM::InputFxList);
    if (!menuState.effectHasMainParameter(effectName, isInputFx)) return;
    const float mainValue =
        menuState.getEffectMainParamValue(effectName, isInputFx);
    if (isInputFx)
      inputFxKnob.setValue(mainValue, juce::dontSendNotification);
    else
      trackFxKnob.setValue(mainValue, juce::dontSendNotification);
  };

  // Compute a tactile/smooth tick-spec for a numeric (Int/Float) parameter.
  //   - rawSteps <= MAX_DETENT_STEPS: tactile, one tick = exactly one step,
  //     with a generous ticksPerStep so small ranges don't feel cramped.
  //   - rawSteps >  MAX_DETENT_STEPS: smooth, one tick = ceil(rawSteps /
  //     MAX_DETENT_STEPS) increments and ticksPerStep is fixed, so the user
  //     can sweep huge ranges (e.g. 20-20000 Hz) in a bounded amount of
  //     rotation while still being able to fine-tune with Shift.
  struct NumericTickSpec {
    float ticksPerStep;  // accumulator units required for one "tick"
    int incrementsPerTick;  // how many parameter steps to advance per tick
    int rawSteps;
    float minV, maxV, stepV;
  };
  auto buildNumericSpec = [](float minV, float maxV, float stepV,
                             bool isInt) -> NumericTickSpec {
    if (!(stepV > 0.0f)) stepV = isInt ? 1.0f : 0.01f;
    const float range = juce::jmax(stepV, maxV - minV);
    const int rawSteps = juce::jmax(1, juce::roundToInt(range / stepV));
    constexpr int MAX_DETENT_STEPS = 100;
    NumericTickSpec spec;
    spec.minV = minV;
    spec.maxV = maxV;
    spec.stepV = stepV;
    spec.rawSteps = rawSteps;
    if (rawSteps <= MAX_DETENT_STEPS) {
      // Spread the range over enough rotation that a small range still feels
      // tactile but not cramped. Floor at 0.04 (~4 px per step) so a 2-step
      // param doesn't move on a single-pixel jitter; ceiling at 0.10 (~10 px)
      // so a 100-step param needs ~1000 px / ~4 rotations for full sweep.
      spec.ticksPerStep =
          juce::jlimit(0.04f, 0.10f, 4.0f / static_cast<float>(rawSteps));
      spec.incrementsPerTick = 1;
    } else {
      // Smooth mode: target ~MAX_DETENT_STEPS user-perceived ticks across the
      // whole range, each advancing by however many real steps that maps to.
      spec.ticksPerStep = 0.04f;  // ~4 px per tick
      spec.incrementsPerTick =
          juce::jmax(1, (rawSteps + MAX_DETENT_STEPS - 1) / MAX_DETENT_STEPS);
    }
    return spec;
  };

  switch (menuState.currentMode) {
    case MM::None:
      rotationAccumulator_ = 0.0f;
      break;

    case MM::InputFxList:
    case MM::TrackFxList: {
      if (int steps = consumeTicks(LIST_TICKS_PER_ITEM); steps != 0) {
        applyDiscreteScroll(steps,
                            [&](int d) { menuState.scrollEffectList(d); });
        syncMainKnobForCurrentEffect();
      }
      break;
    }
    case MM::InputFxEdit:
    case MM::TrackFxEdit: {
      if (int steps = consumeTicks(LIST_TICKS_PER_ITEM); steps != 0)
        applyDiscreteScroll(steps,
                            [&](int d) { menuState.scrollEffectParams(d); });
      break;
    }

    case MM::InputFxParamValue:
    case MM::TrackFxParamValue: {
      const auto paramInfo = menuState.getCurrentParameterInfo();
      const auto effectName = menuState.getCurrentEffectName();
      if (effectName.isEmpty()) break;

      const bool isInputFx = (menuState.currentMode == MM::InputFxParamValue);
      auto& params = menuState.getEffectParamsMutable(effectName, isInputFx);
      const int paramIdx = menuState.currentParamIndex;
      if (paramIdx < 0 || paramIdx >= static_cast<int>(params.params.size()))
        break;

      const float currentNormalized = params.params[paramIdx];
      float newNormalized = currentNormalized;
      bool changed = false;

      switch (paramInfo.type) {
        case MenuStateManager::ParamType::Enum: {
          const int numEnumValues = paramInfo.enumValues.size();
          if (numEnumValues <= 0) break;
          if (int steps = consumeTicks(ENUM_TICKS_PER_STEP); steps != 0) {
            int idx = juce::jlimit(0, numEnumValues - 1,
                                   static_cast<int>(currentNormalized));
            idx = juce::jlimit(0, numEnumValues - 1, idx + steps);
            newNormalized = static_cast<float>(idx);
            changed = (newNormalized != currentNormalized);
          }
          break;
        }
        case MenuStateManager::ParamType::Boolean: {
          if (int steps = consumeTicks(BOOL_TICKS_PER_TOGGLE); steps != 0) {
            if ((steps & 1) != 0) {
              newNormalized = (currentNormalized >= 0.5f) ? 0.0f : 1.0f;
              changed = true;
            }
          }
          break;
        }
        case MenuStateManager::ParamType::Int:
        case MenuStateManager::ParamType::Float:
        default: {
          const auto spec = buildNumericSpec(
              paramInfo.minValue, paramInfo.maxValue, paramInfo.stepValue,
              paramInfo.type == MenuStateManager::ParamType::Int);
          if (int ticks = consumeTicks(spec.ticksPerStep); ticks != 0) {
            const float range = juce::jmax(spec.stepV, spec.maxV - spec.minV);
            const float currentReal = spec.minV + currentNormalized * range;
            const int currentIdx = juce::roundToInt(
                (currentReal - spec.minV) / spec.stepV);
            const int newIdx =
                juce::jlimit(0, spec.rawSteps,
                             currentIdx + ticks * spec.incrementsPerTick);
            const float newReal = spec.minV + newIdx * spec.stepV;
            newNormalized = juce::jlimit(0.0f, 1.0f,
                                         (newReal - spec.minV) / range);
            if (std::abs(newNormalized - currentNormalized) > 1.0e-6f)
              changed = true;
          }
          break;
        }
      }

      if (changed) {
        applyEffectParamValue(effectName, paramIdx, newNormalized, isInputFx);
        menuState.adjustEffectParam(newNormalized);
        updateMainParameterKnob(effectName, isInputFx, newNormalized);
      }
      break;
    }

    case MM::SettingsCategories: {
      if (int steps = consumeTicks(LIST_TICKS_PER_ITEM); steps != 0)
        applyDiscreteScroll(
            steps, [&](int d) { menuState.scrollSettingsCategories(d); });
      break;
    }
    case MM::SettingsList: {
      if (int steps = consumeTicks(LIST_TICKS_PER_ITEM); steps != 0)
        applyDiscreteScroll(steps,
                            [&](int d) { menuState.scrollSettingsList(d); });
      break;
    }
    case MM::SettingsValue: {
      handleSettingKnobStepping(0.0f, false);
      break;
    }

    case MM::TrackSettings: {
      if (int steps = consumeTicks(LIST_TICKS_PER_ITEM); steps != 0)
        applyDiscreteScroll(steps,
                            [&](int d) { menuState.scrollTrackSettings(d); });
      break;
    }
    case MM::TrackSettingsValue: {
      handleSettingKnobStepping(0.0f, true);
      break;
    }

    default:
      break;
  }

  displayBox.setText(mainComponent.getDisplayText());
}

void HeaderComponent::sliderDragStarted(juce::Slider* slider) {
  if (slider == &valueKnob) {
    valueKnobDragging_ = true;
    resetValueKnobEncoder();
  }
}

void HeaderComponent::sliderDragEnded(juce::Slider* slider) {
  if (slider == &valueKnob) {
    valueKnobDragging_ = false;
    resetValueKnobEncoder();
  }
}

void HeaderComponent::resetValueKnobEncoder() {
  rotationAccumulator_ = 0.0f;
  prevValueKnob = 0.0f;
  // Note: we deliberately leave the EncoderSlider's visual rotation alone.
  // Snapping it back to 0 every time would cause a visual jump whenever the
  // user enters/leaves a menu or changes parameter focus.
}

int HeaderComponent::consumeTicks(float ticksPerStep) {
  if (ticksPerStep <= 0.0f) return 0;
  const int steps =
      static_cast<int>(rotationAccumulator_ / ticksPerStep);  // truncates toward 0
  if (steps != 0)
    rotationAccumulator_ -= steps * ticksPerStep;
  return steps;
}

float HeaderComponent::currentEncoderSensitivity() {
  const auto mods = juce::ModifierKeys::getCurrentModifiers();
  if (mods.isShiftDown()) return 0.2f;     // fine
  if (mods.isCtrlDown() || mods.isCommandDown()) return 4.0f;  // coarse
  return 1.0f;
}

float HeaderComponent::snapNormalizedToStep(float normalized, float minValue,
                                            float maxValue, float stepValue) {
  normalized = juce::jlimit(0.0f, 1.0f, normalized);
  const float range = maxValue - minValue;
  if (range <= 0.0f || stepValue <= 0.0f) return normalized;
  const float real = minValue + normalized * range;
  const float snappedReal =
      minValue + std::round((real - minValue) / stepValue) * stepValue;
  return juce::jlimit(0.0f, 1.0f, (snappedReal - minValue) / range);
}

void HeaderComponent::applyEffectParamValue(const juce::String& effectName,
                                            int paramIndex,
                                            float normalizedValue,
                                            bool isInputFx) {
  auto& audioEngine = mainComponent.audioEngine;
  auto& menuState = mainComponent.menuState;

  if (isInputFx) {
    audioEngine.setNamedEffectParameter(effectName, paramIndex,
                                        normalizedValue);
    return;
  }

  // Track effect: either edit a single track's override, or propagate to all
  // tracks that don't have a custom override and update the master.
  const int currentEditingTrack = menuState.getCurrentEditingTrack();
  if (mainComponent.isCurrentTrackEffectInEditMode() &&
      currentEditingTrack >= 0) {
    menuState.setTrackSpecificParams(currentEditingTrack, effectName,
                                     paramIndex, normalizedValue);
    audioEngine.setTrackNamedEffectParameter(currentEditingTrack, effectName,
                                             paramIndex, normalizedValue);
    return;
  }

  for (int trackIndex = 0; trackIndex < 5; ++trackIndex) {
    if (mainComponent.loopTracks[trackIndex] == nullptr) continue;
    if (menuState.paramsActuallyDifferFromMaster(trackIndex, effectName))
      continue;
    audioEngine.setTrackNamedEffectParameter(trackIndex, effectName,
                                             paramIndex, normalizedValue);
  }
  menuState.setEffectMainParamValue(effectName, false, normalizedValue);
}

void HeaderComponent::updateMainParameterKnob(
    const juce::String& /*effectName*/, bool isInputFx, float value) {
  if (isInputFx) {
    inputFxKnob.setValue(value, juce::dontSendNotification);
  } else {
    trackFxKnob.setValue(value, juce::dontSendNotification);
  }
}

void HeaderComponent::handleSettingKnobStepping(float /*currentValue*/,
                                                bool isTrackSetting) {
  auto& menu = mainComponent.menuState;
  const auto settingInfo = menu.getCurrentSettingInfo();
  const int trackIndex =
      isTrackSetting ? menu.getCurrentEditingTrackForSettings() : -1;

  using MM = MenuStateManager::MenuMode;
  if ((isTrackSetting && menu.currentMode != MM::TrackSettingsValue) ||
      (!isTrackSetting && menu.currentMode != MM::SettingsValue))
    return;

  // Mirror the same tick sizes / type-aware behaviour used for FX params so
  // the knob feels identical across the whole UI.
  constexpr float ENUM_TICKS_PER_STEP = 0.08f;
  constexpr float BOOL_TICKS_PER_TOGGLE = 0.20f;

  auto applyValue = [&](float newValue) {
    if (isTrackSetting)
      menu.adjustTrackSettingValue(newValue);
    else
      menu.adjustSettingValue(newValue);
  };

  auto readCurrent = [&]() -> float {
    return isTrackSetting
               ? menu.getTrackSettingValue(trackIndex, settingInfo.parameterID)
               : menu.getSettingValue(settingInfo.parameterID);
  };

  switch (settingInfo.type) {
    case MenuStateManager::ParamType::Enum: {
      const int numEnumValues = settingInfo.enumValues.size();
      if (numEnumValues <= 0) break;
      if (int steps = consumeTicks(ENUM_TICKS_PER_STEP); steps != 0) {
        int idx = juce::jlimit(0, numEnumValues - 1,
                               static_cast<int>(readCurrent()));
        idx = juce::jlimit(0, numEnumValues - 1, idx + steps);
        applyValue(static_cast<float>(idx));
      }
      break;
    }
    case MenuStateManager::ParamType::Boolean: {
      if (int steps = consumeTicks(BOOL_TICKS_PER_TOGGLE); steps != 0) {
        if ((steps & 1) != 0) {
          const float current = readCurrent();
          applyValue((current >= 0.5f) ? 0.0f : 1.0f);
        }
      }
      break;
    }
    case MenuStateManager::ParamType::Int:
    case MenuStateManager::ParamType::Float:
    default: {
      // Mirror the FX-param numeric strategy: tactile (one tick = one step)
      // for small ranges, smooth (one tick = ceil(N/100) increments) for
      // large ranges. Keeps feel consistent across FX params and Settings.
      const float minV = settingInfo.minValue;
      const float maxV = settingInfo.maxValue;
      float stepV = settingInfo.stepValue;
      const bool isInt = settingInfo.type == MenuStateManager::ParamType::Int;
      if (!(stepV > 0.0f)) stepV = isInt ? 1.0f : 0.01f;
      const float range = juce::jmax(stepV, maxV - minV);
      const int rawSteps = juce::jmax(1, juce::roundToInt(range / stepV));
      constexpr int MAX_DETENT_STEPS = 100;
      float ticksPerStep;
      int incrementsPerTick;
      if (rawSteps <= MAX_DETENT_STEPS) {
        ticksPerStep =
            juce::jlimit(0.04f, 0.10f, 4.0f / static_cast<float>(rawSteps));
        incrementsPerTick = 1;
      } else {
        ticksPerStep = 0.04f;
        incrementsPerTick =
            juce::jmax(1, (rawSteps + MAX_DETENT_STEPS - 1) / MAX_DETENT_STEPS);
      }
      if (int ticks = consumeTicks(ticksPerStep); ticks != 0) {
        const float current = juce::jlimit(0.0f, 1.0f, readCurrent());
        const float currentReal = minV + current * range;
        const int currentIdx = juce::roundToInt((currentReal - minV) / stepV);
        const int newIdx = juce::jlimit(
            0, rawSteps, currentIdx + ticks * incrementsPerTick);
        const float newReal = minV + newIdx * stepV;
        const float newNorm =
            juce::jlimit(0.0f, 1.0f, (newReal - minV) / range);
        if (std::abs(newNorm - current) > 1.0e-6f) applyValue(newNorm);
      }
      break;
    }
  }
}

void HeaderComponent::updateDisplay() {
  displayBox.setText(mainComponent.getDisplayText());
}

void HeaderComponent::setMenuButtonColor(juce::Colour colour) {
  menuButtonLeft.setColour(juce::TextButton::buttonColourId, colour);
}
