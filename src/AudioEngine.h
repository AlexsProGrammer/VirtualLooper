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
#include <array>
#include <memory>
#include <juce_audio_processors/juce_audio_processors.h>
#include "LoopTrack.h"
#include "EffectsProcessor.h" // Include EffectsProcessor.h before using it
#include "Engine/EngineCommand.h"
#include "Engine/Transport.h"
#include "UI/MenuStateManager.h"
#include "UI/OscillatorComponent.h"


class SettingsManager;

// Simple AudioProcessor implementation for APVTS
class AudioEngine : public juce::AudioProcessor
{
public:
    explicit AudioEngine(SettingsManager* settingsManager = nullptr);
    ~AudioEngine() override;

    // AudioProcessor methods required by JUCE
    void prepareToPlay(double sampleRate, int samplesPerBlockExpected) override;
    void releaseResources() override;
    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;

    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    const juce::String getName() const override { return "VirtualLooper"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override {}
    void setStateInformation(const void*, int) override {}

    // Our custom audio block method - now in addition to the required processBlock
    void getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill);
    
    // Add method that was missing according to error
    double getCurrentSampleRate() const { return currentSampleRate; }
    
    // Add method that was missing according to error
    float getTrackRealAudioLevel(int trackIndex) const;
    
    //==============================================================================
    // Recording & Playback methods
    bool startRecording(int trackIndex);
    void stopRecording(int trackIndex);
    void earlyStopRecordingAndPlay(int trackIndex);
    void startOverdubbingAfterRecording(int trackIndex);
    bool isTrackOverdubbing(int trackIndex) const;
    void startPlayback(int trackIndex);
    void stopPlayback(int trackIndex);
    void clearTrack(int trackIndex);
    
    bool isTrackPlaying(int trackIndex) const;
    bool isTrackRecording(int trackIndex) const;
    bool isLoopFinished(int trackIndex) const;
    
    float getTrackProgress(int trackIndex) const;
    float getRecordingProgress(int trackIndex) const;
    int getTrackLengthInSamples(int trackIndex) const;

    //==============================================================================
    // Track settings methods
    void setTrackVolume(int trackIndex, float volume);
    float getTrackVolume(int trackIndex) const;
    void setTrackMute(int trackIndex, bool mute);
    bool isTrackMute(int trackIndex) const;
    // void setTrackSolo(int trackIndex, bool solo); // TODO: impl solo
    
    void setTrackLoopLength(int trackIndex, int beats);
    int getTrackLoopLength(int trackIndex) const;
    
    void setTrackSyncToTempo(int trackIndex, bool syncEnabled);
    bool getTrackSyncToTempo(int trackIndex) const;
    
    void setTrackPan(int trackIndex, float pan);
    float getTrackPan(int trackIndex) const;
    
    void setTrackInputMonitoring(int trackIndex, bool enabled);
    bool getTrackInputMonitoring(int trackIndex) const;
    
    bool hasContent(int trackIndex) const;

    //==============================================================================
    // Metronome methods
    void setMetronomeActive(bool active);
    void setMetronomeVolume(float volume);
    bool isMetronomeActive() const;
    float getMetronomeVolume() const;
    
    //==============================================================================
    // Global audio settings
    void setBPM(int bpm);
    int getBPM() const;
    
    void setMainVolume(float volume);
    float getMainVolume() const;
    
    void setInputGain(float gain);
    float getInputGain() const;
    
    // Direct input routing control
    void setInputRouteVolume(float volume);
    float getInputRouteVolume() const;
    
    //==============================================================================
    
    // New methods for named effect control
    void enableInputEffect(const juce::String& effectName, bool enable);
    
    // Named effect methods - keep only one declaration of each
    void enableNamedEffect(const juce::String& effectName, bool enable);
    bool isNamedEffectEnabled(const juce::String& effectName) const;
    void setNamedEffectParameter(const juce::String& effectName, int paramIndex, float value);
    float getNamedEffectParameter(const juce::String& effectName, int paramIndex) const;
    
    // Track effect methods - keep only one declaration of each
    void enableTrackEffect(int trackIndex, const juce::String& effectName, bool enable);
    bool isNamedEffectEnabled(const juce::String& effectName, int trackIndex) const;
    void setTrackNamedEffectParameter(int trackIndex, const juce::String& effectName, int paramIndex, float value);
    float getTrackNamedEffectParameter(int trackIndex, const juce::String& effectName, int paramIndex) const;
    
    //==============================================================================
    // Project methods
    juce::Result saveProject(const juce::File& file);
    juce::Result loadProject(const juce::File& file,
                             juce::String* recoveryNotice = nullptr);
    juce::Result exportAudio(const juce::File& file, bool isMP3);
    
    //==============================================================================
    // Project state
    void saveState(juce::XmlElement* xml) const;
    void loadState(const juce::XmlElement* xml);
    
    //==============================================================================
    // Undo functionality
    bool undoLastOverdub(int trackIndex);
    bool canUndoTrack(int trackIndex) const;

    // Direct monitoring control - NEW
    void setDirectMonitoringEnabled(bool enabled);
    bool isDirectMonitoringEnabled() const;

    // Output limiter control (H20)
    void setLimiterEnabled(bool enabled) noexcept;
    bool isLimiterEnabled() const noexcept;
    bool isLimiterActive() const noexcept;

    // After-recording transition mode (C6)
    void setAfterRecordMode(AfterRecordMode mode) noexcept;
    AfterRecordMode getAfterRecordMode() const noexcept;

    // Command queues (H19)
    bool enqueueCommand(const EngineCommand& cmd) noexcept;
    bool enqueueMidiCommand(const EngineCommand& cmd) noexcept;
    uint64_t getDroppedCommandCount() const noexcept;
    void reclaimRetiredBuffers();

    // Published lock-free state (H19)
    const PublishedTrackState& getPublishedTrackState(int trackIndex) const;
    const PublishedEngineState& getPublishedEngineState() const noexcept {
      return publishedEngineState;
    }

    // Shared transport access (H6)
    const Transport& getTransport() const noexcept { return transport; }

    //==============================================================================
    // Track playback direction control
    void setTrackPlaybackDirection(int trackIndex, bool isForward);
    bool isTrackPlayingForward(int trackIndex) const;

    // Manipulate Looptrack playback
    void setTrackPlaybackStretch(int trackIndex, int stretch);
    int getTrackPlaybackStretch(int trackIndex) const;

    //==============================================================================
    // Position manipulation for track effects
    void setTrackPlayPosition(int trackIndex, int newPosition);
    int getTrackPlayPosition(int trackIndex) const;
    
    // Access to track buffers for effects that need it
    void provideTrackBuffersToEffects();

    //==============================================================================
    // Modify this method to avoid direct access to EffectsProcessor method
    void setMenuStateManager(MenuStateManager* menuManager)
    {
        menuStateManager = menuManager;
        
        // Initialize effect parameters from menu state manager
        if (menuStateManager != nullptr) {
            initializeEffectParameters();
        }
    }
    
    // Add a helper method to initialize effect parameters
    void initializeEffectParameters();

    // Oscillator-related methods
    void setOscillatorBuffer(const juce::AudioBuffer<float>& buffer);
    void enableOscillator(bool shouldEnable);
    bool isOscillatorEnabled() const;

private:
    // Parameter layout for APVTS
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // Audio processing helpers
    void generateMetronomeSamples();
    void processMetronome(juce::AudioBuffer<float>& buffer, int startSample,
                          int numSamples);
    void processSubBlock(juce::AudioBuffer<float>& buffer, int startSample,
                         int numSamples);
    void drainCommandQueues() noexcept;
    void applyCommand(const EngineCommand& cmd) noexcept;
    void publishState() noexcept;
    void applyOutputProtection(juce::AudioBuffer<float>& buffer,
                               int startSample, int numSamples) noexcept;

    // Static debug flag
    static bool enableDebugLogging;
    
    //==============================================================================
    // Audio state
    double currentSampleRate = 44100.0;
    int currentBlockSize = 512;
    int bpm = 120;
    float mainVolume = 1.0f;
    juce::int64 samplePosition = 0;
    
    // Metronome state
    bool metronomeActive = false;
    float metronomeVolume = 0.5f;
    juce::AudioBuffer<float> metronomeBuffer;
    juce::AudioBuffer<float> metronomeAccentBuffer;
    int metronomeClickPos = -1;  // -1 = no active click (M15)
    bool metronomeClickIsAccent = false;
    int samplesPerBeat = 0;
    
    // Input state
    float inputGain = 1.0f;
    float currentInputLevel = 0.0f;
    float inputLevelSmoothing = 0.0f;
    
    // Direct monitoring flag (off by default for safety - Part E)
    bool directMonitoringEnabled = false;

    // Output state
    float currentOutputLevel = 0.0f;
    float outputLevelSmoothing = 0.0f;

    // Output protection / limiter (H20)
    std::atomic<bool> limiterEnabled{true};
    float limiterEnvelope = 1.0f;

    // Parameter smoothing (M16)
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedMainVolume;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedInputGain;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedInputRouteVolume;

    // After-recording transition mode (C6)
    std::atomic<AfterRecordMode> afterRecordMode{AfterRecordMode::Overdub};

    // Shared transport clock (H6)
    Transport transport;

    // Lock-free command queues and published state (H19)
    EngineCommandQueue<256> messageCommandQueue;
    EngineCommandQueue<256> midiCommandQueue;
    RetiredBufferQueue<64> retiredBufferQueue;
    std::array<PublishedTrackState, 5> publishedTrackStates;
    PublishedEngineState publishedEngineState;

    // Pre-allocated audio callback work buffers (H18)
    juce::AudioBuffer<float> scratchInputBuffer;
    juce::AudioBuffer<float> scratchMixedTracksBuffer;
    juce::AudioBuffer<float> scratchTrackSegmentBuffer;
    juce::AudioBuffer<float> scratchDirectMonitorBuffer;
    int preparedMaxBlockSize = 512;
    int preparedChannels = 2;
    
    // Input direct routing volume
    float inputRouteVolume = 0.0f;
    
    // APVTS for effects parameters
    juce::AudioProcessorValueTreeState effectsAPVTS;
    
    //==============================================================================
    // Loop tracks & effects
    // Make sure this constant matches NUM_LOOP_TRACKS in MainComponent.h
    static const int NUM_TRACKS = 5;
    std::array<std::unique_ptr<LoopTrack>, NUM_TRACKS> loopTracks;
    
    // New effects architecture
    std::unique_ptr<EffectsProcessor> inputEffects;
    std::array<std::unique_ptr<EffectsProcessor>, NUM_TRACKS> trackEffects;
    
    // Change from unique_ptr to raw pointer (non-owning)
    MenuStateManager* menuStateManager = nullptr;
    
    // Debug method to check track effect consistency
    void validateTrackEffects() const;
    
    // Increase debug visibility for track operations
    void logTrackOperation(int trackIndex, const juce::String& operation) const;

    // Debug method to check track bounds
    bool isTrackIndexValid(int trackIndex) const
    {
        return trackIndex >= 0 && trackIndex < NUM_TRACKS;
    }

    // Oscillator state
    juce::AudioBuffer<float> oscillatorBuffer;
    bool oscillatorEnabled = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioEngine)
};