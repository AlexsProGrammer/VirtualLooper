/*
  ==============================================================================

    MainComponent.cpp
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Implementation of the main component

  ==============================================================================
*/

#include "MainComponent.h"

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
    : currentBPM(120),
      metronomeActive(false),
      metronomeVolume(0.7f),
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
        // Specify the number of input and output channels
        setAudioChannels (2, 2);
    }
    
    // Removed the following line because it interfered with menu actions:
    // setLookAndFeel(&getLookAndFeel());
    
    // Initialize the menu bar
    createMenuBar();
    addAndMakeVisible(menuBar);
    
    // Initialize input level knob
    inputLevelKnob.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    inputLevelKnob.setRange(0.0, 1.0, 0.01);
    inputLevelKnob.setValue(0.75);
    inputLevelKnob.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 20);
    inputLevelKnob.setColour(juce::Slider::textBoxTextColourId, juce::Colours::white);
    inputLevelKnob.setColour(juce::Slider::rotarySliderFillColourId, juce::Colours::orange);
    inputLevelKnob.setColour(juce::Slider::thumbColourId, juce::Colours::orange);
    inputLevelKnob.setTextValueSuffix(" In");
    inputLevelKnob.addListener(&audioEngine);
    addAndMakeVisible(inputLevelKnob);
    
    // Initialize effects panels
    inputEffectsPanel.reset(new EffectsPanel("Input Effects", true));
    trackEffectsPanel.reset(new EffectsPanel("Track Effects", false));
    addAndMakeVisible(inputEffectsPanel.get());
    addAndMakeVisible(trackEffectsPanel.get());
    
    // Initialize BPM controls
    bpmLabel.setText("BPM:", juce::dontSendNotification);
    bpmLabel.setFont(juce::Font(16.0f));
    bpmLabel.setJustificationType(juce::Justification::centredRight);
    bpmLabel.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(bpmLabel);
    
    bpmSlider.setSliderStyle(juce::Slider::IncDecButtons);
    bpmSlider.setRange(60.0, 200.0, 1.0);
    bpmSlider.setValue(currentBPM);
    bpmSlider.setTextBoxStyle(juce::Slider::TextBoxLeft, false, 60, 24);
    bpmSlider.setColour(juce::Slider::textBoxTextColourId, juce::Colours::white);
    bpmSlider.onValueChange = [this] { 
        currentBPM = static_cast<int>(bpmSlider.getValue());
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
    
    // Initialize main volume slider
    mainVolumeSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    mainVolumeSlider.setRange(0.0, 1.0, 0.01);
    mainVolumeSlider.setValue(0.75);
    mainVolumeSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    mainVolumeSlider.setColour(juce::Slider::thumbColourId, juce::Colours::white);
    mainVolumeSlider.onValueChange = [this] {
        audioEngine.setMainVolume(mainVolumeSlider.getValue());
    };
    addAndMakeVisible(mainVolumeSlider);
    
    // Initialize loop tracks
    for (int i = 0; i < NUM_LOOP_TRACKS; ++i)
    {
        loopTracks[i].reset(new LoopTrackComponent(i, audioEngine));
        addAndMakeVisible(loopTracks[i].get());
    }
    
    // Start the timer for UI updates
    startTimer(50); // 50ms = 20 updates per second

    // Debug logging
    DBG("MainComponent initialized successfully.");
    
    // Set the component size
    setSize (900, 700);
}

MainComponent::~MainComponent()
{
    // Stop timer
    stopTimer();
    
    // Shutdown audio
    shutdownAudio();
}

//==============================================================================
void MainComponent::prepareToPlay (int samplesPerBlockExpected, double sampleRate)
{
    // Initialize audio engine with current settings
    audioEngine.prepareToPlay(samplesPerBlockExpected, sampleRate);
    audioEngine.setBPM(currentBPM);
    audioEngine.setMetronomeActive(metronomeActive);
}

void MainComponent::getNextAudioBlock (const juce::AudioSourceChannelInfo& bufferToFill)
{
    // Let the audio engine handle all audio processing
    audioEngine.getNextAudioBlock(bufferToFill);
}

void MainComponent::releaseResources()
{
    // Release audio engine resources
    audioEngine.releaseResources();
}

//==============================================================================
void MainComponent::paint (juce::Graphics& g)
{
    // Fill background with dark color
    g.fillAll (juce::Colour(40, 40, 40));
    
    // Draw section dividers
    g.setColour(juce::Colours::grey);
    g.drawLine(0, 100, getWidth(), 100, 1.0f);  // Top section divider
    g.drawLine(0, 200, getWidth(), 200, 1.0f);  // Middle section divider
}

void MainComponent::resized()
{
    auto area = getLocalBounds();
    
    // Position the menu bar at the top
    // jassert(menuBar != nullptr);
    menuBar.setBounds(area.removeFromTop(30));
    
    // Top section
    auto topSection = area.removeFromTop(70);
    
    // Input level knob on the left
    // jassert(inputLevelKnob != nullptr);
    inputLevelKnob.setBounds(topSection.removeFromLeft(100).reduced(10));
    
    // Effects panels
    auto effectsArea = topSection.reduced(10, 5);
    auto halfWidth = effectsArea.getWidth() / 2;
    if (inputEffectsPanel != nullptr)
        inputEffectsPanel->setBounds(effectsArea.removeFromLeft(halfWidth));
    if (trackEffectsPanel != nullptr)
        trackEffectsPanel->setBounds(effectsArea);
    
    // Middle section
    auto middleSection = area.removeFromTop(100).reduced(10);
    
    // BPM controls
    auto bpmArea = middleSection.removeFromLeft(200);
    // jassert(bpmLabel != nullptr);
    if (&bpmLabel != nullptr)
        bpmLabel.setBounds(bpmArea.removeFromLeft(50));
    // jassert(bpmSlider != nullptr);
    if (&bpmSlider != nullptr)
        bpmSlider.setBounds(bpmArea.removeFromLeft(120));
    
    // Metronome button
    // jassert(metronomeButton != nullptr);
    if (&metronomeButton != nullptr)
        metronomeButton.setBounds(middleSection.removeFromLeft(100).reduced(5, 0));
    
    // Main volume slider
    // jassert(mainVolumeSlider != nullptr);
    if (&mainVolumeSlider != nullptr)
        mainVolumeSlider.setBounds(middleSection.removeFromRight(200).reduced(10, 30));
    
    // Bottom section - loop tracks
    auto loopTrackArea = area.reduced(10);
    int loopTrackHeight = loopTrackArea.getHeight() / NUM_LOOP_TRACKS;
    
    for (int i = 0; i < NUM_LOOP_TRACKS; ++i)
    {
        if (loopTracks[i] != nullptr)
            loopTracks[i]->setBounds(loopTrackArea.removeFromTop(loopTrackHeight).reduced(0, 5));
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
    DBG("menuItemSelected triggered with ID: " << menuItemID);
    handleMenuAction(menuItemID);
}

void MainComponent::handleMenuAction(int menuItemID)
{
    DBG("handleMenuAction triggered with ID: " << menuItemID << LoadProject);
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
                audioEngine.saveProject(file);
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
                audioEngine.loadProject(file);
                currentBPM = audioEngine.getBPM();
                bpmSlider.setValue(currentBPM, juce::dontSendNotification);
                for (int i = 0; i < NUM_LOOP_TRACKS; ++i)
                    loopTracks[i]->updateFromAudioEngine();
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
                audioEngine.exportAudio(file, isMP3);
            delete chooser;
        });
}

void MainComponent::showSettingsWindow()
{
    // Open the SettingsWindow as a modal dialog
    auto* window = new SettingsWindow(settingsManager, audioEngine);
    
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned(window);
    options.dialogTitle = "Settings";
    options.dialogBackgroundColour = juce::Colour(40, 40, 40);
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = false;
    options.launchAsync();
}

void MainComponent::timerCallback()
{
    // Update all loop track UI components
    for (auto& track : loopTracks)
    {
        track->updatePlaybackPosition();
    }
}