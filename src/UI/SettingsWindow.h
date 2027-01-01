/*
  ==============================================================================

    SettingsWindow.h
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Window for configuring application settings including audio devices,
    appearance, and default project settings

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include <functional>
#include "../SettingsManager.h"
#include "KeybindingsTab.h"
#include "MidiTab.h"
#include "MenuStateManager.h"
#include "../AudioEngine.h"

//==============================================================================
/**
    SettingsWindow provides a tabbed interface for configuring all application
    settings, including the live audio device manager, UI appearance, and
    default values for new sessions.
*/
class SettingsWindow  : public juce::Component,
                        public juce::ChangeListener,
                        public juce::Button::Listener,
                        public juce::ComboBox::Listener,
                        public juce::Slider::Listener,
                        public juce::Timer
{
public:
    //==============================================================================
    SettingsWindow(SettingsManager& settingsManagerToUse,
                   AudioEngine& audioEngineToUse,
                   juce::AudioDeviceManager& deviceManagerToUse,
                   KeybindingManager& keyManager,
                   MenuStateManager& menuStateManagerToUse,
                   std::function<bool()> isRecordingCheck = nullptr,
                   VirtualLooper::MidiMapper* midiMapperToUse = nullptr,
                   VirtualLooper::MidiInputManager* midiInputManagerToUse = nullptr);
    ~SettingsWindow() override;

    //==============================================================================
    void paint(juce::Graphics& g) override;
    void resized() override;

    //==============================================================================
    // Component listeners
    void buttonClicked(juce::Button* button) override;
    void comboBoxChanged(juce::ComboBox* comboBoxThatHasChanged) override;
    void sliderValueChanged(juce::Slider* slider) override;
    void sliderDragEnded(juce::Slider* slider) override;

    // Timer callback
    void timerCallback() override;

    // Reset keybindings
    void resetKeybindingsSettings();

    // Apply current UI values to SettingsManager and persist
    void applySettings();

    // Exposed for tests / inspection
    int getNumTabs() const { return tabs != nullptr ? tabs->getNumTabs() : 0; }
    juce::String getTabName(int index) const { return tabs != nullptr ? tabs->getTabNames()[index] : juce::String(); }
    float getHoldDurationSliderValue() const { return buttonHoldDurationSlider != nullptr ? static_cast<float>(buttonHoldDurationSlider->getValue()) : 0.0f; }

private:
    //==============================================================================
    void setupAudioTab();
    void setupAppearanceTab();
    void setupDefaultsTab();
    void setupEffectBindingsTab();

    void updateUIFromSettings();
    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

    void resetAudioSettings();
    void resetAppearanceSettings();
    void resetDefaultSettings();
    void resetEffectBindingsSettings();
    void showResetConfirmation(const juce::String& tabName, std::function<void()> resetFunction);

    void saveCurrentAudioDeviceState();

    //==============================================================================
    // References to app-owned services (single AudioDeviceManager!)
    SettingsManager& settingsManager;
    AudioEngine& audioEngine;
    juce::AudioDeviceManager& deviceManager;
    MenuStateManager* menuStateManager = nullptr;
    std::function<bool()> isRecordingCallback;

    //==============================================================================
    // Buttons
    std::unique_ptr<juce::TextButton> resetAudioButton;
    std::unique_ptr<juce::TextButton> resetAppearanceButton;
    std::unique_ptr<juce::TextButton> resetDefaultsButton;
    std::unique_ptr<juce::TextButton> closeButton;

    //==============================================================================
    // UI Components
    std::unique_ptr<juce::TabbedComponent> tabs;

    // Audio settings (real JUCE selector bound to MainComponent's deviceManager)
    std::unique_ptr<juce::AudioDeviceSelectorComponent> audioDeviceSelector;
    std::unique_ptr<juce::Label> audioRecordingWarningLabel;

    // Appearance settings
    std::unique_ptr<juce::ColourSelector> primaryColorSelector;
    std::unique_ptr<juce::ColourSelector> secondaryColorSelector;
    std::unique_ptr<juce::Label> restartLabel;

    // Default project settings (for new sessions)
    std::unique_ptr<juce::Slider> defaultBPMSlider;
    std::unique_ptr<juce::ToggleButton> defaultMetronomeToggle;
    std::unique_ptr<juce::Slider> buttonHoldDurationSlider;

    // General volume levels
    std::unique_ptr<juce::Slider> inputVolumeSlider;
    std::unique_ptr<juce::Slider> inputRouteVolumeSlider;
    std::unique_ptr<juce::Slider> outputVolumeSlider;

    // Track default settings
    std::unique_ptr<juce::Slider> trackLoopLengthSlider;
    std::unique_ptr<juce::Slider> trackVolumeSlider;
    std::unique_ptr<juce::Slider> trackPanSlider;
    std::unique_ptr<juce::ToggleButton> trackSyncToggle;

    // Keybindings tab (owned solely by this unique_ptr; TabbedComponent does NOT delete it)
    std::unique_ptr<KeybindingsTab> keybindingsTab;

    // MIDI tab (Plan 09, owned solely by this unique_ptr)
    std::unique_ptr<MidiTab> midiTab;

    // Section headers
    class SectionHeaderComponent;
    std::unique_ptr<SectionHeaderComponent> generalHeaderComponent;
    std::unique_ptr<SectionHeaderComponent> trackHeaderComponent;
    std::unique_ptr<SectionHeaderComponent> inputFxHeaderComponent;
    std::unique_ptr<SectionHeaderComponent> trackFxHeaderComponent;

    // Owned helper labels and container components (eliminates raw `new` leaks - M25)
    juce::OwnedArray<juce::Component> ownedComponents;

    // Effect bindings tab components
    struct BindingRow
    {
        juce::String labelText;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::ComboBox> comboBox;
        bool isInput = false;
        int buttonIndex = 0;
        bool isHold = false;
    };

    std::vector<BindingRow> bindingRows;
    std::unique_ptr<juce::TextButton> resetEffectBindingsButton;

    static constexpr int kNumEffectButtons = 4;

    // Content components and viewports
    std::unique_ptr<juce::Viewport> audioTabViewport;
    std::unique_ptr<juce::Component> audioTabContent;

    std::unique_ptr<juce::Viewport> appearanceTabViewport;
    std::unique_ptr<juce::Component> appearanceTabContent;

    std::unique_ptr<juce::Viewport> defaultsTabViewport;
    std::unique_ptr<juce::Component> defaultsTabContent;

    std::unique_ptr<juce::Viewport> effectBindingsTabViewport;
    std::unique_ptr<juce::Component> effectBindingsTabContent;

    int calculateContentHeight(juce::Component* content);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SettingsWindow)
};
