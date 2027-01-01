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

// Define the section header component class
class SettingsWindow::SectionHeaderComponent : public juce::Component
{
public:
    explicit SectionHeaderComponent(const juce::String& headerText) : text(headerText) {}

    void paint(juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat().reduced(2.0f);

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
SettingsWindow::SettingsWindow(SettingsManager& settingsManagerToUse,
                               AudioEngine& audioEngineToUse,
                               juce::AudioDeviceManager& deviceManagerToUse,
                               KeybindingManager& keyManager,
                               MenuStateManager& menuStateManagerToUse,
                               std::function<bool()> isRecordingCheck,
                               VirtualLooper::MidiMapper* midiMapperToUse,
                               VirtualLooper::MidiInputManager* midiInputManagerToUse)
    : settingsManager(settingsManagerToUse),
      audioEngine(audioEngineToUse),
      deviceManager(deviceManagerToUse),
      menuStateManager(&menuStateManagerToUse),
      isRecordingCallback(std::move(isRecordingCheck))
{
    tabs = std::make_unique<juce::TabbedComponent>(juce::TabbedButtonBar::TabsAtTop);

    auto* audioTab = new juce::Component();
    auto* appearanceTab = new juce::Component();
    auto* defaultsTab = new juce::Component();
    auto* effectBindingsTab = new juce::Component();

    tabs->addTab("Audio", Theme::Colors::bgPanel, audioTab, true);
    tabs->addTab("Appearance", Theme::Colors::bgPanel, appearanceTab, true);
    tabs->addTab("Defaults for new sessions", Theme::Colors::bgPanel, defaultsTab, true);
    tabs->addTab("Effect-Bindings", Theme::Colors::bgPanel, effectBindingsTab, true);

    // keybindingsTab is owned by our unique_ptr; pass deleteComponentWhenNotNeeded = false (M25)
    keybindingsTab = std::make_unique<KeybindingsTab>(keyManager, settingsManager);
    tabs->addTab("Keybindings", Theme::Colors::bgPanel, keybindingsTab.get(), false);

    if (midiMapperToUse != nullptr && midiInputManagerToUse != nullptr) {
        midiTab = std::make_unique<MidiTab>(*midiMapperToUse, *midiInputManagerToUse, settingsManager);
        tabs->addTab("MIDI", Theme::Colors::bgPanel, midiTab.get(), false);
    }

    // Listen to changes on the shared AudioDeviceManager so device state is saved immediately
    deviceManager.addChangeListener(this);

    setupAudioTab();
    setupAppearanceTab();
    setupDefaultsTab();
    setupEffectBindingsTab();

    addAndMakeVisible(tabs.get());

    updateUIFromSettings();

#if JUCE_IOS || JUCE_ANDROID
    closeButton = std::make_unique<juce::TextButton>("Close");
    closeButton->addListener(this);
    closeButton->setColour(juce::TextButton::buttonColourId, Theme::Colors::bgPanelRaised);
    closeButton->setColour(juce::TextButton::textColourOffId, Theme::Colors::textPrimary);
    addAndMakeVisible(closeButton.get());
#endif

    setSize(760, 580);
    startTimer(200);
}

SettingsWindow::~SettingsWindow()
{
    stopTimer();
    deviceManager.removeChangeListener(this);
    if (primaryColorSelector != nullptr)
        primaryColorSelector->removeChangeListener(this);
    if (secondaryColorSelector != nullptr)
        secondaryColorSelector->removeChangeListener(this);

    saveCurrentAudioDeviceState();
    applySettings();
}

//==============================================================================
void SettingsWindow::paint(juce::Graphics& g)
{
    g.fillAll(Theme::Colors::bgBase);
}

void SettingsWindow::resized()
{
    if (tabs == nullptr)
        return;

    tabs->setBounds(getLocalBounds().reduced(4));

#if JUCE_IOS || JUCE_ANDROID
    if (closeButton != nullptr)
    {
        const int mobileCloseButtonWidth = 100;
        const int mobileCloseButtonHeight = 36;
        const int closeButtonMargin = 12;
        closeButton->setBounds(
            getWidth() - mobileCloseButtonWidth - closeButtonMargin,
            getHeight() - mobileCloseButtonHeight - closeButtonMargin,
            mobileCloseButtonWidth,
            mobileCloseButtonHeight);
    }
#endif

    for (int i = 0; i < tabs->getNumTabs(); ++i)
    {
        if (auto* tab = tabs->getTabContentComponent(i))
        {
            switch (i)
            {
                case 0: // Audio tab
                    if (audioTabViewport != nullptr)
                    {
                        audioTabViewport->setBounds(0, 0, tab->getWidth(), tab->getHeight());
                        if (audioTabContent != nullptr)
                        {
                            const int w = juce::jmax(320, tab->getWidth() - 16);
                            if (resetAudioButton != nullptr)
                                resetAudioButton->setBounds(w - 130, 10, 120, 26);
                            if (audioRecordingWarningLabel != nullptr)
                                audioRecordingWarningLabel->setBounds(16, 10, w - 160, 26);
                            if (audioDeviceSelector != nullptr)
                                audioDeviceSelector->setBounds(16, 46, w - 32, juce::jmax(360, tab->getHeight() - 70));
                            audioTabContent->setSize(tab->getWidth(),
                                                     juce::jmax(tab->getHeight(), calculateContentHeight(audioTabContent.get())));
                        }
                    }
                    break;

                case 1: // Appearance tab
                    if (appearanceTabViewport != nullptr)
                    {
                        appearanceTabViewport->setBounds(0, 0, tab->getWidth(), tab->getHeight());
                        if (appearanceTabContent != nullptr)
                            appearanceTabContent->setSize(tab->getWidth(),
                                                          juce::jmax(tab->getHeight(), calculateContentHeight(appearanceTabContent.get())));
                    }
                    break;

                case 2: // Defaults for new sessions tab
                    if (defaultsTabViewport != nullptr)
                    {
                        defaultsTabViewport->setBounds(0, 0, tab->getWidth(), tab->getHeight());
                        if (defaultsTabContent != nullptr)
                        {
                            const int labelWidth = 190;
                            const int controlHeight = 24;
                            const int trackSectionStartY = 250;
                            const int w = tab->getWidth();

                            if (generalHeaderComponent != nullptr)
                                generalHeaderComponent->setBounds(20, 10, w - 40, 30);
                            if (trackHeaderComponent != nullptr)
                                trackHeaderComponent->setBounds(20, trackSectionStartY, w - 40, 30);

                            if (defaultBPMSlider != nullptr)
                                defaultBPMSlider->setBounds(labelWidth, 50, 220, controlHeight);

                            const int volumeStartY = 90;
                            if (inputVolumeSlider != nullptr)
                                inputVolumeSlider->setBounds(labelWidth, volumeStartY, 220, controlHeight);
                            if (inputRouteVolumeSlider != nullptr)
                                inputRouteVolumeSlider->setBounds(labelWidth, volumeStartY + 40, 220, controlHeight);
                            if (outputVolumeSlider != nullptr)
                                outputVolumeSlider->setBounds(labelWidth, volumeStartY + 80, 220, controlHeight);
                            if (defaultMetronomeToggle != nullptr)
                                defaultMetronomeToggle->setBounds(labelWidth, volumeStartY + 120, 24, controlHeight);

                            if (trackLoopLengthSlider != nullptr)
                                trackLoopLengthSlider->setBounds(labelWidth, trackSectionStartY + 40, 220, controlHeight);
                            if (trackVolumeSlider != nullptr)
                                trackVolumeSlider->setBounds(labelWidth, trackSectionStartY + 80, 220, controlHeight);
                            if (trackPanSlider != nullptr)
                                trackPanSlider->setBounds(labelWidth, trackSectionStartY + 120, 220, controlHeight);
                            if (trackSyncToggle != nullptr)
                                trackSyncToggle->setBounds(labelWidth, trackSectionStartY + 160, 24, controlHeight);
                            if (buttonHoldDurationSlider != nullptr)
                                buttonHoldDurationSlider->setBounds(labelWidth, trackSectionStartY + 200, 220, controlHeight);

                            if (resetDefaultsButton != nullptr)
                                resetDefaultsButton->setBounds(w - 130, 10, 120, 26);

                            defaultsTabContent->setSize(w,
                                                        juce::jmax(tab->getHeight(), calculateContentHeight(defaultsTabContent.get())));
                        }
                    }
                    break;

                case 3: // Effect Bindings tab
                    if (effectBindingsTabViewport != nullptr)
                    {
                        effectBindingsTabViewport->setBounds(0, 0, tab->getWidth(), tab->getHeight());
                        if (effectBindingsTabContent != nullptr)
                        {
                            const int w = tab->getWidth();
                            if (resetEffectBindingsButton != nullptr)
                                resetEffectBindingsButton->setBounds(w - 130, 10, 120, 28);
                            if (inputFxHeaderComponent != nullptr)
                                inputFxHeaderComponent->setBounds(20, 20, w - 40, 30);
                            if (trackFxHeaderComponent != nullptr)
                            {
                                int trackFxY = 240;
                                for (const auto& row : bindingRows)
                                {
                                    if (!row.isInput && row.label != nullptr)
                                    {
                                        trackFxY = row.label->getY() - 45;
                                        break;
                                    }
                                }
                                trackFxHeaderComponent->setBounds(20, trackFxY, w - 40, 30);
                            }
                            effectBindingsTabContent->setSize(w,
                                                              juce::jmax(tab->getHeight(), calculateContentHeight(effectBindingsTabContent.get())));
                        }
                    }
                    break;

                default:
                    break;
            }
        }
    }
}

//==============================================================================
void SettingsWindow::setupAudioTab()
{
    auto* tab = tabs->getTabContentComponent(0);

    audioTabContent = std::make_unique<juce::Component>();
    audioTabViewport = std::make_unique<juce::Viewport>();
    audioTabViewport->setViewedComponent(audioTabContent.get(), false);
    audioTabViewport->setScrollBarsShown(true, false);
    tab->addAndMakeVisible(audioTabViewport.get());

    audioRecordingWarningLabel = std::make_unique<juce::Label>();
    audioRecordingWarningLabel->setColour(juce::Label::textColourId, Theme::Colors::warn);
    audioRecordingWarningLabel->setFont(Theme::Type::body());
    audioRecordingWarningLabel->setText(
        "Recording in progress: changing audio device may interrupt the active take.",
        juce::dontSendNotification);
    audioRecordingWarningLabel->setVisible(isRecordingCallback != nullptr && isRecordingCallback());
    audioTabContent->addAndMakeVisible(audioRecordingWarningLabel.get());

    resetAudioButton = std::make_unique<juce::TextButton>("Reset to Default");
    resetAudioButton->addListener(this);
    resetAudioButton->setColour(juce::TextButton::buttonColourId, Theme::Colors::danger.darker(0.2f));
    resetAudioButton->setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    audioTabContent->addAndMakeVisible(resetAudioButton.get());

    // Use JUCE's built-in selector bound to the live AudioDeviceManager (C10)
    audioDeviceSelector = std::make_unique<juce::AudioDeviceSelectorComponent>(
        deviceManager,
        0, 2,   // min/max input channels
        0, 2,   // min/max output channels
        false,  // show MIDI input options (enabled in plan 09)
        false,  // show MIDI output selector
        true,   // show channels as stereo pairs
        false); // hide advanced options button
    audioTabContent->addAndMakeVisible(audioDeviceSelector.get());

    audioTabContent->setSize(tab->getWidth(), juce::jmax(440, tab->getHeight()));
    audioTabViewport->setBounds(0, 0, tab->getWidth(), tab->getHeight());
}

void SettingsWindow::setupAppearanceTab()
{
    auto* tab = tabs->getTabContentComponent(1);

    appearanceTabContent = std::make_unique<juce::Component>();
    appearanceTabViewport = std::make_unique<juce::Viewport>();
    appearanceTabViewport->setViewedComponent(appearanceTabContent.get(), false);
    appearanceTabViewport->setScrollBarsShown(true, false);
    tab->addAndMakeVisible(appearanceTabViewport.get());

    resetAppearanceButton = std::make_unique<juce::TextButton>("Reset to Default");
    resetAppearanceButton->addListener(this);
    resetAppearanceButton->setColour(juce::TextButton::buttonColourId, Theme::Colors::danger.darker(0.2f));
    resetAppearanceButton->setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    appearanceTabContent->addAndMakeVisible(resetAppearanceButton.get());

    const int margin = 20;
    const int controlHeight = 24;
    const int colorSelectorHeight = 190;
    resetAppearanceButton->setBounds(juce::jmax(200, tab->getWidth() - 130), 10, 120, 26);

    restartLabel = std::make_unique<juce::Label>(
        "restartLabel",
        "Note: Accent color changes take effect after closing Settings or restarting.");
    restartLabel->setFont(Theme::Type::body());
    restartLabel->setColour(juce::Label::textColourId, juce::Colours::lightgoldenrodyellow);
    restartLabel->setJustificationType(juce::Justification::centredLeft);
    appearanceTabContent->addAndMakeVisible(restartLabel.get());
    restartLabel->setBounds(margin, 12, 460, 26);

    primaryColorSelector = std::make_unique<juce::ColourSelector>(
        juce::ColourSelector::showColourAtTop |
        juce::ColourSelector::showSliders |
        juce::ColourSelector::showColourspace);
    secondaryColorSelector = std::make_unique<juce::ColourSelector>(
        juce::ColourSelector::showColourAtTop |
        juce::ColourSelector::showSliders |
        juce::ColourSelector::showColourspace);

    primaryColorSelector->addChangeListener(this);
    secondaryColorSelector->addChangeListener(this);

    auto* primaryColorLabel = new juce::Label("", "Primary Color:");
    auto* secondaryColorLabel = new juce::Label("", "Secondary Color:");
    primaryColorLabel->setFont(Theme::Type::title());
    secondaryColorLabel->setFont(Theme::Type::title());
    ownedComponents.add(primaryColorLabel);
    ownedComponents.add(secondaryColorLabel);

    appearanceTabContent->addAndMakeVisible(primaryColorLabel);
    appearanceTabContent->addAndMakeVisible(secondaryColorLabel);
    appearanceTabContent->addAndMakeVisible(primaryColorSelector.get());
    appearanceTabContent->addAndMakeVisible(secondaryColorSelector.get());

    const int tabWidth = tab->getWidth() > 0 ? tab->getWidth() : 640;
    const int colorSelectorWidth = (tabWidth - (3 * margin)) / 2;

    primaryColorLabel->setBounds(margin, 56, colorSelectorWidth, controlHeight);
    primaryColorSelector->setBounds(margin, 56 + controlHeight + 4, colorSelectorWidth, colorSelectorHeight);

    secondaryColorLabel->setBounds(2 * margin + colorSelectorWidth, 56, colorSelectorWidth, controlHeight);
    secondaryColorSelector->setBounds(2 * margin + colorSelectorWidth, 56 + controlHeight + 4, colorSelectorWidth, colorSelectorHeight);

    const int contentHeight = juce::jmax(calculateContentHeight(appearanceTabContent.get()), 320);
    appearanceTabContent->setSize(tabWidth, contentHeight);
    appearanceTabViewport->setBounds(0, 0, tab->getWidth(), tab->getHeight());
}

void SettingsWindow::setupDefaultsTab()
{
    auto* tab = tabs->getTabContentComponent(2);

    defaultsTabContent = std::make_unique<juce::Component>();
    defaultsTabViewport = std::make_unique<juce::Viewport>();
    defaultsTabViewport->setViewedComponent(defaultsTabContent.get(), false);
    defaultsTabViewport->setScrollBarsShown(true, false);
    tab->addAndMakeVisible(defaultsTabViewport.get());

    resetDefaultsButton = std::make_unique<juce::TextButton>("Reset to Default");
    resetDefaultsButton->addListener(this);
    resetDefaultsButton->setColour(juce::TextButton::buttonColourId, Theme::Colors::danger.darker(0.2f));
    resetDefaultsButton->setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    defaultsTabContent->addAndMakeVisible(resetDefaultsButton.get());

    generalHeaderComponent = std::make_unique<SectionHeaderComponent>("GENERAL DEFAULTS (NEW SESSIONS)");
    trackHeaderComponent = std::make_unique<SectionHeaderComponent>("LOOP TRACK DEFAULTS");
    defaultsTabContent->addAndMakeVisible(generalHeaderComponent.get());
    defaultsTabContent->addAndMakeVisible(trackHeaderComponent.get());

    auto makeAttachedLabel = [this](const juce::String& text, juce::Component* target) {
        auto* label = new juce::Label("", text);
        label->attachToComponent(target, true);
        label->setColour(juce::Label::textColourId, juce::Colours::white);
        ownedComponents.add(label);
        defaultsTabContent->addAndMakeVisible(label);
        return label;
    };

    defaultBPMSlider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
    defaultBPMSlider->setRange(40, 300, 1);
    defaultBPMSlider->setTextValueSuffix(" BPM");
    defaultBPMSlider->addListener(this);
    defaultsTabContent->addAndMakeVisible(defaultBPMSlider.get());
    makeAttachedLabel("Default BPM:", defaultBPMSlider.get());

    inputVolumeSlider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
    inputVolumeSlider->setRange(0.0, 1.0, 0.01);
    inputVolumeSlider->addListener(this);
    defaultsTabContent->addAndMakeVisible(inputVolumeSlider.get());
    makeAttachedLabel("Default Input Volume:", inputVolumeSlider.get());

    inputRouteVolumeSlider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
    inputRouteVolumeSlider->setRange(0.0, 1.0, 0.01);
    inputRouteVolumeSlider->addListener(this);
    defaultsTabContent->addAndMakeVisible(inputRouteVolumeSlider.get());
    makeAttachedLabel("Default Input Route Vol:", inputRouteVolumeSlider.get());

    outputVolumeSlider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
    outputVolumeSlider->setRange(0.0, 1.0, 0.01);
    outputVolumeSlider->addListener(this);
    defaultsTabContent->addAndMakeVisible(outputVolumeSlider.get());
    makeAttachedLabel("Default Output Volume:", outputVolumeSlider.get());

    defaultMetronomeToggle = std::make_unique<juce::ToggleButton>("");
    defaultMetronomeToggle->addListener(this);
    defaultsTabContent->addAndMakeVisible(defaultMetronomeToggle.get());
    makeAttachedLabel("Enable Metronome:", defaultMetronomeToggle.get());

    trackLoopLengthSlider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
    trackLoopLengthSlider->setRange(1, 32, 1);
    trackLoopLengthSlider->setTextValueSuffix(" beats");
    trackLoopLengthSlider->addListener(this);
    defaultsTabContent->addAndMakeVisible(trackLoopLengthSlider.get());
    makeAttachedLabel("Loop Length:", trackLoopLengthSlider.get());

    trackVolumeSlider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
    trackVolumeSlider->setRange(0.0, 1.0, 0.01);
    trackVolumeSlider->addListener(this);
    defaultsTabContent->addAndMakeVisible(trackVolumeSlider.get());
    makeAttachedLabel("Volume:", trackVolumeSlider.get());

    trackPanSlider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
    trackPanSlider->setRange(-1.0, 1.0, 0.01);
    trackPanSlider->addListener(this);
    defaultsTabContent->addAndMakeVisible(trackPanSlider.get());
    makeAttachedLabel("Pan:", trackPanSlider.get());

    trackSyncToggle = std::make_unique<juce::ToggleButton>("");
    trackSyncToggle->addListener(this);
    defaultsTabContent->addAndMakeVisible(trackSyncToggle.get());
    makeAttachedLabel("Sync to Master Tempo:", trackSyncToggle.get());

    // Single hold duration range and default shared across mouse/keyboard/UI (M7)
    buttonHoldDurationSlider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
    buttonHoldDurationSlider->setRange(SettingsManager::Defaults::holdDurationMin,
                                       SettingsManager::Defaults::holdDurationMax, 0.05);
    buttonHoldDurationSlider->setTextValueSuffix(" s");
    buttonHoldDurationSlider->setNumDecimalPlacesToDisplay(2);
    buttonHoldDurationSlider->addListener(this);
    defaultsTabContent->addAndMakeVisible(buttonHoldDurationSlider.get());
    makeAttachedLabel("Hold Duration:", buttonHoldDurationSlider.get());

    const int contentHeight = calculateContentHeight(defaultsTabContent.get());
    defaultsTabContent->setSize(tab->getWidth(), juce::jmax(490, contentHeight));
    defaultsTabViewport->setBounds(0, 0, tab->getWidth(), tab->getHeight());
}

//==============================================================================
void SettingsWindow::updateUIFromSettings()
{
    if (primaryColorSelector != nullptr)
        primaryColorSelector->setCurrentColour(settingsManager.getPrimaryColour());
    if (secondaryColorSelector != nullptr)
        secondaryColorSelector->setCurrentColour(settingsManager.getSecondaryColour());

    if (defaultBPMSlider != nullptr)
        defaultBPMSlider->setValue(settingsManager.getDefaultBPM(), juce::dontSendNotification);
    if (defaultMetronomeToggle != nullptr)
        defaultMetronomeToggle->setToggleState(settingsManager.getDefaultMetronomeEnabled(), juce::dontSendNotification);

    if (inputVolumeSlider != nullptr)
        inputVolumeSlider->setValue(settingsManager.getDefaultInputGain(), juce::dontSendNotification);
    if (inputRouteVolumeSlider != nullptr)
        inputRouteVolumeSlider->setValue(settingsManager.getDefaultInputRouteVolume(), juce::dontSendNotification);
    if (outputVolumeSlider != nullptr)
        outputVolumeSlider->setValue(settingsManager.getDefaultMainVolume(), juce::dontSendNotification);

    if (trackLoopLengthSlider != nullptr)
        trackLoopLengthSlider->setValue(settingsManager.getDefaultTrackLoopLengthInBeats(), juce::dontSendNotification);
    if (trackVolumeSlider != nullptr)
        trackVolumeSlider->setValue(settingsManager.getDefaultTrackVolume(), juce::dontSendNotification);
    if (trackPanSlider != nullptr)
        trackPanSlider->setValue(settingsManager.getDefaultTrackPan(), juce::dontSendNotification);
    if (trackSyncToggle != nullptr)
        trackSyncToggle->setToggleState(settingsManager.getDefaultTrackSyncToTempo(), juce::dontSendNotification);

    // Part A: Load saved hold duration into the slider when opening Settings
    if (buttonHoldDurationSlider != nullptr)
        buttonHoldDurationSlider->setValue(settingsManager.getButtonHoldDuration(), juce::dontSendNotification);
}

void SettingsWindow::saveCurrentAudioDeviceState()
{
    if (auto state = deviceManager.createStateXml())
    {
        settingsManager.setAudioDeviceStateXml(state.get());
        settingsManager.saveSettings();
    }
}

void SettingsWindow::applySettings()
{
    if (primaryColorSelector != nullptr)
        settingsManager.setPrimaryColour(primaryColorSelector->getCurrentColour());
    if (secondaryColorSelector != nullptr)
        settingsManager.setSecondaryColour(secondaryColorSelector->getCurrentColour());

    if (defaultBPMSlider != nullptr)
        settingsManager.setDefaultBPM(static_cast<int>(defaultBPMSlider->getValue()));
    if (defaultMetronomeToggle != nullptr)
        settingsManager.setDefaultMetronomeEnabled(defaultMetronomeToggle->getToggleState());

    if (inputVolumeSlider != nullptr)
        settingsManager.setDefaultInputGain(static_cast<float>(inputVolumeSlider->getValue()));
    if (inputRouteVolumeSlider != nullptr)
        settingsManager.setDefaultInputRouteVolume(static_cast<float>(inputRouteVolumeSlider->getValue()));
    if (outputVolumeSlider != nullptr)
        settingsManager.setDefaultMainVolume(static_cast<float>(outputVolumeSlider->getValue()));

    if (trackLoopLengthSlider != nullptr)
        settingsManager.setDefaultTrackLoopLengthInBeats(static_cast<int>(trackLoopLengthSlider->getValue()));
    if (trackVolumeSlider != nullptr)
        settingsManager.setDefaultTrackVolume(static_cast<float>(trackVolumeSlider->getValue()));
    if (trackPanSlider != nullptr)
        settingsManager.setDefaultTrackPan(static_cast<float>(trackPanSlider->getValue()));
    if (trackSyncToggle != nullptr)
        settingsManager.setDefaultTrackSyncToTempo(trackSyncToggle->getToggleState());

    if (buttonHoldDurationSlider != nullptr)
        settingsManager.setButtonHoldDuration(static_cast<float>(buttonHoldDurationSlider->getValue()));

    settingsManager.saveSettings();
}

//==============================================================================
void SettingsWindow::buttonClicked(juce::Button* button)
{
    if (button == closeButton.get())
    {
        saveCurrentAudioDeviceState();
        applySettings();
        if (auto* dw = findParentComponentOfClass<juce::DialogWindow>())
            dw->closeButtonPressed();
    }
    else if (button == defaultMetronomeToggle.get() || button == trackSyncToggle.get())
    {
        applySettings();
    }
    else if (button == resetAudioButton.get())
    {
        if (isRecordingCallback != nullptr && isRecordingCallback())
        {
            juce::Component::SafePointer<SettingsWindow> safeThis(this);
            juce::AlertWindow::showOkCancelBox(
                juce::AlertWindow::WarningIcon,
                "Recording in Progress",
                "A track is currently recording. Resetting the audio device may stop the take. Continue?",
                "Reset Audio",
                "Cancel",
                this,
                juce::ModalCallbackFunction::create([safeThis](int result) {
                    if (result == 1 && safeThis != nullptr)
                        safeThis->resetAudioSettings();
                }));
            return;
        }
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
        showResetConfirmation("Effect-Bindings", [this]() { resetEffectBindingsSettings(); });
    }
}

void SettingsWindow::comboBoxChanged(juce::ComboBox* comboBox)
{
    for (auto& row : bindingRows)
    {
        if (comboBox == row.comboBox.get())
        {
            const juce::String selectedName =
                comboBox->getSelectedId() > 0 ? comboBox->getText() : juce::String();

            if (row.isInput)
                settingsManager.setInputFxButtonBindingName(row.buttonIndex, row.isHold, selectedName);
            else
                settingsManager.setTrackFxButtonBindingName(row.buttonIndex, row.isHold, selectedName);

            settingsManager.saveSettings();
            return;
        }
    }
}

void SettingsWindow::sliderValueChanged(juce::Slider*)
{
    // Intentionally do not write to disk on every drag step (M24).
    // Settings are persisted in sliderDragEnded() and on window close.
}

void SettingsWindow::sliderDragEnded(juce::Slider*)
{
    applySettings();
}

void SettingsWindow::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    if (source == &deviceManager)
    {
        saveCurrentAudioDeviceState();
    }
    else if (source == primaryColorSelector.get() || source == secondaryColorSelector.get())
    {
        applySettings();
    }
}

void SettingsWindow::showResetConfirmation(const juce::String& tabName,
                                           std::function<void()> resetFunction)
{
    juce::Component::SafePointer<SettingsWindow> safeThis(this);
    juce::AlertWindow::showOkCancelBox(
        juce::AlertWindow::QuestionIcon,
        "Reset " + tabName + " Settings",
        "Are you sure you want to reset all " + tabName.toLowerCase() + " settings to their default values?",
        "Reset",
        "Cancel",
        this,
        juce::ModalCallbackFunction::create([safeThis, resetFunction](int result) {
            if (result == 1 && safeThis != nullptr)
            {
                resetFunction();
                safeThis->updateUIFromSettings();
                safeThis->applySettings();
            }
        }));
}

void SettingsWindow::resetAudioSettings()
{
    settingsManager.clearAudioDeviceStateXml();
    const juce::String error = deviceManager.initialise(2, 2, nullptr, true);
    if (error.isNotEmpty() || deviceManager.getCurrentAudioDevice() == nullptr)
    {
        juce::AlertWindow::showMessageBoxAsync(
            juce::AlertWindow::WarningIcon,
            "Audio Device Error",
            error.isNotEmpty() ? error : "Failed to initialize default audio device.");
    }
    else
    {
        saveCurrentAudioDeviceState();
    }
}

void SettingsWindow::resetAppearanceSettings()
{
    settingsManager.setPrimaryColour(juce::Colour(SettingsManager::Defaults::primaryColour));
    settingsManager.setSecondaryColour(juce::Colour(SettingsManager::Defaults::secondaryColour));
}

void SettingsWindow::resetDefaultSettings()
{
    settingsManager.setDefaultBPM(SettingsManager::Defaults::bpm);
    settingsManager.setDefaultMetronomeEnabled(SettingsManager::Defaults::metronomeEnabled);
    settingsManager.setDefaultTrackLoopLengthInBeats(SettingsManager::Defaults::loopLengthInBeats);
    settingsManager.setDefaultTrackVolume(SettingsManager::Defaults::trackVolume);
    settingsManager.setDefaultTrackPan(SettingsManager::Defaults::trackPan);
    settingsManager.setDefaultTrackSyncToTempo(SettingsManager::Defaults::trackSyncToTempo);
    settingsManager.setButtonHoldDuration(SettingsManager::Defaults::buttonHoldDuration);
    settingsManager.setDefaultInputGain(SettingsManager::Defaults::inputGain);
    settingsManager.setDefaultInputRouteVolume(SettingsManager::Defaults::inputRouteVolume);
    settingsManager.setDefaultMainVolume(SettingsManager::Defaults::mainVolume);
}

void SettingsWindow::timerCallback()
{
    if (audioRecordingWarningLabel != nullptr && isRecordingCallback != nullptr)
    {
        const bool shouldShow = isRecordingCallback();
        if (audioRecordingWarningLabel->isVisible() != shouldShow)
            audioRecordingWarningLabel->setVisible(shouldShow);
    }
}

void SettingsWindow::resetKeybindingsSettings()
{
    if (keybindingsTab != nullptr)
        keybindingsTab->triggerResetButtonClick();
}

//==============================================================================
void SettingsWindow::setupEffectBindingsTab()
{
    if (menuStateManager == nullptr)
        return;

    auto* tab = tabs->getTabContentComponent(3);

    effectBindingsTabContent = std::make_unique<juce::Component>();
    effectBindingsTabViewport = std::make_unique<juce::Viewport>();
    effectBindingsTabViewport->setViewedComponent(effectBindingsTabContent.get(), false);
    effectBindingsTabViewport->setScrollBarsShown(true, false);
    tab->addAndMakeVisible(effectBindingsTabViewport.get());

    const juce::StringArray& inputEffects = menuStateManager->inputEffects;
    const juce::StringArray trackEffects = menuStateManager->getCombinedTrackEffects();

    // One-time migration from legacy integer indices to effect names (M27)
    settingsManager.migrateEffectBindings(inputEffects, trackEffects);

    resetEffectBindingsButton = std::make_unique<juce::TextButton>("Reset to Default");
    resetEffectBindingsButton->addListener(this);
    resetEffectBindingsButton->setColour(juce::TextButton::buttonColourId, Theme::Colors::danger.darker(0.2f));
    resetEffectBindingsButton->setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    effectBindingsTabContent->addAndMakeVisible(resetEffectBindingsButton.get());

    const int margin = 20;
    const int rowHeight = 30;
    const int labelWidth = 150;
    const int comboWidth = 220;
    const int headerHeight = 30;
    int y = margin;

    inputFxHeaderComponent = std::make_unique<SectionHeaderComponent>("INPUT FX BUTTON BINDINGS");
    inputFxHeaderComponent->setBounds(margin, y, tab->getWidth() - 2 * margin, headerHeight);
    effectBindingsTabContent->addAndMakeVisible(inputFxHeaderComponent.get());
    y += headerHeight + 10;

    auto addBindingRow = [&](bool isInput, int buttonIndex, bool isHold,
                             const juce::StringArray& effectsList) {
        const char buttonLetter = static_cast<char>('A' + buttonIndex);
        auto& row = bindingRows.emplace_back();
        row.labelText = juce::String("Button ") + juce::String::charToString(buttonLetter) +
                        (isHold ? " Hold" : " Click");
        row.label = std::make_unique<juce::Label>("", row.labelText);
        row.label->setFont(Theme::Type::body());
        row.label->setColour(juce::Label::textColourId, juce::Colours::white);
        row.label->setBounds(margin, y, labelWidth, rowHeight);

        row.comboBox = std::make_unique<juce::ComboBox>();
        row.comboBox->setTextWhenNothingSelected("None");
        row.comboBox->addItemList(effectsList, 1);

        const juce::String savedName = isInput
            ? settingsManager.getInputFxButtonBindingName(buttonIndex, isHold)
            : settingsManager.getTrackFxButtonBindingName(buttonIndex, isHold);
        const int idx = SettingsManager::resolveEffectIndex(savedName, effectsList);
        if (idx >= 0)
            row.comboBox->setSelectedItemIndex(idx, juce::dontSendNotification);
        else
            row.comboBox->setSelectedId(0, juce::dontSendNotification);

        row.comboBox->setBounds(margin + labelWidth, y, comboWidth, rowHeight);
        row.comboBox->addListener(this);
        row.isInput = isInput;
        row.buttonIndex = buttonIndex;
        row.isHold = isHold;

        effectBindingsTabContent->addAndMakeVisible(row.label.get());
        effectBindingsTabContent->addAndMakeVisible(row.comboBox.get());
        y += rowHeight + 5;
    };

    for (int i = 0; i < kNumEffectButtons; ++i)
    {
        addBindingRow(true, i, false, inputEffects);
        addBindingRow(true, i, true, inputEffects);
    }

    y += 20;

    trackFxHeaderComponent = std::make_unique<SectionHeaderComponent>("TRACK FX BUTTON BINDINGS");
    trackFxHeaderComponent->setBounds(margin, y, tab->getWidth() - 2 * margin, headerHeight);
    effectBindingsTabContent->addAndMakeVisible(trackFxHeaderComponent.get());
    y += headerHeight + 10;

    for (int i = 0; i < kNumEffectButtons; ++i)
    {
        addBindingRow(false, i, false, trackEffects);
        addBindingRow(false, i, true, trackEffects);
    }

    resetEffectBindingsButton->setBounds(tab->getWidth() - 130, 10, 120, 28);
    effectBindingsTabContent->setSize(tab->getWidth(), y + 20);
    effectBindingsTabViewport->setBounds(0, 0, tab->getWidth(), tab->getHeight());
}

void SettingsWindow::resetEffectBindingsSettings()
{
    if (menuStateManager == nullptr)
        return;

    const juce::StringArray& inputEffects = menuStateManager->inputEffects;
    const juce::StringArray trackEffects = menuStateManager->getCombinedTrackEffects();

    auto nameAt = [](const juce::StringArray& list, int idx) -> juce::String {
        return (idx >= 0 && idx < list.size()) ? list[idx] : juce::String();
    };

    for (int i = 0; i < kNumEffectButtons; ++i)
    {
        settingsManager.setInputFxButtonBindingName(
            i, false, nameAt(inputEffects, SettingsManager::Defaults::defaultInputFxClick[i]));
        settingsManager.setInputFxButtonBindingName(
            i, true, nameAt(inputEffects, SettingsManager::Defaults::defaultInputFxHold[i]));
        settingsManager.setTrackFxButtonBindingName(
            i, false, nameAt(trackEffects, SettingsManager::Defaults::defaultTrackFxClick[i]));
        settingsManager.setTrackFxButtonBindingName(
            i, true, nameAt(trackEffects, SettingsManager::Defaults::defaultTrackFxHold[i]));
    }

    for (auto& row : bindingRows)
    {
        const auto& list = row.isInput ? inputEffects : trackEffects;
        const juce::String name = row.isInput
            ? settingsManager.getInputFxButtonBindingName(row.buttonIndex, row.isHold)
            : settingsManager.getTrackFxButtonBindingName(row.buttonIndex, row.isHold);
        const int idx = SettingsManager::resolveEffectIndex(name, list);
        if (idx >= 0)
            row.comboBox->setSelectedItemIndex(idx, juce::dontSendNotification);
        else
            row.comboBox->setSelectedId(0, juce::dontSendNotification);
    }

    settingsManager.saveSettings();
}

int SettingsWindow::calculateContentHeight(juce::Component* content)
{
    if (content == nullptr)
        return 0;

    int maxBottom = 0;
    for (int i = 0; i < content->getNumChildComponents(); ++i)
        maxBottom = juce::jmax(maxBottom, content->getChildComponent(i)->getBottom());

    return maxBottom + 30;
}
