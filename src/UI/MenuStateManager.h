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
        InputFxList,  // "FX::I" list
        TrackFxList,  // "FX::T" list
        InputFxEdit,  // "FX::I::<EffectName>"
        TrackFxEdit,  // "FX::T::<EffectName>"
        InputFxParamValue,   // "FX::I::<EffectName>::<ParamName>"
        TrackFxParamValue,    // "FX::T::<EffectName>::<ParamName>"
        
        // New menu modes for settings
        SettingsCategories,   // Top-level menu categories (General settings)
        SettingsList,         // Settings options within a category
        SettingsValue,        // Change a specific setting's value
        
        // Track settings menu modes
        TrackSettings,        // Track settings list
        TrackSettingsValue    // Change a specific track setting value
    };

    // Parameter type enum
    enum class ParamType
    {
        Float,
        Int,
        Enum,
        Boolean
    };
    // Structure to hold setting information
    struct SettingInfo
    {
        juce::String label;
        juce::String parameterID;
        ParamType type = ParamType::Float;
        float minValue = 0.0f;
        float maxValue = 1.0f;
        float stepValue = 0.01f;
        juce::StringArray enumValues;
        juce::String unit;
        float defaultValue = 0.5f;
        juce::String description;

        virtual ~SettingInfo() = default; // Ensure proper cleanup for derived classes
    };

    // Structure for a settings category
    struct SettingsCategory
    {
        juce::String key;
        juce::String label;
        std::vector<SettingInfo> settings;
    };

    // Structure to hold parameter information, derived from SettingInfo
    struct ParameterInfo : public SettingInfo
    {
        bool isMain = false;
    };

    // Structure for an effect with its parameters
    struct EffectInfo
    {
        juce::String name;
        juce::String description;
        std::vector<ParameterInfo> parameters;
    };

    MenuStateManager();
    ~MenuStateManager() = default;

    // Load effects from JSON
    bool loadEffectsFromJSON(const juce::File& jsonFile);
    bool loadEffectsFromJSON(const juce::String& jsonData);

    // Lists of effects (will be populated from JSON)
    juce::StringArray inputEffects;
    juce::StringArray trackEffects;

    // Effect info maps
    std::map<juce::String, EffectInfo> inputEffectInfos;
    std::map<juce::String, EffectInfo> trackEffectInfos;

    // Holds parameter values for each effect
    struct EffectParams
    {
        std::array<float, 10> params { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f };
    };

    // Maps each effect name to its parameters
    std::map<juce::String, EffectParams> inputEffectParams;
    std::map<juce::String, EffectParams> trackEffectParams;

    void initializeTrackParamsForInputEffects();

    // Current menu mode
    MenuMode currentMode = MenuMode::None;

    // Which effect is currently highlighted in the list
    int currentEffectIndex = 0;

    // Which parameter is currently selected while editing
    int currentParamIndex = 0;
    
    // Store last selected indices for menus
    int lastInputEffectIndex = 0;
    int lastTrackEffectIndex = 0;

    // Returns current effect name based on MenuMode
    juce::String getCurrentEffectName() const;
    
    // Gets the current parameter info
    ParameterInfo getCurrentParameterInfo() const;

    // Cycle through effects using "value knob"
    void scrollEffectList(int delta);

    // Enters the edit menu for the current effect
    void enterEffectEdit();

    // Scroll through parameters
    void scrollEffectParams(int delta);

    // Apply new normalized parameter value (0.0..1.0)
    void adjustEffectParam(float newNormalizedValue);

    // Exit logic: step back in menu or go to None
    void exitMenu();

    // Parameter value edit mode
    void enterParameterValueEdit();
    void confirmParameterValue();
    void cancelParameterValue();

    // Cancel-restore inspection helpers (M2)
    bool hasActiveEditSnapshot() const noexcept { return hasEditStartValue; }
    float getEditStartValue() const noexcept { return editStartValue; }

    // Optional callback invoked when cancelParameterValue() restores an effect parameter
    // Args: (effectName, paramIndex, restoredNormalizedValue, isInputFx)
    std::function<void(const juce::String&, int, float, bool)> effectParamRestoredCallback = nullptr;

    // Convert between normalized (0-1) and actual parameter values
    float normalizedToActualValue(float normalizedValue, const SettingInfo& paramInfo) const;
    float actualToNormalizedValue(float actualValue, const SettingInfo& paramInfo) const;
    
    // Get formatted value string including units if applicable
    juce::String getFormattedParamValue(const ParameterInfo& paramInfo, float normalizedValue) const;
    
    // Get current parameter's actual value (for display)
    float getCurrentParamActualValue() const;
    
    // Check if effect has a main parameter
    bool effectHasMainParameter(const juce::String& effectName, bool isInputFx) const;
    
    // Get main parameter index for an effect
    int getMainParameterIndex(const juce::String& effectName, bool isInputFx) const;
    
    // Get normalized value for effect's main parameter
    float getEffectMainParamValue(const juce::String& effectName, bool isInputFx) const;
    
    // Set normalized value for effect's main parameter
    void setEffectMainParamValue(const juce::String& effectName, bool isInputFx, float normalizedValue);

    // Add track selection management methods
    void clearTrackSelection();
    void setSelectedTracks(const std::vector<int>& trackIndices);

    // Add public accessor methods for selectedTrackIndices
    const std::vector<int>& getSelectedTrackIndices() const { return selectedTrackIndices; }
    void setSelectedTrackIndices(const std::vector<int>& indices) { selectedTrackIndices = indices; }
    bool hasSelectedTracks() const { return !selectedTrackIndices.empty(); }
    int getFirstSelectedTrack() const { return selectedTrackIndices.empty() ? -1 : selectedTrackIndices[0]; }

    // Add a callback function type for notifying when effects are scrolled
    std::function<void()> scrollEffectCallback = nullptr;

    // Combined effect methods
    juce::StringArray getCombinedTrackEffects() const;
    bool isInputEffect(const juce::String& effectName) const;
    bool isTrackNativeEffect(const juce::String& effectName) const;
    
    // Get info for effect regardless of category
    EffectInfo getEffectInfo(const juce::String& effectName) const;
    
    // Get parameters for effect regardless of category
    const EffectParams& getEffectParams(const juce::String& effectName, bool forceInputParams = false) const;
    EffectParams& getEffectParamsMutable(const juce::String& effectName, bool forceInputParams = false);

    // Set which track's parameters we're currently editing
    void setCurrentEditingTrack(int trackIndex);
    int getCurrentEditingTrack() const;
    
    // Check if a track has specific parameters for an effect
    bool hasTrackSpecificParams(int trackIndex, const juce::String& effectName) const;
    
    // Reset a track's effect parameters to the master values
    void resetTrackToMaster(int trackIndex, const juce::String& effectName);
    
    // Copy input effect parameters to track
    void copyInputEffectParamsToTrack(const juce::String& effectName, int trackIndex = -1);
    
    // Set track-specific parameters
    void setTrackSpecificParams(int trackIndex, const juce::String& effectName, 
                              int paramIndex, float normalizedValue);

    // Check if track parameters actually differ from master
    bool paramsActuallyDifferFromMaster(int trackIndex, const juce::String& effectName) const;
    bool isTrackParamSyncedWithMaster(int trackIndex, const juce::String& effectName, int paramIndex) const;

    // Track-specific parameters - first dimension is track index, second maps effect names to parameters
    std::vector<std::map<juce::String, EffectParams>> trackSpecificParams;

    //======================================================================
    // Settings management methods
    // Callback
    std::function<void(const juce::String&, float)> settingValueChangedCallback = nullptr;
    // Lists of settings
    std::vector<SettingsCategory> settingsCategories;
    std::vector<SettingInfo> trackSettings;

    // Maps each setting variable to its normalized value
    std::map<juce::String, float> settingsValues;
    std::map<juce::String, float> masterTrackSettings;
    std::vector<std::map<juce::String, float>> trackSpecificSettings;

    // Current settings navigation state
    int currentSettingsCategoryIndex = 0;
    int lastCurrentSettingsCategoryIndex = 0;
    int currentSettingsIndex = 0;
    int currentTrackSettingIndex = 0;
    int lastCurrentTrackSettingIndex = 0;

    // Load settings from menu.json
    bool loadSettingsFromJSON(const juce::File& jsonFile);
    bool loadSettingsFromJSON(const juce::String& jsonData);

    // Settings navigation methods
    void scrollSettingsCategories(int direction);
    void enterSettingsCategory();
    void scrollSettingsList(int direction);
    void enterSettingValue();
    void adjustSettingValue(float newNormalizedValue);
    void exitSettingsMenu();

    // Track settings methods
    void scrollTrackSettings(int direction);
    void enterTrackSetting();
    void adjustTrackSettingValue(float newNormalizedValue);
    void exitTrackSettingsMenu();
    float getSettingValue(const juce::String& variable) const;
    void setSettingValue(const juce::String& variable, float normalizedValue);
    float getTrackSettingValue(int trackIndex, const juce::String& variable) const;
    void setTrackSettingValue(int trackIndex, const juce::String& variable, float normalizedValue);
    bool hasTrackSpecificSetting(int trackIndex, const juce::String& variable) const;
    void resetTrackSettingToMaster(int trackIndex, const juce::String& variable);
    // Returns the normalized value for the current setting (general or track)
    float getCurrentSettingValue() const;
    // Returns the SettingInfo for the current setting (general or track)
    SettingInfo getCurrentSettingInfo() const;
    // Add public accessor/mutator for track settings editing
    void setCurrentEditingTrackForSettings(int trackIndex);
    int getCurrentEditingTrackForSettings() const;
    // Check if track setting actually differs from master
    bool settingActuallyDiffersFromMaster(int trackIndex, const juce::String& parameterID) const;
    juce::String getCurrentSettingName() const;

    // Helper
    juce::String getFormattedSettingValue(const SettingInfo& paramInfo, float normalizedValue) const;

private:
    const int numTracks = 5; // Number of tracks in the system

    // Helper method to parse parameter info from JSON
    ParameterInfo parseParameterFromJSON(const juce::var& paramJson);
    SettingInfo parseSettingFromJSON(const juce::var& settingJson);
    
    // Helper init effects.json based on os
    void initializeEffectsFile();
    void initializeSettingsFile();

    // Default JSON file path
    juce::File defaultJsonFile;

    // Also add missing variables to store track selections
    std::vector<int> selectedTrackIndices;
    std::vector<int> currentEditingTrackIndexs; // For track settings
    
    // Track whose parameters we're currently editing (-1 means "master" track parameters)
    int currentEditingTrackIndex = -1;

    // Snapshot saved on enterParameterValueEdit() so cancelParameterValue() restores it (M2)
    bool hasEditStartValue = false;
    float editStartValue = 0.0f;
    juce::String editStartEffectName;
    int editStartParamIndex = -1;
    int editStartTrackIndex = -1;
    juce::String editStartSettingID;
};
