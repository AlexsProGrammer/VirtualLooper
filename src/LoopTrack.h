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
#include "EffectsProcessor.h"

//==============================================================================
/**
    A single audio loop track that can record, play, and process audio with effects
*/
class LoopTrack
{
public:
    //==============================================================================
    LoopTrack();
    ~LoopTrack();
    
    //==============================================================================
    void prepareToPlay(int samplesPerBlockExpected, double sampleRate);
    void releaseResources();
    
    //==============================================================================
    // Recording methods
    bool startRecording(int bpm, double sampleRate);
    void stopRecording();
    void fillRemainingWithSilence();
    void stopRecordingButMaintainPosition();
    void completeLoopCycle();
    void startOverdubbing();
    void stopOverdubbing();
    
    //==============================================================================
    // Playback methods
    void startPlayback();
    void startPlaybackFromCurrentPosition();
    void stopPlayback();
    void processBlock(const juce::AudioBuffer<float>& inputBuffer,
                     juce::AudioBuffer<float>& outputBuffer,
                     int numSamples);
    void processRecording(const juce::AudioBuffer<float>& inputBuffer, int numSamples);
    void processPlayback(juce::AudioBuffer<float>& outputBuffer, int numSamples);
    void mixToBuffer(juce::AudioBuffer<float>& destBuffer, int startSample, int numSamples);
    float getPlaybackProgress() const;
    float getRecordingProgress() const;
    void clear();
    
    //==============================================================================
    // Undo functionality
    bool undoLastOverdub();
    bool canUndo() const;
    
    //==============================================================================
    // Track settings
    void setVolume(float newVolume);
    float getVolume() const;
    void setPan(float newPan);
    float getPan() const;
    void setInputMonitoring(bool shouldMonitor);
    bool isInputMonitoringEnabled() const;
    void setLoopLengthInBeats(int numBeats);
    int getLoopLengthInBeats() const;
    void setSynchronizedToTempo(bool shouldSync);
    bool isSynchronizedToTempo() const;
    void updateBPM(int newBpm, double sampleRate);
    
    //==============================================================================
    // State queries
    bool isRecording() const;
    bool isPlaying() const;
    bool isOverdubbing() const;
    bool isLoopFinished() const;
    int getLengthInSamples() const;
    bool hasContent() const;
    
    //==============================================================================
    // Effect methods
    void enableEffect(EffectType effect, bool enable);
    bool isEffectEnabled(EffectType effect) const;
    void setEffectParameter(EffectType effect, int paramIndex, float value);
    float getEffectParameter(EffectType effect, int paramIndex) const;
    
    //==============================================================================
    // Saving/loading
    void saveToXml(juce::XmlElement* xml) const;
    void loadFromXml(const juce::XmlElement* xml);
    
    //==============================================================================
    // Add debug method to check buffer levels
    void printBufferLevels()
    {
        if (loopBuffer.getNumSamples() > 0)
        {
            float peakLevel = 0.0f;
            for (int ch = 0; ch < loopBuffer.getNumChannels(); ++ch)
            {
                peakLevel = std::max(peakLevel, loopBuffer.getMagnitude(ch, 0, loopBuffer.getNumSamples()));
            }
            
            juce::Logger::writeToLog("Loop buffer peak level: " + juce::String(peakLevel) +
                               ", Samples: " + juce::String(loopBuffer.getNumSamples()) +
                               ", Has content: " + juce::String(hasRecordedContent ? "yes" : "no"));
        }
        else
        {
            juce::Logger::writeToLog("Loop buffer is empty (0 samples)");
        }
    }
    
    // Add a new method to get the actual playback level
    float getCurrentPlaybackLevel() const 
    { 
        // Return the last measured playback level
        return currentPlaybackLevel;
    }
    
private:
    //==============================================================================
    juce::AudioBuffer<float> loopBuffer;
    bool recording { false };
    bool playing { false };
    bool overdubbing { false };
    int recordPosition { 0 };
    int playPosition { 0 };
    int loopLengthInSamples { 0 };
    float volume { 0.8f };
    float pan { 0.0f };
    bool inputMonitoring { false };
    int initialLoopLengthInBeats { 16 };
    bool synchronizedToTempo { true };
    double currentSampleRate { 44100.0 };
    int blockSize { 512 };
    bool firstRecording { true };
    bool loopFinished { false };
    bool hasRecordedContent { false };
    
    // Add a member to track the current audio level
    float currentPlaybackLevel { 0.0f };
    
    // Add storage for the last overdub to enable undo functionality
    juce::AudioBuffer<float> lastOverdubBuffer;
    bool hasLastOverdub { false };
    
    //==============================================================================
    // Effects processor for this track
    EffectsProcessor effectsProcessor;
    
    //==============================================================================
    void calculateLoopLengthInSamples(int bpm, double sampleRate);
    void resizeLoopBufferIfNeeded(int requiredLength);
    void applyPanToBuffer(float* leftChannel, float* rightChannel, int numSamples);
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LoopTrack)
};