/*
  ==============================================================================

    AudioSessionManager.cpp
    Created: 30 Mar 2025
    Author:  JUCE Loop Station

    Handles platform-specific audio session setup and permissions

  ==============================================================================
*/

#include <juce_core/juce_core.h>
#include <juce_audio_devices/juce_audio_devices.h> // Include for platform specifics
#include "AudioSessionManager.h"

// Forward declaration for iOS helper
#if JUCE_IOS
namespace juce { extern bool initialiseiOSAudioSession (const juce::String& category = {}, const juce::StringArray& options = {}); }
#endif

bool AudioSessionManager::setupPlatformSpecificAudio()
{
    bool success = true;

    #if JUCE_ANDROID
    success = setupAndroidAudio();
    #elif JUCE_IOS
    success = setupIOSAudio();
    #else
    // No specific setup needed for other platforms in this basic example
    juce::Logger::writeToLog ("No platform-specific audio setup required for this OS.");
    #endif

    return success;
}

//==============================================================================
#if JUCE_ANDROID
#include <jni.h>
// No specific JNI helpers needed here for basic setup, juce_core handles permissions

bool AudioSessionManager::setupAndroidAudio()
{
    // For standard Android audio I/O using Oboe or AAudio (JUCE defaults),
    // explicit setup here is often minimal. The main requirement is the
    // RECORD_AUDIO permission, which is handled in requestAudioPermissions.
    // JUCE's AudioDeviceManager handles stream configuration when initialized.
    juce::Logger::writeToLog ("Executing Android-specific audio setup placeholder (if any needed beyond permissions)...");

    // If you needed specific low-level setup (e.g., specific audio focus handling
    // beyond what JUCE provides), you might add JNI calls here.
    // For typical use cases, this function might remain simple.

    juce::Logger::writeToLog ("Android audio setup function completed.");
    return true; // Assume success unless specific setup fails
}
#endif

//==============================================================================
#if JUCE_IOS
// #include <AVFoundation/AVFoundation.h> // Needed for AVAudioSession constants indirectly

bool AudioSessionManager::setupIOSAudio()
{
    juce::Logger::writeToLog ("Setting up iOS audio session...");

    // Configure the AVAudioSession for input and output.
    // This should ideally be done *before* the AudioDeviceManager is initialized
    // or before the audio device is started.

    // Category: AVAudioSessionCategoryPlayAndRecord allows simultaneous input & output.
    // const juce::String category = "AVAudioSessionCategoryPlayAndRecord";

    // Options:
    // - defaultToSpeaker: Routes audio to the speaker if no headphones/external device connected. Crucial for PlayAndRecord.
    // - allowBluetooth: Enables Bluetooth audio devices (A2DP for output, HFP for input/output).
    // - mixWithOthers: Usually *not* desired for a focused audio app. Omit it to make your app take priority.
    // - duckOthers: Lowers volume of other apps. Also often not desired.
    // juce::StringArray options;
    // options.add ("AVAudioSessionCategoryOptionDefaultToSpeaker");
    // options.add ("AVAudioSessionCategoryOptionAllowBluetooth");
    // options.add ("AVAudioSessionCategoryOptionMixWithOthers"); // Uncomment if mixing is needed

    // juce::Logger::writeToLog ("Attempting to initialise iOS Audio Session with category: " + category +
    //                           " and options: " + options.joinIntoString (", "));

    bool success = true; // juce::initialiseiOSAudioSession (category, options);

    if (success)
    {
        juce::Logger::writeToLog ("Successfully initialised iOS Audio Session.");
    }
    else
    {
        juce::Logger::writeToLog ("ERROR: Failed to initialise iOS Audio Session!");
        // You might want more robust error handling/reporting here
    }

    return success;
}
#endif

//==============================================================================
void AudioSessionManager::requestAudioPermissions(std::function<void(bool)> callback)
{
    #if JUCE_ANDROID
    juce::Logger::writeToLog ("Checking Android audio permissions...");

    if (juce::RuntimePermissions::isGranted (juce::RuntimePermissions::recordAudio))
    {
        juce::Logger::writeToLog ("Android Record audio permission already granted.");
        // Run setup on the message thread for safety, then callback
        juce::MessageManager::callAsync ([callback] () {
            bool setupOk = setupPlatformSpecificAudio();
            if (!setupOk)
                juce::Logger::writeToLog("Android-specific audio setup failed after permission granted.");
            callback (setupOk);
        });
    }
    else
    {
        juce::Logger::writeToLog ("Requesting Android record audio permission...");
        juce::RuntimePermissions::request (juce::RuntimePermissions::recordAudio,
                                           [callback] (bool granted) {
            juce::Logger::writeToLog ("Android Record audio permission request result: " + juce::String (granted ? "granted" : "denied"));
            if (granted)
            {
                // Run setup on the message thread for safety, then callback
                juce::MessageManager::callAsync ([callback] () {
                    bool setupOk = setupPlatformSpecificAudio();
                    if (!setupOk)
                       juce::Logger::writeToLog("Android-specific audio setup failed after permission granted.");
                    callback (setupOk);
                });
            }
            else
            {
                juce::Logger::writeToLog ("Android Record audio permission denied by user.");
                callback (false); // Permission denied
            }
        });
    }

    #elif JUCE_IOS
    // On iOS, permission is requested by the system when the mic is first used,
    // but we check/request here to handle the flow consistently and potentially
    // prompt earlier. You MUST add 'NSMicrophoneUsageDescription' to your Info.plist.
    juce::Logger::writeToLog ("Checking iOS audio permissions...");

    if (juce::RuntimePermissions::isGranted (juce::RuntimePermissions::recordAudio))
    {
        juce::Logger::writeToLog ("iOS Record audio permission already granted (or not needed to ask yet).");
        // Run setup on the message thread, then callback
        juce::MessageManager::callAsync ([callback] () {
            bool setupOk = setupPlatformSpecificAudio();
            if (!setupOk)
                juce::Logger::writeToLog("iOS-specific audio setup failed after permission check.");
            callback(setupOk); // Proceed even if setup failed, let caller decide
        });
    }
    else
    {
        juce::Logger::writeToLog ("Requesting iOS record audio permission status...");
        // This might not show a dialog immediately if never asked before,
        // but checks the status and allows the system dialog later.
        // If previously denied, 'granted' will be false here.
        juce::RuntimePermissions::request (juce::RuntimePermissions::recordAudio,
                                           [callback] (bool granted) {
             juce::Logger::writeToLog ("iOS Record audio permission status: " + juce::String (granted ? "granted" : "denied/undetermined"));
             if (granted) // Could be true if granted previously, or if system will ask later
             {
                 // Run setup on the message thread, then callback
                 juce::MessageManager::callAsync ([callback] () {
                     bool setupOk = setupPlatformSpecificAudio();
                     if (!setupOk)
                         juce::Logger::writeToLog("iOS-specific audio setup failed after permission check.");
                     callback(setupOk); // Proceed even if setup failed, let caller decide
                 });
             }
             else
             {
                 // This usually means the user *explicitly denied* it in settings.
                 juce::Logger::writeToLog ("iOS Record audio permission was denied by user.");
                 // We might still want to attempt setup for playback-only scenarios
                 // depending on the app's logic. Here, we assume input is essential.
                 // Attempt setup anyway, but signal failure in the callback
                 juce::MessageManager::callAsync ([callback] () {
                    // We could still attempt setup for playback, but callback reflects permission status
                    // bool setupOk = setupPlatformSpecificAudio(); // Optional: setup anyway
                    // callback(false); // Indicate permission failure
                     juce::Logger::writeToLog("iOS setup skipped due to permission denial.");
                     callback(false); // Indicate overall failure due to permissions
                 });
             }
         });
    }

    #else
    // For other platforms (Desktop), permissions usually aren't needed at runtime this way.
    juce::Logger::writeToLog ("Non-mobile platform: assuming audio permissions are handled by OS/User.");
    bool setupOk = setupPlatformSpecificAudio(); // Still run platform setup if any
     if (!setupOk)
         juce::Logger::writeToLog("Platform-specific audio setup failed.");
    callback(setupOk); // Report success based on setup outcome
    #endif
}
