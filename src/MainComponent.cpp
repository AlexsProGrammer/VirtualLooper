#include "MainComponent.h"

#include "AudioSessionManager.h"
#include "Tests/TestRunner.h"
#include "UI/HeaderComponent.h"
#include "UI/MenuStateManager.h"

// Macros to redirect header component member access to HeaderComponent getters
// This allows existing code to continue working without manual replacements
#define inputFxKnob headerComponent->getInputFxKnob()
#define inputVolumeKnob headerComponent->getInputVolumeKnob()
#define outputLevelKnob headerComponent->getOutputLevelKnob()
#define trackFxKnob headerComponent->getTrackFxKnob()
#define inputRouteKnob headerComponent->getInputRouteKnob()
#define valueKnob headerComponent->getValueKnob()
#define inputEditButton headerComponent->getInputEditButton()
#define trackEditButton headerComponent->getTrackEditButton()
#define menuButtonLeft headerComponent->getMenuButtonLeft()
#define trackButtonLeft headerComponent->getTrackButtonLeft()
#define enterButton headerComponent->getEnterButton()
#define exitButton headerComponent->getExitButton()
#define displayBox headerComponent->getDisplayBox()
#define inputLevelVisualizer headerComponent->getInputLevelVisualizer()
#define outputLevelVisualizer headerComponent->getOutputLevelVisualizer()
#define isInputEditButtonBeingHeld \
  headerComponent->getIsInputEditButtonBeingHeld()
#define isTrackEditButtonBeingHeld \
  headerComponent->getIsTrackEditButtonBeingHeld()
#define isExitButtonBeingHeld headerComponent->getIsExitButtonBeingHeld()
#define inputEditButtonMouseDownTime \
  headerComponent->getInputEditButtonMouseDownTime()
#define trackEditButtonMouseDownTime \
  headerComponent->getTrackEditButtonMouseDownTime()
#define exitButtonMouseDownTime headerComponent->getExitButtonMouseDownTime()

// Macros for Input FX buttons (A B C D)
#define inputFxButtonA headerComponent->getInputFxButtonA()
#define inputFxButtonB headerComponent->getInputFxButtonB()
#define inputFxButtonC headerComponent->getInputFxButtonC()
#define inputFxButtonD headerComponent->getInputFxButtonD()
#define isInputFxButtonABeingHeld headerComponent->getIsInputFxButtonABeingHeld()
#define isInputFxButtonBBeingHeld headerComponent->getIsInputFxButtonBBeingHeld()
#define isInputFxButtonCBeingHeld headerComponent->getIsInputFxButtonCBeingHeld()
#define isInputFxButtonDBeingHeld headerComponent->getIsInputFxButtonDBeingHeld()
#define inputFxButtonAMouseDownTime headerComponent->getInputFxButtonAMouseDownTime()
#define inputFxButtonBMouseDownTime headerComponent->getInputFxButtonBMouseDownTime()
#define inputFxButtonCMouseDownTime headerComponent->getInputFxButtonCMouseDownTime()
#define inputFxButtonDMouseDownTime headerComponent->getInputFxButtonDMouseDownTime()

// Macros for Tap Tempo and Metronome buttons
#define tapTempoButton headerComponent->getTapTempoButton()
#define metronomeStartStopButton headerComponent->getMetronomeStartStopButton()
#define isTapTempoButtonBeingHeld headerComponent->getIsTapTempoButtonBeingHeld()
#define isMetronomeButtonBeingHeld headerComponent->getIsMetronomeButtonBeingHeld()
#define tapTempoButtonMouseDownTime headerComponent->getTapTempoButtonMouseDownTime()
#define metronomeButtonMouseDownTime headerComponent->getMetronomeButtonMouseDownTime()

enum MenuIDs {
  SaveProject = 1001,
  LoadProject,
  ExportWAV,
  ExportMP3,
  Settings,
  DebugOscillator = 1100,
  RunTests
};

MainComponent::MainComponent()
    : lookAndFeel(settingsManager)  // Pass settingsManager to LookAndFeel
{
  setSize(1000, 700);  // Adjust size as needed

  // Log initialization info
  juce::Logger::writeToLog("============================================");
  juce::Logger::writeToLog("MainComponent: Initializing...");
  juce::Logger::writeToLog(
      "Working directory: " +
      juce::File::getCurrentWorkingDirectory().getFullPathName());
  juce::Logger::writeToLog("Platform: " +
                           juce::SystemStats::getOperatingSystemName());
  juce::Logger::writeToLog("Device: " +
                           juce::SystemStats::getDeviceDescription());

  // Set up all UI components first
  setupUIComponents();

  // Create and add HeaderComponent (note: constructor order is AudioEngine, MenuStateManager, SettingsManager)
  headerComponent = std::make_unique<HeaderComponent>(
      audioEngine, menuState, settingsManager);
  headerComponent->setListener(this);
  addAndMakeVisible(*headerComponent);

  // Request audio permissions and initialize audio system
  AudioSessionManager::requestAudioPermissions([this](bool granted) {
    if (granted) {
      juce::Logger::writeToLog(
          "Audio permissions granted. Setting up audio...");

      // Initialize audio with error handling
      initializeAudio();
    } else {
      // Handle denied permissions
      juce::Logger::writeToLog(
          "Audio permissions denied. Input recording will not be available.");
      displayBox.setText(
          "ERROR: Audio recording permission denied.\nSome features will be "
          "unavailable.");

      // Still set up audio output only (no input)
      setAudioChannels(0, 2);
    }
  });

  // Continue with non-audio initialization
  createMenuBar();
  addAndMakeVisible(menuBar);

  // Initialize keybinding manager FIRST before creating tracks
  juce::Logger::writeToLog("Initializing KeybindingManager");
  keybindingManager = std::make_unique<KeybindingManager>(*this);

  // Initialize InputController
  inputController = std::make_unique<InputController>(*this);
  // Set hold time from settings
  inputController->setHoldTime(settingsManager.getButtonHoldDuration());

  addKeyListener(keybindingManager->getCommandManager().getKeyMappings());
  // Add InputController as key listener for direct handling
  addKeyListener(inputController.get());

  setWantsKeyboardFocus(true);
  setMouseClickGrabsKeyboardFocus(false);

  // let KeybindingManager be the only target
  keybindingManager->getCommandManager().setFirstCommandTarget(
      keybindingManager.get());

  // Initialize loop tracks
  initializeLoopTracks();
  // Update UI to reflect the initial state
  resized();

  // Start UI timer
  startTimer(50);

  // Initialize engine parameters from settings
  audioEngine.setBPM(settingsManager.getDefaultBPM());
  audioEngine.setMetronomeActive(settingsManager.getDefaultMetronomeEnabled());

  // Initialize effect parameter maps with default values (0.5f instead of
  // default 0.0f)
  for (auto& fx : menuState.inputEffects) {
    auto& params = menuState.inputEffectParams[fx];
    for (int i = 0; i < 10; ++i) {  // Initialize all 10 parameters
      params.params[i] = 0.5f;      // Set default to middle position
    }
  }

  for (auto& fx : menuState.trackEffects) {
    auto& params = menuState.trackEffectParams[fx];
    for (int i = 0; i < 10; ++i) {
      params.params[i] = 0.5f;
    }
  }

  // Make sure buttons use buttonClicked(...)
  trackEditButton.addListener(this);
  enterButton.addListener(this);
  exitButton.addListener(this);
  allStartStopButton.addListener(this);
  menuButtonLeft.addListener(this);
  trackButtonLeft.addListener(this);

  // Add mouse listeners for buttons
  trackEditButton.addMouseListener(this, false);
  exitButton.addMouseListener(this, false);
  allStartStopButton.addMouseListener(this, false);

  // Add listeners for all knobs
  trackFxKnob.addListener(this);
  valueKnob.addListener(this);
  inputRouteKnob.addListener(this);

  // Add listeners for Track FX buttons
  trackFxButtonA.addListener(this);
  trackFxButtonB.addListener(this);
  trackFxButtonC.addListener(this);
  trackFxButtonD.addListener(this);

  // Add mouse listeners for Track FX buttons
  trackFxButtonA.addMouseListener(this, false);
  trackFxButtonB.addMouseListener(this, false);
  trackFxButtonC.addMouseListener(this, false);
  trackFxButtonD.addMouseListener(this, false);

  updateAllStartStopButtonColor();  // Initialize allstartstop button color

  // Verify that effect infos are properly populated
  for (auto& effectName : menuState.inputEffects) {
    if (menuState.inputEffectInfos.find(effectName) !=
        menuState.inputEffectInfos.end()) {
      auto& effect = menuState.inputEffectInfos.at(effectName);
    } else {
      juce::Logger::writeToLog("ERROR: Input effect info missing for: " +
                               effectName);
    }
  }

  for (auto& effectName : menuState.trackEffects) {
    if (menuState.trackEffectInfos.find(effectName) !=
        menuState.trackEffectInfos.end()) {
      auto& effect = menuState.trackEffectInfos.at(effectName);
    } else {
      juce::Logger::writeToLog("ERROR: Track effect info missing for: " +
                               effectName);
    }
  }

  // Pass the MenuStateManager to AudioEngine
  audioEngine.setMenuStateManager(&menuState);

  // Set up the settings value change callback
  menuState.settingValueChangedCallback = [this](const juce::String& settingID,
                                                 float value) {
    handleSettingValueChanged(settingID, value);
  };

  // After all initialization is complete, sync the values from AudioEngine to
  // Menu
  syncAudioEngineSettingsToMenu();

  // ShortHoldDetector logic moved to InputController

  // Register loop tracks with the keybinding manager
  for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
    if (loopTracks[static_cast<size_t>(i)] != nullptr) {
      keybindingManager->registerLoopTrack(
          i, loopTracks[static_cast<size_t>(i)].get());
      DBG("Registered loop track " + juce::String(i) +
          " with keybinding manager");
    }
  }
}

MainComponent::~MainComponent() {
  // Ensure oscillator is destroyed before AudioEngine
  oscillatorWindow = nullptr;

  setLookAndFeel(nullptr);
  shutdownAudio();
}

// Add these two helper methods to MainComponent.cpp
void MainComponent::setupUIComponents() {
  // NOTE: Top section components (display, buttons, knobs) are now in HeaderComponent
  // Only set up middle section components here

  // --- Middle Section ---
  allStartStopButton.setButtonText("START/\nSTOP");
  addAndMakeVisible(allStartStopButton);
  undoRedoButton.setButtonText("UNDO/\nREDO");
  addAndMakeVisible(undoRedoButton);

  menuKnob1.setSliderStyle(juce::Slider::RotaryVerticalDrag);
  menuKnob1.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
  menuKnob1.setRange(0.0, 1.0, 0.01);
  menuKnob1.setValue(0.5);
  addAndMakeVisible(menuKnob1);
  menuKnob2.setSliderStyle(juce::Slider::RotaryVerticalDrag);
  menuKnob2.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
  menuKnob2.setRange(0.0, 1.0, 0.01);
  menuKnob2.setValue(0.5);
  addAndMakeVisible(menuKnob2);
  menuKnob3.setSliderStyle(juce::Slider::RotaryVerticalDrag);
  menuKnob3.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
  menuKnob3.setRange(0.0, 1.0, 0.01);
  menuKnob3.setValue(0.5);
  addAndMakeVisible(menuKnob3);
  menuKnob4.setSliderStyle(juce::Slider::RotaryVerticalDrag);
  menuKnob4.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
  menuKnob4.setRange(0.0, 1.0, 0.01);
  menuKnob4.setValue(0.5);
  addAndMakeVisible(menuKnob4);

  trackFxButtonA.setButtonText("A");
  addAndMakeVisible(trackFxButtonA);
  trackFxButtonB.setButtonText("B");
  addAndMakeVisible(trackFxButtonB);
  trackFxButtonC.setButtonText("C");
  addAndMakeVisible(trackFxButtonC);
  trackFxButtonD.setButtonText("D");
  addAndMakeVisible(trackFxButtonD);

  // Apply the custom look and feel
  setLookAndFeel(&lookAndFeel);

  // Create menu bar
  createMenuBar();
  addAndMakeVisible(menuBar);
}

void MainComponent::initializeAudio() {
  juce::Logger::writeToLog("Initializing audio system...");

  try {
    // First try the full setup with input and output
    setAudioChannels(2, 2);
    juce::Logger::writeToLog(
        "Audio system initialized with 2 input, 2 output channels");
  } catch (const std::exception& e) {
    juce::Logger::writeToLog("ERROR initializing full audio: " +
                             juce::String(e.what()));

    try {
      // Try again with output only
      juce::Logger::writeToLog("Trying output-only audio...");
      setAudioChannels(0, 2);
      juce::Logger::writeToLog("Audio initialized with output only");

      // Show warning to the user
      displayBox.setText(
          "WARNING: Input audio unavailable.\nPlayback only mode enabled.");
    } catch (const std::exception& e2) {
      juce::Logger::writeToLog("CRITICAL ERROR: Failed to initialize audio: " +
                               juce::String(e2.what()));
      displayBox.setText("CRITICAL ERROR:\nAudio system failed to initialize.");
    }
  }
}

void MainComponent::initializeLoopTracks() {
  // Loop track creation with enhanced error checking
  juce::Logger::writeToLog("Creating " + juce::String(NUM_LOOP_TRACKS) +
                           " loop tracks");

  for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
    juce::Logger::writeToLog("Initializing LoopTrackComponent " +
                             juce::String(i));

    // Make sure we create each track only once
    if (loopTracks[static_cast<size_t>(i)] != nullptr) {
      juce::Logger::writeToLog("WARNING: Overwriting existing track " +
                               juce::String(i));
    }

    // Create track
    loopTracks[static_cast<size_t>(i)].reset(
        new LoopTrackComponent(i, audioEngine, settingsManager, menuState));

    if (loopTracks[static_cast<size_t>(i)] == nullptr) {
      juce::Logger::writeToLog("ERROR: Failed to create LoopTrackComponent " +
                               juce::String(i));
      continue;
    }

    // Add to component hierarchy
    addAndMakeVisible(loopTracks[static_cast<size_t>(i)].get());

    // Verify the track was added to the component hierarchy correctly
    if (!loopTracks[static_cast<size_t>(i)]->isVisible()) {
      juce::Logger::writeToLog("WARNING: LoopTrackComponent " +
                               juce::String(i) + " is not visible");
    }
  }

  // Move the keybinding registration to AFTER all tracks are fully created and
  // added
  juce::Logger::writeToLog("Registering tracks with KeybindingManager");

  // Ensure keybindingManager is created before registering tracks
  if (keybindingManager == nullptr) {
    juce::Logger::writeToLog(
        "ERROR: keybindingManager is null when registering tracks");
    return;
  }

  // Register each track
  for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
    if (loopTracks[static_cast<size_t>(i)] != nullptr) {
      keybindingManager->registerLoopTrack(
          i, loopTracks[static_cast<size_t>(i)].get());
    }
  }
}

void MainComponent::paint(juce::Graphics& g) {
  // Set component name for identification by LoopTrackComponent
  setName("MainComponent");

  g.fillAll(
      getLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId));
  g.setColour(juce::Colours::white);
  // g.setFont (15.0f);
  // g.drawFittedText ("Hello MainComponent!", getLocalBounds(),
  // juce::Justification::centred, 1);

  // create juce func for button void to udpate appearnce
  // auto drawButtonHoldEffect = [&](juce::Button* button, juce::int64
  // buttonMouseDownTime) {
  auto drawButtonHoldEffect = [&](juce::Button& button, bool isBeingHeld,
                                  juce::int64 buttonMouseDownTime) {
    if (isBeingHeld) {
      auto elapsed = juce::Time::currentTimeMillis() - buttonMouseDownTime;
      float holdMs = (float)(getHoldTime() * 1000.0f);
      float percentComplete = jmin(1.0f, static_cast<float>(elapsed) / holdMs);

      auto bounds = button.getBounds();

      // Change color based on hold progress
      juce::Colour flashColor;
      if (percentComplete >= 1.0f) {
        // Use orange when fully held
        flashColor = juce::Colours::orange.withAlpha(0.7f);
      } else {
        // Gradually turn orange during hold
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
        // Use orange when fully held
        button.setColour(juce::TextButton::buttonColourId,
                         juce::Colours::orange.darker());
      }

      // Force repaint for animation if not complete
      if (percentComplete < 1.0f) repaint();
    }
  };

  // Draw Input and Track A B C D buttons
  updateButtonAppearanceFromState();

  // Add button hold highlighting animation on top of base colors
  auto drawFXButtonHoldHighlight = [&](juce::Button& button, bool isBeingHeld,
                                       juce::int64 mouseDownTime) {
    if (isBeingHeld) {
      auto elapsed = juce::Time::currentTimeMillis() - mouseDownTime;
      float holdMs = (float)(getHoldTime() * 1000.0f);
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

  // Special hold effect for FXButtons A B C D
  // Apply hold animations for Track FX buttons
  drawFXButtonHoldHighlight(trackFxButtonA, isTrackFxButtonABeingHeld,
                            trackFxButtonAMouseDownTime);
  drawFXButtonHoldHighlight(trackFxButtonB, isTrackFxButtonBBeingHeld,
                            trackFxButtonBMouseDownTime);
  drawFXButtonHoldHighlight(trackFxButtonC, isTrackFxButtonCBeingHeld,
                            trackFxButtonCMouseDownTime);
  drawFXButtonHoldHighlight(trackFxButtonD, isTrackFxButtonDBeingHeld,
                            trackFxButtonDMouseDownTime);

  // General hold effect for all buttons
  // Draw highlights for buttons being held
  drawButtonHoldEffect(headerComponent->getInputEditButton(), isInputEditButtonBeingHeld,
                       headerComponent->getInputEditButtonMouseDownTime());
  
  drawButtonHoldEffect(headerComponent->getTrackEditButton(), isTrackEditButtonBeingHeld,
                       headerComponent->getTrackEditButtonMouseDownTime());

  // Draw highlighting effect for allStartStopButton when being held
  drawButtonHoldEffect(allStartStopButton, isAllStartStopButtonBeingHeld,
                       allStartStopButtonMouseDownTime);

  // Draw highlighting effect for exitButton when being held
  drawButtonHoldEffect(headerComponent->getExitButton(), isExitButtonBeingHeld,
                       headerComponent->getExitButtonMouseDownTime());
}

void MainComponent::resized() {
  // Layout the menu bar first
  juce::Rectangle<int> totalArea = getLocalBounds();
  menuBar.setBounds(totalArea.removeFromTop(30));

  int topSectionHeight = 150;
  int middleSectionHeight = 50;
  int margin = 10;
  int knobSizeSmall = 50;
  int buttonSizeSmall = 40;
  int buttonSizeMediumWidth = 80;
  int buttonSizeMediumHeight = 40;

  // Responsive scaling
  int windowWidth = getParentWidth();
  int windowHeight = getParentHeight();
  DBG("MainComponent resized: " + juce::String(windowWidth) + " x " +
      juce::String(windowHeight));

  // --- Responsive scaling for small screens (e.g., smartphones) ---
  // You can tweak these breakpoints as needed
  if (windowHeight < 600 || windowWidth < 900) {
    // Small device (smartphone) - reduce all sizes
    topSectionHeight = 100;
    middleSectionHeight = 36;
    margin = 5;
    knobSizeSmall = 44;
    buttonSizeSmall = 26;
    buttonSizeMediumWidth = 54;
    buttonSizeMediumHeight = 26;
  } else if (windowHeight > 1000 || windowWidth > 1600) {
    // Large device (big tablet/desktop) - increase all sizes
    topSectionHeight = 200;
    middleSectionHeight = 70;
    margin = 18;
    knobSizeSmall = 80;
    buttonSizeSmall = 60;
    buttonSizeMediumWidth = 120;
    buttonSizeMediumHeight = 60;
  }
  // else: use default sizes

  // --- Top Section Layout ---
  // Layout HeaderComponent to occupy the top section
  // HeaderComponent handles its own internal layout via its own resized()
  if (headerComponent != nullptr) {
    headerComponent->setBounds(
        totalArea.removeFromTop(topSectionHeight).reduced(margin));
  }

  // Center components for middle section
  int centerX = getWidth() / 2;

  // --- Middle Section Layout ---
  juce::Rectangle<int> middleSectionBounds =
      totalArea.removeFromTop(middleSectionHeight).reduced(margin);

  int buttonRowY = middleSectionBounds.getY();
  int knobRowY = buttonRowY + margin - 60;

  // Position buttons with spacing
  allStartStopButton.setBounds(margin, buttonRowY, buttonSizeMediumWidth,
                               buttonSizeMediumHeight);
  undoRedoButton.setBounds(allStartStopButton.getRight() + margin, buttonRowY,
                           buttonSizeMediumWidth, buttonSizeMediumHeight);

  // Calculate a fixed area for track buttons on the right
  int totalTrackWidth = (buttonSizeSmall * 4) + (margin * 3);  // A/B/C/D
  int trackButtonsStartX = middleSectionBounds.getRight() - totalTrackWidth;

  // Now place track A/B/C/D to the right
  trackFxButtonA.setBounds(trackButtonsStartX, buttonRowY, buttonSizeSmall,
                           buttonSizeSmall);
  trackFxButtonB.setBounds(trackFxButtonA.getRight() + margin, buttonRowY,
                           buttonSizeSmall, buttonSizeSmall);
  trackFxButtonC.setBounds(trackFxButtonB.getRight() + margin, buttonRowY,
                           buttonSizeSmall, buttonSizeSmall);
  trackFxButtonD.setBounds(trackFxButtonC.getRight() + margin, buttonRowY,
                           buttonSizeSmall, buttonSizeSmall);

  // Position knobs with proper spacing in the middle
  int knobSpacing = 60;  // adjust as needed

  // Calculate positions based on knob centers rather than left edges
  menuKnob1.setBounds(centerX - knobSpacing * 1.5 - knobSizeSmall / 2, knobRowY,
                      knobSizeSmall, knobSizeSmall);
  menuKnob2.setBounds(centerX - knobSpacing * 0.5 - knobSizeSmall / 2, knobRowY,
                      knobSizeSmall, knobSizeSmall);
  menuKnob3.setBounds(centerX + knobSpacing * 0.5 - knobSizeSmall / 2, knobRowY,
                      knobSizeSmall, knobSizeSmall);
  menuKnob4.setBounds(centerX + knobSpacing * 1.5 - knobSizeSmall / 2, knobRowY,
                      knobSizeSmall, knobSizeSmall);

  // Add loop tracks in a bottom section with enhanced error checking
  auto loopTrackArea = totalArea.reduced(margin);
  int loopTrackWidth = loopTrackArea.getWidth() / NUM_LOOP_TRACKS;
  int loopTrackHeight =
      jmax(150, loopTrackArea.getHeight());  // Ensure minimum height

  for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
    if (loopTracks[static_cast<size_t>(i)] != nullptr) {
      auto trackBounds =
          loopTrackArea.removeFromLeft(loopTrackWidth).reduced(5);

      loopTracks[static_cast<size_t>(i)]->setBounds(trackBounds);
      loopTracks[static_cast<size_t>(i)]->setVisible(
          true);  // Ensure visibility

      // Verify bounds were set correctly
      if (loopTracks[static_cast<size_t>(i)]->getBounds().isEmpty()) {
        juce::Logger::writeToLog("WARNING: LoopTrackComponent " +
                                 juce::String(i) + " has empty bounds");
      }
    } else {
      juce::Logger::writeToLog("ERROR: Cannot resize null LoopTrackComponent " +
                               juce::String(i));
    }
  }
}

void MainComponent::prepareToPlay(int samplesPerBlockExpected,
                                  double sampleRate) {
  // Log the actual sample rate provided by JUCE
  juce::Logger::writeToLog(
      "MainComponent::prepareToPlay - JUCE provided sample rate: " +
      juce::String(sampleRate) +
      "Hz, block size: " + juce::String(samplesPerBlockExpected));

  // Pass these values to the audio engine
  audioEngine.prepareToPlay(sampleRate, samplesPerBlockExpected);
}

void MainComponent::getNextAudioBlock(
    const juce::AudioSourceChannelInfo& bufferToFill) {
  // Create a temporary copy of input for visualization with input gain applied
  juce::AudioBuffer<float> inputVisualizationBuffer(
      bufferToFill.buffer->getNumChannels(), bufferToFill.numSamples);

  // Copy input data
  for (int ch = 0; ch < bufferToFill.buffer->getNumChannels(); ++ch) {
    inputVisualizationBuffer.copyFrom(ch, 0, *bufferToFill.buffer, ch,
                                      bufferToFill.startSample,
                                      bufferToFill.numSamples);
  }

  // Push input buffer to HeaderComponent's visualizer
  if (headerComponent != nullptr) {
    const float* inputChannels[8];
    int numCh = inputVisualizationBuffer.getNumChannels();
    for (int c = 0; c < numCh; ++c)
      inputChannels[c] = inputVisualizationBuffer.getReadPointer(c);

    headerComponent->pushInputAudioToVisualizer(inputChannels, numCh,
                                                bufferToFill.numSamples);
  }

  // Process audio normally
  audioEngine.getNextAudioBlock(bufferToFill);

  // Create a temporary copy of output for visualization
  juce::AudioBuffer<float> outputVisualizationBuffer(
      bufferToFill.buffer->getNumChannels(), bufferToFill.numSamples);

  // Copy output data
  for (int ch = 0; ch < bufferToFill.buffer->getNumChannels(); ++ch) {
    outputVisualizationBuffer.copyFrom(ch, 0, *bufferToFill.buffer, ch,
                                       bufferToFill.startSample,
                                       bufferToFill.numSamples);
  }

  // Push processed output buffer to HeaderComponent's visualizer
  if (headerComponent != nullptr) {
    const float* outputChannels[8];
    int numCh = outputVisualizationBuffer.getNumChannels();
    for (int c = 0; c < numCh; ++c)
      outputChannels[c] = outputVisualizationBuffer.getReadPointer(c);

    headerComponent->pushOutputAudioToVisualizer(outputChannels, numCh,
                                                 bufferToFill.numSamples);
  }
}

void MainComponent::releaseResources() { audioEngine.releaseResources(); }

void MainComponent::timerCallback() {
  // Store the previous menu mode and effect to detect changes
  static MenuStateManager::MenuMode prevMenuMode = menuState.currentMode;
  static int prevEffectIndex = menuState.currentEffectIndex;

  // Update loop tracks, handle effect parameters, etc.
  displayBox.setText(getDisplayText());

  // Update oscillator audio data if window is open
  updateOscillatorAudio();

  // Update the AllStartStop button color based on track states
  updateAllStartStopButtonColor();

  // Handle exit button hold detection
  if (isExitButtonBeingHeld) {
    auto currentTime = juce::Time::currentTimeMillis();
    auto holdTime = currentTime - exitButtonMouseDownTime;

    if (holdTime > getHoldTime() * 1000) {
      // Visual feedback - will trigger repaint to show the hold effect
      repaint();
    }
  }

  // Check if menu mode has changed and update button colors
  if (prevMenuMode != menuState.currentMode ||
      prevEffectIndex != menuState.currentEffectIndex) {
    prevMenuMode = menuState.currentMode;
    prevEffectIndex = menuState.currentEffectIndex;

    // Update all button colors to reflect current state
    updateButtonAppearanceFromState();
  }

  // Periodically refresh button appearances to maintain colors
  static int colorRefreshCounter = 0;
  if (++colorRefreshCounter % 10 == 0) {  // Every ~0.5 seconds
    updateButtonAppearanceFromState();
  }

  // Check if menu mode has changed
  if (prevMenuMode != menuState.currentMode) {
    // Menu mode changed - update button states
    updateEffectControls();
    prevMenuMode = menuState.currentMode;
  }
  // Check if effect selection has changed
  else if (prevEffectIndex != menuState.currentEffectIndex &&
           (menuState.currentMode == MenuStateManager::MenuMode::TrackFxList ||
            menuState.currentMode == MenuStateManager::MenuMode::TrackFxEdit ||
            menuState.currentMode ==
                MenuStateManager::MenuMode::TrackFxParamValue)) {
    // Effect index changed in track effect mode - update compatibility
    updateTrackCompatibilityForCurrentEffect();
    prevEffectIndex = menuState.currentEffectIndex;
  } else {
    // Also check if we need to update button states based on effect enablement
    if (menuState.currentMode == MenuStateManager::MenuMode::InputFxList ||
        menuState.currentMode == MenuStateManager::MenuMode::InputFxEdit ||
        menuState.currentMode ==
            MenuStateManager::MenuMode::InputFxParamValue ||
        menuState.currentMode == MenuStateManager::MenuMode::TrackFxList ||
        menuState.currentMode == MenuStateManager::MenuMode::TrackFxEdit ||
        menuState.currentMode ==
            MenuStateManager::MenuMode::TrackFxParamValue) {
      updateEffectControls();
    }
  }

  // Update blinking for loop tracks
  for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
    if (loopTracks[static_cast<size_t>(i)] != nullptr) {
      bool shouldBlink = false;
      if (menuState.getCurrentEditingTrack() == i &&
          (menuState.currentMode == MenuStateManager::MenuMode::TrackFxList ||
           menuState.currentMode == MenuStateManager::MenuMode::TrackFxEdit ||
           menuState.currentMode ==
               MenuStateManager::MenuMode::TrackFxParamValue)) {
        shouldBlink = true;
      }

      loopTracks[static_cast<size_t>(i)]->setBlinkingFX(shouldBlink);
      loopTracks[static_cast<size_t>(i)]->setCompatible(
          true);  // All tracks compatible in edit mode
    }
  }
}

juce::Component* createMainContentComponent() { return new MainComponent(); }

// Cache previous parameter index to detect parameter changes
int prevParamIndex = 0;
// Add better initialization to match the sliders default value
float prevValueKnob = 0.5f;

void MainComponent::buttonClicked(juce::Button* button) {
  auto& menu = menuState;
  if (button == &trackEditButton) {
    // Only toggle track effect when in the appropriate menu modes
    if (menu.currentMode == MenuStateManager::MenuMode::TrackFxList ||
        menu.currentMode == MenuStateManager::MenuMode::TrackFxEdit ||
        menu.currentMode == MenuStateManager::MenuMode::TrackFxParamValue) {
      // Get the current effect
      juce::String currentEffect = menuState.getCurrentEffectName();

      if (!currentEffect.isEmpty()) {
        // Use the dedicated toggle method instead of inline code
        toggleTrackEffectEditMode(currentEffect);

        // Update loop track compatibility
        updateTrackCompatibilityForCurrentEffect();
      }
    }
  } else if (button == &menuButtonLeft) {
    // Open the general settings menu
    menu.currentMode = MenuStateManager::MenuMode::SettingsCategories;
    menu.currentSettingsCategoryIndex = 0;
    displayBox.setText(getDisplayText());

    // Restore the last selected menu category
    menuState.currentSettingsCategoryIndex =
        menuState.lastCurrentSettingsCategoryIndex;

    // Visual feedback
    // menuButtonLeft.setColour(juce::TextButton::buttonColourId,
    // juce::Colours::orange.darker()); juce::Timer::callAfterDelay(300,
    // [this]() {
    //     updateEffectControls();
    // });
  } else if (button == &trackButtonLeft) {
    // Open the track settings menu
    menu.currentMode = MenuStateManager::MenuMode::TrackSettings;
    menu.currentTrackSettingIndex = 0;
    menu.setCurrentEditingTrack(-1);  // Start with master track settings
    displayBox.setText(getDisplayText());

    // Restore the last selected menu category
    menuState.currentTrackSettingIndex = menuState.lastCurrentTrackSettingIndex;

    // Visual feedback
    // trackButtonLeft.setColour(juce::TextButton::buttonColourId,
    // juce::Colours::orange.darker()); juce::Timer::callAfterDelay(300,
    // [this]() {
    //     updateEffectControls();
    // });
  } else if (button == &enterButton) {
    using MM = MenuStateManager::MenuMode;
    if (menu.currentMode == MM::InputFxList ||
        menu.currentMode == MM::TrackFxList) {
      menu.enterEffectEdit();

      // Set valueKnob to current param value when entering effect edit mode
      auto effectName = menu.getCurrentEffectName();
      if (!effectName.isEmpty()) {
        // bool isInputFx = (menu.currentMode == MM::InputFxEdit);
        // auto& params = isInputFx ? menu.inputEffectParams[effectName] :
        // menu.trackEffectParams[effectName];
        // valueKnob.setValue(params.params[menu.currentParamIndex],
        // juce::dontSendNotification);
        prevParamIndex = menu.currentParamIndex;
      }
    } else if (menu.currentMode == MM::InputFxEdit ||
               menu.currentMode == MM::TrackFxEdit) {
      // Store the current parameter value before entering edit mode
      auto effectName = menu.getCurrentEffectName();
      if (!effectName.isEmpty()) {
        bool isInputFx = (menu.currentMode == MM::InputFxEdit);
        auto& params = isInputFx ? menu.inputEffectParams[effectName]
                                 : menu.trackEffectParams[effectName];
        float currentValue =
            params.params[static_cast<size_t>(menu.currentParamIndex)];

        menu.enterParameterValueEdit();

        // When entering parameter editing mode, set the knob to the current
        // value
        valueKnob.setValue(currentValue, juce::dontSendNotification);
        prevValueKnob = currentValue;
      }
    } else if (menu.currentMode == MM::InputFxParamValue ||
               menu.currentMode == MM::TrackFxParamValue ||
               menu.currentMode == MM::SettingsValue ||
               menu.currentMode == MM::TrackSettingsValue) {
      // When confirming with ENTER, the parameter has already been updated in
      // sliderValueChanged So just exit parameter value edit mode
      menu.confirmParameterValue();
    } else if (menu.currentMode == MM::SettingsList ||
               menu.currentMode == MM::TrackSettings) {
      // TODO: add valueKnob.setValue with current value from selected settings
      menu.enterParameterValueEdit();
    } else if (menu.currentMode == MM::SettingsCategories) {
      menu.enterSettingsCategory();
    }
  } else if (button == &exitButton) {
    // Save the current menu mode to check if we're exiting FX menus

    if (menu.currentMode == MenuStateManager::MenuMode::InputFxParamValue ||
        menu.currentMode == MenuStateManager::MenuMode::TrackFxParamValue) {
      // On EXIT/CANCEL, revert to original value before entering parameter edit
      auto effectName = menu.getCurrentEffectName();

      // Get the original value from before parameter editing started
      menu.cancelParameterValue();
    } else if (menu.currentMode == MenuStateManager::MenuMode::SettingsValue ||
               menu.currentMode ==
                   MenuStateManager::MenuMode::TrackSettingsValue) {
      // Get the original value from before parameter editing started
      menu.cancelParameterValue();
    } else
      menu.exitMenu();

    // Update buttons and display
    updateEffectControls();
    displayBox.setText(getDisplayText());
  }
  // Handle Track FX buttons click
  else if (button == &trackFxButtonA) {
    handleTrackFxButtonClick(button, trackFxButtonAIndex);
  } else if (button == &trackFxButtonB) {
    handleTrackFxButtonClick(button, trackFxButtonBIndex);
  } else if (button == &trackFxButtonC) {
    handleTrackFxButtonClick(button, trackFxButtonCIndex);
  } else if (button == &trackFxButtonD) {
    handleTrackFxButtonClick(button, trackFxButtonDIndex);
  } else if (button == &allStartStopButton) {
    // Add the same check for allstartstop button to prevent both hold and click
    // actions
    float holdMs = (float)(getHoldTime() * 1000.0f);
    if (!isAllStartStopButtonBeingHeld ||
        (juce::Time::currentTimeMillis() - allStartStopButtonMouseDownTime <
         holdMs)) {
      // Handle all start/stop button
      handleAllStartStopButton();
    }
  }
  // Handle Input FX buttons click (A B C D)
  else if (button == &inputFxButtonA) {
    handleInputFxButtonClick(button, settingsManager.getInputFxButtonBinding(0, false));
  } else if (button == &inputFxButtonB) {
    handleInputFxButtonClick(button, settingsManager.getInputFxButtonBinding(1, false));
  } else if (button == &inputFxButtonC) {
    handleInputFxButtonClick(button, settingsManager.getInputFxButtonBinding(2, false));
  } else if (button == &inputFxButtonD) {
    handleInputFxButtonClick(button, settingsManager.getInputFxButtonBinding(3, false));
  }
  // Handle Tap Tempo button click
  else if (button == &tapTempoButton) {
    float holdMs = (float)(getHoldTime() * 1000.0f);
    if (!isTapTempoButtonBeingHeld ||
        (juce::Time::currentTimeMillis() - tapTempoButtonMouseDownTime < holdMs)) {
      handleTapTempo();
    }
  }
  // Handle Metronome Start/Stop button click
  else if (button == &metronomeStartStopButton) {
    float holdMs = (float)(getHoldTime() * 1000.0f);
    if (!isMetronomeButtonBeingHeld ||
        (juce::Time::currentTimeMillis() - metronomeButtonMouseDownTime < holdMs)) {
      // Toggle metronome
      bool currentState = audioEngine.isMetronomeActive();
      audioEngine.setMetronomeActive(!currentState);
      headerComponent->updateMetronomeButtonColor();
      juce::Logger::writeToLog("Metronome " + juce::String(currentState ? "disabled" : "enabled"));
    }
  }

  // Ensure we update button states after any change
  updateEffectControls();
}

// Implement the reset to master functionality
void MainComponent::resetTrackParamsToMaster(int trackIndex) {
  juce::String currentEffect = menuState.getCurrentEffectName();
  if (currentEffect.isEmpty() || trackIndex < 0 ||
      trackIndex >= NUM_LOOP_TRACKS)
    return;

  // Check if this track has custom parameters for this effect
  if (menuState.hasTrackSpecificParams(trackIndex, currentEffect)) {
    // Reset to master values
    menuState.resetTrackToMaster(trackIndex, currentEffect);

    // Update audio engine parameters from master
    auto& masterParams =
        menuState.getEffectParams(currentEffect, false);  // Get master params

    // Get effect info to find parameter count
    auto effectInfo = menuState.getEffectInfo(currentEffect);
    int paramCount = effectInfo.parameters.size();

    // Update all parameters in the audio engine
    for (int i = 0; i < paramCount && i < 10; ++i) {
      float value = masterParams.params[static_cast<size_t>(i)];
      audioEngine.setTrackNamedEffectParameter(trackIndex, currentEffect, i,
                                               value);
    }

    // Update UI
    displayBox.setText(getDisplayText());
  }
}

// Add a new method to update the edit button and knob state for the current
// effect
void MainComponent::updateEffectControls() {
  auto resetTrackFXDisplay = [this]() {
    // No mode active (darkgrey)
    trackEditButton.setColour(juce::TextButton::buttonColourId,
                              juce::Colour(16, 16, 23));
    trackFxKnob.setEnabled(false);

    // Reset all tracks
    for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
      if (loopTracks[static_cast<size_t>(i)] != nullptr) {
        loopTracks[static_cast<size_t>(i)]->setCompatible(false);
        loopTracks[static_cast<size_t>(i)]->setSelected(false);
        loopTracks[static_cast<size_t>(i)]->setBlinkingFX(false);
      }
    }
  };

  auto& menu = menuState;
  /*bool isInInputFxMenu =
      (menu.currentMode == MenuStateManager::MenuMode::InputFxList ||
       menu.currentMode == MenuStateManager::MenuMode::InputFxEdit ||
       menu.currentMode == MenuStateManager::MenuMode::InputFxParamValue);*/

  // Input edit button and knob state handled by HeaderComponent
  // (removed legacy MainComponent code)

  // Handle track edit button state
  bool isInTrackFxMenu =
      (menu.currentMode == MenuStateManager::MenuMode::TrackFxList ||
       menu.currentMode == MenuStateManager::MenuMode::TrackFxEdit ||
       menu.currentMode == MenuStateManager::MenuMode::TrackFxParamValue);

  if (isInTrackFxMenu) {
    // Get the current effect and update track fx knob
    juce::String currentEffect = menu.getCurrentEffectName();
    if (!currentEffect.isEmpty()) {
      // Static variables to track last updated state
      static int lastUpdatedTrackIndex =
          -2;  // -2 is an invalid value to force first update
      static juce::String lastUpdatedEffect;

      // Update visual state based on which mode we're in
      if (trackEffectEditMode[currentEffect]) {
        // Edit mode (lime green)
        trackEditButton.setColour(juce::TextButton::buttonColourId,
                                  juce::Colours::lime.darker());
        trackFxKnob.setEnabled(true);

        // Update the main parameter knob value for the current effect and
        // selected track
        if (menu.effectHasMainParameter(currentEffect, false)) {
          // int currentTrack = menu.getCurrentEditingTrack();
          int mainParamIndex = menu.getMainParameterIndex(currentEffect, false);
          float mainParamVal =
              menu.getEffectMainParamValue(currentEffect, false);

          // Check if the main param is an enum
          auto mainParamInfo =
              menu.getEffectInfo(currentEffect)
                  .parameters[static_cast<size_t>(mainParamIndex)];

          // Handle all parameter types consistently
          if (mainParamInfo.type == MenuStateManager::ParamType::Enum &&
              !mainParamInfo.enumValues.isEmpty()) {
            // Only update if track selection changed or effect changed
            if (lastUpdatedTrackIndex != menuState.getCurrentEditingTrack() ||
                lastUpdatedEffect != currentEffect) {
              // For enums, properly normalize the index to 0-1 range
              int enumSize = mainParamInfo.enumValues.size();
              int enumIndex =
                  static_cast<int>(mainParamVal);  // Convert to actual index
              float normalizedPosition =
                  enumSize > 1 ? static_cast<float>(enumIndex) /
                                     static_cast<float>(enumSize - 1)
                               : 0.0f;

              trackFxKnob.setValue(normalizedPosition,
                                   juce::dontSendNotification);

              // Update the tracking variables
              lastUpdatedTrackIndex = menuState.getCurrentEditingTrack();
              lastUpdatedEffect = currentEffect;
            }
          } else if (mainParamInfo.type ==
                     MenuStateManager::ParamType::Boolean) {
            // For boolean, just show 0 or 1 position
            trackFxKnob.setValue(mainParamVal >= 0.5f ? 1.0f : 0.0f,
                                 juce::dontSendNotification);
          } else {
            // For numeric parameters, just use the value directly
            trackFxKnob.setValue(mainParamVal, juce::dontSendNotification);
          }
        }

        // Track editing UI updates...
        for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
          if (loopTracks[static_cast<size_t>(i)] != nullptr) {
            loopTracks[static_cast<size_t>(i)]->setMenuStateManager(&menuState);
            loopTracks[static_cast<size_t>(i)]->setCompatible(true);
            bool isBeingEdited = (menu.getCurrentEditingTrack() == i);
            loopTracks[static_cast<size_t>(i)]->setSelected(isBeingEdited);
            loopTracks[static_cast<size_t>(i)]->setBlinkingFX(!isBeingEdited);
            bool effectActive =
                audioEngine.isNamedEffectEnabled(currentEffect, i);
            loopTracks[static_cast<size_t>(i)]->setEffectActive(effectActive);
            bool hasCustomParams =
                menu.hasTrackSpecificParams(i, currentEffect) &&
                menu.paramsActuallyDifferFromMaster(i, currentEffect);
            loopTracks[static_cast<size_t>(i)]->setHasCustomParams(
                hasCustomParams);
          }
        }
      } else if (trackEffectSelectionMode[currentEffect]) {
        // Selection mode (dark green)
        trackEditButton.setColour(juce::TextButton::buttonColourId,
                                  juce::Colours::darkgreen);
        trackFxKnob.setEnabled(true);

        // Update the main parameter knob value for the master track effect
        if (menu.effectHasMainParameter(currentEffect, false)) {
          int mainParamIndex = menu.getMainParameterIndex(currentEffect, false);
          float mainParamVal =
              menu.getEffectMainParamValue(currentEffect, false);

          // Check if the main param is an enum
          auto mainParamInfo =
              menu.getEffectInfo(currentEffect)
                  .parameters[static_cast<size_t>(mainParamIndex)];

          // Handle all parameter types consistently
          if (mainParamInfo.type == MenuStateManager::ParamType::Enum &&
              !mainParamInfo.enumValues.isEmpty()) {
            // Only update if we switched back to master mode or changed effect
            if (lastUpdatedTrackIndex != menuState.getCurrentEditingTrack() ||
                lastUpdatedEffect != currentEffect) {
              // For enums, properly normalize the index to 0-1 range
              int enumSize = mainParamInfo.enumValues.size();
              int enumIndex =
                  static_cast<int>(mainParamVal);  // Convert to actual index
              float normalizedPosition =
                  enumSize > 1 ? static_cast<float>(enumIndex) /
                                     static_cast<float>(enumSize - 1)
                               : 0.0f;

              trackFxKnob.setValue(normalizedPosition,
                                   juce::dontSendNotification);

              // Update the tracking variables
              lastUpdatedTrackIndex = menuState.getCurrentEditingTrack();
              lastUpdatedEffect = currentEffect;
            }
          } else if (mainParamInfo.type ==
                     MenuStateManager::ParamType::Boolean) {
            // For boolean, show either 0 or 1
            trackFxKnob.setValue(mainParamVal >= 0.5f ? 1.0f : 0.0f,
                                 juce::dontSendNotification);
          } else {
            // For numeric parameters, use the value directly
            trackFxKnob.setValue(mainParamVal, juce::dontSendNotification);
          }
        }

        // Track selection UI updates...
        for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
          if (loopTracks[static_cast<size_t>(i)] != nullptr) {
            loopTracks[static_cast<size_t>(i)]->setMenuStateManager(&menuState);
            loopTracks[static_cast<size_t>(i)]->setCompatible(true);
            bool effectActive =
                audioEngine.isNamedEffectEnabled(currentEffect, i);
            loopTracks[static_cast<size_t>(i)]->setSelected(effectActive);
            bool hasCustomParams =
                menu.hasTrackSpecificParams(i, currentEffect);
            loopTracks[static_cast<size_t>(i)]->setHasCustomParams(
                hasCustomParams);
            loopTracks[static_cast<size_t>(i)]->setBlinkingFX(false);
          }
        }
      } else {
        // No effect selected - reset everything
        resetTrackFXDisplay();
      }
    } else {
      // No effect selected - reset everything
      resetTrackFXDisplay();
    }
  } else {
    // No effect selected - reset everything
    resetTrackFXDisplay();
  }

  // Handle menu settings button state
  bool isInSettingsMenu =
      (menu.currentMode == MenuStateManager::MenuMode::SettingsCategories ||
       menu.currentMode == MenuStateManager::MenuMode::SettingsList ||
       menu.currentMode == MenuStateManager::MenuMode::SettingsValue);

  if (isInSettingsMenu) {
    menuButtonLeft.setColour(juce::TextButton::buttonColourId,
                             juce::Colours::orange.darker());
  } else {
    menuButtonLeft.setColour(juce::TextButton::buttonColourId,
                             juce::Colour(16, 16, 23));
  }

  // Handle track settings button state
  bool isInTrackSettingsMenu = isTrackSettingsMenuActive();

  if (isInTrackSettingsMenu) {
    trackButtonLeft.setColour(juce::TextButton::buttonColourId,
                              juce::Colours::orange.darker());
  } else {
    trackButtonLeft.setColour(juce::TextButton::buttonColourId,
                              juce::Colour(16, 16, 23));
  }
  // Handle track settings edit button for each looptrack
  for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
    auto* track = loopTracks[static_cast<size_t>(i)].get();
    if (!track) continue;

    if (isInTrackSettingsMenu) {
      // Blink all edit buttons lime green
      track->setBlinkingEdit(true);

      // If this track is selected for editing, set edit button to red
      if (menuState.getCurrentEditingTrackForSettings() == i)
        track->setEditButtonSelected(true);
      else
        track->setEditButtonSelected(false);
    } else {
      track->setBlinkingEdit(false);
      track->setEditButtonSelected(false);
    }
  }

  // Set always exitButton back to default color
  exitButton.setColour(juce::TextButton::buttonColourId,
                       juce::Colour(16, 16, 23));
}

// Update ValueTreePropertyChanged to detect effect selection changes
void MainComponent::valueTreePropertyChanged(juce::ValueTree& /*tree*/,
                                             const juce::Identifier& property) {
  // For when we're notified of a change in the current effect selection
  if (property.toString() == "currentEffectIndex" &&
      (menuState.currentMode == MenuStateManager::MenuMode::TrackFxList ||
       menuState.currentMode == MenuStateManager::MenuMode::TrackFxEdit ||
       menuState.currentMode ==
           MenuStateManager::MenuMode::TrackFxParamValue)) {
    updateTrackCompatibilityForCurrentEffect();
  }
}

// Add the update method to refresh track effect compatibility
void MainComponent::updateTrackCompatibilityForCurrentEffect() {
  if (menuState.currentMode == MenuStateManager::MenuMode::TrackFxList ||
      menuState.currentMode == MenuStateManager::MenuMode::TrackFxEdit ||
      menuState.currentMode == MenuStateManager::MenuMode::TrackFxParamValue) {
    // Get the current effect name
    juce::String currentEffect = menuState.getCurrentEffectName();

    if (!currentEffect.isEmpty()) {
      // Make sure we have state entries for this effect
      if (trackEffectSelectionMode.find(currentEffect) ==
          trackEffectSelectionMode.end()) {
        trackEffectSelectionMode[currentEffect] = false;
      }

      if (trackEffectEditMode.find(currentEffect) ==
          trackEffectEditMode.end()) {
        trackEffectEditMode[currentEffect] = false;
      }

      // Update all tracks for this effect
      for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
        if (loopTracks[static_cast<size_t>(i)] != nullptr) {
          loopTracks[static_cast<size_t>(i)]->setMenuStateManager(&menuState);

          // Update effect active state
          bool effectActive =
              audioEngine.isNamedEffectEnabled(currentEffect, i);
          loopTracks[static_cast<size_t>(i)]->setEffectActive(effectActive);

          // Update effect compatibility based on mode
          loopTracks[static_cast<size_t>(i)]->updateEffectsCompatibility();
        }
      }
    }

    // Update full UI state
    updateEffectControls();
  }
}

// Handle input edit button hold - opens Input FX bank menu
void MainComponent::handleInputEditButtonHold() {
  // Don't do anything if already in input FX menu
  if (menuState.currentMode == MenuStateManager::MenuMode::InputFxList ||
      menuState.currentMode == MenuStateManager::MenuMode::InputFxEdit ||
      menuState.currentMode == MenuStateManager::MenuMode::InputFxParamValue) {
    return;
  }

  // Save the current track effect index if coming from track FX menu
  if (menuState.currentMode == MenuStateManager::MenuMode::TrackFxList ||
      menuState.currentMode == MenuStateManager::MenuMode::TrackFxEdit ||
      menuState.currentMode == MenuStateManager::MenuMode::TrackFxParamValue) {
    menuState.lastTrackEffectIndex = menuState.currentEffectIndex;
  }

  // Show the input FX bank menu
  menuState.currentMode = MenuStateManager::MenuMode::InputFxList;

  // Restore the last selected input effect
  menuState.currentEffectIndex = menuState.lastInputEffectIndex;

  // Update UI
  updateEffectControls();
  displayBox.setText(getDisplayText());

  // Visual feedback
  inputEditButton.setColour(juce::TextButton::buttonColourId,
                            juce::Colours::orange.darker());
  juce::Timer::callAfterDelay(300, [this]() {
    updateEffectControls();
  });
}

// Similarly update handleTrackEditButtonHold to match the same pattern (keeping
// consistent UX)
void MainComponent::handleTrackEditButtonHold() {
  // Dont do anything if already in trackfx menu
  if (menuState.currentMode != MenuStateManager::MenuMode::TrackFxList &&
      menuState.currentMode != MenuStateManager::MenuMode::TrackFxEdit &&
      menuState.currentMode != MenuStateManager::MenuMode::TrackFxParamValue) {
    return;
  }

  // Safe the index if you where in inputfx menu to lastinputmenuindex
  if (menuState.currentMode == MenuStateManager::MenuMode::InputFxList ||
      menuState.currentMode == MenuStateManager::MenuMode::InputFxEdit ||
      menuState.currentMode == MenuStateManager::MenuMode::InputFxParamValue) {
    menuState.lastInputEffectIndex = menuState.currentEffectIndex;
  }

  // Show the track FX bank menu
  menuState.currentMode = MenuStateManager::MenuMode::TrackFxList;

  // Restore the last selected track effect
  menuState.currentEffectIndex = menuState.lastTrackEffectIndex;

  // Set up callback in MenuStateManager to notify when scrolling effects
  menuState.scrollEffectCallback = [this]() {
    // Get the new current effect name after scrolling
    juce::String currentEffect = menuState.getCurrentEffectName();

    // Always activate selection mode for the newly selected effect
    if (!currentEffect.isEmpty()) {
      trackEffectSelectionMode[currentEffect] = true;
    }

    // Make sure we update compatibility and buttons for the newly selected
    // effect
    updateEffectControls();
    updateTrackCompatibilityForCurrentEffect();
  };

  // Immediately activate selection mode for the current effect
  juce::String currentEffect = menuState.getCurrentEffectName();
  if (!currentEffect.isEmpty()) {
    trackEffectSelectionMode[currentEffect] = true;
  }

  // Update UI for initial effect
  updateEffectControls();

  displayBox.setText(getDisplayText());

  // Visual feedback - briefly flash orange, then set to the proper state via
  // updateEffectControls
  trackEditButton.setColour(juce::TextButton::buttonColourId,
                            juce::Colours::orange.darker());
  juce::Timer::callAfterDelay(300, [this]() {
    // Don't reset to darkgrey - use updateEffectControls to set the proper
    // color
    updateEffectControls();
    repaint();
  });

  // Update all track components for effect compatibility
  updateTrackCompatibilityForCurrentEffect();

  statusChanged = true;
}

// Modify the sliderValueChanged method to handle input/track FX knobs while
// menu is open
void MainComponent::sliderValueChanged(juce::Slider* slider) {
  // Input route volume handling
  if (slider == &inputRouteKnob) {
    audioEngine.setInputRouteVolume((float)slider->getValue());
  }

  // Common enum handling function for both knobs
  auto handleEnumParameter = [this](juce::Slider* s, bool isInputFx) {
    // Get current effect name
    juce::String effectName =
        isInputFx ? menuState.inputEffects[menuState.currentEffectIndex]
                  : menuState.getCurrentEffectName();

    if (effectName.isEmpty()) return;

    // Get the main parameter index
    int mainParamIndex = menuState.getMainParameterIndex(effectName, isInputFx);
    if (mainParamIndex < 0) return;

    // Get parameter info
    auto mainParamInfo = menuState.getEffectInfo(effectName)
                             .parameters[static_cast<size_t>(mainParamIndex)];
    if (mainParamInfo.type != MenuStateManager::ParamType::Enum) return;

    // Get number of enum values
    int numEnumValues = mainParamInfo.enumValues.size();
    if (numEnumValues <= 1) return;

    // // Get current value and index
    // float currentValue = menuState.getEffectMainParamValue(effectName,
    // isInputFx); int currentIndex = static_cast<int>(currentValue);

    // // Get normalized delta from slider movement
    // float normalizedValue = static_cast<float>(s->getValue());
    // float normalizedDelta = normalizedValue - (float)currentIndex /
    // (numEnumValues - 1);

    // // Determine direction based on delta threshold (0.02f is approximately
    // one mousewheel tick) int newIndex = currentIndex; if
    // (std::abs(normalizedDelta) > 0.02f && std::abs(normalizedDelta) < 0.05f)
    // {
    //     if (normalizedDelta > 0) {
    //         newIndex = (currentIndex + 1) % numEnumValues;  // Increment with
    //         wraparound
    //     } else {
    //         newIndex = (currentIndex - 1 + numEnumValues) % numEnumValues; //
    //         Decrement with wraparound
    //     }
    // }
    //     // Calculate which enum index we're closest to based on knob position
    float normalizedValue = static_cast<float>(s->getValue());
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

        if (isCurrentTrackEffectInEditMode() && currentEditingTrack >= 0) {
          // Set parameter for specific track
          menuState.setTrackSpecificParams(currentEditingTrack, effectName,
                                           mainParamIndex, newValue);
          audioEngine.setTrackNamedEffectParameter(
              currentEditingTrack, effectName, mainParamIndex, newValue);
        } else {
          // Apply to tracks without custom parameters
          for (int trackIndex = 0; trackIndex < NUM_LOOP_TRACKS; ++trackIndex) {
            if (menuState.paramsActuallyDifferFromMaster(trackIndex,
                                                         effectName))
              continue;

            audioEngine.setTrackNamedEffectParameter(trackIndex, effectName,
                                                     mainParamIndex, newValue);
          }

          // Update master parameter
          menuState.setEffectMainParamValue(effectName, false, newValue);
        }
      }

      // Set knob position to match the selected enum value for visual feedback
      float visualPosition = static_cast<float>(newIndex) / (numEnumValues - 1);
      s->setValue(visualPosition, juce::dontSendNotification);
    }
  };

  // Handle trackFxKnob
  if (slider == &trackFxKnob) {
    juce::String currentEffect = menuState.getCurrentEffectName();

    if (!currentEffect.isEmpty()) {
      int mainParamIndex =
          menuState.getMainParameterIndex(currentEffect, false);

      if (mainParamIndex >= 0) {
        auto mainParamInfo =
            menuState.getEffectInfo(currentEffect)
                .parameters[static_cast<size_t>(mainParamIndex)];

        if (mainParamInfo.type == MenuStateManager::ParamType::Enum) {
          handleEnumParameter(slider, false);
        } else if (mainParamInfo.type == MenuStateManager::ParamType::Boolean) {
          // Boolean handling
          float newValue = (slider->getValue() >= 0.5f) ? 1.0f : 0.0f;

          int currentEditingTrack = menuState.getCurrentEditingTrack();
          if (isCurrentTrackEffectInEditMode() && currentEditingTrack >= 0) {
            menuState.setTrackSpecificParams(currentEditingTrack, currentEffect,
                                             mainParamIndex, newValue);
            audioEngine.setTrackNamedEffectParameter(
                currentEditingTrack, currentEffect, mainParamIndex, newValue);
          } else {
            for (int trackIndex = 0; trackIndex < NUM_LOOP_TRACKS;
                 ++trackIndex) {
              if (!menuState.paramsActuallyDifferFromMaster(trackIndex,
                                                            currentEffect)) {
                audioEngine.setTrackNamedEffectParameter(
                    trackIndex, currentEffect, mainParamIndex, newValue);
              }
            }
            menuState.setEffectMainParamValue(currentEffect, false, newValue);
          }
          slider->setValue(newValue, juce::dontSendNotification);
        } else {
          // Numeric parameter - direct mapping
          float normalizedValue = static_cast<float>(slider->getValue());
          int currentEditingTrack = menuState.getCurrentEditingTrack();

          // Apply parameter changes based on edit mode and track selection
          if (isCurrentTrackEffectInEditMode() && currentEditingTrack >= 0) {
            // We're editing a specific track - set parameter only for this
            // track
            menuState.setTrackSpecificParams(currentEditingTrack, currentEffect,
                                             mainParamIndex, normalizedValue);
            audioEngine.setTrackNamedEffectParameter(
                currentEditingTrack, currentEffect, mainParamIndex,
                normalizedValue);

            juce::Logger::writeToLog(
                "Updated specific track " + juce::String(currentEditingTrack) +
                " numeric parameter: " + juce::String(mainParamIndex) + " to " +
                juce::String(normalizedValue));
          } else {
            // We're editing master parameters - update all tracks that follow
            // master
            for (int trackIndex = 0; trackIndex < NUM_LOOP_TRACKS;
                 ++trackIndex) {
              // Skip tracks with custom parameters for this effect
              if (menuState.paramsActuallyDifferFromMaster(trackIndex,
                                                           currentEffect)) {
                juce::Logger::writeToLog(
                    "Skipping track " + juce::String(trackIndex) +
                    " for numeric parameter update - has custom parameters");
                continue;
              }

              // Apply to tracks that match master
              audioEngine.setTrackNamedEffectParameter(
                  trackIndex, currentEffect, mainParamIndex, normalizedValue);
            }

            // Update master parameter
            menuState.setEffectMainParamValue(currentEffect, false,
                                              normalizedValue);

            juce::Logger::writeToLog("Updated master numeric parameter: " +
                                     juce::String(mainParamIndex) + " to " +
                                     juce::String(normalizedValue));
          }
        }
      }
    }
  }

  // Navigation and parameter value handling
  if (slider == &valueKnob) {
    auto& menu = menuState;
    using MM = MenuStateManager::MenuMode;
    float currentValue = static_cast<float>(slider->getValue());

    switch (menu.currentMode) {
      // Menu navigation modes - use delta threshold approach
      case MM::InputFxList:
      case MM::TrackFxList:
      case MM::InputFxEdit:
      case MM::TrackFxEdit: {
        // Use delta calculation for menu navigation
        float delta = currentValue - prevValueKnob;
        // Check if we're past the threshold for a "step"
        if (std::abs(delta) > 0.02f)  // default mousescroll is 0.04f
        {
          int direction = (delta > 0.0f) ? +1 : -1;

          if (menu.currentMode == MM::InputFxList ||
              menu.currentMode == MM::TrackFxList) {
            menu.scrollEffectList(direction);

            // Update the FX knob to match the main parameter value of the
            // selected effect
            auto effectName = menu.getCurrentEffectName();
            bool isInputFx = (menu.currentMode == MM::InputFxList);

            if (!effectName.isEmpty() &&
                menu.effectHasMainParameter(effectName, isInputFx)) {
              float mainValue =
                  menu.getEffectMainParamValue(effectName, isInputFx);
              if (!isInputFx)
                trackFxKnob.setValue(mainValue, juce::dontSendNotification);
            }
          } else  // MM::InputFxEdit or MM::TrackFxEdit
          {
            // Save old index but use it to prevent warning
            int oldParamIndex = menu.currentParamIndex;
            menu.scrollEffectParams(direction);

            // Optional: Use oldParamIndex to prevent the warning if needed
            if (oldParamIndex != menu.currentParamIndex) {
              // Some action when the parameter changes
            }
          }

          // Reset the tracking value after a step to avoid multiple steps
          prevValueKnob = currentValue;
        } else {
          // Just update tracking value
          prevValueKnob = currentValue;
        }
        break;
      }

      // Direct parameter value editing modes
      case MM::InputFxParamValue:
      case MM::TrackFxParamValue: {
        // Get the current parameter info to check its type
        auto paramInfo = menu.getCurrentParameterInfo();
        auto effectName = menu.getCurrentEffectName();

        // Special handling for Enum and Boolean type parameters
        if (paramInfo.type == MenuStateManager::ParamType::Enum ||
            paramInfo.type == MenuStateManager::ParamType::Boolean) {
          // Use delta calculation for enum/boolean navigation, similar to menu
          // navigation
          float delta = currentValue - prevValueKnob;

          // Check if we're past the threshold for a "step"
          if (std::abs(delta) > 0.02f) {
            int direction = (delta > 0.0f) ? +1 : -1;
            bool isInputFx = (menu.currentMode ==
                              MenuStateManager::MenuMode::InputFxParamValue);

            if (!effectName.isEmpty()) {
              // auto& params = isInputFx ? menu.inputEffectParams[effectName] :
              // menu.trackEffectParams[effectName];
              auto& params = menu.getEffectParamsMutable(effectName, isInputFx);
              float currentNormalizedValue =
                  params.params[static_cast<size_t>(menu.currentParamIndex)];
              float newNormalizedValue = currentNormalizedValue;

              // For enums, convert to index, adjust, then use DIRECT INDEX
              if (paramInfo.type == MenuStateManager::ParamType::Enum) {
                // Get the number of enum values
                int numEnumValues = paramInfo.enumValues.size();
                if (numEnumValues > 0) {
                  // Convert normalized value to index
                  int currentIndex = static_cast<int>(currentNormalizedValue);
                  if (currentIndex >= numEnumValues)
                    currentIndex = numEnumValues - 1;

                  // Adjust index by direction
                  currentIndex = (currentIndex + direction + numEnumValues) %
                                 numEnumValues;

                  // Use direct index as the new value for enum parameters (NOT
                  // normalized)
                  newNormalizedValue = static_cast<float>(currentIndex);

                  juce::Logger::writeToLog(
                      "Enum parameter - Effect: " + effectName +
                      ", Param: " + juce::String(menu.currentParamIndex) +
                      ", New Index: " + juce::String(currentIndex) +
                      ", Value: " + paramInfo.enumValues[currentIndex]);

                  // IMPORTANT: Also update the actual effect parameter with
                  // DIRECT INDEX
                  if (isInputFx) {
                    audioEngine.setNamedEffectParameter(
                        effectName, menu.currentParamIndex, newNormalizedValue);
                  } else {
                    // For track effects, we need to handle two cases
                    int currentEditingTrack = menu.getCurrentEditingTrack();

                    if (currentEditingTrack >= 0) {
                      // Case 1: We're editing a specific track
                      audioEngine.setTrackNamedEffectParameter(
                          currentEditingTrack, effectName,
                          menu.currentParamIndex, newNormalizedValue);
                    } else {
                      // Case 2: We're editing master params - update all tracks
                      // that match master

                      // First update all tracks that don't have custom
                      // parameters for this effect
                      for (int trackIndex = 0; trackIndex < NUM_LOOP_TRACKS;
                           ++trackIndex) {
                        // Skip tracks with custom parameters
                        if (menu.paramsActuallyDifferFromMaster(trackIndex,
                                                                effectName)) {
                          juce::Logger::writeToLog("Skipping track " +
                                                   juce::String(trackIndex) +
                                                   " for enum parameter update "
                                                   "- has custom parameters");
                          continue;
                        }

                        // Update track effect parameter in the audio engine
                        audioEngine.setTrackNamedEffectParameter(
                            trackIndex, effectName, menu.currentParamIndex,
                            newNormalizedValue);
                      }
                    }
                  }

                  // Update parameter value in real-time
                  menu.adjustEffectParam(newNormalizedValue);
                }
              }
              // For boolean, just toggle between 0 and 1 direct values
              else if (paramInfo.type == MenuStateManager::ParamType::Boolean) {
                // Boolean just toggles between 0 and 1 (direct values)
                newNormalizedValue =
                    (currentNormalizedValue >= 0.5f) ? 0.0f : 1.0f;

                // IMPORTANT: Also update the actual effect parameter
                if (isInputFx) {
                  audioEngine.setNamedEffectParameter(
                      effectName, menu.currentParamIndex, newNormalizedValue);
                } else {
                  // For track effects, handle specific vs. master editing
                  int currentEditingTrack = menu.getCurrentEditingTrack();

                  if (currentEditingTrack >= 0) {
                    // Specific track editing
                    audioEngine.setTrackNamedEffectParameter(
                        currentEditingTrack, effectName, menu.currentParamIndex,
                        newNormalizedValue);
                  } else {
                    // Master parameter editing - update all tracks that match
                    // master

                    // First update all tracks that don't have custom parameters
                    // for this effect
                    for (int trackIndex = 0; trackIndex < NUM_LOOP_TRACKS;
                         ++trackIndex) {
                      // Skip tracks with custom parameters
                      if (menu.paramsActuallyDifferFromMaster(trackIndex,
                                                              effectName)) {
                        juce::Logger::writeToLog(
                            "Skipping track " + juce::String(trackIndex) +
                            " for boolean parameter update - has custom "
                            "parameters");
                        continue;
                      }

                      // Update track effect parameter in the audio engine
                      audioEngine.setTrackNamedEffectParameter(
                          trackIndex, effectName, menu.currentParamIndex,
                          newNormalizedValue);
                    }
                  }
                }

                // Update parameter value in real-time
                menu.adjustEffectParam(newNormalizedValue);
              }

              // After applying changes to the effect param through the
              // AudioEngine and MenuStateManager Check if we need to update the
              // corresponding FX knob (if this is a main parameter)
              bool isInputEffect2 = (menu.currentMode == MM::InputFxParamValue);
              updateMainParameterKnob(effectName, isInputEffect2,
                                      newNormalizedValue);
            }

            // Reset the tracking value after a step to avoid multiple steps
            prevValueKnob = currentValue;
          } else {
            // Just update tracking value
            prevValueKnob = currentValue;
          }
        }
        // Standard behavior for numeric parameters (Float, Int)
        else {
          // Directly use knob position as the normalized parameter value
          // (0.0-1.0)
          float newNormalizedVal =
              juce::jlimit<float>(0.0f, 1.0f, currentValue);

          if (!effectName.isEmpty()) {
            // IMPORTANT: Also update the actual effect parameter
            bool isInputEffect = (menu.currentMode == MM::InputFxParamValue);

            if (isInputEffect) {
              audioEngine.setNamedEffectParameter(
                  effectName, static_cast<size_t>(menu.currentParamIndex),
                  newNormalizedVal);
              juce::Logger::writeToLog("Updated input effect " + effectName +
                                       " parameter " +
                                       juce::String(menu.currentParamIndex) +
                                       " to " + juce::String(newNormalizedVal));
            } else {
              // Apply to tracks WITHOUT custom parameters for this effect
              for (int trackIndex = 0; trackIndex < NUM_LOOP_TRACKS;
                   ++trackIndex) {
                // IMPORTANT FIX: Skip tracks that have ANY custom parameters
                // for this effect
                if (menuState.paramsActuallyDifferFromMaster(trackIndex,
                                                             effectName)) {
                  juce::Logger::writeToLog(
                      "Skipping track valueKnob " + juce::String(trackIndex) +
                      " for parameter update - has custom parameters");
                  continue;
                }

                // MODIFIED: always update the trackeffect params, also when
                // disabled
                audioEngine.setTrackNamedEffectParameter(trackIndex, effectName,
                                                         menu.currentParamIndex,
                                                         newNormalizedVal);
              }
            }

            // Update parameter value in real-time
            menu.adjustEffectParam(newNormalizedVal);
          }

          // After applying the parameter change
          bool isInputFx = (menu.currentMode == MM::InputFxParamValue);
          updateMainParameterKnob(effectName, isInputFx, newNormalizedVal);

          prevValueKnob = currentValue;
        }
        break;
      }
      // Handle settings categories and values
      case MM::SettingsCategories: {
        float caseValue = slider->getValue();
        float delta = caseValue - prevValueKnob;

        if (std::abs(delta) > 0.1f) {
          menu.scrollSettingsCategories(delta > 0 ? 1 : -1);
          prevValueKnob = caseValue;
        }
      } break;

      case MM::SettingsList: {
        float caseValue = slider->getValue();
        float delta = caseValue - prevValueKnob;

        if (std::abs(delta) > 0.1f) {
          menu.scrollSettingsList(delta > 0 ? 1 : -1);
          prevValueKnob = caseValue;
        }
      } break;

      case MM::SettingsValue: {
        float caseValue = slider->getValue();
        handleSettingKnobStepping(caseValue, false);
      } break;

      case MM::TrackSettings: {
        float caseValue = slider->getValue();
        float delta = caseValue - prevValueKnob;

        if (std::abs(delta) > 0.1f) {
          menu.scrollTrackSettings(delta > 0 ? 1 : -1);
          prevValueKnob = caseValue;
        }
      } break;

      case MM::TrackSettingsValue: {
        float caseValue = slider->getValue();
        handleSettingKnobStepping(caseValue, true);
      } break;

      case MM::None:
        // No menu active, no action needed
        break;

      default:
        prevValueKnob = currentValue;
        break;
    }

    // Always update the display after any changes
    displayBox.setText(getDisplayText());
  }
}

void MainComponent::handleSettingKnobStepping(float currentValue,
                                              bool isTrackSetting) {
  auto& menu = menuState;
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
      } else  // Boolean
      {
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

// Update the getDisplayText method to use the JSON parameter information
juce::String MainComponent::getDisplayText() {
  using MM = MenuStateManager::MenuMode;
  auto& menu = menuState;
  auto effectName = menu.getCurrentEffectName();

  // Add indicator for track-specific parameters
  juce::String customMarker = "";
  int currentTrack = -1;
  bool specificParams = false;

  currentTrack = menu.getCurrentEditingTrack();
  specificParams = menu.hasTrackSpecificParams(currentTrack, effectName);

  if (currentTrack >= 0 && specificParams) {
    customMarker = " [Track" + juce::String(currentTrack + 1) + "]";
  }

  // Return early if the effect name is empty to avoid crashes
  // if (menu.currentMode != MM::None && effectName.isEmpty())
  //     return "Invalid Effect";

  switch (menu.currentMode) {
    case MM::None: {
      float currentBPM = audioEngine.getBPM();
      return "Main Display\nBPM: " + juce::String(currentBPM);
    }

    case MM::InputFxList:
      return "FX::I\n< " + effectName + " >";

    case MM::TrackFxList: {
      // Indicate if this is an input effect being used on a track
      bool isInputEffect = menu.isInputEffect(effectName);
      return juce::String("FX::T") + (isInputEffect ? "(I)" : "") + "\n< " +
             effectName + customMarker + " >";
    }

    case MM::InputFxEdit:
    case MM::TrackFxEdit: {
      bool isInputFx = (menu.currentMode == MM::InputFxEdit);
      // For track edit mode, check if the effect is an input effect
      if (!isInputFx && menu.isInputEffect(effectName)) {
        isInputFx =
            true;  // This is actually an input effect being used on a track
      }

      auto paramInfo = menu.getCurrentParameterInfo();

      if (paramInfo.label.isEmpty())
        return (isInputFx ? (menu.currentMode == MM::TrackFxEdit ? "FX::T(I)::"
                                                                 : "FX::I::")
                          : "FX::T::") +
               effectName + "\nNo parameters";

      // Get the normalized value using the proper parameter source
      float normalizedValue =
          menu.getEffectParams(effectName,
                               isInputFx && menu.currentMode == MM::InputFxEdit)
              .params[static_cast<size_t>(menu.currentParamIndex)];

      // Format value with proper units
      juce::String valueStr =
          menu.getFormattedParamValue(paramInfo, normalizedValue);

      // Add a * to indicate a main parameter
      juce::String mainMarker = paramInfo.isMain ? "*" : "";

      return (isInputFx ? (menu.currentMode == MM::TrackFxEdit ? "FX::T(I)::"
                                                               : "FX::I::")
                        : "FX::T::") +
             effectName +
             (menu.currentMode == MM::TrackFxEdit ? customMarker : "") + "\n" +
             "< " + paramInfo.label + mainMarker + ": " + valueStr + " >";
    }

    case MM::InputFxParamValue:
    case MM::TrackFxParamValue: {
      bool isInputFx = (menu.currentMode == MM::InputFxParamValue);
      // For track value edit mode, check if the effect is an input effect
      if (!isInputFx && menu.isInputEffect(effectName)) {
        isInputFx =
            true;  // This is actually an input effect being used on a track
      }

      auto paramInfo = menu.getCurrentParameterInfo();

      if (paramInfo.label.isEmpty())
        return (isInputFx
                    ? (menu.currentMode == MM::TrackFxParamValue ? "FX::T(I)::"
                                                                 : "FX::I::")
                    : "FX::T::") +
               effectName + "\nNo parameter selected";

      // Get the normalized value using the proper parameter source
      float normalizedValue =
          menu.getEffectParams(
                  effectName,
                  isInputFx && menu.currentMode == MM::InputFxParamValue)
              .params[static_cast<size_t>(menu.currentParamIndex)];

      // Format value with proper units
      juce::String valueStr =
          menu.getFormattedParamValue(paramInfo, normalizedValue);

      return (isInputFx
                  ? (menu.currentMode == MM::TrackFxParamValue ? "FX::T(I)::"
                                                               : "FX::I::")
                  : "FX::T::") +
             effectName + "::" + paramInfo.label + "\nValue = < " + valueStr +
             " >";
    }

    // Settings categories and values
    case MM::SettingsCategories: {
      if (menu.settingsCategories.empty()) return "Settings\n<No Categories>";

      const auto& category = menu.settingsCategories[static_cast<size_t>(
          menu.currentSettingsCategoryIndex)];
      return "Settings\n< " + category.label + " >";
    }

    case MM::SettingsList: {
      if (menu.currentSettingsCategoryIndex < 0 ||
          static_cast<size_t>(menu.currentSettingsCategoryIndex) >=
              menu.settingsCategories.size())
        return "Settings\n<Invalid Category>";

      const auto& category = menu.settingsCategories[static_cast<size_t>(
          menu.currentSettingsCategoryIndex)];

      if (menu.currentSettingsIndex < 0 ||
          static_cast<size_t>(menu.currentSettingsIndex) >=
              category.settings.size())
        return category.label + "\n<No Settings>";

      const auto& setting =
          category.settings[static_cast<size_t>(menu.currentSettingsIndex)];
      float normalizedValue = menu.getSettingValue(setting.parameterID);
      juce::String valueStr =
          menu.getFormattedSettingValue(setting, normalizedValue);

      return category.label + "\n< " + setting.label + ": " + valueStr + " >";
    }

    case MM::SettingsValue: {
      if (menu.currentSettingsCategoryIndex < 0 ||
          static_cast<size_t>(menu.currentSettingsCategoryIndex) >=
              menu.settingsCategories.size())
        return "Settings\n<Invalid Category>";

      const auto& category = menu.settingsCategories[static_cast<size_t>(
          menu.currentSettingsCategoryIndex)];

      if (menu.currentSettingsIndex < 0 ||
          static_cast<size_t>(menu.currentSettingsIndex) >=
              category.settings.size())
        return category.label + "\n<Invalid Setting>";

      const auto& setting =
          category.settings[static_cast<size_t>(menu.currentSettingsIndex)];
      float normalizedValue = menu.getSettingValue(setting.parameterID);
      juce::String valueStr =
          menu.getFormattedSettingValue(setting, normalizedValue);

      return category.label + "::" + setting.label + "\nValue = < " + valueStr +
             " >";
    }

    case MM::TrackSettings: {
      if (menu.trackSettings.empty()) return "Track Settings\n<No Settings>";

      const auto& setting = menu.trackSettings[static_cast<size_t>(
          menu.currentTrackSettingIndex)];

      // Show which track is being edited
      juce::String trackPrefix;
      if (menu.getCurrentEditingTrack() >= 0)
        trackPrefix =
            "Track " + juce::String(menu.getCurrentEditingTrack() + 1) + "::";
      else
        trackPrefix = "Master::";

      // Add * if this track has a custom value
      juce::String settingMarker = "";
      if (menu.getCurrentEditingTrack() >= 0 &&
          menu.hasTrackSpecificSetting(menu.getCurrentEditingTrack(),
                                       setting.parameterID))
        settingMarker = "*";

      float value = menu.getTrackSettingValue(menu.getCurrentEditingTrack(),
                                              setting.parameterID);
      juce::String valueStr = menu.getFormattedSettingValue(setting, value);

      return trackPrefix + "Settings\n< " + setting.label + settingMarker +
             ": " + valueStr + " >";
    }

    case MM::TrackSettingsValue: {
      if (menu.trackSettings.empty() || menu.currentTrackSettingIndex < 0 ||
          static_cast<size_t>(menu.currentTrackSettingIndex) >=
              menu.trackSettings.size())
        return "Track Settings\n<Invalid Setting>";

      const auto& setting = menu.trackSettings[static_cast<size_t>(
          menu.currentTrackSettingIndex)];

      // Show which track is being edited
      juce::String trackPrefix;
      if (menu.getCurrentEditingTrack() >= 0)
        trackPrefix =
            "Track " + juce::String(menu.getCurrentEditingTrack() + 1) + "::";
      else
        trackPrefix = "Master::";

      float value = menu.getTrackSettingValue(menu.getCurrentEditingTrack(),
                                              setting.parameterID);
      juce::String valueStr = menu.getFormattedSettingValue(setting, value);

      return trackPrefix + "Settings::" + setting.label + "\nValue = < " +
             valueStr + " >";
    }
  }
  return {};
}

float MainComponent::getHoldTime() const {
  return settingsManager.getButtonHoldDuration();
}

void MainComponent::mouseDown(const juce::MouseEvent& event) {
  // Handle input edit button hold
  if (event.eventComponent == &headerComponent->getInputEditButton()) {
    // Only Show hold if not in inputfx menu
    if (menuState.currentMode != MenuStateManager::MenuMode::InputFxList &&
        menuState.currentMode != MenuStateManager::MenuMode::InputFxEdit &&
        menuState.currentMode != MenuStateManager::MenuMode::InputFxParamValue) {
      headerComponent->setInputEditButtonMouseDownTime(
          juce::Time::currentTimeMillis());
      headerComponent->setIsInputEditButtonBeingHeld(true);
      repaint();  // Start the visual feedback
    }
  }
  // Handle track edit button hold
  else if (event.eventComponent == &headerComponent->getTrackEditButton()) {
    // Only Show hold if not in trackfx menu
    if (menuState.currentMode != MenuStateManager::MenuMode::TrackFxList &&
        menuState.currentMode != MenuStateManager::MenuMode::TrackFxEdit &&
        menuState.currentMode !=
            MenuStateManager::MenuMode::TrackFxParamValue) {
      headerComponent->setTrackEditButtonMouseDownTime(
          juce::Time::currentTimeMillis());
      headerComponent->setIsTrackEditButtonBeingHeld(true);
      repaint();  // Start the visual feedback
    }
  }
  // Handle Track FX buttons mouseDown
  else if (event.eventComponent == &trackFxButtonA) {
    isTrackFxButtonABeingHeld = true;
    trackFxButtonAMouseDownTime = juce::Time::currentTimeMillis();
    repaint();
  } else if (event.eventComponent == &trackFxButtonB) {
    isTrackFxButtonBBeingHeld = true;
    trackFxButtonBMouseDownTime = juce::Time::currentTimeMillis();
    repaint();
  } else if (event.eventComponent == &trackFxButtonC) {
    isTrackFxButtonCBeingHeld = true;
    trackFxButtonCMouseDownTime = juce::Time::currentTimeMillis();
    repaint();
  } else if (event.eventComponent == &trackFxButtonD) {
    isTrackFxButtonDBeingHeld = true;
    trackFxButtonDMouseDownTime = juce::Time::currentTimeMillis();
    repaint();
  } else if (event.eventComponent == &undoRedoButton) {
    // New code for undo button hold detection
    undoButtonMouseDownTime = juce::Time::currentTimeMillis();
    isUndoButtonBeingHeld = true;
    repaint();
  } else if (event.eventComponent == &allStartStopButton) {
    allStartStopButtonMouseDownTime = juce::Time::currentTimeMillis();
    isAllStartStopButtonBeingHeld = true;
    repaint();
  } else if (event.eventComponent == &headerComponent->getExitButton()) {
    // Only show hold if not already in None mode
    if (menuState.currentMode != MenuStateManager::MenuMode::None) {
      headerComponent->setExitButtonMouseDownTime(juce::Time::currentTimeMillis());
      headerComponent->setIsExitButtonBeingHeld(true);
      repaint();
    }
  }
}

void MainComponent::mouseUp(const juce::MouseEvent& event) {
  float holdMs = (float)(getHoldTime() * 1000.0f);

  // Handle input edit button mouseUp
  if (event.eventComponent == &headerComponent->getInputEditButton()) {
    auto holdDuration =
        juce::Time::currentTimeMillis() - headerComponent->getInputEditButtonMouseDownTime();
    headerComponent->setIsInputEditButtonBeingHeld(false);

    // Don't reset the color here - updateEffectControls will handle it
    repaint();

    if (holdDuration >= holdMs) {
      // Handle long press - open input FX menu
      handleInputEditButtonHold();
    }
    // Short clicks are already handled in buttonClicked
  }
  // Handle track edit button mouseUp
  else if (event.eventComponent == &headerComponent->getTrackEditButton()) {
    auto holdDuration =
        juce::Time::currentTimeMillis() - headerComponent->getTrackEditButtonMouseDownTime();
    headerComponent->setIsTrackEditButtonBeingHeld(false);

    // Reset the button color right away to avoid the orange effect staying
    // visible
    headerComponent->getTrackEditButton().setColour(juce::TextButton::buttonColourId,
                              juce::Colour(16, 16, 23));
    repaint();

    if (holdDuration >= holdMs) {
      // Handle long press - open track FX menu
      handleTrackEditButtonHold();
    }
    // Short clicks are already handled in buttonClicked
  }
  // Handle Track FX buttons mouseUp
  else if (event.eventComponent == &trackFxButtonA) {
    auto holdDuration =
        juce::Time::currentTimeMillis() - trackFxButtonAMouseDownTime;
    isTrackFxButtonABeingHeld = false;
    repaint();

    if (holdDuration >= holdMs) {
      // Handle hold action for Track FX button A
      handleTrackFxButtonHold(&trackFxButtonA, trackFxButtonAHoldIndex);
    } else {
      // Update button colors after release (for short press only)
      updateButtonAppearanceFromState();
    }
    // Short clicks are handled in buttonClicked
  } else if (event.eventComponent == &trackFxButtonB) {
    auto holdDuration =
        juce::Time::currentTimeMillis() - trackFxButtonBMouseDownTime;
    isTrackFxButtonBBeingHeld = false;
    repaint();

    if (holdDuration >= holdMs) {
      // Handle hold action for Track FX button B
      handleTrackFxButtonHold(&trackFxButtonB, trackFxButtonBHoldIndex);
    } else {
      // Update button colors after release (for short press only)
      updateButtonAppearanceFromState();
    }
    // Short clicks are handled in buttonClicked
  } else if (event.eventComponent == &trackFxButtonC) {
    auto holdDuration =
        juce::Time::currentTimeMillis() - trackFxButtonCMouseDownTime;
    isTrackFxButtonCBeingHeld = false;
    repaint();

    if (holdDuration >= holdMs) {
      // Handle hold action for Track FX button C
      handleTrackFxButtonHold(&trackFxButtonC, trackFxButtonCHoldIndex);
    } else {
      // Update button colors after release (for short press only)
      updateButtonAppearanceFromState();
    }
    // Short clicks are handled in buttonClicked
  } else if (event.eventComponent == &trackFxButtonD) {
    auto holdDuration =
        juce::Time::currentTimeMillis() - trackFxButtonDMouseDownTime;
    isTrackFxButtonDBeingHeld = false;
    repaint();

    if (holdDuration >= holdMs) {
      // Handle hold action for Track FX button D
      handleTrackFxButtonHold(&trackFxButtonD, trackFxButtonDHoldIndex);
    } else {
      // Update button colors after release (for short press only)
      updateButtonAppearanceFromState();
    }
    // Short clicks are handled in buttonClicked
  } else if (event.eventComponent == &undoRedoButton) {
    auto holdDuration =
        juce::Time::currentTimeMillis() - undoButtonMouseDownTime;
    isUndoButtonBeingHeld = false;
    repaint();

    // Check if held long enough to reset params
    if (holdDuration >= holdMs) {
      // Handle the long-press to reset parameters for the currently editing
      // track
      int currentTrack = menuState.getCurrentEditingTrack();
      if (currentTrack >= 0 && isCurrentTrackEffectInEditMode()) {
        resetTrackParamsToMaster(currentTrack);

        // Provide visual feedback
        if (loopTracks[static_cast<size_t>(currentTrack)] != nullptr) {
          loopTracks[static_cast<size_t>(currentTrack)]->flashReset();
        }
      }
    }
    // Short click is handled by the normal button click handler
  } else if (event.eventComponent == &allStartStopButton) {
    auto holdDuration =
        juce::Time::currentTimeMillis() - allStartStopButtonMouseDownTime;
    isAllStartStopButtonBeingHeld = false;

    // Reset color to appropriate state based on track states
    updateAllStartStopButtonColor();
    repaint();

    if (holdDuration >= holdMs) {
      // Long press - clear all tracks
      handleAllStartStopButtonHold();
    }
    // Short clicks are already handled in buttonClicked
  } else if (event.eventComponent == &headerComponent->getExitButton()) {
    auto holdDuration =
        juce::Time::currentTimeMillis() - headerComponent->getExitButtonMouseDownTime();
    headerComponent->setIsExitButtonBeingHeld(false);

    // Reset color to appropriate state based on menu state
    updateEffectControls();
    repaint();

    if (holdDuration >= holdMs) {
      // Handle long press - exit all menus
      handleExitButtonHold();
    }
    // Short clicks are already handled in buttonClicked
  }

  // Update all button colors to reflect the current state
  updateButtonAppearanceFromState();
  repaint();
}

void MainComponent::mouseExit(const juce::MouseEvent& event) {
  // Handle input edit button mouseExit
  if (event.eventComponent == &headerComponent->getInputEditButton() &&
      headerComponent->getIsInputEditButtonBeingHeld()) {
    // Cancel the long-press if mouse leaves the button
    headerComponent->setIsInputEditButtonBeingHeld(false);

    // Don't directly set color - call updateEffectControls to set appropriate color
    updateEffectControls();
    repaint();
  }
  // Handle track edit button mouseExit
  else if (event.eventComponent == &headerComponent->getTrackEditButton() &&
           headerComponent->getIsTrackEditButtonBeingHeld()) {
    // Cancel the long-press if mouse leaves the button
    headerComponent->setIsTrackEditButtonBeingHeld(false);

    // Don't directly set color - call updateEffectControls to set appropriate
    // color
    updateEffectControls();
    repaint();
  } else if (event.eventComponent == &undoRedoButton && isUndoButtonBeingHeld) {
    // Cancel the long-press if mouse leaves the button
    isUndoButtonBeingHeld = false;
    repaint();
  }
  // Handle Track FX buttons mouseExit
  else if (event.eventComponent == &trackFxButtonA &&
           isTrackFxButtonABeingHeld) {
    isTrackFxButtonABeingHeld = false;
    // Reset button color
    trackFxButtonA.setColour(
        juce::TextButton::buttonColourId,
        getLookAndFeel().findColour(juce::TextButton::buttonColourId));
    repaint();
  } else if (event.eventComponent == &trackFxButtonB &&
             isTrackFxButtonBBeingHeld) {
    isTrackFxButtonBBeingHeld = false;
    // Reset button color
    trackFxButtonB.setColour(
        juce::TextButton::buttonColourId,
        getLookAndFeel().findColour(juce::TextButton::buttonColourId));
    repaint();
  } else if (event.eventComponent == &trackFxButtonC &&
             isTrackFxButtonCBeingHeld) {
    isTrackFxButtonCBeingHeld = false;
    // Reset button color
    trackFxButtonC.setColour(
        juce::TextButton::buttonColourId,
        getLookAndFeel().findColour(juce::TextButton::buttonColourId));
    repaint();
  } else if (event.eventComponent == &trackFxButtonD &&
             isTrackFxButtonDBeingHeld) {
    isTrackFxButtonDBeingHeld = false;
    // Reset button color
    trackFxButtonD.setColour(
        juce::TextButton::buttonColourId,
        getLookAndFeel().findColour(juce::TextButton::buttonColourId));
    repaint();
  } else if (event.eventComponent == &allStartStopButton &&
             isAllStartStopButtonBeingHeld) {
    // Cancel the long-press if mouse leaves the button
    isAllStartStopButtonBeingHeld = false;

    // Reset color to appropriate state based on track states
    updateAllStartStopButtonColor();
    repaint();
  } else if (event.eventComponent == &headerComponent->getExitButton() && isExitButtonBeingHeld) {
    // Cancel the long-press if mouse leaves the button
    isExitButtonBeingHeld = false;
    repaint();
  }
}

//==============================================================================
void MainComponent::createMenuBar() { menuBar.setModel(this); }

juce::StringArray MainComponent::getMenuBarNames() {
  return {"File", "Settings", "Debug"};
}

juce::PopupMenu MainComponent::getMenuForIndex(
    int menuIndex, const juce::String& /*menuName*/) {
  juce::PopupMenu menu;

  if (menuIndex == 0)  // File menu
  {
    menu.addItem(SaveProject, "Save Project...");
    menu.addItem(LoadProject, "Load Project...");
    menu.addSeparator();
    menu.addItem(ExportWAV, "Export as WAV...");
    menu.addItem(ExportMP3, "Export as MP3...");
  } else if (menuIndex == 1)  // Settings menu
  {
    menu.addItem(Settings, "Settings...");
  } else if (menuIndex == 2)  // Debug menu
  {
    menu.addItem(DebugOscillator, "Oscillator");
    menu.addItem(RunTests, "Run System Tests");
  }

  return menu;
}

void MainComponent::menuItemSelected(int menuItemID,
                                     int /*topLevelMenuIndex*/) {
  handleMenuAction(menuItemID);
}

void MainComponent::handleMenuAction(int menuItemID) {
  switch (menuItemID) {
    case SaveProject:
      saveProject();
      break;

    case LoadProject:
      loadProject();
      break;

    case ExportWAV:
      exportAudio(false);
      break;

    case ExportMP3:
      exportAudio(true);
      break;

    case Settings:
      showSettingsWindow();
      break;

    case DebugOscillator:
      createOscillatorWindow();
      break;

    case RunTests:
      TestRunner::getInstance().runAllTests();
      break;

    default:
      break;
  }
}

void MainComponent::saveProject() {
  auto* chooser = new juce::FileChooser(
      "Save Project",
      juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
      "*.jls");
  chooser->launchAsync(
      juce::FileBrowserComponent::saveMode,
      [this, chooser](const juce::FileChooser& fc) {
        auto file = fc.getResult();
        if (file != juce::File{})
          audioEngine.saveProject(file);  // Now using saveProject method
        delete chooser;
      });
}

void MainComponent::loadProject() {
  auto* chooser = new juce::FileChooser(
      "Load Project",
      juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
      "*.jls");
  chooser->launchAsync(
      juce::FileBrowserComponent::openMode,
      [this, chooser](const juce::FileChooser& fc) {
        auto file = fc.getResult();
        if (file != juce::File{}) {
          audioEngine.loadProject(file);  // Now using loadProject method
          if (headerComponent != nullptr) {
            headerComponent->setBPM(audioEngine.getBPM());
          }
          // Update all loop tracks and effect panels
          for (int i = 0; i < NUM_LOOP_TRACKS; ++i)
            if (loopTracks[static_cast<size_t>(i)] != nullptr)
              loopTracks[static_cast<size_t>(i)]->updateFromAudioEngine();

          // if (inputEffectsPanel != nullptr)
          //     inputEffectsPanel->updateEffectStates();

          // if (trackEffectsPanel != nullptr)
          //     trackEffectsPanel->updateEffectStates();
        }
        delete chooser;
      });
}

void MainComponent::exportAudio(bool isMP3) {
  juce::String extension = isMP3 ? "*.mp3" : "*.wav";
  juce::String title = isMP3 ? "Export as MP3" : "Export as WAV";

  auto* chooser = new juce::FileChooser(
      title, juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
      extension);
  chooser->launchAsync(juce::FileBrowserComponent::saveMode,
                       [this, isMP3, chooser](const juce::FileChooser& fc) {
                         auto file = fc.getResult();
                         if (file != juce::File{})
                           audioEngine.exportAudio(
                               file, isMP3);  // Now using exportAudio method
                         delete chooser;
                       });
}

void MainComponent::showSettingsWindow() {
  // Store current values for comparison
  /*float prevInputGain = settingsManager.getDefaultInputGain();
  float prevInputRouteVolume = settingsManager.getDefaultInputRouteVolume();
  float prevMainVolume = settingsManager.getDefaultMainVolume();*/

  // Show the settings window
  SettingsWindow::showSettingsDialog(settingsManager, audioEngine,
                                     *keybindingManager, menuState);

  // Create a timer that checks for window closure and then applies settings
  class SettingsClosureTimer : public juce::Timer {
   public:
    SettingsClosureTimer(MainComponent* owner) : mainComponent(owner) {
      startTimer(100);
    }
    void timerCallback() override {
      // Check if the dialog is still active
      bool stillExists = false;

      for (int i = 0; i < juce::Desktop::getInstance().getNumComponents();
           ++i) {
        auto* comp = juce::Desktop::getInstance().getComponent(i);
        if (comp != nullptr && comp->getName() == "Settings") {
          stillExists = true;
          break;
        }
      }

      if (!stillExists) {
        // Dialog closed, apply settings
        mainComponent->applySettings();
        DBG("MainComponent: Settings window closed, applying settings");
        stopTimer();
        delete this;
      }
    }

   private:
    MainComponent* mainComponent;
  };

  // Create the timer - it will delete itself
  new SettingsClosureTimer(this);
}

void MainComponent::applySettings() {
  // Update the look and feel to apply theme changes
  lookAndFeel.updateTheme();

  // Apply settings to HeaderComponent
  if (headerComponent != nullptr) {
    headerComponent->applySettings();
  }

  // Update knob with value from settings
  inputRouteKnob.setValue(settingsManager.getDefaultInputRouteVolume(),
                          juce::dontSendNotification);

  // Update the audio engine value
  audioEngine.setInputRouteVolume(settingsManager.getDefaultInputRouteVolume());

  // Log for debugging
  DBG("TTest: MainComponent::applySettings - Updated knob values from "
      "settings");
  DBG("  Input Route: " +
      juce::String(settingsManager.getDefaultInputRouteVolume()));

  // Update font size
  // bpmLabel.setFont(juce::Font({},
  // static_cast<float>(settingsManager.getFontSize()), juce::Font::plain));
  // // Corrected constructor usage
  // TODO: add track updates for settings and maybe fishual reload of comps,
  // outsource all stuff in init to funcs

  // Repaint to apply visual changes
  repaint();
}

// Set value knob to show current track's parameter value when track selected
void MainComponent::handleTrackSelection(int trackIndex) {
  // Update the MenuStateManager with which track we're editing
  menuState.setCurrentEditingTrack(trackIndex);

  // Get current effect
  juce::String currentEffect = menuState.getCurrentEffectName();
  if (currentEffect.isEmpty()) return;

  // If we're in track effect edit mode, update the UI to show parameters for
  // the selected track
  if (menuState.currentMode == MenuStateManager::MenuMode::TrackFxEdit ||
      menuState.currentMode == MenuStateManager::MenuMode::TrackFxParamValue) {
    // Make sure all track edit buttons show the correct state
    for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
      if (loopTracks[static_cast<size_t>(i)] != nullptr) {
        // Update selected state (only one track can be selected at a time)
        loopTracks[static_cast<size_t>(i)]->setSelected(i == trackIndex);

        // Update blinking state (all non-selected tracks should blink in edit
        // mode)
        loopTracks[static_cast<size_t>(i)]->setBlinkingFX(i != trackIndex);

        // Update effect active state
        bool effectActive = audioEngine.isNamedEffectEnabled(currentEffect, i);
        loopTracks[static_cast<size_t>(i)]->setEffectActive(effectActive);

        // IMPROVED CHECK: Verify track parameters actually differ from master
        bool trulyHasCustomParams = false;
        if (menuState.hasTrackSpecificParams(i, currentEffect)) {
          trulyHasCustomParams =
              menuState.paramsActuallyDifferFromMaster(i, currentEffect);
        }

        // Update custom parameters state
        loopTracks[static_cast<size_t>(i)]->setHasCustomParams(
            trulyHasCustomParams);
      }
    }

    // Update value knob to show current track's parameter value
    if (!currentEffect.isEmpty() && trackIndex >= 0) {
      auto paramInfo = menuState.getCurrentParameterInfo();
      if (!paramInfo.label.isEmpty()) {
        // Get the normalized value for this track's parameter
        float normalizedValue =
            menuState.getEffectParams(currentEffect, false)
                .params[static_cast<size_t>(menuState.currentParamIndex)];

        // Update value knob to show the correct parameter value
        valueKnob.setValue(normalizedValue, juce::dontSendNotification);
      }
    }
  }

  // Update UI to reflect the change
  displayBox.setText(getDisplayText());
}

// Add this helper method to check if track selection mode is active
bool MainComponent::isTrackSelectionActive() const {
  juce::String currentEffect = menuState.getCurrentEffectName();
  if (currentEffect.isEmpty()) return false;

  auto it = trackEffectSelectionMode.find(currentEffect);
  return (it != trackEffectSelectionMode.end()) ? it->second : false;
}

// Also add this helper method to check if track effect edit mode is active
bool MainComponent::isCurrentTrackEffectInEditMode() const {
  auto effectName = menuState.getCurrentEffectName();
  if (effectName.isEmpty()) return false;

  auto it = trackEffectEditMode.find(effectName);
  return (it != trackEffectEditMode.end()) ? it->second : false;
}

void MainComponent::updateTrackEditButtonBlinking(bool enable) {
  // Update blinking state for all track edit buttons
  for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
    if (loopTracks[static_cast<size_t>(i)] != nullptr) {
      // Only make it blink if the track has this effect enabled
      juce::String currentEffect = menuState.getCurrentEffectName();
      bool effectActive = !currentEffect.isEmpty() &&
                          audioEngine.isNamedEffectEnabled(currentEffect, i);

      loopTracks[static_cast<size_t>(i)]->setBlinkingFX(enable && effectActive);
    }
  }
}

void MainComponent::toggleTrackEffectEditMode(const juce::String& effectName) {
  // First check if we're already in edit mode
  bool wasInEditMode = trackEffectEditMode[effectName];

  // Toggle the edit mode
  trackEffectEditMode[effectName] = !wasInEditMode;

  // Toggle selection mode in the opposite way
  trackEffectSelectionMode[effectName] = wasInEditMode;

  // IMPORTANT FIX: Always reset track selection when exiting edit mode
  if (wasInEditMode) {
    // We're switching from edit mode to selection mode - reset track
    // selection
    menuState.setCurrentEditingTrack(-1);
  }

  // Make sure we update UI for all tracks
  for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
    if (loopTracks[static_cast<size_t>(i)] != nullptr) {
      // Clear any existing selection when entering edit mode
      if (!wasInEditMode) {
        menuState.setCurrentEditingTrack(-1);
      }

      // Force blinking state update
      bool shouldBlink = !wasInEditMode && trackEffectEditMode[effectName];
      loopTracks[static_cast<size_t>(i)]->setBlinkingFX(shouldBlink);
      loopTracks[static_cast<size_t>(i)]->setCompatible(
          true);  // All tracks compatible in edit mode
    }
  }

  // Update UI
  updateEffectControls();
}

void MainComponent::handleAllStartStopButton() {
  // Check if any track is currently playing, recording or overdubbing
  bool anyTrackActive = false;
  bool anyTrackHasContent = false;

  for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
    if (audioEngine.isTrackPlaying(i) || audioEngine.isTrackRecording(i) ||
        audioEngine.isTrackOverdubbing(i)) {
      anyTrackActive = true;
    }

    if (audioEngine.hasContent(i)) {
      anyTrackHasContent = true;
    }
  }

  // If any track is active, stop all tracks
  if (anyTrackActive) {
    for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
      if (audioEngine.isTrackPlaying(i) || audioEngine.isTrackRecording(i)) {
        audioEngine.stopPlayback(i);
        audioEngine.stopRecording(i);

        // Update LoopTrackComponent state
        if (loopTracks[static_cast<size_t>(i)] != nullptr) {
          loopTracks[static_cast<size_t>(i)]->updateFromAudioEngine();
        }
      }
    }
  }
  // If no track is active but at least one track has content, start all
  // tracks with content
  else if (anyTrackHasContent) {
    for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
      if (audioEngine.hasContent(i) && !audioEngine.isTrackPlaying(i)) {
        audioEngine.startPlayback(i);

        // Update LoopTrackComponent state
        if (loopTracks[static_cast<size_t>(i)] != nullptr) {
          loopTracks[static_cast<size_t>(i)]->updateFromAudioEngine();
        }
      }
    }
  }

  // Update the button color based on the new state
  updateAllStartStopButtonColor();
}

void MainComponent::updateAllStartStopButtonColor() {
  bool anyTrackActive = false;
  bool anyTrackHasContent = false;

  for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
    if (audioEngine.isTrackPlaying(i) || audioEngine.isTrackRecording(i) ||
        audioEngine.isTrackOverdubbing(i)) {
      anyTrackActive = true;
    }

    if (audioEngine.hasContent(i)) {
      anyTrackHasContent = true;
    }
  }

  // Set the button color based on the current state
  if (anyTrackActive) {
    // One or more tracks are playing - use bright green
    allStartStopButton.setColour(juce::TextButton::buttonColourId,
                                 juce::Colours::lime.darker());
  } else if (anyTrackHasContent) {
    // No tracks playing, but at least one has content - use dark blue
    allStartStopButton.setColour(juce::TextButton::buttonColourId,
                                 juce::Colours::darkblue);
  } else {
    // All tracks are empty - use default color
    allStartStopButton.setColour(juce::TextButton::buttonColourId,
                                 juce::Colour(16, 16, 23));
  }
}

void MainComponent::handleAllStartStopButtonHold() {
  // Ask for confirmation before clearing all tracks
  juce::NativeMessageBox::showOkCancelBox(
      juce::AlertWindow::WarningIcon, "Clear All Tracks",
      "Are you sure you want to clear all loop tracks? This action cannot be "
      "undone.",
      nullptr, juce::ModalCallbackFunction::create([this](int result) {
        if (result == 1)  // 'OK' was clicked
        {
          // Clear all tracks
          for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
            audioEngine.clearTrack(i);

            // Update LoopTrackComponent to reflect the change
            if (loopTracks[static_cast<size_t>(i)] != nullptr) {
              loopTracks[static_cast<size_t>(i)]->updateFromAudioEngine();
            }
          }

          // Show a brief flash confirmation
          allStartStopButton.setColour(juce::TextButton::buttonColourId,
                                       juce::Colours::red.brighter(0.3f));

          // Schedule a reset of the button color after a short delay
          juce::Timer::callAfterDelay(300, [this]() {
            updateAllStartStopButtonColor();
            repaint();
          });
        }
      }));
}

//==============================================================================
// ApplicationCommandTarget implementation
juce::ApplicationCommandTarget* MainComponent::getNextCommandTarget() {
  return nullptr;  // Return parent component if applicable
}

void MainComponent::getAllCommands(juce::Array<juce::CommandID>& /*commands*/) {
  // Add main component commands
  // commands.add(KeybindingManager::inputEdit);
  // commands.add(KeybindingManager::trackEdit);
  // commands.add(KeybindingManager::menuButton);
  // Add more commands as needed
}

void MainComponent::getCommandInfo(juce::CommandID /*commandID*/,
                                   juce::ApplicationCommandInfo& /*result*/) {
  // switch (commandID)
  // {
  //     case KeybindingManager::inputEdit:
  //         result.setInfo("Input Edit", "Toggle input edit mode", "Global",
  //         0);
  //         // result.addDefaultKeypress(KeybindingManager::inputEdit,
  //         juce::ModifierKeys::noModifiers); result.addDefaultKeypress('1',
  //         juce::ModifierKeys::noModifiers); break;

  //     case KeybindingManager::trackEdit:
  //         result.setInfo("Track Edit", "Toggle track edit mode", "Global",
  //         0); result.addDefaultKeypress(KeybindingManager::trackEdit,
  //         juce::ModifierKeys::noModifiers); result.addDefaultKeypress('ß',
  //         juce::ModifierKeys::noModifiers); break;

  //     case KeybindingManager::menuButton:
  //         result.setInfo("Menu", "Open menu", "Global", 0);
  //         result.addDefaultKeypress(KeybindingManager::menuButton,
  //         juce::ModifierKeys::noModifiers); result.addDefaultKeypress('p',
  //         juce::ModifierKeys::noModifiers); break;

  //     default:
  //         break;
  // }
}

bool MainComponent::perform(
    const juce::ApplicationCommandTarget::InvocationInfo& /*info*/) {
  // DBG("Perform MainComponent");
  // Commands are now handled via InputController / KeybindingManager
  // or through delegation to child components
  return false;
}

// KeyPressed overrite
bool MainComponent::keyPressed(const juce::KeyPress& key) {
  DBG("MainComponent: keyPressed: " + key.getTextDescription());

  // Delegate to InputController
  if (inputController != nullptr && inputController->keyPressed(key, this))
    return true;

  return false;
}

// bool MainComponent::keyReleased(const juce::KeyPress& key)
// {
//     DBG("MainComponent: keyReleased: " + key.getTextDescription());

//     // If it's a known command, pass it to command system
//     auto cmdID = keybindingManager->getCommandForKeyPress(key);
//     if (cmdID != 0)
//     {
//         // For global commands, handle directly in MainComponent
//         if (cmdID == KeybindingManager::inputEdit ||
//             cmdID == KeybindingManager::trackEdit ||
//             cmdID == KeybindingManager::menuButton)
//         {
//             shortHoldDetector.handleKeyUp(key);
//         }
//         else
//         {
//             // For track-specific commands, invoke the command with
//             isKeyDown=false
//             keybindingManager->getCommandManager().invoke(cmdID, false);
//         }
//         return true;
//     }

//     return false;
// }

bool MainComponent::keyStateChanged(bool isKeyDown) {
  if (inputController != nullptr)
    return inputController->keyStateChanged(isKeyDown, this);

  return false;
}

void MainComponent::focusLost(FocusChangeType /*cause*/) {
  // Clear any active keys when window loses focus (now handled by
  // InputController if needed, or we just rely on state reset)
  // shortHoldDetector.clearActiveKeys(); // Removed
}

// Methods to handle key actions - Moved to InputController
// (Implementations removed)

// Helper method to adjust menu effect parameter values for keyboard control -
// Moved to InputController

// Helper method to update knob position when a main parameter changes
void MainComponent::updateMainParameterKnob(const juce::String& effectName,
                                            bool isInputFX,
                                            float normalizedValue) {
  // Check if the parameter we're adjusting is the main parameter for this
  // effect
  auto& menu = menuState;
  int mainParamIndex = menu.getMainParameterIndex(effectName, isInputFX);
  int currentParamIndex = -1;

  // If we're in parameter value edit mode, get the current param index
  if (menu.currentMode == MenuStateManager::MenuMode::InputFxParamValue ||
      menu.currentMode == MenuStateManager::MenuMode::TrackFxParamValue) {
    currentParamIndex = menu.currentParamIndex;
  } else if (menu.currentMode == MenuStateManager::MenuMode::InputFxEdit ||
             menu.currentMode == MenuStateManager::MenuMode::TrackFxEdit) {
    currentParamIndex = menu.currentParamIndex;
  }

  // If we're adjusting the main parameter, update the appropriate FX knob
  if (mainParamIndex >= 0 &&
      (mainParamIndex == currentParamIndex ||
       menu.currentMode == MenuStateManager::MenuMode::InputFxList ||
       menu.currentMode == MenuStateManager::MenuMode::TrackFxList)) {
    // Get parameter info for proper handling of enums
    auto effectInfo = menu.getEffectInfo(effectName);
    if (static_cast<size_t>(mainParamIndex) < effectInfo.parameters.size()) {
      auto paramInfo =
          effectInfo.parameters[static_cast<size_t>(mainParamIndex)];

      // Only update track FX knob (input FX knob is in HeaderComponent)
      if (!isInputFX) {
        juce::Slider& knobToUpdate = trackFxKnob;

        // For enum parameters, we need to convert between index and
        // normalized value
        if (paramInfo.type == MenuStateManager::ParamType::Enum) {
          int numOptions = paramInfo.enumValues.size();
          if (numOptions > 1) {
            // For enums with multiple values, we need to scale the index to
            // 0-1 range The normalized value for enums is actually the direct
            // index
            int enumIndex = static_cast<int>(normalizedValue);
            // Make sure index is valid
            enumIndex = juce::jlimit(0, numOptions - 1, enumIndex);
            // Scale to 0-1 range for the knob
            float scaledValue =
                static_cast<float>(enumIndex) / (numOptions - 1);

            juce::Logger::writeToLog(
                juce::String("Updating track") +
                juce::String(" FX knob for enum parameter: index=") +
                juce::String(enumIndex) + juce::String(" scaledValue=") +
                juce::String(scaledValue));

            knobToUpdate.setValue(scaledValue, juce::dontSendNotification);
          } else {
            // For enums with single value, just use 0
            knobToUpdate.setValue(0.0f, juce::dontSendNotification);
          }
        }
        // For boolean parameters, simply use 0 or 1
        else if (paramInfo.type == MenuStateManager::ParamType::Boolean) {
          // Boolean values are stored as 0.0 or 1.0
          knobToUpdate.setValue(normalizedValue >= 0.5f ? 1.0f : 0.0f,
                                juce::dontSendNotification);
        }
        // For numeric parameters (Float, Int), use value directly
        else {
          // Direct mapping for float/int parameters
          knobToUpdate.setValue(normalizedValue, juce::dontSendNotification);
        }
      }
    }
  }
}

// Add these handler implementations for volume controls
// Volume handlers moved to InputController

// Implement the handleTapTempo method
// Implement the roundToStandardBPM method
void MainComponent::handleTrackFxButtonClick(juce::Button* button,
                                             int effectIndex) {
  // Dont do anything if already in trackfx menu and on the same effect
  if (menuState.currentMode == MenuStateManager::MenuMode::TrackFxList ||
      menuState.currentMode == MenuStateManager::MenuMode::TrackFxEdit ||
      menuState.currentMode == MenuStateManager::MenuMode::TrackFxParamValue) {
    if (menuState.currentEffectIndex == effectIndex) return;
  }

  juce::String effectName;

  // Get the actual button index (0-3) based on which button was clicked
  int buttonIndex = -1;
  if (button == &trackFxButtonA)
    buttonIndex = 0;
  else if (button == &trackFxButtonB)
    buttonIndex = 1;
  else if (button == &trackFxButtonC)
    buttonIndex = 2;
  else if (button == &trackFxButtonD)
    buttonIndex = 3;

  if (buttonIndex >= 0) {
    // Get the configured effect index for this button's click action
    effectIndex = settingsManager.getTrackFxButtonBinding(buttonIndex, false);

    // Get a list of all track effects (native + input effects)
    auto trackEffects = menuState.getCombinedTrackEffects();

    // Ensure the index is valid
    if (effectIndex >= 0 && effectIndex < trackEffects.size()) {
      effectName = trackEffects[effectIndex];
    }
  }

  // Show the track FX bank menu
  menuState.currentMode = MenuStateManager::MenuMode::TrackFxList;

  // Set to the specific effect index for this button
  menuState.currentEffectIndex = effectIndex;

  // Immediately enter edit mode for the effect
  menuState.enterEffectEdit();

  // Set up callback in MenuStateManager to notify when scrolling effects
  menuState.scrollEffectCallback = [this]() {
    // Get the new current effect name after scrolling
    juce::String currentEffect = menuState.getCurrentEffectName();

    // Always activate selection mode for the newly selected effect
    if (!currentEffect.isEmpty()) {
      trackEffectSelectionMode[currentEffect] = true;
    }

    // Make sure we update compatibility and buttons for the newly selected
    // effect
    updateEffectControls();
    updateTrackCompatibilityForCurrentEffect();
  };

  // Immediately activate selection mode for the current effect
  juce::String currentEffect = menuState.getCurrentEffectName();
  if (!currentEffect.isEmpty()) {
    trackEffectSelectionMode[currentEffect] = true;
  }

  // Update UI for initial effect
  updateEffectControls();

  displayBox.setText(getDisplayText());

  // Visual feedback - set to red and maintain it
  button->setColour(juce::TextButton::buttonColourId, juce::Colours::red);

  // Update all buttons to reflect current state
  juce::Timer::callAfterDelay(10, [this]() {
    updateButtonAppearanceFromState();
    repaint();
  });

  // Update all track components for effect compatibility
  updateTrackCompatibilityForCurrentEffect();

  statusChanged = true;
}

void MainComponent::handleTrackFxButtonHold(juce::Button* button,
                                            int effectIndex) {
  // Dont do anything if already in trackfx menu and on the same effect
  if (menuState.currentMode == MenuStateManager::MenuMode::TrackFxList ||
      menuState.currentMode == MenuStateManager::MenuMode::TrackFxEdit ||
      menuState.currentMode == MenuStateManager::MenuMode::TrackFxParamValue) {
    if (menuState.currentEffectIndex == effectIndex) return;
  }

  juce::String effectName;

  // Get the actual button index (0-3) based on which button was clicked
  int buttonIndex = -1;
  if (button == &trackFxButtonA)
    buttonIndex = 0;
  else if (button == &trackFxButtonB)
    buttonIndex = 1;
  else if (button == &trackFxButtonC)
    buttonIndex = 2;
  else if (button == &trackFxButtonD)
    buttonIndex = 3;

  if (buttonIndex >= 0) {
    // Get the configured effect index for this button's hold action
    effectIndex = settingsManager.getTrackFxButtonBinding(buttonIndex, true);

    // Get a list of all track effects (native + input effects)
    auto trackEffects = menuState.getCombinedTrackEffects();

    // Ensure the index is valid
    if (effectIndex >= 0 && effectIndex < trackEffects.size()) {
      effectName = trackEffects[effectIndex];
    }
  }

  // Show the track FX bank menu
  menuState.currentMode = MenuStateManager::MenuMode::TrackFxList;

  // Set to the specific effect index for this button's hold action
  menuState.currentEffectIndex = effectIndex;

  // Immediately enter edit mode for the effect
  menuState.enterEffectEdit();

  // Set up callback in MenuStateManager to notify when scrolling effects
  menuState.scrollEffectCallback = [this]() {
    // Get the new current effect name after scrolling
    juce::String currentEffect = menuState.getCurrentEffectName();

    // Always activate selection mode for the newly selected effect
    if (!currentEffect.isEmpty()) {
      trackEffectSelectionMode[currentEffect] = true;
    }

    // Make sure we update compatibility and buttons for the newly selected
    // effect
    updateEffectControls();
    updateTrackCompatibilityForCurrentEffect();
  };

  // Immediately activate selection mode for the current effect
  juce::String currentEffect = menuState.getCurrentEffectName();
  if (!currentEffect.isEmpty()) {
    trackEffectSelectionMode[currentEffect] = true;
  }

  // Update UI for initial effect
  updateEffectControls();

  displayBox.setText(getDisplayText());

  // Visual feedback - set to purple and maintain it
  button->setColour(juce::TextButton::buttonColourId, juce::Colours::purple);

  // Update all buttons to reflect current state
  juce::Timer::callAfterDelay(10, [this]() {
    updateButtonAppearanceFromState();
    repaint();
  });

  // Update all track components for effect compatibility
  updateTrackCompatibilityForCurrentEffect();

  statusChanged = true;
}

juce::String MainComponent::getTrackEffectNameForIndex(int index) const {
  auto combinedEffects = menuState.getCombinedTrackEffects();
  if (index >= 0 && index < combinedEffects.size()) {
    return combinedEffects[index];
  }
  return {};
}

bool MainComponent::isEffectActive(const juce::String& effectName,
                                   bool isInputEffect) const {
  if (effectName.isEmpty()) return false;

  if (isInputEffect) {
    return audioEngine.isNamedEffectEnabled(effectName);
  } else {
    // Check if active on any track
    for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
      if (audioEngine.isNamedEffectEnabled(effectName, i)) {
        return true;
      }
    }
    return false;
  }
}

void MainComponent::updateButtonAppearanceFromState() {
  // Define base colors for different states
  juce::Colour baseButtonColor = juce::Colour(16, 16, 23);
  juce::Colour redActiveColor = juce::Colours::red.darker(0.7f);
  juce::Colour purpleActiveColor = juce::Colours::purple.darker(0.7f);

  // Check if we're in any effects menu
  bool isInEffectsMenu =
      (menuState.currentMode == MenuStateManager::MenuMode::InputFxList ||
       menuState.currentMode == MenuStateManager::MenuMode::InputFxEdit ||
       menuState.currentMode == MenuStateManager::MenuMode::InputFxParamValue ||
       menuState.currentMode == MenuStateManager::MenuMode::TrackFxList ||
       menuState.currentMode == MenuStateManager::MenuMode::TrackFxEdit ||
       menuState.currentMode == MenuStateManager::MenuMode::TrackFxParamValue);

  // Check if we're in input FX mode
  bool isInInputFXMode =
      (menuState.currentMode == MenuStateManager::MenuMode::InputFxList ||
       menuState.currentMode == MenuStateManager::MenuMode::InputFxEdit ||
       menuState.currentMode == MenuStateManager::MenuMode::InputFxParamValue);

  // Check if we're in track FX mode
  bool isInTrackFXMode =
      (menuState.currentMode == MenuStateManager::MenuMode::TrackFxList ||
       menuState.currentMode == MenuStateManager::MenuMode::TrackFxEdit ||
       menuState.currentMode == MenuStateManager::MenuMode::TrackFxParamValue);

  auto getInputEffectNameForIndexLocal = [this](int index) {
    // Convert button indices (0-3) to actual effect indices by using the
    // settings manager
    if (index >= 0 && index < 4) {
      // For click, get the configured effect index
      index = settingsManager.getInputFxButtonBinding(index, false);
    } else if (index >= 4 && index < 8) {
      // For hold, get the configured effect index
      index = settingsManager.getInputFxButtonBinding(index - 4, true);
    }

    // Now use the real effect index
    if (index >= 0 && index < menuState.inputEffects.size()) {
      return menuState.inputEffects[index];
    }
    return juce::String("No Effect");
  };
  auto getTrackEffectNameForIndexLocal = [this](int index) {
    // Convert button indices (0-3) to actual effect indices by using the
    // settings manager
    if (index >= 0 && index < 4) {
      // For click, get the configured effect index
      index = settingsManager.getTrackFxButtonBinding(index, false);
    } else if (index >= 4 && index < 8) {
      // For hold, get the configured effect index
      index = settingsManager.getTrackFxButtonBinding(index - 4, true);
    }

    // Now use the real effect index
    auto trackEffects = menuState.getCombinedTrackEffects();
    if (index >= 0 && index < trackEffects.size()) {
      return trackEffects[index];
    }
    return juce::String("No Effect");
  };
  // Helper lambda to set button color based on effect state, including
  // diagonal split for dual active effects
  auto setButtonColor = [&](juce::Button& button, int clickIndex, int holdIndex,
                            bool isInputEffect) {
    // Default to base color
    juce::Colour buttonColor = baseButtonColor;

    // Get effect names for click and hold actions
    juce::String clickEffectName =
        isInputEffect ? getInputEffectNameForIndexLocal(clickIndex)
                      : getTrackEffectNameForIndexLocal(clickIndex);

    juce::String holdEffectName =
        isInputEffect ? getInputEffectNameForIndexLocal(holdIndex)
                      : getTrackEffectNameForIndexLocal(holdIndex);

    // Current effect in the menu
    juce::String currentEffect = menuState.getCurrentEffectName();

    // Check if this button represents the currently selected effect in the
    // menu
    bool isCurrentlySelected = false;

    if (isInEffectsMenu) {
      if (isInputEffect && isInInputFXMode) {
        isCurrentlySelected = (currentEffect == clickEffectName ||
                               currentEffect == holdEffectName);
      } else if (!isInputEffect && isInTrackFXMode) {
        isCurrentlySelected = (currentEffect == clickEffectName ||
                               currentEffect == holdEffectName);
      }
    }

    // If button is being held, show purple regardless of other states
    bool isBeingHeld = false;
    if (isInputEffect) {
      // Input FX buttons are now in HeaderComponent
      isBeingHeld = false;
    } else {
      if (&button == &trackFxButtonA)
        isBeingHeld = isTrackFxButtonABeingHeld;
      else if (&button == &trackFxButtonB)
        isBeingHeld = isTrackFxButtonBBeingHeld;
      else if (&button == &trackFxButtonC)
        isBeingHeld = isTrackFxButtonCBeingHeld;
      else if (&button == &trackFxButtonD)
        isBeingHeld = isTrackFxButtonDBeingHeld;
    }

    if (isBeingHeld) {
      buttonColor = juce::Colours::purple;
      button.setColour(juce::TextButton::buttonColourId, buttonColor);

      // Reset any custom lookAndFeel when being held
      if (splitLookAndFeels.find(&button) != splitLookAndFeels.end()) {
        button.setLookAndFeel(nullptr);
        splitLookAndFeels.erase(&button);
      }
      return;
    }

    // For clicked effects that are active in current menu, show red
    if (isCurrentlySelected) {
      if (currentEffect == clickEffectName) {
        buttonColor = juce::Colours::red;
        button.setColour(juce::TextButton::buttonColourId, buttonColor);

        // Reset any custom lookAndFeel when selected
        if (splitLookAndFeels.find(&button) != splitLookAndFeels.end()) {
          button.setLookAndFeel(nullptr);
          splitLookAndFeels.erase(&button);
        }
        return;
      } else if (currentEffect == holdEffectName) {
        buttonColor = juce::Colours::purple;
        button.setColour(juce::TextButton::buttonColourId, buttonColor);

        // Reset any custom lookAndFeel when selected
        if (splitLookAndFeels.find(&button) != splitLookAndFeels.end()) {
          button.setLookAndFeel(nullptr);
          splitLookAndFeels.erase(&button);
        }
        return;
      }
    }

    // Get active status for both effects
    bool clickEffectActive = isEffectActive(clickEffectName, isInputEffect);
    bool holdEffectActive = isEffectActive(holdEffectName, isInputEffect);

    // Special case: Both click and hold effects are active when not in menu
    // mode CRITICAL FIX: FIRST check if BOTH effects are active
    if (clickEffectActive && holdEffectActive) {
      // Create a diagonal split background with both colors
      if (splitLookAndFeels.find(&button) == splitLookAndFeels.end()) {
        splitLookAndFeels[&button] =
            std::make_unique<DiagonalSplitButtonLookAndFeel>(redActiveColor,
                                                             purpleActiveColor);
      }

      button.setLookAndFeel(splitLookAndFeels[&button].get());
      return;
    }
    // Only click effect is active (NOT both)
    else if (clickEffectActive) {
      // Reset any custom lookAndFeel if we're only showing click effect
      if (splitLookAndFeels.find(&button) != splitLookAndFeels.end()) {
        button.setLookAndFeel(nullptr);
        splitLookAndFeels.erase(&button);
      }
      buttonColor = redActiveColor;
    }
    // Only hold effect is active (NOT both)
    else if (holdEffectActive) {
      // Reset any custom lookAndFeel if we're only showing hold effect
      if (splitLookAndFeels.find(&button) != splitLookAndFeels.end()) {
        button.setLookAndFeel(nullptr);
        splitLookAndFeels.erase(&button);
      }
      buttonColor = purpleActiveColor;
    }
    // Neither effect is active
    else {
      // Reset any custom lookAndFeel if we're not using any effect
      if (splitLookAndFeels.find(&button) != splitLookAndFeels.end()) {
        button.setLookAndFeel(nullptr);
        splitLookAndFeels.erase(&button);
      }
      buttonColor = baseButtonColor;
    }

    button.setColour(juce::TextButton::buttonColourId, buttonColor);
  };

  // Apply colors to Track FX buttons only (Input FX buttons now in
  // HeaderComponent)
  setButtonColor(trackFxButtonA, trackFxButtonAIndex, trackFxButtonAHoldIndex,
                 false);
  setButtonColor(trackFxButtonB, trackFxButtonBIndex, trackFxButtonBHoldIndex,
                 false);
  setButtonColor(trackFxButtonC, trackFxButtonCIndex, trackFxButtonCHoldIndex,
                 false);
  setButtonColor(trackFxButtonD, trackFxButtonDIndex, trackFxButtonDHoldIndex,
                 false);
}

// Settings menu button click handler
// Settings handlers moved to InputController

void MainComponent::syncAudioEngineSettingsToMenu() {
  // Sync metronome settings
  menuState.setSettingValue("metronome_active",
                            audioEngine.isMetronomeActive() ? 1.0f : 0.0f);
  menuState.setSettingValue("metronome_volume",
                            audioEngine.getMetronomeVolume());

  // Update button UI
  // Update button UI
  if (headerComponent != nullptr) {
    headerComponent->setMetronomeActive(audioEngine.isMetronomeActive());
  }

  // Sync BPM/Tempo
  int bpm = audioEngine.getBPM();
  // Assuming BPM range is 60-300 in menu.json
  float normalizedBPM = (float)(bpm - 60) / (300.0f - 60.0f);
  menuState.setSettingValue("tempo", normalizedBPM);

  // Sync volume settings
  menuState.setSettingValue("input_gain", audioEngine.getInputGain());
  menuState.setSettingValue("main_volume", audioEngine.getMainVolume());
  menuState.setSettingValue("input_route", audioEngine.getInputRouteVolume());

  // Master + All specific track settings (overwrite all tracks with defaults)
  menuState.setTrackSettingValue(-1, "track_volume",
                                 settingsManager.getDefaultTrackVolume());
  menuState.setTrackSettingValue(-1, "track_pan",
                                 settingsManager.getDefaultTrackPan());
  float normalizedBeats =
      static_cast<float>(settingsManager.getDefaultTrackLoopLengthInBeats()) /
      32.0f;
  menuState.setTrackSettingValue(-1, "track_beats", normalizedBeats);

  juce::Logger::writeToLog(
      "Synchronized AudioEngine settings to MenuStateManager" +
      juce::String(settingsManager.getDefaultTrackLoopLengthInBeats()));
}

void MainComponent::handleSettingValueChanged(const juce::String& settingID,
                                              float normalizedValue) {
  auto& menu = menuState;
  juce::Logger::writeToLog("Updating AudioEngine setting: " + settingID +
                           " = " + juce::String(normalizedValue));

  // Get info for the current setting (works for both general and track
  // settings)
  auto settingInfo = menu.getCurrentSettingInfo();
  float actualValue =
      menu.normalizedToActualValue(normalizedValue, settingInfo);
  int trackIndex =
      menu.getCurrentEditingTrackForSettings();  // -1 for master, 0-4 for
                                                 // specific

  // General Settings
  if (settingID == "metronome_active") {
    bool active = normalizedValue >= 0.5f;
    audioEngine.setMetronomeActive(active);
  } else if (settingID == "metronome_volume") {
    audioEngine.setMetronomeVolume(normalizedValue);
  } else if (settingID == "tempo") {
    juce::Logger::writeToLog("Setting BPM to: " +
                             juce::String(normalizedValue));

    // Calculate BPM from normalized value (assuming 60-300 range)
    int bpm = 60 + static_cast<int>(normalizedValue * 240.0f);
    if (headerComponent != nullptr) {
      headerComponent->setBPM(bpm);
    } else {
      audioEngine.setBPM(bpm);
    }
    // bpmLabel.setText(juce::String(normalizedValue),
    // juce::dontSendNotification);
  } else if (settingID == "input_gain") {
    audioEngine.setInputGain(normalizedValue);
    // inputVolumeKnob now in HeaderComponent
  } else if (settingID == "main_volume") {
    audioEngine.setMainVolume(normalizedValue);
    // outputLevelKnob now in HeaderComponent
  } else if (settingID == "input_route") {
    audioEngine.setInputRouteVolume(normalizedValue);
    inputRouteKnob.setValue(normalizedValue, juce::dontSendNotification);
  }

  // Track Settings
  else if (settingID == "track_volume") {
    if (trackIndex >= 0 && trackIndex < NUM_LOOP_TRACKS) {
      audioEngine.setTrackVolume(trackIndex, normalizedValue);
      loopTracks[static_cast<size_t>(trackIndex)]->setVolumeSliderValue(
          normalizedValue, false);
    } else
      for (int i = 0; i < NUM_LOOP_TRACKS; ++i)
        if (!menu.settingActuallyDiffersFromMaster(i, "track_volume")) {
          audioEngine.setTrackVolume(i, normalizedValue);
          loopTracks[static_cast<size_t>(i)]->setVolumeSliderValue(
              normalizedValue, false);
        }
  } else if (settingID == "track_mute") {
    bool mute = normalizedValue >= 0.5f;
    if (trackIndex >= 0 && trackIndex < NUM_LOOP_TRACKS)
      audioEngine.setTrackMute(trackIndex, mute);
    else
      for (int i = 0; i < NUM_LOOP_TRACKS; ++i)
        if (!menu.settingActuallyDiffersFromMaster(i, "track_mute"))
          audioEngine.setTrackMute(i, mute);
  } else if (settingID == "track_pan") {
    if (trackIndex >= 0 && trackIndex < NUM_LOOP_TRACKS) {
      audioEngine.setTrackPan(trackIndex, normalizedValue);
      loopTracks[static_cast<size_t>(trackIndex)]->setHasCustomSettings(
          menu.settingActuallyDiffersFromMaster(trackIndex, "track_pan"));
    } else
      for (int i = 0; i < NUM_LOOP_TRACKS; ++i)
        if (!menu.settingActuallyDiffersFromMaster(i, "track_pan")) {
          audioEngine.setTrackPan(i, normalizedValue);
          loopTracks[static_cast<size_t>(i)]->setHasCustomSettings(
              menu.settingActuallyDiffersFromMaster(i, "track_pan"));
        }
  } else if (settingID == "track_playback_speed") {
    int speed = static_cast<int>(normalizedValue);
    if (trackIndex >= 0 && trackIndex < NUM_LOOP_TRACKS) {
      audioEngine.setTrackPlaybackStretch(trackIndex, speed);
      loopTracks[static_cast<size_t>(trackIndex)]->setHasCustomSettings(
          menu.settingActuallyDiffersFromMaster(trackIndex,
                                                "track_playback_speed"));
    } else
      for (int i = 0; i < NUM_LOOP_TRACKS; ++i)
        if (!menu.settingActuallyDiffersFromMaster(i, "track_playback_speed")) {
          audioEngine.setTrackPlaybackStretch(i, speed);
          loopTracks[static_cast<size_t>(i)]->setHasCustomSettings(
              menu.settingActuallyDiffersFromMaster(i, "track_playback_speed"));
        }
  } else if (settingID == "track_reverse") {
    bool isForward = normalizedValue <= 0.5f;
    if (trackIndex >= 0 && trackIndex < NUM_LOOP_TRACKS) {
      audioEngine.setTrackPlaybackDirection(trackIndex, isForward);
      loopTracks[static_cast<size_t>(trackIndex)]->setHasCustomSettings(
          menu.settingActuallyDiffersFromMaster(trackIndex, "track_reverse"));
    } else {
      for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
        DBG("track " + juce::String(i) +
            " reverse: " + (isForward ? "forward" : "reverse"));
        if (!menu.settingActuallyDiffersFromMaster(i, "track_reverse")) {
          audioEngine.setTrackPlaybackDirection(i, isForward);
          loopTracks[static_cast<size_t>(i)]->setHasCustomSettings(
              menu.settingActuallyDiffersFromMaster(i, "track_reverse"));
        }
      }
    }
  } else if (settingID == "track_beats") {
    int beats = static_cast<int>(actualValue);
    if (trackIndex >= 0 && trackIndex < NUM_LOOP_TRACKS) {
      // Only update if empty
      if (audioEngine.hasContent(trackIndex) == false) {
        audioEngine.setTrackLoopLength(trackIndex, beats);
        loopTracks[static_cast<size_t>(trackIndex)]->setBeatsLength(beats);
      }
    } else {
      for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
        DBG("track " + juce::String(i) + " beats len: " + juce::String(beats));
        if (!menu.settingActuallyDiffersFromMaster(i, "track_beats")) {
          // Only update if track is empty and not overridden
          if (loopTracks[static_cast<size_t>(i)] &&
              audioEngine.hasContent(i) == false) {
            audioEngine.setTrackLoopLength(i, beats);
            loopTracks[static_cast<size_t>(i)]->setBeatsLength(beats);
          }
        }
      }
    }
  }

  // Add any other settings here...

  displayBox.setText(getDisplayText());
}

// Add the hold handler for exitButton
void MainComponent::handleExitButtonHold() {
  // Set menu mode to None to exit all menus
  menuState.currentMode = MenuStateManager::MenuMode::None;
  displayBox.setText(getDisplayText());
  updateEffectControls();
}

// Oscillator Windows
void MainComponent::updateOscillatorAudio() {
  // Only process if oscillator window exists and is visible
  if (oscillatorWindow != nullptr && oscillatorWindow->isVisible()) {
    auto* oscillator = oscillatorWindow->getOscillatorComponent();

    if (oscillator != nullptr) {
      // Enable oscillator in audio engine if the oscillator is playing
      bool isPlaying = oscillator->isPlaying();
      audioEngine.enableOscillator(isPlaying);

      if (isPlaying) {
        // Always get the latest buffer even if the flag isn't set
        // This ensures we have continuous audio flow
        const auto& buffer = oscillator->getCurrentBuffer();

        // Calculate and log the peak level for debugging
        float peakLevel = 0.0f;
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch) {
          for (int i = 0; i < buffer.getNumSamples(); ++i) {
            peakLevel =
                juce::jmax(peakLevel, std::abs(buffer.getSample(ch, i)));
          }
        }

        // Only log when there's actual signal
        if (peakLevel > 0.001f) {
          juce::Logger::writeToLog(
              "Sending oscillator buffer to engine: level=" +
              juce::String(peakLevel) +
              ", samples=" + juce::String(buffer.getNumSamples()));
        }

        audioEngine.setOscillatorBuffer(buffer);
        oscillator->clearNewBufferFlag();
      }
    }
  } else {
    // Make sure oscillator is disabled in audio engine if window is closed
    audioEngine.enableOscillator(false);
  }
}

void MainComponent::createOscillatorWindow() {
  if (oscillatorWindow == nullptr) {
    oscillatorWindow = std::make_unique<OscillatorWindow>("Debug Oscillator");

    // Set up with correct sample rate
    double sampleRate = audioEngine.getCurrentSampleRate();
    int bufferSize = 512;  // Use a reasonable default buffer size

    oscillatorWindow->getOscillatorComponent()->prepareToPlay(bufferSize,
                                                              sampleRate);

    // Make sure it starts disabled in the audio engine
    audioEngine.enableOscillator(false);

    juce::Logger::writeToLog("Created oscillator window with sample rate: " +
                             juce::String(sampleRate) + "Hz");
  } else if (!oscillatorWindow->isVisible()) {
    // If window exists but is hidden, show it
    oscillatorWindow->setVisible(true);

    // Ensure the oscillator is properly prepared
    double sampleRate = audioEngine.getCurrentSampleRate();
    int bufferSize = 512;
    oscillatorWindow->getOscillatorComponent()->prepareToPlay(bufferSize,
                                                              sampleRate);
  }

  // Bring to front
  oscillatorWindow->toFront(true);
}

// Add a helper to check if we're in track settings menu
bool MainComponent::isTrackSettingsMenuActive() const {
  return menuState.currentMode == MenuStateManager::MenuMode::TrackSettings ||
         menuState.currentMode ==
             MenuStateManager::MenuMode::TrackSettingsValue;
}

// When clicking an edit button in track settings menu, select that track for
// editing
void MainComponent::handleTrackEditButtonClick(int trackIndex) {
  if (isTrackSettingsMenuActive()) {
    // Select this track for per-track settings
    menuState.setCurrentEditingTrackForSettings(trackIndex);
    updateEffectControls();
    displayBox.setText(getDisplayText());
  } else {
    // If not in track settings menu, open it and select this track
    menuState.currentMode = MenuStateManager::MenuMode::TrackSettings;
    menuState.setCurrentEditingTrackForSettings(trackIndex);
    updateEffectControls();
    displayBox.setText(getDisplayText());
  }
}

// ============================================================================
// HeaderComponent::Listener implementations
// ============================================================================

void MainComponent::headerButtonClicked(juce::Button* button) {
  // Forward to existing buttonClicked handler
  buttonClicked(button);
}

void MainComponent::headerSliderValueChanged(juce::Slider* slider) {
  // Forward to existing sliderValueChanged handler
  sliderValueChanged(slider);
}

void MainComponent::headerMouseDown(juce::Component* source, const juce::MouseEvent& event) {
  // Convert event to have source as eventComponent
  juce::MouseEvent localEvent = event.getEventRelativeTo(source);
  
  // Handle the mouse down for header components
  if (source == &inputEditButton) {
    inputEditButtonMouseDownTime = juce::Time::currentTimeMillis();
    headerComponent->setIsInputEditButtonBeingHeld(true);
    startTimer(100);  // Start checking for hold
    repaint();
  } else if (source == &trackEditButton) {
    trackEditButtonMouseDownTime = juce::Time::currentTimeMillis();
    headerComponent->setIsTrackEditButtonBeingHeld(true);
    startTimer(100);  // Start checking for hold
    repaint();
  } else if (source == &inputFxButtonA) {
    headerComponent->setInputFxButtonAMouseDownTime(juce::Time::currentTimeMillis());
    headerComponent->setIsInputFxButtonABeingHeld(true);
    repaint();
  } else if (source == &inputFxButtonB) {
    headerComponent->setInputFxButtonBMouseDownTime(juce::Time::currentTimeMillis());
    headerComponent->setIsInputFxButtonBBeingHeld(true);
    repaint();
  } else if (source == &inputFxButtonC) {
    headerComponent->setInputFxButtonCMouseDownTime(juce::Time::currentTimeMillis());
    headerComponent->setIsInputFxButtonCBeingHeld(true);
    repaint();
  } else if (source == &inputFxButtonD) {
    headerComponent->setInputFxButtonDMouseDownTime(juce::Time::currentTimeMillis());
    headerComponent->setIsInputFxButtonDBeingHeld(true);
    repaint();
  } else if (source == &tapTempoButton) {
    headerComponent->setTapTempoButtonMouseDownTime(juce::Time::currentTimeMillis());
    headerComponent->setIsTapTempoButtonBeingHeld(true);
    repaint();
  } else if (source == &metronomeStartStopButton) {
    headerComponent->setMetronomeButtonMouseDownTime(juce::Time::currentTimeMillis());
    headerComponent->setIsMetronomeButtonBeingHeld(true);
    repaint();
  }
}

void MainComponent::headerMouseUp(juce::Component* source, const juce::MouseEvent& event) {
  float holdMs = (float)(getHoldTime() * 1000.0f);
  
  // Handle the mouse up for header components
  if (source == &inputEditButton) {
    auto duration = juce::Time::currentTimeMillis() - inputEditButtonMouseDownTime;
    headerComponent->setIsInputEditButtonBeingHeld(false);
    if (duration >= holdMs) {
      handleInputEditButtonHold();
    }
    stopTimer();
    repaint();
  } else if (source == &trackEditButton) {
    auto duration = juce::Time::currentTimeMillis() - trackEditButtonMouseDownTime;
    headerComponent->setIsTrackEditButtonBeingHeld(false);
    if (duration >= holdMs) {
      handleTrackEditButtonHold();
    }
    stopTimer();
    repaint();
  } else if (source == &inputFxButtonA) {
    auto duration = juce::Time::currentTimeMillis() - headerComponent->getInputFxButtonAMouseDownTime();
    headerComponent->setIsInputFxButtonABeingHeld(false);
    if (duration >= holdMs) {
      handleInputFxButtonHold(&inputFxButtonA, settingsManager.getInputFxButtonBinding(0, true));
    }
    repaint();
  } else if (source == &inputFxButtonB) {
    auto duration = juce::Time::currentTimeMillis() - headerComponent->getInputFxButtonBMouseDownTime();
    headerComponent->setIsInputFxButtonBBeingHeld(false);
    if (duration >= holdMs) {
      handleInputFxButtonHold(&inputFxButtonB, settingsManager.getInputFxButtonBinding(1, true));
    }
    repaint();
  } else if (source == &inputFxButtonC) {
    auto duration = juce::Time::currentTimeMillis() - headerComponent->getInputFxButtonCMouseDownTime();
    headerComponent->setIsInputFxButtonCBeingHeld(false);
    if (duration >= holdMs) {
      handleInputFxButtonHold(&inputFxButtonC, settingsManager.getInputFxButtonBinding(2, true));
    }
    repaint();
  } else if (source == &inputFxButtonD) {
    auto duration = juce::Time::currentTimeMillis() - headerComponent->getInputFxButtonDMouseDownTime();
    headerComponent->setIsInputFxButtonDBeingHeld(false);
    if (duration >= holdMs) {
      handleInputFxButtonHold(&inputFxButtonD, settingsManager.getInputFxButtonBinding(3, true));
    }
    repaint();
  } else if (source == &tapTempoButton) {
    auto duration = juce::Time::currentTimeMillis() - headerComponent->getTapTempoButtonMouseDownTime();
    headerComponent->setIsTapTempoButtonBeingHeld(false);
    if (duration >= holdMs) {
      handleTapTempoButtonHold();
    }
    repaint();
  } else if (source == &metronomeStartStopButton) {
    auto duration = juce::Time::currentTimeMillis() - headerComponent->getMetronomeButtonMouseDownTime();
    headerComponent->setIsMetronomeButtonBeingHeld(false);
    if (duration >= holdMs) {
      handleMetronomeButtonHold();
    }
    repaint();
  }
}

void MainComponent::headerMouseExit(juce::Component* source, const juce::MouseEvent& event) {
  // Handle the mouse exit for header components - cancel any pending hold
  if (source == &inputEditButton) {
    headerComponent->setIsInputEditButtonBeingHeld(false);
    repaint();
  } else if (source == &trackEditButton) {
    headerComponent->setIsTrackEditButtonBeingHeld(false);
    repaint();
  } else if (source == &inputFxButtonA) {
    headerComponent->setIsInputFxButtonABeingHeld(false);
    repaint();
  } else if (source == &inputFxButtonB) {
    headerComponent->setIsInputFxButtonBBeingHeld(false);
    repaint();
  } else if (source == &inputFxButtonC) {
    headerComponent->setIsInputFxButtonCBeingHeld(false);
    repaint();
  } else if (source == &inputFxButtonD) {
    headerComponent->setIsInputFxButtonDBeingHeld(false);
    repaint();
  } else if (source == &tapTempoButton) {
    headerComponent->setIsTapTempoButtonBeingHeld(false);
    repaint();
  } else if (source == &metronomeStartStopButton) {
    headerComponent->setIsMetronomeButtonBeingHeld(false);
    repaint();
  }
}

//==============================================================================
// Input FX Button Hold/Click Handling

void MainComponent::handleInputFxButtonHold(juce::Button* button, int effectIndex) {
  juce::String effectName;

  // Ensure the index is valid
  if (effectIndex >= 0 && effectIndex < menuState.inputEffects.size()) {
    effectName = menuState.inputEffects[effectIndex];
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
}

void MainComponent::handleInputFxButtonClick(juce::Button* button, int effectIndex) {
  juce::String effectName;

  // Ensure the index is valid
  if (effectIndex >= 0 && effectIndex < menuState.inputEffects.size()) {
    effectName = menuState.inputEffects[effectIndex];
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

  // Visual feedback - set to red
  button->setColour(juce::TextButton::buttonColourId, juce::Colours::red);
}

//==============================================================================
// Tap Tempo and Metronome Button Hold Handling

void MainComponent::handleTapTempo() {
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
  if (tapTimes.size() >= static_cast<size_t>(minTapsRequired)) {
    // Calculate the average interval between taps
    double totalInterval = 0.0;
    int intervalCount = 0;

    for (size_t i = 1; i < tapTimes.size(); ++i) {
      totalInterval += static_cast<double>(tapTimes[i] - tapTimes[i - 1]);
      intervalCount++;
    }

    if (intervalCount > 0) {
      double averageIntervalMs = totalInterval / intervalCount;

      // Calculate BPM (beats per minute)
      int calculatedBPM =
          static_cast<int>(std::round(60000.0 / averageIntervalMs));

      // Round to standard BPM value
      int standardBPM = roundToStandardBPM(calculatedBPM);

      // Update the BPM in the audio engine
      juce::Logger::writeToLog(
          "Tap tempo: Raw BPM = " + juce::String(calculatedBPM) +
          ", Rounded to standard BPM = " + juce::String(standardBPM));

      audioEngine.setBPM(standardBPM);
      
      // Update menu state
      float normalizedBPM = static_cast<float>(standardBPM - 60) / (300.0f - 60.0f);
      menuState.setSettingValue("tempo", normalizedBPM);

      // Keep only the last 10 taps for efficiency
      if (tapTimes.size() > 20) {
        std::vector<juce::int64> recentTaps(tapTimes.end() - 10,
                                            tapTimes.end());
        tapTimes = recentTaps;
      }
    }
  }
}

int MainComponent::roundToStandardBPM(int calculatedBPM) {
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

void MainComponent::handleTapTempoButtonHold() {
  // Navigate to the basic settings category for tempo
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

void MainComponent::handleMetronomeButtonHold() {
  // Navigate to the basic settings category for metronome volume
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

  juce::Logger::writeToLog("Metronome Button HELD - Direct metronome volume edit access");
}