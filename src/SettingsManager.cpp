/*
  ==============================================================================

    SettingsManager.cpp
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Implementation of the settings manager

  ==============================================================================
*/

#include "SettingsManager.h"

//==============================================================================
SettingsManager::SettingsManager()
{
    // Set up properties file options
    juce::PropertiesFile::Options options = getPropertiesFileOptions();
    
    // Create properties file
    properties.reset(new juce::PropertiesFile(getSettingsFile(), options));
    
    // Create default settings if the file doesn't exist or is empty
    if (properties->getAllProperties().size() == 0)
    {
        createDefaultSettings();
    }
}

SettingsManager::~SettingsManager()
{
    saveSettings();
}

//==============================================================================
juce::PropertiesFile::Options SettingsManager::getPropertiesFileOptions()
{
    juce::PropertiesFile::Options options;
    options.applicationName = "JUCE Loop Station";
    options.filenameSuffix = ".settings";
    options.folderName = "JUCELoopStation";
    options.osxLibrarySubFolder = "Application Support";
    options.storageFormat = juce::PropertiesFile::storeAsXML;
    
    return options;
}

void SettingsManager::createDefaultSettings()
{
    // Audio settings
    properties->setValue("sampleRate", 44100);
    properties->setValue("bufferSize", 512);
    properties->setValue("inputDeviceName", juce::String());
    properties->setValue("outputDeviceName", juce::String());
    
    // UI settings
    properties->setValue("darkMode", true);
    properties->setValue("primaryColour", juce::Colour(0x000c1f).toString()); // 0, 12, 31
    properties->setValue("secondaryColour", juce::Colour(0x111111).toString()); // 17, 17, 17
    properties->setValue("fontSize", 14);
    
    // Default project settings
    properties->setValue("defaultBPM", 120);
    properties->setValue("defaultLoopLengthInBeats", 16);
    properties->setValue("defaultMetronomeEnabled", false);
    properties->setValue("defaultMetronomeVolume", 0.6f);
    properties->setValue("defaultInputGain", 0.8f);
    properties->setValue("defaultMainVolume", 0.8f);
    properties->setValue("defaultInputRouteVolume", 0.8f);
    
    // Default track settings
    properties->setValue("defaultTrackLoopLengthInBeats", 16);
    properties->setValue("defaultTrackSyncToTempo", true);
    properties->setValue("defaultTrackVolume", 0.8f);
    properties->setValue("defaultTrackPan", 0.0f);
    
    properties->setValue("buttonHoldDuration", 0.5f);
    
    saveSettings();
}

//==============================================================================
void SettingsManager::loadSettings()
{
    properties->reload();
}

void SettingsManager::saveSettings()
{
    properties->save();
}

//==============================================================================
// Audio settings

juce::String SettingsManager::getAudioDeviceSetup() const
{
    return properties->getValue("audioDeviceSetup", "");
}

void SettingsManager::setAudioDeviceSetup(const juce::AudioDeviceManager::AudioDeviceSetup& setup)
{
    // Serialize the AudioDeviceSetup to XML and store it as a string
    juce::XmlElement xml("DEVICESETUP");
    
    xml.setAttribute("audioDeviceName", setup.outputDeviceName);
    xml.setAttribute("audioInputDeviceName", setup.inputDeviceName);
    xml.setAttribute("audioDeviceRate", setup.sampleRate);
    xml.setAttribute("audioDeviceBufferSize", setup.bufferSize);
    xml.setAttribute("audioDeviceInputChannels", setup.inputChannels.toString(2));
    xml.setAttribute("audioDeviceOutputChannels", setup.outputChannels.toString(2));
    
    properties->setValue("audioDeviceSetup", xml.toString());
    saveSettings();
}

int SettingsManager::getDefaultSampleRate() const
{
    return properties->getIntValue("sampleRate", 44100);
}

void SettingsManager::setDefaultSampleRate(int sampleRate)
{
    properties->setValue("sampleRate", sampleRate);
}

int SettingsManager::getDefaultBufferSize() const
{
    return properties->getIntValue("bufferSize", 512);
}

void SettingsManager::setDefaultBufferSize(int bufferSize)
{
    properties->setValue("bufferSize", bufferSize);
}

juce::String SettingsManager::getInputDeviceName() const
{
    return properties->getValue("inputDeviceName", "");
}

void SettingsManager::setInputDeviceName(const juce::String& deviceName)
{
    properties->setValue("inputDeviceName", deviceName);
}

juce::String SettingsManager::getOutputDeviceName() const
{
    return properties->getValue("outputDeviceName", "");
}

void SettingsManager::setOutputDeviceName(const juce::String& deviceName)
{
    properties->setValue("outputDeviceName", deviceName);
}

//==============================================================================
// UI settings

bool SettingsManager::isDarkModeEnabled() const
{
    // Always return true to force dark mode
    return true;
}

void SettingsManager::setDarkModeEnabled(bool enabled)
{
    // Always set to true to force dark mode regardless of parameter
    properties->setValue("darkMode", true);
}

juce::Colour SettingsManager::getPrimaryColour() const
{
    return juce::Colour::fromString(properties->getValue("primaryColour", juce::Colour(0x000c1f).toString()));
}

void SettingsManager::setPrimaryColour(const juce::Colour& colour)
{
    properties->setValue("primaryColour", colour.toString());
}

juce::Colour SettingsManager::getSecondaryColour() const
{
    return juce::Colour::fromString(properties->getValue("secondaryColour", juce::Colour(0x111111).toString()));
}

void SettingsManager::setSecondaryColour(const juce::Colour& colour)
{
    properties->setValue("secondaryColour", colour.toString());
}

int SettingsManager::getFontSize() const
{
    return properties->getIntValue("fontSize", 14);
}

void SettingsManager::setFontSize(int size)
{
    properties->setValue("fontSize", size);
}

//==============================================================================
// Default project settings

int SettingsManager::getDefaultBPM() const
{
    return properties->getIntValue("defaultBPM", 120);
}

void SettingsManager::setDefaultBPM(int bpm)
{
    properties->setValue("defaultBPM", bpm);
}

bool SettingsManager::getDefaultMetronomeEnabled() const
{
    return properties->getBoolValue("defaultMetronomeEnabled", false);
}

void SettingsManager::setDefaultMetronomeEnabled(bool enabled)
{
    properties->setValue("defaultMetronomeEnabled", enabled);
}

float SettingsManager::getDefaultMetronomeVolume() const
{
    return (float)properties->getDoubleValue("defaultMetronomeVolume", 0.7);
}

void SettingsManager::setDefaultMetronomeVolume(float volume)
{
    properties->setValue("defaultMetronomeVolume", volume);
}

float SettingsManager::getDefaultInputGain() const
{
    return (float)properties->getDoubleValue("defaultInputGain", 0.75);
}

void SettingsManager::setDefaultInputGain(float gain)
{
    properties->setValue("defaultInputGain", gain);
}

float SettingsManager::getDefaultMainVolume() const
{
    return (float)properties->getDoubleValue("defaultMainVolume", 0.75);
}

void SettingsManager::setDefaultMainVolume(float volume)
{
    properties->setValue("defaultMainVolume", volume);
}

// Add these implementations after the getDefaultInputGain/setDefaultInputGain methods:
float SettingsManager::getDefaultInputRouteVolume() const
{
    DBG("TTest: SM Default Input Route Volume: " + juce::String(properties->getDoubleValue("defaultInputRouteVolume", 0.75)));
    return (float)properties->getDoubleValue("defaultInputRouteVolume", 0.75);
}

void SettingsManager::setDefaultInputRouteVolume(float volume)
{
    properties->setValue("defaultInputRouteVolume", volume);
    DBG("TTest: SM Set Default Input Route Volume: " + juce::String(volume));
}

//==============================================================================
// Track default settings

int SettingsManager::getDefaultTrackLoopLengthInBeats() const
{
    return properties->getIntValue("defaultTrackLoopLengthInBeats", 16);
}

void SettingsManager::setDefaultTrackLoopLengthInBeats(int beats)
{
    properties->setValue("defaultTrackLoopLengthInBeats", beats);
}

bool SettingsManager::getDefaultTrackSyncToTempo() const
{
    return properties->getBoolValue("defaultTrackSyncToTempo", true);
}

void SettingsManager::setDefaultTrackSyncToTempo(bool sync)
{
    properties->setValue("defaultTrackSyncToTempo", sync);
}

float SettingsManager::getDefaultTrackVolume() const
{
    return (float)properties->getDoubleValue("defaultTrackVolume", 0.8);
}

void SettingsManager::setDefaultTrackVolume(float volume)
{
    properties->setValue("defaultTrackVolume", volume);
}

float SettingsManager::getDefaultTrackPan() const
{
    return (float)properties->getDoubleValue("defaultTrackPan", 0.0);
}

void SettingsManager::setDefaultTrackPan(float pan)
{
    properties->setValue("defaultTrackPan", pan);
}

//==============================================================================
juce::File SettingsManager::getSettingsFile() const
{
    juce::File appDataDir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
    juce::File settingsDir = appDataDir.getChildFile("JUCELoopStation");
    
    if (!settingsDir.exists())
    {
        settingsDir.createDirectory();
    }
    
    return settingsDir.getChildFile("JUCELoopStation.settings");
}

//==============================================================================
void SettingsManager::applyAudioSettings(juce::AudioDeviceManager& deviceManager) const
{
    // Try to apply the saved audio device setup if available
    juce::String savedDeviceSetup = getAudioDeviceSetup();
    if (savedDeviceSetup.isNotEmpty())
    {
        auto xml = juce::XmlDocument::parse(savedDeviceSetup);
        if (xml != nullptr)
        {
            juce::AudioDeviceManager::AudioDeviceSetup setup;
            setup.outputDeviceName = xml->getStringAttribute("audioDeviceName");
            setup.inputDeviceName = xml->getStringAttribute("audioInputDeviceName");
            setup.sampleRate = xml->getDoubleAttribute("audioDeviceRate", 44100);
            setup.bufferSize = xml->getIntAttribute("audioDeviceBufferSize", 512);
            setup.inputChannels.parseString(xml->getStringAttribute("audioDeviceInputChannels", ""), 2);
            setup.outputChannels.parseString(xml->getStringAttribute("audioDeviceOutputChannels", ""), 2);
            
            // Try to apply the setup
            juce::String error = deviceManager.setAudioDeviceSetup(setup, true);
            
            if (error.isNotEmpty())
            {
                // If there was an error, initialize with standard settings
                deviceManager.initialise(2, 2, nullptr, true);
            }
        }
    }
    else
    {
        // No saved setup, initialize with standard settings
        deviceManager.initialise(2, 2, nullptr, true);
    }
}

void SettingsManager::setButtonHoldDuration(float newDuration)
{
    properties->setValue("buttonHoldDuration", newDuration);
}

float SettingsManager::getButtonHoldDuration() const
{
    return (float)properties->getDoubleValue("buttonHoldDuration", 2.0);
}