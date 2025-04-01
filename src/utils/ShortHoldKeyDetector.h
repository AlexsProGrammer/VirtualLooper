#pragma once

#include <JuceHeader.h>
#include <map>

/**
 * Detects short vs. hold key presses based on duration threshold
 */
class ShortHoldKeyDetector
{
public:
    // Create a nested Timer class that inherits from juce::Timer
    class HoldTimer : public juce::Timer
    {
    public:
        HoldTimer(ShortHoldKeyDetector& parent) : detector(parent) {}
        
        void timerCallback() override
        {
            detector.checkHoldStatus();
        }
        
    private:
        ShortHoldKeyDetector& detector;
    };
    
    ShortHoldKeyDetector() : holdTimer(*this) {}
    
    ~ShortHoldKeyDetector() = default;
    
    void setHoldTimeSeconds(double seconds) { holdTimeSeconds = juce::jlimit(0.1, 5.0, seconds); }
    double getHoldTimeSeconds() const { return holdTimeSeconds; }
    
    // Method called when a key is first pressed down
    void handleKeyDown(const juce::KeyPress& key)
    {
        const int keyCode = key.getKeyCode();

        // Skip if the key is already being tracked to prevent repeated key-down messages
        if (activeKeys.contains(keyCode))
            return;

        DBG("ShortHoldKeyDetector: Key pressed: " + key.getTextDescription() + 
            ", keyCode: " + juce::String(keyCode));

        // Start tracking this key
        const double currentTime = juce::Time::getMillisecondCounterHiRes() / 1000.0;
        KeyState newState;
        newState.keyPress = key;
        newState.pressStartTime = currentTime;
        newState.lastUpdateTime = currentTime; // Track last update time for timeout
        newState.holdEventFired = false;
        activeKeys.set(keyCode, newState);
        //Debug print activekeys
        DBG("ShortHoldKeyDetector: Active keys: " + juce::String(activeKeys.size()));
        // Start the hold timer if it's not already running
        if (!holdTimer.isTimerRunning())
            holdTimer.startTimer(50); // Check every 50ms
    }

    // Method called when key is released
    void handleKeyUp(const juce::KeyPress& key)
    {
        const int keyCode = key.getKeyCode();
        
        // Only process if we have this key in our active keys map
        if (activeKeys.contains(keyCode))
        {
            KeyState state = activeKeys[keyCode];
            double currentTime = juce::Time::getMillisecondCounterHiRes() / 1000.0; // in seconds
            double pressDuration = currentTime - state.pressStartTime;
            
            DBG("ShortHoldKeyDetector: Key released: " + key.getTextDescription() + 
                ", duration: " + juce::String(pressDuration) + "s");
            
            // Determine if it was a short or hold press
            if (pressDuration >= holdTimeSeconds)
            {
                // It was a hold press
                DBG("ShortHoldKeyDetector: Detected HOLD press");
                if (onHoldPress)
                    onHoldPress(key, pressDuration);
            }
            else
            {
                // It was a short press
                DBG("ShortHoldKeyDetector: Detected SHORT press");
                if (onShortPress)
                    onShortPress(key, pressDuration);
            }

            // // If hold event hasn't fired yet and this was a short press
            // if (!state.holdEventFired && pressDuration < holdTimeSeconds)
            // {
            //     // It was a short press
            //     DBG("ShortHoldKeyDetector: Detected SHORT press");
            //     if (onShortPress)
            //         onShortPress(key, pressDuration);
            // }
            
            // Remove from active keys
            activeKeys.remove(keyCode);
            
            // Stop timer if no more active keys
            if (activeKeys.size() == 0)
            {
                holdTimer.stopTimer();
            }
        
            // Add logging to verify key removal
            DBG("ShortHoldKeyDetector: Removed key " + key.getTextDescription() + 
                ". Active keys remaining: " + juce::String(activeKeys.size()));
        }
    }

    // Clear all active keys (useful when application loses focus)
    void clearActiveKeys()
    {
        activeKeys.clear();
        holdTimer.stopTimer();
    }

    // Method called by the timer to check if hold threshold has been reached
    void checkHoldStatus()
    {
        const double currentTime = juce::Time::getMillisecondCounterHiRes() / 1000.0;
        // bool anyKeysActive = false;
        
        // Keep a list of keys to remove after iteration
        juce::Array<int> keysToRemove;

        for (auto i = activeKeys.begin(); i != activeKeys.end(); ++i)
        {
            const int keyCode = i.getKey();
            KeyState& state = activeKeys.getReference(keyCode);
        
            if (!state.holdEventFired)
            {
                auto pressDuration = (currentTime - state.pressStartTime);
                
                // If we've reached the hold time threshold
                if (pressDuration >= holdTimeSeconds)
                {
                    DBG("ShortHoldKeyDetector: Hold threshold reached while key still down");
                    
                    // Mark the hold event as fired
                    state.holdEventFired = true;
                    
                    // Call the hold callback
                    // if (onHoldPress)
                    //     onHoldPress(state.keyPress, pressDuration);
                }
            }
        }
    }

    // Method called by the timer to check if hold threshold has been reached
    // void checkHoldStatus()
    // {
    //     const double currentTime = juce::Time::getMillisecondCounterHiRes() / 1000.0;
    //     bool anyKeysActive = false;
        
    //     // Keep a list of keys to remove after iteration
    //     juce::Array<int> keysToRemove;

    //     for (auto i = activeKeys.begin(); i != activeKeys.end(); ++i)
    //     {
    //         const int keyCode = i.getKey();
    //         KeyState& state = i.getValue();
            
    //         // Check if this key has timed out (no updates for a period)
    //         if (currentTime - state.lastUpdateTime > keyTimeoutSeconds)
    //         {
    //             DBG("ShortHoldKeyDetector: Key timed out: " + state.keyPress.getTextDescription());
                
    //             // If it was a short press and hold not yet fired, trigger short press
    //             if (!state.holdEventFired && (currentTime - state.pressStartTime) < holdTimeSeconds)
    //             {
    //                 if (onShortPress)
    //                     onShortPress(state.keyPress, currentTime - state.pressStartTime);
    //             }
                
    //             // Mark for removal
    //             keysToRemove.add(keyCode);
    //             continue;
    //         }

    //         // Update the key's status if not timed out
    //         if (!state.holdEventFired && (currentTime - state.pressStartTime) >= holdTimeSeconds)
    //         {
    //             DBG("ShortHoldKeyDetector: Hold threshold reached for key: " + 
    //                 state.keyPress.getTextDescription() +
    //                 " (" + juce::String(currentTime - state.pressStartTime) + "s)");
    //             state.holdEventFired = true;
    //             if (onHoldPress)
    //                 onHoldPress(state.keyPress, currentTime - state.pressStartTime);
    //         }
            
    //         anyKeysActive = true;
    //     }
        
    //     // Remove any timed-out keys
    //     for (int keyCode : keysToRemove)
    //         activeKeys.remove(keyCode);
        
    //     // If there are no more active keys or all keys were removed, stop the timer
    //     if (!anyKeysActive || activeKeys.size() == 0)
    //         holdTimer.stopTimer();
    // }
    
    // Function to call on short press
    std::function<void(const juce::KeyPress&, double)> onShortPress;
    
    // Function to call on hold press
    std::function<void(const juce::KeyPress&, double)> onHoldPress;
    
    // Update a key's last activity time - call this from keyStateChanged
    // void updateKeyActivity(const juce::KeyPress& key)
    // {
    //     const int keyCode = key.getKeyCode();
    //     if (activeKeys.contains(keyCode))
    //     {
    //         KeyState& state = activeKeys.getReference(keyCode);
    //         state.lastUpdateTime = juce::Time::getMillisecondCounterHiRes() / 1000.0;
    //     }
    // }
    
private:
    // Structure to track key state
    struct KeyState
    {
        juce::KeyPress keyPress;
        double pressStartTime;
        double lastUpdateTime;  // Last time this key had activity
        bool holdEventFired;
    };
    
    HoldTimer holdTimer;
    double holdTimeSeconds = 1.0;      // Default threshold for hold detection
    double keyTimeoutSeconds = 0.1;    // Timeout after which we assume key is released
    
    // Map to track all active keys and their states
    juce::HashMap<int, KeyState> activeKeys;
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ShortHoldKeyDetector)
};