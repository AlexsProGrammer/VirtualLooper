/*
  ==============================================================================

    MainComponent.h
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Main component containing the entire application UI and audio processing

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "AudioEngine.h"
#include "SettingsManager.h"
#include "UI/LoopTrackComponent.h"
#include "UI/EffectsPanel.h"
#include "UI/SettingsWindow.h"

//==============================================================================
class MainComponent : public juce::AudioAppComponent,
                     public juce::Timer,
                     public juce::MenuBarModel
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
    std::unique_ptr<EffectsPanel> inputEffectsPanel;
    std::unique_ptr<EffectsPanel> trackEffectsPanel;
    
    // Middle section
    juce::Label bpmLabel;
    juce::Slider bpmSlider;
    juce::ToggleButton metronomeButton;
    juce::Slider mainVolumeSlider;
    
    // Bottom section - loop tracks
    static const int NUM_LOOP_TRACKS = 5;
    std::array<std::unique_ptr<LoopTrackComponent>, NUM_LOOP_TRACKS> loopTracks;
    
    // Audio engine and settings
    AudioEngine audioEngine;
    SettingsManager settingsManager;
    std::unique_ptr<SettingsWindow> settingsWindow;
    
    // Application state variables
    int currentBPM;
    bool metronomeActive;
    float metronomeVolume;
    int metronomeCounter;
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};