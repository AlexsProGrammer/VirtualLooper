/*
  ==============================================================================

    AudioSessionManager.h
    Created: 30 Mar 2025
    Author:  JUCE Loop Station

    Handles platform-specific audio session setup and permissions

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include <functional>

class AudioSessionManager
{
public:
    static bool setupPlatformSpecificAudio();
    
    // Request audio permissions and provide a callback when complete
    static void requestAudioPermissions(std::function<void(bool)> callback);
    
private:
    #if JUCE_ANDROID
    static bool setupAndroidAudio();
    #endif
    
    #if JUCE_IOS
    static bool setupIOSAudio();
    #endif
};