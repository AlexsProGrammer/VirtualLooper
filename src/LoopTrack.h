/*
  ==============================================================================

    LoopTrack.h
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Handles recording, playback, and overdubbing for a single loop track

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

//==============================================================================
/**
    LoopTrack handles the audio processing for a single track in the loop station,
    including recording, playback, and overdubbing functionality.
*/
class LoopTrack
{
public:
    //==============================================================================
    LoopTrack();
    ~LoopTrack();
    
    //==============================================================================
    // Audio setup
    void prepareToPlay(int samplesPerBlockExpected, double sampleRate);
    void releaseResources();
    
    //==============================================================================
    // Recording and playback
    bool startRecording(int bpm, double sampleRate);
    void stopRecording();
    void startPlayback();
    void stopPlayback();
    void clear();
    
    //==============================================================================
    // Audio processing
    void processRecording(const juce::AudioBuffer<float>& inputBuffer);
    void processPlayback(juce::AudioBuffer<float>& outputBuffer);
    void mixToBuffer(juce::AudioBuffer<float>& targetBuffer, int startSample, int numSamples);
    
    //==============================================================================
    // State queries
    bool isRecording() const;
    bool isPlaying() const;
    float getPlaybackProgress() const;
    int getLengthInSamples() const;
    
    //==============================================================================
    // Settings
    void setVolume(float newVolume);
    float getVolume() const;
    void updateBPM(int newBpm, double sampleRate);
    
    //==============================================================================
    // Serialization
    void saveToXml(juce::XmlElement* xml) const;
    void loadFromXml(const juce::XmlElement* xml);
    
    //==============================================================================
    // NEW: Functions for loop recording status and early termination
    bool isLoopFinished() const;
    void fillRemainingWithSilence();
    
    // NEW: Get recording progress for visualization
    float getRecordingProgress() const;

    // NEW: Enhanced playback/recording control
    void stopRecordingButMaintainPosition();
    void startPlaybackFromCurrentPosition();
    void completeLoopCycle();
    void startOverdubbing();

private:
    //==============================================================================
    // Helper methods
    void calculateLoopLengthInSamples(int bpm, double sampleRate);
    void resizeLoopBufferIfNeeded(int requiredLength);
    
    //==============================================================================
    // Audio data
    juce::AudioBuffer<float> loopBuffer;
    
    //==============================================================================
    // Track state
    bool recording;
    bool playing;
    int recordPosition;
    int playPosition;
    int loopLengthInSamples;
    int initialLoopLengthInBeats;
    float volume;
    
    //==============================================================================
    // Settings
    double currentSampleRate;
    int blockSize;
    bool firstRecording;
    bool synchronizedToTempo;
    // NEW: Flag to indicate that the loop has been fully recorded
    bool loopFinished = false;
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LoopTrack)
};