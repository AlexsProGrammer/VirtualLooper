#include "MenuStateManager.h"

MenuStateManager::MenuStateManager() {
  bool effectsLoaded = false;

  // Try to initialize and load effects from various sources
  initializeEffectsFile();

  // First check if binary data was successfully loaded in initializeEffectsFile
  if (!inputEffects.isEmpty() && !trackEffects.isEmpty()) {
    juce::Logger::writeToLog("Effects already loaded from binary data");
    effectsLoaded = true;
  }
  // Then try loading from file if binary data didn't work
  else if (defaultJsonFile.existsAsFile()) {
    juce::Logger::writeToLog("Found effects.json at: " +
                             defaultJsonFile.getFullPathName());
    effectsLoaded = loadEffectsFromJSON(defaultJsonFile);
    juce::Logger::writeToLog(effectsLoaded
                                 ? "Successfully loaded effects from JSON file"
                                 : "Failed to parse JSON data from file");
  }

  // Fall back to defaults if both approaches failed
  if (!effectsLoaded) {
    juce::Logger::writeToLog(
        "WARNING: effects.json not found, using fallback effect lists");
    // Fallback to hardcoded lists
    inputEffects = {"No Effects"};
    trackEffects = {"No Effects"};

    // Log the fallback effects
    juce::Logger::writeToLog("Using fallback input effects: " +
                             inputEffects.joinIntoString(", "));
    juce::Logger::writeToLog("Using fallback track effects: " +
                             trackEffects.joinIntoString(", "));
  }

  // After loading effects, try to load settings
  bool settingsLoaded = false;

  // Initialize settings file paths
  initializeSettingsFile();

  // First check if binary data was successfully loadd
  if (!settingsCategories.empty() && !trackSettings.empty()) {
    juce::Logger::writeToLog("Settings already loaded from binary data");
    settingsLoaded = true;
  }

  if (!settingsLoaded) {
    juce::Logger::writeToLog(
        "WARNING: menu.json not found, using fallback settings lists");
    // Create a basic settings category
    SettingsCategory generalCategory;
    generalCategory.key = "general";
    generalCategory.label = "General Settings";
    settingsCategories.push_back(generalCategory);

    // Add a fallback track setting
    SettingInfo defaultSetting;
    defaultSetting.label = "Default Setting";
    defaultSetting.parameterID = "default_setting";
    defaultSetting.type = ParamType::Float;
    trackSettings.push_back(defaultSetting);

    // Log the fallback settings
    juce::Logger::writeToLog("Using fallback menu and track settings");
  }

  // Initialize track-specific parameters for tracks
  trackSpecificParams.resize(numTracks);

  // Initialize track parameter copies for input effects
  initializeTrackParamsForInputEffects();
}

// Improved cross-platform file path management
void MenuStateManager::initializeEffectsFile() {
  juce::Logger::writeToLog(
      "MenuStateManager: Initializing file paths for platform...");

  // First try to load from binary resources (most reliable)
  auto* effectsJsonData = BinaryData::effects_json;
  int effectsJsonSize = BinaryData::effects_jsonSize;

  if (effectsJsonData != nullptr && effectsJsonSize > 0) {
    juce::Logger::writeToLog("Loading effects.json from embedded binary data");

    // Use UTF-8 explicitly when creating the string from binary data
    juce::String jsonContent(
        juce::CharPointer_UTF8(effectsJsonData),
        juce::CharPointer_UTF8(effectsJsonData + effectsJsonSize));

    bool loaded = loadEffectsFromJSON(jsonContent);
    if (loaded) {
      juce::Logger::writeToLog(
          "Successfully loaded effects from embedded JSON");
      return;  // Skip filesystem search if binary data worked
    }
  }

  // Try file system as fallback...

  // // Desktop platforms
  // #if JUCE_LINUX
  // defaultJsonFile = juce::File::getCurrentWorkingDirectory()
  //                   .getChildFile("src")
  //                   .getChildFile("data")
  //                   .getChildFile("effects.json");

  // if (!defaultJsonFile.existsAsFile())
  //     defaultJsonFile = juce::File::getCurrentWorkingDirectory()
  //                       .getParentDirectory()
  //                       .getChildFile("src")
  //                       .getChildFile("data")
  //                       .getChildFile("effects.json");
  // #endif

  // #if JUCE_MAC
  // // Try multiple macOS locations
  // defaultJsonFile = juce::File::getCurrentWorkingDirectory()
  //                   .getChildFile("src")
  //                   .getChildFile("data")
  //                   .getChildFile("effects.json");

  // if (!defaultJsonFile.existsAsFile())
  //     defaultJsonFile = juce::File::getCurrentWorkingDirectory()
  //                       .getParentDirectory()
  //                       .getChildFile("src")
  //                       .getChildFile("data")
  //                       .getChildFile("effects.json");

  // // For app bundle when packaged
  // if (!defaultJsonFile.existsAsFile())
  //     defaultJsonFile =
  //     juce::File::getSpecialLocation(juce::File::currentApplicationFile)
  //                       .getParentDirectory()
  //                       .getParentDirectory()
  //                       .getChildFile("Resources")
  //                       .getChildFile("effects.json");
  // #endif

  // #if JUCE_WINDOWS
  // defaultJsonFile =
  // juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
  //                   .getChildFile("scripts")
  //                   .getChildFile("juce")
  //                   .getChildFile("VirtualLooper")
  //                   .getChildFile("src")
  //                   .getChildFile("data")
  //                   .getChildFile("effects.json");

  // if (!defaultJsonFile.existsAsFile())
  //     defaultJsonFile = juce::File::getCurrentWorkingDirectory()
  //                       .getChildFile("src")
  //                       .getChildFile("data")
  //                       .getChildFile("effects.json");
  // #endif

  // // Mobile platforms
  // #if JUCE_IOS
  // // iOS app bundle
  // defaultJsonFile =
  // juce::File::getSpecialLocation(juce::File::currentApplicationFile)
  //                   .getParentDirectory()
  //                   .getChildFile("effects.json");
  // #endif

  // #if JUCE_ANDROID
  // // On Android, resources are in assets folder
  // defaultJsonFile =
  // juce::File::getSpecialLocation(juce::File::currentApplicationFile)
  //                   .getParentDirectory()
  //                   .getChildFile("assets")
  //                   .getChildFile("effects.json");
  // #endif

  juce::Logger::writeToLog(
      "ERROR (should not be called): Looking for effects.json at: " +
      defaultJsonFile.getFullPathName());
}

bool MenuStateManager::loadEffectsFromJSON(const juce::File& jsonFile) {
  if (!jsonFile.existsAsFile()) {
    juce::Logger::writeToLog("ERROR: JSON file doesn't exist: " +
                             jsonFile.getFullPathName());
    return false;
  }

  auto jsonContent = jsonFile.loadFileAsString();
  juce::Logger::writeToLog("Loaded JSON content size: " +
                           juce::String(jsonContent.length()) + " characters");

  if (jsonContent.isEmpty()) {
    juce::Logger::writeToLog("ERROR: JSON file is empty");
    return false;
  }

  return loadEffectsFromJSON(jsonContent);
}

bool MenuStateManager::loadEffectsFromJSON(const juce::String& jsonData) {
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
  juce::Logger::writeToLog("Found " + juce::String(inputEffectsArray.size()) +
                           " input effects in JSON");

  for (int i = 0; i < inputEffectsArray.size(); ++i) {
    auto effectJson = inputEffectsArray[i];
    EffectInfo effectInfo;

    effectInfo.name = effectJson["name"].toString();
    effectInfo.description = effectJson["description"].toString();

    juce::Logger::writeToLog("Processing input effect: " + effectInfo.name);

    // Add to name array
    inputEffects.add(effectInfo.name);

    // Parse parameters
    auto paramsArray = effectJson["parameters"];
    for (int j = 0; j < paramsArray.size(); ++j) {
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
    for (size_t j = 0;
         j < std::min(effectInfo.parameters.size(), static_cast<size_t>(10));
         ++j) {
      auto& paramInfo = effectInfo.parameters[j];
      float normalizedDefault =
          actualToNormalizedValue(paramInfo.defaultValue, paramInfo);
      params.params[j] = normalizedDefault;
    }
    inputEffectParams[effectInfo.name] = params;
  }

  // Parse track effects
  auto trackEffectsArray = jsonVar["track_effects"];
  juce::Logger::writeToLog("Found " + juce::String(trackEffectsArray.size()) +
                           " track effects in JSON");

  for (int i = 0; i < trackEffectsArray.size(); ++i) {
    auto effectJson = trackEffectsArray[i];
    EffectInfo effectInfo;

    effectInfo.name = effectJson["name"].toString();
    effectInfo.description = effectJson["description"].toString();

    juce::Logger::writeToLog("Processing track effect: " + effectInfo.name);

    // Add to name array
    trackEffects.add(effectInfo.name);

    // Parse parameters
    auto paramsArray = effectJson["parameters"];
    for (int j = 0; j < paramsArray.size(); ++j) {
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
    for (size_t j = 0;
         j < std::min(effectInfo.parameters.size(), static_cast<size_t>(10));
         ++j) {
      auto& paramInfo = effectInfo.parameters[j];
      float normalizedDefault =
          actualToNormalizedValue(paramInfo.defaultValue, paramInfo);
      params.params[j] = normalizedDefault;
    }
    trackEffectParams[effectInfo.name] = params;
  }

  juce::Logger::writeToLog("Successfully loaded effects from JSON:");
  juce::Logger::writeToLog("- Input effects: " +
                           inputEffects.joinIntoString(", "));
  juce::Logger::writeToLog("- Track effects: " +
                           trackEffects.joinIntoString(", "));

  return true;
}

MenuStateManager::ParameterInfo MenuStateManager::parseParameterFromJSON(
    const juce::var& paramJson) {
  ParameterInfo info;

  info.label = paramJson["label"].toString();
  info.parameterID = paramJson["parameterID"].toString();

  auto type = paramJson["type"].toString();
  if (type == "float")
    info.type = ParamType::Float;
  else if (type == "int" || type == "integer")
    info.type = ParamType::Int;
  else if (type == "enum")
    info.type = ParamType::Enum;
  else if (type == "bool" || type == "boolean")
    info.type = ParamType::Boolean;

  if (paramJson.hasProperty("range")) {
    auto range = paramJson["range"];
    info.minValue = static_cast<float>(range["min"]);
    info.maxValue = static_cast<float>(range["max"]);
    info.stepValue = static_cast<float>(range["step"]);
  }

  if (paramJson.hasProperty("values") && info.type == ParamType::Enum) {
    auto values = paramJson["values"];
    for (int i = 0; i < values.size(); ++i)
      info.enumValues.add(values[i].toString());
  }

  if (paramJson.hasProperty("unit")) info.unit = paramJson["unit"].toString();

  if (paramJson.hasProperty("default")) {
    if (info.type == ParamType::Enum) {
      auto defaultStr = paramJson["default"].toString();
      int index = info.enumValues.indexOf(defaultStr);
      if (index >= 0) info.defaultValue = static_cast<float>(index);
    } else {
      info.defaultValue = static_cast<float>(paramJson["default"]);
    }
  }

  if (paramJson.hasProperty("description"))
    info.description = paramJson["description"].toString();

  if (paramJson.hasProperty("main"))
    info.isMain = static_cast<bool>(paramJson["main"]);

  return info;
}

juce::String MenuStateManager::getCurrentEffectName() const {
  if (currentMode == MenuMode::InputFxList ||
      currentMode == MenuMode::InputFxEdit ||
      currentMode == MenuMode::InputFxParamValue) {
    if (currentEffectIndex >= 0 && currentEffectIndex < inputEffects.size())
      return inputEffects[currentEffectIndex];
  } else if (currentMode == MenuMode::TrackFxList ||
             currentMode == MenuMode::TrackFxEdit ||
             currentMode == MenuMode::TrackFxParamValue) {
    // Use combined track effects for track effects menu
    auto combinedEffects = getCombinedTrackEffects();
    if (currentEffectIndex >= 0 && currentEffectIndex < combinedEffects.size())
      return combinedEffects[currentEffectIndex];
  }
  return {};
}

MenuStateManager::ParameterInfo MenuStateManager::getCurrentParameterInfo()
    const {
  auto effectName = getCurrentEffectName();
  if (effectName.isEmpty()) return {};

  bool isInputEffectB = (currentMode == MenuMode::InputFxEdit ||
                         currentMode == MenuMode::InputFxParamValue) ||
                        // Also consider track mode with input effect selected
                        ((currentMode == MenuMode::TrackFxEdit ||
                          currentMode == MenuMode::TrackFxParamValue) &&
                         isInputEffect(effectName));

  const auto& effectInfos =
      isInputEffectB ? inputEffectInfos : trackEffectInfos;

  if (effectInfos.find(effectName) == effectInfos.end()) return {};

  const auto& effect = effectInfos.at(effectName);

  if (currentParamIndex >= 0 &&
      currentParamIndex < (int)effect.parameters.size())
    return effect.parameters[currentParamIndex];

  return {};
}

void MenuStateManager::scrollEffectList(int direction) {
  using MM = MenuMode;
  if (currentMode == MM::InputFxList && !inputEffects.isEmpty()) {
    currentEffectIndex =
        (currentEffectIndex + direction + inputEffects.size()) %
        inputEffects.size();
  } else if (currentMode == MM::TrackFxList) {
    // Use combined effects list for track effect scrolling
    auto combinedEffects = getCombinedTrackEffects();
    if (!combinedEffects.isEmpty()) {
      // Store previous effect index and name
      int prevIndex = currentEffectIndex;
      juce::String prevEffectName = getCurrentEffectName();

      // Update to new effect index
      currentEffectIndex =
          (currentEffectIndex + direction + combinedEffects.size()) %
          combinedEffects.size();

      // Get new effect name
      juce::String newEffectName = getCurrentEffectName();
    }
  }

  // Add notification for owner to update UI
  if (scrollEffectCallback) scrollEffectCallback();
}

void MenuStateManager::scrollEffectParams(int direction) {
  auto effectName = getCurrentEffectName();
  if (effectName.isEmpty()) return;

  bool useInputEffectInfos =
      isInputEffect(effectName) || (currentMode == MenuMode::InputFxEdit ||
                                    currentMode == MenuMode::InputFxParamValue);

  // Use the appropriate effect info map based on whether it's an input effect
  const auto& effectInfos =
      useInputEffectInfos ? inputEffectInfos : trackEffectInfos;

  if (effectInfos.find(effectName) == effectInfos.end()) {
    juce::Logger::writeToLog("Effect not found in effectInfos: " + effectName);
    return;
  }

  const auto& effect = effectInfos.at(effectName);
  int paramCount = static_cast<int>(effect.parameters.size());

  if (paramCount > 0) {
    currentParamIndex =
        (currentParamIndex + direction + paramCount) % paramCount;
  }
}

void MenuStateManager::enterEffectEdit() {
  if (currentMode == MenuMode::InputFxList)
    currentMode = MenuMode::InputFxEdit;
  else if (currentMode == MenuMode::TrackFxList)
    currentMode = MenuMode::TrackFxEdit;

  currentParamIndex = 0;
}

void MenuStateManager::adjustEffectParam(float newNormalizedValue) {
  auto effectName = getCurrentEffectName();
  if (effectName.isEmpty()) return;

  if (currentMode == MenuMode::InputFxEdit ||
      currentMode == MenuMode::InputFxParamValue) {
    auto& p = inputEffectParams[effectName].params;
    p[currentParamIndex] = newNormalizedValue;
    juce::Logger::writeToLog("Updated input effect " + effectName +
                             " parameter " + juce::String(currentParamIndex) +
                             " to " + juce::String(newNormalizedValue));
  } else if (currentMode == MenuMode::TrackFxEdit ||
             currentMode == MenuMode::TrackFxParamValue) {
    // For track mode, check if we're editing a specific track or the master
    if (currentEditingTrackIndex >= 0 &&
        currentEditingTrackIndex < trackSpecificParams.size()) {
      // Track-specific parameter update - no changes needed
      setTrackSpecificParams(currentEditingTrackIndex, effectName,
                             currentParamIndex, newNormalizedValue);
      juce::Logger::writeToLog("Updated track " +
                               juce::String(currentEditingTrackIndex) +
                               " effect " + effectName + " parameter " +
                               juce::String(currentParamIndex) + " to " +
                               juce::String(newNormalizedValue));
    } else {
      // MASTER PARAMETER UPDATE

      // IMPORTANT FIX: Only update tracks that don't have ANY custom parameters
      // for this effect
      for (int i = 0; i < trackSpecificParams.size(); i++) {
        // Skip tracks with custom parameters for this effect
        if (paramsActuallyDifferFromMaster(i, effectName)) {
          juce::Logger::writeToLog(
              "Skipping track adjusteffectparam" + juce::String(i) +
              " for parameter update - has custom parameters");
          continue;
        }

        // If track has effect-specific params but they match master (not truly
        // customized), update them to keep in sync with master
        if (hasTrackSpecificParams(i, effectName)) {
          trackSpecificParams[i][effectName].params[currentParamIndex] =
              newNormalizedValue;
          juce::Logger::writeToLog("Updated track " + juce::String(i) +
                                   " synced parameter " +
                                   juce::String(currentParamIndex) + " to " +
                                   juce::String(newNormalizedValue));
        }
      }

      // Update master track parameters
      auto& p = trackEffectParams[effectName].params;
      p[currentParamIndex] = newNormalizedValue;

      juce::Logger::writeToLog("Updated master track effect " + effectName +
                               " parameter " + juce::String(currentParamIndex) +
                               " to " + juce::String(newNormalizedValue));
    }
  }
}

void MenuStateManager::exitMenu() {
  // Save the current effect index when exiting an effect menu
  if (currentMode == MenuMode::InputFxList) {
    lastInputEffectIndex = currentEffectIndex;
  } else if (currentMode == MenuMode::TrackFxList) {
    lastTrackEffectIndex = currentEffectIndex;
  } else if (currentMode == MenuMode::SettingsCategories) {
    lastCurrentSettingsCategoryIndex = currentSettingsCategoryIndex;
  } else if (currentMode == MenuMode::TrackSettings) {
    lastCurrentTrackSettingIndex = currentTrackSettingIndex;
  }

  // IMPORTANT FIX: Always reset track selection when exiting any menu related
  // to looptracks
  if (currentMode == MenuMode::TrackFxEdit ||
      currentMode == MenuMode::TrackFxParamValue ||
      currentMode == MenuMode::TrackFxList ||
      currentMode == MenuMode::TrackSettings ||
      currentMode == MenuMode::TrackSettingsValue) {
    setCurrentEditingTrack(-1);
  }

  if (currentMode == MenuMode::InputFxEdit ||
      currentMode == MenuMode::TrackFxEdit) {
    // Return to effect list view
    currentMode = (currentMode == MenuMode::InputFxEdit)
                      ? MenuMode::InputFxList
                      : MenuMode::TrackFxList;
  } else if (currentMode == MenuMode::SettingsList) {
    currentMode = MenuMode::SettingsCategories;
  } else {
    // Return to main display
    currentMode = MenuMode::None;
  }
}

void MenuStateManager::enterParameterValueEdit() {
  hasEditStartValue = false;
  editStartEffectName.clear();
  editStartParamIndex = -1;
  editStartTrackIndex = currentEditingTrackIndex;
  editStartSettingID.clear();

  if (currentMode == MenuMode::InputFxEdit) {
    editStartEffectName = getCurrentEffectName();
    editStartParamIndex = currentParamIndex;
    if (editStartEffectName.isNotEmpty() && editStartParamIndex >= 0 &&
        editStartParamIndex < 10) {
      editStartValue = getEffectParams(editStartEffectName, true)
                           .params[editStartParamIndex];
      hasEditStartValue = true;
    }
    currentMode = MenuMode::InputFxParamValue;
  } else if (currentMode == MenuMode::TrackFxEdit) {
    editStartEffectName = getCurrentEffectName();
    editStartParamIndex = currentParamIndex;
    if (editStartEffectName.isNotEmpty() && editStartParamIndex >= 0 &&
        editStartParamIndex < 10) {
      if (currentEditingTrackIndex >= 0 &&
          hasTrackSpecificParams(currentEditingTrackIndex,
                                 editStartEffectName)) {
        editStartValue =
            trackSpecificParams[currentEditingTrackIndex][editStartEffectName]
                .params[editStartParamIndex];
      } else {
        editStartValue = getEffectParams(editStartEffectName, false)
                             .params[editStartParamIndex];
      }
      hasEditStartValue = true;
    }
    currentMode = MenuMode::TrackFxParamValue;
  } else if (currentMode == MenuMode::SettingsList) {
    auto info = getCurrentSettingInfo();
    editStartSettingID = info.parameterID;
    editStartValue = getCurrentSettingValue();
    hasEditStartValue = true;
    currentMode = MenuMode::SettingsValue;
  } else if (currentMode == MenuMode::TrackSettings) {
    auto info = getCurrentSettingInfo();
    editStartSettingID = info.parameterID;
    editStartValue = getCurrentSettingValue();
    hasEditStartValue = true;
    currentMode = MenuMode::TrackSettingsValue;
  }
}

void MenuStateManager::confirmParameterValue() {
  hasEditStartValue = false;
  editStartEffectName.clear();
  editStartSettingID.clear();
  editStartParamIndex = -1;

  if (currentMode == MenuMode::InputFxParamValue)
    currentMode = MenuMode::InputFxEdit;
  else if (currentMode == MenuMode::TrackFxParamValue)
    currentMode = MenuMode::TrackFxEdit;
  else if (currentMode == MenuMode::SettingsValue)
    currentMode = MenuMode::SettingsList;
  else if (currentMode == MenuMode::TrackSettingsValue)
    currentMode = MenuMode::TrackSettings;
}

void MenuStateManager::cancelParameterValue() {
  const bool shouldRestore = hasEditStartValue;
  const float valueToRestore = editStartValue;
  const juce::String effectName = editStartEffectName;
  const int paramIndex = editStartParamIndex;
  const int savedTrackIndex = editStartTrackIndex;

  hasEditStartValue = false;
  editStartEffectName.clear();
  editStartSettingID.clear();
  editStartParamIndex = -1;

  if (currentMode == MenuMode::InputFxParamValue) {
    if (shouldRestore) {
      adjustEffectParam(valueToRestore);
      if (effectParamRestoredCallback && effectName.isNotEmpty() &&
          paramIndex >= 0) {
        effectParamRestoredCallback(effectName, paramIndex, valueToRestore,
                                    true);
      }
    }
    currentMode = MenuMode::InputFxEdit;
  } else if (currentMode == MenuMode::TrackFxParamValue) {
    if (shouldRestore) {
      const int prevTrack = currentEditingTrackIndex;
      currentEditingTrackIndex = savedTrackIndex;
      adjustEffectParam(valueToRestore);
      currentEditingTrackIndex = prevTrack;
      if (effectParamRestoredCallback && effectName.isNotEmpty() &&
          paramIndex >= 0) {
        effectParamRestoredCallback(effectName, paramIndex, valueToRestore,
                                    false);
      }
    }
    currentMode = MenuMode::TrackFxEdit;
  } else if (currentMode == MenuMode::SettingsValue) {
    if (shouldRestore) adjustSettingValue(valueToRestore);
    currentMode = MenuMode::SettingsList;
  } else if (currentMode == MenuMode::TrackSettingsValue) {
    if (shouldRestore) {
      const int prevTrack = currentEditingTrackIndex;
      currentEditingTrackIndex = savedTrackIndex;
      adjustTrackSettingValue(valueToRestore);
      currentEditingTrackIndex = prevTrack;
    }
    currentMode = MenuMode::TrackSettings;
  }
}

float MenuStateManager::normalizedToActualValue(
    float normalizedValue, const SettingInfo& paramInfo) const {
  switch (paramInfo.type) {
    case ParamType::Float:
      return paramInfo.minValue +
             normalizedValue * (paramInfo.maxValue - paramInfo.minValue);

    case ParamType::Int: {
      int steps = static_cast<int>((paramInfo.maxValue - paramInfo.minValue) /
                                       paramInfo.stepValue +
                                   0.5f);
      int step = static_cast<int>(normalizedValue * steps + 0.5f);
      return paramInfo.minValue + step * paramInfo.stepValue;
    }

    case ParamType::Enum: {
      // For enums, pass through the direct index value
      if (paramInfo.enumValues.isEmpty()) return 0.0f;

      return normalizedValue;  // Pass the index directly
    }

    case ParamType::Boolean:
      return normalizedValue >= 0.5f ? 1.0f : 0.0f;

    default:
      return normalizedValue;
  }
}

float MenuStateManager::actualToNormalizedValue(
    float actualValue, const SettingInfo& paramInfo) const {
  switch (paramInfo.type) {
    case ParamType::Float: {
      if (std::abs(paramInfo.maxValue - paramInfo.minValue) < 0.00001f)
        return 0.5f;
      return (actualValue - paramInfo.minValue) /
             (paramInfo.maxValue - paramInfo.minValue);
    }

    case ParamType::Int: {
      int steps = static_cast<int>((paramInfo.maxValue - paramInfo.minValue) /
                                       paramInfo.stepValue +
                                   0.5f);
      if (steps <= 0) return 0.5f;
      int step = static_cast<int>(
          (actualValue - paramInfo.minValue) / paramInfo.stepValue + 0.5f);
      return static_cast<float>(step) / static_cast<float>(steps);
    }

    case ParamType::Enum: {
      // For enums, pass through the direct index value
      if (paramInfo.enumValues.isEmpty()) return 0.0f;

      return actualValue;  // Pass the index directly
    }

    case ParamType::Boolean:
      return actualValue >= 0.5f ? 1.0f : 0.0f;

    default:
      return actualValue;
  }
}

juce::String MenuStateManager::getFormattedParamValue(
    const ParameterInfo& paramInfo, float normalizedValue) const {
  float actualValue = normalizedToActualValue(normalizedValue, paramInfo);

  switch (paramInfo.type) {
    case ParamType::Float:
      return juce::String(actualValue, 2) +
             (paramInfo.unit.isEmpty() ? "" : " " + paramInfo.unit);

    case ParamType::Int:
      return juce::String(static_cast<int>(actualValue)) +
             (paramInfo.unit.isEmpty() ? "" : " " + paramInfo.unit);

    case ParamType::Enum: {
      // For enums, normalizedValue is a direct index
      int index = static_cast<int>(
          normalizedValue);  // * (paramInfo.enumValues.size() - 1) + 0.5f);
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

float MenuStateManager::getCurrentParamActualValue() const {
  auto effectName = getCurrentEffectName();
  if (effectName.isEmpty()) return 0.0f;

  ParameterInfo paramInfo = getCurrentParameterInfo();
  if (paramInfo.label.isEmpty()) return 0.0f;

  float normalizedValue = 0.5f;

  if (currentMode == MenuMode::InputFxEdit ||
      currentMode == MenuMode::InputFxParamValue) {
    if (inputEffectParams.find(effectName) != inputEffectParams.end())
      normalizedValue =
          inputEffectParams.at(effectName).params[currentParamIndex];
  } else if (currentMode == MenuMode::TrackFxEdit ||
             currentMode == MenuMode::TrackFxParamValue) {
    if (trackEffectParams.find(effectName) != trackEffectParams.end())
      normalizedValue =
          trackEffectParams.at(effectName).params[currentParamIndex];
  }

  return normalizedToActualValue(normalizedValue, paramInfo);
}

bool MenuStateManager::effectHasMainParameter(const juce::String& effectName,
                                              bool isInputFx) const {
  // If we're forcing input FX mode, or we're in track mode but the effect is an
  // input effect
  bool useInputEffectInfos =
      isInputFx || (!isInputFx && isInputEffect(effectName));

  const auto& effectInfos =
      useInputEffectInfos ? inputEffectInfos : trackEffectInfos;

  if (effectInfos.find(effectName) == effectInfos.end()) return false;

  const auto& effect = effectInfos.at(effectName);

  for (const auto& param : effect.parameters) {
    if (param.isMain) return true;
  }

  return false;
}

int MenuStateManager::getMainParameterIndex(const juce::String& effectName,
                                            bool isInputFx) const {
  // If we're forcing input FX mode, or we're in track mode but the effect is an
  // input effect
  bool useInputEffectInfos =
      isInputFx || (!isInputFx && isInputEffect(effectName));

  const auto& effectInfos =
      useInputEffectInfos ? inputEffectInfos : trackEffectInfos;

  if (effectInfos.find(effectName) == effectInfos.end()) return -1;

  const auto& effect = effectInfos.at(effectName);

  for (size_t i = 0; i < effect.parameters.size(); ++i) {
    if (effect.parameters[i].isMain) return static_cast<int>(i);
  }

  return -1;
}

float MenuStateManager::getEffectMainParamValue(const juce::String& effectName,
                                                bool isInputFx) const {
  int mainIndex = getMainParameterIndex(effectName, isInputFx);
  if (mainIndex < 0) return 0.5f;

  if (isInputFx || currentEditingTrackIndex < 0) {
    // Use the current implementation for input effects or when no specific
    // track is selected
    const auto& paramMaps = isInputFx ? inputEffectParams : trackEffectParams;

    if (paramMaps.find(effectName) == paramMaps.end()) return 0.5f;

    return paramMaps.at(effectName).params[mainIndex];
  } else {
    // Get the value for the specific track's parameters
    if (currentEditingTrackIndex >= 0 &&
        currentEditingTrackIndex < trackSpecificParams.size() &&
        trackSpecificParams[currentEditingTrackIndex].find(effectName) !=
            trackSpecificParams[currentEditingTrackIndex].end()) {
      return trackSpecificParams[currentEditingTrackIndex]
          .at(effectName)
          .params[mainIndex];
    }
  }

  return 0.5f;  // Default fallback value
}

void MenuStateManager::setEffectMainParamValue(const juce::String& effectName,
                                               bool isInputFx,
                                               float normalizedValue) {
  int mainIndex = getMainParameterIndex(effectName, isInputFx);
  if (mainIndex < 0) return;

  if (isInputFx || currentEditingTrackIndex < 0) {
    // Use the current implementation for input effects or when no specific
    // track is selected
    auto& paramMaps = isInputFx ? inputEffectParams : trackEffectParams;

    if (paramMaps.find(effectName) == paramMaps.end()) return;

    // If it's not an input effect, update all specific tracks as well
    if (!isInputFx) {
      for (int i = 0; i < trackSpecificParams.size(); ++i) {
        // IMPORTANT FIX: Skip tracks that have ANY custom parameters for this
        // effect
        if (paramsActuallyDifferFromMaster(i, effectName)) {
          continue;
        }
        setTrackSpecificParams(i, effectName, mainIndex, normalizedValue);
      }
    }

    paramMaps[effectName].params[mainIndex] = normalizedValue;
  } else {
    // Update only the specific track's parameters
    setTrackSpecificParams(currentEditingTrackIndex, effectName, mainIndex,
                           normalizedValue);
  }
}

void MenuStateManager::clearTrackSelection() {
  selectedTrackIndices.clear();
  juce::Logger::writeToLog("Track selection cleared");
}

void MenuStateManager::setSelectedTracks(const std::vector<int>& trackIndices) {
  selectedTrackIndices = trackIndices;

  // Log for debugging
  juce::String logMessage = "Selected tracks: ";
  for (auto index : trackIndices) {
    logMessage += juce::String(index) + " ";
  }
  juce::Logger::writeToLog(logMessage);
}

juce::StringArray MenuStateManager::getCombinedTrackEffects() const {
  // Create a combined list of all effects for track use
  juce::StringArray combined;

  // First add all native track effects
  combined.addArray(trackEffects);

  // Then add all input effects (they can be used on tracks too)
  combined.addArray(inputEffects);

  return combined;
}

bool MenuStateManager::isInputEffect(const juce::String& effectName) const {
  return inputEffects.contains(effectName);
}

bool MenuStateManager::isTrackNativeEffect(
    const juce::String& effectName) const {
  return trackEffects.contains(effectName);
}

MenuStateManager::EffectInfo MenuStateManager::getEffectInfo(
    const juce::String& effectName) const {
  // First check if it's a track effect
  if (trackEffectInfos.find(effectName) != trackEffectInfos.end())
    return trackEffectInfos.at(effectName);

  // If not, check if it's an input effect
  if (inputEffectInfos.find(effectName) != inputEffectInfos.end())
    return inputEffectInfos.at(effectName);

  // Return empty effect info if not found
  return EffectInfo();
}

const MenuStateManager::EffectParams& MenuStateManager::getEffectParams(
    const juce::String& effectName, bool forceInputParams) const {
  static EffectParams emptyParams;  // Fallback for invalid effects

  if (forceInputParams) {
    if (inputEffectParams.find(effectName) != inputEffectParams.end()) {
      // juce::Logger::writeToLog("Using input effect parameters for effect " +
      // effectName);
      return inputEffectParams.at(effectName);
    }
  } else {
    // if (trackEffectParams.find(effectName) != trackEffectParams.end())
    //     return trackEffectParams.at(effectName);

    // If viewing a specific track (not master) and we have parameters for this
    // track
    if (currentEditingTrackIndex >= 0 &&
        currentEditingTrackIndex < trackSpecificParams.size() &&
        trackSpecificParams[currentEditingTrackIndex].find(effectName) !=
            trackSpecificParams[currentEditingTrackIndex].end()) {
      // juce::Logger::writeToLog("Using track-specific parameters for effect "
      // + effectName);
      return trackSpecificParams[currentEditingTrackIndex].at(effectName);
    } else {
      // Otherwise use master track parameters
      if (trackEffectParams.find(effectName) != trackEffectParams.end()) {
        // juce::Logger::writeToLog("Using master track parameters for effect "
        // + effectName);
        return trackEffectParams.at(effectName);
      }
    }
  }

  return emptyParams;
}

// Update getEffectParamsMutable to use track params for ALL effects in track
// mode:
MenuStateManager::EffectParams& MenuStateManager::getEffectParamsMutable(
    const juce::String& effectName, bool forceInputParams) {
  static EffectParams emptyParams;  // Fallback for invalid effects

  if (forceInputParams) {  //  || isInputEffect(effectName)) {
    // When explicitly requested input params, use input effects params
    return inputEffectParams[effectName];
  } else {
    // Otherwise use track effect params for all effects when in track mode
    // This ensures we store parameter values for input effects used as track
    // effects return trackEffectParams[effectName];

    // If editing a specific track (not master) and we have parameters for this
    // track
    if (currentEditingTrackIndex >= 0 &&
        currentEditingTrackIndex < trackSpecificParams.size() &&
        trackSpecificParams[currentEditingTrackIndex].find(effectName) !=
            trackSpecificParams[currentEditingTrackIndex].end()) {
      return trackSpecificParams[currentEditingTrackIndex][effectName];
    } else {
      // Otherwise use master track parameters
      return trackEffectParams[effectName];
    }
  }
}

void MenuStateManager::setCurrentEditingTrack(int trackIndex) {
  if (currentEditingTrackIndex == trackIndex) trackIndex = -1;
  currentEditingTrackIndex = trackIndex;
  juce::Logger::writeToLog("Setting current editing track to: " +
                           juce::String(trackIndex));
}

int MenuStateManager::getCurrentEditingTrack() const {
  return currentEditingTrackIndex;
}

bool MenuStateManager::hasTrackSpecificParams(
    int trackIndex, const juce::String& effectName) const {
  if (trackIndex < 0 || trackIndex >= trackSpecificParams.size()) return false;

  return trackSpecificParams[trackIndex].find(effectName) !=
         trackSpecificParams[trackIndex].end();
}

void MenuStateManager::resetTrackToMaster(int trackIndex,
                                          const juce::String& effectName) {
  if (trackIndex < 0 || trackIndex >= trackSpecificParams.size()) return;

  // If we have track-specific params, remove them
  if (trackSpecificParams[trackIndex].find(effectName) !=
      trackSpecificParams[trackIndex].end()) {
    trackSpecificParams[trackIndex].erase(effectName);
    juce::Logger::writeToLog("Reset track " + juce::String(trackIndex) +
                             " effect " + effectName + " to master values");
  }
}

void MenuStateManager::initializeTrackParamsForInputEffects() {
  // This function creates copies of input effect parameters for use in track
  // context
  for (auto& effectName : inputEffects) {
    // Copy to master track parameters, and all looptracks
    for (int i = -1; i < numTracks; ++i) {
      copyInputEffectParamsToTrack(effectName, i);
    }
  }
}

void MenuStateManager::copyInputEffectParamsToTrack(
    const juce::String& effectName, int trackIndex) {
  // Only proceed if it's an input effect
  if (!isInputEffect(effectName)) return;

  // Check if we have input parameters for this effect
  if (inputEffectParams.find(effectName) == inputEffectParams.end()) return;

  // Create a deep copy of the input effect parameters
  EffectParams copiedParams = inputEffectParams[effectName];

  // Either copy to master track params or track-specific params
  if (trackIndex < 0) {
    // Copy to master track parameters
    trackEffectParams[effectName] = copiedParams;
    juce::Logger::writeToLog("Copied input effect " + effectName +
                             " params to master track");
  } else if (trackIndex >= 0 && trackIndex < trackSpecificParams.size()) {
    // Copy to track-specific parameters
    trackSpecificParams[trackIndex][effectName] = copiedParams;
    juce::Logger::writeToLog("Copied input effect " + effectName +
                             " params to track " + juce::String(trackIndex));
  }
}

void MenuStateManager::setTrackSpecificParams(int trackIndex,
                                              const juce::String& effectName,
                                              int paramIndex,
                                              float normalizedValue) {
  if (trackIndex < 0 || trackIndex >= trackSpecificParams.size()) return;

  // If this track doesn't have specific parameters for this effect yet,
  // copy the master parameters first
  if (trackSpecificParams[trackIndex].find(effectName) ==
      trackSpecificParams[trackIndex].end()) {
    if (trackEffectParams.find(effectName) != trackEffectParams.end()) {
      trackSpecificParams[trackIndex][effectName] =
          trackEffectParams[effectName];
    } else {
      // Initialize with default values if no master params exist
      EffectParams defaultParams;
      for (int i = 0; i < 10; ++i) {
        defaultParams.params[i] = 0.5f;  // Middle position default
      }
      trackSpecificParams[trackIndex][effectName] = defaultParams;
    }
  }

  // Now set the specific parameter
  if (paramIndex >= 0 && paramIndex < 10) {  // Assuming max 10 parameters
    trackSpecificParams[trackIndex][effectName].params[paramIndex] =
        normalizedValue;
    juce::Logger::writeToLog("Set track " + juce::String(trackIndex) +
                             " specific parameter for " + effectName +
                             " param " + juce::String(paramIndex) + " to " +
                             juce::String(normalizedValue));
  }
}

bool MenuStateManager::paramsActuallyDifferFromMaster(
    int trackIndex, const juce::String& effectName) const {
  if (!hasTrackSpecificParams(trackIndex, effectName)) return false;

  // Ensure effect exists in both maps
  auto masterIt = trackEffectParams.find(effectName);
  if (masterIt == trackEffectParams.end()) {
    // This can happen for input-only effects that are somehow queried as track
    // effects juce::Logger::writeToLog("Warning: paramsActuallyDifferFromMaster
    // called for " + effectName + " which is not in trackEffectParams");
    return false;
  }

  const auto& masterParams = masterIt->second;
  const auto& trackParams = trackSpecificParams[trackIndex].at(effectName);
  const auto& effectInfo = getEffectInfo(effectName);
  int paramCount = juce::jmin(10, (int)effectInfo.parameters.size());

  for (int p = 0; p < paramCount; ++p) {
    if (std::abs(trackParams.params[p] - masterParams.params[p]) > 0.001f)
      return true;
  }

  return false;  // Parameters are effectively identical to master
}

bool MenuStateManager::isTrackParamSyncedWithMaster(
    int trackIndex, const juce::String& effectName, int paramIndex) const {
  if (trackIndex < 0 || trackIndex >= trackSpecificParams.size())
    return true;  // Default to true if invalid track

  // If the track doesn't have specific parameters, it's synced by definition
  if (!hasTrackSpecificParams(trackIndex, effectName)) return true;

  // Ensure both track and master have this effect's parameters
  if (trackEffectParams.find(effectName) == trackEffectParams.end() ||
      trackSpecificParams[trackIndex].find(effectName) ==
          trackSpecificParams[trackIndex].end())
    return true;  // Default to true if one doesn't exist

  const auto& masterParams = trackEffectParams.at(effectName);
  const auto& trackParams = trackSpecificParams[trackIndex].at(effectName);

  // Check if the specific parameter matches between track and master
  if (paramIndex >= 0 && paramIndex < 10) {
    return std::abs(trackParams.params[paramIndex] -
                    masterParams.params[paramIndex]) < 0.001f;
  }

  return true;
}

//======================================================================
void MenuStateManager::initializeSettingsFile() {
  juce::Logger::writeToLog(
      "MenuStateManager: Initializing menu settings file paths...");

  // First try to load from binary resources (most reliable)
  auto* menuJsonData = BinaryData::menu_json;
  int menuJsonSize = BinaryData::menu_jsonSize;

  if (menuJsonData != nullptr && menuJsonSize > 0) {
    juce::Logger::writeToLog("Loading menu.json from embedded binary data");
    juce::String jsonContent(
        juce::CharPointer_UTF8(menuJsonData),
        juce::CharPointer_UTF8(menuJsonData + menuJsonSize));

    bool loaded = loadSettingsFromJSON(jsonContent);
    if (loaded) {
      juce::Logger::writeToLog(
          "Successfully loaded settings from embedded JSON");
      return;
    }
  }

  // If binary data failed, try loading from file system like effects.json
  // Use similar platform-specific code as in initializeEffectsFile()
  // ...
}

bool MenuStateManager::loadSettingsFromJSON(const juce::String& jsonData) {
  juce::Logger::writeToLog("Parsing menu JSON data...");

  auto jsonVar = juce::JSON::parse(jsonData);

  // Check if parsing succeeded
  if (jsonVar.isVoid()) {
    juce::Logger::writeToLog("ERROR: Failed to parse JSON data");
    return false;
  }

  if (!jsonVar.hasProperty("menu")) {
    juce::Logger::writeToLog("ERROR: JSON missing 'menu' property");
    return false;
  }

  if (!jsonVar.hasProperty("track")) {
    juce::Logger::writeToLog("ERROR: JSON missing 'track' property");
    return false;
  }

  // Clear existing data
  settingsCategories.clear();
  trackSettings.clear();
  settingsValues.clear();
  masterTrackSettings.clear();
  trackSpecificSettings.clear();
  trackSpecificSettings.resize(numTracks);

  // Parse settings categories and options
  auto menuObj = jsonVar["menu"];
  if (auto* categoryObj = menuObj.getDynamicObject()) {
    for (auto& prop : categoryObj->getProperties()) {
      SettingsCategory category;
      auto categoryValue = prop.value;

      category.key = categoryValue["key"].toString();
      category.label = categoryValue["label"].toString();

      auto settingsArray = categoryValue["settings"];
      for (int i = 0; i < settingsArray.size(); ++i) {
        auto settingJson = settingsArray[i];
        SettingInfo settingInfo = parseSettingFromJSON(settingJson);
        category.settings.push_back(settingInfo);

        // Initialize with default value
        settingsValues[settingInfo.parameterID] =
            actualToNormalizedValue(settingInfo.defaultValue, settingInfo);
      }

      settingsCategories.push_back(category);
      juce::Logger::writeToLog("Added settings category: " + category.label);
    }
  }

  // Parse track settings
  auto trackSettingsArray = jsonVar["track"];
  for (int i = 0; i < trackSettingsArray.size(); ++i) {
    auto settingJson = trackSettingsArray[i];
    SettingInfo settingInfo = parseSettingFromJSON(settingJson);
    trackSettings.push_back(settingInfo);

    // Initialize master track settings with defaults
    float normalizedDefault =
        actualToNormalizedValue(settingInfo.defaultValue, settingInfo);
    masterTrackSettings[settingInfo.parameterID] = normalizedDefault;

    // Initialize all tracks with the same defaults
    for (auto& trackSetting : trackSpecificSettings) {
      trackSetting[settingInfo.parameterID] = normalizedDefault;
    }
  }

  juce::Logger::writeToLog("Successfully loaded settings from menu JSON");
  return true;
}

MenuStateManager::SettingInfo MenuStateManager::parseSettingFromJSON(
    const juce::var& settingJson) {
  SettingInfo info;

  info.label = settingJson["label"].toString();
  info.parameterID = settingJson["parameterID"].toString();

  auto type = settingJson["type"].toString();
  if (type == "float")
    info.type = ParamType::Float;
  else if (type == "int" || type == "integer")
    info.type = ParamType::Int;
  else if (type == "enum")
    info.type = ParamType::Enum;
  else if (type == "bool" || type == "boolean")
    info.type = ParamType::Boolean;

  if (settingJson.hasProperty("range")) {
    auto range = settingJson["range"];
    info.minValue = static_cast<float>(range["min"]);
    info.maxValue = static_cast<float>(range["max"]);
    info.stepValue = static_cast<float>(range["step"]);
  }

  if (settingJson.hasProperty("values") && info.type == ParamType::Enum) {
    auto values = settingJson["values"];
    for (int i = 0; i < values.size(); ++i)
      info.enumValues.add(values[i].toString());
  }

  if (settingJson.hasProperty("unit"))
    info.unit = settingJson["unit"].toString();

  if (settingJson.hasProperty("default")) {
    if (info.type == ParamType::Enum) {
      auto defaultStr = settingJson["default"].toString();
      int index = info.enumValues.indexOf(defaultStr);
      if (index >= 0) info.defaultValue = static_cast<float>(index);
    } else {
      info.defaultValue = static_cast<float>(settingJson["default"]);
    }
  }

  if (settingJson.hasProperty("description"))
    info.description = settingJson["description"].toString();

  return info;
}

juce::String MenuStateManager::getFormattedSettingValue(
    const SettingInfo& paramInfo, float normalizedValue) const {
  float actualValue = normalizedToActualValue(normalizedValue, paramInfo);

  switch (paramInfo.type) {
    case ParamType::Float:
      return juce::String(actualValue, 2) +
             (paramInfo.unit.isEmpty() ? "" : " " + paramInfo.unit);

    case ParamType::Int:
      return juce::String(static_cast<int>(actualValue)) +
             (paramInfo.unit.isEmpty() ? "" : " " + paramInfo.unit);

    case ParamType::Enum: {
      // For enums, normalizedValue is a direct index
      int index = static_cast<int>(
          normalizedValue);  //  * (paramInfo.enumValues.size() - 1) + 0.5f);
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

// Settings navigation methods
void MenuStateManager::scrollSettingsCategories(int direction) {
  if (!settingsCategories.empty()) {
    currentSettingsCategoryIndex =
        (currentSettingsCategoryIndex + direction +
         static_cast<int>(settingsCategories.size())) %
        static_cast<int>(settingsCategories.size());
  }

  // Call callback to update UI
  if (scrollEffectCallback) scrollEffectCallback();
}

void MenuStateManager::enterSettingsCategory() {
  if (currentMode == MenuMode::SettingsCategories) {
    currentMode = MenuMode::SettingsList;
    currentSettingsIndex = 0;
  }
}

void MenuStateManager::scrollSettingsList(int direction) {
  if (currentSettingsCategoryIndex >= 0 &&
      currentSettingsCategoryIndex < settingsCategories.size()) {
    const auto& category = settingsCategories[currentSettingsCategoryIndex];
    if (!category.settings.empty()) {
      currentSettingsIndex = (currentSettingsIndex + direction +
                              static_cast<int>(category.settings.size())) %
                             static_cast<int>(category.settings.size());
    }
  }

  // Call callback to update UI
  if (scrollEffectCallback) scrollEffectCallback();
}

// void MenuStateManager::enterSettingValue()
// {
//     if (currentMode == MenuMode::SettingsList)
//         currentMode = MenuMode::SettingsValue;
// }

void MenuStateManager::adjustSettingValue(float newNormalizedValue) {
  if (currentSettingsCategoryIndex >= 0 &&
      currentSettingsCategoryIndex < settingsCategories.size()) {
    const auto& category = settingsCategories[currentSettingsCategoryIndex];
    if (currentSettingsIndex >= 0 &&
        currentSettingsIndex < category.settings.size()) {
      const auto& setting = category.settings[currentSettingsIndex];
      settingsValues[setting.parameterID] = newNormalizedValue;

      // Call callback if set to notify MainComponent about the change
      if (settingValueChangedCallback)
        settingValueChangedCallback(setting.parameterID, newNormalizedValue);

      juce::Logger::writeToLog("Updated setting " + setting.parameterID +
                               " to " + juce::String(newNormalizedValue));
    }
  }
}

// void MenuStateManager::exitSettingsMenu()
// {
//     if (currentMode == MenuMode::SettingsValue)
//         currentMode = MenuMode::SettingsList;
//     else if (currentMode == MenuMode::SettingsList)
//         currentMode = MenuMode::SettingsCategories;
//     else if (currentMode == MenuMode::SettingsCategories)
//         currentMode = MenuMode::None;
// }

// Track settings methods
void MenuStateManager::scrollTrackSettings(int direction) {
  if (!trackSettings.empty()) {
    currentTrackSettingIndex = (currentTrackSettingIndex + direction +
                                static_cast<int>(trackSettings.size())) %
                               static_cast<int>(trackSettings.size());
  }

  // Call callback to update UI
  if (scrollEffectCallback) scrollEffectCallback();
}

// void MenuStateManager::enterTrackSetting()
// {
//     if (currentMode == MenuMode::TrackSettings)
//         currentMode = MenuMode::TrackSettingsValue;
// }

void MenuStateManager::adjustTrackSettingValue(float newNormalizedValue) {
  if (currentTrackSettingIndex >= 0 &&
      currentTrackSettingIndex < trackSettings.size()) {
    const auto& setting = trackSettings[currentTrackSettingIndex];
    DBG("Track" + juce::String(currentEditingTrackIndex) +
        "Adjusting track setting: " + setting.parameterID + " to " +
        juce::String(newNormalizedValue));
    DBG("Track" + juce::String(currentEditingTrackIndex) +
        (currentEditingTrackIndex >= 0 ? " is editing a track"
                                       : " is not editing a track") +
        (currentEditingTrackIndex < trackSpecificSettings.size()
             ? " and has track-specific settings"
             : " and has no track-specific settings") +
        "length: " + juce::String(trackSpecificSettings.size()));
    // Check if we're editing a specific track or master
    if (currentEditingTrackIndex >= 0 &&
        currentEditingTrackIndex < trackSpecificSettings.size()) {
      // Update track-specific setting
      trackSpecificSettings[currentEditingTrackIndex][setting.parameterID] =
          newNormalizedValue;

      // Call callback if set to notify MainComponent about the change
      if (settingValueChangedCallback)
        settingValueChangedCallback(setting.parameterID, newNormalizedValue);

      juce::Logger::writeToLog("Updated track " +
                               juce::String(currentEditingTrackIndex) +
                               " setting " + setting.parameterID + " to " +
                               juce::String(newNormalizedValue));
    } else {
      // Update all tracks that don't have custom settings (or whose value
      // matches master)
      for (int i = 0; i < trackSpecificSettings.size(); ++i) {
        // Only skip tracks that actually differ from master (i.e., truly
        // customized)
        if (settingActuallyDiffersFromMaster(i, setting.parameterID)) continue;

        // Update tracks that are not customized or whose value matches master
        trackSpecificSettings[i][setting.parameterID] = newNormalizedValue;
      }

      // Update master track setting
      masterTrackSettings[setting.parameterID] = newNormalizedValue;

      // Call callback if set to notify MainComponent about the change
      if (settingValueChangedCallback)
        settingValueChangedCallback(setting.parameterID, newNormalizedValue);

      juce::Logger::writeToLog("Updated master track setting " +
                               setting.parameterID + " to " +
                               juce::String(newNormalizedValue));
    }
  }
}

// void MenuStateManager::exitTrackSettingsMenu()
// {
//     if (currentMode == MenuMode::TrackSettingsValue)
//         currentMode = MenuMode::TrackSettings;
//     else if (currentMode == MenuMode::TrackSettings)
//         currentMode = MenuMode::None;
// }

float MenuStateManager::getSettingValue(const juce::String& parameterID) const {
  if (settingsValues.find(parameterID) != settingsValues.end())
    return settingsValues.at(parameterID);

  return 0.5f;  // Default if not found
}

void MenuStateManager::setSettingValue(const juce::String& parameterID,
                                       float normalizedValue) {
  settingsValues[parameterID] = normalizedValue;
}

MenuStateManager::SettingInfo MenuStateManager::getCurrentSettingInfo() const {
  // If in track settings menu, use the selected track setting
  if (currentMode == MenuMode::TrackSettings ||
      currentMode == MenuMode::TrackSettingsValue) {
    if (currentTrackSettingIndex >= 0 &&
        currentTrackSettingIndex < (int)trackSettings.size())
      return trackSettings[currentTrackSettingIndex];
  }
  // Otherwise, use the selected general setting from settingsCategories
  if (currentSettingsCategoryIndex >= 0 &&
      currentSettingsCategoryIndex < (int)settingsCategories.size()) {
    const auto& cat = settingsCategories[currentSettingsCategoryIndex];
    if (currentSettingsIndex >= 0 &&
        currentSettingsIndex < (int)cat.settings.size())
      return cat.settings[currentSettingsIndex];
  }
  // Fallback
  return SettingInfo{};
}

float MenuStateManager::getCurrentSettingValue() const {
  // Get the current setting info
  const auto& settingInfo = getCurrentSettingInfo();
  const juce::String& paramID = settingInfo.parameterID;

  // If in track settings menu, check for per-track override
  if (currentMode == MenuMode::TrackSettings ||
      currentMode == MenuMode::TrackSettingsValue) {
    int trackIdx = getCurrentEditingTrackForSettings();
    if (trackIdx >= 0 && trackIdx < (int)trackSpecificSettings.size()) {
      auto it = trackSpecificSettings[trackIdx].find(paramID);
      if (it != trackSpecificSettings[trackIdx].end()) return it->second;
    }
    // Fallback to master
    auto mit = masterTrackSettings.find(paramID);
    if (mit != masterTrackSettings.end()) return mit->second;
  } else {
    // General/global settings: use settingsValues map
    auto it = settingsValues.find(paramID);
    if (it != settingsValues.end()) return it->second;
  }
  // Default fallback
  return 0.5f;
}

float MenuStateManager::getTrackSettingValue(
    int trackIndex, const juce::String& parameterID) const {
  // If in track settings menu and a specific track is selected, use that
  // int idx = (currentMode == MenuMode::TrackSettings || currentMode ==
  // MenuMode::TrackSettingsValue)
  //             ? currentEditingTrackIndex : trackIndex;
  if (trackIndex >= 0 && trackIndex < trackSpecificSettings.size() &&
      hasTrackSpecificSetting(trackIndex, parameterID)) {
    auto it = trackSpecificSettings[trackIndex].find(parameterID);
    if (it != trackSpecificSettings[trackIndex].end()) return it->second;
    return 0.5f;  // Default value if parameterID is not found
  }
  // Otherwise return master setting
  if (masterTrackSettings.find(parameterID) != masterTrackSettings.end())
    return masterTrackSettings.at(parameterID);
  return 0.5f;
}

void MenuStateManager::setTrackSettingValue(int trackIndex,
                                            const juce::String& parameterID,
                                            float normalizedValue) {
  DBG("test 1 s " + juce::String(trackSpecificSettings.size()) +
      " trackIndex: " + juce::String(trackIndex) +
      " parameterID: " + parameterID + "b " +
      (trackIndex >= trackSpecificSettings.size() ? "true" : "false"));
  if (trackIndex != -1 && trackIndex >= trackSpecificSettings.size()) return;
  DBG("test 2 v " + juce::String(normalizedValue) + " trackIndex: " +
      juce::String(trackIndex) + " parameterID: " + parameterID);

  if (trackIndex >= 0) {
    // If this track doesn't have specific settings for this parameter yet,
    // copy the master settings first
    if (trackSpecificSettings[trackIndex].find(parameterID) ==
        trackSpecificSettings[trackIndex].end()) {
      if (masterTrackSettings.find(parameterID) != masterTrackSettings.end()) {
        trackSpecificSettings[trackIndex][parameterID] =
            masterTrackSettings[parameterID];
      } else {
        // Initialize with default value if no master settings exist
        trackSpecificSettings[trackIndex][parameterID] =
            0.5f;  // Middle position default
      }
    }

    // Now set the specific setting
    if (trackIndex >= 0 && trackIndex < numTracks) {
      trackSpecificSettings[trackIndex][parameterID] = normalizedValue;
    }
    juce::Logger::writeToLog("Set track " + juce::String(trackIndex) +
                             " specific setting for " + parameterID + " to " +
                             juce::String(normalizedValue));
  } else {
    masterTrackSettings[parameterID] = normalizedValue;
    DBG("Test master" + juce::String(normalizedValue));
    // Now set the specific setting
    for (int i = 0; i < numTracks; ++i) {
      trackSpecificSettings[i][parameterID] = normalizedValue;
    }
  }
}

bool MenuStateManager::hasTrackSpecificSetting(
    int trackIndex, const juce::String& parameterID) const {
  if (trackIndex < 0 || trackIndex >= trackSpecificSettings.size())
    return false;

  auto& trackSettings = trackSpecificSettings[trackIndex];
  return trackSettings.find(parameterID) != trackSettings.end() &&
         (masterTrackSettings.find(parameterID) == masterTrackSettings.end() ||
          std::abs(trackSettings.at(parameterID) -
                   masterTrackSettings.at(parameterID)) > 0.001f);
}

void MenuStateManager::resetTrackSettingToMaster(
    int trackIndex, const juce::String& parameterID) {
  if (trackIndex < 0 || trackIndex >= trackSpecificSettings.size()) return;

  // If we have a master setting for this parameterID, copy it to the track
  if (masterTrackSettings.find(parameterID) != masterTrackSettings.end()) {
    trackSpecificSettings[trackIndex][parameterID] =
        masterTrackSettings[parameterID];
    juce::Logger::writeToLog("Reset track " + juce::String(trackIndex) +
                             " setting " + parameterID + " to master value");
  }
  // Otherwise remove the track-specific setting
  else if (trackSpecificSettings[trackIndex].find(parameterID) !=
           trackSpecificSettings[trackIndex].end()) {
    trackSpecificSettings[trackIndex].erase(parameterID);
  }
}

void MenuStateManager::setCurrentEditingTrackForSettings(int trackIndex) {
  // Use a separate variable if you want to distinguish from FX editing
  if (currentEditingTrackIndex == trackIndex) trackIndex = -1;
  currentEditingTrackIndex = trackIndex;
  juce::Logger::writeToLog("Track settings: editing track set to " +
                           juce::String(currentEditingTrackIndex));
}

int MenuStateManager::getCurrentEditingTrackForSettings() const {
  return currentEditingTrackIndex;
}

bool MenuStateManager::settingActuallyDiffersFromMaster(
    int trackIndex, const juce::String& parameterID) const {
  if (!hasTrackSpecificSetting(trackIndex, parameterID)) return false;

  if (masterTrackSettings.find(parameterID) == masterTrackSettings.end())
    return false;

  float masterValue = masterTrackSettings.at(parameterID);
  float trackValue = trackSpecificSettings[trackIndex].at(parameterID);

  return std::abs(trackValue - masterValue) > 0.001f;
}

juce::String MenuStateManager::getCurrentSettingName() const {
  if (currentMode == MenuMode::TrackSettings ||
      currentMode == MenuMode::TrackSettingsValue) {
    if (currentTrackSettingIndex >= 0 &&
        currentTrackSettingIndex < trackSettings.size())
      return trackSettings[currentTrackSettingIndex].parameterID;
  }
  return "";
}