#include "MainComponent.h"
#include "ui/MenuStateManager.h"

MainComponent::MainComponent()
    : lookAndFeel(settingsManager),               // Pass settingsManager to LookAndFeel
      currentBPM(settingsManager.getDefaultBPM()),
      metronomeActive(settingsManager.getDefaultMetronomeEnabled()),
      metronomeVolume(settingsManager.getDefaultMetronomeVolume())
{
    setSize (1200, 500); // Adjust size as needed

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

    // Loop track creation
    for (int i = 0; i < NUM_LOOP_TRACKS; ++i)
    {
        loopTracks[i].reset(new LoopTrackComponent(i, audioEngine, settingsManager));
        addAndMakeVisible(loopTracks[i].get());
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
    valueKnob.addListener(this);
}

MainComponent::~MainComponent()
{
    setLookAndFeel(nullptr);
    shutdownAudio();
}

void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));
    g.setColour (juce::Colours::white);
    //g.setFont (15.0f);
    //g.drawFittedText ("Hello MainComponent!", getLocalBounds(), juce::Justification::centred, 1);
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

    // Add loop tracks in a bottom section
    auto loopTrackArea = totalArea.reduced(10);
    int loopTrackWidth = loopTrackArea.getWidth() / NUM_LOOP_TRACKS;

    for (int i = 0; i < NUM_LOOP_TRACKS; ++i)
    {
        if (loopTracks[i] != nullptr)
            loopTracks[i]->setBounds(loopTrackArea.removeFromLeft(loopTrackWidth).reduced(5));
    }
}

void MainComponent::prepareToPlay (int samplesPerBlockExpected, double sampleRate)
{
    audioEngine.prepareToPlay(samplesPerBlockExpected, sampleRate);
}

void MainComponent::getNextAudioBlock (const juce::AudioSourceChannelInfo& bufferToFill)
{
    // Push “raw” buffer to input visualizer first
    if (inputLevelVisualizer != nullptr)
    {
        const float* inputChannels[8];
        int numCh = bufferToFill.buffer->getNumChannels();
        for (int c = 0; c < numCh; ++c)
            inputChannels[c] = bufferToFill.buffer->getReadPointer(c, bufferToFill.startSample);
        
        inputLevelVisualizer->pushBuffer(inputChannels, numCh, bufferToFill.numSamples);
    }

    audioEngine.getNextAudioBlock(bufferToFill);

    // Then push “processed” buffer to output visualizer
    if (outputLevelVisualizer != nullptr)
    {
        const float* outputChannels[8];
        int numCh = bufferToFill.buffer->getNumChannels();
        for (int c = 0; c < numCh; ++c)
            outputChannels[c] = bufferToFill.buffer->getReadPointer(c, bufferToFill.startSample);
        
        outputLevelVisualizer->pushBuffer(outputChannels, numCh, bufferToFill.numSamples);
    }
}

void MainComponent::releaseResources()
{
    audioEngine.releaseResources();
}

void MainComponent::timerCallback()
{
    // Update loop tracks, handle effect parameters, etc.
    displayBox.setText(getDisplayText());
}

juce::Component* createMainContentComponent()
{
    return new MainComponent();
}

void MainComponent::createMenuBar()
{
    menuBar.setModel(this);
}

juce::StringArray MainComponent::getMenuBarNames()
{
    // Minimal example with two menus
    return { "File", "Settings" };
}

juce::PopupMenu MainComponent::getMenuForIndex(int menuIndex, const juce::String& /*menuName*/)
{
    juce::PopupMenu menu;
    if (menuIndex == 0)  // File
    {
        menu.addItem(1001, "Save Project...");
        menu.addItem(1002, "Load Project...");
        menu.addSeparator();
        menu.addItem(1003, "Export as WAV...");
        menu.addItem(1004, "Export as MP3...");
    }
    else if (menuIndex == 1)  // Settings
    {
        menu.addItem(1005, "Settings...");
    }
    return menu;
}

void MainComponent::menuItemSelected(int menuItemID, int /*topLevelMenuIndex*/)
{
    handleMenuAction(menuItemID);
}

void MainComponent::handleMenuAction(int menuItemID)
{
    // Minimal placeholders for file operations, etc.
    switch (menuItemID)
    {
        case 1001: /* saveProject(); */ break;
        case 1002: /* loadProject(); */ break;
        case 1003: /* exportAudio(false); */ break;
        case 1004: /* exportAudio(true); */ break;
        case 1005: /* showSettingsWindow(); */ break;
        default:   break;
    }
}

void MainComponent::buttonClicked(juce::Button* button)
{
    auto& menu = menuState;
    if (button == &inputEditButton)
    {
        menu.currentMode = MenuStateManager::MenuMode::InputFxList;
    }
    else if (button == &trackEditButton)
    {
        menu.currentMode = MenuStateManager::MenuMode::TrackFxList;
    }
    else if (button == &enterButton)
    {
        using MM = MenuStateManager::MenuMode;
        if (menu.currentMode == MM::InputFxList || menu.currentMode == MM::TrackFxList)
        {
            menu.enterEffectEdit();
            
            // Set valueKnob to current param value when entering effect edit mode
            auto fxName = menu.getCurrentEffectName();
            if (menu.currentMode == MM::InputFxEdit && !fxName.isEmpty())
                valueKnob.setValue(menu.inputEffectParams[fxName].params[menu.currentParamIndex], juce::dontSendNotification);
            else if (menu.currentMode == MM::TrackFxEdit && !fxName.isEmpty())
                valueKnob.setValue(menu.trackEffectParams[fxName].params[menu.currentParamIndex], juce::dontSendNotification);
        }
        // ...existing code for entering parameter value mode...
        else if (menu.currentMode == MM::InputFxEdit || menu.currentMode == MM::TrackFxEdit)
        {
            // Store the current parameter value before entering edit mode
            auto fxName = menu.getCurrentEffectName();
            float currentValue = 0.5f;
            
            if (menu.currentMode == MM::InputFxEdit)
                currentValue = menu.inputEffectParams[fxName].params[menu.currentParamIndex];
            else
                currentValue = menu.trackEffectParams[fxName].params[menu.currentParamIndex];
                
            menu.enterParameterValueEdit();
            
            // When entering parameter editing mode, set the knob to the current value
            valueKnob.setValue(currentValue, juce::dontSendNotification);
        }
        else if (menu.currentMode == MM::InputFxParamValue || menu.currentMode == MM::TrackFxParamValue)
        {
            // When confirming with ENTER, explicitly save the current knob value
            float newValue = static_cast<float>(valueKnob.getValue());
            auto fxName = menu.getCurrentEffectName();
            
            if (menu.currentMode == MM::InputFxParamValue)
                menu.inputEffectParams[fxName].params[menu.currentParamIndex] = newValue;
            else
                menu.trackEffectParams[fxName].params[menu.currentParamIndex] = newValue;
                
            menu.confirmParameterValue();
        }
    }
    else if (button == &exitButton)
    {
        if (menu.currentMode == MenuStateManager::MenuMode::InputFxParamValue
         || menu.currentMode == MenuStateManager::MenuMode::TrackFxParamValue)
        {
            // On EXIT/CANCEL, do not update parameter values - original value remains
            menu.cancelParameterValue();
        }
        else
            menu.exitMenu();
    }

    displayBox.setText(getDisplayText());
}

// Cache previous parameter index to detect parameter changes
int prevParamIndex = 0;
// Add better initialization to match the sliders default value
float prevValueKnob = 0.5f;

void MainComponent::sliderValueChanged(juce::Slider* slider)
{
    // Input/output volume handling
    if (slider == &inputVolumeKnob) { audioEngine.setInputGain((float)slider->getValue()); }
    if (slider == &outputLevelKnob) { audioEngine.setMainVolume((float)slider->getValue()); }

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
                        // Update effect selection with wrap-around
                        int numEffects = (menu.currentMode == MM::InputFxList) ? 
                                        menu.inputEffects.size() : menu.trackEffects.size();
                        if (numEffects > 0)
                        {
                            int newIndex = (menu.currentEffectIndex + direction) % numEffects;
                            if (newIndex < 0) newIndex += numEffects;
                            menu.currentEffectIndex = newIndex;
                        }
                    }
                    else // MM::InputFxEdit or MM::TrackFxEdit
                    {
                        // Update parameter selection with wrap-around
                        int numParams = 10; // Max parameter count
                        int newIndex = (menu.currentParamIndex + direction) % numParams;
                        if (newIndex < 0) newIndex += numParams;
                        
                        // Save old index to detect changes
                        int oldParamIndex = menu.currentParamIndex;
                        menu.currentParamIndex = newIndex;
                        
                        // When parameter index changes, update prevParamIndex
                        if (oldParamIndex != newIndex) {
                            prevParamIndex = newIndex;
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
                // Directly use knob position as the parameter value (0.0-1.0)
                float newVal = juce::jlimit<float>(0.0f, 1.0f, currentValue);
                auto fxName = menu.getCurrentEffectName();
                
                if (!fxName.isEmpty()) {
                    // Update parameter value in real-time
                    if (menu.currentMode == MM::InputFxParamValue)
                        menu.inputEffectParams[fxName].params[menu.currentParamIndex] = newVal;
                    else
                        menu.trackEffectParams[fxName].params[menu.currentParamIndex] = newVal;
                }
                
                prevValueKnob = currentValue;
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

juce::String MainComponent::getDisplayText()
{
    using MM = MenuStateManager::MenuMode;
    auto fxName = menuState.getCurrentEffectName();
    
    // Return early if the effect name is empty to avoid crashes
    if (menuState.currentMode != MM::None && fxName.isEmpty())
        return "Invalid Effect";
        
    switch (menuState.currentMode)
    {
        case MM::None:
            return "Main Display\nBPM: " + juce::String(audioEngine.getBPM());

        case MM::InputFxList:
            return "FX::I\n< " + fxName + " >";
            
        case MM::TrackFxList:
            return "FX::T\n< " + fxName + " >";
            
        case MM::InputFxEdit:
        {
            auto& p = menuState.inputEffectParams[fxName];
            float currentValue = p.params[menuState.currentParamIndex];
            return "FX::I::" + fxName + "\n< Param"
                 + juce::String(menuState.currentParamIndex + 1)
                 + " = " + juce::String(currentValue, 2) + " >";  // Display with 2 decimal places
        }
        
        case MM::TrackFxEdit:
        {
            auto& p = menuState.trackEffectParams[fxName];
            float currentValue = p.params[menuState.currentParamIndex];
            return "FX::T::" + fxName + "\n< Param"
                 + juce::String(menuState.currentParamIndex + 1)
                 + " = " + juce::String(currentValue, 2) + " >";  // Display with 2 decimal places
        }
        
        case MM::InputFxParamValue:
        {
            auto& p = menuState.inputEffectParams[fxName];
            float currentValue = p.params[menuState.currentParamIndex];
            return "FX::I::" + fxName
                 + "::Param" + juce::String(menuState.currentParamIndex + 1)
                 + "\nvalue = < " + juce::String(currentValue, 2) + " >";  // Display with 2 decimal places
        }
        
        case MM::TrackFxParamValue:
        {
            auto& p = menuState.trackEffectParams[fxName];
            float currentValue = p.params[menuState.currentParamIndex];
            return "FX::T::" + fxName
                 + "::Param" + juce::String(menuState.currentParamIndex + 1)
                 + "\nvalue = < " + juce::String(currentValue, 2) + " >";  // Display with 2 decimal places
        }
    }
    return {};
}