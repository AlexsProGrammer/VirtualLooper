#pragma once

#include <JuceHeader.h>

/**
 * Manages the current menu state, effect selection, parameter editing, etc.
 * This class centralizes navigation logic for the display and saves effect parameters.
 */
class MenuStateManager
{
public:
    // High-level categories
    enum class MenuMode
    {
        None,         // No special menu, just main display info
        InputFxList,  // “FX::I” list
        TrackFxList,  // “FX::T” list
        InputFxEdit,  // “FX::I::<EffectName>”
        TrackFxEdit,  // “FX::T::<EffectName>”
        InputFxParamValue,   // <-- New
        TrackFxParamValue    // <-- New
    };

    MenuStateManager()  = default;
    ~MenuStateManager() = default;

    // List of available input effects
    const juce::StringArray inputEffects { "VocalDist", "Delay", "Reverb", "Filter", "PitchShift" };
    // List of available track effects
    const juce::StringArray trackEffects { "GuitarAmp", "Flanger", "GranDelay", "Chorus", "BitCrusher" };

    // Holds up to 10 parameters for each effect
    struct EffectParams
    {
        std::array<float, 10> params { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f };
    };

    // Maps each effect name to its parameters
    std::map<juce::String, EffectParams> inputEffectParams;
    std::map<juce::String, EffectParams> trackEffectParams;

    // Current menu mode
    MenuMode currentMode = MenuMode::None;

    // Which effect is currently highlighted in the list
    int currentEffectIndex = 0;

    // Which parameter is currently selected while editing
    int currentParamIndex = 0;

    // Returns current effect name based on MenuMode
    juce::String getCurrentEffectName() const
    {
        if (currentMode == MenuMode::InputFxList || currentMode == MenuMode::InputFxEdit || 
            currentMode == MenuMode::InputFxParamValue)  // Added InputFxParamValue
            return inputEffects[currentEffectIndex];
        else if (currentMode == MenuMode::TrackFxList || currentMode == MenuMode::TrackFxEdit || 
                 currentMode == MenuMode::TrackFxParamValue)  // Added TrackFxParamValue
            return trackEffects[currentEffectIndex];
        return {};
    }

    // Cycle through effects using “value knob”
    void scrollEffectList(int delta)
    {
        auto& list = (currentMode == MenuMode::InputFxList) ? inputEffects : trackEffects;
        currentEffectIndex = (int)juce::jlimit(0, list.size() - 1, currentEffectIndex + delta);
    }

    // Enters the edit menu for the current effect
    void enterEffectEdit()
    {
        if (currentMode == MenuMode::InputFxList)
            currentMode = MenuMode::InputFxEdit;
        else if (currentMode == MenuMode::TrackFxList)
            currentMode = MenuMode::TrackFxEdit;

        currentParamIndex = 0;
    }

    // Scroll through up to 10 parameters
    void scrollEffectParams(int delta)
    {
        currentParamIndex = juce::jlimit(0, 9, currentParamIndex + delta);
    }

    // Apply new parameter value (0.0..1.0)
    void adjustEffectParam(float newValue)
    {
        auto effectName = getCurrentEffectName();
        if (currentMode == MenuMode::InputFxEdit)
        {
            auto& p = inputEffectParams[effectName].params;
            p[currentParamIndex] = newValue;
        }
        else if (currentMode == MenuMode::TrackFxEdit)
        {
            auto& p = trackEffectParams[effectName].params;
            p[currentParamIndex] = newValue;
        }
    }

    // Exit logic: step back in menu or go to None
    void exitMenu()
    {
        if (currentMode == MenuMode::InputFxEdit || currentMode == MenuMode::TrackFxEdit)
        {
            // Return to effect list view
            currentMode = (currentMode == MenuMode::InputFxEdit) ? MenuMode::InputFxList
                                                                 : MenuMode::TrackFxList;
        }
        else
        {
            // Return to main display
            currentMode = MenuMode::None;
        }
    }

    inline void enterParameterValueEdit()
    {
        if (currentMode == MenuMode::InputFxEdit)
            currentMode = MenuMode::InputFxParamValue;
        else if (currentMode == MenuMode::TrackFxEdit)
            currentMode = MenuMode::TrackFxParamValue;
    }

    inline void confirmParameterValue()
    {
        if (currentMode == MenuMode::InputFxParamValue)
            currentMode = MenuMode::InputFxEdit;
        else if (currentMode == MenuMode::TrackFxParamValue)
            currentMode = MenuMode::TrackFxEdit;
    }

    inline void cancelParameterValue()
    {
        if (currentMode == MenuMode::InputFxParamValue)
            currentMode = MenuMode::InputFxEdit;
        else if (currentMode == MenuMode::TrackFxParamValue)
            currentMode = MenuMode::TrackFxEdit;
    }
};
