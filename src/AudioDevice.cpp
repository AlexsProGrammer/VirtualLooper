/*
  ==============================================================================

    AudioDevice.cpp
    Created: 13 Mar 2025
    Author:  JUCE Loop Station

    Helper utilities for audio device management and diagnostics

  ==============================================================================
*/

#include "AudioDevice.h"

AudioDeviceHelper::AudioDeviceHelper()
{
}

AudioDeviceHelper::~AudioDeviceHelper()
{
}

void AudioDeviceHelper::logAllAudioDevices(juce::AudioDeviceManager& deviceManager)
{
    // Get a list of all audio device types
    juce::OwnedArray<juce::AudioIODeviceType> deviceTypes;
    deviceManager.createAudioDeviceTypes(deviceTypes);
    
    juce::String logMessage = "Available audio devices:\n";
    
    // For each device type (e.g., DirectSound, ASIO, etc.)
    for (auto deviceType : deviceTypes)
    {
        logMessage += deviceType->getTypeName() + ":\n";
        
        // Scan for devices of this type
        deviceType->scanForDevices();
        
        // Log all input devices
        auto inputDevices = deviceType->getDeviceNames(true); // true = inputs
        logMessage += "  Input devices:\n";
        for (int i = 0; i < inputDevices.size(); ++i)
        {
            logMessage += "    " + inputDevices[i] + "\n";
        }
        
        // Log all output devices
        auto outputDevices = deviceType->getDeviceNames(false); // false = outputs
        logMessage += "  Output devices:\n";
        for (int i = 0; i < outputDevices.size(); ++i)
        {
            logMessage += "    " + outputDevices[i] + "\n";
        }
    }
    
    // Log the current device setup
    juce::AudioDeviceManager::AudioDeviceSetup setup;
    deviceManager.getAudioDeviceSetup(setup);
    
    logMessage += "\nCurrent device setup:\n";
    logMessage += "  Input device: " + setup.inputDeviceName + "\n";
    logMessage += "  Output device: " + setup.outputDeviceName + "\n";
    logMessage += "  Sample rate: " + juce::String(setup.sampleRate) + "\n";
    logMessage += "  Buffer size: " + juce::String(setup.bufferSize) + "\n";
    logMessage += "  Input channels: " + juce::String(setup.inputChannels.countNumberOfSetBits()) + "\n";
    logMessage += "  Output channels: " + juce::String(setup.outputChannels.countNumberOfSetBits()) + "\n";
    
    juce::Logger::writeToLog(logMessage);
}

bool AudioDeviceHelper::configureDefaultDevice(juce::AudioDeviceManager& deviceManager)
{
    // Get the current setup
    juce::AudioDeviceManager::AudioDeviceSetup setup;
    deviceManager.getAudioDeviceSetup(setup);
    
    bool needsUpdate = false;
    
    // If no input device is selected, try to select one
    if (setup.inputDeviceName.isEmpty())
    {
        juce::Logger::writeToLog("No input device selected, attempting to select a default");
        
        // Get available device types using reference (to avoid copying)
        const auto& deviceTypes = deviceManager.getAvailableDeviceTypes();
        
        // Try to find a suitable device
        for (auto* deviceType : deviceTypes)
        {
            deviceType->scanForDevices();
            auto inputDeviceNames = deviceType->getDeviceNames(true);
            
            if (!inputDeviceNames.isEmpty())
            {
                // Found a device, try to use it
                setup.inputDeviceName = inputDeviceNames[0];
                setup.inputChannels.setRange(0, 2, true); // Enable first two channels
                setup.useDefaultInputChannels = false;
                needsUpdate = true;
                
                // If output is also not set, try to set it
                if (setup.outputDeviceName.isEmpty())
                {
                    auto outputDeviceNames = deviceType->getDeviceNames(false);
                    if (!outputDeviceNames.isEmpty())
                    {
                        setup.outputDeviceName = outputDeviceNames[0];
                        setup.outputChannels.setRange(0, 2, true); // Enable first two channels
                        setup.useDefaultOutputChannels = false;
                    }
                }
                
                break;
            }
        }
    }
    
    // Even if input is configured, make sure input channels are enabled
    if (setup.inputChannels.countNumberOfSetBits() == 0)
    {
        setup.inputChannels.setRange(0, 2, true);
        setup.useDefaultInputChannels = false;
        needsUpdate = true;
    }
    
    // Apply new setup if needed
    if (needsUpdate)
    {
        juce::String error = deviceManager.setAudioDeviceSetup(setup, true);
        
        if (error.isEmpty())
        {
            juce::Logger::writeToLog("Successfully configured audio device: " + setup.inputDeviceName);
            return true;
        }
        else
        {
            juce::Logger::writeToLog("Error setting audio device: " + error);
            return false;
        }
    }
    
    return true;  // Device was already configured
}

// Add a new method to forcibly enable input monitoring
bool AudioDeviceHelper::enableInputChannels(juce::AudioDeviceManager& deviceManager)
{
    juce::AudioDeviceManager::AudioDeviceSetup setup;
    deviceManager.getAudioDeviceSetup(setup);
    
    // Make sure at least 2 input channels are enabled if the device has them
    if (setup.inputChannels.countNumberOfSetBits() < 2)
    {
        // Get current device
        if (auto* device = deviceManager.getCurrentAudioDevice())
        {
            // Check how many input channels the device has
            int numInputChannels = device->getActiveInputChannels().countNumberOfSetBits();
            
            if (numInputChannels >= 2)
            {
                // Enable first two input channels
                setup.inputChannels.setRange(0, 2, true);
                setup.useDefaultInputChannels = false;
                
                juce::String error = deviceManager.setAudioDeviceSetup(setup, true);
                if (error.isEmpty())
                {
                    juce::Logger::writeToLog("Successfully enabled input channels");
                    return true;
                }
                else
                {
                    juce::Logger::writeToLog("Error enabling input channels: " + error);
                    return false;
                }
            }
            else
            {
                juce::Logger::writeToLog("Device only has " + juce::String(numInputChannels) + " input channels");
            }
        }
    }
    
    return true;
}

bool AudioDeviceHelper::tryRecoverFromAudioDeviceError(juce::AudioDeviceManager& deviceManager)
{
    juce::Logger::writeToLog("Attempting to recover from audio device error...");
    
    // Get current setup
    juce::AudioDeviceManager::AudioDeviceSetup setup;
    deviceManager.getAudioDeviceSetup(setup);
    
    #if JUCE_ANDROID || JUCE_IOS
    // For mobile devices, try lower buffer sizes and sample rates
    
    // First try with reduced buffer size
    if (setup.bufferSize > 256) {
        setup.bufferSize = 256;
        juce::Logger::writeToLog("Trying smaller buffer size: " + juce::String(setup.bufferSize));
        
        juce::String error = deviceManager.setAudioDeviceSetup(setup, true);
        if (error.isEmpty())
            return true;
            
        juce::Logger::writeToLog("Failed with error: " + error);
    }
    
    // Next try with reduced sample rate
    const double alternativeSampleRates[] = { 44100.0, 48000.0, 22050.0, 16000.0 };
    
    for (auto rate : alternativeSampleRates) {
        if (std::abs(setup.sampleRate - rate) > 100.0) { // If significantly different
            setup.sampleRate = rate;
            juce::Logger::writeToLog("Trying sample rate: " + juce::String(setup.sampleRate));
            
            juce::String error = deviceManager.setAudioDeviceSetup(setup, true);
            if (error.isEmpty())
                return true;
                
            juce::Logger::writeToLog("Failed with error: " + error);
        }
    }
    
    // As a last resort, try output only (no input)
    setup.inputChannels.clear();
    setup.inputDeviceName = {};
    juce::Logger::writeToLog("Trying output only configuration");
    
    juce::String error = deviceManager.setAudioDeviceSetup(setup, true);
    return error.isEmpty();
    
    #else
    // For desktop platforms, try different devices
    
    // Get a list of all audio device types
    juce::OwnedArray<juce::AudioIODeviceType> deviceTypes;
    deviceManager.createAudioDeviceTypes(deviceTypes);
    
    // Try all available output devices
    for (auto deviceType : deviceTypes) {
        deviceType->scanForDevices();
        
        auto outputDeviceNames = deviceType->getDeviceNames(false);
        for (const auto& deviceName : outputDeviceNames) {
            if (deviceName != setup.outputDeviceName) {
                setup.outputDeviceName = deviceName;
                juce::Logger::writeToLog("Trying alternative output device: " + deviceName);
                
                juce::String error = deviceManager.setAudioDeviceSetup(setup, true);
                if (error.isEmpty())
                    return true;
            }
        }
    }
    
    return false;
    #endif
}