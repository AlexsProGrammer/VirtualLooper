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
#include "../SettingsManager.h"
#include "KeybindingsTab.h"
#include "../AudioEngine.h"

//==============================================================================
/**
    SettingsWindow provides a tabbed interface for configuring all application
    settings, including audio devices, UI appearance, and default project values.
*/
class SettingsWindow  : public juce::Component,
                        public juce::ChangeListener,
                        public juce::Button::Listener,
                        public juce::ComboBox::Listener,
                        public juce::Slider::Listener,
                        public juce::Timer  // Add Timer inheritance
{
public:
    //==============================================================================
    SettingsWindow(SettingsManager& settingsManagerToUse, AudioEngine& audioEngineToUse, KeybindingManager& keyManager);
    ~SettingsWindow() override;

    //==============================================================================
    void paint(juce::Graphics& g) override;
    void resized() override;
    
    //==============================================================================
    // Component listeners
    void buttonClicked(juce::Button* button) override;
    void comboBoxChanged(juce::ComboBox* comboBoxThatHasChanged) override;
    void sliderValueChanged(juce::Slider* slider) override;
    
    //==============================================================================
    // Show the settings window as a dialog
    static void showSettingsDialog(SettingsManager& settingsManager, AudioEngine& audioEngine, KeybindingManager& keyManager);
    
    // Add timer callback
    void timerCallback() override;

    // reset keybindings
    void resetKeybindingsSettings();
    
private:
    //==============================================================================
    // Helper methods
    void setupAudioTab();
    void setupAppearanceTab();
    void setupDefaultsTab();
    
    void refreshAudioDevices();
    void applySettings();
    void updateUIFromSettings();
    void changeListenerCallback(juce::ChangeBroadcaster* source);
    
    // Add these new methods
    void resetAudioSettings();
    void resetAppearanceSettings();
    void resetDefaultSettings();
    void showResetConfirmation(const juce::String& tabName, std::function<void()> resetFunction);
    
    //==============================================================================
    // Member variables
    SettingsManager& settingsManager;
    AudioEngine& audioEngine;
    
    // Add these new buttons
    std::unique_ptr<juce::TextButton> resetAudioButton;
    std::unique_ptr<juce::TextButton> resetAppearanceButton;
    std::unique_ptr<juce::TextButton> resetDefaultsButton;
    std::unique_ptr<juce::TextButton> closeButton;
    
    //==============================================================================
    // UI Components
    std::unique_ptr<juce::TabbedComponent> tabs;
    
    // Audio settings components
    std::unique_ptr<juce::ComboBox> inputDeviceComboBox;
    std::unique_ptr<juce::ComboBox> outputDeviceComboBox;
    std::unique_ptr<juce::ComboBox> sampleRateComboBox;
    std::unique_ptr<juce::ComboBox> bufferSizeComboBox;
    std::unique_ptr<juce::TextButton> audioSettingsButton;
    std::unique_ptr<juce::Label> audioDeviceInfoLabel;
    
    // Appearance settings components
    std::unique_ptr<juce::ColourSelector> primaryColorSelector;
    std::unique_ptr<juce::ColourSelector> secondaryColorSelector;
    std::unique_ptr<juce::Slider> fontSizeSlider;
    std::unique_ptr<juce::Label> restartLabel;
    
    // Default project settings components
    std::unique_ptr<juce::Slider> defaultBPMSlider;
    std::unique_ptr<juce::Slider> defaultLoopLengthSlider;
    std::unique_ptr<juce::ToggleButton> defaultMetronomeToggle;
    std::unique_ptr<juce::Slider> buttonHoldDurationSlider;
    
    // Add section label member variables
    std::unique_ptr<juce::Label> generalSectionLabel;
    std::unique_ptr<juce::Label> trackSectionLabel;
    
    // General volume levels
    std::unique_ptr<juce::Slider> inputVolumeSlider;
    std::unique_ptr<juce::Slider> inputRouteVolumeSlider;
    std::unique_ptr<juce::Slider> outputVolumeSlider;

    // Track default settings components
    std::unique_ptr<juce::Slider> trackLoopLengthSlider;
    std::unique_ptr<juce::Slider> trackVolumeSlider;
    std::unique_ptr<juce::Slider> trackPanSlider;
    std::unique_ptr<juce::ToggleButton> trackSyncToggle;

    // Keybindings tab
    std::unique_ptr<KeybindingsTab> keybindingsTab;
    
    //==============================================================================
    // Audio device manager
    juce::AudioDeviceManager deviceManager;
    
    // Section header component class definition
    class SectionHeaderComponent;
    
    // Header component pointers
    std::unique_ptr<SectionHeaderComponent> generalHeaderComponent;
    std::unique_ptr<SectionHeaderComponent> trackHeaderComponent;
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SettingsWindow)
};