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
class AudioEngine : public juce::Slider::Listener
{
public:
    //==============================================================================
    AudioEngine();
    ~AudioEngine();
    
    //==============================================================================
    void prepareToPlay(int samplesPerBlockExpected, double sampleRate);
    void getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill);
    void releaseResources();
    
    //==============================================================================
    // Loop control methods
    bool startRecording(int trackIndex);
    void stopRecording(int trackIndex); // updated to support early termination
    void startPlayback(int trackIndex);
    void stopPlayback(int trackIndex);
    void clearTrack(int trackIndex);
    bool isTrackPlaying(int trackIndex) const;
    bool isTrackRecording(int trackIndex) const;
    float getTrackProgress(int trackIndex) const;
    int getTrackLengthInSamples(int trackIndex) const;
    void setTrackVolume(int trackIndex, float volume);
    float getTrackVolume(int trackIndex) const; // Added getter for track volume
    
    // Track settings methods
    void setTrackLoopLength(int trackIndex, int beats);
    int getTrackLoopLength(int trackIndex) const;
    void setTrackSyncToTempo(int trackIndex, bool syncEnabled);
    bool getTrackSyncToTempo(int trackIndex) const;
    
    // Track pan control
    void setTrackPan(int trackIndex, float pan);
    float getTrackPan(int trackIndex) const;
    
    // Track input monitoring
    void setTrackInputMonitoring(int trackIndex, bool enabled);
    bool getTrackInputMonitoring(int trackIndex) const;
    
    // Check if the loop recording has completed
    bool isLoopFinished(int trackIndex) const;
    
    // Get recording progress (separate from playback progress)
    float getRecordingProgress(int trackIndex) const;
    
    // Methods for better recording flow control
    void earlyStopRecordingAndPlay(int trackIndex);
    void startOverdubbingAfterRecording(int trackIndex);
    
    // Get current sample rate for time calculations
    double getCurrentSampleRate() const { return currentSampleRate; }
    
    //==============================================================================
    // Metronome methods
    void setMetronomeActive(bool active);
    void setMetronomeVolume(float volume);
    bool isMetronomeActive() const;
    float getMetronomeVolume() const;
    
    //==============================================================================
    // Global settings
    void setBPM(int bpm);
    int getBPM() const;
    void setMainVolume(float volume);
    float getMainVolume() const;
    
    // Input gain controls
    void setInputGain(float gain);
    float getInputGain() const;
    
    //==============================================================================
    // Effect methods
    void enableInputEffect(EffectType effect, bool enable);
    void enableTrackEffect(EffectType effect, bool enable);
    void setEffectParameter(EffectType effect, bool isInputEffect, int paramIndex, float value);
    
    // Effect query methods
    bool isInputEffectEnabled(EffectType effect) const;
    bool isTrackEffectEnabled(EffectType effect) const;
    float getInputEffectParameter(EffectType effect, int paramIndex) const;
    float getTrackEffectParameter(EffectType effect, int paramIndex) const;
    
    //==============================================================================
    // File operations
    void saveProject(const juce::File& file);
    void loadProject(const juce::File& file);
    void exportAudio(const juce::File& file, bool isMP3);
    
    //==============================================================================
    // Implementation of Slider::Listener
    void sliderValueChanged(juce::Slider* slider) override;
    
private:
    // Audio setup
    double currentSampleRate;
    int currentBlockSize;
    
    // Global parameters
    int bpm;
    float mainVolume;
    juce::int64 samplePosition;
    
    // Metronome
    bool metronomeActive;
    float metronomeVolume;
    int samplesPerBeat;
    juce::AudioSampleBuffer metronomeBuffer;
    
    // Loop tracks
    static const int NUM_TRACKS = 5;
    std::array<std::unique_ptr<LoopTrack>, NUM_TRACKS> loopTracks;
    
    // Effects processors
    EffectsProcessor inputEffects;
    EffectsProcessor trackEffects;
    
    // Input level
    float inputGain;
    
    // Helper methods
    void generateMetronomeSamples();
    void processMetronome(juce::AudioBuffer<float>& buffer, int numSamples);
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioEngine)
};