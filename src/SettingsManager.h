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

//==============================================================================
/**
    SettingsManager handles loading, saving, and accessing application settings
    including audio device settings, UI preferences, and default project values.
*/
class SettingsManager
{
public:
    //==============================================================================
    SettingsManager();
    ~SettingsManager();
    
    //==============================================================================
    // File operations
    void loadSettings();
    void saveSettings();
    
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

private:
    // Create default settings if none exist
    void createDefaultSettings();
    
    // Properties object to store settings
    std::unique_ptr<juce::PropertiesFile> properties;
    
    // Set up property file options
    juce::PropertiesFile::Options getPropertiesFileOptions();
    
    float buttonHoldDuration = 2.0f; // Defaults to 2 seconds

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SettingsManager)
};