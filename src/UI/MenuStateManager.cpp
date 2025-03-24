#include "MenuStateManager.h"

MenuStateManager::MenuStateManager()
{
    // Try multiple approaches to find the effects.json file
    juce::Logger::writeToLog("MenuStateManager: Initializing and searching for effects.json");
    
    // 1. First try relative to the executable
    defaultJsonFile = juce::File::getSpecialLocation(juce::File::currentExecutableFile)
                      .getParentDirectory()
                      .getParentDirectory()
                      .getChildFile("src")
                      .getChildFile("data")
                      .getChildFile("effects.json");
    
    juce::Logger::writeToLog("Trying path relative to executable: " + defaultJsonFile.getFullPathName());

    // 2. If not found, try relative to current working directory
    if (!defaultJsonFile.existsAsFile()) {
        juce::Logger::writeToLog("File not found at executable path, trying working directory...");
        defaultJsonFile = juce::File::getCurrentWorkingDirectory()
                          .getChildFile("src")
                          .getChildFile("data")
                          .getChildFile("effects.json");
        
        juce::Logger::writeToLog("Trying path relative to working directory: " + defaultJsonFile.getFullPathName());
    }

    // 3. Try an absolute path as a fallback for development
    if (!defaultJsonFile.existsAsFile()) {
        juce::Logger::writeToLog("File not found in working directory, trying absolute path...");
        defaultJsonFile = juce::File("f:/Users/Alexs/Documents/scripts/juce/VirtualLooper/src/data/effects.json");
        
        juce::Logger::writeToLog("Trying absolute path: " + defaultJsonFile.getFullPathName());
    }
    
    // Load effects if file exists
    if (defaultJsonFile.existsAsFile())
    {
        juce::Logger::writeToLog("Found effects.json at: " + defaultJsonFile.getFullPathName());
        bool loaded = loadEffectsFromJSON(defaultJsonFile);
        juce::Logger::writeToLog(loaded ? "Successfully loaded effects from JSON" : "Failed to parse JSON data");
    }
    else
    {
        juce::Logger::writeToLog("WARNING: effects.json not found, using fallback effect lists");
        // Fallback to hardcoded lists
        inputEffects = { "No Effects" };
        trackEffects = { "No Effects" };
        
        // Log the fallback effects
        juce::Logger::writeToLog("Using fallback input effects: " + inputEffects.joinIntoString(", "));
        juce::Logger::writeToLog("Using fallback track effects: " + trackEffects.joinIntoString(", "));
    }
    
    // Initialize track parameter copies for input effects
    initializeTrackParamsForInputEffects();
}

bool MenuStateManager::loadEffectsFromJSON(const juce::File& jsonFile)
{
    if (!jsonFile.existsAsFile())
    {
        juce::Logger::writeToLog("ERROR: JSON file doesn't exist: " + jsonFile.getFullPathName());
        return false;
    }
        
    auto jsonContent = jsonFile.loadFileAsString();
    juce::Logger::writeToLog("Loaded JSON content size: " + juce::String(jsonContent.length()) + " characters");
    
    if (jsonContent.isEmpty()) {
        juce::Logger::writeToLog("ERROR: JSON file is empty");
        return false;
    }
    
    return loadEffectsFromJSON(jsonContent);
}

bool MenuStateManager::loadEffectsFromJSON(const juce::String& jsonData)
{
    juce::Logger::writeToLog("Parsing JSON data...");
    
    auto jsonVar = juce::JSON::parse(jsonData);
    
    // Check if parsing succeeded
    if (jsonVar.isVoid()) {
        juce::Logger::writeToLog("ERROR: Failed to parse JSON data");
        return false;
    }
    
    if (!jsonVar.hasProperty("input_effects")) {
        juce::Logger::writeToLog("ERROR: JSON missing 'input_effects' property");
        return false;
    }
    
    if (!jsonVar.hasProperty("track_effects")) {
        juce::Logger::writeToLog("ERROR: JSON missing 'track_effects' property");
        return false;
    }
    
    // Clear existing data
    inputEffects.clear();
    trackEffects.clear();
    inputEffectInfos.clear();
    trackEffectInfos.clear();
    
    // Parse input effects
    auto inputEffectsArray = jsonVar["input_effects"];
    juce::Logger::writeToLog("Found " + juce::String(inputEffectsArray.size()) + " input effects in JSON");
    
    for (int i = 0; i < inputEffectsArray.size(); ++i)
    {
        auto effectJson = inputEffectsArray[i];
        EffectInfo effectInfo;
        
        effectInfo.name = effectJson["name"].toString();
        effectInfo.description = effectJson["description"].toString();
        
        juce::Logger::writeToLog("Processing input effect: " + effectInfo.name);
        
        // Add to name array
        inputEffects.add(effectInfo.name);
        
        // Parse parameters
        auto paramsArray = effectJson["parameters"];
        for (int j = 0; j < paramsArray.size(); ++j)
        {
            auto paramJson = paramsArray[j];
            ParameterInfo paramInfo = parseParameterFromJSON(paramJson);
            effectInfo.parameters.push_back(paramInfo);
            
            // Log main parameters for debugging
            if (paramInfo.isMain) {
                juce::Logger::writeToLog(" - Found main parameter: " + paramInfo.label);
            }
        }
        
        // Store effect info
        inputEffectInfos[effectInfo.name] = effectInfo;
        
        // Initialize parameter values with defaults
        EffectParams params;
        for (size_t j = 0; j < std::min(effectInfo.parameters.size(), static_cast<size_t>(10)); ++j)
        {
            auto& paramInfo = effectInfo.parameters[j];
            float normalizedDefault = actualToNormalizedValue(paramInfo.defaultValue, paramInfo);
            params.params[j] = normalizedDefault;
        }
        inputEffectParams[effectInfo.name] = params;
    }
    
    // Parse track effects
    auto trackEffectsArray = jsonVar["track_effects"];
    juce::Logger::writeToLog("Found " + juce::String(trackEffectsArray.size()) + " track effects in JSON");
    
    for (int i = 0; i < trackEffectsArray.size(); ++i)
    {
        auto effectJson = trackEffectsArray[i];
        EffectInfo effectInfo;
        
        effectInfo.name = effectJson["name"].toString();
        effectInfo.description = effectJson["description"].toString();
        
        juce::Logger::writeToLog("Processing track effect: " + effectInfo.name);
        
        // Add to name array
        trackEffects.add(effectInfo.name);
        
        // Parse parameters
        auto paramsArray = effectJson["parameters"];
        for (int j = 0; j < paramsArray.size(); ++j)
        {
            auto paramJson = paramsArray[j];
            ParameterInfo paramInfo = parseParameterFromJSON(paramJson);
            effectInfo.parameters.push_back(paramInfo);
            
            // Log main parameters for debugging
            if (paramInfo.isMain) {
                juce::Logger::writeToLog(" - Found main parameter: " + paramInfo.label);
            }
        }
        
        // Store effect info
        trackEffectInfos[effectInfo.name] = effectInfo;
        
        // Initialize parameter values with defaults
        EffectParams params;
        for (size_t j = 0; j < std::min(effectInfo.parameters.size(), static_cast<size_t>(10)); ++j)
        {
            auto& paramInfo = effectInfo.parameters[j];
            float normalizedDefault = actualToNormalizedValue(paramInfo.defaultValue, paramInfo);
            params.params[j] = normalizedDefault;
        }
        trackEffectParams[effectInfo.name] = params;
    }
    
    juce::Logger::writeToLog("Successfully loaded effects from JSON:");
    juce::Logger::writeToLog("- Input effects: " + inputEffects.joinIntoString(", "));
    juce::Logger::writeToLog("- Track effects: " + trackEffects.joinIntoString(", "));
    
    return true;
}

MenuStateManager::ParameterInfo MenuStateManager::parseParameterFromJSON(const juce::var& paramJson)
{
    ParameterInfo info;
    
    info.label = paramJson["label"].toString();
    info.parameterID = paramJson["parameterID"].toString();
    
    auto type = paramJson["type"].toString();
    if (type == "float")
        info.type = ParamType::Float;
    else if (type == "int")
        info.type = ParamType::Int;
    else if (type == "enum")
        info.type = ParamType::Enum;
    else if (type == "boolean")
        info.type = ParamType::Boolean;
        
    if (paramJson.hasProperty("range"))
    {
        auto range = paramJson["range"];
        info.minValue = static_cast<float>(range["min"]);
        info.maxValue = static_cast<float>(range["max"]);
        info.stepValue = static_cast<float>(range["step"]);
    }
    
    if (paramJson.hasProperty("values") && info.type == ParamType::Enum)
    {
        auto values = paramJson["values"];
        for (int i = 0; i < values.size(); ++i)
            info.enumValues.add(values[i].toString());
    }
    
    if (paramJson.hasProperty("unit"))
        info.unit = paramJson["unit"].toString();
        
    if (paramJson.hasProperty("default"))
    {
        if (info.type == ParamType::Enum)
        {
            auto defaultStr = paramJson["default"].toString();
            int index = info.enumValues.indexOf(defaultStr);
            if (index >= 0)
                info.defaultValue = static_cast<float>(index);
        }
        else
        {
            info.defaultValue = static_cast<float>(paramJson["default"]);
        }
    }
    
    if (paramJson.hasProperty("description"))
        info.description = paramJson["description"].toString();
        
    if (paramJson.hasProperty("main"))
        info.isMain = static_cast<bool>(paramJson["main"]);
        
    return info;
}

void MenuStateManager::initializeTrackParamsForInputEffects()
{
    // This function creates copies of input effect parameters for use in track context
    for (auto& effectName : inputEffects)
    {
        // Only add if it doesn't already exist in track effects params
        if (trackEffectParams.find(effectName) == trackEffectParams.end())
        {
            // Copy parameters from input effects
            if (inputEffectParams.find(effectName) != inputEffectParams.end())
            {
                trackEffectParams[effectName] = inputEffectParams[effectName];
                juce::Logger::writeToLog("Created track parameter copy for input effect: " + effectName);
            }
        }
    }
}

juce::String MenuStateManager::getCurrentEffectName() const
{
    if (currentMode == MenuMode::InputFxList || currentMode == MenuMode::InputFxEdit || 
        currentMode == MenuMode::InputFxParamValue)
    {
        if (currentEffectIndex >= 0 && currentEffectIndex < inputEffects.size())
            return inputEffects[currentEffectIndex];
    }
    else if (currentMode == MenuMode::TrackFxList || currentMode == MenuMode::TrackFxEdit || 
             currentMode == MenuMode::TrackFxParamValue)
    {
        // Use combined track effects for track effects menu
        auto combinedEffects = getCombinedTrackEffects();
        if (currentEffectIndex >= 0 && currentEffectIndex < combinedEffects.size())
            return combinedEffects[currentEffectIndex];
    }
    return {};
}

MenuStateManager::ParameterInfo MenuStateManager::getCurrentParameterInfo() const
{
    auto effectName = getCurrentEffectName();
    if (effectName.isEmpty())
        return {};
        
    bool isInputEffectB = (currentMode == MenuMode::InputFxEdit || 
                         currentMode == MenuMode::InputFxParamValue) ||
                         // Also consider track mode with input effect selected
                         ((currentMode == MenuMode::TrackFxEdit || 
                           currentMode == MenuMode::TrackFxParamValue) && 
                          isInputEffect(effectName));
                          
    const auto& effectInfos = isInputEffectB ? inputEffectInfos : trackEffectInfos;
    
    if (effectInfos.find(effectName) == effectInfos.end())
        return {};
        
    const auto& effect = effectInfos.at(effectName);
    
    if (currentParamIndex >= 0 && currentParamIndex < (int)effect.parameters.size())
        return effect.parameters[currentParamIndex];
        
    return {};
}

void MenuStateManager::scrollEffectList(int direction)
{
    using MM = MenuMode;
    if (currentMode == MM::InputFxList && !inputEffects.isEmpty())
    {
        currentEffectIndex = (currentEffectIndex + direction + inputEffects.size()) % inputEffects.size();
    }
    else if (currentMode == MM::TrackFxList)
    {
        // Use combined effects list for track effect scrolling
        auto combinedEffects = getCombinedTrackEffects();
        if (!combinedEffects.isEmpty())
            currentEffectIndex = (currentEffectIndex + direction + combinedEffects.size()) % combinedEffects.size();
    }
    
    // Add notification for owner to update UI
    if (scrollEffectCallback)
        scrollEffectCallback();
}

void MenuStateManager::scrollEffectParams(int direction)
{
    auto effectName = getCurrentEffectName();
    if (effectName.isEmpty())
        return;
        
    bool useInputEffectInfos = isInputEffect(effectName) || 
        (currentMode == MenuMode::InputFxEdit || 
         currentMode == MenuMode::InputFxParamValue);

    // Use the appropriate effect info map based on whether it's an input effect
    const auto& effectInfos = useInputEffectInfos ? inputEffectInfos : trackEffectInfos;

    if (effectInfos.find(effectName) == effectInfos.end())
    {
    juce::Logger::writeToLog("Effect not found in effectInfos: " + effectName);
    return;
    }

    const auto& effect = effectInfos.at(effectName);
    int paramCount = static_cast<int>(effect.parameters.size());

    if (paramCount > 0)
    {
    currentParamIndex = (currentParamIndex + direction + paramCount) % paramCount;
    }
}

void MenuStateManager::enterEffectEdit()
{
    if (currentMode == MenuMode::InputFxList)
        currentMode = MenuMode::InputFxEdit;
    else if (currentMode == MenuMode::TrackFxList)
        currentMode = MenuMode::TrackFxEdit;

    currentParamIndex = 0;
}

void MenuStateManager::adjustEffectParam(float newNormalizedValue)
{
    auto effectName = getCurrentEffectName();
    if (effectName.isEmpty())
        return;
        
    if (currentMode == MenuMode::InputFxEdit || currentMode == MenuMode::InputFxParamValue)
    {
        auto& p = inputEffectParams[effectName].params;
        p[currentParamIndex] = newNormalizedValue;
    }
    else if (currentMode == MenuMode::TrackFxEdit || currentMode == MenuMode::TrackFxParamValue)
    {
        // Use the appropriate parameter map based on effect type
        if (isInputEffect(effectName)) {
            auto& p = inputEffectParams[effectName].params;
            p[currentParamIndex] = newNormalizedValue;
        } else {
            auto& p = trackEffectParams[effectName].params;
            p[currentParamIndex] = newNormalizedValue;
        }
    }
}

void MenuStateManager::exitMenu()
{
    // Save the current effect index when exiting an effect menu
    if (currentMode == MenuMode::InputFxList)
    {
        lastInputEffectIndex = currentEffectIndex;
    }
    else if (currentMode == MenuMode::TrackFxList)
    {
        lastTrackEffectIndex = currentEffectIndex;
    }
    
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

void MenuStateManager::enterParameterValueEdit()
{
    if (currentMode == MenuMode::InputFxEdit)
        currentMode = MenuMode::InputFxParamValue;
    else if (currentMode == MenuMode::TrackFxEdit)
        currentMode = MenuMode::TrackFxParamValue;
}

void MenuStateManager::confirmParameterValue()
{
    if (currentMode == MenuMode::InputFxParamValue)
        currentMode = MenuMode::InputFxEdit;
    else if (currentMode == MenuMode::TrackFxParamValue)
        currentMode = MenuMode::TrackFxEdit;
}

void MenuStateManager::cancelParameterValue()
{
    if (currentMode == MenuMode::InputFxParamValue)
        currentMode = MenuMode::InputFxEdit;
    else if (currentMode == MenuMode::TrackFxParamValue)
        currentMode = MenuMode::TrackFxEdit;
}

float MenuStateManager::normalizedToActualValue(float normalizedValue, const ParameterInfo& paramInfo) const
{
    switch (paramInfo.type)
    {
        case ParamType::Float:
            return paramInfo.minValue + normalizedValue * (paramInfo.maxValue - paramInfo.minValue);
            
        case ParamType::Int:
        {
            int steps = static_cast<int>((paramInfo.maxValue - paramInfo.minValue) / paramInfo.stepValue + 0.5f);
            int step = static_cast<int>(normalizedValue * steps + 0.5f);
            return paramInfo.minValue + step * paramInfo.stepValue;
        }
        
        case ParamType::Enum:
        {
            // For enums, pass through the direct index value
            if (paramInfo.enumValues.isEmpty())
                return 0.0f;
                
            return normalizedValue; // Pass the index directly
        }
        
        case ParamType::Boolean:
            return normalizedValue >= 0.5f ? 1.0f : 0.0f;
            
        default:
            return normalizedValue;
    }
}

float MenuStateManager::actualToNormalizedValue(float actualValue, const ParameterInfo& paramInfo) const
{
    switch (paramInfo.type)
    {
        case ParamType::Float:
        {
            if (std::abs(paramInfo.maxValue - paramInfo.minValue) < 0.00001f)
                return 0.5f;
            return (actualValue - paramInfo.minValue) / (paramInfo.maxValue - paramInfo.minValue);
        }
        
        case ParamType::Int:
        {
            int steps = static_cast<int>((paramInfo.maxValue - paramInfo.minValue) / paramInfo.stepValue + 0.5f);
            if (steps <= 0)
                return 0.5f;
            int step = static_cast<int>((actualValue - paramInfo.minValue) / paramInfo.stepValue + 0.5f);
            return static_cast<float>(step) / static_cast<float>(steps);
        }
        
        case ParamType::Enum:
        {
            // For enums, pass through the direct index value
            if (paramInfo.enumValues.isEmpty())
                return 0.0f;
                
            return actualValue; // Pass the index directly
        }
        
        case ParamType::Boolean:
            return actualValue >= 0.5f ? 1.0f : 0.0f;
            
        default:
            return actualValue;
    }
}

juce::String MenuStateManager::getFormattedParamValue(const ParameterInfo& paramInfo, float normalizedValue) const
{
    float actualValue = normalizedToActualValue(normalizedValue, paramInfo);
    
    switch (paramInfo.type)
    {
        case ParamType::Float:
            return juce::String(actualValue, 2) + (paramInfo.unit.isEmpty() ? "" : " " + paramInfo.unit);
            
        case ParamType::Int:
            return juce::String(static_cast<int>(actualValue)) + (paramInfo.unit.isEmpty() ? "" : " " + paramInfo.unit);
            
        case ParamType::Enum:
        {
            // For enums, normalizedValue is now a direct index
            int index = static_cast<int>(normalizedValue);
            if (index >= 0 && index < paramInfo.enumValues.size())
                return paramInfo.enumValues[index];
            return "Invalid";
        }
        
        case ParamType::Boolean:
            return actualValue >= 0.5f ? "On" : "Off";
            
        default:
            return juce::String(actualValue);
    }
}

float MenuStateManager::getCurrentParamActualValue() const
{
    auto effectName = getCurrentEffectName();
    if (effectName.isEmpty())
        return 0.0f;
    
    ParameterInfo paramInfo = getCurrentParameterInfo();
    if (paramInfo.label.isEmpty())
        return 0.0f;
        
    float normalizedValue = 0.5f;
    
    if (currentMode == MenuMode::InputFxEdit || currentMode == MenuMode::InputFxParamValue)
    {
        if (inputEffectParams.find(effectName) != inputEffectParams.end())
            normalizedValue = inputEffectParams.at(effectName).params[currentParamIndex];
    }
    else if (currentMode == MenuMode::TrackFxEdit || currentMode == MenuMode::TrackFxParamValue)
    {
        if (trackEffectParams.find(effectName) != trackEffectParams.end())
            normalizedValue = trackEffectParams.at(effectName).params[currentParamIndex];
    }
    
    return normalizedToActualValue(normalizedValue, paramInfo);
}

bool MenuStateManager::effectHasMainParameter(const juce::String& effectName, bool isInputFx) const
{
    // If we're forcing input FX mode, or we're in track mode but the effect is an input effect
    bool useInputEffectInfos = isInputFx || (!isInputFx && isInputEffect(effectName));
    
    const auto& effectInfos = useInputEffectInfos ? inputEffectInfos : trackEffectInfos;
    
    if (effectInfos.find(effectName) == effectInfos.end())
        return false;
        
    const auto& effect = effectInfos.at(effectName);
    
    for (const auto& param : effect.parameters)
    {
        if (param.isMain)
            return true;
    }
    
    return false;
}

int MenuStateManager::getMainParameterIndex(const juce::String& effectName, bool isInputFx) const
{
    // If we're forcing input FX mode, or we're in track mode but the effect is an input effect
    bool useInputEffectInfos = isInputFx || (!isInputFx && isInputEffect(effectName));
    
    const auto& effectInfos = useInputEffectInfos ? inputEffectInfos : trackEffectInfos;
    
    if (effectInfos.find(effectName) == effectInfos.end())
        return -1;
        
    const auto& effect = effectInfos.at(effectName);
    
    for (size_t i = 0; i < effect.parameters.size(); ++i)
    {
        if (effect.parameters[i].isMain)
            return static_cast<int>(i);
    }
    
    return -1;
}

float MenuStateManager::getEffectMainParamValue(const juce::String& effectName, bool isInputFx) const
{
    int mainIndex = getMainParameterIndex(effectName, isInputFx);
    if (mainIndex < 0)
        return 0.5f;
    
    // If we're forcing input FX mode, or we're in track mode but the effect is an input effect
    bool useInputEffectParams = isInputFx || (!isInputFx && isInputEffect(effectName));
    
    const auto& paramMaps = useInputEffectParams ? inputEffectParams : trackEffectParams;
    
    if (paramMaps.find(effectName) == paramMaps.end())
        return 0.5f;
        
    return paramMaps.at(effectName).params[mainIndex];
}

void MenuStateManager::setEffectMainParamValue(const juce::String& effectName, bool isInputFx, float normalizedValue)
{
    int mainIndex = getMainParameterIndex(effectName, isInputFx);
    if (mainIndex < 0)
        return;
    
    // If we're forcing input FX mode, or we're in track mode but the effect is an input effect
    bool useInputEffectParams = isInputFx || (!isInputFx && isInputEffect(effectName));
    
    auto& paramMaps = useInputEffectParams ? inputEffectParams : trackEffectParams;
    
    if (paramMaps.find(effectName) == paramMaps.end())
        return;
        
    paramMaps[effectName].params[mainIndex] = normalizedValue;
}

void MenuStateManager::clearTrackSelection()
{
    selectedTrackIndices.clear();
    juce::Logger::writeToLog("Track selection cleared");
}

void MenuStateManager::setSelectedTracks(const std::vector<int>& trackIndices)
{
    selectedTrackIndices = trackIndices;
    
    // Log for debugging
    juce::String logMessage = "Selected tracks: ";
    for (auto index : trackIndices)
    {
        logMessage += juce::String(index) + " ";
    }
    juce::Logger::writeToLog(logMessage);
}

juce::StringArray MenuStateManager::getCombinedTrackEffects() const
{
    // Create a combined list of all effects for track use
    juce::StringArray combined;
    
    // First add all native track effects
    combined.addArray(trackEffects);
    
    // Then add all input effects (they can be used on tracks too)
    combined.addArray(inputEffects);
    
    return combined;
}

bool MenuStateManager::isInputEffect(const juce::String& effectName) const
{
    return inputEffects.contains(effectName);
}

bool MenuStateManager::isTrackNativeEffect(const juce::String& effectName) const
{
    return trackEffects.contains(effectName);
}

MenuStateManager::EffectInfo MenuStateManager::getEffectInfo(const juce::String& effectName) const
{
    // First check if it's a track effect
    if (trackEffectInfos.find(effectName) != trackEffectInfos.end())
        return trackEffectInfos.at(effectName);
    
    // If not, check if it's an input effect
    if (inputEffectInfos.find(effectName) != inputEffectInfos.end())
        return inputEffectInfos.at(effectName);
    
    // Return empty effect info if not found
    return EffectInfo();
}

const MenuStateManager::EffectParams& MenuStateManager::getEffectParams(const juce::String& effectName, bool forceInputParams) const
{
    static EffectParams emptyParams; // Fallback for invalid effects
    
    if (forceInputParams || isInputEffect(effectName)) {
        if (inputEffectParams.find(effectName) != inputEffectParams.end())
            return inputEffectParams.at(effectName);
    } else {
        if (trackEffectParams.find(effectName) != trackEffectParams.end())
            return trackEffectParams.at(effectName);
    }
    
    return emptyParams;
}

// Update getEffectParamsMutable to use track params for ALL effects in track mode:
MenuStateManager::EffectParams& MenuStateManager::getEffectParamsMutable(const juce::String& effectName, bool forceInputParams)
{
    static EffectParams emptyParams; // Fallback for invalid effects
    
    if (forceInputParams) { //  || isInputEffect(effectName)) {
        // When explicitly requested input params, use input effects params
        return inputEffectParams[effectName];
    } else {
        // Otherwise use track effect params for all effects when in track mode
        // This ensures we store parameter values for input effects used as track effects
        return trackEffectParams[effectName];
    }
}