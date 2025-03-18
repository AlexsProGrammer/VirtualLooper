/*
  ==============================================================================

    LoopTrackComponent.h
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    UI component for a single loop track, displaying controls and visualizing 
    playback state

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "../AudioEngine.h"
#include "../SettingsManager.h"
#include "AdvancedAudioVisualizerComponent.h" // Make sure this include is present

// Replace EffectsPanel forward declaration with MenuStateManager
class MenuStateManager;

//==============================================================================
/**
    LoopTrackComponent represents a single track in the loop station interface,
    with controls for recording, playback, and track settings.
*/
class LoopTrackComponent  : public juce::Component,
                           public juce::Button::Listener,
                           public juce::Slider::Listener,
                           public juce::Timer // Add Timer inheritance for auto-check
{
public:
    //==============================================================================
    // Constructor called where only trackIndex & audioEngine are known:
    LoopTrackComponent(int trackIndex, AudioEngine& audioEngineToUse);

    // Constructor used when we have a SettingsManager available:
    LoopTrackComponent(int trackIndex, AudioEngine& audioEngineToUse, SettingsManager& settingsManagerToUse);

    ~LoopTrackComponent() override;

    //==============================================================================
    void paint(juce::Graphics& g) override;
    void resized() override;
    
    //==============================================================================
    // Button::Listener
    void buttonClicked(juce::Button* button) override;
    
    //==============================================================================
    // Slider::Listener
    void sliderValueChanged(juce::Slider* slider) override;
    
    //==============================================================================
    // MouseListener (for button long-press)
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;
    void mouseExit(const juce::MouseEvent& event) override;
    
    //==============================================================================
    // Update methods
    void updatePlaybackPosition();
    void updateFromAudioEngine();
    
    // New method declarations for compatibility checking
    void updateEffectsCompatibility();
    static void refreshAllTrackCompatiblity();
    
    //==============================================================================
    // Track settings
    void showTrackSettingsDialog();
    
    //==============================================================================
    // Track selection methods
    void setSelected(bool selected);
    void setCompatible(bool compatible);
    bool isTrackSelected() const;
    void setMenuStateManager(MenuStateManager* manager);
    void toggleSelected();
    
    //==============================================================================
    // Effect state tracking
    bool areEffectsCompatibleWith(const LoopTrackComponent* otherTrack) const;
    
    //==============================================================================
    // Enum for the track state
    enum class TrackState
    {
        Empty,      // No recording
        Recording,  // Currently recording
        Overdubbing,// Recording over existing audio
        Playing,    // Playing back only
        Stopped     // Has content but not playing
    };

    // Add timer callback for auto-transition detection and UI updates
    void timerCallback() override;

    // Static method to get access to all tracks
    static const std::vector<LoopTrackComponent*>& getAllTracks() { return allTracks; }

    // Method to handle effect activation/deactivation
    void onEffectStateChanged();
    
    // Make track index accessible for external components
    int getTrackIndex() const { return trackIndex; }

    // Add method to convert track state to string for logging
    juce::String getStateString(TrackState state) const;

private:
    //==============================================================================
    // Helper methods
    void updateTrackState();
    void drawLoopButton(juce::Graphics& g);
    juce::Colour getStateColour() const;
    void handleLoopButtonClick();
    juce::String getTrackLengthText() const;
    void updateSelectionState();
    void handleEditButtonLongPress(); // New method for long-press
    bool anyTracksSelected() const;  // New helper method
    void updateEffectsState(); // Added missing method declaration
    
    float getHoldTime() const
    {
        juce::String holdTimeString = settingsManager != nullptr ? juce::String(settingsManager->getButtonHoldDuration()) : juce::String(2.0f);
        DBG("Hold time: " << holdTimeString);
        return (settingsManager != nullptr) ? settingsManager->getButtonHoldDuration() : 2.0f;
    }
    
    //==============================================================================
    // UI Components
    juce::TextButton editButton;
    juce::Slider volumeSlider;
    std::unique_ptr<AdvancedAudioVisualizerComponent> audioVisualizer; // Add audio visualizer component
    juce::TextButton undoButton; // New Undo button
    juce::TextButton stopButton;
    juce::TextButton loopButton;
    juce::Label trackLabel;
    juce::Label lengthLabel;
    juce::Label trackNumberLabel; // Large track number label
    
    //==============================================================================
    // Track data
    const int trackIndex;
    AudioEngine& audioEngine;
    SettingsManager* settingsManager = nullptr; 
    TrackState currentState;
    float currentProgress;
    int loopLengthInBeats;
    bool syncToMasterTempo;
    
    //==============================================================================
    // Time measurement
    juce::int64 lastUpdateTime;
    
    //==============================================================================
    // Stop button long-press detection
    juce::int64 stopButtonMouseDownTime;
    bool isStopButtonBeingHeld;
    
    //==============================================================================
    // Edit button long-press detection
    juce::int64 editButtonMouseDownTime;
    bool isEditButtonBeingHeld;
    bool isSelected;
    bool isCompatible;

    //==============================================================================
    // Menu state manager reference (weak reference - not owned by this component)
    MenuStateManager* menuManager;
    
    //==============================================================================
    // Static track selection management
    static std::vector<LoopTrackComponent*> allTracks;
    static void updateMultiSelection(LoopTrackComponent* primaryTrack, bool selected);
    
    //==============================================================================
    // Button state tracking
    juce::uint32 lastLoopButtonClickTime = 0; // Track button clicks
    bool isManualStateChange = false; // Protect manual state changes
    int stateChangeProtectionCount = 0; // Counter to gradually remove protection
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LoopTrackComponent)
};