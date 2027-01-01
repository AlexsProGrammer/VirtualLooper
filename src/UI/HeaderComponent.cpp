#include "HeaderComponent.h"

#include "../MainComponent.h"
#include "InputController.h"
#include "Theme.h"

HeaderComponent::HeaderComponent(MainComponent& main) : mainComponent(main) {
  setupUIComponents();
  startTimer(50);  // check every 50ms for hold status
}

HeaderComponent::~HeaderComponent() {}

void HeaderComponent::setupUIComponents() {
  // --- Input Side ---
  // inputFxKnob is an EncoderSlider mapped to the main parameter of the
  // currently-selected input effect. The visual rotation tracks the param's
  // normalized value (set by updateEffectControls); drag and wheel emit
  // pixel deltas to onFxKnobEncoderDelta which performs type-aware stepping
  // (Enum / Bool / Int / Float). This avoids the absolute-mapping issue
  // where small enum sets needed an exact angle to advance.
  // Restore the standard JUCE 270° rotary look (gap at the bottom, fill
  // bar visible). EncoderSlider's ctor sets a full 360° wrap-around for
  // valueKnob; the FX knobs aren't infinite, so we override here.
  inputFxKnob.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f,
                                  juce::MathConstants<float>::pi * 2.75f,
                                  true);
  inputFxKnob.setValue(0.0, juce::dontSendNotification);
  inputFxKnob.setEnabled(false);
  inputFxKnob.onPixelDelta = [this](float dy) {
    onFxKnobEncoderDelta(true, dy);
  };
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
  inputEditLabel.setFont(Theme::Type::mini());
  inputEditLabel.setColour(juce::Label::textColourId,
                           Theme::Colors::textSecondary);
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
  inputVolumeLabel.setFont(Theme::Type::mini());
  inputVolumeLabel.setColour(juce::Label::textColourId,
                             Theme::Colors::textSecondary);
  addAndMakeVisible(inputVolumeLabel);

  // --- Center Section ---
  // Make the TextEditor itself transparent; HeaderComponent::paint() draws
  // the rounded gradient "display panel" behind it for the modern fluent look.
  displayBox.setMultiLine(true);
  displayBox.setReadOnly(true);
  displayBox.setColour(juce::TextEditor::backgroundColourId,
                       juce::Colours::transparentBlack);
  displayBox.setColour(juce::TextEditor::outlineColourId,
                       juce::Colours::transparentBlack);
  displayBox.setColour(juce::TextEditor::focusedOutlineColourId,
                       juce::Colours::transparentBlack);
  displayBox.setColour(juce::TextEditor::textColourId, Theme::Colors::displayText);
  displayBox.setText("Memory01\nEffect Settings");
  displayBox.setFont(Theme::Type::display());
  displayBox.setJustification(juce::Justification::centred);
  displayBox.setOpaque(false);
  addAndMakeVisible(displayBox);

  inputRouteKnob.setSliderStyle(juce::Slider::RotaryVerticalDrag);
  inputRouteKnob.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
  inputRouteKnob.setRange(0.0, 1.0, 0.01);
  inputRouteKnob.setValue(0.5f, juce::dontSendNotification);
  inputRouteKnob.addListener(this);
  addAndMakeVisible(inputRouteKnob);

  inputRouteLabel.setText("INPUT\nROUTE", juce::dontSendNotification);
  inputRouteLabel.setJustificationType(juce::Justification::centred);
  inputRouteLabel.setFont(Theme::Type::mini());
  inputRouteLabel.setColour(juce::Label::textColourId,
                            Theme::Colors::textSecondary);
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
  outputLevelLabel.setFont(Theme::Type::mini());
  outputLevelLabel.setColour(juce::Label::textColourId,
                             Theme::Colors::textSecondary);
  addAndMakeVisible(outputLevelLabel);

  // trackFxKnob — same EncoderSlider pattern as inputFxKnob, but bound to
  // the main parameter of the currently-selected track effect.
  trackFxKnob.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f,
                                  juce::MathConstants<float>::pi * 2.75f,
                                  true);
  trackFxKnob.setValue(0.0, juce::dontSendNotification);
  trackFxKnob.setEnabled(false);
  trackFxKnob.onPixelDelta = [this](float dy) {
    onFxKnobEncoderDelta(false, dy);
  };
  addAndMakeVisible(trackFxKnob);

  trackFxLabel.setText("TRACK FX", juce::dontSendNotification);
  trackFxLabel.setJustificationType(juce::Justification::centred);
  addAndMakeVisible(trackFxLabel);

  trackEditButton.setButtonText("EDIT");
  trackEditButton.addListener(this);
  addAndMakeVisible(trackEditButton);

  trackEditLabel.setText("(FX BANK: HOLD)", juce::dontSendNotification);
  trackEditLabel.setJustificationType(juce::Justification::centred);
  trackEditLabel.setFont(Theme::Type::mini());
  trackEditLabel.setColour(juce::Label::textColourId,
                           Theme::Colors::textSecondary);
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
  // Modern "fluent" display panel: deep indigo gradient with cyan inner
  // highlight and a soft outer glow. The text is drawn by the TextEditor
  // (transparent background) on top of this panel.
  if (displayBox.isVisible()) {
    auto bounds = displayBox.getBounds().toFloat();

    // Soft outer glow
    Theme::drawFauxShadow(g, bounds, Theme::Metrics::radiusDisplay, 2.0f, 0.45f);

    // Gradient fill
    juce::ColourGradient grad(Theme::Colors::displayBgTop,
                              bounds.getCentreX(), bounds.getY(),
                              Theme::Colors::displayBgBot,
                              bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(bounds, Theme::Metrics::radiusDisplay);

    // Inner cyan highlight (top edge)
    {
      juce::Path clip;
      clip.addRoundedRectangle(bounds.reduced(1.0f),
                               Theme::Metrics::radiusDisplay - 1.0f);
      juce::Graphics::ScopedSaveState s(g);
      g.reduceClipRegion(clip);
      juce::ColourGradient hl(Theme::Colors::displayGlow,
                              bounds.getCentreX(), bounds.getY(),
                              juce::Colours::transparentBlack,
                              bounds.getCentreX(),
                              bounds.getY() + bounds.getHeight() * 0.5f, false);
      g.setGradientFill(hl);
      g.fillRect(bounds.withHeight(bounds.getHeight() * 0.5f));
    }

    // Hairline border
    g.setColour(Theme::Colors::strokeStrong);
    g.drawRoundedRectangle(bounds, Theme::Metrics::radiusDisplay, 1.0f);
  }

  double currentTime = juce::Time::getMillisecondCounterHiRes();
  constexpr double holdTimeMs = 500.0;

  auto drawHoldBorder = [&](juce::Button& button, double mouseDownTime) {
    if (button.isDown()) {
      double elapsed = currentTime - mouseDownTime;
      float percentComplete =
          juce::jmin(1.0f, static_cast<float>(elapsed / holdTimeMs));
      Theme::drawHoldOutline(g, button.getBounds().toFloat(), percentComplete,
                             Theme::Colors::warn,
                             Theme::Metrics::radiusButton, 2.0f);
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
                        Theme::Colors::bgPanelRaised);
      repaint();
    }
  } else if (button == &trackEditButton) {
    if (button->isDown()) {
      trackEditMouseDownTime = juce::Time::getMillisecondCounterHiRes();
    } else {
      // Reset color on release
      button->setColour(juce::TextButton::buttonColourId,
                        Theme::Colors::bgPanelRaised);
      repaint();
    }
  } else if (button == &exitButton) {
    if (button->isDown()) {
      exitButtonMouseDownTime = juce::Time::getMillisecondCounterHiRes();
    } else {
      // Reset color
      button->setColour(juce::TextButton::buttonColourId,
                        Theme::Colors::bgPanelRaised);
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
            isEnabled ? Theme::Colors::success : Theme::Colors::bgPanelRaised);
      }

      inputFxKnob.setEnabled(true);

      if (menu.effectHasMainParameter(effectName, true)) {
        float mainValue = menu.getEffectMainParamValue(effectName, true);
        // Enum main params are stored as the raw enum index (e.g. 2.0). The
        // FX knob's range is [0,1], so the index must be normalized before
        // setValue() — otherwise JUCE clamps to 1.0 and the knob appears
        // locked at max for any enum index > 0.
        const int mainParamIndex =
            menu.getMainParameterIndex(effectName, true);
        if (mainParamIndex >= 0) {
          const auto& info =
              menu.getEffectInfo(effectName).parameters[mainParamIndex];
          if (info.type == MenuStateManager::ParamType::Enum) {
            const int n = info.enumValues.size();
            if (n > 1) {
              const int idx = juce::jlimit(0, n - 1,
                                           static_cast<int>(mainValue));
              mainValue = static_cast<float>(idx) / (n - 1);
            } else {
              mainValue = 0.0f;
            }
          }
        }
        if (!inputFxKnob.isMouseButtonDown())
          inputFxKnob.setValue(mainValue, juce::dontSendNotification);
      }
    }
  } else {
    if (!inputEditButton.isDown()) {
      inputEditButton.setColour(juce::TextButton::buttonColourId,
                                Theme::Colors::bgPanelRaised);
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
                                    Theme::Colors::success);
        }
        trackFxKnob.setEnabled(true);

        if (menu.effectHasMainParameter(currentEffect, false)) {
          float mainParamVal =
              menu.getEffectMainParamValue(currentEffect, false);
          // Same enum-index normalization as for inputFxKnob — see above.
          const int mainParamIndex =
              menu.getMainParameterIndex(currentEffect, false);
          if (mainParamIndex >= 0) {
            const auto& info =
                menu.getEffectInfo(currentEffect).parameters[mainParamIndex];
            if (info.type == MenuStateManager::ParamType::Enum) {
              const int n = info.enumValues.size();
              if (n > 1) {
                const int idx = juce::jlimit(
                    0, n - 1, static_cast<int>(mainParamVal));
                mainParamVal = static_cast<float>(idx) / (n - 1);
              } else {
                mainParamVal = 0.0f;
              }
            }
          }
          if (!trackFxKnob.isMouseButtonDown())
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
                                Theme::Colors::bgPanelRaised);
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
                             Theme::Colors::warn.darker(0.2f));
  } else {
    menuButtonLeft.setColour(juce::TextButton::buttonColourId,
                             Theme::Colors::bgPanelRaised);
  }

  // --- Track Button Left Highlighting ---
  bool isInTrackSettingsM =
      (menu.currentMode == MenuStateManager::MenuMode::TrackSettings ||
       menu.currentMode == MenuStateManager::MenuMode::TrackSettingsValue);

  if (isInTrackSettingsM) {
    trackButtonLeft.setColour(juce::TextButton::buttonColourId,
                              Theme::Colors::warn.darker(0.2f));
  } else {
    trackButtonLeft.setColour(juce::TextButton::buttonColourId,
                              Theme::Colors::bgPanelRaised);
  }

  // Refresh the 4 menu param knobs whenever effect controls change.
  updateMenuKnobControls();
}
void HeaderComponent::sliderValueChanged(juce::Slider* slider) {
  auto& audioEngine = mainComponent.audioEngine;

  // Input/output volume handling
  if (slider == &inputVolumeKnob) {
    audioEngine.setInputGain((float)slider->getValue());
  } else if (slider == &outputLevelKnob) {
    audioEngine.setMainVolume((float)slider->getValue());
  } else if (slider == &inputRouteKnob) {
    audioEngine.setInputRouteVolume((float)slider->getValue());
  }
  // Note: inputFxKnob, trackFxKnob and valueKnob are EncoderSliders. Their
  // user input goes through onFxKnobEncoderDelta() / onValueKnobEncoderDelta()
  // (set as their onPixelDelta callbacks). Their setValue() is only called
  // from updateEffectControls() with juce::dontSendNotification, so this
  // listener never sees their drag/wheel events.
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
        if (paramIdx == menuState.getMainParameterIndex(effectName, isInputFx))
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
  // Note: EncoderSlider knobs (valueKnob, inputFxKnob, trackFxKnob) bypass
  // juce::Slider's drag machinery in their mouseDown/mouseDrag overrides, so
  // this listener is only called for the regular volume / route sliders. We
  // still reset accumulators here as a safety net in case JUCE's internal
  // drag state ever fires it.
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

void HeaderComponent::onFxKnobEncoderDelta(bool isInputFx, float pixelDelta) {
  if (pixelDelta == 0.0f) return;

  auto& menuState = mainComponent.menuState;

  // Resolve the current effect for this side. For inputFx we always use the
  // currently-browsed input effect; for trackFx we use the same helper as the
  // valueKnob FX path so the knob is bound to whichever effect the menu is on.
  juce::String effectName;
  if (isInputFx) {
    if (menuState.inputEffects.isEmpty()) return;
    const int idx = juce::jlimit(0, menuState.inputEffects.size() - 1,
                                 menuState.currentEffectIndex);
    effectName = menuState.inputEffects[idx];
  } else {
    effectName = menuState.getCurrentEffectName();
  }
  if (effectName.isEmpty()) return;

  const int mainParamIndex =
      menuState.getMainParameterIndex(effectName, isInputFx);
  if (mainParamIndex < 0) return;

  const auto& info = menuState.getEffectInfo(effectName);
  if (mainParamIndex >= info.parameters.size()) return;
  const auto& paramInfo = info.parameters[mainParamIndex];

  auto& knob = isInputFx ? inputFxKnob : trackFxKnob;

  // Continuous-visual model: the knob's own value (0..1) IS the smooth
  // accumulator. Each pixel delta nudges it by a small fraction; the discrete
  // stored value is *derived* from the visual position. This decouples the
  // smooth feel of the knob from the (often coarse) parameter quantisation,
  // which is what made the per-tick approach feel choppy on Enums.
  //
  // ~200 px = full sweep at sensitivity 1.0; Shift gives ~1000 px, Ctrl ~50.
  constexpr float NORM_PER_PIXEL = 1.0f / 200.0f;
  const float curVis = static_cast<float>(knob.getValue());
  const float newVis = juce::jlimit(
      0.0f, 1.0f, curVis + pixelDelta * currentEncoderSensitivity() *
                               NORM_PER_PIXEL);
  if (newVis != curVis)
    knob.setValue(newVis, juce::dontSendNotification);

  // Derive the discrete stored value from the new visual position.
  const float currentStored =
      menuState.getEffectMainParamValue(effectName, isInputFx);
  float newStored = currentStored;
  bool changed = false;

  switch (paramInfo.type) {
    case MenuStateManager::ParamType::Enum: {
      const int n = paramInfo.enumValues.size();
      if (n <= 0) return;
      const int newIdx =
          (n > 1) ? juce::jlimit(0, n - 1, juce::roundToInt(newVis * (n - 1)))
                  : 0;
      const int curIdx =
          juce::jlimit(0, n - 1, static_cast<int>(currentStored));
      if (newIdx != curIdx) {
        newStored = static_cast<float>(newIdx);
        changed = true;
      }
      break;
    }
    case MenuStateManager::ParamType::Boolean: {
      const float target = (newVis >= 0.5f) ? 1.0f : 0.0f;
      if (target != currentStored) {
        newStored = target;
        changed = true;
      }
      break;
    }
    case MenuStateManager::ParamType::Int:
    case MenuStateManager::ParamType::Float:
    default: {
      // Snap newVis to the parameter's step grid in normalized space.
      const float minV = paramInfo.minValue;
      const float maxV = paramInfo.maxValue;
      float stepV = paramInfo.stepValue;
      const bool isInt = paramInfo.type == MenuStateManager::ParamType::Int;
      if (!(stepV > 0.0f)) stepV = isInt ? 1.0f : 0.01f;
      const float range = juce::jmax(stepV, maxV - minV);
      const int rawSteps = juce::jmax(1, juce::roundToInt(range / stepV));
      const int snappedIdx =
          juce::jlimit(0, rawSteps, juce::roundToInt(newVis * rawSteps));
      const float snappedNorm =
          (rawSteps > 0) ? static_cast<float>(snappedIdx) / rawSteps : 0.0f;
      if (std::abs(snappedNorm - currentStored) > 1.0e-6f) {
        newStored = snappedNorm;
        changed = true;
      }
      break;
    }
  }

  if (!changed) {
    // Visual moved but didn't cross a step boundary — that's fine, the knob
    // glides smoothly between commits. Still refresh display in case the
    // user sees a derived readout.
    displayBox.setText(mainComponent.getDisplayText());
    return;
  }

  // Commit the new value to the audio engine (real units) and menu store.
  auto& audioEngine = mainComponent.audioEngine;
  const int fxIdx =
      VirtualLooper::EffectSpecRegistry::findEffectIndex(effectName);
  const auto* spec = VirtualLooper::EffectSpecRegistry::instance().getParamSpec(
      static_cast<size_t>(fxIdx >= 0 ? fxIdx : 0),
      static_cast<size_t>(mainParamIndex));
  const float engineValue =
      (paramInfo.type == MenuStateManager::ParamType::Enum || spec == nullptr)
          ? newStored
          : spec->fromNormalised(newStored);

  if (isInputFx) {
    menuState.setEffectMainParamValue(effectName, true, newStored);
    audioEngine.setNamedEffectParameter(effectName, mainParamIndex,
                                        engineValue);
  } else {
    const int currentEditingTrack = menuState.getCurrentEditingTrack();
    if (mainComponent.isCurrentTrackEffectInEditMode() &&
        currentEditingTrack >= 0) {
      menuState.setTrackSpecificParams(currentEditingTrack, effectName,
                                       mainParamIndex, newStored);
      audioEngine.setTrackNamedEffectParameter(
          currentEditingTrack, effectName, mainParamIndex, engineValue);
    } else {
      for (int t = 0; t < 5; ++t) {
        if (mainComponent.loopTracks[t] == nullptr) continue;
        if (menuState.paramsActuallyDifferFromMaster(t, effectName)) continue;
        audioEngine.setTrackNamedEffectParameter(t, effectName, mainParamIndex,
                                                 engineValue);
      }
      menuState.setEffectMainParamValue(effectName, false, newStored);
    }
  }

  displayBox.setText(mainComponent.getDisplayText());
}

// =====================================================================
// menuKnob1..4 — bind to the first 4 non-main parameters of the active
// effect. Activation tracks inputFxKnob/trackFxKnob: enabled while a
// matching effect is selected (and, for track effects, edit mode active).

namespace {
// Resolve which effect (if any) the menuKnobs should bind to right now.
// Returns: effectName, isInputFx, and whether the knobs should be active.
struct MenuKnobContext {
  juce::String effectName;
  bool isInputFx = false;
  bool active = false;
};

MenuKnobContext resolveMenuKnobContext(const MenuStateManager& menu,
                                       bool trackEffectInEditMode) {
  using MM = MenuStateManager::MenuMode;
  MenuKnobContext ctx;

  const bool isInputMode = (menu.currentMode == MM::InputFxList ||
                            menu.currentMode == MM::InputFxEdit ||
                            menu.currentMode == MM::InputFxParamValue);
  const bool isTrackMode = (menu.currentMode == MM::TrackFxList ||
                            menu.currentMode == MM::TrackFxEdit ||
                            menu.currentMode == MM::TrackFxParamValue);

  if (isInputMode && !menu.inputEffects.isEmpty()) {
    const int idx = juce::jlimit(0, menu.inputEffects.size() - 1,
                                 menu.currentEffectIndex);
    ctx.effectName = menu.inputEffects[idx];
    ctx.isInputFx = true;
    ctx.active = ctx.effectName.isNotEmpty();
  } else if (isTrackMode && trackEffectInEditMode) {
    // Mirror trackFxKnob: only active in edit mode (selection mode keeps the
    // track FX knob disabled, so the menuKnobs follow suit).
    ctx.effectName = menu.getCurrentEffectName();
    ctx.isInputFx = false;
    ctx.active = ctx.effectName.isNotEmpty();
  }
  return ctx;
}

// Look up the parameter index of the Nth (0-based) non-main parameter of an
// effect. Returns -1 if the effect doesn't have that many non-main params.
int nthNonMainParamIndex(const MenuStateManager::EffectInfo& info, int n) {
  int seen = 0;
  for (int i = 0; i < (int)info.parameters.size(); ++i) {
    if (info.parameters[i].isMain) continue;
    if (seen == n) return i;
    ++seen;
  }
  return -1;
}
}  // namespace

void HeaderComponent::updateMenuKnobControls() {
  auto& menu = mainComponent.getMenuStateManager();
  const bool editMode = mainComponent.isCurrentTrackEffectInEditMode();
  const auto ctx = resolveMenuKnobContext(menu, editMode);

  std::array<EncoderSlider*, 4> knobs = {
      &mainComponent.menuKnob1, &mainComponent.menuKnob2,
      &mainComponent.menuKnob3, &mainComponent.menuKnob4};

  if (!ctx.active) {
    // No effect selected (or wrong menu mode) — disable everything so the
    // user can see the knobs aren't doing anything.
    for (auto* k : knobs) {
      k->setEnabled(false);
      k->setValue(0.0, juce::dontSendNotification);
    }
    return;
  }

  const auto& info = menu.getEffectInfo(ctx.effectName);

  for (int i = 0; i < 4; ++i) {
    const int paramIdx = nthNonMainParamIndex(info, i);
    if (paramIdx < 0) {
      // Fewer than i+1 non-main params exist for this effect — leave this
      // slot empty (disabled, zeroed) so the user knows it's inactive.
      knobs[i]->setEnabled(false);
      knobs[i]->setValue(0.0, juce::dontSendNotification);
      continue;
    }

    const auto& paramInfo = info.parameters[paramIdx];
    knobs[i]->setEnabled(true);

    // Sync the knob visual to the stored value — but for Enum and Bool, only
    // override if the current visual already maps to a *different* step than
    // what's stored. If the current visual maps to the same step, we leave
    // it alone so any accumulated drag overshoot (toward the next step) is
    // preserved across UI ticks. Without this, the ~50ms tick resets the
    // visual to the exact step centre and the user has to race the timer,
    // making Enum/Bool feel unresponsive. Int and Float are normalized so
    // their stored value already equals the visual — no overshoot is lost.
    const auto& params = menu.getEffectParams(ctx.effectName, ctx.isInputFx);
    const float stored = params.params[paramIdx];

    if (paramInfo.type == MenuStateManager::ParamType::Enum) {
      const int n = paramInfo.enumValues.size();
      if (n > 1) {
        const int storedIdx = juce::jlimit(0, n - 1, static_cast<int>(stored));
        const float curVis = static_cast<float>(knobs[i]->getValue());
        const int curIdx = juce::jlimit(0, n - 1,
                                        juce::roundToInt(curVis * (n - 1)));
        // Only reset the visual when it maps to the wrong step (e.g. after
        // an external parameter change or initial sync).
        if (curIdx != storedIdx)
          knobs[i]->setValue(static_cast<float>(storedIdx) / (n - 1),
                             juce::dontSendNotification);
      }
    } else if (paramInfo.type == MenuStateManager::ParamType::Boolean) {
      const bool storedOn = (stored >= 0.5f);
      const float curVis = static_cast<float>(knobs[i]->getValue());
      const bool curOn = (curVis >= 0.5f);
      // Same principle: preserve overshoot toward the toggle point.
      if (curOn != storedOn)
        knobs[i]->setValue(storedOn ? 1.0f : 0.0f, juce::dontSendNotification);
    } else {
      // Float / Int: stored value is already normalized, lossless to write.
      knobs[i]->setValue(juce::jlimit(0.0f, 1.0f, stored),
                         juce::dontSendNotification);
    }
  }
}

void HeaderComponent::onMenuKnobEncoderDelta(int knobIndex, float pixelDelta) {
  if (pixelDelta == 0.0f) return;
  if (knobIndex < 0 || knobIndex > 3) return;

  auto& menu = mainComponent.getMenuStateManager();
  const bool editMode = mainComponent.isCurrentTrackEffectInEditMode();
  const auto ctx = resolveMenuKnobContext(menu, editMode);
  if (!ctx.active) return;  // safety — shouldn't fire when knob is disabled.

  const auto& info = menu.getEffectInfo(ctx.effectName);
  const int paramIdx = nthNonMainParamIndex(info, knobIndex);
  if (paramIdx < 0) return;
  const auto& paramInfo = info.parameters[paramIdx];

  std::array<EncoderSlider*, 4> knobs = {
      &mainComponent.menuKnob1, &mainComponent.menuKnob2,
      &mainComponent.menuKnob3, &mainComponent.menuKnob4};
  auto& knob = *knobs[knobIndex];

  // Continuous-visual model — same as onFxKnobEncoderDelta. The visual
  // glides smoothly with the cursor; the discrete stored value is derived
  // from the new visual position.
  constexpr float NORM_PER_PIXEL = 1.0f / 200.0f;
  const float curVis = static_cast<float>(knob.getValue());
  const float newVis = juce::jlimit(
      0.0f, 1.0f,
      curVis + pixelDelta * currentEncoderSensitivity() * NORM_PER_PIXEL);
  if (newVis != curVis)
    knob.setValue(newVis, juce::dontSendNotification);

  const auto& params = menu.getEffectParams(ctx.effectName, ctx.isInputFx);
  const float currentStored = params.params[paramIdx];
  float newStored = currentStored;
  bool changed = false;

  switch (paramInfo.type) {
    case MenuStateManager::ParamType::Enum: {
      const int n = paramInfo.enumValues.size();
      if (n <= 0) return;
      const int newIdx =
          (n > 1) ? juce::jlimit(0, n - 1, juce::roundToInt(newVis * (n - 1)))
                  : 0;
      const int curIdx =
          juce::jlimit(0, n - 1, static_cast<int>(currentStored));
      if (newIdx != curIdx) {
        newStored = static_cast<float>(newIdx);
        changed = true;
      }
      break;
    }
    case MenuStateManager::ParamType::Boolean: {
      const float target = (newVis >= 0.5f) ? 1.0f : 0.0f;
      if (target != currentStored) {
        newStored = target;
        changed = true;
      }
      break;
    }
    case MenuStateManager::ParamType::Int:
    case MenuStateManager::ParamType::Float:
    default: {
      const float minV = paramInfo.minValue;
      const float maxV = paramInfo.maxValue;
      float stepV = paramInfo.stepValue;
      const bool isInt = paramInfo.type == MenuStateManager::ParamType::Int;
      if (!(stepV > 0.0f)) stepV = isInt ? 1.0f : 0.01f;
      const float range = juce::jmax(stepV, maxV - minV);
      const int rawSteps = juce::jmax(1, juce::roundToInt(range / stepV));
      const int snappedIdx =
          juce::jlimit(0, rawSteps, juce::roundToInt(newVis * rawSteps));
      const float snappedNorm =
          (rawSteps > 0) ? static_cast<float>(snappedIdx) / rawSteps : 0.0f;
      if (std::abs(snappedNorm - currentStored) > 1.0e-6f) {
        newStored = snappedNorm;
        changed = true;
      }
      break;
    }
  }

  if (!changed) {
    displayBox.setText(mainComponent.getDisplayText());
    return;
  }

  // Commit. We update both the audio engine and the menu's cached param
  // store, because updateMenuKnobControls() reads the cache on every UI
  // tick — if the cache stays stale the knob would visually snap back to
  // its old value, blocking any motion.
  // (applyEffectParamValue() can't be reused here: it only writes the
  // *main* param into the cache via setEffectMainParamValue, so non-main
  // params would never be persisted.)
  auto& audioEngine = mainComponent.audioEngine;
  const int fxIdx =
      VirtualLooper::EffectSpecRegistry::findEffectIndex(ctx.effectName);
  const auto* spec = VirtualLooper::EffectSpecRegistry::instance().getParamSpec(
      static_cast<size_t>(fxIdx >= 0 ? fxIdx : 0),
      static_cast<size_t>(paramIdx));
  const float engineValue =
      (paramInfo.type == MenuStateManager::ParamType::Enum || spec == nullptr)
          ? newStored
          : spec->fromNormalised(newStored);

  if (ctx.isInputFx) {
    menu.getEffectParamsMutable(ctx.effectName, true).params[paramIdx] =
        newStored;
    audioEngine.setNamedEffectParameter(ctx.effectName, paramIdx, engineValue);
  } else {
    const int currentEditingTrack = menu.getCurrentEditingTrack();
    if (editMode && currentEditingTrack >= 0) {
      menu.setTrackSpecificParams(currentEditingTrack, ctx.effectName,
                                  paramIdx, newStored);
      audioEngine.setTrackNamedEffectParameter(
          currentEditingTrack, ctx.effectName, paramIdx, engineValue);
    } else {
      for (int t = 0; t < 5; ++t) {
        if (mainComponent.loopTracks[t] == nullptr) continue;
        if (menu.paramsActuallyDifferFromMaster(t, ctx.effectName)) continue;
        audioEngine.setTrackNamedEffectParameter(t, ctx.effectName, paramIdx,
                                                 engineValue);
      }
      menu.getEffectParamsMutable(ctx.effectName, false).params[paramIdx] =
          newStored;
    }
  }

  displayBox.setText(mainComponent.getDisplayText());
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

  const auto& info = menuState.getEffectInfo(effectName);
  const bool isEnum =
      (paramIndex >= 0 &&
       paramIndex < static_cast<int>(info.parameters.size()) &&
       info.parameters[static_cast<size_t>(paramIndex)].type ==
           MenuStateManager::ParamType::Enum);
  const int fxIdx =
      VirtualLooper::EffectSpecRegistry::findEffectIndex(effectName);
  const auto* spec = VirtualLooper::EffectSpecRegistry::instance().getParamSpec(
      static_cast<size_t>(fxIdx >= 0 ? fxIdx : 0),
      static_cast<size_t>(paramIndex));
  const float engineValue =
      (isEnum || spec == nullptr) ? normalizedValue
                                  : spec->fromNormalised(normalizedValue);

  if (isInputFx) {
    audioEngine.setNamedEffectParameter(effectName, paramIndex, engineValue);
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
                                             paramIndex, engineValue);
    return;
  }

  for (int trackIndex = 0; trackIndex < 5; ++trackIndex) {
    if (mainComponent.loopTracks[trackIndex] == nullptr) continue;
    if (menuState.paramsActuallyDifferFromMaster(trackIndex, effectName))
      continue;
    audioEngine.setTrackNamedEffectParameter(trackIndex, effectName,
                                             paramIndex, engineValue);
  }
  if (paramIndex == menuState.getMainParameterIndex(effectName, false))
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
