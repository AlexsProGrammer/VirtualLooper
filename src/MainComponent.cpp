#include "MainComponent.h"

#include "AudioSessionManager.h"
#include "UI/HeaderComponent.h"
#include "UI/MenuStateManager.h"

enum MenuIDs {
  SaveProject = 1001,
  LoadProject,
  ExportWAV,
  ExportMP3,
  Settings,
  About = 1050,
  DebugOscillator = 1100
};

MainComponent::MainComponent(bool openAudioDevice,
                             const juce::File& customSettingsDir)
    : settingsManager(customSettingsDir),
      audioEngine(&settingsManager),
      lookAndFeel(settingsManager),  // Pass settingsManager to LookAndFeel
      currentBPM(settingsManager.getDefaultBPM()),
      metronomeActive(settingsManager.getDefaultMetronomeEnabled()),
      metronomeVolume(settingsManager.getDefaultMetronomeVolume()) {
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

  // Request audio permissions and initialize audio system
  if (openAudioDevice) {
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
        // Delegate display update if header exists (though unlikely available
        // this early? Actually headerComponent is a member so it exists once
        // constructor runs)
        if (headerComponent) {
          headerComponent->updateDisplay(
              "ERROR: Audio recording permission denied.\nSome features will be "
              "unavailable.");
        }

        // Still set up audio output only (no input)
        setAudioChannels(0, 2);
      }
    });
  } else {
    juce::Logger::writeToLog(
        "MainComponent: Skipping audio device initialization (headless/test "
        "mode).");
  }

  // Continue with non-audio initialization
  createMenuBar();
  addAndMakeVisible(menuBar);

  // Initialize header component
  headerComponent = std::make_unique<HeaderComponent>(*this);
  addAndMakeVisible(headerComponent.get());

  // Enable tooltips across all child controls (Plan 10 Part C)
  tooltipWindow = std::make_unique<juce::TooltipWindow>(this, 500);

  // Initialize KeybindingManager FIRST before creating tracks
  juce::Logger::writeToLog("Initializing KeybindingManager");
  keybindingManager =
      std::make_unique<KeybindingManager>(*this, customSettingsDir);

  // Initialize MIDI (Plan 09)
  {
    const auto midiFile =
        settingsManager.getSettingsDirectory().getChildFile("MidiMappings.json");
    midiMapper.loadFromFile(midiFile);
    midiFeedback.setRules(midiMapper.getMappingTable().ledRules);
    midiInputManager = std::make_unique<VirtualLooper::MidiInputManager>(
        deviceManager, audioEngine, midiMapper);
    midiInputManager->updateClockOutBpm(audioEngine.getBPM());
    midiInputManager->onDeviceReconnected = [this]() {
      std::array<TrackState, 5> states{};
      for (int i = 0; i < NUM_LOOP_TRACKS; ++i)
        states[static_cast<size_t>(i)] =
            audioEngine.getPublishedTrackState(i).state.load(
                std::memory_order_relaxed);
      midiFeedback.resendAll(midiInputManager->getActiveOutput(), states);
    };
  }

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

  // Ensure menuKnobs are in front of headerComponent in z-order. The
  // headerComponent is added AFTER setupUIComponents (which adds the knobs),
  // so it ends up with a higher z-order and would otherwise intercept mouse
  // events in any overlapping region. Bringing the knobs to the front fixes
  // this without changing how any other component behaves.
  menuKnob1.toFront(false);
  menuKnob2.toFront(false);
  menuKnob3.toFront(false);
  menuKnob4.toFront(false);

  // Update UI to reflect the initial state
  resized();

  // Start the UI tick. We prefer a display-synchronised VBlank callback
  // (smooth, tear-free, one callback per frame) and rate-limit it to
  // ~20 Hz internally. A juce::Timer at 100 ms is kept purely as a
  // fallback in case no peer is attached yet (e.g. during construction
  // or if the component is briefly detached) — onUiTick() is idempotent
  // and internally debounced so double-fires are safe and cheap.
  vblankAttachment = juce::VBlankAttachment (this, [this] (double ts) {
    if (ts - lastTickSec >= uiTickIntervalSec) {
      lastTickSec = ts;
      onUiTick();
    }
  });
  startTimer (100); // fallback only; primary tick is VBlank at ~20 Hz

  // Initialize engine parameters
  audioEngine.setBPM(currentBPM);
  audioEngine.setMetronomeActive(metronomeActive);

  // Effect parameters are initialized from assets/effects.json defaults by
  // MenuStateManager::loadEffectsFromJSON() and ParameterBank::applyDefaults().

  // Make sure buttons use buttonClicked(...)
  allStartStopButton.addListener(this);
  tapTempoButton.addListener(this);
  metronomeStartStopButton.addListener(this);

  // Add mouse listeners for buttons
  allStartStopButton.addMouseListener(this, false);
  tapTempoButton.addMouseListener(this, false);
  metronomeStartStopButton.addMouseListener(this, false);

  // Add listeners for all knobs
  // Header components moved to HeaderComponent

  // Add listeners for Input FX buttons
  inputFxButtonA.addListener(this);
  inputFxButtonB.addListener(this);
  inputFxButtonC.addListener(this);
  inputFxButtonD.addListener(this);

  // Add listeners for Track FX buttons
  trackFxButtonA.addListener(this);
  trackFxButtonB.addListener(this);
  trackFxButtonC.addListener(this);
  trackFxButtonD.addListener(this);

  // Add mouse listeners for Input FX buttons
  inputFxButtonA.addMouseListener(this, false);
  inputFxButtonB.addMouseListener(this, false);
  inputFxButtonC.addMouseListener(this, false);
  inputFxButtonD.addMouseListener(this, false);

  // Add mouse listeners for Track FX buttons
  trackFxButtonA.addMouseListener(this, false);
  trackFxButtonB.addMouseListener(this, false);
  trackFxButtonC.addMouseListener(this, false);
  trackFxButtonD.addMouseListener(this, false);

  updateAllStartStopButtonColor();  // Initialize allstartstop button color

  // Initialize button color
  updateMetronomeButtonColor();

  // Verify that effect infos are properly populated
  for (auto& effectName : menuState.inputEffects) {
    if (menuState.inputEffectInfos.find(effectName) !=
        menuState.inputEffectInfos.end()) {
      // Valid
    } else {
      juce::Logger::writeToLog("ERROR: Input effect info missing for: " +
                               effectName);
    }
  }

  for (auto& effectName : menuState.trackEffects) {
    if (menuState.trackEffectInfos.find(effectName) !=
        menuState.trackEffectInfos.end()) {
      // Valid
    } else {
      juce::Logger::writeToLog("ERROR: Track effect info missing for: " +
                               effectName);
    }
  }

  // Pass the MenuStateManager to AudioEngine
  audioEngine.setMenuStateManager(&menuState);

  // One-time migration of A-D FX button bindings from integer indices to names (M27)
  settingsManager.migrateEffectBindings(menuState.inputEffects,
                                        menuState.getCombinedTrackEffects());

  // Set up the settings value change callback
  menuState.settingValueChangedCallback = [this](const juce::String& settingID,
                                                 float value) {
    handleSettingValueChanged(settingID, value);
  };

  // Restore effect parameters to the audio engine and knob when Cancel is pressed (M2)
  menuState.effectParamRestoredCallback =
      [this](const juce::String& effectName, int paramIndex,
             float restoredNormalizedValue, bool isInputFx) {
        if (headerComponent != nullptr) {
          headerComponent->applyEffectParamValue(effectName, paramIndex,
                                                 restoredNormalizedValue,
                                                 isInputFx);
          if (paramIndex ==
              menuState.getMainParameterIndex(effectName, isInputFx)) {
            headerComponent->updateMainParameterKnob(effectName, isInputFx,
                                                     restoredNormalizedValue);
          }
        }
      };

  // After all initialization is complete, sync the values from AudioEngine to
  // Menu
  syncAudioEngineSettingsToMenu();

  // ShortHoldDetector logic moved to InputController

  // Register loop tracks with the keybinding manager
  for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
    if (loopTracks[i] != nullptr) {
      keybindingManager->registerLoopTrack(i, loopTracks[i].get());
      DBG("Registered loop track " + juce::String(i) +
          " with keybinding manager");
    }
  }
}

MainComponent::~MainComponent() {
  // Fast, deterministic shutdown path. Ordering matters:
  //   1. Stop the UI tick so no more timer/vblank callbacks fire into
  //      half-destroyed state.
  //   2. Flush pending settings to disk synchronously, BEFORE we start
  //      tearing down audio. The flush joins a short-lived background
  //      thread — never blocks on a full file write from the UI thread.
  //   3. Tear down the debug oscillator window (may hold audio resources).
  //   4. Detach LookAndFeel.
  //   5. Shut the audio device down last.
  stopTimer();
  if (!vblankAttachment.isEmpty())
    vblankAttachment = juce::VBlankAttachment{};

  settingsManager.flushSync();

  // Ensure owned dialog and oscillator are destroyed before AudioEngine (M25)
  deviceManager.removeChangeListener(this);
  settingsDialogWindow = nullptr;
  oscillatorWindow = nullptr;

  setLookAndFeel(nullptr);
  shutdownAudio();
}

// Add these two helper methods to MainComponent.cpp
void MainComponent::setupUIComponents() {
  // --- Top Section ---
  // Moved to HeaderComponent

  // --- Middle Section ---
  inputFxButtonA.setButtonText("A");
  addAndMakeVisible(inputFxButtonA);
  inputFxButtonB.setButtonText("B");
  addAndMakeVisible(inputFxButtonB);
  inputFxButtonC.setButtonText("C");
  addAndMakeVisible(inputFxButtonC);
  inputFxButtonD.setButtonText("D");
  addAndMakeVisible(inputFxButtonD);

  allStartStopButton.setButtonText("START/\nSTOP");
  addAndMakeVisible(allStartStopButton);
  undoRedoButton.setButtonText("UNDO/\nREDO");
  addAndMakeVisible(undoRedoButton);

  // menuKnob1..4 — EncoderSliders bound at runtime to the first 4 non-main
  // parameters of the active effect. Layout lives here in MainComponent
  // (middle button row); encoder logic is owned by HeaderComponent so it
  // can reuse the same dispatch as inputFxKnob/trackFxKnob. Knobs start
  // disabled and are enabled by HeaderComponent::updateMenuKnobControls().
  auto setupMenuKnob = [this](EncoderSlider& knob, int knobIndex) {
    knob.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f,
                             juce::MathConstants<float>::pi * 2.75f, true);
    knob.setValue(0.0, juce::dontSendNotification);
    knob.setEnabled(false);
    knob.onPixelDelta = [this, knobIndex](float dy) {
      if (headerComponent != nullptr)
        headerComponent->onMenuKnobEncoderDelta(knobIndex, dy);
    };
    addAndMakeVisible(knob);
  };
  setupMenuKnob(menuKnob1, 0);
  setupMenuKnob(menuKnob2, 1);
  setupMenuKnob(menuKnob3, 2);
  setupMenuKnob(menuKnob4, 3);

  tapTempoButton.setButtonText("TAP\nTEMPO");
  addAndMakeVisible(tapTempoButton);
  metronomeStartStopButton.setButtonText("Metr.\nON/OFF");
  addAndMakeVisible(metronomeStartStopButton);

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

  // Input/Output visualizers moved to HeaderComponent
}

void MainComponent::initializeAudio() {
  juce::Logger::writeToLog("Initializing audio system...");

  deviceManager.addChangeListener(this);

  auto savedState = settingsManager.getAudioDeviceStateXml();
  const bool hadSavedDevice = (savedState != nullptr);

  // setAudioChannels reports problems through the device manager, not exceptions (C10).
  setAudioChannels(2, 2, savedState.get());

  auto* currentDevice = deviceManager.getCurrentAudioDevice();
  if (currentDevice == nullptr && hadSavedDevice) {
    juce::Logger::writeToLog(
        "Saved audio device unavailable; falling back to default device.");
    settingsManager.clearAudioDeviceStateXml();
    setAudioChannels(2, 2, nullptr);
    currentDevice = deviceManager.getCurrentAudioDevice();

    if (headerComponent != nullptr) {
      headerComponent->updateDisplay(
          "Saved audio device not found.\nUsing default device.");
    }
  }

  if (currentDevice == nullptr) {
    // Try output-only fallback when no input device is available.
    setAudioChannels(0, 2, nullptr);
    currentDevice = deviceManager.getCurrentAudioDevice();
    if (currentDevice != nullptr) {
      if (headerComponent != nullptr) {
        headerComponent->updateDisplay(
            "WARNING: Input audio unavailable.\nPlayback only mode enabled.");
      }
    } else {
      juce::Logger::writeToLog("CRITICAL ERROR: Failed to initialize audio device.");
      if (headerComponent != nullptr) {
        headerComponent->updateDisplay(
            "CRITICAL ERROR:\nAudio system failed to initialize.");
      }
    }
  }

  lastAudioDeviceAvailable = (currentDevice != nullptr);
  if (currentDevice != nullptr) {
    juce::Logger::writeToLog("Audio device opened: " + currentDevice->getName() +
                             " (" + juce::String(currentDevice->getCurrentSampleRate()) +
                             " Hz, " +
                             juce::String(currentDevice->getCurrentBufferSizeSamples()) +
                             " samples)");
    if (auto state = deviceManager.createStateXml())
      settingsManager.setAudioDeviceStateXml(state.get());
  }
}

bool MainComponent::isAnyTrackRecording() const {
  for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
    if (audioEngine.isTrackRecording(i) || audioEngine.isTrackOverdubbing(i))
      return true;
  }
  return false;
}

void MainComponent::changeListenerCallback(juce::ChangeBroadcaster* source) {
  if (source != &deviceManager)
    return;

  auto* currentDevice = deviceManager.getCurrentAudioDevice();
  const bool deviceAvailable = (currentDevice != nullptr);

  if (!deviceAvailable && lastAudioDeviceAvailable) {
    // USB/audio interface disconnected: stop recording safely and keep all loops (C10)
    for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
      if (audioEngine.isTrackRecording(i) || audioEngine.isTrackOverdubbing(i)) {
        audioEngine.stopRecording(i);
        if (loopTracks[i] != nullptr)
          loopTracks[i]->updateFromAudioEngine();
      }
    }
    if (headerComponent != nullptr) {
      headerComponent->updateDisplay(
          "Audio device disconnected.\nRecording stopped; loops preserved.");
    }
  } else if (deviceAvailable && !lastAudioDeviceAvailable) {
    if (headerComponent != nullptr) {
      headerComponent->updateDisplay("Audio device reconnected:\n" +
                                     currentDevice->getName());
    }
    if (auto state = deviceManager.createStateXml())
      settingsManager.setAudioDeviceStateXml(state.get());
  } else if (deviceAvailable) {
    if (auto state = deviceManager.createStateXml())
      settingsManager.setAudioDeviceStateXml(state.get());
  }

  lastAudioDeviceAvailable = deviceAvailable;
}

void MainComponent::initializeLoopTracks() {
  // Loop track creation with enhanced error checking
  juce::Logger::writeToLog("Creating " + juce::String(NUM_LOOP_TRACKS) +
                           " loop tracks");

  for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
    juce::Logger::writeToLog("Initializing LoopTrackComponent " +
                             juce::String(i));

    // Make sure we create each track only once
    if (loopTracks[i] != nullptr) {
      juce::Logger::writeToLog("WARNING: Overwriting existing track " +
                               juce::String(i));
    }

    // Create track
    loopTracks[i].reset(
        new LoopTrackComponent(i, audioEngine, settingsManager, menuState));

    if (loopTracks[i] == nullptr) {
      juce::Logger::writeToLog("ERROR: Failed to create LoopTrackComponent " +
                               juce::String(i));
      continue;
    }

    // Add to component hierarchy
    addAndMakeVisible(loopTracks[i].get());

    // Verify the track was added to the component hierarchy correctly
    if (!loopTracks[i]->isVisible()) {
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
    if (loopTracks[i] != nullptr) {
      keybindingManager->registerLoopTrack(i, loopTracks[i].get());
    }
  }
}

void MainComponent::paint(juce::Graphics& g) {
  // Set component name for identification by LoopTrackComponent
  setName("MainComponent");

  // Subtle vertical gradient background instead of flat fill
  {
    auto bounds = getLocalBounds().toFloat();
    juce::ColourGradient bg(Theme::Colors::bgBase, bounds.getCentreX(),
                            bounds.getY(),
                            Theme::Colors::bgBase.darker(0.2f),
                            bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(bg);
    g.fillRect(bounds);
  }

  // Hairline separator under the top console area (just under the encoder row)
  {
    g.setColour(Theme::Colors::stroke);
    int sepY = headerComponent != nullptr
                   ? headerComponent->getBottom() + 4
                   : 230;
    g.fillRect(juce::Rectangle<int>(8, sepY, getWidth() - 16, 1));
  }

  // Small MIDI activity indicator LED (Plan 09 Phase 3)
  {
    const double nowMs = juce::Time::getMillisecondCounterHiRes();
    const bool midiActive = midiMapper.wasRecentlyActive(nowMs, 150.0);
    const juce::Rectangle<float> led(static_cast<float>(getWidth() - 24),
                                     10.0f, 10.0f, 10.0f);
    g.setColour(midiActive ? juce::Colours::limegreen
                           : Theme::Colors::strokeStrong.withAlpha(0.6f));
    g.fillEllipse(led);
  }

  auto drawButtonHoldEffect = [&](juce::Button& button, bool isBeingHeld,
                                  juce::int64 buttonMouseDownTime) {
    if (isBeingHeld) {
      auto elapsed = juce::Time::currentTimeMillis() - buttonMouseDownTime;
      float holdMs = (float)(getHoldTime() * 1000.0f);
      float percentComplete = jmin(1.0f, static_cast<float>(elapsed) / holdMs);

      auto bounds = button.getBounds().toFloat();
      Theme::drawHoldOutline(g, bounds, percentComplete, Theme::Colors::warn,
                             Theme::Metrics::radiusButton, 2.0f);

      if (percentComplete < 1.0f) {
        button.setColour(juce::TextButton::buttonColourId,
                         Theme::Colors::bgPanelRaised.interpolatedWith(
                             Theme::Colors::warn.darker(0.2f),
                             percentComplete * 0.85f));
      } else {
        button.setColour(juce::TextButton::buttonColourId,
                         Theme::Colors::warn.darker(0.2f));
      }
    }
  };

  // Draw Input and Track A B C D buttons
  updateButtonAppearanceFromState();

  auto drawFXButtonHoldHighlight = [&](juce::Button& button, bool isBeingHeld,
                                       juce::int64 mouseDownTime) {
    if (isBeingHeld) {
      auto elapsed = juce::Time::currentTimeMillis() - mouseDownTime;
      float holdMs = (float)(getHoldTime() * 1000.0f);
      float percentComplete = jmin(1.0f, static_cast<float>(elapsed) / holdMs);

      auto bounds = button.getBounds().toFloat();
      const auto holdColor = Theme::Colors::accentAlt;
      Theme::drawHoldOutline(g, bounds, percentComplete, holdColor,
                             Theme::Metrics::radiusButton, 2.0f);

      // Smoothly transition from danger (red, action-imminent) to accentAlt
      // (violet, alternate-action confirmed) during the hold gesture.
      juce::Colour buttonColor;
      if (percentComplete < 1.0f) {
        buttonColor = Theme::Colors::danger.interpolatedWith(holdColor,
                                                             percentComplete);
      } else {
        buttonColor = holdColor;
      }
      button.setColour(juce::TextButton::buttonColourId, buttonColor);
    }
  };

  // Special hold effect for FXButtons A B C D
  // Apply hold animations for Input FX buttons
  drawFXButtonHoldHighlight(inputFxButtonA, isInputFxButtonABeingHeld,
                            inputFxButtonAMouseDownTime);
  drawFXButtonHoldHighlight(inputFxButtonB, isInputFxButtonBBeingHeld,
                            inputFxButtonBMouseDownTime);
  drawFXButtonHoldHighlight(inputFxButtonC, isInputFxButtonCBeingHeld,
                            inputFxButtonCMouseDownTime);
  drawFXButtonHoldHighlight(inputFxButtonD, isInputFxButtonDBeingHeld,
                            inputFxButtonDMouseDownTime);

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
  // Header buttons moved to HeaderComponent

  // Draw highlighting effect for allStartStopButton when being held
  drawButtonHoldEffect(allStartStopButton, isAllStartStopButtonBeingHeld,
                       allStartStopButtonMouseDownTime);

  // Draw highlighting effect for tapTempoButton when being held
  drawButtonHoldEffect(tapTempoButton, isTapTempoButtonBeingHeld,
                       tapTempoButtonMouseDownTime);
  // Draw highlighting effect for metronomeStartStopButton when being held
  drawButtonHoldEffect(metronomeStartStopButton, isMetronomeButtonBeingHeld,
                       metronomeButtonMouseDownTime);

  // Draw highlighting effect for exitButton when being held
  // exitButton moved to HeaderComponent
}

void MainComponent::resized() {
  // Layout the menu bar first
  juce::Rectangle<int> totalArea = getLocalBounds();
  menuBar.setBounds(totalArea.removeFromTop(30));

  int topSectionHeight = 150;
  int middleSectionHeight = 50;
  int margin = 10;
  int knobSizeLarge = 100;
  int knobSizeSmall = 50;
  int buttonSizeSmall = 40;
  int buttonSizeMediumWidth = 80;
  int buttonSizeMediumHeight = 40;
  int displayWidth = 200;
  int displayHeight = 80;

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
    knobSizeLarge = 60;
    knobSizeSmall = 44;
    buttonSizeSmall = 26;
    buttonSizeMediumWidth = 54;
    buttonSizeMediumHeight = 26;
    displayWidth = 150;
    displayHeight = 40;
  } else if (windowHeight > 1000 || windowWidth > 1600) {
    // Large device (big tablet/desktop) - increase all sizes
    topSectionHeight = 200;
    middleSectionHeight = 70;
    margin = 18;
    knobSizeLarge = 140;
    knobSizeSmall = 80;
    buttonSizeSmall = 60;
    buttonSizeMediumWidth = 120;
    buttonSizeMediumHeight = 60;
    displayWidth = 320;
    displayHeight = 120;
  }
  // else: use default sizes

  // --- Top Section Layout ---
  // --- Top Section Layout ---
  juce::Rectangle<int> topSectionBounds =
      totalArea.removeFromTop(topSectionHeight).reduced(margin);

  // Set bounds for HeaderComponent
  if (headerComponent != nullptr) {
    headerComponent->setBounds(topSectionBounds);
  }

  // OLD CODE REMOVED

  // --- Middle Section Layout ---
  juce::Rectangle<int> middleSectionBounds =
      totalArea.removeFromTop(middleSectionHeight).reduced(margin);

  int buttonRowY = middleSectionBounds.getY();

  // Left side buttons - A B C D
  inputFxButtonA.setBounds(middleSectionBounds.getX(), buttonRowY,
                           buttonSizeSmall, buttonSizeSmall);
  inputFxButtonB.setBounds(inputFxButtonA.getRight() + margin, buttonRowY,
                           buttonSizeSmall, buttonSizeSmall);
  inputFxButtonC.setBounds(inputFxButtonB.getRight() + margin, buttonRowY,
                           buttonSizeSmall, buttonSizeSmall);
  inputFxButtonD.setBounds(inputFxButtonC.getRight() + margin, buttonRowY,
                           buttonSizeSmall, buttonSizeSmall);

  // Position buttons after input A B C D buttons with increased spacing
  allStartStopButton.setBounds(inputFxButtonD.getRight() + margin * 3,
                               buttonRowY, buttonSizeMediumWidth,
                               buttonSizeMediumHeight);
  undoRedoButton.setBounds(allStartStopButton.getRight() + margin, buttonRowY,
                           buttonSizeMediumWidth, buttonSizeMediumHeight);

  // Calculate a fixed area for track buttons on the right
  int totalTrackWidth = (buttonSizeSmall * 4) + (margin * 3);  // A/B/C/D
  int trackButtonsStartX = middleSectionBounds.getRight() - totalTrackWidth;

  // Calculate a block for the two tempo buttons to the left of the track
  // buttons
  int tempoBlockWidth = (buttonSizeMediumWidth * 2) + margin;
  int tempoBlockStartX = trackButtonsStartX - margin * 3 - tempoBlockWidth;

  metronomeStartStopButton.setBounds(tempoBlockStartX, buttonRowY,
                                     buttonSizeMediumWidth,
                                     buttonSizeMediumHeight);

  tapTempoButton.setBounds(metronomeStartStopButton.getRight() + margin,
                           buttonRowY, buttonSizeMediumWidth,
                           buttonSizeMediumHeight);

  // Now place track A/B/C/D to the right
  trackFxButtonA.setBounds(trackButtonsStartX, buttonRowY, buttonSizeSmall,
                           buttonSizeSmall);
  trackFxButtonB.setBounds(trackFxButtonA.getRight() + margin, buttonRowY,
                           buttonSizeSmall, buttonSizeSmall);
  trackFxButtonC.setBounds(trackFxButtonB.getRight() + margin, buttonRowY,
                           buttonSizeSmall, buttonSizeSmall);
  trackFxButtonD.setBounds(trackFxButtonC.getRight() + margin, buttonRowY,
                           buttonSizeSmall, buttonSizeSmall);

  // Position knobs directly beneath the display. The display lives inside
  // headerComponent, so we read its position in MainComponent coordinates.
  // After headerComponent->setBounds() above has been called and headerComponent
  // has done a resized(), getBoundsInParent() gives us the right rectangle.
  // We trigger a synchronous layout pass on the header so the displayBox
  // bounds are up-to-date before we read them here.
  if (headerComponent != nullptr) headerComponent->resized();
  juce::Rectangle<int> displayBounds =
      (headerComponent != nullptr)
          ? headerComponent->getDisplayBox().getBoundsInParent()
          : juce::Rectangle<int>(getWidth() / 2 - 100, 30, 200, 80);
  // Convert from headerComponent-local to MainComponent-local coords.
  displayBounds.translate(
      headerComponent != nullptr ? headerComponent->getX() : 0,
      headerComponent != nullptr ? headerComponent->getY() : 0);

  const int displayCentreX = displayBounds.getCentreX();
  const int knobGap = 6;   // gap between display bottom and knob top
  const int knobTop = displayBounds.getBottom() + knobGap;
  const int gapBetween = 8;  // gap between adjacent knobs
  // Place 4 knobs symmetrically around the display centre.
  // Centre of knob i (0-based) = displayCentreX + (i - 1.5) * step.
  const int step = knobSizeSmall + gapBetween;
  menuKnob1.setBounds(displayCentreX - 3 * step / 2 - knobSizeSmall / 2, knobTop, knobSizeSmall, knobSizeSmall);
  menuKnob2.setBounds(displayCentreX - 1 * step / 2 - knobSizeSmall / 2, knobTop, knobSizeSmall, knobSizeSmall);
  menuKnob3.setBounds(displayCentreX + 1 * step / 2 - knobSizeSmall / 2, knobTop, knobSizeSmall, knobSizeSmall);
  menuKnob4.setBounds(displayCentreX + 3 * step / 2 - knobSizeSmall / 2, knobTop, knobSizeSmall, knobSizeSmall);

  // Add loop tracks in a bottom section with enhanced error checking
  auto loopTrackArea = totalArea.reduced(margin);
  int loopTrackWidth = loopTrackArea.getWidth() / NUM_LOOP_TRACKS;
  int loopTrackHeight =
      jmax(150, loopTrackArea.getHeight());  // Ensure minimum height

  for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
    if (loopTracks[i] != nullptr) {
      auto trackBounds =
          loopTrackArea.removeFromLeft(loopTrackWidth).reduced(5);

      loopTracks[i]->setBounds(trackBounds);
      loopTracks[i]->setVisible(true);  // Ensure visibility

      // Verify bounds were set correctly
      if (loopTracks[i]->getBounds().isEmpty()) {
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
  // Compute input RMS inline (no allocation, no copy) — real-time safe.
  // The scaled value is published to the visualizer via an atomic float;
  // the visualizer's UI-thread timer will pick it up.
  const int numCh = bufferToFill.buffer->getNumChannels();
  const int numSmp = bufferToFill.numSamples;
  const float inputVolume = audioEngine.getInputGain();

  if (headerComponent != nullptr && numCh > 0 && numSmp > 0) {
    auto* visualizer = headerComponent->getInputLevelVisualizer();
    if (visualizer != nullptr) {
      double sumSq = 0.0;
      float peak = 0.0f;
      int count = 0;
      for (int ch = 0; ch < numCh; ++ch) {
        const float* data = bufferToFill.buffer->getReadPointer(
            ch, bufferToFill.startSample);
        for (int i = 0; i < numSmp; ++i) {
          const float v = data[i] * inputVolume;
          const float av = std::abs(v);
          if (av > peak) peak = av;
          sumSq += static_cast<double>(v) * static_cast<double>(v);
        }
        count += numSmp;
      }
      const float rms =
          (count > 0) ? static_cast<float>(std::sqrt(sumSq / count)) : 0.0f;
      visualizer->pushLevelAndPeakFromAudioThread(rms, peak);
    }
  }

  // Process audio normally
  audioEngine.getNextAudioBlock(bufferToFill);

  // Compute output RMS & peak inline (AudioEngine already applied main volume - M1).
  if (headerComponent != nullptr && numCh > 0 && numSmp > 0) {
    auto* visualizer = headerComponent->getOutputLevelVisualizer();
    if (visualizer != nullptr) {
      double sumSq = 0.0;
      float peak = 0.0f;
      int count = 0;
      for (int ch = 0; ch < numCh; ++ch) {
        const float* data = bufferToFill.buffer->getReadPointer(
            ch, bufferToFill.startSample);
        for (int i = 0; i < numSmp; ++i) {
          const float v = data[i];
          const float av = std::abs(v);
          if (av > peak) peak = av;
          sumSq += static_cast<double>(v) * static_cast<double>(v);
        }
        count += numSmp;
      }
      const float rms =
          (count > 0) ? static_cast<float>(std::sqrt(sumSq / count)) : 0.0f;
      visualizer->pushLevelAndPeakFromAudioThread(rms, peak);
    }
  }
}

void MainComponent::releaseResources() { audioEngine.releaseResources(); }

void MainComponent::timerCallback() {
  // Fallback path — only do work if the VBlank attachment hasn't recently
  // driven a tick. Under normal operation the display-synced VBlank owns
  // the UI refresh; this Timer only catches the (rare) case where no peer
  // is attached (e.g. during teardown or before the window is realised).
  const double nowSec = juce::Time::getMillisecondCounterHiRes() * 0.001;
  if (nowSec - lastTickSec < uiTickIntervalSec)
    return;
  lastTickSec = nowSec;
  onUiTick();
}

void MainComponent::onUiTick() {
  // Store the previous menu mode and effect to detect changes
  static MenuStateManager::MenuMode prevMenuMode = menuState.currentMode;
  static int prevEffectIndex = menuState.currentEffectIndex;

  // Update loop tracks, handle effect parameters, etc.
  if (headerComponent != nullptr) {
    headerComponent->updateDisplay(getDisplayText());
  }

  // Update oscillator audio data if window is open
  updateOscillatorAudio();

  // Drain MIDI UI actions, parameter updates, and send LED feedback (Plan 09)
  processMidiEvents();

  // Update the AllStartStop button color based on track states
  updateAllStartStopButtonColor();

  // Handle tap tempo button hold detection
  if (isTapTempoButtonBeingHeld) {
    auto currentTime = juce::Time::currentTimeMillis();
    auto holdTime = currentTime - tapTempoButtonMouseDownTime;

    if (holdTime > getHoldTime() * 1000) {
      // Visual feedback - will trigger repaint to show the hold effect
      repaint();
    }
  }

  // Handle metronome button hold detection
  if (isMetronomeButtonBeingHeld) {
    auto currentTime = juce::Time::currentTimeMillis();
    auto holdTime = currentTime - metronomeButtonMouseDownTime;

    if (holdTime > getHoldTime() * 1000) {
      // Visual feedback - will trigger repaint to show the hold effect
      repaint();
    }
  }

  // Handle exit button hold detection - MOVED TO HEADER COMPONENT

  // Check for tap tempo timeout
  if (!tapTimes.empty()) {
    juce::int64 currentTime = juce::Time::currentTimeMillis();
    if ((currentTime - lastTapTime) > tapTempoTimeoutMs) {
      // Timeout occurred, reset tap history
      tapTimes.clear();
      // Only log if we had started a sequence
      if (tapTimes.size() >= 2)
        juce::Logger::writeToLog("Tap tempo sequence abandoned due to timeout");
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

  // NOTE: The previous unconditional ~0.5 s refresh of
  // updateButtonAppearanceFromState() has been removed. It fired every
  // ~500 ms regardless of state and caused noticeable UI jitter/lag when
  // combined with effect processing. Button state is now only refreshed on
  // actual mode/effect/selection changes (handled above and below).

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
}

juce::Component* createMainContentComponent() { return new MainComponent(); }

// Cache previous parameter index to detect parameter changes
int prevParamIndex = 0;
// Add better initialization to match the sliders default value
float prevValueKnob = 0.5f;

void MainComponent::buttonClicked(juce::Button* button) {
  auto& menu = menuState;
  if (headerComponent != nullptr) {
    if (button == &headerComponent->getMenuButtonLeft()) {
      // Open the general settings menu
      menu.currentMode = MenuStateManager::MenuMode::SettingsCategories;
      menu.currentSettingsCategoryIndex = 0;
      if (headerComponent) headerComponent->updateDisplay(getDisplayText());

      // Restore the last selected menu category
      menuState.currentSettingsCategoryIndex =
          menuState.lastCurrentSettingsCategoryIndex;
      updateEffectControls();
    } else if (button == &headerComponent->getTrackButtonLeft()) {
      // Open the track settings menu
      menu.currentMode = MenuStateManager::MenuMode::TrackSettings;
      menu.currentTrackSettingIndex = 0;
      menu.setCurrentEditingTrack(-1);  // Start with master track settings
      if (headerComponent) headerComponent->updateDisplay(getDisplayText());

      // Restore the last selected menu category
      menuState.currentTrackSettingIndex =
          menuState.lastCurrentTrackSettingIndex;
      updateEffectControls();
    } else if (button == &headerComponent->getEnterButton()) {
      using MM = MenuStateManager::MenuMode;
      if (menu.currentMode == MM::InputFxList ||
          menu.currentMode == MM::TrackFxList) {
        menu.enterEffectEdit();

        // Set valueKnob to current param value when entering effect edit mode
        auto effectName = menu.getCurrentEffectName();
        if (!effectName.isEmpty()) {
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
          float currentValue = params.params[menu.currentParamIndex];

          menu.enterParameterValueEdit();

          // Reset the value-knob virtual encoder so the next gesture starts
          // from a clean baseline (the knob is no longer tied 1:1 to the
          // parameter value — it's a relative encoder).
          if (headerComponent)
            headerComponent->setNavValue(currentValue,
                                         juce::dontSendNotification);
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
        menu.enterParameterValueEdit();
      } else if (menu.currentMode == MM::SettingsCategories) {
        menu.enterSettingsCategory();
      }
      updateEffectControls();
    } else if (button == &headerComponent->getExitButton()) {
      // Save the current menu mode to check if we're exiting FX menus
      auto prevMode = menu.currentMode;

      if (menu.currentMode == MenuStateManager::MenuMode::InputFxParamValue ||
          menu.currentMode == MenuStateManager::MenuMode::TrackFxParamValue) {
        // On EXIT/CANCEL, revert to original value before entering parameter
        // edit
        auto effectName = menu.getCurrentEffectName();

        // Get the original value from before parameter editing started
        menu.cancelParameterValue();
      } else if (menu.currentMode ==
                     MenuStateManager::MenuMode::SettingsValue ||
                 menu.currentMode ==
                     MenuStateManager::MenuMode::TrackSettingsValue) {
        // Get the original value from before parameter editing started
        menu.cancelParameterValue();
      } else
        menu.exitMenu();

      // Update buttons and display
      updateEffectControls();
      if (headerComponent) headerComponent->updateDisplay(getDisplayText());
    }
  }

  if (button == &inputFxButtonA) {
    handleInputFxButtonClick(button, inputFxButtonAIndex);
  } else if (button == &inputFxButtonB) {
    handleInputFxButtonClick(button, inputFxButtonBIndex);
  } else if (button == &inputFxButtonC) {
    handleInputFxButtonClick(button, inputFxButtonCIndex);
  } else if (button == &inputFxButtonD) {
    handleInputFxButtonClick(button, inputFxButtonDIndex);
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
  } else if (button == &tapTempoButton) {
    // Add the same check for tap button to prevent both hold and click actions
    float holdMs = (float)(getHoldTime() * 1000.0f);
    if (!isTapTempoButtonBeingHeld ||
        (juce::Time::currentTimeMillis() - tapTempoButtonMouseDownTime <
         holdMs)) {
      handleTapTempo();
    }
  } else if (button == &metronomeStartStopButton) {
    // Add the same check for metronome button to prevent both hold and click
    // actions
    float holdMs = (float)(getHoldTime() * 1000.0f);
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
      float value = masterParams.params[i];
      audioEngine.setTrackNamedEffectParameter(trackIndex, currentEffect, i,
                                               value);
    }

    // Update UI
    if (headerComponent) headerComponent->updateDisplay();
  }
}

// Add a new method to update the edit button and knob state for the current
// effect
void MainComponent::updateEffectControls() {
  auto resetTrackFXDisplay = [this]() {
    // Header handles its own reset via updateEffectControls check or separate
    // method if needed. But MainComponent needs to reset tracks loop state.

    // Reset all tracks
    for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
      if (loopTracks[i] != nullptr) {
        loopTracks[i]->setCompatible(false);
        loopTracks[i]->setSelected(false);
        loopTracks[i]->setBlinkingFX(false);
      }
    }
  };

  // Delegate UI updates to HeaderComponent
  if (headerComponent != nullptr) {
    headerComponent->updateEffectControls();
  }

  // Remaining logic for MainComponent (Track compatibility etc)
  auto& menu = menuState;
  bool isInTrackFxMenu =
      (menu.currentMode == MenuStateManager::MenuMode::TrackFxList ||
       menu.currentMode == MenuStateManager::MenuMode::TrackFxEdit ||
       menu.currentMode == MenuStateManager::MenuMode::TrackFxParamValue);

  // Track settings menu specific logic
  using MM = MenuStateManager::MenuMode;
  bool isInTrackSettingsMenu = (menu.currentMode == MM::TrackSettings ||
                                menu.currentMode == MM::TrackSettingsValue);

  if (isInTrackFxMenu) {
    // Get the current effect and update track fx knob
    juce::String currentEffect = menu.getCurrentEffectName();
    if (currentEffect.isNotEmpty()) {
      // Just update compatibility flags on tracks
      // Logic copied from bottom of original function (not shown in diff but
      // inferred)
    }
  } else {
    resetTrackFXDisplay();
  }

  // Handle track settings edit button for each looptrack
  for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
    auto* track = loopTracks[i].get();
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
}

// Update ValueTreePropertyChanged to detect effect selection changes
void MainComponent::valueTreePropertyChanged(juce::ValueTree& tree,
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
        if (loopTracks[i] != nullptr) {
          loopTracks[i]->setMenuStateManager(&menuState);

          // Update effect active state
          bool effectActive =
              audioEngine.isNamedEffectEnabled(currentEffect, i);
          loopTracks[i]->setEffectActive(effectActive);

          // Update effect compatibility based on mode
          loopTracks[i]->updateEffectsCompatibility();
        }
      }
    }

    // Update full UI state
    updateEffectControls();
  }
}

// Deprecated/Moved to InputController/HeaderComponent

// Modify the sliderValueChanged method to handle input/track FX knobs while
// menu is open
void MainComponent::sliderValueChanged(juce::Slider* slider) {}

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
    case MM::None:
      return "Main Display\nBPM: " + juce::String(audioEngine.getBPM());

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
              .params[menu.currentParamIndex];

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
              .params[menu.currentParamIndex];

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

      const auto& category =
          menu.settingsCategories[menu.currentSettingsCategoryIndex];
      return "Settings\n< " + category.label + " >";
    }

    case MM::SettingsList: {
      if (menu.currentSettingsCategoryIndex < 0 ||
          menu.currentSettingsCategoryIndex >= menu.settingsCategories.size())
        return "Settings\n<Invalid Category>";

      const auto& category =
          menu.settingsCategories[menu.currentSettingsCategoryIndex];

      if (menu.currentSettingsIndex < 0 ||
          menu.currentSettingsIndex >= category.settings.size())
        return category.label + "\n<No Settings>";

      const auto& setting = category.settings[menu.currentSettingsIndex];
      float normalizedValue = menu.getSettingValue(setting.parameterID);
      juce::String valueStr =
          menu.getFormattedSettingValue(setting, normalizedValue);

      return category.label + "\n< " + setting.label + ": " + valueStr + " >";
    }

    case MM::SettingsValue: {
      if (menu.currentSettingsCategoryIndex < 0 ||
          menu.currentSettingsCategoryIndex >= menu.settingsCategories.size())
        return "Settings\n<Invalid Category>";

      const auto& category =
          menu.settingsCategories[menu.currentSettingsCategoryIndex];

      if (menu.currentSettingsIndex < 0 ||
          menu.currentSettingsIndex >= category.settings.size())
        return category.label + "\n<Invalid Setting>";

      const auto& setting = category.settings[menu.currentSettingsIndex];
      float normalizedValue = menu.getSettingValue(setting.parameterID);
      juce::String valueStr =
          menu.getFormattedSettingValue(setting, normalizedValue);

      return category.label + "::" + setting.label + "\nValue = < " + valueStr +
             " >";
    }

    case MM::TrackSettings: {
      if (menu.trackSettings.empty()) return "Track Settings\n<No Settings>";

      const auto& setting = menu.trackSettings[menu.currentTrackSettingIndex];

      // Show which track is being edited
      juce::String trackPrefix;
      if (menu.getCurrentEditingTrack() >= 0)
        trackPrefix =
            "Track " + juce::String(menu.getCurrentEditingTrack() + 1) + "::";
      else
        trackPrefix = "Master::";

      // Add * if this track has a custom value
      juce::String customMarker = "";
      if (menu.getCurrentEditingTrack() >= 0 &&
          menu.hasTrackSpecificSetting(menu.getCurrentEditingTrack(),
                                       setting.parameterID))
        customMarker = "*";

      float value = menu.getTrackSettingValue(menu.getCurrentEditingTrack(),
                                              setting.parameterID);
      juce::String valueStr = menu.getFormattedSettingValue(setting, value);

      return trackPrefix + "Settings\n< " + setting.label + customMarker +
             ": " + valueStr + " >";
    }

    case MM::TrackSettingsValue: {
      if (menu.trackSettings.empty() || menu.currentTrackSettingIndex < 0 ||
          menu.currentTrackSettingIndex >= menu.trackSettings.size())
        return "Track Settings\n<Invalid Setting>";

      const auto& setting = menu.trackSettings[menu.currentTrackSettingIndex];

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
  if (event.eventComponent == &inputFxButtonA) {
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
  }
  // Handle tap tempo button
  else if (event.eventComponent == &tapTempoButton) {
    tapTempoButtonMouseDownTime = juce::Time::currentTimeMillis();
    isTapTempoButtonBeingHeld = true;
    repaint();
  }
  // Handle metronome button
  else if (event.eventComponent == &metronomeStartStopButton) {
    metronomeButtonMouseDownTime = juce::Time::currentTimeMillis();
    isMetronomeButtonBeingHeld = true;
    repaint();
  }
}

void MainComponent::mouseUp(const juce::MouseEvent& event) {
  float holdMs = (float)(getHoldTime() * 1000.0f);

  if (event.eventComponent == &inputFxButtonA) {
    auto holdDuration =
        juce::Time::currentTimeMillis() - inputFxButtonAMouseDownTime;
    isInputFxButtonABeingHeld = false;

    if (holdDuration >= holdMs) {
      // Handle hold action for Input FX button A
      handleInputFxButtonHold(&inputFxButtonA, inputFxButtonAHoldIndex);
    } else {
      // Update button colors after release (for short press only)
      updateButtonAppearanceFromState();
    }
  } else if (event.eventComponent == &inputFxButtonB) {
    auto holdDuration =
        juce::Time::currentTimeMillis() - inputFxButtonBMouseDownTime;
    isInputFxButtonBBeingHeld = false;

    if (holdDuration >= holdMs) {
      // Handle hold action for Input FX button B
      handleInputFxButtonHold(&inputFxButtonB, inputFxButtonBHoldIndex);
    } else {
      // Update button colors after release (for short press only)
      updateButtonAppearanceFromState();
    }
  } else if (event.eventComponent == &inputFxButtonC) {
    auto holdDuration =
        juce::Time::currentTimeMillis() - inputFxButtonCMouseDownTime;
    isInputFxButtonCBeingHeld = false;
    repaint();

    if (holdDuration >= holdMs) {
      // Handle hold action for Input FX button C
      handleInputFxButtonHold(&inputFxButtonC, inputFxButtonCHoldIndex);
    } else {
      // Update button colors after release (for short press only)
      updateButtonAppearanceFromState();
    }
    // Short clicks are handled in buttonClicked
  } else if (event.eventComponent == &inputFxButtonD) {
    auto holdDuration =
        juce::Time::currentTimeMillis() - inputFxButtonDMouseDownTime;
    isInputFxButtonDBeingHeld = false;
    repaint();

    if (holdDuration >= holdMs) {
      // Handle hold action for Input FX button D
      handleInputFxButtonHold(&inputFxButtonD, inputFxButtonDHoldIndex);
    } else {
      // Update button colors after release (for short press only)
      updateButtonAppearanceFromState();
    }
    // Short clicks are handled in buttonClicked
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
        if (loopTracks[currentTrack] != nullptr) {
          loopTracks[currentTrack]->flashReset();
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
  }
  // Handle tap tempo button
  else if (event.eventComponent == &tapTempoButton) {
    auto holdDuration =
        juce::Time::currentTimeMillis() - tapTempoButtonMouseDownTime;
    isTapTempoButtonBeingHeld = false;

    repaint();

    // If held long enough, trigger the hold action
    if (holdDuration >= holdMs) {
      handleTapTempoButtonHold();
    }
    // Otherwise it's a regular click (already handled by buttonClicked)
  }
  // Handle metronome button
  else if (event.eventComponent == &metronomeStartStopButton) {
    auto holdDuration =
        juce::Time::currentTimeMillis() - metronomeButtonMouseDownTime;
    isMetronomeButtonBeingHeld = false;

    // Reset color to appropriate state based on track states
    repaint();

    // If held long enough, trigger the hold action
    if (holdDuration >= holdMs) {
      handleMetronomeButtonHold();
    }
  }

  // Update all button colors to reflect the current state
  updateButtonAppearanceFromState();
  repaint();
}

void MainComponent::mouseExit(const juce::MouseEvent& event) {
  if (event.eventComponent == &undoRedoButton && isUndoButtonBeingHeld) {
    // Cancel the long-press if mouse leaves the button
    isUndoButtonBeingHeld = false;
    repaint();
  }
  // Handle Input FX buttons mouseExit
  else if (event.eventComponent == &inputFxButtonA &&
           isInputFxButtonABeingHeld) {
    isInputFxButtonABeingHeld = false;
    // Reset button color
    inputFxButtonA.setColour(
        juce::TextButton::buttonColourId,
        getLookAndFeel().findColour(juce::TextButton::buttonColourId));
    repaint();
  } else if (event.eventComponent == &inputFxButtonB &&
             isInputFxButtonBBeingHeld) {
    isInputFxButtonBBeingHeld = false;
    // Reset button color
    inputFxButtonB.setColour(
        juce::TextButton::buttonColourId,
        getLookAndFeel().findColour(juce::TextButton::buttonColourId));
    repaint();
  } else if (event.eventComponent == &inputFxButtonC &&
             isInputFxButtonCBeingHeld) {
    isInputFxButtonCBeingHeld = false;
    // Reset button color
    inputFxButtonC.setColour(
        juce::TextButton::buttonColourId,
        getLookAndFeel().findColour(juce::TextButton::buttonColourId));
    repaint();
  } else if (event.eventComponent == &inputFxButtonD &&
             isInputFxButtonDBeingHeld) {
    isInputFxButtonDBeingHeld = false;
    // Reset button color
    inputFxButtonD.setColour(
        juce::TextButton::buttonColourId,
        getLookAndFeel().findColour(juce::TextButton::buttonColourId));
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
  } else if (event.eventComponent == &tapTempoButton &&
             isTapTempoButtonBeingHeld) {
    // Cancel the long-press if mouse leaves the button
    isTapTempoButtonBeingHeld = false;

    // Reset color to appropriate state based on track states
    repaint();
  } else if (event.eventComponent == &metronomeStartStopButton &&
             isMetronomeButtonBeingHeld) {
    // Cancel the long-press if mouse leaves the button
    isMetronomeButtonBeingHeld = false;

    // Reset color to appropriate state based on track states
    repaint();
  }
}

//==============================================================================
void MainComponent::createMenuBar() { menuBar.setModel(this); }

juce::StringArray MainComponent::getMenuBarNames() {
  return {"File", "Settings", "Help", "Debug"};
}

juce::PopupMenu MainComponent::getMenuForIndex(int menuIndex,
                                               const juce::String& menuName) {
  juce::PopupMenu menu;

  if (menuIndex == 0)  // File menu
  {
    menu.addItem(SaveProject, "Save Project...");
    menu.addItem(LoadProject, "Load Project...");
    menu.addSeparator();
    menu.addItem(ExportWAV, "Export as WAV...");
#if JUCE_USE_LAME_AUDIO_FORMAT
    menu.addItem(ExportMP3, "Export as MP3...");
#endif
  } else if (menuIndex == 1)  // Settings menu
  {
    menu.addItem(Settings, "Settings...");
  } else if (menuIndex == 2)  // Help menu
  {
    menu.addItem(About, "About VirtualLooper...");
  } else if (menuIndex == 3)  // Debug menu
  {
    menu.addItem(DebugOscillator, "Oscillator");
  }

  return menu;
}

void MainComponent::menuItemSelected(int menuItemID, int topLevelMenuIndex) {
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

    case About: {
#ifndef VL_GIT_COMMIT
  #define VL_GIT_COMMIT "unknown"
#endif
      const juce::String version =
          juce::JUCEApplication::getInstance() != nullptr
              ? juce::JUCEApplication::getInstance()->getApplicationVersion()
              : juce::String(JUCE_APPLICATION_VERSION_STRING);
      juce::AlertWindow::showMessageBoxAsync(
          juce::AlertWindow::InfoIcon, "About VirtualLooper",
          "VirtualLooper v" + version + " (commit " +
              juce::String(VL_GIT_COMMIT) +
              ")\n\nCross-platform multi-track audio looper\n"
              "Built with C++17 and JUCE.\n"
              "Licensed under the MIT License.");
      break;
    }

    case DebugOscillator:
      createOscillatorWindow();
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
      juce::FileBrowserComponent::saveMode |
          juce::FileBrowserComponent::canSelectFiles |
          juce::FileBrowserComponent::warnAboutOverwriting,
      [this, chooser](const juce::FileChooser& fc) {
        auto file = fc.getResult();
        if (file != juce::File{}) {
          if (file.getFileExtension().isEmpty())
            file = file.withFileExtension(".jls");

          auto result = audioEngine.saveProject(file);
          if (result.wasOk()) {
            juce::AlertWindow::showMessageBoxAsync(
                juce::MessageBoxIconType::InfoIcon, "Project Saved",
                "Saved project to:\n" + file.getFullPathName());
          } else {
            juce::AlertWindow::showMessageBoxAsync(
                juce::MessageBoxIconType::WarningIcon, "Save Failed",
                result.getErrorMessage());
          }
        }
        delete chooser;
      });
}

void MainComponent::loadProject() {
  auto* chooser = new juce::FileChooser(
      "Load Project",
      juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
      "*.jls");
  chooser->launchAsync(
      juce::FileBrowserComponent::openMode |
          juce::FileBrowserComponent::canSelectFiles,
      [this, chooser](const juce::FileChooser& fc) {
        auto file = fc.getResult();
        if (file != juce::File{}) {
          juce::String recoveryNotice;
          juce::Result result = juce::Result::ok();
          {
            const juce::ScopedLock sl(deviceManager.getAudioCallbackLock());
            result = audioEngine.loadProject(file, &recoveryNotice);
          }

          if (result.failed()) {
            juce::AlertWindow::showMessageBoxAsync(
                juce::MessageBoxIconType::WarningIcon, "Load Failed",
                result.getErrorMessage());
          } else {
            currentBPM = audioEngine.getBPM();
            metronomeActive = audioEngine.isMetronomeActive();
            metronomeVolume = audioEngine.getMetronomeVolume();

            // Update all loop tracks and UI displays
            for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
              if (loopTracks[i] != nullptr)
                loopTracks[i]->updateFromAudioEngine();
            }

            if (headerComponent != nullptr) headerComponent->updateDisplay();
            repaint();

            if (recoveryNotice.isNotEmpty()) {
              juce::AlertWindow::showMessageBoxAsync(
                  juce::MessageBoxIconType::InfoIcon, "Project Recovered",
                  recoveryNotice);
            }
          }
        }
        delete chooser;
      });
}

void MainComponent::exportAudio(bool isMP3) {
  juce::String pattern = isMP3 ? "*.mp3" : "*.wav";
  juce::String defaultExt = isMP3 ? ".mp3" : ".wav";
  juce::String title = isMP3 ? "Export as MP3" : "Export as WAV";

  auto* chooser = new juce::FileChooser(
      title, juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
      pattern);
  chooser->launchAsync(
      juce::FileBrowserComponent::saveMode |
          juce::FileBrowserComponent::canSelectFiles |
          juce::FileBrowserComponent::warnAboutOverwriting,
      [this, isMP3, defaultExt, chooser](const juce::FileChooser& fc) {
        auto file = fc.getResult();
        if (file != juce::File{}) {
          if (file.getFileExtension().isEmpty())
            file = file.withFileExtension(defaultExt);

          auto result = audioEngine.exportAudio(file, isMP3);
          if (result.wasOk()) {
            juce::AlertWindow::showMessageBoxAsync(
                juce::MessageBoxIconType::InfoIcon, "Export Complete",
                "Exported audio to:\n" + file.getFullPathName());
          } else {
            juce::AlertWindow::showMessageBoxAsync(
                juce::MessageBoxIconType::WarningIcon, "Export Failed",
                result.getErrorMessage());
          }
        }
        delete chooser;
      });
}

void MainComponent::showSettingsWindow() {
  // Bring existing Settings window to front if already open (M25)
  if (settingsDialogWindow != nullptr) {
    settingsDialogWindow->setVisible(true);
    settingsDialogWindow->toFront(true);
    return;
  }

  class OwnedSettingsDialog : public juce::DialogWindow {
   public:
    OwnedSettingsDialog(juce::Component* content,
                        std::function<void()> onClose)
        : juce::DialogWindow("Settings", Theme::Colors::bgBase, true, true),
          closeCallback(std::move(onClose)) {
      setContentOwned(content, true);
      setResizable(true, true);
      setUsingNativeTitleBar(false);
    }

    void closeButtonPressed() override {
      if (closeCallback)
        closeCallback();
    }

   private:
    std::function<void()> closeCallback;
  };

  auto* settingsContent = new SettingsWindow(
      settingsManager,
      audioEngine,
      deviceManager,
      *keybindingManager,
      menuState,
      [this]() { return isAnyTrackRecording(); },
      &midiMapper,
      midiInputManager.get());

  juce::Component::SafePointer<MainComponent> safeThis(this);
  settingsDialogWindow = std::make_unique<OwnedSettingsDialog>(
      settingsContent,
      [safeThis]() {
        if (safeThis == nullptr)
          return;
        if (auto* sw = dynamic_cast<SettingsWindow*>(
                safeThis->settingsDialogWindow != nullptr
                    ? safeThis->settingsDialogWindow->getContentComponent()
                    : nullptr)) {
          sw->applySettings();
        }
        safeThis->applySettings();
        safeThis->settingsDialogWindow.reset();
      });

  settingsDialogWindow->centreWithSize(760, 580);
  settingsDialogWindow->setVisible(true);
  settingsDialogWindow->toFront(true);
}

void MainComponent::applySettings() {
  // Part A: Never overwrite live session BPM, metronome, or volume settings!
  // Defaults are applied only at app startup and when creating a new session.
  lookAndFeel.updateTheme();

  if (inputController != nullptr)
    inputController->setHoldTime(settingsManager.getButtonHoldDuration());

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
      if (loopTracks[i] != nullptr) {
        // Update selected state (only one track can be selected at a time)
        loopTracks[i]->setSelected(i == trackIndex);

        // Update blinking state (all non-selected tracks should blink in edit
        // mode)
        loopTracks[i]->setBlinkingFX(i != trackIndex);

        // Update effect active state
        bool effectActive = audioEngine.isNamedEffectEnabled(currentEffect, i);
        loopTracks[i]->setEffectActive(effectActive);

        // IMPROVED CHECK: Verify track parameters actually differ from master
        bool trulyHasCustomParams = false;
        if (menuState.hasTrackSpecificParams(i, currentEffect)) {
          trulyHasCustomParams =
              menuState.paramsActuallyDifferFromMaster(i, currentEffect);
        }

        // Update custom parameters state
        loopTracks[i]->setHasCustomParams(trulyHasCustomParams);
      }
    }

    // Update value knob to show current track's parameter value
    if (!currentEffect.isEmpty() && trackIndex >= 0) {
      auto paramInfo = menuState.getCurrentParameterInfo();
      if (!paramInfo.label.isEmpty()) {
        // Get the normalized value for this track's parameter
        float normalizedValue = menuState.getEffectParams(currentEffect, false)
                                    .params[menuState.currentParamIndex];

        // Update value knob to show the correct parameter value
        if (headerComponent)
          headerComponent->setNavValue(normalizedValue,
                                       juce::dontSendNotification);
      }
    }
  }

  // Update UI to reflect the change
  if (headerComponent) headerComponent->updateDisplay();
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
    if (loopTracks[i] != nullptr) {
      // Only make it blink if the track has this effect enabled
      juce::String currentEffect = menuState.getCurrentEffectName();
      bool effectActive = !currentEffect.isEmpty() &&
                          audioEngine.isNamedEffectEnabled(currentEffect, i);

      loopTracks[i]->setBlinkingFX(enable && effectActive);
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
    // We're switching from edit mode to selection mode - reset track selection
    menuState.setCurrentEditingTrack(-1);
  }

  // Make sure we update UI for all tracks
  for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
    if (loopTracks[i] != nullptr) {
      // Clear any existing selection when entering edit mode
      if (!wasInEditMode) {
        menuState.setCurrentEditingTrack(-1);
      }

      // Force blinking state update
      bool shouldBlink = !wasInEditMode && trackEffectEditMode[effectName];
      loopTracks[i]->setBlinkingFX(shouldBlink);
      loopTracks[i]->setCompatible(true);  // All tracks compatible in edit mode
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
      if (audioEngine.isTrackPlaying(i) || audioEngine.isTrackRecording(i) ||
          audioEngine.isTrackOverdubbing(i)) {
        // Stop recording/overdubbing BEFORE stopping playback so undo history
        // is preserved cleanly.
        audioEngine.stopRecording(i);
        audioEngine.stopPlayback(i);

        // Update LoopTrackComponent state
        if (loopTracks[i] != nullptr) {
          loopTracks[i]->updateFromAudioEngine();
        }
      }
    }
  }
  // If no track is active but at least one track has content, start all tracks
  // with content
  else if (anyTrackHasContent) {
    for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
      if (audioEngine.hasContent(i) && !audioEngine.isTrackPlaying(i)) {
        audioEngine.startPlayback(i);

        // Update LoopTrackComponent state
        if (loopTracks[i] != nullptr) {
          loopTracks[i]->updateFromAudioEngine();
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
    // One or more tracks are playing - filled accent (success)
    allStartStopButton.setColour(juce::TextButton::buttonColourId,
                                 Theme::Colors::success);
  } else if (anyTrackHasContent) {
    // No tracks playing, but at least one has content - info accent
    allStartStopButton.setColour(juce::TextButton::buttonColourId,
                                 Theme::Colors::info.withAlpha(0.85f));
  } else {
    // All tracks are empty - default raised surface
    allStartStopButton.setColour(juce::TextButton::buttonColourId,
                                 Theme::Colors::bgPanelRaised);
  }
}

void MainComponent::handleAllStartStopButtonHold() {
  // Ask for confirmation before clearing all tracks
  juce::Component::SafePointer<MainComponent> safeThis(this);
  juce::NativeMessageBox::showOkCancelBox(
      juce::AlertWindow::WarningIcon, "Clear All Tracks",
      "Are you sure you want to clear all loop tracks? This action cannot be "
      "undone.",
      nullptr, juce::ModalCallbackFunction::create([safeThis](int result) {
        if (result == 1 && safeThis != nullptr)  // 'OK' was clicked
        {
          // Clear all tracks
          for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
            safeThis->audioEngine.clearTrack(i);

            // Update LoopTrackComponent to reflect the change
            if (safeThis->loopTracks[i] != nullptr) {
              safeThis->loopTracks[i]->updateFromAudioEngine();
            }
          }

          // Show a brief flash confirmation
          safeThis->allStartStopButton.setColour(
              juce::TextButton::buttonColourId,
              juce::Colours::red.brighter(0.3f));

          // Schedule a reset of the button color after a short delay
          juce::Timer::callAfterDelay(300, [safeThis]() {
            if (safeThis != nullptr) {
              safeThis->updateAllStartStopButtonColor();
              safeThis->repaint();
            }
          });
        }
      }));
}

//==============================================================================
// ApplicationCommandTarget implementation
juce::ApplicationCommandTarget* MainComponent::getNextCommandTarget() {
  return nullptr;  // Return parent component if applicable
}

void MainComponent::getAllCommands(juce::Array<juce::CommandID>& commands) {
  // Add main component commands
  // commands.add(KeybindingManager::inputEdit);
  // commands.add(KeybindingManager::trackEdit);
  // commands.add(KeybindingManager::menuButton);
  // Add more commands as needed
}

void MainComponent::getCommandInfo(juce::CommandID commandID,
                                   juce::ApplicationCommandInfo& result) {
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
    const juce::ApplicationCommandTarget::InvocationInfo& info) {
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
  // A2: Clear all active/held keys without firing release or hold actions
  clearAllHeldKeys();
}

void MainComponent::clearAllHeldKeys() {
  if (inputController != nullptr) inputController->clearPressedKeys();
  for (auto& track : loopTracks) {
    if (track != nullptr) track->clearHeldKeys();
  }
}

void MainComponent::toggleStartStopAll() { handleAllStartStopButton(); }

void MainComponent::toggleMetronome() {
  const bool next = !audioEngine.isMetronomeActive();
  audioEngine.setMetronomeActive(next);
  menuState.setSettingValue("metronome_enabled", next ? 1.0f : 0.0f);
  if (headerComponent) headerComponent->updateDisplay();
}

void MainComponent::triggerPanic() {
  for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
    audioEngine.stopRecording(i);
    audioEngine.stopPlayback(i);
    if (loopTracks[i] != nullptr) loopTracks[i]->updateFromAudioEngine();
  }
  // Turn off all input effects and reset active track effects
  for (const auto& fx : menuState.inputEffects) {
    audioEngine.enableNamedEffect(fx, false);
  }
  for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
    for (const auto& fx : menuState.getCombinedTrackEffects()) {
      audioEngine.enableTrackEffect(i, fx, false);
    }
  }
  updateEffectControls();
  updateAllStartStopButtonColor();
  if (headerComponent) headerComponent->updateDisplay("PANIC: All stopped, FX off");
}

void MainComponent::saveCurrentProject() {
  clearAllHeldKeys();
  saveProject();
}

void MainComponent::saveProjectAs() {
  clearAllHeldKeys();
  saveProject();
}

void MainComponent::openProjectDialog() {
  clearAllHeldKeys();
  loadProject();
}

void MainComponent::undoLastAction() {
  for (int i = NUM_LOOP_TRACKS - 1; i >= 0; --i) {
    if (audioEngine.canUndoTrack(i)) {
      audioEngine.undoLastOverdub(i);
      if (loopTracks[i] != nullptr) loopTracks[i]->updateFromAudioEngine();
      return;
    }
  }
}

void MainComponent::redoLastAction() {
  // Multi-level redo arrives with Plan 03 Part B
  if (headerComponent) headerComponent->updateDisplay("Redo requires undo history (Plan 03 B)");
}

void MainComponent::toggleTrackMute(int trackIndex) {
  if (trackIndex < 0 || trackIndex >= NUM_LOOP_TRACKS) return;
  const bool nextMuted = !audioEngine.isTrackMute(trackIndex);
  audioEngine.setTrackMute(trackIndex, nextMuted);
  if (loopTracks[trackIndex] != nullptr)
    loopTracks[trackIndex]->updateFromAudioEngine();
}

void MainComponent::selectNextTrack() {
  selectedTrackIndex = (selectedTrackIndex + 1) % NUM_LOOP_TRACKS;
  if (headerComponent != nullptr)
    headerComponent->updateDisplay("Selected Track " +
                                   juce::String(selectedTrackIndex + 1));
}

void MainComponent::selectPrevTrack() {
  selectedTrackIndex =
      (selectedTrackIndex + NUM_LOOP_TRACKS - 1) % NUM_LOOP_TRACKS;
  if (headerComponent != nullptr)
    headerComponent->updateDisplay("Selected Track " +
                                   juce::String(selectedTrackIndex + 1));
}

void MainComponent::processMidiEvents() {
  const double nowMs = juce::Time::getMillisecondCounterHiRes();
  midiMapper.pollLearn(nowMs);

  // Drain discrete MIDI actions
  VirtualLooper::MidiActionEvent ev;
  while (midiMapper.popActionEvent(ev)) {
    using VirtualLooper::ActionId;
    int targetTrack = ev.index;
    switch (ev.action) {
      case ActionId::SelectNextTrack:
        if (ev.isPress) selectNextTrack();
        break;
      case ActionId::SelectPrevTrack:
        if (ev.isPress) selectPrevTrack();
        break;
      case ActionId::SelectedTrackRecordPlay:
        targetTrack = selectedTrackIndex;
        if (ev.isPress && loopTracks[targetTrack] != nullptr)
          loopTracks[targetTrack]->triggerRecordPlay();
        break;
      case ActionId::SelectedTrackStop:
        targetTrack = selectedTrackIndex;
        if (ev.isPress) {
          audioEngine.stopRecording(targetTrack);
          audioEngine.stopPlayback(targetTrack);
          if (loopTracks[targetTrack] != nullptr)
            loopTracks[targetTrack]->updateFromAudioEngine();
        }
        break;
      case ActionId::SelectedTrackMute:
        if (ev.isPress) toggleTrackMute(selectedTrackIndex);
        break;
      case ActionId::SelectedTrackUndo:
        if (ev.isPress) audioEngine.undoLastOverdub(selectedTrackIndex);
        break;
      case ActionId::SelectedTrackClear:
        if (ev.isPress) audioEngine.clearTrack(selectedTrackIndex);
        break;
      case ActionId::TrackRecordPlay:
        if (ev.isPress && targetTrack >= 0 && targetTrack < NUM_LOOP_TRACKS &&
            loopTracks[targetTrack] != nullptr)
          loopTracks[targetTrack]->triggerRecordPlay();
        break;
      case ActionId::TrackStop:
        if (ev.isPress && targetTrack >= 0 && targetTrack < NUM_LOOP_TRACKS) {
          audioEngine.stopRecording(targetTrack);
          audioEngine.stopPlayback(targetTrack);
          if (loopTracks[targetTrack] != nullptr)
            loopTracks[targetTrack]->updateFromAudioEngine();
        }
        break;
      case ActionId::TrackClear:
        if (ev.isPress && targetTrack >= 0 && targetTrack < NUM_LOOP_TRACKS)
          audioEngine.clearTrack(targetTrack);
        break;
      case ActionId::TrackUndo:
        if (ev.isPress && targetTrack >= 0 && targetTrack < NUM_LOOP_TRACKS)
          audioEngine.undoLastOverdub(targetTrack);
        break;
      default:
        if (inputController != nullptr) {
          inputController->dispatch(
              {ev.action, ev.index,
               ev.isPress ? VirtualLooper::LooperAction::Phase::Press
                          : VirtualLooper::LooperAction::Phase::Release});
        }
        break;
    }
  }

  // Drain parameter updates (already rate-limited by onUiTick ~20 Hz)
  VirtualLooper::MidiParamEvent pev;
  while (midiMapper.popParamEvent(pev)) {
    if (pev.blockedByTakeover) continue;
    using VirtualLooper::ParamTargetKind;
    switch (pev.targetKind) {
      case ParamTargetKind::MainVolume:
        audioEngine.setMainVolume(pev.normalisedValue);
        break;
      case ParamTargetKind::InputGain:
        audioEngine.setInputGain(pev.normalisedValue);
        break;
      case ParamTargetKind::TrackVolume:
        if (pev.trackIndex >= 0 && pev.trackIndex < NUM_LOOP_TRACKS)
          audioEngine.setTrackVolume(pev.trackIndex, pev.normalisedValue);
        break;
      case ParamTargetKind::TrackPan:
        if (pev.trackIndex >= 0 && pev.trackIndex < NUM_LOOP_TRACKS)
          audioEngine.setTrackPan(pev.trackIndex,
                                  pev.normalisedValue * 2.0f - 1.0f);
        break;
      default:
        break;
    }
  }

  // Send LED feedback only when track states change
  if (midiInputManager != nullptr) {
    auto* out = midiInputManager->getActiveOutput();
    for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
      const auto st =
          audioEngine.getPublishedTrackState(i).state.load(
              std::memory_order_relaxed);
      midiFeedback.updateTrackState(out, i, st);
    }
    midiInputManager->updateClockOutBpm(audioEngine.getBPM());
  }
}

void MainComponent::handleFxSlotAction(bool isInputFx, int slotIndex,
                                       bool isKeyDown) {
  if (slotIndex < 0 || slotIndex >= 4) return;
  // Toggle on press for immediate response (H22)
  if (!isKeyDown) return;
  activateFxButtonSlot(isInputFx, slotIndex, false);
}

void MainComponent::activateFxButtonSlot(bool isInputFx, int slotIndex,
                                         bool isHold) {
  if (slotIndex < 0 || slotIndex >= 4) return;

  const auto effectList = isInputFx ? menuState.inputEffects
                                    : menuState.getCombinedTrackEffects();
  const juce::String boundName =
      isInputFx ? settingsManager.getInputFxButtonBindingName(slotIndex, isHold)
                : settingsManager.getTrackFxButtonBindingName(slotIndex, isHold);
  const int resolvedIndex =
      SettingsManager::resolveEffectIndex(boundName, effectList);
  if (resolvedIndex < 0) return;

  // M4: Compare resolved effect index against currentEffectIndex, NOT slot index
  const bool inTargetMenu =
      isInputFx
          ? (menuState.currentMode == MenuStateManager::MenuMode::InputFxList ||
             menuState.currentMode == MenuStateManager::MenuMode::InputFxEdit ||
             menuState.currentMode ==
                 MenuStateManager::MenuMode::InputFxParamValue)
          : (menuState.currentMode == MenuStateManager::MenuMode::TrackFxList ||
             menuState.currentMode == MenuStateManager::MenuMode::TrackFxEdit ||
             menuState.currentMode ==
                 MenuStateManager::MenuMode::TrackFxParamValue);
  if (inTargetMenu && menuState.currentEffectIndex == resolvedIndex) {
    // Already showing this effect: toggle it on/off on short press
    if (!isHold) {
      if (isInputFx) {
        audioEngine.enableNamedEffect(
            boundName, !audioEngine.isNamedEffectEnabled(boundName));
      } else {
        toggleTrackEffectEditMode(boundName);
        updateTrackCompatibilityForCurrentEffect();
      }
      updateEffectControls();
      updateButtonAppearanceFromState();
      repaint();
    }
    return;
  }

  menuState.currentMode = isInputFx ? MenuStateManager::MenuMode::InputFxList
                                    : MenuStateManager::MenuMode::TrackFxList;
  menuState.currentEffectIndex = resolvedIndex;
  menuState.enterEffectEdit();

  if (isInputFx) {
    menuState.scrollEffectCallback = [this]() { updateEffectControls(); };
  } else {
    menuState.scrollEffectCallback = [this]() {
      juce::String currentEffect = menuState.getCurrentEffectName();
      if (!currentEffect.isEmpty())
        trackEffectSelectionMode[currentEffect] = true;
      updateEffectControls();
      updateTrackCompatibilityForCurrentEffect();
    };
    if (!boundName.isEmpty()) trackEffectSelectionMode[boundName] = true;
    updateTrackCompatibilityForCurrentEffect();
    statusChanged = true;
  }

  updateEffectControls();
  if (headerComponent) headerComponent->updateDisplay();

  juce::Button* btn = nullptr;
  if (isInputFx) {
    juce::Button* btns[4] = {&inputFxButtonA, &inputFxButtonB, &inputFxButtonC,
                             &inputFxButtonD};
    btn = btns[slotIndex];
  } else {
    juce::Button* btns[4] = {&trackFxButtonA, &trackFxButtonB, &trackFxButtonC,
                             &trackFxButtonD};
    btn = btns[slotIndex];
  }
  if (btn != nullptr) {
    btn->setColour(juce::TextButton::buttonColourId,
                   isHold ? Theme::Colors::accentAlt : Theme::Colors::accent);
  }

  juce::Component::SafePointer<MainComponent> safeThis(this);
  juce::Timer::callAfterDelay(10, [safeThis]() {
    if (safeThis != nullptr) {
      safeThis->updateButtonAppearanceFromState();
      safeThis->repaint();
    }
  });
}

void MainComponent::showShortcutsOverview() {
  clearAllHeldKeys();
  if (keybindingManager == nullptr) return;

  juce::Array<juce::CommandID> commands;
  KeybindingManager::collectAllCommandIDs(commands);

  juce::String body;
  for (auto cmd : commands) {
    const auto cmdId = static_cast<KeybindingManager::CommandIDs>(cmd);
    body << KeybindingManager::getCommandName(cmdId) << ":  "
         << keybindingManager->getShortcutDescription(cmdId) << "\n";
  }

  juce::AlertWindow::showMessageBoxAsync(
      juce::AlertWindow::InfoIcon, "Keyboard Shortcuts (F12)", body, "Close",
      this);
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
    if (mainParamIndex < effectInfo.parameters.size()) {
      auto paramInfo = effectInfo.parameters[mainParamIndex];

      // Choose the correct knob based on which effect type we're editing
      float finalKnobValue = normalizedValue;

      // For enum parameters, we need to convert between index and normalized
      // value
      if (paramInfo.type == MenuStateManager::ParamType::Enum) {
        int numOptions = paramInfo.enumValues.size();
        if (numOptions > 1) {
          int enumIndex = static_cast<int>(normalizedValue);
          enumIndex = juce::jlimit(0, numOptions - 1, enumIndex);
          finalKnobValue = static_cast<float>(enumIndex) / (numOptions - 1);
        } else {
          finalKnobValue = 0.0f;
        }
      }
      // For boolean parameters, simply use 0 or 1
      else if (paramInfo.type == MenuStateManager::ParamType::Boolean) {
        finalKnobValue = (normalizedValue >= 0.5f ? 1.0f : 0.0f);
      }

      if (headerComponent)
        headerComponent->updateMainParameterKnob(effectName, isInputFX,
                                                 finalKnobValue);
    }
  }
}

// Add these handler implementations for volume controls
// Volume handlers moved to InputController

// Implement the handleTapTempo method
void MainComponent::handleTapTempo() {
  juce::int64 currentTime = juce::Time::currentTimeMillis();

  // Check if we've timed out since the last tap
  if (lastTapTime > 0 && (currentTime - lastTapTime) > tapTempoTimeoutMs) {
    // Timeout occurred, reset tap history
    tapTimes.clear();
    juce::Logger::writeToLog("Tap tempo sequence reset due to timeout");
  }

  // Store this tap time
  tapTimes.push_back(currentTime);
  lastTapTime = currentTime;

  // Provide visual feedback
  tapTempoButton.setColour(juce::TextButton::buttonColourId,
                           Theme::Colors::warn);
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

    // Use all taps, starting from the second one
    // This captures all intervals for a more accurate average
    for (int i = 1; i < tapTimes.size(); ++i) {
      totalInterval += (tapTimes[i] - tapTimes[i - 1]);
      intervalCount++;
    }

    if (intervalCount > 0) {
      double averageIntervalMs = totalInterval / intervalCount;

      // Calculate BPM (beats per minute)
      // BPM = (60 seconds * 1000 milliseconds) / average interval in ms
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
      // set BPM in menumanager
      int bpm = audioEngine.getBPM();
      // Assuming BPM range is 60-300 in menu.json
      float normalizedBPM = (float)(bpm - 60) / (300.0f - 60.0f);
      menuState.setSettingValue("tempo", normalizedBPM);

      // Don't clear tap history - allow continuous refinement
      // Only clear if we've reached a high number of taps to prevent overflow
      if (tapTimes.size() > 20) {
        // Keep only the last 10 taps for efficiency
        std::vector<juce::int64> recentTaps(tapTimes.end() - 10,
                                            tapTimes.end());
        tapTimes = recentTaps;
        juce::Logger::writeToLog("Limiting tap history to last 10 taps");
      }
    }
  } else {
    // Not enough taps yet, show how many more are needed
    int tapsLeft = minTapsRequired - static_cast<int>(tapTimes.size());
    if (headerComponent)
      headerComponent->updateDisplay("Tap tempo: " + juce::String(tapsLeft) +
                                     " more tap" + (tapsLeft > 1 ? "s" : "") +
                                     "...");
  }
}

// Implement the roundToStandardBPM method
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

void MainComponent::handleInputFxButtonClick(juce::Button* button,
                                             int /*effectIndex*/) {
  int slotIndex = -1;
  if (button == &inputFxButtonA)
    slotIndex = 0;
  else if (button == &inputFxButtonB)
    slotIndex = 1;
  else if (button == &inputFxButtonC)
    slotIndex = 2;
  else if (button == &inputFxButtonD)
    slotIndex = 3;
  if (slotIndex >= 0) activateFxButtonSlot(true, slotIndex, false);
}

void MainComponent::handleInputFxButtonHold(juce::Button* button,
                                            int /*effectIndex*/) {
  int slotIndex = -1;
  if (button == &inputFxButtonA)
    slotIndex = 0;
  else if (button == &inputFxButtonB)
    slotIndex = 1;
  else if (button == &inputFxButtonC)
    slotIndex = 2;
  else if (button == &inputFxButtonD)
    slotIndex = 3;
  if (slotIndex >= 0) activateFxButtonSlot(true, slotIndex, true);
}

void MainComponent::handleTrackFxButtonClick(juce::Button* button,
                                             int /*effectIndex*/) {
  int slotIndex = -1;
  if (button == &trackFxButtonA)
    slotIndex = 0;
  else if (button == &trackFxButtonB)
    slotIndex = 1;
  else if (button == &trackFxButtonC)
    slotIndex = 2;
  else if (button == &trackFxButtonD)
    slotIndex = 3;
  if (slotIndex >= 0) activateFxButtonSlot(false, slotIndex, false);
}

void MainComponent::handleTrackFxButtonHold(juce::Button* button,
                                            int /*effectIndex*/) {
  int slotIndex = -1;
  if (button == &trackFxButtonA)
    slotIndex = 0;
  else if (button == &trackFxButtonB)
    slotIndex = 1;
  else if (button == &trackFxButtonC)
    slotIndex = 2;
  else if (button == &trackFxButtonD)
    slotIndex = 3;
  if (slotIndex >= 0) activateFxButtonSlot(false, slotIndex, true);
}

juce::String MainComponent::getInputEffectNameForIndex(int index) const {
  if (index >= 0 && index < menuState.inputEffects.size()) {
    return menuState.inputEffects[index];
  }
  return {};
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
  // Modern palette mapping (replaces old red/purple/dark-blue scheme).
  juce::Colour baseButtonColor = Theme::Colors::bgPanelRaised;
  juce::Colour redActiveColor = Theme::Colors::accent;
  juce::Colour purpleActiveColor = Theme::Colors::accentAlt;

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
    // Resolve button indices (0-3 click, 4-7 hold) by stored effect name (M27)
    juce::String boundName;
    if (index >= 0 && index < 4) {
      boundName = settingsManager.getInputFxButtonBindingName(index, false);
    } else if (index >= 4 && index < 8) {
      boundName = settingsManager.getInputFxButtonBindingName(index - 4, true);
    } else {
      return juce::String("No Effect");
    }

    const int resolved =
        SettingsManager::resolveEffectIndex(boundName, menuState.inputEffects);
    if (resolved >= 0)
      return menuState.inputEffects[resolved];
    return juce::String("No Effect");
  };
  auto getTrackEffectNameForIndexLocal = [this](int index) {
    // Resolve button indices (0-3 click, 4-7 hold) by stored effect name (M27)
    juce::String boundName;
    if (index >= 0 && index < 4) {
      boundName = settingsManager.getTrackFxButtonBindingName(index, false);
    } else if (index >= 4 && index < 8) {
      boundName = settingsManager.getTrackFxButtonBindingName(index - 4, true);
    } else {
      return juce::String("No Effect");
    }

    auto trackEffects = menuState.getCombinedTrackEffects();
    const int resolved =
        SettingsManager::resolveEffectIndex(boundName, trackEffects);
    if (resolved >= 0)
      return trackEffects[resolved];
    return juce::String("No Effect");
  };
  // Helper lambda to set button color based on effect state, including diagonal
  // split for dual active effects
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

    // Check if this button represents the currently selected effect in the menu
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
      if (&button == &inputFxButtonA)
        isBeingHeld = isInputFxButtonABeingHeld;
      else if (&button == &inputFxButtonB)
        isBeingHeld = isInputFxButtonBBeingHeld;
      else if (&button == &inputFxButtonC)
        isBeingHeld = isInputFxButtonCBeingHeld;
      else if (&button == &inputFxButtonD)
        isBeingHeld = isInputFxButtonDBeingHeld;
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
      buttonColor = Theme::Colors::accentAlt;
      button.setColour(juce::TextButton::buttonColourId, buttonColor);

      // Reset any custom lookAndFeel when being held
      if (splitLookAndFeels.find(&button) != splitLookAndFeels.end()) {
        button.setLookAndFeel(nullptr);
        splitLookAndFeels.erase(&button);
      }
      return;
    }

    // For clicked effects that are active in current menu, show accent
    if (isCurrentlySelected) {
      if (currentEffect == clickEffectName) {
        buttonColor = Theme::Colors::accent;
        button.setColour(juce::TextButton::buttonColourId, buttonColor);

        // Reset any custom lookAndFeel when selected
        if (splitLookAndFeels.find(&button) != splitLookAndFeels.end()) {
          button.setLookAndFeel(nullptr);
          splitLookAndFeels.erase(&button);
        }
        return;
      } else if (currentEffect == holdEffectName) {
        buttonColor = Theme::Colors::accentAlt;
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

  // Apply colors to all buttons
  setButtonColor(inputFxButtonA, inputFxButtonAIndex, inputFxButtonAHoldIndex,
                 true);
  setButtonColor(inputFxButtonB, inputFxButtonBIndex, inputFxButtonBHoldIndex,
                 true);
  setButtonColor(inputFxButtonC, inputFxButtonCIndex, inputFxButtonCHoldIndex,
                 true);
  setButtonColor(inputFxButtonD, inputFxButtonDIndex, inputFxButtonDHoldIndex,
                 true);

  setButtonColor(trackFxButtonA, trackFxButtonAIndex, trackFxButtonAHoldIndex,
                 false);
  setButtonColor(trackFxButtonB, trackFxButtonBIndex, trackFxButtonBHoldIndex,
                 false);
  setButtonColor(trackFxButtonC, trackFxButtonCIndex, trackFxButtonCHoldIndex,
                 false);
  setButtonColor(trackFxButtonD, trackFxButtonDIndex, trackFxButtonDHoldIndex,
                 false);

  // Update tap tempo button appearance
  if (menuState.currentMode == MenuStateManager::MenuMode::SettingsValue &&
      menuState.currentSettingsCategoryIndex >= 0 &&
      menuState.currentSettingsCategoryIndex <
          menuState.settingsCategories.size()) {
    const auto& category =
        menuState.settingsCategories[menuState.currentSettingsCategoryIndex];
    if (category.key == "basic" && menuState.currentSettingsIndex >= 0 &&
        menuState.currentSettingsIndex < category.settings.size() &&
        category.settings[menuState.currentSettingsIndex].parameterID ==
            "tempo") {
      // If we're editing the tempo value, highlight the tap tempo button
      tapTempoButton.setColour(juce::TextButton::buttonColourId,
                               Theme::Colors::warn.darker(0.2f));
    } else {
      tapTempoButton.setColour(juce::TextButton::buttonColourId,
                               Theme::Colors::bgPanelRaised);
    }
  } else {
    tapTempoButton.setColour(juce::TextButton::buttonColourId,
                             Theme::Colors::bgPanelRaised);
  }

  // Update metronome button appearance
  updateMetronomeButtonColor();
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
  updateMetronomeButtonColor();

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
    audioEngine.setBPM(normalizedValue);
    bpmLabel.setText(juce::String(normalizedValue), juce::dontSendNotification);
    bool anyTrackHasContent = false;
    for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
      if (audioEngine.hasContent(i)) {
        anyTrackHasContent = true;
        break;
      }
    }
    bpmLabel.setTooltip(anyTrackHasContent ? "Loops keep their original tempo"
                                           : juce::String());
  } else if (settingID == "input_gain") {
    audioEngine.setInputGain(normalizedValue);
    if (headerComponent)
      headerComponent->setInputVolume(normalizedValue,
                                      juce::dontSendNotification);
  } else if (settingID == "main_volume") {
    audioEngine.setMainVolume(normalizedValue);
    if (headerComponent)
      headerComponent->setOutputVolume(normalizedValue,
                                       juce::dontSendNotification);
  } else if (settingID == "input_route") {
    audioEngine.setInputRouteVolume(normalizedValue);
    if (headerComponent)
      headerComponent->setInputRouteVolume(normalizedValue,
                                           juce::dontSendNotification);
  }

  // Track Settings
  else if (settingID == "track_volume") {
    if (trackIndex >= 0 && trackIndex < NUM_LOOP_TRACKS) {
      audioEngine.setTrackVolume(trackIndex, normalizedValue);
      loopTracks[trackIndex]->setVolumeSliderValue(normalizedValue, false);
    } else
      for (int i = 0; i < NUM_LOOP_TRACKS; ++i)
        if (!menu.settingActuallyDiffersFromMaster(i, "track_volume")) {
          audioEngine.setTrackVolume(i, normalizedValue);
          loopTracks[i]->setVolumeSliderValue(normalizedValue, false);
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
      loopTracks[trackIndex]->setHasCustomSettings(
          menu.settingActuallyDiffersFromMaster(trackIndex, "track_pan"));
    } else
      for (int i = 0; i < NUM_LOOP_TRACKS; ++i)
        if (!menu.settingActuallyDiffersFromMaster(i, "track_pan")) {
          audioEngine.setTrackPan(i, normalizedValue);
          loopTracks[i]->setHasCustomSettings(
              menu.settingActuallyDiffersFromMaster(i, "track_pan"));
        }
  } else if (settingID == "track_playback_speed") {
    int speed = static_cast<int>(normalizedValue);
    if (trackIndex >= 0 && trackIndex < NUM_LOOP_TRACKS) {
      audioEngine.setTrackPlaybackStretch(trackIndex, speed);
      loopTracks[trackIndex]->setHasCustomSettings(
          menu.settingActuallyDiffersFromMaster(trackIndex,
                                                "track_playback_speed"));
    } else
      for (int i = 0; i < NUM_LOOP_TRACKS; ++i)
        if (!menu.settingActuallyDiffersFromMaster(i, "track_playback_speed")) {
          audioEngine.setTrackPlaybackStretch(i, speed);
          loopTracks[i]->setHasCustomSettings(
              menu.settingActuallyDiffersFromMaster(i, "track_playback_speed"));
        }
  } else if (settingID == "track_reverse") {
    bool isForward = normalizedValue <= 0.5f;
    if (trackIndex >= 0 && trackIndex < NUM_LOOP_TRACKS) {
      audioEngine.setTrackPlaybackDirection(trackIndex, isForward);
      loopTracks[trackIndex]->setHasCustomSettings(
          menu.settingActuallyDiffersFromMaster(trackIndex, "track_reverse"));
    } else {
      for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
        DBG("track " + juce::String(i) +
            " reverse: " + (isForward ? "forward" : "reverse"));
        if (!menu.settingActuallyDiffersFromMaster(i, "track_reverse")) {
          audioEngine.setTrackPlaybackDirection(i, isForward);
          loopTracks[i]->setHasCustomSettings(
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
        loopTracks[trackIndex]->setBeatsLength(beats);
      }
    } else {
      for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
        DBG("track " + juce::String(i) + " beats len: " + juce::String(beats));
        if (!menu.settingActuallyDiffersFromMaster(i, "track_beats")) {
          // Only update if track is empty and not overridden
          if (loopTracks[i] && audioEngine.hasContent(i) == false) {
            audioEngine.setTrackLoopLength(i, beats);
            loopTracks[i]->setBeatsLength(beats);
          }
        }
      }
    }
  }

  // Add any other settings here...

  if (headerComponent) headerComponent->updateDisplay();
}

void MainComponent::handleTapTempoButtonHold() {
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
    // Select the basic category
    menu.currentSettingsCategoryIndex = basicCategoryIndex;

    // Enter the basic category
    menu.currentMode = MenuStateManager::MenuMode::SettingsList;

    // Find the index of the tempo setting
    int tempoSettingIndex = -1;
    const auto& basicCategory = menu.settingsCategories[basicCategoryIndex];

    for (int i = 0; i < basicCategory.settings.size(); ++i) {
      if (basicCategory.settings[i].parameterID == "tempo") {
        tempoSettingIndex = i;
        break;
      }
    }

    if (tempoSettingIndex >= 0) {
      // Select the tempo setting
      menu.currentSettingsIndex = tempoSettingIndex;

      // Enter the tempo value edit mode
      menu.currentMode = MenuStateManager::MenuMode::SettingsValue;

      // Update the display
      if (headerComponent) headerComponent->updateDisplay();

      // Set button color to orange
      if (headerComponent)
        headerComponent->setMenuButtonColor(juce::Colours::orange.darker());

      // Update all other UI elements after the navigation
      updateEffectControls();
    }
  }

  juce::Logger::writeToLog("Tap Tempo Button HELD - Direct tempo edit access");
}

void MainComponent::handleMetronomeButtonHold() {
  // Navigate to the basic settings category
  auto& menu = menuState;

  // Set to settings categories mode
  menu.currentMode = MenuStateManager::MenuMode::SettingsCategories;

  // Find the index of the basic settings category
  int basicCategoryIndex = -1;
  for (int i = 0; i < static_cast<int>(menu.settingsCategories.size()); ++i) {
    if (menu.settingsCategories[i].key == "basic") {
      basicCategoryIndex = i;
      break;
    }
  }

  if (basicCategoryIndex >= 0) {
    // Select the basic category
    menu.currentSettingsCategoryIndex = basicCategoryIndex;

    // Enter the basic category
    menu.currentMode = MenuStateManager::MenuMode::SettingsList;

    // Find the index of the metronome_volume setting
    int volumeSettingIndex = -1;
    const auto& basicCategory = menu.settingsCategories[basicCategoryIndex];

    for (int i = 0; i < static_cast<int>(basicCategory.settings.size()); ++i) {
      if (basicCategory.settings[i].parameterID == "metronome_volume") {
        volumeSettingIndex = i;
        break;
      }
    }

    if (volumeSettingIndex >= 0) {
      // Select the metronome_volume setting
      menu.currentSettingsIndex = volumeSettingIndex;

      // Enter the value edit mode
      menu.currentMode = MenuStateManager::MenuMode::SettingsValue;

      // Update the display
      if (headerComponent) headerComponent->updateDisplay();

      // Set button color to orange
      if (headerComponent)
        headerComponent->setMenuButtonColor(juce::Colours::orange.darker());

      // Update all other UI elements after the navigation
      updateEffectControls();
    }
  }

  juce::Logger::writeToLog(
      "Metronome Button HELD - Direct metronome volume edit access");
}

void MainComponent::updateMetronomeButtonColor() {
  bool isActive = audioEngine.isMetronomeActive();

  if (isActive) {
    // Active - use success accent
    metronomeStartStopButton.setColour(juce::TextButton::buttonColourId,
                                       Theme::Colors::success.darker(0.3f));
  } else {
    // Inactive - panel base
    metronomeStartStopButton.setColour(juce::TextButton::buttonColourId,
                                       Theme::Colors::bgPanelRaised);
  }
}

// Exit button hold removed - moved to HeaderComponent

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
    if (headerComponent) headerComponent->updateDisplay();
  } else {
    // If not in track settings menu, open it and select this track
    menuState.currentMode = MenuStateManager::MenuMode::TrackSettings;
    menuState.setCurrentEditingTrackForSettings(trackIndex);
    updateEffectControls();
    if (headerComponent) headerComponent->updateDisplay();
  }
}