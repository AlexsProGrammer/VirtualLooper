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

//==============================================================================
/**
    LoopTrackComponent represents a single track in the loop station interface,
    with controls for recording, playback, and track settings.
*/
class LoopTrackComponent  : public juce::Component,
                           public juce::Button::Listener,
                           public juce::Slider::Listener,
                           public juce::Timer, // Add Timer inheritance for auto-check
                           private juce::MouseListener // Add MouseListener for stop button press detection
{
public:
    //==============================================================================
    LoopTrackComponent(int trackIndex, AudioEngine& audioEngineToUse);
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
    // MouseListener (for stop button long-press)
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;
    void mouseExit(const juce::MouseEvent& event) override;
    
    //==============================================================================
    // Update methods
    void updatePlaybackPosition();
    void updateFromAudioEngine();
    
    //==============================================================================
    // Track settings
    void showTrackSettingsDialog();
    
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

private:
    //==============================================================================
    // Helper methods
    void updateTrackState();
    void drawLoopButton(juce::Graphics& g);
    juce::Colour getStateColour() const;
    void handleLoopButtonClick();
    juce::String getTrackLengthText() const;
    
    //==============================================================================
    // UI Components
    juce::TextButton editButton;
    juce::Slider volumeSlider;
    juce::TextButton stopButton;
    juce::TextButton loopButton;
    juce::Label trackLabel;
    juce::Label lengthLabel;
    
    //==============================================================================
    // Track data
    const int trackIndex;
    AudioEngine& audioEngine;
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
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LoopTrackComponent)
};