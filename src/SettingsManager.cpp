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
SettingsManager::SettingsManager(const juce::File& customSettingsDir)
    : settingsDirectoryOverride(customSettingsDir)
{
    migrateLegacySettingsFileIfNeeded();

    juce::PropertiesFile::Options options = getPropertiesFileOptions();
    properties = std::make_unique<juce::PropertiesFile>(getSettingsFile(), options);

    if (properties->getAllProperties().size() == 0)
    {
        createDefaultSettings();
    }
}

SettingsManager::~SettingsManager()
{
    flushSync();
}

void SettingsManager::beginShutdown()
{
    // No background thread to signal; flush happens in flushSync().
}

void SettingsManager::flushSync()
{
    if (properties != nullptr)
        properties->saveIfNeeded();
}

//==============================================================================
juce::PropertiesFile::Options SettingsManager::getPropertiesFileOptions()
{
    juce::PropertiesFile::Options options;
    options.applicationName = "VirtualLooper";
    options.filenameSuffix = ".settings";
    options.folderName = "VirtualLooper";
    options.osxLibrarySubFolder = "Application Support";
    options.storageFormat = juce::PropertiesFile::storeAsXML;
    options.millisecondsBeforeSaving = kMillisecondsBeforeSaving;
    return options;
}

juce::File SettingsManager::getDefaultSettingsDirectory()
{
    auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                   .getChildFile("VirtualLooper");
    if (!dir.exists())
        dir.createDirectory();
    return dir;
}

juce::File SettingsManager::getSettingsDirectory() const
{
    juce::File settingsDir = settingsDirectoryOverride != juce::File()
        ? settingsDirectoryOverride
        : getDefaultSettingsDirectory();

    if (!settingsDir.exists())
        settingsDir.createDirectory();

    return settingsDir;
}

juce::File SettingsManager::getSettingsFile() const
{
    return getSettingsDirectory().getChildFile("VirtualLooper.settings");
}

void SettingsManager::migrateLegacySettingsFileIfNeeded() const
{
    // Do not touch the real user directory when running under a custom override.
    if (settingsDirectoryOverride != juce::File())
        return;

    const auto newFile = getSettingsFile();
    if (newFile.existsAsFile())
        return;

    const auto legacyFile =
        juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
            .getChildFile("JUCELoopStation")
            .getChildFile("JUCELoopStation.settings");

    if (legacyFile.existsAsFile())
    {
        legacyFile.copyFileTo(newFile);
    }
}

void SettingsManager::createDefaultSettings()
{
    // UI settings
    properties->setValue("darkMode", true);
    properties->setValue("primaryColour", juce::Colour(Defaults::primaryColour).toString());
    properties->setValue("secondaryColour", juce::Colour(Defaults::secondaryColour).toString());
    properties->setValue("fontSize", Defaults::fontSize);

    // Default project settings (used only at startup / new sessions)
    properties->setValue("defaultBPM", Defaults::bpm);
    properties->setValue("defaultLoopLengthInBeats", Defaults::loopLengthInBeats);
    properties->setValue("defaultMetronomeEnabled", Defaults::metronomeEnabled);
    properties->setValue("defaultMetronomeVolume", Defaults::metronomeVolume);
    properties->setValue("defaultInputGain", Defaults::inputGain);
    properties->setValue("defaultMainVolume", Defaults::mainVolume);
    properties->setValue("defaultInputRouteVolume", Defaults::inputRouteVolume);

    // Default track settings
    properties->setValue("defaultTrackLoopLengthInBeats", Defaults::loopLengthInBeats);
    properties->setValue("defaultTrackSyncToTempo", Defaults::trackSyncToTempo);
    properties->setValue("defaultTrackVolume", Defaults::trackVolume);
    properties->setValue("defaultTrackPan", Defaults::trackPan);

    // Single hold duration default (M7)
    properties->setValue("buttonHoldDuration", Defaults::buttonHoldDuration);

    saveSettings();
}

//==============================================================================
void SettingsManager::loadSettings()
{
    if (properties != nullptr)
        properties->reload();
}

void SettingsManager::saveSettings()
{
    if (properties != nullptr)
        properties->saveIfNeeded();
}

//==============================================================================
// Audio device state (C10)

std::unique_ptr<juce::XmlElement> SettingsManager::getAudioDeviceStateXml() const
{
    if (properties == nullptr)
        return nullptr;

    // Intentionally ignore legacy "audioDeviceSetup", "inputDeviceName", and
    // "outputDeviceName" entries because older builds could store display
    // labels such as "Default Input" / "Default Output" as device names.
    const juce::String rawXml = properties->getValue(kAudioDeviceStateKey, {});
    if (rawXml.isEmpty())
        return nullptr;

    auto parsed = juce::XmlDocument::parse(rawXml);
    if (parsed == nullptr || !parsed->hasTagName("DEVICESETUP"))
        return nullptr;

    return parsed;
}

void SettingsManager::setAudioDeviceStateXml(const juce::XmlElement* stateXml)
{
    if (properties == nullptr)
        return;

    if (stateXml == nullptr)
    {
        clearAudioDeviceStateXml();
        return;
    }

    properties->setValue(kAudioDeviceStateKey, stateXml->toString());
}

void SettingsManager::clearAudioDeviceStateXml()
{
    if (properties == nullptr)
        return;

    properties->removeValue(kAudioDeviceStateKey);
}

//==============================================================================
// UI settings

bool SettingsManager::isDarkModeEnabled() const
{
    return true;
}

void SettingsManager::setDarkModeEnabled(bool)
{
    properties->setValue("darkMode", true);
}

juce::Colour SettingsManager::getPrimaryColour() const
{
    return juce::Colour::fromString(
        properties->getValue("primaryColour",
                             juce::Colour(Defaults::primaryColour).toString()));
}

void SettingsManager::setPrimaryColour(const juce::Colour& colour)
{
    properties->setValue("primaryColour", colour.toString());
}

juce::Colour SettingsManager::getSecondaryColour() const
{
    return juce::Colour::fromString(
        properties->getValue("secondaryColour",
                             juce::Colour(Defaults::secondaryColour).toString()));
}

void SettingsManager::setSecondaryColour(const juce::Colour& colour)
{
    properties->setValue("secondaryColour", colour.toString());
}

int SettingsManager::getFontSize() const
{
    return properties->getIntValue("fontSize", Defaults::fontSize);
}

void SettingsManager::setFontSize(int size)
{
    properties->setValue("fontSize", juce::jlimit(10, 24, size));
}

//==============================================================================
// Default project settings

int SettingsManager::getDefaultBPM() const
{
    return juce::jlimit(40, 300, properties->getIntValue("defaultBPM", Defaults::bpm));
}

void SettingsManager::setDefaultBPM(int bpm)
{
    properties->setValue("defaultBPM", juce::jlimit(40, 300, bpm));
}

bool SettingsManager::getDefaultMetronomeEnabled() const
{
    return properties->getBoolValue("defaultMetronomeEnabled", Defaults::metronomeEnabled);
}

void SettingsManager::setDefaultMetronomeEnabled(bool enabled)
{
    properties->setValue("defaultMetronomeEnabled", enabled);
}

float SettingsManager::getDefaultMetronomeVolume() const
{
    return juce::jlimit(0.0f, 1.0f,
                        static_cast<float>(properties->getDoubleValue("defaultMetronomeVolume",
                                                                      Defaults::metronomeVolume)));
}

void SettingsManager::setDefaultMetronomeVolume(float volume)
{
    properties->setValue("defaultMetronomeVolume", juce::jlimit(0.0f, 1.0f, volume));
}

float SettingsManager::getDefaultInputGain() const
{
    return juce::jlimit(0.0f, 1.0f,
                        static_cast<float>(properties->getDoubleValue("defaultInputGain",
                                                                      Defaults::inputGain)));
}

void SettingsManager::setDefaultInputGain(float gain)
{
    properties->setValue("defaultInputGain", juce::jlimit(0.0f, 1.0f, gain));
}

float SettingsManager::getDefaultMainVolume() const
{
    return juce::jlimit(0.0f, 1.0f,
                        static_cast<float>(properties->getDoubleValue("defaultMainVolume",
                                                                      Defaults::mainVolume)));
}

void SettingsManager::setDefaultMainVolume(float volume)
{
    properties->setValue("defaultMainVolume", juce::jlimit(0.0f, 1.0f, volume));
}

float SettingsManager::getDefaultInputRouteVolume() const
{
    return juce::jlimit(0.0f, 1.0f,
                        static_cast<float>(properties->getDoubleValue("defaultInputRouteVolume",
                                                                      Defaults::inputRouteVolume)));
}

void SettingsManager::setDefaultInputRouteVolume(float volume)
{
    properties->setValue("defaultInputRouteVolume", juce::jlimit(0.0f, 1.0f, volume));
}

//==============================================================================
// Track default settings

int SettingsManager::getDefaultTrackLoopLengthInBeats() const
{
    return juce::jlimit(1, 32,
                        properties->getIntValue("defaultTrackLoopLengthInBeats",
                                                Defaults::loopLengthInBeats));
}

void SettingsManager::setDefaultTrackLoopLengthInBeats(int beats)
{
    properties->setValue("defaultTrackLoopLengthInBeats", juce::jlimit(1, 32, beats));
}

bool SettingsManager::getDefaultTrackSyncToTempo() const
{
    return properties->getBoolValue("defaultTrackSyncToTempo", Defaults::trackSyncToTempo);
}

void SettingsManager::setDefaultTrackSyncToTempo(bool sync)
{
    properties->setValue("defaultTrackSyncToTempo", sync);
}

float SettingsManager::getDefaultTrackVolume() const
{
    return juce::jlimit(0.0f, 1.0f,
                        static_cast<float>(properties->getDoubleValue("defaultTrackVolume",
                                                                      Defaults::trackVolume)));
}

void SettingsManager::setDefaultTrackVolume(float volume)
{
    properties->setValue("defaultTrackVolume", juce::jlimit(0.0f, 1.0f, volume));
}

float SettingsManager::getDefaultTrackPan() const
{
    return juce::jlimit(-1.0f, 1.0f,
                        static_cast<float>(properties->getDoubleValue("defaultTrackPan",
                                                                      Defaults::trackPan)));
}

void SettingsManager::setDefaultTrackPan(float pan)
{
    properties->setValue("defaultTrackPan", juce::jlimit(-1.0f, 1.0f, pan));
}

//==============================================================================
// Hold duration (M7)

void SettingsManager::setButtonHoldDuration(float newDuration)
{
    const float clamped = juce::jlimit(Defaults::holdDurationMin,
                                       Defaults::holdDurationMax,
                                       newDuration);
    properties->setValue("buttonHoldDuration", clamped);
}

float SettingsManager::getButtonHoldDuration() const
{
    const float value = static_cast<float>(
        properties->getDoubleValue("buttonHoldDuration", Defaults::buttonHoldDuration));
    return juce::jlimit(Defaults::holdDurationMin, Defaults::holdDurationMax, value);
}

//==============================================================================
// Effect bindings stored by effect name (M27)

juce::String SettingsManager::getBindingPropertyName(bool isInput, int buttonIndex, bool isHold) const
{
    const char buttonLetter = static_cast<char>('A' + juce::jlimit(0, 3, buttonIndex));
    const juce::String prefix = isInput ? "inputFx" : "trackFx";
    const juce::String action = isHold ? "_hold" : "_click";
    return prefix + juce::String::charToString(buttonLetter) + action;
}

juce::String SettingsManager::getBindingNamePropertyKey(bool isInput, int buttonIndex, bool isHold) const
{
    return getBindingPropertyName(isInput, buttonIndex, isHold) + "_name";
}

juce::String SettingsManager::getInputFxButtonBindingName(int buttonIndex, bool isHold) const
{
    if (buttonIndex < 0 || buttonIndex >= 4)
        return {};
    return properties->getValue(getBindingNamePropertyKey(true, buttonIndex, isHold), {});
}

void SettingsManager::setInputFxButtonBindingName(int buttonIndex, bool isHold,
                                                  const juce::String& effectName)
{
    if (buttonIndex < 0 || buttonIndex >= 4)
        return;
    properties->setValue(getBindingNamePropertyKey(true, buttonIndex, isHold), effectName);
}

juce::String SettingsManager::getTrackFxButtonBindingName(int buttonIndex, bool isHold) const
{
    if (buttonIndex < 0 || buttonIndex >= 4)
        return {};
    return properties->getValue(getBindingNamePropertyKey(false, buttonIndex, isHold), {});
}

void SettingsManager::setTrackFxButtonBindingName(int buttonIndex, bool isHold,
                                                  const juce::String& effectName)
{
    if (buttonIndex < 0 || buttonIndex >= 4)
        return;
    properties->setValue(getBindingNamePropertyKey(false, buttonIndex, isHold), effectName);
}

void SettingsManager::migrateEffectBindings(const juce::StringArray& inputEffectNames,
                                            const juce::StringArray& trackEffectNames)
{
    if (properties == nullptr)
        return;

    const bool alreadyMigrated = properties->getBoolValue(kBindingsMigratedKey, false);
    if (alreadyMigrated)
        return;

    auto migrateOne = [this](bool isInput, int buttonIndex, bool isHold,
                             const juce::StringArray& names, int defaultIdx) {
        const juce::String nameKey = getBindingNamePropertyKey(isInput, buttonIndex, isHold);
        if (properties->containsKey(nameKey))
            return;

        const juce::String legacyKey = getBindingPropertyName(isInput, buttonIndex, isHold);
        int indexToUse = defaultIdx;
        if (properties->containsKey(legacyKey))
            indexToUse = properties->getIntValue(legacyKey, defaultIdx);

        if (indexToUse >= 0 && indexToUse < names.size())
            properties->setValue(nameKey, names[indexToUse]);
        else
            properties->setValue(nameKey, juce::String());
    };

    for (int i = 0; i < 4; ++i)
    {
        migrateOne(true, i, false, inputEffectNames, Defaults::defaultInputFxClick[i]);
        migrateOne(true, i, true, inputEffectNames, Defaults::defaultInputFxHold[i]);
        migrateOne(false, i, false, trackEffectNames, Defaults::defaultTrackFxClick[i]);
        migrateOne(false, i, true, trackEffectNames, Defaults::defaultTrackFxHold[i]);
    }

    properties->setValue(kBindingsMigratedKey, true);
    saveSettings();
}

int SettingsManager::resolveEffectIndex(const juce::String& effectName,
                                          const juce::StringArray& availableNames)
{
    if (effectName.isEmpty())
        return -1;
    return availableNames.indexOf(effectName);
}

bool SettingsManager::hasProperty(const juce::String& key) const
{
    return properties != nullptr && properties->containsKey(key);
}

juce::String SettingsManager::getRawValue(const juce::String& key,
                                          const juce::String& defaultValue) const
{
    if (properties == nullptr)
        return defaultValue;
    return properties->getValue(key, defaultValue);
}

void SettingsManager::setRawValue(const juce::String& key, const juce::String& value)
{
    if (properties != nullptr)
        properties->setValue(key, value);
}
