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
  // --- Setup all UI Components (one-to-one copy from
  // MainComponent::setupUIComponents) ---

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

  // Create visualizers
  inputLevelVisualizer = std::make_unique<AdvancedAudioVisualizerComponent>();
  addAndMakeVisible(inputLevelVisualizer.get());

  outputLevelVisualizer = std::make_unique<AdvancedAudioVisualizerComponent>();
  addAndMakeVisible(outputLevelVisualizer.get());

  // Register listeners
  inputEditButton.addListener(this);
  inputEditButton.addMouseListener(
      this, false);  // Add mouse listener for hold detection
  trackEditButton.addListener(this);
  trackEditButton.addMouseListener(
      this, false);  // Add mouse listener for hold detection
  enterButton.addListener(this);
  exitButton.addListener(this);
  exitButton.addMouseListener(this,
                              false);  // Add mouse listener for hold detection
  menuButtonLeft.addListener(this);
  trackButtonLeft.addListener(this);

  inputVolumeKnob.addListener(this);
  outputLevelKnob.addListener(this);
  inputRouteKnob.addListener(this);
  inputFxKnob.addListener(this);
  trackFxKnob.addListener(this);
  valueKnob.addListener(this);
}

HeaderComponent::~HeaderComponent() {
  // Clean up listeners
  inputEditButton.removeListener(this);
  trackEditButton.removeListener(this);
  enterButton.removeListener(this);
  exitButton.removeListener(this);
  menuButtonLeft.removeListener(this);
  trackButtonLeft.removeListener(this);

  inputVolumeKnob.removeListener(this);
  outputLevelKnob.removeListener(this);
  inputRouteKnob.removeListener(this);
  inputFxKnob.removeListener(this);
  trackFxKnob.removeListener(this);
  valueKnob.removeListener(this);
}

void HeaderComponent::paint(juce::Graphics& g) {
  // Background is handled by parent component
}

void HeaderComponent::resized() {
  // Get the component bounds
  auto totalArea = getLocalBounds();

  // Calculate responsive sizes based on PARENT window dimensions (not component
  // bounds) This matches the original MainComponent behavior
  int windowWidth = getParentWidth();
  int windowHeight = getParentHeight();

  // Default sizes (matching original MainComponent defaults)
  int margin = 10;
  int knobSizeLarge = 100;
  int knobSizeSmall = 50;
  int buttonSizeSmall = 40;
  int displayWidth = 200;
  int displayHeight = 80;

  // Adjust sizes based on window dimensions (same logic as MainComponent)
  if (windowHeight < 600 || windowWidth < 900) {
    // Small device (phone/small tablet) - reduce all sizes
    margin = 5;
    knobSizeLarge = 60;
    knobSizeSmall = 44;
    buttonSizeSmall = 26;
    displayWidth = 150;
    displayHeight = 40;
  } else if (windowHeight > 1000 || windowWidth > 1600) {
    // Large device (big tablet/desktop) - increase all sizes
    margin = 18;
    knobSizeLarge = 140;
    knobSizeSmall = 80;
    buttonSizeSmall = 60;
    displayWidth = 320;
    displayHeight = 120;
  }

  // Apply margin to the total area
  auto headerArea = totalArea.reduced(margin);

  // Left side components
  inputFxKnob.setBounds(headerArea.removeFromLeft(knobSizeLarge));
  inputFxLabel.setBounds(inputFxKnob.getX(), inputFxKnob.getBottom() - 20,
                         inputFxKnob.getWidth(), 20);

  juce::Rectangle<int> inputAreaRight =
      headerArea.removeFromLeft(buttonSizeSmall + knobSizeSmall + margin);
  inputEditButton.setBounds(
      inputAreaRight.removeFromTop(buttonSizeSmall).reduced(0, 5));
  inputEditLabel.setBounds(inputEditButton.getX(), inputEditButton.getBottom(),
                           inputEditButton.getWidth(), 15);
  inputVolumeKnob.setBounds(inputAreaRight.reduced(0, 20));
  inputVolumeLabel.setBounds(inputVolumeKnob.getX(),
                             inputVolumeKnob.getBottom(),
                             inputVolumeKnob.getWidth(), 20);

  // Right side components
  juce::Rectangle<int> rightArea = headerArea.removeFromRight(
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
  outputLevelKnob.setBounds(trackAreaLeft.reduced(0, 20));
  outputLevelLabel.setBounds(outputLevelKnob.getX(),
                             outputLevelKnob.getBottom(),
                             outputLevelKnob.getWidth(), 20);

  // Center components
  int centerX = totalArea.getWidth() / 2;

  // Display area in the center
  displayBox.setBounds(centerX - displayWidth / 2,
                       headerArea.getCentreY() - displayHeight / 2 - 20,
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
  // Delegate to listener (MainComponent)
  if (listener != nullptr) {
    listener->headerMouseDown(event);
  }
}

void HeaderComponent::mouseUp(const juce::MouseEvent& event) {
  // Delegate to listener (MainComponent)
  if (listener != nullptr) {
    listener->headerMouseUp(event);
  }
}

void HeaderComponent::mouseExit(const juce::MouseEvent& event) {
  // Delegate to listener (MainComponent)
  if (listener != nullptr) {
    listener->headerMouseExit(event);
  }
}
