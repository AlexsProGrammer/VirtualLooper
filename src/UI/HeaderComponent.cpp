#include "HeaderComponent.h"

#include "../AudioEngine.h"
#include "../SettingsManager.h"
#include "MenuStateManager.h"

HeaderComponent::HeaderComponent(AudioEngine& engine,
                                 MenuStateManager& menuStateManager,
                                 SettingsManager& settings)
    : audioEngine(engine),
      menuState(menuStateManager),
      settingsManager(settings) {
  // --- Setup all UI Components ---

  // Input FX Knob
  inputFxKnob.setSliderStyle(juce::Slider::RotaryVerticalDrag);
  inputFxKnob.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
  inputFxKnob.setRange(0.0, 1.0, 0.01);
  inputFxKnob.setValue(0.5);
  inputFxKnob.setEnabled(false);
  addAndMakeVisible(inputFxKnob);
  inputFxLabel.setText("INPUT FX", juce::dontSendNotification);
  inputFxLabel.setJustificationType(juce::Justification::centred);
  addAndMakeVisible(inputFxLabel);

  // Input Edit Button
  inputEditButton.setButtonText("EDIT");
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
  audioEngine.setInputGain(settingsManager.getDefaultInputGain());
  addAndMakeVisible(inputVolumeKnob);
  inputVolumeLabel.setText(" INPUT\nVOLUME", juce::dontSendNotification);
  inputVolumeLabel.setJustificationType(juce::Justification::centred);
  inputVolumeLabel.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(),
                                      10.0f, juce::Font::plain));
  addAndMakeVisible(inputVolumeLabel);

  // Display Box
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

  // Input Route Knob
  inputRouteKnob.setSliderStyle(juce::Slider::RotaryVerticalDrag);
  inputRouteKnob.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
  inputRouteKnob.setRange(0.0, 1.0, 0.01);
  inputRouteKnob.setValue(settingsManager.getDefaultInputRouteVolume(),
                          juce::dontSendNotification);
  audioEngine.setInputRouteVolume(settingsManager.getDefaultInputRouteVolume());
  addAndMakeVisible(inputRouteKnob);

  inputRouteLabel.setText("INPUT\nROUTE", juce::dontSendNotification);
  inputRouteLabel.setJustificationType(juce::Justification::centred);
  inputRouteLabel.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(),
                                     10.0f, juce::Font::plain));
  addAndMakeVisible(inputRouteLabel);

  // Menu and Track Buttons
  menuButtonLeft.setButtonText("MENU");
  addAndMakeVisible(menuButtonLeft);
  trackButtonLeft.setButtonText("TRACK");
  addAndMakeVisible(trackButtonLeft);

  // Enter and Exit Buttons
  enterButton.setButtonText("ENTER");
  addAndMakeVisible(enterButton);
  exitButton.setButtonText("EXIT");
  addAndMakeVisible(exitButton);

  // Value Knob
  valueKnob.setSliderStyle(juce::Slider::RotaryVerticalDrag);
  valueKnob.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
  valueKnob.setRange(0.0, 1.0, 0.01);
  valueKnob.setRotaryParameters(0.0f, 2.0f * juce::MathConstants<float>::pi,
                                false);
  valueKnob.setValue(0.8);
  addAndMakeVisible(valueKnob);

  // Output Level Knob
  outputLevelKnob.setSliderStyle(juce::Slider::RotaryVerticalDrag);
  outputLevelKnob.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
  outputLevelKnob.setRange(0.0, 1.0, 0.01);
  outputLevelKnob.setValue(settingsManager.getDefaultMainVolume(),
                           juce::dontSendNotification);
  audioEngine.setMainVolume(settingsManager.getDefaultMainVolume());
  addAndMakeVisible(outputLevelKnob);
  outputLevelLabel.setText(" OUTPUT\nVOLUME", juce::dontSendNotification);
  outputLevelLabel.setJustificationType(juce::Justification::centred);
  outputLevelLabel.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(),
                                      10.0f, juce::Font::plain));
  addAndMakeVisible(outputLevelLabel);

  // Track FX Knob
  trackFxKnob.setSliderStyle(juce::Slider::RotaryVerticalDrag);
  trackFxKnob.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
  trackFxKnob.setRange(0.0, 1.0, 0.01);
  trackFxKnob.setValue(0.5);
  trackFxKnob.setEnabled(false);
  addAndMakeVisible(trackFxKnob);
  trackFxLabel.setText("TRACK FX", juce::dontSendNotification);
  trackFxLabel.setJustificationType(juce::Justification::centred);
  addAndMakeVisible(trackFxLabel);

  // Track Edit Button
  trackEditButton.setButtonText("EDIT");
  addAndMakeVisible(trackEditButton);
  trackEditLabel.setText("(FX BANK: HOLD)", juce::dontSendNotification);
  trackEditLabel.setJustificationType(juce::Justification::centred);
  trackEditLabel.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(),
                                    10.0f, juce::Font::plain));
  addAndMakeVisible(trackEditLabel);

  // Input FX Buttons (A B C D)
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

  // Create visualizers with configuration
  inputLevelVisualizer = std::make_unique<AdvancedAudioVisualizerComponent>();
  inputLevelVisualizer->setNumBars(6);
  inputLevelVisualizer->setThresholds(0.65f, 0.85f);
  addAndMakeVisible(inputLevelVisualizer.get());

  outputLevelVisualizer = std::make_unique<AdvancedAudioVisualizerComponent>();
  outputLevelVisualizer->setNumBars(6);
  outputLevelVisualizer->setThresholds(0.65f, 0.85f);
  addAndMakeVisible(outputLevelVisualizer.get());

  // Register listeners for buttons
  inputEditButton.addListener(this);
  inputEditButton.addMouseListener(this, false);
  trackEditButton.addListener(this);
  trackEditButton.addMouseListener(this, false);
  enterButton.addListener(this);
  exitButton.addListener(this);
  exitButton.addMouseListener(this, false);
  menuButtonLeft.addListener(this);
  trackButtonLeft.addListener(this);

  // Register listeners for sliders
  inputVolumeKnob.addListener(this);
  outputLevelKnob.addListener(this);
  inputRouteKnob.addListener(this);
  inputFxKnob.addListener(this);
  trackFxKnob.addListener(this);
  valueKnob.addListener(this);

  // Initialize metronome button color
  updateMetronomeButtonColor();

  // Start timer for hold animations
  startTimer(50);
}

HeaderComponent::~HeaderComponent() {
  stopTimer();

  // Clean up button listeners
  inputEditButton.removeListener(this);
  trackEditButton.removeListener(this);
  enterButton.removeListener(this);
  exitButton.removeListener(this);
  menuButtonLeft.removeListener(this);
  trackButtonLeft.removeListener(this);
  inputFxButtonA.removeListener(this);
  inputFxButtonB.removeListener(this);
  inputFxButtonC.removeListener(this);
  inputFxButtonD.removeListener(this);
  tapTempoButton.removeListener(this);
  metronomeStartStopButton.removeListener(this);

  // Clean up slider listeners
  inputVolumeKnob.removeListener(this);
  outputLevelKnob.removeListener(this);
  inputRouteKnob.removeListener(this);
  inputFxKnob.removeListener(this);
  trackFxKnob.removeListener(this);
  valueKnob.removeListener(this);
}

void HeaderComponent::paint(juce::Graphics& g) {
  // Helper to draw button hold effects (orange color for general buttons)
  auto drawButtonHoldEffect = [&](juce::Button& button, bool isBeingHeld,
                                  juce::int64 buttonMouseDownTime) {
    if (isBeingHeld) {
      auto elapsed = juce::Time::currentTimeMillis() - buttonMouseDownTime;
      float holdMs = settingsManager.getButtonHoldDuration() * 1000.0f;
      float percentComplete = juce::jmin(1.0f, static_cast<float>(elapsed) / holdMs);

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

  // Helper to draw FX button hold effects (red to purple color)
  auto drawFXButtonHoldHighlight = [&](juce::Button& button, bool isBeingHeld,
                                       juce::int64 mouseDownTime) {
    if (isBeingHeld) {
      auto elapsed = juce::Time::currentTimeMillis() - mouseDownTime;
      float holdMs = settingsManager.getButtonHoldDuration() * 1000.0f;
      float percentComplete = juce::jmin(1.0f, static_cast<float>(elapsed) / holdMs);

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

  // Draw hold effects for Input FX buttons (A B C D)
  drawFXButtonHoldHighlight(inputFxButtonA, isInputFxButtonABeingHeld,
                            inputFxButtonAMouseDownTime);
  drawFXButtonHoldHighlight(inputFxButtonB, isInputFxButtonBBeingHeld,
                            inputFxButtonBMouseDownTime);
  drawFXButtonHoldHighlight(inputFxButtonC, isInputFxButtonCBeingHeld,
                            inputFxButtonCMouseDownTime);
  drawFXButtonHoldHighlight(inputFxButtonD, isInputFxButtonDBeingHeld,
                            inputFxButtonDMouseDownTime);

  // Draw hold effects for edit buttons
  drawButtonHoldEffect(inputEditButton, isInputEditButtonBeingHeld,
                       inputEditButtonMouseDownTime);
  drawButtonHoldEffect(trackEditButton, isTrackEditButtonBeingHeld,
                       trackEditButtonMouseDownTime);
  drawButtonHoldEffect(exitButton, isExitButtonBeingHeld,
                       exitButtonMouseDownTime);

  // Draw hold effects for Tap Tempo and Metronome buttons
  drawButtonHoldEffect(tapTempoButton, isTapTempoButtonBeingHeld,
                       tapTempoButtonMouseDownTime);
  drawButtonHoldEffect(metronomeStartStopButton, isMetronomeButtonBeingHeld,
                       metronomeButtonMouseDownTime);
}

void HeaderComponent::resized() {
  // Get the component bounds
  auto totalArea = getLocalBounds();

  // Calculate responsive sizes based on PARENT window dimensions
  int windowWidth = getParentWidth();
  int windowHeight = getParentHeight();

  // Default sizes
  int topSectionHeight = 150;
  int middleSectionHeight = 50;
  int margin = 10;
  int knobSizeLarge = 100;
  int knobSizeSmall = 50;
  int buttonSizeSmall = 40;
  int displayWidth = 200;
  int displayHeight = 80;
  int buttonSizeMediumWidth = 80;
  int buttonSizeMediumHeight = 40;

  // Adjust sizes based on window dimensions
  if (windowHeight < 600 || windowWidth < 900) {
    // Small device
    topSectionHeight = 100;
    middleSectionHeight = 36;
    margin = 5;
    knobSizeLarge = 60;
    knobSizeSmall = 44;
    buttonSizeSmall = 26;
    displayWidth = 150;
    displayHeight = 40;
    buttonSizeMediumWidth = 54;
    buttonSizeMediumHeight = 26;
  } else if (windowHeight > 1000 || windowWidth > 1600) {
    // Large device
    topSectionHeight = 200;
    middleSectionHeight = 70;
    margin = 18;
    knobSizeLarge = 140;
    knobSizeSmall = 80;
    buttonSizeSmall = 60;
    displayWidth = 320;
    displayHeight = 120;
    buttonSizeMediumWidth = 120;
    buttonSizeMediumHeight = 60;
  }

  // -- TOP SECTION --
  juce::Rectangle<int> topSectionBounds =
      totalArea.removeFromTop(topSectionHeight).reduced(margin);

  // Left side components - INPUT FX knob
  inputFxKnob.setBounds(topSectionBounds.removeFromLeft(knobSizeLarge));
  inputFxLabel.setBounds(inputFxKnob.getX(), inputFxKnob.getBottom() - 20,
                         inputFxKnob.getWidth(), 20);

  // Input Edit button and Input Volume knob area
  juce::Rectangle<int> inputAreaRight =
      topSectionBounds.removeFromLeft(buttonSizeSmall + knobSizeSmall + margin * 2);
  inputEditButton.setBounds(
      inputAreaRight.removeFromTop(buttonSizeSmall).reduced(0, 5));
  inputEditLabel.setBounds(inputEditButton.getX(), inputEditButton.getBottom(),
                           inputEditButton.getWidth(), 15);
  inputVolumeKnob.setBounds(inputAreaRight.getX(), inputEditLabel.getBottom() + 5,
                            knobSizeSmall, displayHeight);
  inputVolumeLabel.setBounds(inputVolumeKnob.getX(),
                             inputVolumeKnob.getBottom() - 10,
                             inputVolumeKnob.getWidth(), 20);

  // Right side components - TRACK FX knob
  juce::Rectangle<int> rightArea = topSectionBounds.removeFromRight(
      knobSizeLarge + buttonSizeSmall + knobSizeSmall + margin * 3);

  trackFxKnob.setBounds(rightArea.removeFromRight(knobSizeLarge));
  trackFxLabel.setBounds(trackFxKnob.getX(), trackFxKnob.getBottom() - 20,
                         trackFxKnob.getWidth(), 20);

  // Track Edit button and Output Volume knob area
  juce::Rectangle<int> trackAreaLeft =
      rightArea.removeFromRight(buttonSizeSmall + knobSizeSmall + margin * 2);
  trackEditButton.setBounds(
      trackAreaLeft.removeFromTop(buttonSizeSmall).reduced(0, 5));
  trackEditLabel.setBounds(trackEditButton.getX(), trackEditButton.getBottom(),
                           trackEditButton.getWidth(), 15);
  outputLevelKnob.setBounds(trackAreaLeft.getX() + knobSizeSmall + margin, 
                            trackEditLabel.getBottom() + 5,
                            knobSizeSmall, displayHeight);
  outputLevelLabel.setBounds(outputLevelKnob.getX(),
                             outputLevelKnob.getBottom() - 10,
                             outputLevelKnob.getWidth(), 20);

  // Center components
  int centerX = totalArea.getWidth() / 2 + margin;

  // Display area in the center
  displayBox.setBounds(centerX - displayWidth / 2,
                       topSectionBounds.getCentreY() - displayHeight / 2 - 20 + margin,
                       displayWidth, displayHeight);

  // Buttons around the display
  int button_spacing = 10;
  menuButtonLeft.setBounds(displayBox.getX() - buttonSizeSmall - margin,
                           displayBox.getY() + button_spacing + 4,
                           buttonSizeSmall, buttonSizeSmall / 2);
  trackButtonLeft.setBounds(displayBox.getX() - buttonSizeSmall - margin,
                            menuButtonLeft.getBottom() + button_spacing,
                            buttonSizeSmall, buttonSizeSmall / 2);

  // Position input route knob to the left of the menu buttons
  inputRouteKnob.setBounds(menuButtonLeft.getX() - knobSizeSmall - margin + 5,
                           displayBox.getY() + button_spacing - 10,
                           knobSizeSmall, displayHeight);

  // Position the label beneath the knob
  inputRouteLabel.setBounds(inputRouteKnob.getX(),
                            inputRouteKnob.getBottom() - 10,
                            inputRouteKnob.getWidth(), 20);

  enterButton.setBounds(displayBox.getRight() + margin,
                        displayBox.getY() + button_spacing + 4, buttonSizeSmall,
                        buttonSizeSmall / 2);
  exitButton.setBounds(displayBox.getRight() + margin,
                       enterButton.getBottom() + button_spacing,
                       buttonSizeSmall, buttonSizeSmall / 2);
  valueKnob.setBounds(enterButton.getRight() + margin - 5,
                      displayBox.getY() + button_spacing - 10, knobSizeSmall,
                      displayHeight);

  // Position visualizers - use displayHeight for proper vertical size
  if (inputLevelVisualizer != nullptr)
    inputLevelVisualizer->setBounds(inputVolumeKnob.getRight() + 5,
                                    inputVolumeKnob.getY(),
                                    40, displayHeight);

  if (outputLevelVisualizer != nullptr)
    outputLevelVisualizer->setBounds(outputLevelKnob.getX() - 45,
                                     outputLevelKnob.getY(),
                                     40, displayHeight);

  // -- MIDDLE SECTION (Input FX A B C D and Metronome/Tap Tempo buttons) --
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

  // Calculate position for tempo buttons (center-right area)
  int tempoBlockWidth = (buttonSizeMediumWidth * 2) + margin;
  int tempoBlockStartX = centerX + displayWidth / 2 - tempoBlockWidth / 2;

  metronomeStartStopButton.setBounds(tempoBlockStartX, buttonRowY,
                                     buttonSizeMediumWidth,
                                     buttonSizeMediumHeight);

  tapTempoButton.setBounds(metronomeStartStopButton.getRight() + margin,
                           buttonRowY, buttonSizeMediumWidth,
                           buttonSizeMediumHeight);
}

void HeaderComponent::timerCallback() {
  // Repaint if any button is being held for visual animation
  if (isInputEditButtonBeingHeld || isTrackEditButtonBeingHeld ||
      isExitButtonBeingHeld || isInputFxButtonABeingHeld ||
      isInputFxButtonBBeingHeld || isInputFxButtonCBeingHeld ||
      isInputFxButtonDBeingHeld || isTapTempoButtonBeingHeld ||
      isMetronomeButtonBeingHeld) {
    repaint();
  }
}

void HeaderComponent::buttonClicked(juce::Button* button) {
  // Delegate to listener (MainComponent)
  if (listener != nullptr) {
    listener->headerButtonClicked(button);
  }
}

void HeaderComponent::sliderValueChanged(juce::Slider* slider) {
  // Delegate to listener (MainComponent)
  if (listener != nullptr) {
    listener->headerSliderValueChanged(slider);
  }
}

void HeaderComponent::mouseDown(const juce::MouseEvent& event) {
  // Delegate to listener (MainComponent) with source component
  if (listener != nullptr) {
    juce::Component* source = event.originalComponent;
    listener->headerMouseDown(source, event);
  }
}

void HeaderComponent::mouseUp(const juce::MouseEvent& event) {
  // Delegate to listener (MainComponent) with source component
  if (listener != nullptr) {
    juce::Component* source = event.originalComponent;
    listener->headerMouseUp(source, event);
  }
}

void HeaderComponent::mouseExit(const juce::MouseEvent& event) {
  // Delegate to listener (MainComponent) with source component
  if (listener != nullptr) {
    juce::Component* source = event.originalComponent;
    listener->headerMouseExit(source, event);
  }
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

void HeaderComponent::setBPM(int bpm) {
  audioEngine.setBPM(bpm);
}

void HeaderComponent::setMetronomeActive(bool active) {
  audioEngine.setMetronomeActive(active);
  updateMetronomeButtonColor();
}

void HeaderComponent::applySettings() {
  inputVolumeKnob.setValue(settingsManager.getDefaultInputGain(),
                           juce::dontSendNotification);
  outputLevelKnob.setValue(settingsManager.getDefaultMainVolume(),
                           juce::dontSendNotification);
  updateMetronomeButtonColor();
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
