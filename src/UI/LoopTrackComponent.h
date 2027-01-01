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
#include "../KeybindingManager.h"
#include "../utils/ShortHoldKeyDetector.h"
#include "../AudioEngine.h"
#include "../SettingsManager.h"
#include "MenuStateManager.h"
#include "AdvancedAudioVisualizerComponent.h"

// Forward declaration of MainComponent
class MainComponent;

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
                        //    public juce::ApplicationCommandTarget,
                        //    public juce::KeyListener, 
                           private juce::Timer
{
public:
    //==============================================================================
    // Constructor used when we have a SettingsManager available:
    LoopTrackComponent(int trackIndex, AudioEngine& audioEngineToUse, SettingsManager& settingsMgr, MenuStateManager& menuMgr);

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
    void triggerRecordPlay() { handleLoopButtonClick(); }
    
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

    // New methods for blinking edit button
    void setBlinkingFX(bool shouldBlink);
    bool isBlinkingFXActive() const { return isBlinkingFX; }
    
    // New method to indicate custom parameters
    void setHasCustomParams(bool hasCustom);
    bool getHasCustomParams() const { return hasCustomParams; }
    
    // Method to display a reset flash effect
    void flashReset();
    
    // Track settings blinking/selection
    void setBlinkingEdit(bool shouldBlink);
    void setEditButtonSelected(bool selected);
    bool isEditButtonSelected() const { return editButtonSelected; }
    bool isBlinkingEditActive() const { return blinkingEdit; }
    juce::TextButton& getEditButton() { return editButton; }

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
    bool isEffectActiveOnTrack(const juce::String& effectName) const;
    void toggleEffectOnTrack();
    void setEffectState(const juce::String& effectName, bool enabled);
    void updateEffectButtonState();
    
    // Make track index accessible for external components
    int getTrackIndex() const { return trackIndex; }

    // Add method to convert track state to string for logging
    juce::String getStateString(TrackState state) const;

    // For tracking whether the effect is enabled on this track
    void setEffectActive(bool active);
    bool isEffectEnabled() const { return isEffectActive; }
    
    void setHasCustomSettings(bool hasCustom);
    void setVolumeSliderValue(float value, bool sendNotification = false);
    void setBeatsLength(int beats);

    //==============================================================================
    // Add methods to handle key commands
    void handleEditAction(bool isKeyDown);
    void handleFXAction(bool isKeyDown);
    void handleLoopAction(bool isKeyDown);
    void handleStopAction(bool isKeyDown);
    void handleUndoAction(bool isKeyDown);
    void clearHeldKeys();

    void showVisualFeedbackForButton(juce::Button* button, bool pressed);

    // Add overrides for key handling
    bool keyPressed(const juce::KeyPress& key) override;
    // bool keyPressed(const juce::KeyPress& key, juce::Component* originatingComponent) override;    // <-- changed code
    // bool keyReleased(const juce::KeyPress& key, juce::Component* originatingComponent) override;   // <-- changed code
    
    // Method to update key activity status
    // void updateKeyActivity(bool isKeyDown)
    // {
    //     if (isKeyDown)
    //     {
    //         // Check if our specific keys are down and update their activity
    //         if (juce::KeyPress::isKeyCurrentlyDown('q' + trackIndex))
    //             shortHoldDetector.updateKeyActivity(juce::KeyPress('q' + trackIndex));
                
    //         if (juce::KeyPress::isKeyCurrentlyDown('y' + trackIndex))
    //             shortHoldDetector.updateKeyActivity(juce::KeyPress('y' + trackIndex));
    //     }
    // }

private:
    //==============================================================================
    // Helper methods
    void updateTrackState();
    void drawLoopButton(juce::Graphics& g);
    juce::Colour getStateColour() const;
    void handleLoopButtonClick();
    juce::String getTrackLengthText() const;
    void handleFXButtonLongPress();
    void handleEditButtonLongPress();
    bool anyTracksSelected() const;
    // Track effects handling methods
    bool canResetEffectParams() const;
    void resetCurrentEffectParamsToMaster();
    void updateUndoButtonAppearance();
    
    float getHoldTime() const
    {
        return (settingsManager != nullptr)
                   ? settingsManager->getButtonHoldDuration()
                   : SettingsManager::Defaults::buttonHoldDuration;
    }
    
    //==============================================================================
    // UI Components
    juce::TextButton editButton;
    juce::TextButton fxButton;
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
    bool isEditButtonBeingHeld = false;

    //==============================================================================
    // FX button long-press detection
    juce::int64 fxButtonMouseDownTime;
    bool isFXButtonBeingHeld = false;
    
    bool isSelected;
    bool isCompatible;

    juce::int64 loopButtonMouseDownTime = 0;
    bool isLoopButtonBeingHeld = false;

    //==============================================================================
    // For undo button hold functionality to reset effect params
    juce::int64 undoButtonMouseDownTime;
    bool isUndoButtonBeingHeld = false;

    //==============================================================================
    // Menu state manager reference (weak reference - not owned by this component)
    MenuStateManager* menuManager;
    
    //==============================================================================
    // Static track selection management
    static std::vector<LoopTrackComponent*> allTracks;
    static void updateMultiSelection(LoopTrackComponent* primaryTrack, bool selected);
    
    bool isBlinkingFX = false;
    bool hasCustomParams = false;
    int blinkCounter = 0;
    bool flashResetEffect = false;
    int flashResetCounter = 0;
    bool isEffectActive = false;  // Whether the current effect is active on this track

    // edit button blick
    bool blinkingEdit = false;
    bool editButtonSelected = false;
    bool hasCustomSettings = false; // Track has custom settings
    
    bool flashEditEffect = false;
    int flashEditCounter = 0;
    void resetTrackSettingsToMaster();

    //==============================================================================
    // Button state tracking
    juce::uint32 lastLoopButtonClickTime = 0; // Track button clicks
    bool isManualStateChange = false; // Protect manual state changes
    int stateChangeProtectionCount = 0; // Counter to gradually remove protection
    bool isProcessingTimer_ = false;  // Per-instance re-entrancy guard (was: static)
    MenuStateManager::MenuMode lastMenuMode_ = MenuStateManager::MenuMode::None; // Gate updateEffectsCompatibility()

    //==============================================================================
    // Keybinding
    ShortHoldKeyDetector shortHoldDetector;

    //==============================================================================
    
    void resizedMobile();
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LoopTrackComponent)
};