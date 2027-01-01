/*
  ==============================================================================

    SettingsManager.h
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Handles application settings, preferences, and audio configuration

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <atomic>

//==============================================================================
/**
    SettingsManager handles loading, saving, and accessing application settings
    including audio device settings, UI preferences, and default project values.

    Disk writes are performed on a dedicated background thread with a debounce
    window, so UI-thread callers never block on file I/O. Call flushSync()
    before application shutdown to guarantee any pending writes are persisted.
*/
class SettingsManager : private juce::Thread
{
public:
    //==============================================================================
    explicit SettingsManager(const juce::File& customSettingsDir = {});
    ~SettingsManager() override;
    
    //==============================================================================
    // File operations
    void loadSettings();

    /** Non-blocking: marks the settings dirty and wakes the background
        flush thread. Safe to call from any thread. */
    void saveSettings();

    /** Non-blocking: signals the background thread to stop and write.
        Call as early as possible on close (e.g. from closeButtonPressed)
        so the thread has time to finish before flushSync() is called from
        the destructor. Safe to call from any thread. */
    void beginShutdown();

    /** Blocking: flushes any pending settings to disk immediately.
        Call once from application shutdown before tearing down services. */
    void flushSync();
    
    //==============================================================================
    // Audio settings
    juce::String getAudioDeviceSetup() const;
    void setAudioDeviceSetup(const juce::AudioDeviceManager::AudioDeviceSetup& setup);
    
    int getDefaultSampleRate() const;
    void setDefaultSampleRate(int sampleRate);
    
    int getDefaultBufferSize() const;
    void setDefaultBufferSize(int bufferSize);
    
    juce::String getInputDeviceName() const;
    void setInputDeviceName(const juce::String& deviceName);
    
    juce::String getOutputDeviceName() const;
    void setOutputDeviceName(const juce::String& deviceName);
    
    //==============================================================================
    // UI settings
    bool isDarkModeEnabled() const;
    void setDarkModeEnabled(bool enabled);
    
    juce::Colour getPrimaryColour() const;
    void setPrimaryColour(const juce::Colour& colour);
    
    juce::Colour getSecondaryColour() const;
    void setSecondaryColour(const juce::Colour& colour);
    
    int getFontSize() const;
    void setFontSize(int size);
    
    //==============================================================================
    // Default project settings
    int getDefaultBPM() const;
    void setDefaultBPM(int bpm);
    
    bool getDefaultMetronomeEnabled() const;
    void setDefaultMetronomeEnabled(bool enabled);
    
    float getDefaultMetronomeVolume() const;
    void setDefaultMetronomeVolume(float volume);
    
    float getDefaultInputGain() const;
    void setDefaultInputGain(float gain);
    
    float getDefaultMainVolume() const;
    void setDefaultMainVolume(float volume);

    float getDefaultInputRouteVolume() const;
    void setDefaultInputRouteVolume(float volume);
    
    //==============================================================================
    // Track default settings
    int getDefaultTrackLoopLengthInBeats() const;
    void setDefaultTrackLoopLengthInBeats(int beats);
    
    bool getDefaultTrackSyncToTempo() const;
    void setDefaultTrackSyncToTempo(bool sync);
    
    float getDefaultTrackVolume() const;
    void setDefaultTrackVolume(float volume);
    
    float getDefaultTrackPan() const;
    void setDefaultTrackPan(float pan);
    
    //==============================================================================
    // Config file access
    juce::File getSettingsFile() const;
    
    //==============================================================================
    // Apply settings to AudioDeviceManager
    void applyAudioSettings(juce::AudioDeviceManager& deviceManager) const;
    
    void setButtonHoldDuration(float newDuration);
    float getButtonHoldDuration() const;

    //==============================================================================
    // Effect Bindings settings
    int getInputFxButtonBinding(int buttonIndex, bool isHold) const;
    void setInputFxButtonBinding(int buttonIndex, bool isHold, int effectIndex);
    
    int getTrackFxButtonBinding(int buttonIndex, bool isHold) const;
    void setTrackFxButtonBinding(int buttonIndex, bool isHold, int effectIndex);
    
    // Helper method to get binding property name
    juce::String getBindingPropertyName(bool isInput, int buttonIndex, bool isHold) const;


private:
    // Create default settings if none exist
    void createDefaultSettings();
    
    // Custom settings directory override (used by tests for isolation)
    juce::File settingsDirectoryOverride;

    // Properties object to store settings
    std::unique_ptr<juce::PropertiesFile> properties;
    
    // Set up property file options
    juce::PropertiesFile::Options getPropertiesFileOptions();

    // -----------------------------------------------------------------
    // Async flush thread (juce::Thread).
    // Debounces disk writes so UI-thread callers never block on I/O.
    // -----------------------------------------------------------------
    void run() override;           // thread entry point
    std::atomic<bool> saveRequested { false };
    static constexpr int debounceMs = 500;

    float buttonHoldDuration = 2.0f; // Defaults to 2 seconds

    // Default input effect button indices
    static const int DEFAULT_INPUT_FX_A_CLICK = 0;
    static const int DEFAULT_INPUT_FX_B_CLICK = 1;
    static const int DEFAULT_INPUT_FX_C_CLICK = 2;
    static const int DEFAULT_INPUT_FX_D_CLICK = 3;
    static const int DEFAULT_INPUT_FX_A_HOLD = 4;
    static const int DEFAULT_INPUT_FX_B_HOLD = 5;
    static const int DEFAULT_INPUT_FX_C_HOLD = 6;
    static const int DEFAULT_INPUT_FX_D_HOLD = 7;
    
    // Default track effect button indices
    static const int DEFAULT_TRACK_FX_A_CLICK = 0;
    static const int DEFAULT_TRACK_FX_B_CLICK = 1;
    static const int DEFAULT_TRACK_FX_C_CLICK = 2;
    static const int DEFAULT_TRACK_FX_D_CLICK = 3;
    static const int DEFAULT_TRACK_FX_A_HOLD = 4;
    static const int DEFAULT_TRACK_FX_B_HOLD = 5;
    static const int DEFAULT_TRACK_FX_C_HOLD = 6;
    static const int DEFAULT_TRACK_FX_D_HOLD = 7;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SettingsManager)
};