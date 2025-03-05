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
    // Initialize settings storage
    auto options = getPropertiesFileOptions();
    properties.reset(new juce::PropertiesFile(options));
    
    // Load existing settings or create defaults
    if (!properties->getAllProperties().size())
        createDefaultSettings();
}

SettingsManager::~SettingsManager()
{
    // Save settings when the manager is destroyed
    saveSettings();
}

//==============================================================================
juce::PropertiesFile::Options SettingsManager::getPropertiesFileOptions()
{
    juce::PropertiesFile::Options options;
    
    // Set up the location of the properties file
    options.applicationName = "JUCELoopStation";
    options.filenameSuffix = ".settings";
    options.osxLibrarySubFolder = "Application Support";
    options.folderName = "JUCELoopStation";
    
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
    properties->setValue("primaryColour", juce::Colour(0xFF0099FF).toString());
    properties->setValue("secondaryColour", juce::Colour(0xFFFF5500).toString());
    properties->setValue("fontSize", 14);
    
    // Default project settings
    properties->setValue("defaultBPM", 120);
    properties->setValue("defaultLoopLengthInBeats", 16);
    properties->setValue("defaultMetronomeEnabled", true);
    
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
    return properties->getBoolValue("darkMode", true);
}

void SettingsManager::setDarkModeEnabled(bool enabled)
{
    properties->setValue("darkMode", enabled);
}

juce::Colour SettingsManager::getPrimaryColour() const
{
    return juce::Colour::fromString(properties->getValue("primaryColour", juce::Colour(0xFF0099FF).toString()));
}

void SettingsManager::setPrimaryColour(const juce::Colour& colour)
{
    properties->setValue("primaryColour", colour.toString());
}

juce::Colour SettingsManager::getSecondaryColour() const
{
    return juce::Colour::fromString(properties->getValue("secondaryColour", juce::Colour(0xFFFF5500).toString()));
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

int SettingsManager::getDefaultLoopLengthInBeats() const
{
    return properties->getIntValue("defaultLoopLengthInBeats", 16);
}

void SettingsManager::setDefaultLoopLengthInBeats(int beats)
{
    properties->setValue("defaultLoopLengthInBeats", beats);
}

bool SettingsManager::getDefaultMetronomeEnabled() const
{
    return properties->getBoolValue("defaultMetronomeEnabled", true);
}

void SettingsManager::setDefaultMetronomeEnabled(bool enabled)
{
    properties->setValue("defaultMetronomeEnabled", enabled);
}

//==============================================================================
juce::File SettingsManager::getSettingsFile() const
{
    return properties->getFile();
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