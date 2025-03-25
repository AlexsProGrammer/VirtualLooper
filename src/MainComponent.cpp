#include "MainComponent.h"
#include "UI/MenuStateManager.h"

enum MenuIDs
{
    SaveProject = 1001,
    LoadProject,
    ExportWAV,
    ExportMP3,
    Settings
};

MainComponent::MainComponent()
    : lookAndFeel(settingsManager),               // Pass settingsManager to LookAndFeel
      currentBPM(settingsManager.getDefaultBPM()),
      metronomeActive(settingsManager.getDefaultMetronomeEnabled()),
      metronomeVolume(settingsManager.getDefaultMetronomeVolume())
{
    setSize (1200, 500); // Adjust size as needed

    // Log initialization info
    juce::Logger::writeToLog("============================================");
    juce::Logger::writeToLog("MainComponent: Initializing...");
    juce::Logger::writeToLog("Working directory: " + juce::File::getCurrentWorkingDirectory().getFullPathName());

    // --- Top Section ---
    inputFxKnob.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    inputFxKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    inputFxKnob.setRange(0.0, 1.0, 0.01);
    inputFxKnob.setValue(0.5);
    addAndMakeVisible (inputFxKnob);
    inputFxLabel.setText ("INPUT FX", juce::dontSendNotification);
    inputFxLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (inputFxLabel);

    inputEditButton.setButtonText ("EDIT");
    addAndMakeVisible (inputEditButton);
    inputEditLabel.setText ("(FX BANK: HOLD)", juce::dontSendNotification);
    inputEditLabel.setJustificationType (juce::Justification::centred);
    inputEditLabel.setFont (juce::Font(juce::Font::getDefaultSansSerifFontName(), 10.0f, juce::Font::plain));
    addAndMakeVisible (inputEditLabel);

    inputVolumeKnob.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    inputVolumeKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    inputVolumeKnob.setRange(0.0, 1.0, 0.01);
    inputVolumeKnob.setValue(0.8f);
    addAndMakeVisible (inputVolumeKnob);
    inputVolumeLabel.setText (" INPUT\nVOLUME", juce::dontSendNotification);
    inputVolumeLabel.setJustificationType (juce::Justification::centred);
    inputVolumeLabel.setFont (juce::Font(juce::Font::getDefaultSansSerifFontName(), 10.0f, juce::Font::plain));
    addAndMakeVisible (inputVolumeLabel);

    displayBox.setMultiLine (true);
    displayBox.setReadOnly (true);
    displayBox.setColour (juce::TextEditor::backgroundColourId, juce::Colour::fromFloatRGBA(0.1f, 0.1f, 0.3f, 1.0f));
    displayBox.setColour (juce::TextEditor::textColourId, juce::Colours::white);
    displayBox.setText ("Memory01\nEffect Settings");
    displayBox.setFont (juce::Font(juce::Font::getDefaultSansSerifFontName(), 14.0f, juce::Font::plain));
    displayBox.setJustification (juce::Justification::centred);
    addAndMakeVisible (displayBox);

    menuButtonLeft1.setButtonText ("MENU");
    addAndMakeVisible (menuButtonLeft1);
    menuButtonLeft2.setButtonText ("LOOP");
    addAndMakeVisible (menuButtonLeft2);

    enterButton.setButtonText ("ENTER");
    addAndMakeVisible (enterButton);
    exitButton.setButtonText ("EXIT");
    addAndMakeVisible (exitButton);

    valueKnob.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    valueKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    valueKnob.setRange(0.0, 1.0, 0.01);
    valueKnob.setRotaryParameters(0.0f, 2.0f * juce::MathConstants<float>::pi, false);
    valueKnob.setValue(0.8);
    // valueKnob.setScrollWheelEnabled(true); // allow mouse-wheel changes
    addAndMakeVisible (valueKnob);

    outputLevelKnob.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    outputLevelKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    outputLevelKnob.setRange(0.0, 1.0, 0.01);
    outputLevelKnob.setValue(0.8f);
    addAndMakeVisible (outputLevelKnob);
    outputLevelLabel.setText (" OUTPUT\nVOLUME", juce::dontSendNotification);
    outputLevelLabel.setJustificationType (juce::Justification::centred);
    outputLevelLabel.setFont (juce::Font(juce::Font::getDefaultSansSerifFontName(), 10.0f, juce::Font::plain));
    addAndMakeVisible (outputLevelLabel);

    trackFxKnob.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    trackFxKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    trackFxKnob.setRange(0.0, 1.0, 0.01);
    trackFxKnob.setValue(0.5);
    addAndMakeVisible (trackFxKnob);
    trackFxLabel.setText ("TRACK FX", juce::dontSendNotification);
    trackFxLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (trackFxLabel);

    trackEditButton.setButtonText ("EDIT");
    addAndMakeVisible (trackEditButton);
    trackEditLabel.setText ("(FX BANK: HOLD)", juce::dontSendNotification);
    trackEditLabel.setJustificationType (juce::Justification::centred);
    trackEditLabel.setFont (juce::Font(juce::Font::getDefaultSansSerifFontName(), 10.0f, juce::Font::plain));
    addAndMakeVisible (trackEditLabel);

    // --- Middle Section ---
    inputFxButtonA.setButtonText ("A");
    addAndMakeVisible (inputFxButtonA);
    inputFxButtonB.setButtonText ("B");
    addAndMakeVisible (inputFxButtonB);
    inputFxButtonC.setButtonText ("C");
    addAndMakeVisible (inputFxButtonC);
    inputFxButtonD.setButtonText ("D");
    addAndMakeVisible (inputFxButtonD);

    allStartStopButton.setButtonText ("ALL\nSTART/STOP");
    addAndMakeVisible (allStartStopButton);
    undoRedoButton.setButtonText ("UNDO/\nREDO");
    addAndMakeVisible (undoRedoButton);

    menuKnob1.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    menuKnob1.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    menuKnob1.setRange(0.0, 1.0, 0.01);
    menuKnob1.setValue(0.5);
    addAndMakeVisible (menuKnob1);
    menuKnob2.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    menuKnob2.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    menuKnob2.setRange(0.0, 1.0, 0.01);
    menuKnob2.setValue(0.5);
    addAndMakeVisible (menuKnob2);
    menuKnob3.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    menuKnob3.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    menuKnob3.setRange(0.0, 1.0, 0.01);
    menuKnob3.setValue(0.5);
    addAndMakeVisible (menuKnob3);
    menuKnob4.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    menuKnob4.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    menuKnob4.setRange(0.0, 1.0, 0.01);
    menuKnob4.setValue(0.5);
    addAndMakeVisible (menuKnob4);

    tapTempoButton.setButtonText ("TAP\nTEMPO");
    addAndMakeVisible (tapTempoButton);
    startStopButton.setButtonText ("START/\nSTOP");
    addAndMakeVisible (startStopButton);

    trackFxButtonA.setButtonText ("A");
    addAndMakeVisible (trackFxButtonA);
    trackFxButtonB.setButtonText ("B");
    addAndMakeVisible (trackFxButtonB);
    trackFxButtonC.setButtonText ("C");
    addAndMakeVisible (trackFxButtonC);
    trackFxButtonD.setButtonText ("D");
    addAndMakeVisible (trackFxButtonD);

    // Apply the custom look and feel
    setLookAndFeel(&lookAndFeel);

    // Audio device setup (from old MainComponent)
    if (juce::RuntimePermissions::isRequired (juce::RuntimePermissions::recordAudio)
        && ! juce::RuntimePermissions::isGranted (juce::RuntimePermissions::recordAudio))
    {
        // Handle permission request
    }
    else
    {
        setAudioChannels(2, 2);
    }

    // Loop track creation with enhanced error checking
    juce::Logger::writeToLog("Creating " + juce::String(NUM_LOOP_TRACKS) + " loop tracks");
    
    for (int i = 0; i < NUM_LOOP_TRACKS; ++i)
    {
        juce::Logger::writeToLog("Initializing LoopTrackComponent " + juce::String(i));
        
        // Make sure we create each track only once
        if (loopTracks[i] != nullptr) {
            juce::Logger::writeToLog("WARNING: Overwriting existing track " + juce::String(i));
        }
        
        loopTracks[i].reset(new LoopTrackComponent(i, audioEngine, settingsManager));
        
        if (loopTracks[i] == nullptr) {
            juce::Logger::writeToLog("ERROR: Failed to create LoopTrackComponent " + juce::String(i));
            continue;
        }
        
        addAndMakeVisible(loopTracks[i].get());
        
        // Verify the track was added to the component hierarchy correctly
        if (!loopTracks[i]->isVisible()) {
            juce::Logger::writeToLog("WARNING: LoopTrackComponent " + juce::String(i) + " is not visible");
        }
    }

    // Start UI timer
    startTimer(50);

    // Initialize engine parameters
    audioEngine.setBPM(currentBPM);
    audioEngine.setMetronomeActive(metronomeActive);

    // Create menu bar
    createMenuBar();
    addAndMakeVisible(menuBar);

    // Create input/output visualizers
    inputLevelVisualizer = std::make_unique<AdvancedAudioVisualizerComponent>();
    inputLevelVisualizer->setNumBars(6);
    inputLevelVisualizer->setThresholds(0.65f, 0.85f);
    addAndMakeVisible(*inputLevelVisualizer);

    outputLevelVisualizer = std::make_unique<AdvancedAudioVisualizerComponent>();
    outputLevelVisualizer->setNumBars(6);
    outputLevelVisualizer->setThresholds(0.65f, 0.85f);
    addAndMakeVisible(*outputLevelVisualizer);

    // Initialize effect parameter maps with default values (0.5f instead of default 0.0f)
    for (auto& fx : menuState.inputEffects) {
        auto& params = menuState.inputEffectParams[fx];
        for (int i = 0; i < 10; ++i) {  // Initialize all 10 parameters
            params.params[i] = 0.5f;     // Set default to middle position
        }
    }
    
    for (auto& fx : menuState.trackEffects) {
        auto& params = menuState.trackEffectParams[fx];
        for (int i = 0; i < 10; ++i) {
            params.params[i] = 0.5f;
        }
    }

    // Make sure buttons use buttonClicked(...)
    inputEditButton.addListener(this);
    trackEditButton.addListener(this);
    enterButton.addListener(this);
    exitButton.addListener(this);
    
    // Add listeners for all knobs - ensure inputFxKnob has a listener
    inputFxKnob.addListener(this);
    trackFxKnob.addListener(this);
    valueKnob.addListener(this);
    inputVolumeKnob.addListener(this);
    outputLevelKnob.addListener(this);

    // Add mouse listeners for buttons
    inputEditButton.addMouseListener(this, false);
    trackEditButton.addMouseListener(this, false);

    // Initialize menu state and log available effects
    juce::Logger::writeToLog("Loaded input effects: " + menuState.inputEffects.joinIntoString(", "));
    juce::Logger::writeToLog("Loaded track effects: " + menuState.trackEffects.joinIntoString(", "));

    // Log number of effects
    juce::Logger::writeToLog("Number of input effects: " + juce::String(menuState.inputEffects.size()));
    juce::Logger::writeToLog("Number of track effects: " + juce::String(menuState.trackEffects.size()));

    // Verify that effect infos are properly populated
    for (auto& effectName : menuState.inputEffects)
    {
        if (menuState.inputEffectInfos.find(effectName) != menuState.inputEffectInfos.end())
        {
            auto& effect = menuState.inputEffectInfos.at(effectName);
            juce::Logger::writeToLog("Input effect verified: " + effectName + 
                " with " + juce::String(effect.parameters.size()) + " parameters");
        }
        else
        {
            juce::Logger::writeToLog("ERROR: Input effect info missing for: " + effectName);
        }
    }

    for (auto& effectName : menuState.trackEffects)
    {
        if (menuState.trackEffectInfos.find(effectName) != menuState.trackEffectInfos.end())
        {
            auto& effect = menuState.trackEffectInfos.at(effectName);
            juce::Logger::writeToLog("Track effect verified: " + effectName + 
                " with " + juce::String(effect.parameters.size()) + " parameters");
        }
        else
        {
            juce::Logger::writeToLog("ERROR: Track effect info missing for: " + effectName);
        }
    }

    // Pass the MenuStateManager to AudioEngine
    audioEngine.setMenuStateManager(&menuState);
}

MainComponent::~MainComponent()
{
    setLookAndFeel(nullptr);
    shutdownAudio();
}

void MainComponent::paint (juce::Graphics& g)
{
    // Set component name for identification by LoopTrackComponent
    setName("MainComponent");
    
    g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));
    g.setColour (juce::Colours::white);
    //g.setFont (15.0f);
    //g.drawFittedText ("Hello MainComponent!", getLocalBounds(), juce::Justification::centred, 1);

    // Draw highlights for buttons being held
    if (isInputEditButtonBeingHeld)
    {
        auto elapsed = juce::Time::currentTimeMillis() - inputEditButtonMouseDownTime;
        float holdMs = (float)(getHoldTime() * 1000.0f);
        float percentComplete = jmin(1.0f, static_cast<float>(elapsed) / holdMs);
        
        auto bounds = inputEditButton.getBounds();
        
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
            inputEditButton.setColour(juce::TextButton::buttonColourId, 
                                 juce::Colour(16, 16, 23).interpolatedWith(juce::Colours::orange.darker(), percentComplete));
        } else {
            // Use orange when fully held
            inputEditButton.setColour(juce::TextButton::buttonColourId, juce::Colours::orange.darker());
        }
        
        // Force repaint for animation if not complete
        if (percentComplete < 1.0f)
            repaint();
    }
    
    if (isTrackEditButtonBeingHeld)
    {
        auto elapsed = juce::Time::currentTimeMillis() - trackEditButtonMouseDownTime;
        float holdMs = (float)(getHoldTime() * 1000.0f);
        float percentComplete = jmin(1.0f, static_cast<float>(elapsed) / holdMs);
        
        auto bounds = trackEditButton.getBounds();
        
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
            trackEditButton.setColour(juce::TextButton::buttonColourId, 
                                 juce::Colour(16, 16, 23).interpolatedWith(juce::Colours::orange.darker(), percentComplete));
        } else {
            // Use orange when fully held
            trackEditButton.setColour(juce::TextButton::buttonColourId, juce::Colours::orange.darker());
        }
        
        // Force repaint for animation if not complete
        if (percentComplete < 1.0f)
            repaint();
    }
}

void MainComponent::resized()
{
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

    // --- Top Section Layout ---
    juce::Rectangle<int> topSectionBounds = totalArea.removeFromTop(topSectionHeight).reduced(margin);
    
    // Left side components
    inputFxKnob.setBounds(topSectionBounds.removeFromLeft(knobSizeLarge));
    // Move label closer to the knob
    inputFxLabel.setBounds(inputFxKnob.getX(), inputFxKnob.getBottom() - 20, inputFxKnob.getWidth(), 20);

    juce::Rectangle<int> inputAreaRight = topSectionBounds.removeFromLeft(buttonSizeSmall + knobSizeSmall + margin);
    inputEditButton.setBounds(inputAreaRight.removeFromTop(buttonSizeSmall).reduced(0, 5));
    inputEditLabel.setBounds(inputEditButton.getX(), inputEditButton.getBottom(), inputEditButton.getWidth(), 15);
    inputVolumeKnob.setBounds(inputAreaRight.reduced(0, 20));
    inputVolumeLabel.setBounds(inputVolumeKnob.getX(), inputVolumeKnob.getBottom(), inputVolumeKnob.getWidth(), 20);

    // Right side components
    juce::Rectangle<int> rightArea = topSectionBounds.removeFromRight(knobSizeLarge + buttonSizeSmall + knobSizeSmall + margin * 2);
    
    // Swap output and track FX positions to match the input side layout
    trackFxKnob.setBounds(rightArea.removeFromRight(knobSizeLarge));
    // Move label closer to the knob
    trackFxLabel.setBounds(trackFxKnob.getX(), trackFxKnob.getBottom() - 20, trackFxKnob.getWidth(), 20);

    juce::Rectangle<int> trackAreaLeft = rightArea.removeFromRight(buttonSizeSmall + knobSizeSmall + margin);
    trackEditButton.setBounds(trackAreaLeft.removeFromTop(buttonSizeSmall).reduced(0, 5));
    trackEditLabel.setBounds(trackEditButton.getX(), trackEditButton.getBottom(), trackEditButton.getWidth(), 15);
    outputLevelKnob.setBounds(trackAreaLeft.reduced(0, 20));
    outputLevelLabel.setBounds(outputLevelKnob.getX(), outputLevelKnob.getBottom(), outputLevelKnob.getWidth(), 20);

    // Center components
    int centerX = getWidth() / 2;
    
    // Display area in the center
    displayBox.setBounds(centerX - displayWidth / 2, 
                         topSectionBounds.getCentreY() - displayHeight / 2 - 20,
                         displayWidth, displayHeight);
    
    // Buttons around the display
    int button_spacing = 10;
    menuButtonLeft1.setBounds(displayBox.getX() - buttonSizeSmall - margin, 
                             displayBox.getY() + button_spacing + 4, buttonSizeSmall, buttonSizeSmall / 2);
    menuButtonLeft2.setBounds(displayBox.getX() - buttonSizeSmall - margin, 
                             menuButtonLeft1.getBottom() + button_spacing, buttonSizeSmall, buttonSizeSmall / 2);

    enterButton.setBounds(displayBox.getRight() + margin, 
                         displayBox.getY() + button_spacing + 4, buttonSizeSmall, buttonSizeSmall / 2);
    exitButton.setBounds(displayBox.getRight() + margin, 
                        enterButton.getBottom() + button_spacing, buttonSizeSmall, buttonSizeSmall / 2);
    valueKnob.setBounds(enterButton.getRight() + margin - 5, 
                       displayBox.getY() + button_spacing - 10, knobSizeSmall, displayHeight);

    // --- Middle Section Layout ---
    juce::Rectangle<int> middleSectionBounds = totalArea.removeFromTop(middleSectionHeight).reduced(margin);

    int buttonRowY = middleSectionBounds.getY();
    int knobRowY = buttonRowY + margin - 60;

    // Left side buttons - A B C D
    inputFxButtonA.setBounds(middleSectionBounds.getX(), buttonRowY, buttonSizeSmall, buttonSizeSmall);
    inputFxButtonB.setBounds(inputFxButtonA.getRight() + margin, buttonRowY, buttonSizeSmall, buttonSizeSmall);
    inputFxButtonC.setBounds(inputFxButtonB.getRight() + margin, buttonRowY, buttonSizeSmall, buttonSizeSmall);
    inputFxButtonD.setBounds(inputFxButtonC.getRight() + margin, buttonRowY, buttonSizeSmall, buttonSizeSmall);

    // Position buttons after input A B C D buttons with increased spacing
    allStartStopButton.setBounds(inputFxButtonD.getRight() + margin * 3, 
                               buttonRowY, buttonSizeMediumWidth, buttonSizeMediumHeight);
    undoRedoButton.setBounds(allStartStopButton.getRight() + margin, 
                           buttonRowY, buttonSizeMediumWidth, buttonSizeMediumHeight);

    // Calculate a fixed area for track buttons on the right
    int totalTrackWidth = (buttonSizeSmall * 4) + (margin * 3); // A/B/C/D
    int trackButtonsStartX = middleSectionBounds.getRight() - totalTrackWidth;

    // Calculate a block for the two tempo buttons to the left of the track buttons
    int tempoBlockWidth = (buttonSizeMediumWidth * 2) + margin;
    int tempoBlockStartX = trackButtonsStartX - margin * 3 - tempoBlockWidth;

    startStopButton.setBounds(
        tempoBlockStartX, 
        buttonRowY, 
        buttonSizeMediumWidth, 
        buttonSizeMediumHeight);

    tapTempoButton.setBounds(
        startStopButton.getRight() + margin, 
        buttonRowY, 
        buttonSizeMediumWidth, 
        buttonSizeMediumHeight);

    // Now place track A/B/C/D to the right
    trackFxButtonA.setBounds(trackButtonsStartX, buttonRowY, buttonSizeSmall, buttonSizeSmall);
    trackFxButtonB.setBounds(trackFxButtonA.getRight() + margin, buttonRowY, buttonSizeSmall, buttonSizeSmall);
    trackFxButtonC.setBounds(trackFxButtonB.getRight() + margin, buttonRowY, buttonSizeSmall, buttonSizeSmall);
    trackFxButtonD.setBounds(trackFxButtonC.getRight() + margin, buttonRowY, buttonSizeSmall, buttonSizeSmall);
    
    // Position knobs with proper spacing in the middle
    int knobSpacing = 60;  // adjust as needed
    
    // Calculate positions based on knob centers rather than left edges
    menuKnob1.setBounds(centerX - knobSpacing * 1.5 - knobSizeSmall/2, knobRowY, knobSizeSmall, knobSizeSmall);
    menuKnob2.setBounds(centerX - knobSpacing * 0.5 - knobSizeSmall/2, knobRowY, knobSizeSmall, knobSizeSmall);
    menuKnob3.setBounds(centerX + knobSpacing * 0.5 - knobSizeSmall/2, knobRowY, knobSizeSmall, knobSizeSmall);
    menuKnob4.setBounds(centerX + knobSpacing * 1.5 - knobSizeSmall/2, knobRowY, knobSizeSmall, knobSizeSmall);

    // Example placement of the input visualizer near inputVolumeKnob
    if (inputLevelVisualizer != nullptr)
        inputLevelVisualizer->setBounds(inputVolumeKnob.getRight() - 15,
                                        inputVolumeKnob.getY() + 10,
                                        40,
                                        inputVolumeKnob.getHeight());

    // Example placement of the output visualizer near outputLevelKnob
    if (outputLevelVisualizer != nullptr)
        outputLevelVisualizer->setBounds(outputLevelKnob.getX() - 25,
                                         outputLevelKnob.getY() + 10,
                                         40,
                                         outputLevelKnob.getHeight());

    // Add loop tracks in a bottom section with enhanced error checking
    auto loopTrackArea = totalArea.reduced(10);
    int loopTrackWidth = loopTrackArea.getWidth() / NUM_LOOP_TRACKS;

    juce::Logger::writeToLog("Resizing " + juce::String(NUM_LOOP_TRACKS) + " loop tracks. Width per track: " + juce::String(loopTrackWidth));

    for (int i = 0; i < NUM_LOOP_TRACKS; ++i)
    {
        if (loopTracks[i] != nullptr) {
            auto trackBounds = loopTrackArea.removeFromLeft(loopTrackWidth).reduced(5);
            loopTracks[i]->setBounds(trackBounds);
            
            // Verify bounds were set correctly
            if (loopTracks[i]->getBounds().isEmpty()) {
                juce::Logger::writeToLog("WARNING: LoopTrackComponent " + juce::String(i) + " has empty bounds");
            }
        } else {
            juce::Logger::writeToLog("ERROR: Cannot resize null LoopTrackComponent " + juce::String(i));
        }
    }
}

void MainComponent::prepareToPlay (int samplesPerBlockExpected, double sampleRate)
{
    // Log the actual sample rate provided by JUCE
    juce::Logger::writeToLog("MainComponent::prepareToPlay - JUCE provided sample rate: " + 
                        juce::String(sampleRate) + "Hz, block size: " + 
                        juce::String(samplesPerBlockExpected));
    
    // Pass these values to the audio engine
    audioEngine.prepareToPlay(sampleRate, samplesPerBlockExpected);
}

void MainComponent::getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill)
{
    // Create a temporary copy of input for visualization with input gain applied
    juce::AudioBuffer<float> inputVisualizationBuffer(bufferToFill.buffer->getNumChannels(), bufferToFill.numSamples);
    
    // Copy input data and apply input gain
    for (int ch = 0; ch < bufferToFill.buffer->getNumChannels(); ++ch) {
        inputVisualizationBuffer.copyFrom(ch, 0, 
            *bufferToFill.buffer, ch, bufferToFill.startSample, bufferToFill.numSamples);
    }
    
    // Apply input volume to the visualization buffer
    float inputVolume = static_cast<float>(inputVolumeKnob.getValue());
    inputVisualizationBuffer.applyGain(inputVolume);
    
    // Push input buffer with volume applied to input visualizer
    if (inputLevelVisualizer != nullptr)
    {
        const float* inputChannels[8];
        int numCh = inputVisualizationBuffer.getNumChannels();
        for (int c = 0; c < numCh; ++c)
            inputChannels[c] = inputVisualizationBuffer.getReadPointer(c);
        
        inputLevelVisualizer->pushBuffer(inputChannels, numCh, bufferToFill.numSamples);
    }

    // Process audio normally
    audioEngine.getNextAudioBlock(bufferToFill);

    // Create a temporary copy of output for visualization with main volume applied
    juce::AudioBuffer<float> outputVisualizationBuffer(bufferToFill.buffer->getNumChannels(), bufferToFill.numSamples);
    
    // Copy output data
    for (int ch = 0; ch < bufferToFill.buffer->getNumChannels(); ++ch) {
        outputVisualizationBuffer.copyFrom(ch, 0, 
            *bufferToFill.buffer, ch, bufferToFill.startSample, bufferToFill.numSamples);
    }
    
    // Apply output volume to the visualization buffer
    float outputVolume = static_cast<float>(outputLevelKnob.getValue());
    outputVisualizationBuffer.applyGain(outputVolume);
    
    // Push processed output buffer with volume applied to output visualizer
    if (outputLevelVisualizer != nullptr)
    {
        const float* outputChannels[8];
        int numCh = outputVisualizationBuffer.getNumChannels();
        for (int c = 0; c < numCh; ++c)
            outputChannels[c] = outputVisualizationBuffer.getReadPointer(c);
        
        outputLevelVisualizer->pushBuffer(outputChannels, numCh, bufferToFill.numSamples);
    }
}

void MainComponent::releaseResources()
{
    audioEngine.releaseResources();
}

void MainComponent::timerCallback()
{
    // Store the previous menu mode and effect to detect changes
    static MenuStateManager::MenuMode prevMenuMode = menuState.currentMode;
    static int prevEffectIndex = menuState.currentEffectIndex;
    
    // Update loop tracks, handle effect parameters, etc.
    displayBox.setText(getDisplayText());
    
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
        menuState.currentMode == MenuStateManager::MenuMode::TrackFxParamValue)) 
    {
        // Effect index changed in track effect mode - update compatibility
        updateTrackCompatibilityForCurrentEffect();
        prevEffectIndex = menuState.currentEffectIndex;
    }
    else {
        // Also check if we need to update button states based on effect enablement
        if (menuState.currentMode == MenuStateManager::MenuMode::InputFxList ||
            menuState.currentMode == MenuStateManager::MenuMode::InputFxEdit ||
            menuState.currentMode == MenuStateManager::MenuMode::InputFxParamValue ||
            menuState.currentMode == MenuStateManager::MenuMode::TrackFxList ||
            menuState.currentMode == MenuStateManager::MenuMode::TrackFxEdit ||
            menuState.currentMode == MenuStateManager::MenuMode::TrackFxParamValue)
        {
            updateEffectControls();
        }
    }
}

juce::Component* createMainContentComponent()
{
    return new MainComponent();
}

// Cache previous parameter index to detect parameter changes
int prevParamIndex = 0;
// Add better initialization to match the sliders default value
float prevValueKnob = 0.5f;

void MainComponent::buttonClicked(juce::Button* button)
{
    auto& menu = menuState;
    if (button == &inputEditButton)
    {
        // Only toggle effect when in the appropriate menu modes
        if (menu.currentMode == MenuStateManager::MenuMode::InputFxList || 
            menu.currentMode == MenuStateManager::MenuMode::InputFxEdit ||
            menu.currentMode == MenuStateManager::MenuMode::InputFxParamValue)
        {
            if (!menu.inputEffects.isEmpty()) {
                auto effectName = menu.inputEffects[menu.currentEffectIndex];
                bool isCurrentlyEnabled = audioEngine.isNamedEffectEnabled(effectName);
                
                // Toggle the effect
                audioEngine.enableNamedEffect(effectName, !isCurrentlyEnabled);
                
                // Update UI to reflect the change
                inputFxKnob.setEnabled(!isCurrentlyEnabled); // Enable/disable the knob based on effect state
                
                // Visual feedback - green when active, light grey when inactive but in menu
                if (!isCurrentlyEnabled) {
                    // Activating - turn green
                    inputEditButton.setColour(juce::TextButton::buttonColourId, juce::Colours::green.darker());
                } else {
                    // Deactivating - turn light grey since we're still in menu
                    inputEditButton.setColour(juce::TextButton::buttonColourId, juce::Colours::lightgrey.darker());
                }
                
                juce::Logger::writeToLog("Input effect " + effectName + 
                                    (!isCurrentlyEnabled ? " enabled" : " disabled"));
            }
        }
        // No else case needed - button clicks outside of menu states are ignored
    }
    else if (button == &trackEditButton)
    {
        // Only toggle track effect when in the appropriate menu modes
        if (menu.currentMode == MenuStateManager::MenuMode::TrackFxList || 
            menu.currentMode == MenuStateManager::MenuMode::TrackFxEdit ||
            menu.currentMode == MenuStateManager::MenuMode::TrackFxParamValue)
        {
            // Get the current effect
            juce::String currentEffect = menuState.getCurrentEffectName();
            
            if (!currentEffect.isEmpty())
            {
                // Toggle the selection mode state for this specific effect
                bool currentState = trackEffectSelectionActive[currentEffect];
                trackEffectSelectionActive[currentEffect] = !currentState;
                
                // If turning OFF selection mode, disable the effect on all tracks
                if (!trackEffectSelectionActive[currentEffect]) {
                    for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
                        if (loopTracks[i] != nullptr && loopTracks[i]->isTrackSelected()) {
                            // Disable the effect on this track
                            audioEngine.enableTrackEffect(i, currentEffect, false);
                            loopTracks[i]->setSelected(false);
                        }
                    }
                }
                
                // Update button color based on selection mode
                if (trackEffectSelectionActive[currentEffect]) {
                    trackEditButton.setColour(juce::TextButton::buttonColourId, juce::Colours::lime);
                    trackFxKnob.setEnabled(true);
                } else {
                    trackEditButton.setColour(juce::TextButton::buttonColourId, juce::Colours::darkgreen);
                    trackFxKnob.setEnabled(false);
                }
                
                // Update the enable/compatibility state of all track components
                for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
                    if (loopTracks[i] != nullptr) {
                        loopTracks[i]->setMenuStateManager(&menuState);
                        loopTracks[i]->updateEffectsCompatibility();
                    }
                }
                
                // Update the enable/compatibility state of all track components
                // for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
                //     if (loopTracks[i] != nullptr) {
                //         loopTracks[i]->setMenuStateManager(&menuState);
                        
                //         // Important: When entering selection mode, make sure no track
                //         // is automatically enabled - just update compatibility
                //         if (isTrackSelectionModeActive) {
                //             // Set compatible but not selected (blue, not red)
                //             bool hasContent = audioEngine.hasContent(i);
                //             loopTracks[i]->setCompatible(hasContent);
                            
                //             // Ensure effect is not automatically activated
                //             if (hasContent) {
                //                 // Only update the UI without enabling the actual effect
                //                 loopTracks[i]->setSelected(false);
                                
                //                 // To ensure consistency, explicitly disable the effect
                //                 audioEngine.enableTrackEffect(i, effectName, false);
                //             }
                //         } else {
                //             // When leaving selection mode, clear compatibility
                //             loopTracks[i]->setCompatible(false);
                //             loopTracks[i]->setSelected(false);
                //         }
                //     }
                // }
                
                juce::Logger::writeToLog("Track selection mode for " + currentEffect + ": " + 
                    (trackEffectSelectionActive[currentEffect] ? "ACTIVE" : "INACTIVE"));
            }
        }
    }
    else if (button == &enterButton)
    {
        using MM = MenuStateManager::MenuMode;
        if (menu.currentMode == MM::InputFxList || menu.currentMode == MM::TrackFxList)
        {
            menu.enterEffectEdit();
            
            // Set valueKnob to current param value when entering effect edit mode
            auto effectName = menu.getCurrentEffectName();
            if (!effectName.isEmpty()) {
                // bool isInputFx = (menu.currentMode == MM::InputFxEdit);
                // auto& params = isInputFx ? menu.inputEffectParams[effectName] : menu.trackEffectParams[effectName];
                // valueKnob.setValue(params.params[menu.currentParamIndex], juce::dontSendNotification);
                prevParamIndex = menu.currentParamIndex;
            }
        }
        else if (menu.currentMode == MM::InputFxEdit || menu.currentMode == MM::TrackFxEdit)
        {
            // Store the current parameter value before entering edit mode
            auto effectName = menu.getCurrentEffectName();
            if (!effectName.isEmpty()) {
                bool isInputFx = (menu.currentMode == MM::InputFxEdit);
                auto& params = isInputFx ? menu.inputEffectParams[effectName] : menu.trackEffectParams[effectName];
                float currentValue = params.params[menu.currentParamIndex];
                
                menu.enterParameterValueEdit();
                
                // When entering parameter editing mode, set the knob to the current value
                valueKnob.setValue(currentValue, juce::dontSendNotification);
                prevValueKnob = currentValue;
            }
        }
        else if (menu.currentMode == MM::InputFxParamValue || menu.currentMode == MM::TrackFxParamValue)
        {
            // When confirming with ENTER, the parameter has already been updated in sliderValueChanged
            // So just exit parameter value edit mode
            menu.confirmParameterValue();
        }
    }
    else if (button == &exitButton)
    {
        // Save the current menu mode to check if we're exiting FX menus
        auto prevMode = menu.currentMode;
        
        if (menu.currentMode == MenuStateManager::MenuMode::InputFxParamValue
         || menu.currentMode == MenuStateManager::MenuMode::TrackFxParamValue)
        {
            // On EXIT/CANCEL, revert to original value before entering parameter edit
            auto effectName = menu.getCurrentEffectName();
            
            // Get the original value from before parameter editing started
            menu.cancelParameterValue();
        }
        else
            menu.exitMenu();
        
        // Update buttons and display
        updateEffectControls();
        displayBox.setText(getDisplayText());
    }

    // Ensure we update button states after any change
    updateEffectControls();
}

// Add a new method to update the edit button and knob state for the current effect
void MainComponent::updateEffectControls()
{
    auto& menu = menuState;
    bool isInInputFxMenu = (menu.currentMode == MenuStateManager::MenuMode::InputFxList ||
                           menu.currentMode == MenuStateManager::MenuMode::InputFxEdit ||
                           menu.currentMode == MenuStateManager::MenuMode::InputFxParamValue);
    
    // Handle input edit button state
    if (isInInputFxMenu) {
        // In input FX menu - check current effect state
        if (!menu.inputEffects.isEmpty()) {
            auto effectName = menu.inputEffects[menu.currentEffectIndex];
            bool isEnabled = audioEngine.isNamedEffectEnabled(effectName);
            
            // Update edit button color - green if active, darker grey if inactive but in menu
            inputEditButton.setColour(juce::TextButton::buttonColourId,
                                    isEnabled ? juce::Colours::green.darker() : juce::Colour(24, 30, 24));
            
            // Update knob state and value
            inputFxKnob.setEnabled(isEnabled);
            
            // Set knob to main parameter value if available
            if (menu.effectHasMainParameter(effectName, true)) {
                float mainValue = menu.getEffectMainParamValue(effectName, true);
                inputFxKnob.setValue(mainValue, juce::dontSendNotification);
            }
        }
    } else {
        // Not in input FX menu - use default dark bluish color and disable the knob
        inputEditButton.setColour(juce::TextButton::buttonColourId, juce::Colour(16, 16, 23));
        inputFxKnob.setEnabled(false);
    }
    
    // Handle track edit button state (keep existing code)
    bool isInTrackFxMenu = (menu.currentMode == MenuStateManager::MenuMode::TrackFxList ||
                           menu.currentMode == MenuStateManager::MenuMode::TrackFxEdit ||
                           menu.currentMode == MenuStateManager::MenuMode::TrackFxParamValue);
    
    // Handle track edit button state
    if (isInTrackFxMenu) {        
        // Get the current effect and update track fx knob
        juce::String currentEffect = menu.getCurrentEffectName();
        if (!currentEffect.isEmpty()) {
            // Check if this effect is active on any tracks
            bool anyTrackHasEffectActive = false;
            
            for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
                if (audioEngine.isNamedEffectEnabled(currentEffect, i)) {
                    anyTrackHasEffectActive = true;
                    break;
                }
            }
            
            // Initialize effect state in map if not present
            if (trackEffectSelectionActive.find(currentEffect) == trackEffectSelectionActive.end()) {
                trackEffectSelectionActive[currentEffect] = anyTrackHasEffectActive;
            }
            
            // Set the track edit button color based on the effect's selection state
            if (trackEffectSelectionActive[currentEffect]) {
                trackEditButton.setColour(juce::TextButton::buttonColourId, juce::Colours::lime);
                trackFxKnob.setEnabled(true);
            } else {
                trackEditButton.setColour(juce::TextButton::buttonColourId, juce::Colours::darkgreen);
                trackFxKnob.setEnabled(false);
            }
            
            // Set knob to main parameter value if available and effect is active
            if (menuState.effectHasMainParameter(currentEffect, false) && anyTrackHasEffectActive)
            {
                float mainValue = menuState.getEffectMainParamValue(currentEffect, false);
                trackFxKnob.setValue(mainValue, juce::dontSendNotification);
            }
        } else {
            // Not in track FX menu - use default dark bluish color
            trackEditButton.setColour(juce::TextButton::buttonColourId, juce::Colour(16, 16, 23));
            trackFxKnob.setEnabled(false);
        }

        // Update all track components to reflect current effect state
        for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
            if (loopTracks[i] != nullptr) {
                loopTracks[i]->setMenuStateManager(&menuState);
                loopTracks[i]->updateEffectsCompatibility();
            }
        }
    }
    else
    {
        // Not in track FX menu
        trackEditButton.setColour(juce::TextButton::buttonColourId, juce::Colour(16, 16, 23));
        trackFxKnob.setEnabled(false);
        
        // Reset loop track components compatibility
        for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
            if (loopTracks[i] != nullptr) {
                loopTracks[i]->setCompatible(false);
                loopTracks[i]->setSelected(false);
            }
        }
    }
}

// Update ValueTreePropertyChanged to detect effect selection changes
void MainComponent::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property)
{
    // For when we're notified of a change in the current effect selection
    if (property.toString() == "currentEffectIndex" && 
        (menuState.currentMode == MenuStateManager::MenuMode::TrackFxList ||
         menuState.currentMode == MenuStateManager::MenuMode::TrackFxEdit ||
         menuState.currentMode == MenuStateManager::MenuMode::TrackFxParamValue))
    {
        updateTrackCompatibilityForCurrentEffect();
    }
}

// Add the update method to refresh track effect compatibility
void MainComponent::updateTrackCompatibilityForCurrentEffect()
{
    if (menuState.currentMode == MenuStateManager::MenuMode::TrackFxList ||
        menuState.currentMode == MenuStateManager::MenuMode::TrackFxEdit ||
        menuState.currentMode == MenuStateManager::MenuMode::TrackFxParamValue)
    {
        // Get the current effect name
        juce::String currentEffect = menuState.getCurrentEffectName();
        
        if (!currentEffect.isEmpty())
        {
            // Check if this effect is active on any tracks
            bool anyTrackHasEffectActive = false;
            
            for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
                if (loopTracks[i] != nullptr && audioEngine.isNamedEffectEnabled(currentEffect, i)) {
                    anyTrackHasEffectActive = true;
                    break;
                }
            }
            
            // Initialize the effect's selection state if not already present
            if (trackEffectSelectionActive.find(currentEffect) == trackEffectSelectionActive.end()) {
                trackEffectSelectionActive[currentEffect] = anyTrackHasEffectActive;
            }
        }
        
        // Update all track components to reflect current effect state
        for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
            if (loopTracks[i] != nullptr) {
                loopTracks[i]->setMenuStateManager(&menuState);
                loopTracks[i]->updateEffectsCompatibility();
            }
        }
        
        // Update full UI state
        updateEffectControls();
    }
}

void MainComponent::handleInputEditButtonHold()
{
    // Show the input FX bank menu
    menuState.currentMode = MenuStateManager::MenuMode::InputFxList;
    
    // Restore the last selected input effect
    menuState.currentEffectIndex = menuState.lastInputEffectIndex;

    // Set up callback in MenuStateManager to notify when scrolling effects
    menuState.scrollEffectCallback = [this]() { updateEffectControls(); };
    
    // Update UI for initial effect
    updateEffectControls();
    
    displayBox.setText(getDisplayText());
    
    // Visual feedback - briefly flash orange, then set to the proper state via updateEffectControls
    inputEditButton.setColour(juce::TextButton::buttonColourId, juce::Colours::orange.darker());
    juce::Timer::callAfterDelay(300, [this]() {
        // Don't reset to darkgrey - use updateEffectControls to set the proper color
        updateEffectControls();
        repaint();
    });
}

// Similarly update handleTrackEditButtonHold to match the same pattern (keeping consistent UX)
void MainComponent::handleTrackEditButtonHold()
{
    // Show the track FX bank menu
    menuState.currentMode = MenuStateManager::MenuMode::TrackFxList;
    
    // Restore the last selected track effect
    menuState.currentEffectIndex = menuState.lastTrackEffectIndex;
    
    // Set up callback in MenuStateManager to notify when scrolling effects
    menuState.scrollEffectCallback = [this]() { updateEffectControls(); };
    
    // Update UI for initial effect
    updateEffectControls();
    
    displayBox.setText(getDisplayText());
    
    // Visual feedback - briefly flash orange, then set to the proper state via updateEffectControls
    trackEditButton.setColour(juce::TextButton::buttonColourId, juce::Colours::orange.darker());
    juce::Timer::callAfterDelay(300, [this]() {
        // Don't reset to darkgrey - use updateEffectControls to set the proper color
        updateEffectControls();
        repaint();
    });
        
    // Update all track components for effect compatibility
    for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
        if (loopTracks[i] != nullptr) {
            loopTracks[i]->setMenuStateManager(&menuState);
            loopTracks[i]->updateEffectsCompatibility();
        }
    }
    
    statusChanged = true;
}

// Modify the sliderValueChanged method to handle input/track FX knobs while menu is open
void MainComponent::sliderValueChanged(juce::Slider* slider)
{
    // Input/output volume handling
    if (slider == &inputVolumeKnob) { audioEngine.setInputGain((float)slider->getValue()); }
    if (slider == &outputLevelKnob) { audioEngine.setMainVolume((float)slider->getValue()); }
    
    // FX knobs for controlling main parameters
    if (slider == &inputFxKnob) {
        // Get the normalized value from the knob
        float normalizedValue = static_cast<float>(slider->getValue());
        
        // Get the current effect name
        if (!menuState.inputEffects.isEmpty()) 
        {
            auto effectName = menuState.inputEffects[menuState.currentEffectIndex];
            
            // Only proceed if the effect is enabled
            if (audioEngine.isNamedEffectEnabled(effectName))
            {
                // Get the main parameter index for this effect
                int mainParamIndex = menuState.getMainParameterIndex(effectName, true);
                
                if (mainParamIndex >= 0) 
                {
                    // Update the parameter in the MenuStateManager
                    menuState.setEffectMainParamValue(effectName, true, normalizedValue);
                    
                    // Also update the parameter in the audio engine
                    audioEngine.setNamedEffectParameter(effectName, mainParamIndex, normalizedValue);
                    
                    // Log the parameter change for debugging
                    juce::Logger::writeToLog("Input FX knob changed " + effectName + 
                                         " main parameter to " + juce::String(normalizedValue));
                }
            }
        }
    }
    
    if (slider == &trackFxKnob) {
        float normalizedValue = static_cast<float>(slider->getValue());
        juce::String currentEffect = menuState.getCurrentEffectName();
        
        if (!currentEffect.isEmpty()) {
            // Find the main parameter index
            int mainParamIndex = menuState.getMainParameterIndex(currentEffect, false);
            
            if (mainParamIndex >= 0)
            {
                // Update the parameter in all tracks that have this effect active
                for (int i = 0; i < NUM_LOOP_TRACKS; ++i)
                {
                    if (audioEngine.isNamedEffectEnabled(currentEffect, i))
                    {
                        audioEngine.setTrackNamedEffectParameter(i, currentEffect, mainParamIndex, normalizedValue);
                    }
                }
                
                // Update the parameter in the menu state
                menuState.setEffectMainParamValue(currentEffect, false, normalizedValue);
                
                juce::Logger::writeToLog("Updated track effect " + currentEffect + 
                                    " main parameter to " + juce::String(normalizedValue));
            }
        }
    }

    // Navigation and parameter value handling
    if (slider == &valueKnob) 
    {
        auto& menu = menuState;
        using MM = MenuStateManager::MenuMode;
        float currentValue = static_cast<float>(slider->getValue());

        switch (menu.currentMode)
        {
            // Menu navigation modes - use delta threshold approach
            case MM::InputFxList:
            case MM::TrackFxList:
            case MM::InputFxEdit:
            case MM::TrackFxEdit:
            {
                // Use delta calculation for menu navigation
                float delta = currentValue - prevValueKnob;
                // Check if we're past the threshold for a "step"
                if (std::abs(delta) > 0.02f) // default mousescroll is 0.04f
                {
                    int direction = (delta > 0.0f) ? +1 : -1;
                    
                    if (menu.currentMode == MM::InputFxList || menu.currentMode == MM::TrackFxList)
                    {
                        menu.scrollEffectList(direction);
                        
                        // Update the FX knob to match the main parameter value of the selected effect
                        auto effectName = menu.getCurrentEffectName();
                        bool isInputFx = (menu.currentMode == MM::InputFxList);
                        
                        if (!effectName.isEmpty() && menu.effectHasMainParameter(effectName, isInputFx)) {
                            float mainValue = menu.getEffectMainParamValue(effectName, isInputFx);
                            if (isInputFx)
                                inputFxKnob.setValue(mainValue, juce::dontSendNotification);
                            else
                                trackFxKnob.setValue(mainValue, juce::dontSendNotification);
                        }
                    }
                    else // MM::InputFxEdit or MM::TrackFxEdit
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
                }
                else {
                    // Just update tracking value
                    prevValueKnob = currentValue;
                }
                break;
            }

            // Direct parameter value editing modes
            case MM::InputFxParamValue:
            case MM::TrackFxParamValue:
            {
                // Get the current parameter info to check its type
                auto paramInfo = menu.getCurrentParameterInfo();
                auto effectName = menu.getCurrentEffectName();
                
                // Special handling for Enum and Boolean type parameters
                if (paramInfo.type == MenuStateManager::ParamType::Enum || 
                    paramInfo.type == MenuStateManager::ParamType::Boolean)
                {
                    // Use delta calculation for enum/boolean navigation, similar to menu navigation
                    float delta = currentValue - prevValueKnob;
                    
                    // Check if we're past the threshold for a "step"
                    if (std::abs(delta) > 0.02f)
                    {
                        int direction = (delta > 0.0f) ? +1 : -1;
                        bool isInputFx = (menu.currentMode == MenuStateManager::MenuMode::InputFxParamValue);
                        bool forceInputParams = isInputFx || menu.isInputEffect(effectName);
                        
                        if (!effectName.isEmpty())
                        {
                            // auto& params = isInputFx ? menu.inputEffectParams[effectName] : menu.trackEffectParams[effectName];
                            auto& params = menu.getEffectParamsMutable(effectName, isInputFx);
                            float currentNormalizedValue = params.params[menu.currentParamIndex];
                            float newNormalizedValue = currentNormalizedValue;
                            
                            // For enums, convert to index, adjust, then use DIRECT INDEX
                            if (paramInfo.type == MenuStateManager::ParamType::Enum)
                            {
                                // Get the number of enum values
                                int numEnumValues = paramInfo.enumValues.size();
                                if (numEnumValues > 0)
                                {
                                    // Convert normalized value to index
                                    int currentIndex = static_cast<int>(currentNormalizedValue);
                                    if (currentIndex >= numEnumValues) currentIndex = numEnumValues - 1;
                                    
                                    // Adjust index by direction
                                    currentIndex = (currentIndex + direction + numEnumValues) % numEnumValues;
                                    
                                    // Use direct index as the new value for enum parameters (NOT normalized)
                                    newNormalizedValue = static_cast<float>(currentIndex);
                                    
                                    juce::Logger::writeToLog("Enum parameter - Effect: " + effectName + 
                                                      ", Param: " + juce::String(menu.currentParamIndex) + 
                                                      ", New Index: " + juce::String(currentIndex) + 
                                                      ", Value: " + paramInfo.enumValues[currentIndex]);
                                    
                                    // Apply the new value
                                    params.params[menu.currentParamIndex] = newNormalizedValue;
                                    
                                    // IMPORTANT: Also update the actual effect parameter with DIRECT INDEX
                                    if (isInputFx) {
                                        audioEngine.setNamedEffectParameter(effectName, menu.currentParamIndex, newNormalizedValue);
                                        juce::Logger::writeToLog("Updated input effect " + effectName + 
                                                          " enum parameter " + juce::String(menu.currentParamIndex) + 
                                                          " to direct index " + juce::String(newNormalizedValue));
                                    } else {
                                        // Apply to all selected tracks
                                        for (int trackIndex : menu.getSelectedTrackIndices()) {
                                            audioEngine.setTrackNamedEffectParameter(trackIndex, effectName, menu.currentParamIndex, newNormalizedValue);
                                        }
                                    }
                                }
                            }
                            // For boolean, just toggle between 0 and 1 direct values
                            else if (paramInfo.type == MenuStateManager::ParamType::Boolean)
                            {
                                // Boolean just toggles between 0 and 1 (direct values)
                                newNormalizedValue = (currentNormalizedValue >= 0.5f) ? 0.0f : 1.0f;
                                params.params[menu.currentParamIndex] = newNormalizedValue;
                                
                                // IMPORTANT: Also update the actual effect parameter
                                if (isInputFx) {
                                    audioEngine.setNamedEffectParameter(effectName, menu.currentParamIndex, newNormalizedValue);
                                    juce::Logger::writeToLog("Updated input effect " + effectName + 
                                                      " parameter " + juce::String(menu.currentParamIndex) + 
                                                      " to " + juce::String(newNormalizedValue));
                                } else {
                                    // Apply to all selected tracks
                                    for (int trackIndex : menu.getSelectedTrackIndices()) {
                                        audioEngine.setTrackNamedEffectParameter(trackIndex, effectName, menu.currentParamIndex, newNormalizedValue);
                                    }
                                }
                            }
                        }
                        
                        // Reset the tracking value after a step to avoid multiple steps
                        prevValueKnob = currentValue;
                    }
                    else {
                        // Just update tracking value
                        prevValueKnob = currentValue;
                    }
                }
                // Standard behavior for numeric parameters (Float, Int)
                else
                {
                    // Directly use knob position as the normalized parameter value (0.0-1.0)
                    float newNormalizedVal = juce::jlimit<float>(0.0f, 1.0f, currentValue);
                    
                    if (!effectName.isEmpty()) {
                        // Update parameter value in real-time
                        menu.adjustEffectParam(newNormalizedVal);
                        
                        // IMPORTANT: Also update the actual effect parameter
                        bool isInputFx = (menu.currentMode == MM::InputFxParamValue);
                        
                        if (isInputFx) {
                            audioEngine.setNamedEffectParameter(effectName, menu.currentParamIndex, newNormalizedVal);
                            juce::Logger::writeToLog("Updated input effect " + effectName + 
                                              " parameter " + juce::String(menu.currentParamIndex) + 
                                              " to " + juce::String(newNormalizedVal));
                        } else {
                            // Apply to all selected tracks
                            for (int trackIndex : menu.getSelectedTrackIndices()) {
                                // Also make sure to update track-specific parameters in MenuStateManager
                                menu.setTrackSpecificParams(trackIndex, effectName, menu.currentParamIndex, newNormalizedVal);
                                audioEngine.setTrackNamedEffectParameter(trackIndex, effectName, menu.currentParamIndex, newNormalizedVal);
                            }
                        }
                    }
                    
                    prevValueKnob = currentValue;
                }
                break;
            }
            
            default:
                prevValueKnob = currentValue;
                break;
        }

        // Always update the display after any changes
        displayBox.setText(getDisplayText());
    }
}

// Update the getDisplayText method to use the JSON parameter information
juce::String MainComponent::getDisplayText()
{
    using MM = MenuStateManager::MenuMode;
    auto& menu = menuState;
    auto effectName = menu.getCurrentEffectName();
    
    // Add indicator for track-specific parameters
    juce::String customMarker = "";
    int currentTrack = menu.getCurrentEditingTrack();
    if (currentTrack >= 0 && menu.hasTrackSpecificParams(currentTrack, effectName)) {
        customMarker = " [Custom]";
    }

    // Return early if the effect name is empty to avoid crashes
    if (menu.currentMode != MM::None && effectName.isEmpty())
        return "Invalid Effect";
        
    switch (menu.currentMode)
    {
        case MM::None:
            return "Main Display\nBPM: " + juce::String(audioEngine.getBPM());

        case MM::InputFxList:
            return "FX::I\n< " + effectName + " >";
            
        case MM::TrackFxList:
        {
            // Indicate if this is an input effect being used on a track
            bool isInputEffect = menu.isInputEffect(effectName);
            return juce::String("FX::T") + (isInputEffect ? "(I)" : "") + "\n< " + effectName + customMarker + " >";
        }
            
        case MM::InputFxEdit:
        case MM::TrackFxEdit:
        {
            bool isInputFx = (menu.currentMode == MM::InputFxEdit);
            // For track edit mode, check if the effect is an input effect
            if (!isInputFx && menu.isInputEffect(effectName)) {
                isInputFx = true; // This is actually an input effect being used on a track
            }
            
            auto paramInfo = menu.getCurrentParameterInfo();
            
            if (paramInfo.label.isEmpty())
                return (isInputFx ? 
                        (menu.currentMode == MM::TrackFxEdit ? "FX::T(I)::" : "FX::I::") 
                        : "FX::T::") + effectName + "\nNo parameters";
                
            // Get the normalized value using the proper parameter source
            float normalizedValue = menu.getEffectParams(effectName, isInputFx && menu.currentMode == MM::InputFxEdit)
                                  .params[menu.currentParamIndex];
            
            // Format value with proper units
            juce::String valueStr = menu.getFormattedParamValue(paramInfo, normalizedValue);
            
            // Add a * to indicate a main parameter
            juce::String mainMarker = paramInfo.isMain ? "*" : "";
            
            return (isInputFx ? 
                    (menu.currentMode == MM::TrackFxEdit ? "FX::T(I)::" : "FX::I::") 
                    : "FX::T::") + effectName + (menu.currentMode == MM::TrackFxEdit ? customMarker : "") +
                   "\n" + "< " + paramInfo.label + mainMarker + ": " + valueStr + " >";
        }
        
        case MM::InputFxParamValue:
        case MM::TrackFxParamValue:
        {
            bool isInputFx = (menu.currentMode == MM::InputFxParamValue);
            // For track value edit mode, check if the effect is an input effect
            if (!isInputFx && menu.isInputEffect(effectName)) {
                isInputFx = true; // This is actually an input effect being used on a track
            }
            
            auto paramInfo = menu.getCurrentParameterInfo();
            
            if (paramInfo.label.isEmpty())
                return (isInputFx ? 
                        (menu.currentMode == MM::TrackFxParamValue ? "FX::T(I)::" : "FX::I::") 
                        : "FX::T::") + effectName + "\nNo parameter selected";
                
            // Get the normalized value using the proper parameter source
            float normalizedValue = menu.getEffectParams(effectName, isInputFx && menu.currentMode == MM::InputFxParamValue)
                                  .params[menu.currentParamIndex];
            
            // Format value with proper units
            juce::String valueStr = menu.getFormattedParamValue(paramInfo, normalizedValue);
            
            return (isInputFx ? 
                    (menu.currentMode == MM::TrackFxParamValue ? "FX::T(I)::" : "FX::I::") 
                    : "FX::T::") + effectName +
                   "::" + paramInfo.label + "\nValue = < " + valueStr + " >";
        }
    }
    return {};
}

float MainComponent::getHoldTime() const
{
    return settingsManager.getButtonHoldDuration();
}

void MainComponent::mouseDown(const juce::MouseEvent& event)
{
    if (event.eventComponent == &inputEditButton)
    {
        inputEditButtonMouseDownTime = juce::Time::currentTimeMillis();
        isInputEditButtonBeingHeld = true;
        repaint(); // Start the visual feedback
    }
    else if (event.eventComponent == &trackEditButton)
    {
        trackEditButtonMouseDownTime = juce::Time::currentTimeMillis();
        isTrackEditButtonBeingHeld = true;
        repaint(); // Start the visual feedback
    }
}

void MainComponent::mouseUp(const juce::MouseEvent& event)
{
    float holdMs = (float)(getHoldTime() * 1000.0f);

    if (event.eventComponent == &inputEditButton)
    {
        auto holdDuration = juce::Time::currentTimeMillis() - inputEditButtonMouseDownTime;
        isInputEditButtonBeingHeld = false;
        
        // Don't reset the color here - updateEffectControls will handle it
        repaint();
        
        if (holdDuration >= holdMs)
        {
            // Handle long press - open input FX menu
            handleInputEditButtonHold();
        }
        // Short clicks are already handled in buttonClicked
    }
    else if (event.eventComponent == &trackEditButton)
    {
        auto holdDuration = juce::Time::currentTimeMillis() - trackEditButtonMouseDownTime;
        isTrackEditButtonBeingHeld = false;
        
        // Reset the button color right away to avoid the orange effect staying visible
        trackEditButton.setColour(juce::TextButton::buttonColourId, juce::Colour(16, 16, 23));
        repaint();
        
        if (holdDuration >= holdMs)
        {
            // Handle long press - open track FX menu
            handleTrackEditButtonHold();
        }
        // Short clicks are already handled in buttonClicked
    }
}

void MainComponent::mouseExit(const juce::MouseEvent& event)
{
    if (event.eventComponent == &inputEditButton && isInputEditButtonBeingHeld)
    {
        // Cancel the long-press if mouse leaves the button
        isInputEditButtonBeingHeld = false;
        
        // Don't directly set color - call updateEffectControls to set appropriate color
        updateEffectControls();
        repaint();
    }
    else if (event.eventComponent == &trackEditButton && isTrackEditButtonBeingHeld)
    {
        // Cancel the long-press if mouse leaves the button
        isTrackEditButtonBeingHeld = false;
        
        // Don't directly set color - call updateEffectControls to set appropriate color
        updateEffectControls();
        repaint();
    }
}


//==============================================================================
void MainComponent::createMenuBar()
{
    menuBar.setModel(this);
}

juce::StringArray MainComponent::getMenuBarNames()
{
    return { "File", "Settings" };
}

juce::PopupMenu MainComponent::getMenuForIndex(int menuIndex, const juce::String& menuName)
{
    juce::PopupMenu menu;
    
    if (menuIndex == 0)  // File menu
    {
        menu.addItem(SaveProject, "Save Project...");
        menu.addItem(LoadProject, "Load Project...");
        menu.addSeparator();
        menu.addItem(ExportWAV, "Export as WAV...");
        menu.addItem(ExportMP3, "Export as MP3...");
    }
    else if (menuIndex == 1)  // Settings menu
    {
        menu.addItem(Settings, "Settings...");
    }
    
    return menu;
}

void MainComponent::menuItemSelected(int menuItemID, int topLevelMenuIndex)
{
    handleMenuAction(menuItemID);
}

void MainComponent::handleMenuAction(int menuItemID)
{
    switch (menuItemID)
    {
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
            
        default:
            break;
    }
}

void MainComponent::saveProject()
{
    auto* chooser = new juce::FileChooser("Save Project",
                                          juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
                                          "*.jls");
    chooser->launchAsync(juce::FileBrowserComponent::saveMode,
        [this, chooser](const juce::FileChooser& fc)
        {
            auto file = fc.getResult();
            if (file != juce::File{})
                audioEngine.saveProject(file); // Now using saveProject method
            delete chooser;
        });
}

void MainComponent::loadProject()
{
    auto* chooser = new juce::FileChooser("Load Project",
                                          juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
                                          "*.jls");
    chooser->launchAsync(juce::FileBrowserComponent::openMode,
        [this, chooser](const juce::FileChooser& fc)
        {
            auto file = fc.getResult();
            if (file != juce::File{})
            {
                audioEngine.loadProject(file); // Now using loadProject method
                currentBPM = audioEngine.getBPM();
                // bpmSlider.setValue(static_cast<double>(currentBPM), juce::dontSendNotification); // TODO: impl
                
                // Update all loop tracks and effect panels
                for (int i = 0; i < NUM_LOOP_TRACKS; ++i)
                    loopTracks[i]->updateFromAudioEngine();
                
                // if (inputEffectsPanel != nullptr)
                //     inputEffectsPanel->updateEffectStates();
                
                // if (trackEffectsPanel != nullptr)
                //     trackEffectsPanel->updateEffectStates();
            }
            delete chooser;
        });
}

void MainComponent::exportAudio(bool isMP3)
{
    juce::String extension = isMP3 ? "*.mp3" : "*.wav";
    juce::String title = isMP3 ? "Export as MP3" : "Export as WAV";
    
    auto* chooser = new juce::FileChooser(title, 
                                          juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
                                          extension);
    chooser->launchAsync(juce::FileBrowserComponent::saveMode,
        [this, isMP3, chooser](const juce::FileChooser& fc)
        {
            auto file = fc.getResult();
            if (file != juce::File{})
                audioEngine.exportAudio(file, isMP3); // Now using exportAudio method
            delete chooser;
        });
}

void MainComponent::showSettingsWindow()
{
    // Open the SettingsWindow as a modal dialog
    SettingsWindow::showSettingsDialog(settingsManager, audioEngine);
    
    // Register a callback to apply settings when the dialog closes
    juce::Timer::callAfterDelay(100, [this]() {
        // Only apply non-metronome settings to avoid toggling metronome state
        // when closing the settings window
        lookAndFeel.updateTheme();
        
        // Apply BPM from settings if it changed
        if (currentBPM != settingsManager.getDefaultBPM()) {
            currentBPM = settingsManager.getDefaultBPM();
            // bpmSlider.setValue(static_cast<float>(currentBPM), juce::dontSendNotification); // Corrected type conversion // TODO: impl
            audioEngine.setBPM(currentBPM);
        }
        
        // Update font size
        // bpmLabel.setFont(juce::Font({}, static_cast<float>(settingsManager.getFontSize()), juce::Font::plain)); // Corrected constructor usage
        
        // Repaint to apply visual changes
        repaint();
    });
}

void MainComponent::applySettings()
{
    // Update the look and feel to apply theme changes
    lookAndFeel.updateTheme();
    
    // Apply BPM from settings if it changed
    if (currentBPM != settingsManager.getDefaultBPM()) {
        currentBPM = settingsManager.getDefaultBPM();
        // bpmSlider.setValue(static_cast<float>(currentBPM), juce::dontSendNotification); // Corrected type conversion
        audioEngine.setBPM(currentBPM);
    }
    
    // Apply metronome state from settings
    metronomeActive = settingsManager.getDefaultMetronomeEnabled();
    metronomeButton.setToggleState(metronomeActive, juce::dontSendNotification);
    audioEngine.setMetronomeActive(metronomeActive);
    
    // Update font size
    // bpmLabel.setFont(juce::Font({}, static_cast<float>(settingsManager.getFontSize()), juce::Font::plain)); // Corrected constructor usage
    
    // Repaint to apply visual changes
    repaint();
}

// Add the implementation of isTrackSelectionActive
bool MainComponent::isTrackSelectionActive() const
{
    juce::String currentEffect = menuState.getCurrentEffectName();
    if (currentEffect.isEmpty())
        return false;
        
    auto it = trackEffectSelectionActive.find(currentEffect);
    return (it != trackEffectSelectionActive.end()) ? it->second : false;
}

// Set value knob to show current track's parameter value when track selected
void MainComponent::handleTrackSelection(int trackIndex)
{
    // Update the MenuStateManager with which track we're editing
    menuState.setCurrentEditingTrack(trackIndex);
    
    // If we're in track effect edit mode, update the UI to show parameters for the selected track
    if (menuState.currentMode == MenuStateManager::MenuMode::TrackFxEdit || 
        menuState.currentMode == MenuStateManager::MenuMode::TrackFxParamValue) {
        
        // Update value knob to show current track's parameter value
        auto effectName = menuState.getCurrentEffectName();
        if (!effectName.isEmpty()) {
            auto paramInfo = menuState.getCurrentParameterInfo();
            if (!paramInfo.label.isEmpty()) {
                // Get the normalized value for this track's parameter
                float normalizedValue = menuState.getEffectParams(effectName, false)
                                                .params[menuState.currentParamIndex];
                
                // Update value knob to show the correct parameter value
                valueKnob.setValue(normalizedValue, juce::dontSendNotification);
            }
        }
    }
    
    // Update UI to reflect the change
    displayBox.setText(getDisplayText());
}