/*
  ==============================================================================

    SettingsWindow.cpp
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Implementation of the settings window

  ==============================================================================
*/

#include "SettingsWindow.h"
#include "Theme.h"

// Add the missing CustomAudioSettingsLookAndFeel class
class CustomAudioSettingsLookAndFeel : public juce::LookAndFeel_V4
{
public:
    CustomAudioSettingsLookAndFeel()
    {
        setColour(juce::ResizableWindow::backgroundColourId, Theme::Colors::bgPanel);
        setColour(juce::ComboBox::backgroundColourId, Theme::Colors::bgPanelRaised);
        setColour(juce::ComboBox::textColourId, Theme::Colors::textPrimary);
        setColour(juce::ComboBox::arrowColourId, Theme::Colors::textSecondary);
        setColour(juce::ComboBox::outlineColourId, Theme::Colors::stroke);
        setColour(juce::PopupMenu::backgroundColourId, Theme::Colors::bgPanelRaised);
        setColour(juce::PopupMenu::textColourId, Theme::Colors::textPrimary);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, Theme::Colors::accent.withAlpha(0.4f));
        setColour(juce::PopupMenu::highlightedTextColourId, Theme::Colors::textPrimary);
        setColour(juce::TextButton::buttonColourId, Theme::Colors::bgPanelRaised);
        setColour(juce::TextButton::textColourOnId, Theme::Colors::textPrimary);
        setColour(juce::TextButton::textColourOffId, Theme::Colors::textPrimary);
        setColour(juce::Label::textColourId, Theme::Colors::textPrimary);
    }

    void drawPopupMenuBackground(juce::Graphics& g, int width, int height) override
    {
        auto bounds = juce::Rectangle<int>(0, 0, width, height);
        g.setColour(findColour(juce::PopupMenu::backgroundColourId));
        g.fillRect(bounds);
        g.setColour(Theme::Colors::strokeStrong);
        g.drawRect(bounds, 1);
    }

    juce::Font getPopupMenuFont() override
    {
        return Theme::Type::sans(15.0f);
    }

    void getIdealPopupMenuItemSize(const juce::String& text,
                                   bool isSeparator,
                                   int standardMenuItemHeight,
                                   int& idealWidth,
                                   int& idealHeight) override
    {
        juce::LookAndFeel_V4::getIdealPopupMenuItemSize(
            text, isSeparator, standardMenuItemHeight, idealWidth, idealHeight);

        if (isSeparator)
            idealHeight = juce::jmax(idealHeight, 8);
        else
            idealHeight = juce::jmax(idealHeight, 28);

        idealWidth += 24;
    }
};

// Define the section header component class outside the method
class SettingsWindow::SectionHeaderComponent : public juce::Component
{
public:
    SectionHeaderComponent(const juce::String& headerText) : text(headerText) {}
    
    void paint(juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat().reduced(2.0f);

        // Subtle accent underline below the header text
        auto underline = bounds.removeFromBottom(2.0f);
        g.setColour(Theme::Colors::accent.withAlpha(0.7f));
        g.fillRect(underline.removeFromLeft(juce::jmin(48.0f, underline.getWidth())));

        g.setColour(Theme::Colors::textPrimary);
        g.setFont(Theme::Type::title());
        g.drawText(text, bounds.toNearestInt().reduced(5),
                   juce::Justification::centredLeft, true);
    }
    
private:
    juce::String text;
};


//==============================================================================
SettingsWindow::SettingsWindow(SettingsManager& settingsManagerToUse, AudioEngine& audioEngineToUse, 
                    KeybindingManager& keyManager, MenuStateManager& menuStateManagerToUse)
    : settingsManager(settingsManagerToUse),
    audioEngine(audioEngineToUse),
    menuStateManager(&menuStateManagerToUse)
{
    // Initialize the tabbed component
    tabs = std::make_unique<juce::TabbedComponent>(juce::TabbedButtonBar::TabsAtTop);
    
    // Create the tabs
    auto audioTab = new juce::Component();
    auto appearanceTab = new juce::Component();
    auto defaultsTab = new juce::Component();
    auto effectBindingsTab = new juce::Component();
    
    // Add tabs to the tabbed component
    tabs->addTab("Audio", Theme::Colors::bgPanel, audioTab, true);
    tabs->addTab("Appearance", Theme::Colors::bgPanel, appearanceTab, true);
    tabs->addTab("Defaults", Theme::Colors::bgPanel, defaultsTab, true);
    tabs->addTab("Effect-Bindings", Theme::Colors::bgPanel, effectBindingsTab, true);

    // Create and add the keybindings tab
    keybindingsTab = std::make_unique<KeybindingsTab>(keyManager, settingsManager);
    tabs->addTab("Keybindings", Theme::Colors::bgPanel, keybindingsTab.get(), true);
    
    // Initialize the device manager
    deviceManager.initialiseWithDefaultDevices(2, 2);
    settingsManager.applyAudioSettings(deviceManager);
    
    // Set up the content of each tab
    setupAudioTab();
    setupAppearanceTab();
    setupDefaultsTab();
    setupEffectBindingsTab();
    
    // Add the tabbed component to this component
    addAndMakeVisible(tabs.get());
    
    // Update UI with current settings
    updateUIFromSettings();

    // Create the close button (only on mobile)
    #if JUCE_IOS || JUCE_ANDROID
        closeButton = std::make_unique<juce::TextButton>("Close");
        closeButton->addListener(this);
        closeButton->setColour(juce::TextButton::buttonColourId, Theme::Colors::bgPanelRaised);
        closeButton->setColour(juce::TextButton::textColourOffId, Theme::Colors::textPrimary);
        addAndMakeVisible(closeButton.get());
    #endif
    
    // Set window size
    setSize(1000, 700);

    // Instead, use a timer to check for tab changes
    startTimer(50); // Check every 50ms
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
    g.fillAll(Theme::Colors::bgBase);
    
    // Ensure the component has been fully created before attempting to repaint child components
    if (isVisible() && generalSectionLabel != nullptr && trackSectionLabel != nullptr)
    {
        generalSectionLabel->repaint();
        trackSectionLabel->repaint();
    }
}

void SettingsWindow::resized()
{
    tabs->setBounds(getLocalBounds().reduced(4));
    
    #if JUCE_IOS || JUCE_ANDROID
        if (closeButton)
        {
            const int mobileCloseButtonWidth = 100;
            const int mobileCloseButtonHeight = 36;
            const int closeButtonMargin = 12;
            closeButton->setBounds(
                getWidth() - mobileCloseButtonWidth - closeButtonMargin,
                getHeight() - mobileCloseButtonHeight - closeButtonMargin,
                mobileCloseButtonWidth,
                mobileCloseButtonHeight
            );
        }
    #endif

    // Resize viewports to match their tabs
    for (int i = 0; i < tabs->getNumTabs(); ++i)
    {
        if (auto* tab = tabs->getTabContentComponent(i))
        {
            switch (i)
            {
                case 0: // Audio tab
                    if (audioTabViewport)
                    {
                        audioTabViewport->setBounds(0, 0, tab->getWidth(), tab->getHeight());
                        if (audioTabContent)
                            audioTabContent->setSize(tab->getWidth(), juce::jmax(tab->getHeight(), calculateContentHeight(audioTabContent.get())));
                    }
                    break;
                    
                case 1: // Appearance tab
                    if (appearanceTabViewport)
                    {
                        appearanceTabViewport->setBounds(0, 0, tab->getWidth(), tab->getHeight());
                        if (appearanceTabContent)
                            appearanceTabContent->setSize(tab->getWidth(), juce::jmax(tab->getHeight(), calculateContentHeight(appearanceTabContent.get())));
                    }
                    break;
                    
                case 2: // Defaults tab
                    if (defaultsTabViewport)
                    {
                        defaultsTabViewport->setBounds(0, 0, tab->getWidth(), tab->getHeight());
                        if (defaultsTabContent)
                            defaultsTabContent->setSize(tab->getWidth(), juce::jmax(tab->getHeight(), calculateContentHeight(defaultsTabContent.get())));
                    }
                    break;
                    
                case 3: // Effect Bindings tab
                    if (effectBindingsTabViewport)
                    {
                        effectBindingsTabViewport->setBounds(0, 0, tab->getWidth(), tab->getHeight());
                        if (effectBindingsTabContent)
                            effectBindingsTabContent->setSize(tab->getWidth(), juce::jmax(tab->getHeight(), calculateContentHeight(effectBindingsTabContent.get())));
                    }
                    break;
            }
        }
    }

    if (auto* currentTab = tabs->getTabContentComponent(tabs->getCurrentTabIndex()))
    {
        const int buttonWidth  = 100;
        const int buttonHeight = 24;
        const int margin       = 10;

        // Handle different tabs
        switch (tabs->getCurrentTabIndex())
        {
            case 2:  // Defaults tab
            {
                const int labelWidth    = 150;
                const int controlHeight = 24;
                const int trackSectionStartY = 250;

                // Position the custom header components
                generalHeaderComponent->setBounds(20, 10, currentTab->getWidth() - 40, 30);
                trackHeaderComponent->setBounds(20, trackSectionStartY, currentTab->getWidth() - 40, 30);

                // General defaults
                defaultBPMSlider->setBounds(labelWidth, 50, 200, controlHeight);

                // Position the volume sliders between BPM and metronome settings in general
                const int volumeStartY = 90;
                inputVolumeSlider->setBounds(labelWidth, volumeStartY, 200, controlHeight);
                inputRouteVolumeSlider->setBounds(labelWidth, volumeStartY + 40, 200, controlHeight);
                outputVolumeSlider->setBounds(labelWidth, volumeStartY + 80, 200, controlHeight);
                defaultMetronomeToggle->setBounds(labelWidth, volumeStartY + 120, 24, controlHeight);

                // Track defaults
                trackLoopLengthSlider->setBounds(labelWidth, trackSectionStartY + 40, 200, controlHeight);
                trackVolumeSlider->setBounds(labelWidth, trackSectionStartY + 80, 200, controlHeight);
                trackPanSlider->setBounds(labelWidth, trackSectionStartY + 120, 200, controlHeight);
                trackSyncToggle->setBounds(labelWidth, trackSectionStartY + 160, 24, controlHeight);
                buttonHoldDurationSlider->setBounds(labelWidth, trackSectionStartY + 200, 200, controlHeight);

                // Position reset button
                if (resetDefaultsButton)
                    resetDefaultsButton->setBounds(currentTab->getWidth() - buttonWidth - margin, margin, buttonWidth, buttonHeight);
                break;
            }
            
            case 3:  // Effect Bindings tab
            {
                // Position reset button
                if (resetEffectBindingsButton)
                    resetEffectBindingsButton->setBounds(currentTab->getWidth() - 120 - margin, margin, 120, 30);
                
                // Make sure the header components are properly sized
                if (inputFxHeaderComponent)
                    inputFxHeaderComponent->setBounds(20, 20, currentTab->getWidth() - 40, 30);
                
                if (trackFxHeaderComponent)
                {
                    // Find the y position where track FX section starts
                    int trackFxY = 20;
                    for (auto& row : bindingRows)
                    {
                        if (!row.isInput)
                        {
                            trackFxY = row.label->getY() - 45; // Position header above first track FX row
                            break;
                        }
                    }
                    
                    if (trackFxY <= 20) trackFxY = 240; // Fallback if position not found
                    trackFxHeaderComponent->setBounds(20, trackFxY, currentTab->getWidth() - 40, 30);
                }
                
                break;
            }
            
            default:
                break;
        }
    }
}

//==============================================================================
void SettingsWindow::setupAudioTab()
{
    auto* tab = tabs->getTabContentComponent(0);
    
    // Create content component and viewport
    audioTabContent = std::make_unique<juce::Component>();
    audioTabViewport = std::make_unique<juce::Viewport>();
    audioTabViewport->setViewedComponent(audioTabContent.get(), false); // false = don't delete when viewport is deleted
    audioTabViewport->setScrollBarsShown(true, false); // Show vertical scrollbar only
    
    // Add viewport to tab
    tab->addAndMakeVisible(audioTabViewport.get());
    
    // Create reset button first
    resetAudioButton = std::make_unique<juce::TextButton>("Reset to Default");
    resetAudioButton->addListener(this);
    resetAudioButton->setColour(juce::TextButton::buttonColourId, Theme::Colors::danger.darker(0.2f));
    resetAudioButton->setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    audioTabContent->addAndMakeVisible(resetAudioButton.get());
    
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
    
    // Set up audio device info label
    audioDeviceInfoLabel->setJustificationType(juce::Justification::topLeft);
    audioDeviceInfoLabel->setFont(juce::Font(14.0f));
    audioDeviceInfoLabel->setMinimumHorizontalScale(1.0f);
    audioDeviceInfoLabel->setColour(juce::Label::textColourId, juce::Colours::white);
    
    // Add components to content component (not directly to tab)
    audioTabContent->addAndMakeVisible(inputDeviceComboBox.get());
    audioTabContent->addAndMakeVisible(outputDeviceComboBox.get());
    audioTabContent->addAndMakeVisible(sampleRateComboBox.get());
    audioTabContent->addAndMakeVisible(bufferSizeComboBox.get());
    audioTabContent->addAndMakeVisible(audioSettingsButton.get());
    audioTabContent->addAndMakeVisible(audioDeviceInfoLabel.get());
    audioTabContent->addAndMakeVisible(inputLabel);
    audioTabContent->addAndMakeVisible(outputLabel);
    audioTabContent->addAndMakeVisible(sampleRateLabel);
    audioTabContent->addAndMakeVisible(bufferSizeLabel);
    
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
    
    // Increase height for audio device info label to show all content
    audioDeviceInfoLabel->setBounds(20, 20 + ySpacing * 5, controlWidth + labelWidth, controlHeight * 3);
    
    // Position reset button
    const int buttonWidth = 100;
    const int buttonHeight = 24;
    const int margin = 10;
    resetAudioButton->setBounds(tab->getWidth() - buttonWidth - margin, margin, buttonWidth, buttonHeight);
    
    // Set content component size based on its contents
    int contentHeight = calculateContentHeight(audioTabContent.get());
    audioTabContent->setSize(tab->getWidth(), contentHeight);
    
    // Make the viewport fill the tab
    audioTabViewport->setBounds(0, 0, tab->getWidth(), tab->getHeight());
    
    // Refresh available devices
    refreshAudioDevices();
}

void SettingsWindow::setupAppearanceTab()
{
    auto* tab = tabs->getTabContentComponent(1);
    
    // Create content component and viewport
    appearanceTabContent = std::make_unique<juce::Component>();
    appearanceTabViewport = std::make_unique<juce::Viewport>();
    appearanceTabViewport->setViewedComponent(appearanceTabContent.get(), false);
    appearanceTabViewport->setScrollBarsShown(true, false);
    
    // Add viewport to tab
    tab->addAndMakeVisible(appearanceTabViewport.get());
    
    // Create reset button first
    resetAppearanceButton = std::make_unique<juce::TextButton>("Reset to Default");
    resetAppearanceButton->addListener(this);
    resetAppearanceButton->setColour(juce::TextButton::buttonColourId, Theme::Colors::danger.darker(0.2f));
    resetAppearanceButton->setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    appearanceTabContent->addAndMakeVisible(resetAppearanceButton.get());
    
    // Calculate initial position
    const int resetButtonWidth = 100;
    const int resetButtonHeight = 24;
    const int resetMargin = 10;
    resetAppearanceButton->setBounds(tab->getWidth() - resetButtonWidth - resetMargin, 
                                   resetMargin, resetButtonWidth, resetButtonHeight);
    
    // Create components for appearance settings
    fontSizeSlider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
    
    // Create restart info label
    restartLabel = std::make_unique<juce::Label>("restartLabel", 
        "Note: Some appearance changes require\nrestarting the application to take full effect.");
    auto font = juce::Font();
    font.setHeight(14.0f);
    font.setItalic(true);
    restartLabel->setFont(font);
    restartLabel->setColour(juce::Label::textColourId, juce::Colours::lightgoldenrodyellow);
    restartLabel->setJustificationType(juce::Justification::centred);
    
    // Set up color selectors
    primaryColorSelector = std::make_unique<juce::ColourSelector>(
        juce::ColourSelector::showColourAtTop | 
        juce::ColourSelector::showSliders | 
        juce::ColourSelector::showColourspace);
    
    secondaryColorSelector = std::make_unique<juce::ColourSelector>(
        juce::ColourSelector::showColourAtTop | 
        juce::ColourSelector::showSliders | 
        juce::ColourSelector::showColourspace);
    
    // Set up font size slider
    fontSizeSlider->setRange(10, 24, 1);
    fontSizeSlider->setTextValueSuffix(" pt");
    fontSizeSlider->addListener(this);
    
    // Add listeners
    primaryColorSelector->addChangeListener(this);
    secondaryColorSelector->addChangeListener(this);
    
    // Set up labels
    auto* fontSizeLabel = new juce::Label("", "Font Size:");
    fontSizeLabel->attachToComponent(fontSizeSlider.get(), true);
    
    auto* primaryColorLabel = new juce::Label("", "Primary Color:");
    auto* secondaryColorLabel = new juce::Label("", "Secondary Color:");
    
    primaryColorLabel->setFont([]() {
        auto font = juce::Font();
        font.setHeight(14.0f);
        font.setBold(true);
        return font;
    }());
    secondaryColorLabel->setFont([]() {
        auto font = juce::Font();
        font.setHeight(14.0f);
        font.setBold(true);
        return font;
    }());
    
    // Add components to content component (not directly to tab)
    appearanceTabContent->addAndMakeVisible(fontSizeSlider.get());
    appearanceTabContent->addAndMakeVisible(primaryColorSelector.get());
    appearanceTabContent->addAndMakeVisible(secondaryColorSelector.get());
    appearanceTabContent->addAndMakeVisible(primaryColorLabel);
    appearanceTabContent->addAndMakeVisible(secondaryColorLabel);
    appearanceTabContent->addAndMakeVisible(fontSizeLabel);
    appearanceTabContent->addAndMakeVisible(restartLabel.get());
    
    // Position components
    const int labelWidth = 120;
    const int controlHeight = 24;
    const int margin = 20;
    const int colorSelectorHeight = 170;
    
    // Font size at the top
    fontSizeSlider->setBounds(labelWidth, margin, 200, controlHeight);
    
    // Restart message below font size
    restartLabel->setBounds(margin, margin + controlHeight + 10, 400, 40);
    
    // Calculate the width available for each color selector
    int tabWidth = tab->getWidth() > 0 ? tab->getWidth() : 600; // Default width if not set yet
    int colorSelectorWidth = (tabWidth - (3 * margin)) / 2;
    
    // Place color selectors side by side with their labels
    primaryColorLabel->setBounds(margin, margin + controlHeight + 60, colorSelectorWidth, controlHeight);
    primaryColorSelector->setBounds(margin, margin + 2*controlHeight + 60, colorSelectorWidth, colorSelectorHeight);
    
    secondaryColorLabel->setBounds(2*margin + colorSelectorWidth, margin + controlHeight + 60, colorSelectorWidth, controlHeight);
    secondaryColorSelector->setBounds(2*margin + colorSelectorWidth, margin + 2*controlHeight + 60, colorSelectorWidth, colorSelectorHeight);
    
    // Set content component size based on its contents
    int contentHeight = 2*margin + 2*controlHeight + 60 + colorSelectorHeight + 20;
    contentHeight = juce::jmax(calculateContentHeight(appearanceTabContent.get()), contentHeight);
    appearanceTabContent->setSize(tab->getWidth(), contentHeight);
    
    // Make the viewport fill the tab
    appearanceTabViewport->setBounds(0, 0, tab->getWidth(), tab->getHeight());
}

void SettingsWindow::setupDefaultsTab()
{
    auto* tab = tabs->getTabContentComponent(2);
    
    // Create content component and viewport
    defaultsTabContent = std::make_unique<juce::Component>();
    defaultsTabViewport = std::make_unique<juce::Viewport>();
    defaultsTabViewport->setViewedComponent(defaultsTabContent.get(), false);
    defaultsTabViewport->setScrollBarsShown(true, false);
    
    // Add viewport to tab
    tab->addAndMakeVisible(defaultsTabViewport.get());
    
    // Create reset button first
    resetDefaultsButton = std::make_unique<juce::TextButton>("Reset to Default");
    resetDefaultsButton->addListener(this);
    resetDefaultsButton->setColour(juce::TextButton::buttonColourId, Theme::Colors::danger.darker(0.2f));
    resetDefaultsButton->setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    defaultsTabContent->addAndMakeVisible(resetDefaultsButton.get());
    
    // Create section headers using the custom component
    generalHeaderComponent = std::make_unique<SectionHeaderComponent>("GENERAL DEFAULTS");
    trackHeaderComponent = std::make_unique<SectionHeaderComponent>("LOOP TRACK DEFAULTS");
    
    // Add headers to the content component
    defaultsTabContent->addAndMakeVisible(generalHeaderComponent.get());
    defaultsTabContent->addAndMakeVisible(trackHeaderComponent.get());
    
    // ... [rest of the existing setupDefaultsTab code, changing tab->addAndMakeVisible to defaultsTabContent->addAndMakeVisible]
    
    // Create components for general default project settings
    defaultBPMSlider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
    defaultMetronomeToggle = std::make_unique<juce::ToggleButton>("");

    // Create label for defaultMetronomeToggle
    auto* defaultMetronomeLabel = new juce::Label("", "Enable Metronome by Default:");
    defaultMetronomeLabel->attachToComponent(defaultMetronomeToggle.get(), true);
    defaultMetronomeLabel->setColour(juce::Label::textColourId, juce::Colours::white);
    
    // Create volume sliders
    inputVolumeSlider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
    inputVolumeSlider->setRange(0.0, 1.0, 0.01);
    inputVolumeSlider->setTextValueSuffix("");
    inputVolumeSlider->addListener(this);

    inputRouteVolumeSlider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
    inputRouteVolumeSlider->setRange(0.0, 1.0, 0.01);
    inputRouteVolumeSlider->setTextValueSuffix("");
    inputRouteVolumeSlider->addListener(this);

    outputVolumeSlider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
    outputVolumeSlider->setRange(0.0, 1.0, 0.01);
    outputVolumeSlider->setTextValueSuffix("");
    outputVolumeSlider->addListener(this);

    // Create labels for volume sliders
    auto* inputVolumeLabel = new juce::Label("", "Default Input Volume:");
    inputVolumeLabel->attachToComponent(inputVolumeSlider.get(), true);
    inputVolumeLabel->setColour(juce::Label::textColourId, juce::Colours::white);

    auto* inputRouteVolumeLabel = new juce::Label("", "Default Input Route Volume:");
    inputRouteVolumeLabel->attachToComponent(inputRouteVolumeSlider.get(), true);
    inputRouteVolumeLabel->setColour(juce::Label::textColourId, juce::Colours::white);

    auto* outputVolumeLabel = new juce::Label("", "Default Output Volume:");
    outputVolumeLabel->attachToComponent(outputVolumeSlider.get(), true);
    outputVolumeLabel->setColour(juce::Label::textColourId, juce::Colours::white);

    // Create components for track default settings
    trackLoopLengthSlider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
    trackVolumeSlider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
    trackPanSlider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
    trackSyncToggle = std::make_unique<juce::ToggleButton>("");

    // Create label for trackSyncToggle
    auto* trackSyncLabel = new juce::Label("", "Sync to Master Tempo by Default:");
    trackSyncLabel->attachToComponent(trackSyncToggle.get(), true);
    trackSyncLabel->setColour(juce::Label::textColourId, juce::Colours::white);
    
    // Setup General sliders
    defaultBPMSlider->setRange(40, 300, 1);
    defaultBPMSlider->setTextValueSuffix(" BPM");
    defaultBPMSlider->addListener(this);
    
    // Setup Track sliders
    trackLoopLengthSlider->setRange(1, 32, 1);
    trackLoopLengthSlider->setTextValueSuffix(" beats");
    trackLoopLengthSlider->addListener(this);
    
    trackVolumeSlider->setRange(0.0, 1.0, 0.01);
    trackVolumeSlider->setTextValueSuffix("");
    trackVolumeSlider->addListener(this);
    
    trackPanSlider->setRange(-1.0, 1.0, 0.01);
    trackPanSlider->setTextValueSuffix("");
    trackPanSlider->addListener(this);
    
    // Pan labels - more precise positioning
    auto* panLabelsArea = new juce::Component();
    auto* leftLabel = new juce::Label("", "L");
    leftLabel->setFont(juce::Font(12.0f));
    leftLabel->setColour(juce::Label::textColourId, juce::Colours::grey);
    leftLabel->setJustificationType(juce::Justification::centredLeft);
    
    auto* centerLabel = new juce::Label("", "C");
    centerLabel->setFont(juce::Font(12.0f));
    centerLabel->setColour(juce::Label::textColourId, juce::Colours::grey);
    centerLabel->setJustificationType(juce::Justification::centred);
    
    auto* rightLabel = new juce::Label("", "R");
    rightLabel->setFont(juce::Font(12.0f));
    rightLabel->setColour(juce::Label::textColourId, juce::Colours::grey);
    rightLabel->setJustificationType(juce::Justification::centredRight);
    
    panLabelsArea->addAndMakeVisible(leftLabel);
    panLabelsArea->addAndMakeVisible(centerLabel);
    panLabelsArea->addAndMakeVisible(rightLabel);
    
    // Add listeners
    defaultMetronomeToggle->addListener(this);
    trackSyncToggle->addListener(this);
    
    // Set up labels for general settings
    auto* bpmLabel = new juce::Label("", "Default BPM:");
    bpmLabel->attachToComponent(defaultBPMSlider.get(), true);
    bpmLabel->setColour(juce::Label::textColourId, juce::Colours::white);
    
    // Set up labels for track settings
    auto* trackLoopLabel = new juce::Label("", "Loop Length:");
    trackLoopLabel->attachToComponent(trackLoopLengthSlider.get(), true);
    trackLoopLabel->setColour(juce::Label::textColourId, juce::Colours::white);
    
    auto* trackVolumeLabel = new juce::Label("", "Volume:");
    trackVolumeLabel->attachToComponent(trackVolumeSlider.get(), true);
    trackVolumeLabel->setColour(juce::Label::textColourId, juce::Colours::white);
    
    auto* trackPanLabel = new juce::Label("", "Pan:");
    trackPanLabel->attachToComponent(trackPanSlider.get(), true);
    trackPanLabel->setColour(juce::Label::textColourId, juce::Colours::white);
    
    // Add components to content component (not directly to tab)
    defaultsTabContent->addAndMakeVisible(generalSectionLabel.get());
    defaultsTabContent->addAndMakeVisible(trackSectionLabel.get());
    defaultsTabContent->addAndMakeVisible(defaultBPMSlider.get());
    defaultsTabContent->addAndMakeVisible(defaultMetronomeToggle.get());
    defaultsTabContent->addAndMakeVisible(trackLoopLengthSlider.get());
    defaultsTabContent->addAndMakeVisible(trackVolumeSlider.get());
    defaultsTabContent->addAndMakeVisible(trackPanSlider.get());
    defaultsTabContent->addAndMakeVisible(trackSyncToggle.get());
    defaultsTabContent->addAndMakeVisible(panLabelsArea);
    defaultsTabContent->addAndMakeVisible(bpmLabel);
    defaultsTabContent->addAndMakeVisible(trackLoopLabel);
    defaultsTabContent->addAndMakeVisible(trackVolumeLabel);
    defaultsTabContent->addAndMakeVisible(trackPanLabel);
    defaultsTabContent->addAndMakeVisible(defaultMetronomeLabel);
    defaultsTabContent->addAndMakeVisible(trackSyncLabel);
    // Add volume components to content component
    defaultsTabContent->addAndMakeVisible(inputVolumeSlider.get());
    defaultsTabContent->addAndMakeVisible(inputRouteVolumeSlider.get());
    defaultsTabContent->addAndMakeVisible(outputVolumeSlider.get());
    defaultsTabContent->addAndMakeVisible(inputVolumeLabel);
    defaultsTabContent->addAndMakeVisible(inputRouteVolumeLabel);
    defaultsTabContent->addAndMakeVisible(outputVolumeLabel);
    
    // Position components
    const int labelWidth = 150;
    const int controlHeight = 24;
    const int sectionSpacing = 40;
    
    // Calculate initial position of reset button
    const int buttonWidth = 100;
    const int buttonHeight = 24;
    const int margin = 10;
    resetDefaultsButton->setBounds(tab->getWidth() - buttonWidth - margin, margin, buttonWidth, buttonHeight);
    
    // Position the section headers
    generalHeaderComponent->setBounds(20, 10, tab->getWidth() - 40, 30);
    trackHeaderComponent->setBounds(20, 250, tab->getWidth() - 40, 30);
    
    // General section with improved spacing
    defaultBPMSlider->setBounds(labelWidth, 50, 200, controlHeight);
    
    // Position the volume sliders between BPM and metronome settings
    const int volumeStartY = 90;
    inputVolumeSlider->setBounds(labelWidth, volumeStartY, 200, controlHeight);
    inputRouteVolumeSlider->setBounds(labelWidth, volumeStartY + 40, 200, controlHeight);
    outputVolumeSlider->setBounds(labelWidth, volumeStartY + 80, 200, controlHeight);

    // Adjust metronome toggle position to be below the new sliders
    defaultMetronomeToggle->setBounds(labelWidth, volumeStartY + 120, 24, controlHeight);

    // Update the track section start Y-position to leave room for the new controls
    const int trackSectionStartY = 290; // Updated value
    trackLoopLengthSlider->setBounds(labelWidth, trackSectionStartY + 40, 200, controlHeight);
    trackVolumeSlider->setBounds(labelWidth, trackSectionStartY + 80, 200, controlHeight);
    trackPanSlider->setBounds(labelWidth, trackSectionStartY + 120, 200, controlHeight);
    // Pan labels positioning - aligned precisely with the slider
    panLabelsArea->setBounds(labelWidth, trackSectionStartY + 97, 120, 20);
    trackSyncToggle->setBounds(labelWidth, trackSectionStartY + 160, 24, controlHeight);
            
    // Position L at left edge, C in center, R at right edge of slider
    leftLabel->setBounds(5, 0, 20, 20);
    centerLabel->setBounds(50, 0, 20, 20);
    rightLabel->setBounds(95, 0, 20, 20);

    // Create button hold duration slider with proper formatting
    buttonHoldDurationSlider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
    buttonHoldDurationSlider->setRange(0.5, 3.0, 0.01);
    buttonHoldDurationSlider->setTextValueSuffix(" s");
    buttonHoldDurationSlider->setNumDecimalPlacesToDisplay(2);
    buttonHoldDurationSlider->addListener(this);
    defaultsTabContent->addAndMakeVisible(buttonHoldDurationSlider.get());

    // Create and attach label
    auto* buttonHoldLabel = new juce::Label("", "Hold Duration:");
    buttonHoldLabel->attachToComponent(buttonHoldDurationSlider.get(), true);
    buttonHoldLabel->setColour(juce::Label::textColourId, juce::Colours::white);
    defaultsTabContent->addAndMakeVisible(buttonHoldLabel);

    // Position the slider under the track toggle
    buttonHoldDurationSlider->setBounds(labelWidth, trackSectionStartY + 200, 200, controlHeight);

    // Initialize values from settings
    updateUIFromSettings();
    
    // Set content component size based on its contents - make sure to include the bottom-most element
    int contentHeight = calculateContentHeight(defaultsTabContent.get());
    defaultsTabContent->setSize(tab->getWidth(), contentHeight);
    
    // Make the viewport fill the tab
    defaultsTabViewport->setBounds(0, 0, tab->getWidth(), tab->getHeight());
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
    primaryColorSelector->setCurrentColour(settingsManager.getPrimaryColour());
    secondaryColorSelector->setCurrentColour(settingsManager.getSecondaryColour());
    fontSizeSlider->setValue(settingsManager.getFontSize(), juce::dontSendNotification);
    
    // Update default project settings
    defaultBPMSlider->setValue(settingsManager.getDefaultBPM(), juce::dontSendNotification);
    defaultMetronomeToggle->setToggleState(settingsManager.getDefaultMetronomeEnabled(), juce::dontSendNotification);
    
    // Update volume sliders from settings
    inputVolumeSlider->setValue(settingsManager.getDefaultInputGain(), juce::dontSendNotification);
    inputRouteVolumeSlider->setValue(settingsManager.getDefaultInputRouteVolume(), juce::dontSendNotification);
    outputVolumeSlider->setValue(settingsManager.getDefaultMainVolume(), juce::dontSendNotification);

    // Update track default settings
    trackLoopLengthSlider->setValue(settingsManager.getDefaultTrackLoopLengthInBeats(), juce::dontSendNotification);
    trackVolumeSlider->setValue(settingsManager.getDefaultTrackVolume(), juce::dontSendNotification);
    trackPanSlider->setValue(settingsManager.getDefaultTrackPan(), juce::dontSendNotification);
    trackSyncToggle->setToggleState(settingsManager.getDefaultTrackSyncToTempo(), juce::dontSendNotification);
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
    DBG("Sample Rate: " + sampleRateText + ", Buffer Size: " + bufferSizeText);
    if (sampleRate > 0)
        settingsManager.setDefaultSampleRate(sampleRate);
        
    if (bufferSize > 0)
        settingsManager.setDefaultBufferSize(bufferSize);
        
    // Apply appearance settings
    settingsManager.setPrimaryColour(primaryColorSelector->getCurrentColour());
    settingsManager.setSecondaryColour(secondaryColorSelector->getCurrentColour());
    settingsManager.setFontSize(static_cast<int>(fontSizeSlider->getValue()));
    
    // Apply default project settings
    settingsManager.setDefaultBPM(static_cast<int>(defaultBPMSlider->getValue()));
    settingsManager.setDefaultMetronomeEnabled(defaultMetronomeToggle->getToggleState());
    
    // Apply volume settings
    DBG("TTest: SW Input Volume: " + juce::String(inputVolumeSlider->getValue()) +
        ", Input Route Volume: " + juce::String(inputRouteVolumeSlider->getValue()) +
        ", Output Volume: " + juce::String(outputVolumeSlider->getValue()));
    settingsManager.setDefaultInputGain(static_cast<float>(inputVolumeSlider->getValue()));
    settingsManager.setDefaultInputRouteVolume(static_cast<float>(inputRouteVolumeSlider->getValue()));
    settingsManager.setDefaultMainVolume(static_cast<float>(outputVolumeSlider->getValue()));

    // Apply track default settings
    settingsManager.setDefaultTrackLoopLengthInBeats(static_cast<int>(trackLoopLengthSlider->getValue()));
    settingsManager.setDefaultTrackVolume(static_cast<float>(trackVolumeSlider->getValue()));
    settingsManager.setDefaultTrackPan(static_cast<float>(trackPanSlider->getValue()));
    settingsManager.setDefaultTrackSyncToTempo(trackSyncToggle->getToggleState());

    settingsManager.setButtonHoldDuration((float)buttonHoldDurationSlider->getValue());
    
    // Save settings to disk
    settingsManager.saveSettings();
}

//==============================================================================
void SettingsWindow::buttonClicked(juce::Button* button)
{
    if (button == closeButton.get())
    {
        // Apply settings before closing
        applySettings();
        
        // Try to find the parent DialogWindow and close it
        if (auto* dw = findParentComponentOfClass<juce::DialogWindow>())
        {
            dw->exitModalState(0);
            return;
        }
        DBG("SettingsWindow: closeButton clicked, closing the window. 1");
        // Fallback: try to close the top-level modal component
        if (auto* modal = juce::Component::getCurrentlyModalComponent())
        {
            modal->exitModalState(0);
            return;
        }
        DBG("SettingsWindow: closeButton clicked, closing the window. 2");

        // As a last resort, try to delete this component (not recommended, but safe if you own it)
        delete this;
    }
    else if (button == audioSettingsButton.get())
    {
        // Initialize devices
        deviceManager.initialise(2, 2, nullptr, true);
        
        // Create the audio settings component
        auto* audioSelector = new juce::AudioDeviceSelectorComponent(
            deviceManager, 2, 2, 0, 2, false, false, true, false);
            
        // Check if we're on a mobile platform
        bool isMobilePlatform = 
            juce::SystemStats::getOperatingSystemType() == juce::SystemStats::OperatingSystemType::iOS ||
            juce::SystemStats::getOperatingSystemType() == juce::SystemStats::OperatingSystemType::Android;
            
        if (isMobilePlatform)
        {
            // Mobile-specific layout
            // Use the screen size to determine appropriate dimensions
            auto screenBounds = juce::Desktop::getInstance().getDisplays().getMainDisplay().userArea;
            int width = juce::jmin(500, screenBounds.getWidth() - 40);
            int height = juce::jmin(400, screenBounds.getHeight() - 80);
            
            audioSelector->setSize(width, height);
            
            // Create a container with a close button for the mobile version
            auto* container = new juce::Component();
            container->setSize(width, height + 40); // Extra space for the close button
            
            // Add the audio selector to the container
            container->addAndMakeVisible(audioSelector);
            audioSelector->setBounds(0, 0, width, height);
            
            // Add a close button at the bottom
            auto* closeAudioSettingsButton = new juce::TextButton("Close");
            container->addAndMakeVisible(closeAudioSettingsButton);
            closeAudioSettingsButton->setBounds(width - 80 - 10, height + 5, 80, 30);
            
            // Apply custom look and feel to the dialog window
            juce::DialogWindow::LaunchOptions o;
            o.content.setOwned(container);
            o.dialogTitle = "Audio Settings";
            o.useNativeTitleBar = true;
            o.resizable = false;
            o.dialogBackgroundColour = Theme::Colors::bgBase;
            o.escapeKeyTriggersCloseButton = true;
            
            auto* dialogWindow = o.create();
            
            // Set up the close button to close the dialog AND delete the window
            closeAudioSettingsButton->onClick = [dialogWindow]() {
                dialogWindow->exitModalState(0);
                // Ensure the window is properly deleted
                juce::MessageManager::callAsync([dialogWindow]() {
                    delete dialogWindow;
                });
            };
            
            // Apply custom look and feel
            auto* customLookAndFeel = new CustomAudioSettingsLookAndFeel();
            dialogWindow->setLookAndFeel(customLookAndFeel);
            
            // Use proper callback approach with enterModalState
            dialogWindow->enterModalState(true, juce::ModalCallbackFunction::create(
                [dialogWindow, customLookAndFeel](int) {
                    dialogWindow->setLookAndFeel(nullptr);
                    delete customLookAndFeel;
                }
            ));
        }
        else
        {
            // Desktop version - updated with close button
            int width = 600;
            int height = 300;
            
            // Set size for the selector
            audioSelector->setSize(width, height);
            
            // Create a container with a close button for the desktop version
            auto* container = new juce::Component();
            container->setSize(width, height + 40); // Extra space for the close button
            
            // Add the audio selector to the container
            container->addAndMakeVisible(audioSelector);
            audioSelector->setBounds(0, 0, width, height);
            
            // Add a close button at the bottom right
            auto* closeAudioSettingsButton = new juce::TextButton("Close");
            container->addAndMakeVisible(closeAudioSettingsButton);
            closeAudioSettingsButton->setBounds(width - 80 - 10, height + 5, 80, 30);
            
            // Apply custom look and feel to the dialog window
            juce::DialogWindow::LaunchOptions o;
            o.content.setOwned(container);
            o.dialogTitle = "Audio Settings";
            o.useNativeTitleBar = true;
            o.resizable = true;  // Keep desktop window resizable
            o.dialogBackgroundColour = Theme::Colors::bgBase;
            o.escapeKeyTriggersCloseButton = true;
            
            // Create and show the dialog with custom styling
            juce::DialogWindow* dialogWindow = o.create();
            
            // Set up the close button to close the dialog AND delete the window
            closeAudioSettingsButton->onClick = [dialogWindow]() {
                dialogWindow->exitModalState(0);
                // Ensure the window is properly deleted
                juce::MessageManager::callAsync([dialogWindow]() {
                    delete dialogWindow;
                });
            };
            
            // Apply custom look and feel
            auto* customLookAndFeel = new CustomAudioSettingsLookAndFeel();
            dialogWindow->setLookAndFeel(customLookAndFeel);
            
            // Use proper callback approach with enterModalState
            dialogWindow->enterModalState(true, juce::ModalCallbackFunction::create(
                [dialogWindow, customLookAndFeel](int) {
                    dialogWindow->setLookAndFeel(nullptr);
                    delete customLookAndFeel;
                }
            ));
        }
        
        // Refresh device list after audio settings dialog closes
        refreshAudioDevices();
        
        // Update audio device setup in settings manager
        juce::AudioDeviceManager::AudioDeviceSetup setup;
        deviceManager.getAudioDeviceSetup(setup);
        settingsManager.setAudioDeviceSetup(setup);
    }
    else if (button == defaultMetronomeToggle.get())
    {
        applySettings();
    }
    else if (button == resetAudioButton.get())
    {
        showResetConfirmation("Audio", [this]() { resetAudioSettings(); });
    }
    else if (button == resetAppearanceButton.get())
    {
        showResetConfirmation("Appearance", [this]() { resetAppearanceSettings(); });
    }
    else if (button == resetDefaultsButton.get())
    {
        showResetConfirmation("Defaults", [this]() { resetDefaultSettings(); });
    }
    else if (button == resetEffectBindingsButton.get())
{
    showResetConfirmation("Effect-Bindings", [this]() { 
        resetEffectBindingsSettings(); 
        // We don't need to call updateUIFromSettings() here because resetEffectBindingsSettings()
        // already updates the UI directly with the new values
    });
}
}

void SettingsWindow::comboBoxChanged(juce::ComboBox* comboBox)
{
    // Check if it's an effect binding combobox
    for (auto& row : bindingRows)
    {
        if (comboBox == row.comboBox.get())
        {
            int selectedIndex = comboBox->getSelectedItemIndex();
            
            if (row.isInput)
            {
                settingsManager.setInputFxButtonBinding(row.buttonIndex, row.isHold, selectedIndex);
                juce::Logger::writeToLog("Set Input FX binding for button " + 
                                    juce::String('A' + row.buttonIndex) + 
                                    (row.isHold ? " (hold)" : " (click)") + 
                                    " to index " + juce::String(selectedIndex));
            }
            else
            {
                settingsManager.setTrackFxButtonBinding(row.buttonIndex, row.isHold, selectedIndex);
                juce::Logger::writeToLog("Set Track FX binding for button " + 
                                    juce::String('A' + row.buttonIndex) + 
                                    (row.isHold ? " (hold)" : " (click)") + 
                                    " to index " + juce::String(selectedIndex));
            }
            
            // Apply the settings immediately
            applySettings();
            return;
        }
    }

    // Apply settings when a combo box changes
    applySettings();
}

void SettingsWindow::sliderValueChanged(juce::Slider* slider)
{
    juce::ignoreUnused(slider);
    // Apply settings when a slider changes
    applySettings();
}

void SettingsWindow::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    // We need to check for tab changes differently
    if (dynamic_cast<juce::TabbedComponent*>(source) != nullptr)
    {
        // Update button positions when tab changes
        resized();
    }
    else if (source == primaryColorSelector.get() || source == secondaryColorSelector.get())
    {
        applySettings();
    }
}

void SettingsWindow::showResetConfirmation(const juce::String& tabName, std::function<void()> resetFunction)
{
    juce::AlertWindow::showOkCancelBox(
        juce::AlertWindow::QuestionIcon,
        "Reset " + tabName + " Settings",
        "Are you sure you want to reset all " + tabName.toLowerCase() + " settings to their default values?",
        "Reset",
        "Cancel",
        this,
        juce::ModalCallbackFunction::create([this, resetFunction](int result) {
            if (result == 1) // User clicked "Reset"
            {
                resetFunction();
                updateUIFromSettings();
                applySettings();
            }
        }));
}

void SettingsWindow::resetAudioSettings()
{
    // Reset audio device settings
    settingsManager.setDefaultSampleRate(44100);
    settingsManager.setDefaultBufferSize(512);
    settingsManager.setInputDeviceName("");
    settingsManager.setOutputDeviceName("");
    
    // Refresh the audio devices list
    refreshAudioDevices();
}

void SettingsWindow::resetAppearanceSettings()
{
    // Reset appearance settings
    settingsManager.setPrimaryColour(juce::Colour(0xFF0099FF));
    settingsManager.setSecondaryColour(juce::Colour(0xFFFF5500));
    settingsManager.setFontSize(14);
}

void SettingsWindow::resetDefaultSettings()
{
    // Reset default project settings
    settingsManager.setDefaultBPM(120);
    settingsManager.setDefaultMetronomeEnabled(true);
    settingsManager.setDefaultTrackLoopLengthInBeats(16);
    settingsManager.setDefaultTrackVolume(0.8f);
    settingsManager.setDefaultTrackPan(0.0f);
    settingsManager.setDefaultTrackSyncToTempo(true);
    settingsManager.setButtonHoldDuration(2.0f);
    // Reset volume settings
    settingsManager.setDefaultInputGain(0.8f);
    settingsManager.setDefaultInputRouteVolume(0.8f);
    settingsManager.setDefaultMainVolume(0.8f);
}

//==============================================================================
void SettingsWindow::showSettingsDialog(SettingsManager& settingsManager, AudioEngine& audioEngine, 
    KeybindingManager& keyManager, MenuStateManager& menuStateManager)
{
    auto* settingsWindow = new SettingsWindow(settingsManager, audioEngine, keyManager, menuStateManager);

    // Set initial size
    settingsWindow->setSize(670, 550);

    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned(settingsWindow);
    options.dialogTitle = "Settings";
    options.dialogBackgroundColour = juce::Colours::darkgrey;
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = false;
    options.resizable = true;
    options.useBottomRightCornerResizer = true;

   #if JUCE_IOS || JUCE_ANDROID
        options.launchAsync();
   #else
        options.launchAsync();
   #endif
}

// void SettingsWindow::showSettingsDialog(SettingsManager& settingsManager, AudioEngine& audioEngine, 
//     KeybindingManager& keyManager, MenuStateManager& menuStateManager)
// {
//     class SettingsDialogWindow : public juce::DialogWindow
//     {
//     public:
//         SettingsDialogWindow(const juce::String& title, juce::Component* content, 
//                              std::function<void()> closeCallback)
//             : juce::DialogWindow(title, juce::Colours::darkgrey, true, true),
//               onCloseCallback(closeCallback)
//         {
//             setContentOwned(content, true);
//             setResizable(true, false);
            
//             // Ensure proper platform-specific behavior
//             setUsingNativeTitleBar(true);
            
//             #if JUCE_IOS || JUCE_ANDROID
//                 // On mobile, we might want different behavior
//                 setResizable(false, false);
                
//                 // Create mobile-friendly close button if needed
//                 if (content != nullptr && dynamic_cast<SettingsWindow*>(content) != nullptr)
//                 {
//                     auto* settingsWindow = dynamic_cast<SettingsWindow*>(content);
//                     if (settingsWindow->closeButton != nullptr)
//                     {
//                         // Make the button more prominent on mobile
//                         settingsWindow->closeButton->setColour(juce::TextButton::buttonColourId, juce::Colours::red);
//                         settingsWindow->closeButton->setColour(juce::TextButton::textColourOffId, juce::Colours::white);
//                     }
//                 }
//             #endif
//         }
        
//         void closeButtonPressed() override
//         {
//             // Call the callback to apply settings
//             if (onCloseCallback)
//             {
//                 onCloseCallback();
//                 DBG("SettingsDialogWindow: closeButtonPressed - callback executed");
//             }
                
//             setVisible(false);
//             exitModalState(0);
            
//             // Use MessageManager to safely delete this on the message thread
//             juce::MessageManager::callAsync([this]() { delete this; });
//         }
        
//     private:
//         std::function<void()> onCloseCallback;
//     };
    
//     auto* settingsWindow = new SettingsWindow(settingsManager, audioEngine, keyManager, menuStateManager);
    
//     // Create a callback function that will apply settings when window closes
//     std::function<void()> applySettingsCallback = [settingsWindow]() {
//         settingsWindow->applySettings();
//     };
    
//     auto* dialogWindow = new SettingsDialogWindow("Settings", settingsWindow, applySettingsCallback);
    
//     // Calculate dialog size
//     auto screenArea = juce::Desktop::getInstance().getDisplays().getMainDisplay().userArea;
    
//     #if JUCE_IOS || JUCE_ANDROID
//         // On mobile devices, use most of the screen
//         int width = screenArea.getWidth() * 0.95;
//         int height = screenArea.getHeight() * 0.95;
//     #else
//         // On desktop, use a reasonable size
//         int width = juce::jmin(screenArea.getWidth() * 0.8, 600.0);
//         int height = juce::jmin(screenArea.getHeight() * 0.8, 500.0);
//     #endif
    
//     // Set size first
//     dialogWindow->setSize(width, height);
    
//     // For mobile devices, center the dialog on the screen
//     #if JUCE_IOS || JUCE_ANDROID
//         dialogWindow->centreWithSize(width, height);
//     #else
//         // Use a separate variable to ensure mainComponent is initialized properly
//         juce::Component* mainComponent = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse();
//         if (mainComponent == nullptr)
//             mainComponent = juce::TopLevelWindow::getActiveTopLevelWindow();

//         if (mainComponent != nullptr)
//         {
//             // Center the dialog within the main window
//             juce::Rectangle<int> parentBounds;

//             // Get the main window bounds
//             juce::TopLevelWindow* parentWindow = mainComponent->findParentComponentOfClass<juce::TopLevelWindow>();
//             if (parentWindow != nullptr)
//                 parentBounds = parentWindow->getBounds();
//             else
//                 parentBounds = mainComponent->getScreenBounds();

//             // Calculate center position
//             int x = parentBounds.getCentreX() - (width / 2);
//             int y = parentBounds.getCentreY() - (height / 2);

//             // Ensure the dialog stays within the screen bounds
//             x = juce::jmax(0, juce::jmin(x, screenArea.getRight() - width));
//             y = juce::jmax(0, juce::jmin(y, screenArea.getBottom() - height));

//             dialogWindow->setBounds(x, y, width, height);
//         }
//         else
//         {
//             // No parent found, center on screen
//             dialogWindow->centreWithSize(width, height);
//         }
//     #endif
    
//     // Make it visible after positioning
//     dialogWindow->setVisible(true);
// }
    
void SettingsWindow::timerCallback()
{
    // Update button positions periodically
    resized();
    
    // Ensure section headers are visible when the defaults tab is active
    if (tabs->getCurrentTabIndex() == 2)
    {
        // Force repaint on the header components if they exist
        if (generalHeaderComponent != nullptr)
            generalHeaderComponent->repaint();
            
        if (trackHeaderComponent != nullptr)
            trackHeaderComponent->repaint();
    }
    
    // Add this new section to check effect bindings tab headers
    if (tabs->getCurrentTabIndex() == 3)
    {
        // Force repaint on the effect bindings header components if they exist
        if (inputFxHeaderComponent != nullptr)
            inputFxHeaderComponent->repaint();
            
        if (trackFxHeaderComponent != nullptr)
            trackFxHeaderComponent->repaint();
    }
}

// Add a method to reset keybindings settings
void SettingsWindow::resetKeybindingsSettings()
{
    if (keybindingsTab != nullptr)
    {
        // Instead of directly calling resetToDefaults, trigger the reset button
        // which will properly handle the reset through its click handler
        keybindingsTab->triggerResetButtonClick();
    }
}

// Update setupEffectBindingsTab method
void SettingsWindow::setupEffectBindingsTab()
{
    if (!menuStateManager)
    {
        juce::Logger::writeToLog("ERROR: MenuStateManager not available for Effect Bindings tab setup");
        return;
    }
    
    auto* tab = tabs->getTabContentComponent(3); // Effect Bindings is at index 3
    
    // Create content component and viewport
    effectBindingsTabContent = std::make_unique<juce::Component>();
    effectBindingsTabViewport = std::make_unique<juce::Viewport>();
    effectBindingsTabViewport->setViewedComponent(effectBindingsTabContent.get(), false);
    effectBindingsTabViewport->setScrollBarsShown(true, false);
    
    // Add viewport to tab
    tab->addAndMakeVisible(effectBindingsTabViewport.get());
    
    // Create reset button first
    resetEffectBindingsButton = std::make_unique<juce::TextButton>("Reset to Default");
    resetEffectBindingsButton->addListener(this);
    resetEffectBindingsButton->setColour(juce::TextButton::buttonColourId, Theme::Colors::danger.darker(0.2f));
    resetEffectBindingsButton->setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    effectBindingsTabContent->addAndMakeVisible(resetEffectBindingsButton.get());
    
    // Layout constants
    const int margin = 20;
    const int rowHeight = 30;
    const int labelWidth = 150;
    const int comboWidth = 200;
    const int headerHeight = 30;
    int y = margin;
    
    // Create header for Input FX section - use SectionHeaderComponent like in defaults tab
    inputFxHeaderComponent = std::make_unique<SectionHeaderComponent>("INPUT FX BUTTON BINDINGS");
    inputFxHeaderComponent->setBounds(margin, y, tab->getWidth() - 2*margin, headerHeight);
    effectBindingsTabContent->addAndMakeVisible(inputFxHeaderComponent.get());
    y += headerHeight + 10;  // Add more space after header
    
    // Get input effects list
    const juce::StringArray& inputEffects = menuStateManager->inputEffects;
    
    // Create binding rows for Input FX buttons
    for (int i = 0; i < 4; i++)
    {
        char buttonLetter = static_cast<char>('A' + i);
        juce::String buttonText = juce::String::charToString(buttonLetter);
        
        // Click row
        auto& clickRow = bindingRows.emplace_back();
        clickRow.labelText = juce::String("Button ") + buttonText + " Click";
        clickRow.label = std::make_unique<juce::Label>("", clickRow.labelText);
        clickRow.label->setFont(juce::Font(14.0f));
        clickRow.label->setColour(juce::Label::textColourId, juce::Colours::white);
        clickRow.label->setBounds(margin, y, labelWidth, rowHeight);
        
        clickRow.comboBox = std::make_unique<juce::ComboBox>();
        clickRow.comboBox->addItemList(inputEffects, 1);
        int clickEffectIndex = settingsManager.getInputFxButtonBinding(i, false);
        clickRow.comboBox->setSelectedItemIndex(clickEffectIndex, juce::dontSendNotification);
        clickRow.comboBox->setBounds(margin + labelWidth, y, comboWidth, rowHeight);
        clickRow.comboBox->addListener(this);
        clickRow.isInput = true;
        clickRow.buttonIndex = i;
        clickRow.isHold = false;
        
        effectBindingsTabContent->addAndMakeVisible(clickRow.label.get());
        effectBindingsTabContent->addAndMakeVisible(clickRow.comboBox.get());
        y += rowHeight + 5;
        
        // Hold row
        auto& holdRow = bindingRows.emplace_back();
        holdRow.labelText = juce::String("Button ") + buttonText + " Hold";
        holdRow.label = std::make_unique<juce::Label>("", holdRow.labelText);
        holdRow.label->setFont(juce::Font(14.0f));
        holdRow.label->setColour(juce::Label::textColourId, juce::Colours::white);
        holdRow.label->setBounds(margin, y, labelWidth, rowHeight);
        
        holdRow.comboBox = std::make_unique<juce::ComboBox>();
        holdRow.comboBox->addItemList(inputEffects, 1);
        int holdEffectIndex = settingsManager.getInputFxButtonBinding(i, true);
        holdRow.comboBox->setSelectedItemIndex(holdEffectIndex, juce::dontSendNotification);
        holdRow.comboBox->setBounds(margin + labelWidth, y, comboWidth, rowHeight);
        holdRow.comboBox->addListener(this);
        holdRow.isInput = true;
        holdRow.buttonIndex = i;
        holdRow.isHold = true;
        
        effectBindingsTabContent->addAndMakeVisible(holdRow.label.get());
        effectBindingsTabContent->addAndMakeVisible(holdRow.comboBox.get());
        y += rowHeight + 5;
    }
    
    y += 20; // More extra space between sections for better visual separation
    
    // Create header for Track FX section with improved positioning
    trackFxHeaderComponent = std::make_unique<SectionHeaderComponent>("TRACK FX BUTTON BINDINGS");
    trackFxHeaderComponent->setBounds(margin, y, tab->getWidth() - 2*margin, headerHeight);
    effectBindingsTabContent->addAndMakeVisible(trackFxHeaderComponent.get());
    y += headerHeight + 10;  // Add more space after header
    
    // Position reset button
    resetEffectBindingsButton->setBounds(tab->getWidth() - 120 - margin, margin, 120, 30);
    // Get all track effects (combined list of native track effects and input effects)
    juce::StringArray trackEffects = menuStateManager->getCombinedTrackEffects();
    
    // Create binding rows for Track FX buttons
    for (int i = 0; i < 4; i++)
    {
        char buttonLetter = static_cast<char>('A' + i);
        juce::String buttonText = juce::String::charToString(buttonLetter);
        
        // Click row
        auto& clickRow = bindingRows.emplace_back();
        clickRow.labelText = juce::String("Button ") + buttonText + " Click";
        clickRow.label = std::make_unique<juce::Label>("", clickRow.labelText);
        clickRow.label->setFont(juce::Font(14.0f));
        clickRow.label->setColour(juce::Label::textColourId, juce::Colours::white);
        clickRow.label->setBounds(margin, y, labelWidth, rowHeight);
        
        clickRow.comboBox = std::make_unique<juce::ComboBox>();
        clickRow.comboBox->addItemList(trackEffects, 1);
        int clickEffectIndex = settingsManager.getTrackFxButtonBinding(i, false);
        clickRow.comboBox->setSelectedItemIndex(clickEffectIndex, juce::dontSendNotification);
        clickRow.comboBox->setBounds(margin + labelWidth, y, comboWidth, rowHeight);
        clickRow.comboBox->addListener(this);
        clickRow.isInput = false;
        clickRow.buttonIndex = i;
        clickRow.isHold = false;
        
        effectBindingsTabContent->addAndMakeVisible(clickRow.label.get());
        effectBindingsTabContent->addAndMakeVisible(clickRow.comboBox.get());
        y += rowHeight + 5;
        
        // Hold row
        auto& holdRow = bindingRows.emplace_back();
        holdRow.labelText = juce::String("Button ") + buttonText + " Hold";
        holdRow.label = std::make_unique<juce::Label>("", holdRow.labelText);
        holdRow.label->setFont(juce::Font(14.0f));
        holdRow.label->setColour(juce::Label::textColourId, juce::Colours::white);
        holdRow.label->setBounds(margin, y, labelWidth, rowHeight);
        
        holdRow.comboBox = std::make_unique<juce::ComboBox>();
        holdRow.comboBox->addItemList(trackEffects, 1);
        int holdEffectIndex = settingsManager.getTrackFxButtonBinding(i, true);
        holdRow.comboBox->setSelectedItemIndex(holdEffectIndex, juce::dontSendNotification);
        holdRow.comboBox->setBounds(margin + labelWidth, y, comboWidth, rowHeight);
        holdRow.comboBox->addListener(this);
        holdRow.isInput = false;
        holdRow.buttonIndex = i;
        holdRow.isHold = true;
        
        effectBindingsTabContent->addAndMakeVisible(holdRow.label.get());
        effectBindingsTabContent->addAndMakeVisible(holdRow.comboBox.get());
        y += rowHeight + 5;
    }
    
    // Set content component size based on its contents
    int contentHeight = y + 20; // Add padding at the bottom
    effectBindingsTabContent->setSize(tab->getWidth(), contentHeight);
    
    // Make the viewport fill the tab
    effectBindingsTabViewport->setBounds(0, 0, tab->getWidth(), tab->getHeight());
}

void SettingsWindow::resetEffectBindingsSettings()
{
    // Reset to default button indices using the default arrays
    for (int i = 0; i < kNumEffectButtons; i++)
    {
        // Input FX buttons
        settingsManager.setInputFxButtonBinding(i, false, defaultInputFxBindings[i][kClickIndex]);  // Click
        settingsManager.setInputFxButtonBinding(i, true, defaultInputFxBindings[i][kHoldIndex]);    // Hold
        
        // Track FX buttons
        settingsManager.setTrackFxButtonBinding(i, false, defaultTrackFxBindings[i][kClickIndex]);  // Click
        settingsManager.setTrackFxButtonBinding(i, true, defaultTrackFxBindings[i][kHoldIndex]);    // Hold
    }
    
    // Update UI
    for (auto& row : bindingRows)
    {
        int defaultIndex;
        
        if (row.isInput)
        {
            defaultIndex = row.isHold ? 
                defaultInputFxBindings[row.buttonIndex][kHoldIndex] : 
                defaultInputFxBindings[row.buttonIndex][kClickIndex];
        }
        else
        {
            defaultIndex = row.isHold ? 
                defaultTrackFxBindings[row.buttonIndex][kHoldIndex] : 
                defaultTrackFxBindings[row.buttonIndex][kClickIndex];
        }
        
        row.comboBox->setSelectedItemIndex(defaultIndex, juce::dontSendNotification);
    }
    
    // Apply the changes to settings manager and save to disk
    applySettings();
    
    // Log that reset was completed
    juce::Logger::writeToLog("Effect bindings reset to default values");
}

int SettingsWindow::calculateContentHeight(juce::Component* content)
{
    int maxBottom = 0;
    
    // Iterate through all child components to find the lowest bottom edge
    for (int i = 0; i < content->getNumChildComponents(); ++i)
    {
        juce::Component* child = content->getChildComponent(i);
        maxBottom = juce::jmax(maxBottom, child->getBottom());
    }
    
    // Add some extra padding at the bottom
    return maxBottom + 30;
}