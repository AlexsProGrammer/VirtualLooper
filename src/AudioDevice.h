/*
  ==============================================================================

    AudioDevice.h
    Created: 13 Mar 2025
    Author:  JUCE Loop Station

    Helper utilities for audio device management and diagnostics

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

class AudioDeviceHelper
{
public:
    AudioDeviceHelper();
    ~AudioDeviceHelper();
    
    // Log information about all available audio devices to help with debugging
    static void logAllAudioDevices(juce::AudioDeviceManager& deviceManager);
    
    // Try to configure a default input device if none is selected
    static bool configureDefaultDevice(juce::AudioDeviceManager& deviceManager);
    
    // Ensure input channels are enabled
    static bool enableInputChannels(juce::AudioDeviceManager& deviceManager);

    // Try to recover from audio device errors by adjusting settings
    static bool tryRecoverFromAudioDeviceError(juce::AudioDeviceManager& deviceManager);
    
private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioDeviceHelper)
};
