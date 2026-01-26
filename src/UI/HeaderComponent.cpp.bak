/*
  ==============================================================================

    HeaderComponent.cpp
    Created: 26 Jan 2026
    Author:  VirtualLooper Agent

    Implementation of header component containing top bar controls.

  ==============================================================================
*/

#include "HeaderComponent.h"
#include "../AudioEngine.h"
#include "../SettingsManager.h"
#include "MenuStateManager.h"

HeaderComponent::HeaderComponent(AudioEngine& engine,
                                 SettingsManager& settings,
                                 MenuStateManager& menuState)
    : audioEngine(engine),
      settingsManager(settings),
      menuState(menuState),
      currentBPM(settings.getDefaultBPM()),
      metronomeActive(settings.getDefaultMetronomeEnabled()),
      metronomeVolume(settings.getDefaultMetronomeVolume()) {
  setupUIComponents();
  startTimer(50);
}

HeaderComponent::~HeaderComponent() {
  stopTimer();
}

void HeaderComponent::setupUIComponents() {
  // Input FX Knob
  inputFxKnob.setSliderStyle(juce::Slider::RotaryVerticalDrag);
  inputFxKnob.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
  inputFxKnob.setRange(0.0, 1.0, 0.01);
  inputFxKnob.setValue(0.5);
  inputFxKnob.setEnabled(false);
  inputFxKnob.addListener(this);
  addAndMakeVisible(inputFxKnob);

  inputFxLabel.setText("INPUT FX", juce::dontSendNotification);
  inputFxLabel.setJustificationType(juce::Justification::centred);
  addAndMakeVisible(inputFxLabel);

  // Input Edit Button
  inputEditButton.setButtonText("EDIT");
  inputEditButton.addListener(this);
  inputEditButton.addMouseListener(this, false);
  addAndMakeVisible(inputEditButton);

  inputEditLabel.setText("(FX BANK: HOLD)", juce::dontSendNotification);
  inputEditLabel.setJustificationType(juce::Justification::centred);
  inputEditLabel.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(),
                                    10.0f, juce::Font::plain));
  addAndMakeVisible(inputEditLabel);

  // Input Volume Knob
  inputVolumeKnob.setSliderStyle(juce::Slider::RotaryVerticalDrag);
  inputVolumeKnob.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
  inputVolumeKnob.setRange(0.0, 1.0, 0.01);
  inputVolumeKnob.setValue(settingsManager.getDefaultInputGain(),
                           juce::dontSendNotification);
  inputVolumeKnob.addListener(this);
  addAndMakeVisible(inputVolumeKnob);

  inputVolumeLabel.setText(" INPUT\nVOLUME", juce::dontSendNotification);
  inputVolumeLabel.setJustificationType(juce::Justification::centred);
  inputVolumeLabel.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(),
                                      10.0f, juce::Font::plain));
  addAndMakeVisible(inputVolumeLabel);

  // Output Level Knob
  outputLevelKnob.setSliderStyle(juce::Slider::RotaryVerticalDrag);
  outputLevelKnob.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
  outputLevelKnob.setRange(0.0, 1.0, 0.01);
  outputLevelKnob.setValue(settingsManager.getDefaultMainVolume(),
                           juce::dontSendNotification);
  outputLevelKnob.addListener(this);
  addAndMakeVisible(outputLevelKnob);

  outputLevelLabel.setText(" OUTPUT\nVOLUME", juce::dontSendNotification);
  outputLevelLabel.setJustificationType(juce::Justification::centred);
  outputLevelLabel.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(),
                                      10.0f, juce::Font::plain));
  addAndMakeVisible(outputLevelLabel);

  // Input FX Buttons
  inputFxButtonA.setButtonText("A");
  inputFxButtonA.addListener(this);
  inputFxButtonA.addMouseListener(this, false);
  addAndMakeVisible(inputFxButtonA);

  inputFxButtonB.setButtonText("B");
  inputFxButtonB.addListener(this);
  inputFxButtonB.addMouseListener(this, false);
  addAndMakeVisible(inputFxButtonB);

  inputFxButtonC.setButtonText("C");
  inputFxButtonC.addListener(this);
  inputFxButtonC.addMouseListener(this, false);
  addAndMakeVisible(inputFxButtonC);

  inputFxButtonD.setButtonText("D");
  inputFxButtonD.addListener(this);
  inputFxButtonD.addMouseListener(this, false);
  addAndMakeVisible(inputFxButtonD);

  // Metronome/Tap Tempo Buttons
  tapTempoButton.setButtonText("TAP\nTEMPO");
  tapTempoButton.addListener(this);
  tapTempoButton.addMouseListener(this, false);
  addAndMakeVisible(tapTempoButton);

  metronomeStartStopButton.setButtonText("Metr.\nON/OFF");
  metronomeStartStopButton.addListener(this);
  metronomeStartStopButton.addMouseListener(this, false);
  addAndMakeVisible(metronomeStartStopButton);

  // Create visualizers
  inputLevelVisualizer = std::make_unique<AdvancedAudioVisualizerComponent>();
  inputLevelVisualizer->setNumBars(6);
  inputLevelVisualizer->setThresholds(0.65f, 0.85f);
  addAndMakeVisible(*inputLevelVisualizer);

  outputLevelVisualizer = std::make_unique<AdvancedAudioVisualizerComponent>();
  outputLevelVisualizer->setNumBars(6);
  outputLevelVisualizer->setThresholds(0.65f, 0.85f);
  addAndMakeVisible(*outputLevelVisualizer);

  // Initialize metronome button color
  updateMetronomeButtonColor();

  // Initialize button appearances
  updateButtonAppearanceFromState();
}

void HeaderComponent::paint(juce::Graphics& g) {
  // Helper to draw button hold effects
  auto drawFXButtonHoldHighlight = [&](juce::Button& button, bool isBeingHeld,
                                       juce::int64 mouseDownTime) {
    if (isBeingHeld) {
      auto elapsed = juce::Time::currentTimeMillis() - mouseDownTime;
      float holdMs = settingsManager.getButtonHoldDuration() * 1000.0f;
      float percentComplete = jmin(1.0f, static_cast<float>(elapsed) / holdMs);

      auto bounds = button.getBounds();

      // Change color based on hold progress
      juce::Colour flashColor;
      if (percentComplete >= 1.0f) {
        flashColor = juce::Colours::purple;
      } else {
        flashColor = juce::Colours::red.interpolatedWith(juce::Colours::purple,
                                                         percentComplete);
      }

      // Draw highlight effect around the button with rounded corners
      g.setColour(flashColor);
      g.drawRoundedRectangle(bounds.expanded(2).toFloat(), 8.0f, 2.0f);

      // Change button color gradually from red to purple during hold
      juce::Colour buttonColor;
      if (percentComplete < 1.0f) {
        buttonColor = juce::Colours::red.interpolatedWith(juce::Colours::purple,
                                                          percentComplete);
      } else {
        buttonColor = juce::Colours::purple;
      }
      button.setColour(juce::TextButton::buttonColourId, buttonColor);

      // Force repaint for animation if not complete
      if (percentComplete < 1.0f) repaint();
    }
  };

  auto drawButtonHoldEffect = [&](juce::Button& button, bool isBeingHeld,
                                  juce::int64 buttonMouseDownTime) {
    if (isBeingHeld) {
      auto elapsed = juce::Time::currentTimeMillis() - buttonMouseDownTime;
      float holdMs = settingsManager.getButtonHoldDuration() * 1000.0f;
      float percentComplete = jmin(1.0f, static_cast<float>(elapsed) / holdMs);

      auto bounds = button.getBounds();

      // Change color based on hold progress
      juce::Colour flashColor;
      if (percentComplete >= 1.0f) {
        flashColor = juce::Colours::orange.withAlpha(0.7f);
      } else {
        flashColor = juce::Colours::orange.withAlpha(percentComplete * 0.7f);
      }

      // Draw highlight effect around the button with rounded corners
      g.setColour(flashColor);
      g.drawRoundedRectangle(bounds.expanded(2).toFloat(), 8.0f, 2.0f);

      // Change button color gradually to orange
      if (percentComplete < 1.0f) {
        button.setColour(juce::TextButton::buttonColourId,
                         juce::Colour(16, 16, 23)
                             .interpolatedWith(juce::Colours::orange.darker(),
                                               percentComplete));
      } else {
        button.setColour(juce::TextButton::buttonColourId,
                         juce::Colours::orange.darker());
      }

      // Force repaint for animation if not complete
      if (percentComplete < 1.0f) repaint();
    }
  };

  // Update button appearances
  updateButtonAppearanceFromState();

  // Draw hold effects for Input FX buttons
  drawFXButtonHoldHighlight(inputFxButtonA, isInputFxButtonABeingHeld,
                            inputFxButtonAMouseDownTime);
  drawFXButtonHoldHighlight(inputFxButtonB, isInputFxButtonBBeingHeld,
                            inputFxButtonBMouseDownTime);
  drawFXButtonHoldHighlight(inputFxButtonC, isInputFxButtonCBeingHeld,
                            inputFxButtonCMouseDownTime);
  drawFXButtonHoldHighlight(inputFxButtonD, isInputFxButtonDBeingHeld,
                            inputFxButtonDMouseDownTime);

  // Draw hold effects for other buttons
  drawButtonHoldEffect(inputEditButton, isInputEditButtonBeingHeld,
                       inputEditButtonMouseDownTime);
  drawButtonHoldEffect(tapTempoButton, isTapTempoButtonBeingHeld,
                       tapTempoButtonMouseDownTime);
  drawButtonHoldEffect(metronomeStartStopButton, isMetronomeButtonBeingHeld,
                       metronomeButtonMouseDownTime);
}

void HeaderComponent::resized() {
  // Get parent dimensions for responsive scaling
  int windowWidth = getWidth();
  int windowHeight = getHeight();

  int topSectionHeight = 150;
  int middleSectionHeight = 50;
  int margin = 10;
  int knobSizeLarge = 100;
  int knobSizeSmall = 50;
  int buttonSizeSmall = 40;
  int buttonSizeMediumWidth = 80;
  int buttonSizeMediumHeight = 40;

  // Responsive scaling for small screens
  if (windowHeight < 600 || windowWidth < 900) {
    topSectionHeight = 100;
    middleSectionHeight = 36;
    margin = 5;
    knobSizeLarge = 60;
    knobSizeSmall = 44;
    buttonSizeSmall = 26;
    buttonSizeMediumWidth = 54;
    buttonSizeMediumHeight = 26;
  } else if (windowHeight > 1000 || windowWidth > 1600) {
    topSectionHeight = 200;
    middleSectionHeight = 70;
    margin = 18;
    knobSizeLarge = 140;
    knobSizeSmall = 80;
    buttonSizeSmall = 60;
    buttonSizeMediumWidth = 120;
    buttonSizeMediumHeight = 60;
  }

  juce::Rectangle<int> totalArea = getLocalBounds();

  // --- Top Section Layout ---
  juce::Rectangle<int> topSectionBounds =
      totalArea.removeFromTop(topSectionHeight).reduced(margin);

  // Left side components (Input FX)
  inputFxKnob.setBounds(topSectionBounds.removeFromLeft(knobSizeLarge));
  inputFxLabel.setBounds(inputFxKnob.getX(), inputFxKnob.getBottom() - 20,
                         inputFxKnob.getWidth(), 20);

  juce::Rectangle<int> inputAreaRight =
      topSectionBounds.removeFromLeft(buttonSizeSmall + knobSizeSmall + margin);
  inputEditButton.setBounds(
      inputAreaRight.removeFromTop(buttonSizeSmall).reduced(0, 5));
  inputEditLabel.setBounds(inputEditButton.getX(), inputEditButton.getBottom(),
                           inputEditButton.getWidth(), 15);
  inputVolumeKnob.setBounds(inputAreaRight.reduced(0, 20));
  inputVolumeLabel.setBounds(inputVolumeKnob.getX(),
                             inputVolumeKnob.getBottom(),
                             inputVolumeKnob.getWidth(), 20);

  // Right side components (Output)
  juce::Rectangle<int> rightArea = topSectionBounds.removeFromRight(
      buttonSizeSmall + knobSizeSmall + margin);

  outputLevelKnob.setBounds(rightArea.reduced(0, 20));
  outputLevelLabel.setBounds(outputLevelKnob.getX(),
                             outputLevelKnob.getBottom(),
                             outputLevelKnob.getWidth(), 20);

  // --- Middle Section Layout ---
  juce::Rectangle<int> middleSectionBounds =
      totalArea.removeFromTop(middleSectionHeight).reduced(margin);

  int buttonRowY = middleSectionBounds.getY();

  // Left side buttons - Input FX A B C D
  inputFxButtonA.setBounds(middleSectionBounds.getX(), buttonRowY,
                           buttonSizeSmall, buttonSizeSmall);
  inputFxButtonB.setBounds(inputFxButtonA.getRight() + margin, buttonRowY,
                           buttonSizeSmall, buttonSizeSmall);
  inputFxButtonC.setBounds(inputFxButtonB.getRight() + margin, buttonRowY,
                           buttonSizeSmall, buttonSizeSmall);
  inputFxButtonD.setBounds(inputFxButtonC.getRight() + margin, buttonRowY,
                           buttonSizeSmall, buttonSizeSmall);

  // Calculate position for tempo buttons (right side, before track buttons)
  int totalTrackWidth = (buttonSizeSmall * 4) + (margin * 3);
  int trackButtonsStartX = middleSectionBounds.getRight() - totalTrackWidth;
  int tempoBlockWidth = (buttonSizeMediumWidth * 2) + margin;
  int tempoBlockStartX = trackButtonsStartX - margin * 3 - tempoBlockWidth;

  metronomeStartStopButton.setBounds(tempoBlockStartX, buttonRowY,
                                     buttonSizeMediumWidth,
                                     buttonSizeMediumHeight);

  tapTempoButton.setBounds(metronomeStartStopButton.getRight() + margin,
                           buttonRowY, buttonSizeMediumWidth,
                           buttonSizeMediumHeight);

  // Position visualizers
  if (inputLevelVisualizer != nullptr)
    inputLevelVisualizer->setBounds(inputVolumeKnob.getRight() - 15,
                                    inputVolumeKnob.getY() + 10, 40,
                                    inputVolumeKnob.getHeight());

  if (outputLevelVisualizer != nullptr)
    outputLevelVisualizer->setBounds(outputLevelKnob.getX() - 25,
                                     outputLevelKnob.getY() + 10, 40,
                                     outputLevelKnob.getHeight());
}

void HeaderComponent::timerCallback() {
  // Handle tap tempo button hold detection
  if (isTapTempoButtonBeingHeld) {
    auto currentTime = juce::Time::currentTimeMillis();
    auto holdTime = currentTime - tapTempoButtonMouseDownTime;

    if (holdTime > settingsManager.getButtonHoldDuration() * 1000) {
      repaint();
    }
  }

  // Handle metronome button hold detection
  if (isMetronomeButtonBeingHeld) {
    auto currentTime = juce::Time::currentTimeMillis();
    auto holdTime = currentTime - metronomeButtonMouseDownTime;

    if (holdTime > settingsManager.getButtonHoldDuration() * 1000) {
      repaint();
    }
  }

  // Check for tap tempo timeout
  if (!tapTimes.empty()) {
    juce::int64 currentTime = juce::Time::currentTimeMillis();
    if ((currentTime - lastTapTime) > tapTempoTimeoutMs) {
      // Log before clearing if we had started a sequence
      if (tapTimes.size() >= 2)
        juce::Logger::writeToLog("Tap tempo sequence abandoned due to timeout");
      tapTimes.clear();
    }
  }

  // Periodically update button appearances
  static int colorRefreshCounter = 0;
  if (++colorRefreshCounter % 10 == 0) {
    updateButtonAppearanceFromState();
  }
}

void HeaderComponent::buttonClicked(juce::Button* button) {
  if (button == &inputEditButton) {
    // Only toggle effect when in the appropriate menu modes
    if (menuState.currentMode == MenuStateManager::MenuMode::InputFxList ||
        menuState.currentMode == MenuStateManager::MenuMode::InputFxEdit ||
        menuState.currentMode == MenuStateManager::MenuMode::InputFxParamValue) {
      if (!menuState.inputEffects.isEmpty()) {
        auto effectName = menuState.inputEffects[menuState.currentEffectIndex];
        bool isCurrentlyEnabled = audioEngine.isNamedEffectEnabled(effectName);

        // Toggle the effect
        audioEngine.enableNamedEffect(effectName, !isCurrentlyEnabled);

        // Update UI to reflect the change
        inputFxKnob.setEnabled(!isCurrentlyEnabled);

        // Visual feedback - green when active, light grey when inactive but in menu
        if (!isCurrentlyEnabled) {
          inputEditButton.setColour(juce::TextButton::buttonColourId,
                                    juce::Colours::lime.darker());
        } else {
          inputEditButton.setColour(juce::TextButton::buttonColourId,
                                    juce::Colours::lightgrey.darker());
        }
      }
    }
  } else if (button == &inputFxButtonA) {
    handleInputFxButtonClick(button, inputFxButtonAIndex);
  } else if (button == &inputFxButtonB) {
    handleInputFxButtonClick(button, inputFxButtonBIndex);
  } else if (button == &inputFxButtonC) {
    handleInputFxButtonClick(button, inputFxButtonCIndex);
  } else if (button == &inputFxButtonD) {
    handleInputFxButtonClick(button, inputFxButtonDIndex);
  } else if (button == &tapTempoButton) {
    // Check to prevent both hold and click actions
    float holdMs = settingsManager.getButtonHoldDuration() * 1000.0f;
    if (!isTapTempoButtonBeingHeld ||
        (juce::Time::currentTimeMillis() - tapTempoButtonMouseDownTime <
         holdMs)) {
      handleTapTempo();
    }
  } else if (button == &metronomeStartStopButton) {
    // Check to prevent both hold and click actions
    float holdMs = settingsManager.getButtonHoldDuration() * 1000.0f;
    if (!isMetronomeButtonBeingHeld ||
        (juce::Time::currentTimeMillis() - metronomeButtonMouseDownTime <
         holdMs)) {
      // Toggle metronome active state
      bool currentState = audioEngine.isMetronomeActive();
      audioEngine.setMetronomeActive(!currentState);

      // Update button color based on new state
      updateMetronomeButtonColor();

      juce::Logger::writeToLog(
          "Metronome " + juce::String(currentState ? "disabled" : "enabled"));
    }
  }

  // Ensure we update button states after any change
  updateEffectControls();
}

void HeaderComponent::sliderValueChanged(juce::Slider* slider) {
  // Input/output volume handling
  if (slider == &inputVolumeKnob) {
    audioEngine.setInputGain(static_cast<float>(slider->getValue()));
  } else if (slider == &outputLevelKnob) {
    audioEngine.setMainVolume(static_cast<float>(slider->getValue()));
  } else if (slider == &inputFxKnob) {
    // Handle inputFxKnob
    if (!menuState.inputEffects.isEmpty()) {
      auto effectName = menuState.inputEffects[menuState.currentEffectIndex];

      // Get the main parameter's info
      int mainParamIndex = menuState.getMainParameterIndex(effectName, true);
      if (mainParamIndex >= 0) {
        auto mainParamInfo =
            menuState.getEffectInfo(effectName).parameters[mainParamIndex];

        if (mainParamInfo.type == MenuStateManager::ParamType::Enum) {
          // Get number of enum values
          int numEnumValues = mainParamInfo.enumValues.size();
          if (numEnumValues > 1) {
            float normalizedValue = static_cast<float>(slider->getValue());
            int newIndex =
                juce::jlimit(0, numEnumValues - 1,
                             juce::roundToInt(normalizedValue * (numEnumValues - 1)));

            float currentValue =
                menuState.getEffectMainParamValue(effectName, true);
            int currentIndex = static_cast<int>(currentValue);

            if (newIndex != currentIndex) {
              float newValue = static_cast<float>(newIndex);
              menuState.setEffectMainParamValue(effectName, true, newValue);
              audioEngine.setNamedEffectParameter(effectName, mainParamIndex,
                                                  newValue);

              float visualPosition = static_cast<float>(newIndex) / (numEnumValues - 1);
              slider->setValue(visualPosition, juce::dontSendNotification);
            }
          }
        } else if (mainParamInfo.type == MenuStateManager::ParamType::Boolean) {
          float newValue = (slider->getValue() >= 0.5f) ? 1.0f : 0.0f;
          menuState.setEffectMainParamValue(effectName, true, newValue);
          audioEngine.setNamedEffectParameter(effectName, mainParamIndex,
                                              newValue);
          slider->setValue(newValue, juce::dontSendNotification);
        } else {
          // Numeric parameter - direct mapping
          float normalizedValue = static_cast<float>(slider->getValue());
          menuState.setEffectMainParamValue(effectName, true, normalizedValue);
          audioEngine.setNamedEffectParameter(effectName, mainParamIndex,
                                              normalizedValue);
        }
      }
    }
  }
}

void HeaderComponent::mouseDown(const juce::MouseEvent& event) {
  if (event.eventComponent == &inputEditButton) {
    // Only show hold if not in inputfx menu
    if (menuState.currentMode != MenuStateManager::MenuMode::InputFxList &&
        menuState.currentMode != MenuStateManager::MenuMode::InputFxEdit &&
        menuState.currentMode !=
            MenuStateManager::MenuMode::InputFxParamValue) {
      inputEditButtonMouseDownTime = juce::Time::currentTimeMillis();
      isInputEditButtonBeingHeld = true;
      repaint();
    }
  } else if (event.eventComponent == &inputFxButtonA) {
    isInputFxButtonABeingHeld = true;
    inputFxButtonAMouseDownTime = juce::Time::currentTimeMillis();
    repaint();
  } else if (event.eventComponent == &inputFxButtonB) {
    isInputFxButtonBBeingHeld = true;
    inputFxButtonBMouseDownTime = juce::Time::currentTimeMillis();
    repaint();
  } else if (event.eventComponent == &inputFxButtonC) {
    isInputFxButtonCBeingHeld = true;
    inputFxButtonCMouseDownTime = juce::Time::currentTimeMillis();
    repaint();
  } else if (event.eventComponent == &inputFxButtonD) {
    isInputFxButtonDBeingHeld = true;
    inputFxButtonDMouseDownTime = juce::Time::currentTimeMillis();
    repaint();
  } else if (event.eventComponent == &tapTempoButton) {
    tapTempoButtonMouseDownTime = juce::Time::currentTimeMillis();
    isTapTempoButtonBeingHeld = true;
    repaint();
  } else if (event.eventComponent == &metronomeStartStopButton) {
    metronomeButtonMouseDownTime = juce::Time::currentTimeMillis();
    isMetronomeButtonBeingHeld = true;
    repaint();
  }
}

void HeaderComponent::mouseUp(const juce::MouseEvent& event) {
  float holdMs = settingsManager.getButtonHoldDuration() * 1000.0f;

  if (event.eventComponent == &inputEditButton) {
    auto holdDuration =
        juce::Time::currentTimeMillis() - inputEditButtonMouseDownTime;
    isInputEditButtonBeingHeld = false;
    repaint();

    if (holdDuration >= holdMs) {
      handleInputEditButtonHold();
    }
  } else if (event.eventComponent == &inputFxButtonA) {
    auto holdDuration =
        juce::Time::currentTimeMillis() - inputFxButtonAMouseDownTime;
    isInputFxButtonABeingHeld = false;

    if (holdDuration >= holdMs) {
      handleInputFxButtonHold(&inputFxButtonA, inputFxButtonAHoldIndex);
    } else {
      updateButtonAppearanceFromState();
    }
  } else if (event.eventComponent == &inputFxButtonB) {
    auto holdDuration =
        juce::Time::currentTimeMillis() - inputFxButtonBMouseDownTime;
    isInputFxButtonBBeingHeld = false;

    if (holdDuration >= holdMs) {
      handleInputFxButtonHold(&inputFxButtonB, inputFxButtonBHoldIndex);
    } else {
      updateButtonAppearanceFromState();
    }
  } else if (event.eventComponent == &inputFxButtonC) {
    auto holdDuration =
        juce::Time::currentTimeMillis() - inputFxButtonCMouseDownTime;
    isInputFxButtonCBeingHeld = false;

    if (holdDuration >= holdMs) {
      handleInputFxButtonHold(&inputFxButtonC, inputFxButtonCHoldIndex);
    } else {
      updateButtonAppearanceFromState();
    }
    repaint();
  } else if (event.eventComponent == &inputFxButtonD) {
    auto holdDuration =
        juce::Time::currentTimeMillis() - inputFxButtonDMouseDownTime;
    isInputFxButtonDBeingHeld = false;

    if (holdDuration >= holdMs) {
      handleInputFxButtonHold(&inputFxButtonD, inputFxButtonDHoldIndex);
    } else {
      updateButtonAppearanceFromState();
    }
    repaint();
  } else if (event.eventComponent == &tapTempoButton) {
    auto holdDuration =
        juce::Time::currentTimeMillis() - tapTempoButtonMouseDownTime;
    isTapTempoButtonBeingHeld = false;

    if (holdDuration >= holdMs) {
      handleTapTempoButtonHold();
    }
    repaint();
  } else if (event.eventComponent == &metronomeStartStopButton) {
    auto holdDuration =
        juce::Time::currentTimeMillis() - metronomeButtonMouseDownTime;
    isMetronomeButtonBeingHeld = false;

    if (holdDuration >= holdMs) {
      handleMetronomeButtonHold();
    }
    repaint();
  }

  // Update all button colors to reflect the current state
  updateButtonAppearanceFromState();
  repaint();
}

void HeaderComponent::mouseExit(const juce::MouseEvent& event) {
  if (event.eventComponent == &inputEditButton && isInputEditButtonBeingHeld) {
    isInputEditButtonBeingHeld = false;
    updateEffectControls();
    repaint();
  } else if (event.eventComponent == &inputFxButtonA &&
             isInputFxButtonABeingHeld) {
    isInputFxButtonABeingHeld = false;
    inputFxButtonA.setColour(
        juce::TextButton::buttonColourId,
        getLookAndFeel().findColour(juce::TextButton::buttonColourId));
    repaint();
  } else if (event.eventComponent == &inputFxButtonB &&
             isInputFxButtonBBeingHeld) {
    isInputFxButtonBBeingHeld = false;
    inputFxButtonB.setColour(
        juce::TextButton::buttonColourId,
        getLookAndFeel().findColour(juce::TextButton::buttonColourId));
    repaint();
  } else if (event.eventComponent == &inputFxButtonC &&
             isInputFxButtonCBeingHeld) {
    isInputFxButtonCBeingHeld = false;
    inputFxButtonC.setColour(
        juce::TextButton::buttonColourId,
        getLookAndFeel().findColour(juce::TextButton::buttonColourId));
    repaint();
  } else if (event.eventComponent == &inputFxButtonD &&
             isInputFxButtonDBeingHeld) {
    isInputFxButtonDBeingHeld = false;
    inputFxButtonD.setColour(
        juce::TextButton::buttonColourId,
        getLookAndFeel().findColour(juce::TextButton::buttonColourId));
    repaint();
  } else if (event.eventComponent == &tapTempoButton &&
             isTapTempoButtonBeingHeld) {
    isTapTempoButtonBeingHeld = false;
    repaint();
  } else if (event.eventComponent == &metronomeStartStopButton &&
             isMetronomeButtonBeingHeld) {
    isMetronomeButtonBeingHeld = false;
    repaint();
  }
}

//==============================================================================
// Public methods

void HeaderComponent::updateDisplay(const juce::String& text) {
  // This can be used to update an external display if needed
  // Currently not implemented as display is in MainComponent
}

void HeaderComponent::updateEffectControls() {
  // Update button appearances based on current state
  updateButtonAppearanceFromState();
}

void HeaderComponent::applySettings() {
  // Apply settings from SettingsManager
  inputVolumeKnob.setValue(settingsManager.getDefaultInputGain(),
                           juce::dontSendNotification);
  outputLevelKnob.setValue(settingsManager.getDefaultMainVolume(),
                           juce::dontSendNotification);
  currentBPM = settingsManager.getDefaultBPM();
  metronomeActive = settingsManager.getDefaultMetronomeEnabled();
  metronomeVolume = settingsManager.getDefaultMetronomeVolume();
  
  audioEngine.setBPM(currentBPM);
  audioEngine.setMetronomeActive(metronomeActive);
  updateMetronomeButtonColor();
}

void HeaderComponent::pushInputAudioToVisualizer(const float** inputChannels,
                                                 int numChannels,
                                                 int numSamples) {
  if (inputLevelVisualizer != nullptr) {
    inputLevelVisualizer->pushBuffer(inputChannels, numChannels, numSamples);
  }
}

void HeaderComponent::pushOutputAudioToVisualizer(const float** outputChannels,
                                                  int numChannels,
                                                  int numSamples) {
  if (outputLevelVisualizer != nullptr) {
    outputLevelVisualizer->pushBuffer(outputChannels, numChannels, numSamples);
  }
}

void HeaderComponent::updateMainParameterKnob(const juce::String& effectName,
                                               bool isInputFX,
                                               float normalizedValue) {
  if (isInputFX) {
    inputFxKnob.setValue(normalizedValue, juce::dontSendNotification);
  }
}

bool HeaderComponent::isCurrentTrackEffectInEditMode() const {
  // This would need access to track effect selection mode
  // For now, return false as this is track-specific
  return false;
}

void HeaderComponent::setBPM(int bpm) {
  currentBPM = bpm;
  audioEngine.setBPM(currentBPM);
}

void HeaderComponent::setMetronomeActive(bool active) {
  metronomeActive = active;
  audioEngine.setMetronomeActive(active);
  updateMetronomeButtonColor();
}

//==============================================================================
// Private helper methods

void HeaderComponent::handleInputEditButtonHold() {
  // Don't do anything if already in inputfx menu
  if (menuState.currentMode == MenuStateManager::MenuMode::InputFxList ||
      menuState.currentMode == MenuStateManager::MenuMode::InputFxEdit ||
      menuState.currentMode == MenuStateManager::MenuMode::InputFxParamValue) {
    return;
  }

  // Save the index if you were in trackfx menu to lasttrackmenuindex
  if (menuState.currentMode == MenuStateManager::MenuMode::TrackFxList ||
      menuState.currentMode == MenuStateManager::MenuMode::TrackFxEdit ||
      menuState.currentMode == MenuStateManager::MenuMode::TrackFxParamValue) {
    menuState.lastTrackEffectIndex = menuState.currentEffectIndex;
  }

  // Show the input FX bank menu
  menuState.currentMode = MenuStateManager::MenuMode::InputFxList;

  // Restore the last selected input effect
  menuState.currentEffectIndex = menuState.lastInputEffectIndex;

  // Set up callback in MenuStateManager to notify when scrolling effects
  menuState.scrollEffectCallback = [this]() { updateEffectControls(); };

  // Update UI for initial effect
  updateEffectControls();

  // Visual feedback
  inputEditButton.setColour(juce::TextButton::buttonColourId,
                            juce::Colours::orange.darker());
  juce::Timer::callAfterDelay(300, [this]() {
    updateEffectControls();
    repaint();
  });
}

void HeaderComponent::handleInputFxButtonClick(juce::Button* button,
                                                int effectIndex) {
  // Don't do anything if already in inputfx menu and on the same effect
  if (menuState.currentMode == MenuStateManager::MenuMode::InputFxList ||
      menuState.currentMode == MenuStateManager::MenuMode::InputFxEdit ||
      menuState.currentMode == MenuStateManager::MenuMode::InputFxParamValue) {
    if (menuState.currentEffectIndex == effectIndex) return;
  }

  juce::String effectName;

  // Get the actual button index (0-3) based on which button was clicked
  int buttonIndex = -1;
  if (button == &inputFxButtonA)
    buttonIndex = 0;
  else if (button == &inputFxButtonB)
    buttonIndex = 1;
  else if (button == &inputFxButtonC)
    buttonIndex = 2;
  else if (button == &inputFxButtonD)
    buttonIndex = 3;

  if (buttonIndex >= 0) {
    // Get the configured effect index for this button's click action
    effectIndex = settingsManager.getInputFxButtonBinding(buttonIndex, false);

    // Ensure the index is valid
    if (effectIndex >= 0 && effectIndex < menuState.inputEffects.size()) {
      effectName = menuState.inputEffects[effectIndex];
    }
  }

  // Show the input FX bank menu
  menuState.currentMode = MenuStateManager::MenuMode::InputFxList;

  // Set to the specific effect index for this button
  menuState.currentEffectIndex = effectIndex;

  // Immediately enter edit mode for the effect
  menuState.enterEffectEdit();

  // Set up callback in MenuStateManager to notify when scrolling effects
  menuState.scrollEffectCallback = [this]() { updateEffectControls(); };

  // Update UI for initial effect
  updateEffectControls();

  // Visual feedback - set to red and maintain it
  button->setColour(juce::TextButton::buttonColourId, juce::Colours::red);

  // Update all buttons to reflect current state
  juce::Timer::callAfterDelay(10, [this]() {
    updateButtonAppearanceFromState();
    repaint();
  });
}

void HeaderComponent::handleInputFxButtonHold(juce::Button* button,
                                               int effectIndex) {
  // Don't do anything if already in inputfx menu and on the same effect
  if (menuState.currentMode == MenuStateManager::MenuMode::InputFxList ||
      menuState.currentMode == MenuStateManager::MenuMode::InputFxEdit ||
      menuState.currentMode == MenuStateManager::MenuMode::InputFxParamValue) {
    if (menuState.currentEffectIndex == effectIndex) return;
  }

  juce::String effectName;

  // Get the actual button index (0-3) based on which button was clicked
  int buttonIndex = -1;
  if (button == &inputFxButtonA)
    buttonIndex = 0;
  else if (button == &inputFxButtonB)
    buttonIndex = 1;
  else if (button == &inputFxButtonC)
    buttonIndex = 2;
  else if (button == &inputFxButtonD)
    buttonIndex = 3;

  if (buttonIndex >= 0) {
    // Get the configured effect index for this button's hold action
    effectIndex = settingsManager.getInputFxButtonBinding(buttonIndex, true);

    // Ensure the index is valid
    if (effectIndex >= 0 && effectIndex < menuState.inputEffects.size()) {
      effectName = menuState.inputEffects[effectIndex];
    }
  }

  // Show the input FX bank menu
  menuState.currentMode = MenuStateManager::MenuMode::InputFxList;

  // Set to the specific effect index for this button's hold action
  menuState.currentEffectIndex = effectIndex;

  // Immediately enter edit mode for the effect
  menuState.enterEffectEdit();

  // Set up callback in MenuStateManager to notify when scrolling effects
  menuState.scrollEffectCallback = [this]() { updateEffectControls(); };

  // Update UI for initial effect
  updateEffectControls();

  // Visual feedback
  button->setColour(juce::TextButton::buttonColourId, juce::Colours::purple);

  // Update all buttons to reflect current state
  juce::Timer::callAfterDelay(10, [this]() {
    updateButtonAppearanceFromState();
    repaint();
  });
}

void HeaderComponent::handleTapTempo() {
  juce::int64 currentTime = juce::Time::currentTimeMillis();

  // Check if we've timed out since the last tap
  if (lastTapTime > 0 && (currentTime - lastTapTime) > tapTempoTimeoutMs) {
    tapTimes.clear();
    juce::Logger::writeToLog("Tap tempo sequence reset due to timeout");
  }

  // Store this tap time
  tapTimes.push_back(currentTime);
  lastTapTime = currentTime;

  // Provide visual feedback
  tapTempoButton.setColour(juce::TextButton::buttonColourId,
                           juce::Colours::orange);
  juce::Timer::callAfterDelay(100, [this]() {
    tapTempoButton.setColour(
        juce::TextButton::buttonColourId,
        getLookAndFeel().findColour(juce::TextButton::buttonColourId));
  });

  // We need at least minTapsRequired taps to calculate tempo
  if (tapTimes.size() >= minTapsRequired) {
    // Calculate the average interval between taps
    double totalInterval = 0.0;
    int intervalCount = 0;

    for (int i = 1; i < tapTimes.size(); ++i) {
      totalInterval += (tapTimes[i] - tapTimes[i - 1]);
      intervalCount++;
    }

    if (intervalCount > 0) {
      double averageIntervalMs = totalInterval / intervalCount;

      // Calculate BPM (beats per minute)
      int calculatedBPM =
          static_cast<int>(std::round(60000.0 / averageIntervalMs));

      // Round to standard BPM value
      int standardBPM = roundToStandardBPM(calculatedBPM);

      // Update the BPM in the audio engine and UI
      juce::Logger::writeToLog(
          "Tap tempo: Raw BPM = " + juce::String(calculatedBPM) +
          ", Rounded to standard BPM = " + juce::String(standardBPM) +
          " (using " + juce::String(intervalCount) + " intervals)");

      currentBPM = standardBPM;
      audioEngine.setBPM(currentBPM);
      
      // Set BPM in menu manager
      int bpm = audioEngine.getBPM();
      float normalizedBPM = (float)(bpm - 60) / (300.0f - 60.0f);
      menuState.setSettingValue("tempo", normalizedBPM);

      // Keep only the last 10 taps for efficiency
      if (tapTimes.size() > 20) {
        std::vector<juce::int64> recentTaps(tapTimes.end() - 10,
                                            tapTimes.end());
        tapTimes = recentTaps;
        juce::Logger::writeToLog("Limiting tap history to last 10 taps");
      }
    }
  }
}

int HeaderComponent::roundToStandardBPM(int calculatedBPM) {
  // Constrain BPM to a reasonable range
  calculatedBPM = juce::jlimit(40, 300, calculatedBPM);

  // Find the closest standard BPM
  int closestBPM = standardBPMs[0];
  int minDifference = std::abs(calculatedBPM - standardBPMs[0]);

  for (int stdBPM : standardBPMs) {
    int difference = std::abs(calculatedBPM - stdBPM);
    if (difference < minDifference) {
      minDifference = difference;
      closestBPM = stdBPM;
    }
  }

  // If the calculated BPM is very close to a standard value (within 2 BPM),
  // use the standard value, otherwise use the calculated value
  if (minDifference <= 2) {
    return closestBPM;
  } else {
    return calculatedBPM;
  }
}

void HeaderComponent::handleTapTempoButtonHold() {
  // Navigate to the basic settings category
  auto& menu = menuState;

  // Set to settings categories mode
  menu.currentMode = MenuStateManager::MenuMode::SettingsCategories;

  // Find the index of the basic settings category
  int basicCategoryIndex = -1;
  for (int i = 0; i < menu.settingsCategories.size(); ++i) {
    if (menu.settingsCategories[i].key == "basic") {
      basicCategoryIndex = i;
      break;
    }
  }

  if (basicCategoryIndex >= 0) {
    menu.currentSettingsCategoryIndex = basicCategoryIndex;
    menu.currentMode = MenuStateManager::MenuMode::SettingsList;

    // Find the tempo setting
    int tempoSettingIndex = -1;
    const auto& basicCategory = menu.settingsCategories[basicCategoryIndex];

    for (int i = 0; i < basicCategory.settings.size(); ++i) {
      if (basicCategory.settings[i].parameterID == "tempo") {
        tempoSettingIndex = i;
        break;
      }
    }

    if (tempoSettingIndex >= 0) {
      menu.currentSettingsIndex = tempoSettingIndex;
      menu.currentMode = MenuStateManager::MenuMode::SettingsValue;
      updateEffectControls();
    }
  }

  juce::Logger::writeToLog("Tap Tempo Button HELD - Direct tempo edit access");
}

void HeaderComponent::handleMetronomeButtonHold() {
  // Navigate to the basic settings category
  auto& menu = menuState;

  menu.currentMode = MenuStateManager::MenuMode::SettingsCategories;

  // Find the basic settings category
  int basicCategoryIndex = -1;
  for (int i = 0; i < menu.settingsCategories.size(); ++i) {
    if (menu.settingsCategories[i].key == "basic") {
      basicCategoryIndex = i;
      break;
    }
  }

  if (basicCategoryIndex >= 0) {
    menu.currentSettingsCategoryIndex = basicCategoryIndex;
    menu.currentMode = MenuStateManager::MenuMode::SettingsList;

    // Find the metronome_volume setting
    int volumeSettingIndex = -1;
    const auto& basicCategory = menu.settingsCategories[basicCategoryIndex];

    for (int i = 0; i < basicCategory.settings.size(); ++i) {
      if (basicCategory.settings[i].parameterID == "metronome_volume") {
        volumeSettingIndex = i;
        break;
      }
    }

    if (volumeSettingIndex >= 0) {
      menu.currentSettingsIndex = volumeSettingIndex;
      menu.currentMode = MenuStateManager::MenuMode::SettingsValue;
      updateEffectControls();
    }
  }

  juce::Logger::writeToLog(
      "Metronome Button HELD - Direct metronome volume edit access");
}

void HeaderComponent::updateMetronomeButtonColor() {
  bool isActive = audioEngine.isMetronomeActive();

  if (isActive) {
    metronomeStartStopButton.setColour(juce::TextButton::buttonColourId,
                                       juce::Colours::lime.darker(0.7f));
  } else {
    metronomeStartStopButton.setColour(juce::TextButton::buttonColourId,
                                       juce::Colour(16, 16, 23));
  }
}

juce::String HeaderComponent::getInputEffectNameForIndex(int index) const {
  // Convert button indices to actual effect indices
  if (index >= 0 && index < 4) {
    index = settingsManager.getInputFxButtonBinding(index, false);
  } else if (index >= 4 && index < 8) {
    index = settingsManager.getInputFxButtonBinding(index - 4, true);
  }

  if (index >= 0 && index < menuState.inputEffects.size()) {
    return menuState.inputEffects[index];
  }
  return juce::String("No Effect");
}

bool HeaderComponent::isEffectActive(const juce::String& effectName) const {
  if (effectName.isEmpty()) return false;
  return audioEngine.isNamedEffectEnabled(effectName);
}

void HeaderComponent::updateButtonAppearanceFromState() {
  // Define base colors
  juce::Colour baseButtonColor = juce::Colour(16, 16, 23);
  juce::Colour redActiveColor = juce::Colours::red.darker(0.7f);
  juce::Colour purpleActiveColor = juce::Colours::purple.darker(0.7f);

  // Check if we're in input FX mode
  bool isInInputFXMode =
      (menuState.currentMode == MenuStateManager::MenuMode::InputFxList ||
       menuState.currentMode == MenuStateManager::MenuMode::InputFxEdit ||
       menuState.currentMode == MenuStateManager::MenuMode::InputFxParamValue);

  // Helper to set button color based on effect state
  auto setButtonColor = [&](juce::Button& button, int clickIndex, int holdIndex) {
    juce::Colour buttonColor = baseButtonColor;

    // Get effect names
    juce::String clickEffectName = getInputEffectNameForIndex(clickIndex);
    juce::String holdEffectName = getInputEffectNameForIndex(holdIndex);

    // Current effect in menu
    juce::String currentEffect = menuState.getCurrentEffectName();

    // Check if this button represents the currently selected effect
    bool isCurrentlySelected = false;
    if (isInInputFXMode) {
      isCurrentlySelected = (currentEffect == clickEffectName ||
                             currentEffect == holdEffectName);
    }

    // Check if being held
    bool isBeingHeld = false;
    if (&button == &inputFxButtonA)
      isBeingHeld = isInputFxButtonABeingHeld;
    else if (&button == &inputFxButtonB)
      isBeingHeld = isInputFxButtonBBeingHeld;
    else if (&button == &inputFxButtonC)
      isBeingHeld = isInputFxButtonCBeingHeld;
    else if (&button == &inputFxButtonD)
      isBeingHeld = isInputFxButtonDBeingHeld;

    if (isBeingHeld) {
      buttonColor = juce::Colours::purple;
      button.setColour(juce::TextButton::buttonColourId, buttonColor);
      return;
    }

    // For clicked effects that are active in current menu, show red
    if (isCurrentlySelected) {
      if (currentEffect == clickEffectName) {
        buttonColor = juce::Colours::red;
      } else if (currentEffect == holdEffectName) {
        buttonColor = juce::Colours::purple;
      }
      button.setColour(juce::TextButton::buttonColourId, buttonColor);
      return;
    }

    // Get active status
    bool clickEffectActive = isEffectActive(clickEffectName);
    bool holdEffectActive = isEffectActive(holdEffectName);

    // Both effects active
    if (clickEffectActive && holdEffectActive) {
      // Would need diagonal split look and feel - for now use red
      buttonColor = redActiveColor;
    } else if (clickEffectActive) {
      buttonColor = redActiveColor;
    } else if (holdEffectActive) {
      buttonColor = purpleActiveColor;
    } else {
      buttonColor = baseButtonColor;
    }

    button.setColour(juce::TextButton::buttonColourId, buttonColor);
  };

  // Apply colors to all buttons
  setButtonColor(inputFxButtonA, inputFxButtonAIndex, inputFxButtonAHoldIndex);
  setButtonColor(inputFxButtonB, inputFxButtonBIndex, inputFxButtonBHoldIndex);
  setButtonColor(inputFxButtonC, inputFxButtonCIndex, inputFxButtonCHoldIndex);
  setButtonColor(inputFxButtonD, inputFxButtonDIndex, inputFxButtonDHoldIndex);

  // Update metronome button appearance
  updateMetronomeButtonColor();
}
