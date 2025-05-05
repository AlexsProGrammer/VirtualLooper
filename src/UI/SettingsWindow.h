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
#include "MenuStateManager.h"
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
    SettingsWindow(SettingsManager& settingsManagerToUse, AudioEngine& audioEngineToUse, 
                    KeybindingManager& keyManager, MenuStateManager& menuStateManagerToUse);    ~SettingsWindow() override;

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
    static void showSettingsDialog(SettingsManager& settingsManager, AudioEngine& audioEngine, 
                    KeybindingManager& keyManager, MenuStateManager& menuStateManager);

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
    void setupEffectBindingsTab();
    
    void refreshAudioDevices();
    void applySettings();
    void updateUIFromSettings();
    void changeListenerCallback(juce::ChangeBroadcaster* source);
    
    // Add these new methods
    void resetAudioSettings();
    void resetAppearanceSettings();
    void resetDefaultSettings();
    void resetEffectBindingsSettings();
    void showResetConfirmation(const juce::String& tabName, std::function<void()> resetFunction);
    
    //==============================================================================
    // Member variables
    SettingsManager& settingsManager;
    AudioEngine& audioEngine;
    MenuStateManager* menuStateManager;
    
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
        
    //==============================================================================
      
    // Add effect bindings tab components
    struct BindingRow
    {
        juce::String labelText;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::ComboBox> comboBox;
        bool isInput;
        int buttonIndex;
        bool isHold;
    };
    
    std::vector<BindingRow> bindingRows;
    std::unique_ptr<juce::TextButton> resetEffectBindingsButton;

    // Replace the label headers with SectionHeaderComponent
    std::unique_ptr<SectionHeaderComponent> inputFxHeaderComponent;
    std::unique_ptr<SectionHeaderComponent> trackFxHeaderComponent;
    
    // Default effect bindings arrays
    static constexpr int kNumEffectButtons = 4;
    static constexpr int kClickIndex = 0;
    static constexpr int kHoldIndex = 1;

    // Arrays to store default effect indices [button][action]
    // where action is 0 for click, 1 for hold
    int defaultInputFxBindings[kNumEffectButtons][2] = {
        {0, 4},  // Button A: click = effect 0, hold = effect 4
        {1, 5},  // Button B: click = effect 1, hold = effect 5
        {2, 6},  // Button C: click = effect 2, hold = effect 6
        {3, 7}   // Button D: click = effect 3, hold = effect 7
    };

    int defaultTrackFxBindings[kNumEffectButtons][2] = {
        {0, 4},  // Button A: click = effect 0, hold = effect 4
        {1, 5},  // Button B: click = effect 1, hold = effect 5
        {2, 6},  // Button C: click = effect 2, hold = effect 6
        {3, 7}   // Button D: click = effect 3, hold = effect 7
    };
    
    //===================================================================

    // Add these new member variables for content components and viewports
    std::unique_ptr<juce::Viewport> audioTabViewport;
    std::unique_ptr<juce::Component> audioTabContent;
    
    std::unique_ptr<juce::Viewport> appearanceTabViewport;
    std::unique_ptr<juce::Component> appearanceTabContent;
    
    std::unique_ptr<juce::Viewport> defaultsTabViewport;
    std::unique_ptr<juce::Component> defaultsTabContent;
    
    std::unique_ptr<juce::Viewport> effectBindingsTabViewport;
    std::unique_ptr<juce::Component> effectBindingsTabContent;
    
    // Helper method to calculate content height
    int calculateContentHeight(juce::Component* content);
    
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SettingsWindow)
};