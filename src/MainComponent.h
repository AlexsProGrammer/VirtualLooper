/*
  ==============================================================================

    MainComponent.h
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Main application component that contains all UI elements

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "AudioEngine.h"
#include "SettingsManager.h"
#include "UI/EffectsPanel.h"
#include "UI/LoopTrackComponent.h"
#include "UI/SettingsWindow.h"
#include "UI/AdvancedAudioVisualizerComponent.h" // Add include for our new component

// Forward declaration of the AudioDeviceHelper class
class AudioDeviceHelper;

//==============================================================================
// Custom LookAndFeel class to support theme changes
class LoopStationLookAndFeel : public juce::LookAndFeel_V4
{
public:
    LoopStationLookAndFeel(const SettingsManager& settingsManagerToUse) 
        : settingsManager(settingsManagerToUse)
    {
        updateTheme();
    }
    
    void updateTheme()
    {
        // Choose light or dark color scheme
        setColourScheme(settingsManager.isDarkModeEnabled() ? getDarkColourScheme() : getLightColourScheme());
        
        // Apply custom colors from settings
        auto primaryColor = settingsManager.getPrimaryColour();
        auto secondaryColor = settingsManager.getSecondaryColour();
        
        // Set custom colors for various components
        setColour(juce::Slider::thumbColourId, primaryColor);
        setColour(juce::Slider::rotarySliderFillColourId, primaryColor);
        setColour(juce::TextButton::buttonColourId, primaryColor);
        setColour(juce::ToggleButton::tickColourId, primaryColor);
        setColour(juce::ToggleButton::tickDisabledColourId, primaryColor.withAlpha(0.5f));
        
        // Set accent colors
        setColour(juce::TextEditor::focusedOutlineColourId, secondaryColor);
        setColour(juce::ComboBox::outlineColourId, secondaryColor);
    }
    
private:
    const SettingsManager& settingsManager;
};

//==============================================================================
class MainComponent : public juce::AudioAppComponent,
                     public juce::Timer,
                     public juce::MenuBarModel,
                     public juce::Slider::Listener // Add Slider::Listener inheritance
{
public:
    //==============================================================================
    MainComponent();
    ~MainComponent() override;

    //==============================================================================
    void prepareToPlay (int samplesPerBlockExpected, double sampleRate) override;
    void getNextAudioBlock (const juce::AudioSourceChannelInfo& bufferToFill) override;
    void releaseResources() override;

    //==============================================================================
    void paint (juce::Graphics& g) override;
    void resized() override;
    
    //==============================================================================
    // MenuBarModel implementation
    juce::StringArray getMenuBarNames() override;
    juce::PopupMenu getMenuForIndex (int menuIndex, const juce::String& menuName) override;
    void menuItemSelected (int menuItemID, int topLevelMenuIndex) override;
    
    //==============================================================================
    // Timer callback
    void timerCallback() override;
    
    // Apply settings after settings window closes
    void applySettings();

    // Add the slider callback implementation
    void sliderValueChanged(juce::Slider* slider) override;

private:
    // Method to create the menu bar
    void createMenuBar();
    
    // Method to handle menu actions
    void handleMenuAction(int menuItemID);
    
    // Methods for file operations
    void saveProject();
    void loadProject();
    void exportAudio(bool isMP3);
    
    // Method to show settings window
    void showSettingsWindow();

    // UI Components
    juce::MenuBarComponent menuBar;
    
    // Top section
    juce::Slider inputLevelKnob;
    std::unique_ptr<AdvancedAudioVisualizerComponent> inputLevelVisualizer; // New visualizer
    std::unique_ptr<EffectsPanel> inputEffectsPanel;
    std::unique_ptr<EffectsPanel> trackEffectsPanel;
    
    // Middle section
    juce::Label bpmLabel;
    juce::Slider bpmSlider;
    juce::ToggleButton metronomeButton;
    juce::Slider mainVolumeSlider;
    std::unique_ptr<AdvancedAudioVisualizerComponent> outputLevelVisualizer; // New visualizer
    
    // Bottom section - loop tracks
    static const int NUM_LOOP_TRACKS = 5;
    std::array<std::unique_ptr<LoopTrackComponent>, NUM_LOOP_TRACKS> loopTracks;
    
    // Audio engine and settings
    AudioEngine audioEngine;
    SettingsManager settingsManager;
    
    // Custom look and feel for the application
    LoopStationLookAndFeel lookAndFeel;
    
    // Application state variables
    int currentBPM;
    bool metronomeActive;
    float metronomeVolume;
    int metronomeCounter;
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};