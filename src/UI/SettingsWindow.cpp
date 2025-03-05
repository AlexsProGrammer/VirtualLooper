/*
  ==============================================================================

    SettingsWindow.cpp
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Implementation of the settings window

  ==============================================================================
*/

#include "SettingsWindow.h"

//==============================================================================
SettingsWindow::SettingsWindow(SettingsManager& settingsManagerToUse, AudioEngine& audioEngineToUse)
    : settingsManager(settingsManagerToUse),
      audioEngine(audioEngineToUse)
{
    // Initialize the tabbed component
    tabs = std::make_unique<juce::TabbedComponent>(juce::TabbedButtonBar::TabsAtTop);
    
    // Create the tabs
    auto audioTab = new juce::Component();
    auto appearanceTab = new juce::Component();
    auto defaultsTab = new juce::Component();
    
    // Add tabs to the tabbed component
    tabs->addTab("Audio", juce::Colours::darkgrey, audioTab, true);
    tabs->addTab("Appearance", juce::Colours::darkgrey, appearanceTab, true);
    tabs->addTab("Defaults", juce::Colours::darkgrey, defaultsTab, true);
    
    // Initialize the device manager
    deviceManager.initialiseWithDefaultDevices(2, 2);
    settingsManager.applyAudioSettings(deviceManager);
    
    // Set up the content of each tab
    setupAudioTab();
    setupAppearanceTab();
    setupDefaultsTab();
    
    // Add the tabbed component to this component
    addAndMakeVisible(tabs.get());
    
    // Update UI with current settings
    updateUIFromSettings();
    
    // Set window size
    setSize(600, 500);
}

SettingsWindow::~SettingsWindow()
{
    // Save settings when window is closed
    applySettings();
}

//==============================================================================
void SettingsWindow::paint(juce::Graphics& g)
{
    // Fill background
    g.fillAll(juce::Colour(40, 40, 40));
}

void SettingsWindow::resized()
{
    // Make the tabbed component fill the window
    tabs->setBounds(getLocalBounds().reduced(4));
}

//==============================================================================
void SettingsWindow::setupAudioTab()
{
    auto* tab = tabs->getTabContentComponent(0);
    
    // Create components for audio settings
    inputDeviceComboBox = std::make_unique<juce::ComboBox>("inputDeviceCombo");
    outputDeviceComboBox = std::make_unique<juce::ComboBox>("outputDeviceCombo");
    sampleRateComboBox = std::make_unique<juce::ComboBox>("sampleRateCombo");
    bufferSizeComboBox = std::make_unique<juce::ComboBox>("bufferSizeCombo");
    audioSettingsButton = std::make_unique<juce::TextButton>("Show Audio Settings...");
    audioDeviceInfoLabel = std::make_unique<juce::Label>("audioInfo", "");
    
    // Add listeners
    inputDeviceComboBox->addListener(this);
    outputDeviceComboBox->addListener(this);
    sampleRateComboBox->addListener(this);
    bufferSizeComboBox->addListener(this);
    audioSettingsButton->addListener(this);
    
    // Set up labels
    auto* inputLabel = new juce::Label("", "Input Device:");
    inputLabel->attachToComponent(inputDeviceComboBox.get(), true);
    
    auto* outputLabel = new juce::Label("", "Output Device:");
    outputLabel->attachToComponent(outputDeviceComboBox.get(), true);
    
    auto* sampleRateLabel = new juce::Label("", "Sample Rate:");
    sampleRateLabel->attachToComponent(sampleRateComboBox.get(), true);
    
    auto* bufferSizeLabel = new juce::Label("", "Buffer Size:");
    bufferSizeLabel->attachToComponent(bufferSizeComboBox.get(), true);
    
    // Add common sample rates
    sampleRateComboBox->addItem("44100 Hz", 44100);
    sampleRateComboBox->addItem("48000 Hz", 48000);
    sampleRateComboBox->addItem("88200 Hz", 88200);
    sampleRateComboBox->addItem("96000 Hz", 96000);
    
    // Add common buffer sizes
    bufferSizeComboBox->addItem("128 samples", 128);
    bufferSizeComboBox->addItem("256 samples", 256);
    bufferSizeComboBox->addItem("512 samples", 512);
    bufferSizeComboBox->addItem("1024 samples", 1024);
    bufferSizeComboBox->addItem("2048 samples", 2048);
    
    // Add components to tab
    tab->addAndMakeVisible(inputDeviceComboBox.get());
    tab->addAndMakeVisible(outputDeviceComboBox.get());
    tab->addAndMakeVisible(sampleRateComboBox.get());
    tab->addAndMakeVisible(bufferSizeComboBox.get());
    tab->addAndMakeVisible(audioSettingsButton.get());
    tab->addAndMakeVisible(audioDeviceInfoLabel.get());
    tab->addAndMakeVisible(inputLabel);
    tab->addAndMakeVisible(outputLabel);
    tab->addAndMakeVisible(sampleRateLabel);
    tab->addAndMakeVisible(bufferSizeLabel);
    
    // Position components
    const int labelWidth = 120;
    const int controlHeight = 24;
    const int controlWidth = 250;
    const int ySpacing = 40;
    
    inputDeviceComboBox->setBounds(labelWidth, 20, controlWidth, controlHeight);
    outputDeviceComboBox->setBounds(labelWidth, 20 + ySpacing, controlWidth, controlHeight);
    sampleRateComboBox->setBounds(labelWidth, 20 + ySpacing * 2, controlWidth, controlHeight);
    bufferSizeComboBox->setBounds(labelWidth, 20 + ySpacing * 3, controlWidth, controlHeight);
    audioSettingsButton->setBounds(labelWidth, 20 + ySpacing * 4, 200, controlHeight);
    audioDeviceInfoLabel->setBounds(20, 20 + ySpacing * 5, controlWidth + labelWidth, controlHeight * 2);
    
    // Refresh available devices
    refreshAudioDevices();
}

void SettingsWindow::setupAppearanceTab()
{
    auto* tab = tabs->getTabContentComponent(1);
    
    // Create components for appearance settings
    darkModeToggle = std::make_unique<juce::ToggleButton>("Dark Mode");
    fontSizeSlider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
    
    // Set up color selectors
    primaryColorSelector = std::make_unique<juce::ColourSelector>(juce::ColourSelector::showColourAtTop | juce::ColourSelector::showSliders | juce::ColourSelector::showColourspace);
    secondaryColorSelector = std::make_unique<juce::ColourSelector>(juce::ColourSelector::showColourAtTop | juce::ColourSelector::showSliders | juce::ColourSelector::showColourspace);
    
    // Set up font size slider
    fontSizeSlider->setRange(10, 24, 1);
    fontSizeSlider->setTextValueSuffix(" pt");
    fontSizeSlider->addListener(this);
    
    // Add listeners
    darkModeToggle->addListener(this);
    primaryColorSelector->addChangeListener(this);
    secondaryColorSelector->addChangeListener(this);
    
    // Set up labels
    auto* fontSizeLabel = new juce::Label("", "Font Size:");
    fontSizeLabel->attachToComponent(fontSizeSlider.get(), true);
    
    auto* primaryColorLabel = new juce::Label("", "Primary Color:");
    primaryColorLabel->setBounds(20, 150, 120, 24);
    
    auto* secondaryColorLabel = new juce::Label("", "Secondary Color:");
    secondaryColorLabel->setBounds(20, 280, 120, 24);
    
    // Add components to tab
    tab->addAndMakeVisible(darkModeToggle.get());
    tab->addAndMakeVisible(fontSizeSlider.get());
    tab->addAndMakeVisible(primaryColorSelector.get());
    tab->addAndMakeVisible(secondaryColorSelector.get());
    tab->addAndMakeVisible(fontSizeLabel);
    tab->addAndMakeVisible(primaryColorLabel);
    tab->addAndMakeVisible(secondaryColorLabel);
    
    // Position components
    const int labelWidth = 120;
    const int controlHeight = 24;
    
    darkModeToggle->setBounds(20, 20, 200, controlHeight);
    fontSizeSlider->setBounds(labelWidth, 60, 200, controlHeight);
    primaryColorSelector->setBounds(20, 180, 300, 100);
    secondaryColorSelector->setBounds(20, 310, 300, 100);
}

void SettingsWindow::setupDefaultsTab()
{
    auto* tab = tabs->getTabContentComponent(2);
    
    // Create components for default project settings
    defaultBPMSlider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
    defaultLoopLengthSlider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
    defaultMetronomeToggle = std::make_unique<juce::ToggleButton>("Enable Metronome by Default");
    
    // Set up sliders
    defaultBPMSlider->setRange(40, 300, 1);
    defaultBPMSlider->setTextValueSuffix(" BPM");
    defaultBPMSlider->addListener(this);
    
    defaultLoopLengthSlider->setRange(1, 64, 1);
    defaultLoopLengthSlider->setTextValueSuffix(" beats");
    defaultLoopLengthSlider->addListener(this);
    
    // Add listeners
    defaultMetronomeToggle->addListener(this);
    
    // Set up labels
    auto* bpmLabel = new juce::Label("", "Default BPM:");
    bpmLabel->attachToComponent(defaultBPMSlider.get(), true);
    
    auto* loopLengthLabel = new juce::Label("", "Default Loop Length:");
    loopLengthLabel->attachToComponent(defaultLoopLengthSlider.get(), true);
    
    // Add components to tab
    tab->addAndMakeVisible(defaultBPMSlider.get());
    tab->addAndMakeVisible(defaultLoopLengthSlider.get());
    tab->addAndMakeVisible(defaultMetronomeToggle.get());
    tab->addAndMakeVisible(bpmLabel);
    tab->addAndMakeVisible(loopLengthLabel);
    
    // Position components
    const int labelWidth = 150;
    const int controlHeight = 24;
    
    defaultBPMSlider->setBounds(labelWidth, 30, 200, controlHeight);
    defaultLoopLengthSlider->setBounds(labelWidth, 80, 200, controlHeight);
    defaultMetronomeToggle->setBounds(20, 140, 300, controlHeight);
}

//==============================================================================
void SettingsWindow::refreshAudioDevices()
{
    // Clear existing items
    inputDeviceComboBox->clear();
    outputDeviceComboBox->clear();
    
    // Add "Default" option
    inputDeviceComboBox->addItem("Default Input", 1);
    outputDeviceComboBox->addItem("Default Output", 1);
    
    // Get available devices
    auto& audioDeviceManager = deviceManager;
    auto* audioDeviceType = audioDeviceManager.getCurrentDeviceTypeObject();
    
    if (audioDeviceType != nullptr)
    {
        // Get list of devices
        juce::StringArray inputDeviceNames = audioDeviceType->getDeviceNames(true);
        juce::StringArray outputDeviceNames = audioDeviceType->getDeviceNames(false);
        
        // Add input devices
        for (int i = 0; i < inputDeviceNames.size(); ++i)
        {
            inputDeviceComboBox->addItem(inputDeviceNames[i], i + 2);
        }
        
        // Add output devices
        for (int i = 0; i < outputDeviceNames.size(); ++i)
        {
            outputDeviceComboBox->addItem(outputDeviceNames[i], i + 2);
        }
        
        // Select current devices
        juce::String currentInputDevice = settingsManager.getInputDeviceName();
        juce::String currentOutputDevice = settingsManager.getOutputDeviceName();
        
        if (currentInputDevice.isEmpty())
        {
            inputDeviceComboBox->setSelectedId(1); // Default
        }
        else
        {
            inputDeviceComboBox->setText(currentInputDevice, juce::dontSendNotification);
        }
        
        if (currentOutputDevice.isEmpty())
        {
            outputDeviceComboBox->setSelectedId(1); // Default
        }
        else
        {
            outputDeviceComboBox->setText(currentOutputDevice, juce::dontSendNotification);
        }
    }
    
    // Update sample rate and buffer size selections
    sampleRateComboBox->setText(juce::String(settingsManager.getDefaultSampleRate()) + " Hz", juce::dontSendNotification);
    bufferSizeComboBox->setText(juce::String(settingsManager.getDefaultBufferSize()) + " samples", juce::dontSendNotification);
    
    // Update audio device info label
    auto* currentDevice = deviceManager.getCurrentAudioDevice();
    
    if (currentDevice != nullptr)
    {
        juce::String deviceInfo;
        deviceInfo << "Current device: " << currentDevice->getName() << "\n";
        deviceInfo << "Sample rate: " << currentDevice->getCurrentSampleRate() << " Hz\n";
        deviceInfo << "Buffer size: " << currentDevice->getCurrentBufferSizeSamples() << " samples\n";
        deviceInfo << "Bit depth: " << currentDevice->getCurrentBitDepth() << " bits";
        
        audioDeviceInfoLabel->setText(deviceInfo, juce::dontSendNotification);
    }
    else
    {
        audioDeviceInfoLabel->setText("No audio device currently selected.", juce::dontSendNotification);
    }
}

//==============================================================================
void SettingsWindow::updateUIFromSettings()
{
    // Update audio settings
    refreshAudioDevices();
    
    // Update appearance settings
    darkModeToggle->setToggleState(settingsManager.isDarkModeEnabled(), juce::dontSendNotification);
    primaryColorSelector->setCurrentColour(settingsManager.getPrimaryColour());
    secondaryColorSelector->setCurrentColour(settingsManager.getSecondaryColour());
    fontSizeSlider->setValue(settingsManager.getFontSize(), juce::dontSendNotification);
    
    // Update default project settings
    defaultBPMSlider->setValue(settingsManager.getDefaultBPM(), juce::dontSendNotification);
    defaultLoopLengthSlider->setValue(settingsManager.getDefaultLoopLengthInBeats(), juce::dontSendNotification);
    defaultMetronomeToggle->setToggleState(settingsManager.getDefaultMetronomeEnabled(), juce::dontSendNotification);
}

//==============================================================================
void SettingsWindow::applySettings()
{
    // Apply audio settings
    settingsManager.setInputDeviceName(inputDeviceComboBox->getText());
    settingsManager.setOutputDeviceName(outputDeviceComboBox->getText());
    
    // Parse and set sample rate and buffer size
    juce::String sampleRateText = sampleRateComboBox->getText().upToFirstOccurrenceOf(" ", false, true);
    juce::String bufferSizeText = bufferSizeComboBox->getText().upToFirstOccurrenceOf(" ", false, true);
    
    int sampleRate = sampleRateText.getIntValue();
    int bufferSize = bufferSizeText.getIntValue();
    
    if (sampleRate > 0)
        settingsManager.setDefaultSampleRate(sampleRate);
        
    if (bufferSize > 0)
        settingsManager.setDefaultBufferSize(bufferSize);
        
    // Apply appearance settings
    settingsManager.setDarkModeEnabled(darkModeToggle->getToggleState());
    settingsManager.setPrimaryColour(primaryColorSelector->getCurrentColour());
    settingsManager.setSecondaryColour(secondaryColorSelector->getCurrentColour());
    settingsManager.setFontSize(static_cast<int>(fontSizeSlider->getValue()));
    
    // Apply default project settings
    settingsManager.setDefaultBPM(static_cast<int>(defaultBPMSlider->getValue()));
    settingsManager.setDefaultLoopLengthInBeats(static_cast<int>(defaultLoopLengthSlider->getValue()));
    settingsManager.setDefaultMetronomeEnabled(defaultMetronomeToggle->getToggleState());
    
    // Save settings to disk
    settingsManager.saveSettings();
}

//==============================================================================
void SettingsWindow::buttonClicked(juce::Button* button)
{
    if (button == audioSettingsButton.get())
    {
        // Initialize devices
        deviceManager.initialise(2, 2, nullptr, true);
        {
            // Create the audio settings component and set its preferred size.
            auto* audioSelector = new juce::AudioDeviceSelectorComponent(
                deviceManager, 2, 2, 0, 2, false, false, true, false);
            audioSelector->setSize(600, 300);
            
            juce::DialogWindow::LaunchOptions o;
            o.content.setOwned(audioSelector);
            o.dialogTitle = "Audio Settings";
            o.useNativeTitleBar = true;
            o.resizable = true;
            o.launchAsync();
        }
        
        refreshAudioDevices();
        
        juce::AudioDeviceManager::AudioDeviceSetup setup;
        deviceManager.getAudioDeviceSetup(setup);
        settingsManager.setAudioDeviceSetup(setup);
    }
    else if (button == darkModeToggle.get() || button == defaultMetronomeToggle.get())
    {
        applySettings();
    }
}

void SettingsWindow::comboBoxChanged(juce::ComboBox* comboBox)
{
    // Apply settings when a combo box changes
    applySettings();
}

void SettingsWindow::sliderValueChanged(juce::Slider* slider)
{
    // Apply settings when a slider changes
    applySettings();
}

void SettingsWindow::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    if (source == primaryColorSelector.get() || source == secondaryColorSelector.get())
        applySettings();
}

//==============================================================================
void SettingsWindow::showSettingsDialog(SettingsManager& settingsManager, AudioEngine& audioEngine)
{
    // Create settings window
    auto settingsWindow = new SettingsWindow(settingsManager, audioEngine);
    
    // Create dialog window
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned(settingsWindow);
    options.dialogTitle = "Settings";
    options.componentToCentreAround = nullptr;
    options.dialogBackgroundColour = juce::Colour(40, 40, 40);
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = false;
    options.launchAsync();
}