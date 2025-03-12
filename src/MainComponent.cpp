/*
  ==============================================================================

    MainComponent.cpp
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Implementation of the main component

  ==============================================================================
*/

#include "MainComponent.h"
#include "AudioDevice.h" // Add this include for AudioDeviceHelper

enum MenuIDs
{
    SaveProject = 1001,
    LoadProject,
    ExportWAV,
    ExportMP3,
    Settings
};

//==============================================================================
MainComponent::MainComponent()
    : lookAndFeel(settingsManager),
      currentBPM(settingsManager.getDefaultBPM()),  // Use settings default BPM
      metronomeActive(settingsManager.getDefaultMetronomeEnabled()),  // Use settings metronome state
      metronomeVolume(settingsManager.getDefaultMetronomeVolume()),
      metronomeCounter(0)
{
    // Some platforms require permissions to open input channels so request that here
    if (juce::RuntimePermissions::isRequired (juce::RuntimePermissions::recordAudio)
        && ! juce::RuntimePermissions::isGranted (juce::RuntimePermissions::recordAudio))
    {
        juce::RuntimePermissions::request (juce::RuntimePermissions::recordAudio,
                                          [&] (bool granted) { setAudioChannels (granted ? 2 : 0, 2); });
    }
    else
    {
        // Use the AudioDeviceHelper to configure and log devices
        AudioDeviceHelper::logAllAudioDevices(deviceManager);
        AudioDeviceHelper::configureDefaultDevice(deviceManager);

        // Now set up audio channels with the configured device
        setAudioChannels(2, 2);
        
        // Log additional diagnostic information after setup
        juce::Timer::callAfterDelay(500, [this]() {
            juce::AudioDeviceManager::AudioDeviceSetup setup;
            deviceManager.getAudioDeviceSetup(setup);
            
            juce::String setupInfo = "Audio setup confirmed:\n";
            setupInfo += "- Input device: " + setup.inputDeviceName + "\n";
            setupInfo += "- Output device: " + setup.outputDeviceName + "\n";
            setupInfo += "- Sample rate: " + juce::String(setup.sampleRate) + " Hz\n";
            setupInfo += "- Buffer size: " + juce::String(setup.bufferSize) + " samples\n";
            setupInfo += "- Active input channels: " + juce::String(setup.inputChannels.countNumberOfSetBits()) + "\n";
            setupInfo += "- Active output channels: " + juce::String(setup.outputChannels.countNumberOfSetBits());
            
            juce::Logger::writeToLog(setupInfo);
        });
    }
    
    // Apply the custom look and feel
    setLookAndFeel(&lookAndFeel);
    
    // Initialize the menu bar
    createMenuBar();
    addAndMakeVisible(menuBar);
    
    // Initialize input level knob
    inputLevelKnob.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    inputLevelKnob.setRange(0.0, 1.0, 0.01);
    inputLevelKnob.setValue(settingsManager.getDefaultInputGain());  // Use settings default gain
    inputLevelKnob.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 20);
    inputLevelKnob.setColour(juce::Slider::textBoxTextColourId, juce::Colours::white);
    inputLevelKnob.setColour(juce::Slider::rotarySliderFillColourId, juce::Colours::orange);
    inputLevelKnob.setColour(juce::Slider::thumbColourId, juce::Colours::orange);
    inputLevelKnob.setTextValueSuffix(" In");
    inputLevelKnob.addListener(this); // Instead of &audioEngine
    addAndMakeVisible(inputLevelKnob);
    
    // Initialize input level visualizer
    inputLevelVisualizer = std::make_unique<AdvancedAudioVisualizerComponent>();
    inputLevelVisualizer->setNumBars(6); // Use fewer bars for a more compact display
    inputLevelVisualizer->setThresholds(0.65f, 0.85f); // Blue up to 65%, yellow to 85%, then red
    addAndMakeVisible(*inputLevelVisualizer);
    
    // Initialize effects panels
    inputEffectsPanel.reset(new EffectsPanel("Input Effects", true));
    trackEffectsPanel.reset(new EffectsPanel("Track Effects", false));
    
    // Connect effects panels to the audio engine
    inputEffectsPanel->connectToAudioEngine(&audioEngine);
    trackEffectsPanel->connectToAudioEngine(&audioEngine);
    
    addAndMakeVisible(inputEffectsPanel.get());
    addAndMakeVisible(trackEffectsPanel.get());
    
    // Initialize BPM controls
    bpmLabel.setText("BPM:", juce::dontSendNotification);
    bpmLabel.setFont(juce::Font(juce::Font::getDefaultSansSerifFontName(), 
                               static_cast<float>(settingsManager.getFontSize()), 
                               juce::Font::plain));
    bpmLabel.setJustificationType(juce::Justification::centredRight);
    bpmLabel.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(bpmLabel);
    
    bpmSlider.setSliderStyle(juce::Slider::IncDecButtons);
    bpmSlider.setRange(60.0, 200.0, 1.0);
    bpmSlider.setValue(static_cast<float>(currentBPM)); // Corrected type conversion
    bpmSlider.setTextBoxStyle(juce::Slider::TextBoxLeft, false, 60, 24);
    bpmSlider.setColour(juce::Slider::textBoxTextColourId, juce::Colours::white);
    bpmSlider.onValueChange = [this] { 
        currentBPM = static_cast<int>(bpmSlider.getValue()); // Corrected type conversion
        audioEngine.setBPM(currentBPM);
    };
    addAndMakeVisible(bpmSlider);
    
    // Initialize metronome button
    metronomeButton.setButtonText("Metronome");
    metronomeButton.setToggleState(metronomeActive, juce::dontSendNotification);
    metronomeButton.onStateChange = [this] {
        metronomeActive = metronomeButton.getToggleState();
        audioEngine.setMetronomeActive(metronomeActive);
    };
    addAndMakeVisible(metronomeButton);
    
    // Initialize main volume slider - CHANGED TO ROTARY KNOB
    mainVolumeSlider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    mainVolumeSlider.setRange(0.0, 1.0, 0.01);
    mainVolumeSlider.setValue(static_cast<float>(settingsManager.getDefaultMainVolume()));
    mainVolumeSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 20);
    mainVolumeSlider.setColour(juce::Slider::textBoxTextColourId, juce::Colours::white);
    mainVolumeSlider.setColour(juce::Slider::rotarySliderFillColourId, juce::Colours::lightgreen);
    mainVolumeSlider.setColour(juce::Slider::thumbColourId, juce::Colours::lightgreen);
    mainVolumeSlider.setTextValueSuffix(" Out");
    mainVolumeSlider.onValueChange = [this] {
        audioEngine.setMainVolume(static_cast<float>(mainVolumeSlider.getValue()));
    };
    addAndMakeVisible(mainVolumeSlider);
    
    // Initialize output level visualizer
    outputLevelVisualizer = std::make_unique<AdvancedAudioVisualizerComponent>();
    outputLevelVisualizer->setNumBars(6); // Use more bars for main output
    outputLevelVisualizer->setThresholds(0.65f, 0.85f);
    addAndMakeVisible(*outputLevelVisualizer);
    
    // Initialize loop tracks
    for (int i = 0; i < NUM_LOOP_TRACKS; ++i)
    {
        loopTracks[i].reset(new LoopTrackComponent(i, audioEngine, settingsManager));
        
        // Connect each loop track to the track effects panel
        loopTracks[i]->setEffectsPanel(trackEffectsPanel.get());
        
        addAndMakeVisible(loopTracks[i].get());
        
        // Remove track visualizer creation and initialization
    }
    
    // Start the timer for UI updates
    startTimer(50); // 50ms = 20 updates per second

    // Set the component size
    setSize (900, 700);
    
    // Set initial engine parameters from settings
    audioEngine.setBPM(currentBPM);
    audioEngine.setMetronomeActive(metronomeActive);
    audioEngine.setMetronomeVolume(metronomeVolume);
    audioEngine.setInputGain(settingsManager.getDefaultInputGain());
    audioEngine.setMainVolume(settingsManager.getDefaultMainVolume());
}

MainComponent::~MainComponent()
{
    // Stop timer
    stopTimer();
    
    // Remove the custom look and feel
    setLookAndFeel(nullptr);
    
    // Shutdown audio
    shutdownAudio();
}

//==============================================================================
void MainComponent::prepareToPlay (int samplesPerBlockExpected, double sampleRate)
{
    // Log audio setup for debugging
    juce::Logger::writeToLog("prepareToPlay called with sample rate: " + juce::String(sampleRate) + 
                         ", block size: " + juce::String(samplesPerBlockExpected));

    // Initialize audio engine with current settings
    audioEngine.prepareToPlay(samplesPerBlockExpected, sampleRate);
    audioEngine.setBPM(currentBPM);
    audioEngine.setMetronomeActive(metronomeActive);
    
    // Make sure the effects panels are updated
    if (inputEffectsPanel != nullptr)
        inputEffectsPanel->updateEffectStates();
        
    if (trackEffectsPanel != nullptr)
        trackEffectsPanel->updateEffectStates();
        
    // Set input gain from slider
    audioEngine.setInputGain(static_cast<float>(inputLevelKnob.getValue()));
    
    // Log success message
    juce::Logger::writeToLog("Audio initialized successfully");
}

void MainComponent::getNextAudioBlock (const juce::AudioSourceChannelInfo& bufferToFill)
{
    // Log buffer configuration to verify it
    static bool logOnce = true;
    if (logOnce) {
        juce::Logger::writeToLog("AudioBuffer: numChannels = " + juce::String(bufferToFill.buffer->getNumChannels()) + 
                             ", numSamples = " + juce::String(bufferToFill.numSamples));
        
        // Check for signal on the input
        if (bufferToFill.buffer->getNumChannels() > 0) {
            float peakLevel = bufferToFill.buffer->getMagnitude(0, bufferToFill.startSample, bufferToFill.numSamples);
            juce::Logger::writeToLog("Input signal peak: " + juce::String(peakLevel));
        }
        
        logOnce = false;
    }
    
    // Push the input buffer to the input visualizer before processing - safely
    if (inputLevelVisualizer != nullptr && 
        bufferToFill.buffer != nullptr && 
        bufferToFill.buffer->getNumChannels() > 0) {
        
        // Create a temporary copy of the buffer to apply gain for visualization
        juce::AudioBuffer<float> visualizerBuffer;
        visualizerBuffer.makeCopyOf(*bufferToFill.buffer);
        
        // Apply input gain to the visualization buffer
        float inputGain = static_cast<float>(inputLevelKnob.getValue());
        visualizerBuffer.applyGain(inputGain);
        
        // Safer approach - pass the modified buffer to pushBuffer with complete validity checks
        try {
            inputLevelVisualizer->pushBuffer(
                visualizerBuffer.getArrayOfReadPointers(), 
                visualizerBuffer.getNumChannels(), 
                visualizerBuffer.getNumSamples()
            );
        }
        catch (const std::exception& e) {
            // Log any exceptions that might occur
            juce::Logger::writeToLog("Exception in input visualizer: " + juce::String(e.what()));
            
            // Fall back to direct level setting
            float level = visualizerBuffer.getMagnitude(0, 0, bufferToFill.numSamples);
            inputLevelVisualizer->setLevel(level);
        }
    }
    
    // Make a copy of the buffer for output level measurement
    juce::AudioBuffer<float> outputBuffer;
    outputBuffer.makeCopyOf(*bufferToFill.buffer);
    
    // Let the audio engine handle all audio processing
    audioEngine.getNextAudioBlock(bufferToFill);
    
    // Push the processed buffer to the output visualizer - safely
    if (outputLevelVisualizer != nullptr && 
        bufferToFill.buffer != nullptr && 
        bufferToFill.buffer->getNumChannels() > 0) {
        
        try {
            outputLevelVisualizer->pushBuffer(
                bufferToFill.buffer->getArrayOfReadPointers(),
                bufferToFill.buffer->getNumChannels(),
                bufferToFill.numSamples
            );
        }
        catch (const std::exception& e) {
            // Log any exceptions that might occur
            juce::Logger::writeToLog("Exception in output visualizer: " + juce::String(e.what()));
            
            // Fall back to direct level setting
            float level = bufferToFill.buffer->getMagnitude(0, bufferToFill.startSample, bufferToFill.numSamples);
            outputLevelVisualizer->setLevel(level);
        }
    }
}

void MainComponent::releaseResources()
{
    // Release audio engine resources
    audioEngine.releaseResources();
}

//==============================================================================
void MainComponent::paint (juce::Graphics& g)
{
    // Fill background with current theme background color
    if (settingsManager.isDarkModeEnabled()) {
        g.fillAll(juce::Colour(40, 40, 40));
    } else {
        g.fillAll(juce::Colour(240, 240, 240));
    }
    
    // Draw section dividers with appropriate color
    juce::Colour dividerColor = settingsManager.isDarkModeEnabled() ? juce::Colours::grey : juce::Colours::lightgrey;
    g.setColour(dividerColor);
    g.drawLine(0, 180, getWidth(), 180, 1.0f);  // Top section divider
    g.drawLine(0, 260, getWidth(), 260, 1.0f);  // Middle section divider
}

void MainComponent::resized()
{
    auto area = getLocalBounds();
    
    // Position the menu bar at the top
    menuBar.setBounds(area.removeFromTop(30));
    
    // Top section - Increase height from 145 to 150 for better effects panel visibility
    auto topSection = area.removeFromTop(150);
    
    // Input level knob and visualizer on the left
    auto inputArea = topSection.removeFromLeft(120);
    inputLevelKnob.setBounds(inputArea.removeFromTop(100).reduced(15));
    
    // Place input level visualizer below the knob
    inputLevelVisualizer->setBounds(inputArea.removeFromTop(40).reduced(15, 0));
    
    // ADDED: Main volume knob and visualizer on the right
    auto outputArea = topSection.removeFromRight(120);
    mainVolumeSlider.setBounds(outputArea.removeFromTop(100).reduced(15));
    
    // Move output level visualizer to be under main volume knob
    if (outputLevelVisualizer != nullptr)
        outputLevelVisualizer->setBounds(outputArea.removeFromTop(40).reduced(15, 0));
    
    // Effects panels - use remaining space in the middle
    auto effectsArea = topSection.reduced(5, 2);
    auto halfWidth = effectsArea.getWidth() / 2;
    if (inputEffectsPanel != nullptr)
        inputEffectsPanel->setBounds(effectsArea.removeFromLeft(halfWidth).reduced(2, 0));
    if (trackEffectsPanel != nullptr)
        trackEffectsPanel->setBounds(effectsArea.reduced(2, 0));
    
    // Middle section
    auto middleSection = area.removeFromTop(80).reduced(10);
    
    // BPM controls
    auto bpmArea = middleSection.removeFromLeft(200);
    if (&bpmLabel != nullptr)
        bpmLabel.setBounds(bpmArea.removeFromLeft(50));
    if (&bpmSlider != nullptr)
        bpmSlider.setBounds(bpmArea.removeFromLeft(120));
    
    // Metronome button
    if (&metronomeButton != nullptr)
        metronomeButton.setBounds(middleSection.removeFromLeft(100).reduced(5, 0));
    
    // Remove old main volume slider positioning
    // auto volumeArea = middleSection.removeFromRight(240);
    // if (outputLevelVisualizer != nullptr)
    //     outputLevelVisualizer->setBounds(volumeArea.removeFromLeft(60).reduced(5, 5));
    // if (&mainVolumeSlider != nullptr)
    //     mainVolumeSlider.setBounds(volumeArea.reduced(10, 30));
    
    // Bottom section - loop tracks
    auto loopTrackArea = area.reduced(10);
    int loopTrackHeight = loopTrackArea.getHeight() / NUM_LOOP_TRACKS;
    
    for (int i = 0; i < NUM_LOOP_TRACKS; ++i)
    {
        if (loopTracks[i] != nullptr) {
            auto trackBounds = loopTrackArea.removeFromTop(loopTrackHeight).reduced(0, 2);
            
            // Remove visualizer positioning
            
            // Position the main track component (full width now)
            loopTracks[i]->setBounds(trackBounds);
        }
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
                bpmSlider.setValue(static_cast<double>(currentBPM), juce::dontSendNotification);
                
                // Update all loop tracks and effect panels
                for (int i = 0; i < NUM_LOOP_TRACKS; ++i)
                    loopTracks[i]->updateFromAudioEngine();
                
                if (inputEffectsPanel != nullptr)
                    inputEffectsPanel->updateEffectStates();
                
                if (trackEffectsPanel != nullptr)
                    trackEffectsPanel->updateEffectStates();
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
            bpmSlider.setValue(static_cast<float>(currentBPM), juce::dontSendNotification); // Corrected type conversion
            audioEngine.setBPM(currentBPM);
        }
        
        // Update font size
        bpmLabel.setFont(juce::Font({}, static_cast<float>(settingsManager.getFontSize()), juce::Font::plain)); // Corrected constructor usage
        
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
        bpmSlider.setValue(static_cast<float>(currentBPM), juce::dontSendNotification); // Corrected type conversion
        audioEngine.setBPM(currentBPM);
    }
    
    // Apply metronome state from settings
    metronomeActive = settingsManager.getDefaultMetronomeEnabled();
    metronomeButton.setToggleState(metronomeActive, juce::dontSendNotification);
    audioEngine.setMetronomeActive(metronomeActive);
    
    // Update font size
    bpmLabel.setFont(juce::Font({}, static_cast<float>(settingsManager.getFontSize()), juce::Font::plain)); // Corrected constructor usage
    
    // Repaint to apply visual changes
    repaint();
}

void MainComponent::timerCallback()
{
    // Update all loop track UI components
    for (auto& track : loopTracks)
    {
        track->updatePlaybackPosition();
    }
    
    // Update effect panels
    if (inputEffectsPanel != nullptr && trackEffectsPanel != nullptr)
    {
        // Only update the panels if they have active effects
        if (inputEffectsPanel->hasActiveEffects())
            inputEffectsPanel->updateEffectStates();
            
        if (trackEffectsPanel->hasSelectedTracks())
            trackEffectsPanel->updateEffectStates();
    }
    
    // Update visualizers with real audio engine data
    
    // Update the input level visualizer with actual input level
    if (inputLevelVisualizer != nullptr) {
        // Get the real input level from the audio engine
        float inputLevel = audioEngine.getInputLevel();
        
        // Apply the input gain setting to accurately reflect what will be recorded
        float inputGain = static_cast<float>(inputLevelKnob.getValue());
        inputLevel *= inputGain; // Apply input gain to visualizer level
        
        // Set the visualizer level - only apply a small amount of variation to show activity
        // but maintain the accurate representation of the actual input level
        if (inputLevel > 0.001f) { // Only add minor variation if there's actual signal
            float randomFactor = 0.95f + 0.05f * (float)std::rand() / RAND_MAX;
            inputLevel *= randomFactor;
        }
        
        inputLevelVisualizer->setLevel(inputLevel);
    }
    
    // Update the output level visualizer with actual output level
    if (outputLevelVisualizer != nullptr) {
        // Get the real output level from the audio engine
        float outputLevel = audioEngine.getOutputLevel();
        
        // Set the visualizer level - use actual output level with minimal variation
        if (outputLevel > 0.001f) { // Only add minor variation if there's actual signal
            float randomFactor = 0.95f + 0.05f * (float)std::rand() / RAND_MAX;
            outputLevel *= randomFactor;
        }
        
        outputLevelVisualizer->setLevel(outputLevel);
    }
    
    // Update loop tracks with audio engine state
    for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
        if (loopTracks[i] != nullptr) {
            loopTracks[i]->updateFromAudioEngine();
        }
    }
}

void MainComponent::sliderValueChanged(juce::Slider* slider)
{
    if (slider == &inputLevelKnob)
    {
        audioEngine.setInputGain(static_cast<float>(slider->getValue()));
    }
}