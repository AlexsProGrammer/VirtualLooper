/*
  ==============================================================================

    AudioEngine.h
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Handles all audio processing for the application

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "LoopTrack.h"
#include "EffectsProcessor.h"

//==============================================================================
class AudioEngine : public juce::AudioSource
{
public:
    //==============================================================================
    static const int NUM_TRACKS = 8;
    static bool enableDebugLogging; // Add a static flag for enabling logging
    
    //==============================================================================
    AudioEngine();
    ~AudioEngine() override;
    
    //==============================================================================
    // AudioSource interface
    void prepareToPlay(int samplesPerBlockExpected, double sampleRate) override;
    void getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill) override;
    void releaseResources() override;
    
    //==============================================================================
    // Track control methods
    bool startRecording(int trackIndex);
    void stopRecording(int trackIndex);
    void startPlayback(int trackIndex);
    void stopPlayback(int trackIndex);
    void clearTrack(int trackIndex);
    bool isTrackPlaying(int trackIndex) const;
    bool isTrackRecording(int trackIndex) const;
    bool isTrackOverdubbing(int trackIndex) const; // Added method
    float getTrackProgress(int trackIndex) const;
    float getRecordingProgress(int trackIndex) const;
    int getTrackLengthInSamples(int trackIndex) const;
    void setTrackVolume(int trackIndex, float volume);
    float getTrackVolume(int trackIndex) const;
    void setTrackPan(int trackIndex, float pan);
    float getTrackPan(int trackIndex) const;
    void setTrackInputMonitoring(int trackIndex, bool enabled);
    bool getTrackInputMonitoring(int trackIndex) const;
    bool hasContent(int trackIndex) const;
    bool isLoopFinished(int trackIndex) const;
    
    //==============================================================================
    // Track settings
    void setTrackLoopLength(int trackIndex, int beats);
    int getTrackLoopLength(int trackIndex) const;
    void setTrackSyncToTempo(int trackIndex, bool syncEnabled);
    bool getTrackSyncToTempo(int trackIndex) const;
    
    //==============================================================================
    // Effect methods
    void enableInputEffect(EffectType effect, bool enable);
    void enableTrackEffect(int trackIndex, EffectType effect, bool enable);
    bool isInputEffectEnabled(EffectType effect) const;
    bool isTrackEffectEnabled(int trackIndex, EffectType effect) const;
    void setEffectParameter(EffectType effect, bool isInput, int paramIndex, float value);
    void setTrackEffectParameter(int trackIndex, EffectType effect, int paramIndex, float value);
    float getInputEffectParameter(EffectType effect, int paramIndex) const;
    float getTrackEffectParameter(int trackIndex, EffectType effect, int paramIndex) const;
    
    //==============================================================================
    // Global settings
    void setMetronomeActive(bool active);
    void setMetronomeVolume(float volume);
    bool isMetronomeActive() const;
    float getMetronomeVolume() const;
    void setBPM(int newBpm);
    int getBPM() const;
    void setMainVolume(float volume);
    float getMainVolume() const;
    void setInputGain(float gain);
    float getInputGain() const;
    double getCurrentSampleRate() const { return currentSampleRate; }
    
    //==============================================================================
    // Save/Load functionality
    void saveState(juce::XmlElement* xml) const;
    void loadState(const juce::XmlElement* xml);
    
    //==============================================================================
    // Add these method declarations to the public section
    void saveProject(const juce::File& file);
    void loadProject(const juce::File& file);
    void exportAudio(const juce::File& file, bool isMP3);
    void earlyStopRecordingAndPlay(int trackIndex);
    void startOverdubbingAfterRecording(int trackIndex);

    //==============================================================================
    // Add a debug method to check audio levels
    void checkAudioLevels(int trackIndex)
    {
        if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
        {
            loopTracks[trackIndex]->printBufferLevels();
        }
    }

    // Add a method to get real audio level from a track
    float getTrackRealAudioLevel(int trackIndex) const
    {
        if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
            return loopTracks[trackIndex]->getCurrentPlaybackLevel();
        return 0.0f;
    }

    // Add methods to get actual input and output levels
    float getInputLevel() const { return currentInputLevel; }
    float getOutputLevel() const { return currentOutputLevel; }

    //==============================================================================
    // Add undo functionality
    bool undoLastOverdub(int trackIndex);
    bool canUndoTrack(int trackIndex) const;

private:
    //==============================================================================
    // Audio setup
    double currentSampleRate;
    int currentBlockSize;
    float mainVolume;
    float inputGain;
    juce::int64 samplePosition;
    
    //==============================================================================
    // Track management
    std::array<std::unique_ptr<LoopTrack>, NUM_TRACKS> loopTracks;
    
    //==============================================================================
    // Input effects processor
    EffectsProcessor inputEffects;
    
    //==============================================================================
    // Metronome
    bool metronomeActive;
    float metronomeVolume;
    int samplesPerBeat;
    int bpm;
    void generateMetronomeSamples();
    void processMetronome(juce::AudioBuffer<float>& buffer, int numSamples);
    juce::AudioBuffer<float> metronomeSamples;
    juce::AudioBuffer<float> metronomeBuffer;
    std::array<std::unique_ptr<EffectsProcessor>, NUM_TRACKS> trackEffects;
    
    //==============================================================================
    // Audio processing helpers
    void processInputEffects(juce::AudioBuffer<float>& buffer);
    void updateTracks();
    
    // Add members to track input and output levels
    float currentInputLevel { 0.0f };
    float inputLevelSmoothing { 0.0f };
    float currentOutputLevel { 0.0f };
    float outputLevelSmoothing { 0.0f };
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioEngine)
};