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

#include <memory>

//==============================================================================
/**
    SettingsManager handles loading, saving, and accessing application settings
    including audio device state, UI preferences, default project values, and
    effect button bindings.

    Disk writes are debounced via juce::PropertiesFile::Options::
    millisecondsBeforeSaving so UI-thread callers avoid stalling on repeated
    writes without maintaining a dedicated background thread. Call flushSync()
    before application shutdown to guarantee any pending writes are persisted.
*/
class SettingsManager
{
public:
    //==============================================================================
    // Single source of truth for all application defaults (M7, M26).
    struct Defaults
    {
        static constexpr int bpm = 120;
        static constexpr int loopLengthInBeats = 4;
        static constexpr bool metronomeEnabled = false;
        static constexpr float metronomeVolume = 0.7f;
        static constexpr float inputGain = 0.75f;
        static constexpr float mainVolume = 0.75f;
        static constexpr float inputRouteVolume = 0.75f;

        static constexpr bool trackSyncToTempo = true;
        static constexpr float trackVolume = 0.8f;
        static constexpr float trackPan = 0.0f;

        static constexpr float buttonHoldDuration = 0.5f;
        static constexpr float holdDurationMin = 0.3f;
        static constexpr float holdDurationMax = 2.0f;

        static constexpr int fontSize = 14;
        static constexpr juce::uint32 primaryColour = 0xFF0099FF;
        static constexpr juce::uint32 secondaryColour = 0xFFFF5500;

        static constexpr int defaultInputFxClick[4] = { 0, 1, 2, 3 };
        static constexpr int defaultInputFxHold[4] = { 4, 5, 6, 7 };
        static constexpr int defaultTrackFxClick[4] = { 0, 1, 2, 3 };
        static constexpr int defaultTrackFxHold[4] = { 4, 5, 6, 7 };
    };

    //==============================================================================
    explicit SettingsManager(const juce::File& customSettingsDir = {});
    ~SettingsManager();

    //==============================================================================
    // File operations
    void loadSettings();

    /** Saves any pending changes according to PropertiesFile debounce timer. */
    void saveSettings();

    /** Safe shutdown hook (no background thread to stop). */
    void beginShutdown();

    /** Immediately flushes any pending settings to disk. */
    void flushSync();

    /** Returns the canonical shared settings folder for VirtualLooper. */
    static juce::File getDefaultSettingsDirectory();

    /** Returns the settings folder used by this instance (override or default). */
    juce::File getSettingsDirectory() const;

    /** Returns the settings file path used by this instance. */
    juce::File getSettingsFile() const;

    //==============================================================================
    // Audio device state (C10) - stored directly from AudioDeviceManager::createStateXml()
    std::unique_ptr<juce::XmlElement> getAudioDeviceStateXml() const;
    void setAudioDeviceStateXml(const juce::XmlElement* stateXml);
    void clearAudioDeviceStateXml();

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
    // Default project settings (used only at app startup and for new sessions)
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
    // Hold duration (M7) - clamped to [Defaults::holdDurationMin, Defaults::holdDurationMax]
    void setButtonHoldDuration(float newDuration);
    float getButtonHoldDuration() const;

    //==============================================================================
    // Effect Bindings settings stored by effect name (M27)
    juce::String getInputFxButtonBindingName(int buttonIndex, bool isHold) const;
    void setInputFxButtonBindingName(int buttonIndex, bool isHold,
                                     const juce::String& effectName);

    juce::String getTrackFxButtonBindingName(int buttonIndex, bool isHold) const;
    void setTrackFxButtonBindingName(int buttonIndex, bool isHold,
                                     const juce::String& effectName);

    /** One-time migration from legacy integer index bindings to effect names.
        Also populates default names when a binding has never been set. */
    void migrateEffectBindings(const juce::StringArray& inputEffectNames,
                               const juce::StringArray& trackEffectNames);

    /** Resolves a binding name to an index inside availableNames, or -1 if missing/empty. */
    static int resolveEffectIndex(const juce::String& effectName,
                                  const juce::StringArray& availableNames);

    // Helper method to get binding property name
    juce::String getBindingPropertyName(bool isInput, int buttonIndex, bool isHold) const;
    juce::String getBindingNamePropertyKey(bool isInput, int buttonIndex, bool isHold) const;

    /** Exposed for tests to verify legacy key ignoring / migration. */
    bool hasProperty(const juce::String& key) const;
    juce::String getRawValue(const juce::String& key, const juce::String& defaultValue = {}) const;
    void setRawValue(const juce::String& key, const juce::String& value);

private:
    void createDefaultSettings();
    void migrateLegacySettingsFileIfNeeded() const;
    static juce::PropertiesFile::Options getPropertiesFileOptions();

    juce::File settingsDirectoryOverride;
    std::unique_ptr<juce::PropertiesFile> properties;

    static constexpr const char* kAudioDeviceStateKey = "audioDeviceStateXml";
    static constexpr const char* kBindingsMigratedKey = "effectBindingsMigratedToNames";
    static constexpr int kMillisecondsBeforeSaving = 500;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SettingsManager)
};
