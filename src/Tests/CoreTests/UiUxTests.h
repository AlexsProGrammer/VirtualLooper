#pragma once

#include <set>

#include "../../UI/AdvancedAudioVisualizerComponent.h"
#include "../../UI/MenuStateManager.h"
#include "../../UI/Theme.h"
#include "../TestSuite.h"

class UiUxTests : public TestSuite {
 public:
  UiUxTests() : TestSuite("UiUxTests") {
    registerTest("CancelRestoresGeneralSetting",
                 [this]() { testCancelRestoresGeneralSetting(); });
    registerTest("CancelRestoresTrackSetting",
                 [this]() { testCancelRestoresTrackSetting(); });
    registerTest("CancelRestoresEffectParams",
                 [this]() { testCancelRestoresEffectParams(); });
    registerTest("ConfirmKeepsNewValue",
                 [this]() { testConfirmKeepsNewValue(); });
    registerTest("MenuJsonEntriesHaveHandlers",
                 [this]() { testMenuJsonEntriesHaveHandlers(); });
    registerTest("TrackVisualStatesComplete",
                 [this]() { testTrackVisualStatesComplete(); });
    registerTest("MeterPeakHoldAndStickyClip",
                 [this]() { testMeterPeakHoldAndStickyClip(); });
  }

 private:
  static juce::String makeMinimalMenuJson() {
    return R"({
      "menu": {
        "basic": {
          "key": "basic",
          "label": "Basic Settings",
          "settings": [
            { "label": "Input Gain", "parameterID": "input_gain", "type": "float",
              "range": { "min": 0.0, "max": 1.0, "step": 0.01 }, "default": 0.5 }
          ]
        }
      },
      "track": [
        { "label": "Track Volume", "parameterID": "track_volume", "type": "float",
          "range": { "min": 0.0, "max": 1.0, "step": 0.01 }, "default": 0.8 }
      ]
    })";
  }

  static juce::String makeMinimalEffectsJson() {
    return R"({
      "input": [
        { "name": "TestInFx", "description": "Input FX",
          "parameters": [
            { "name": "Mix", "parameterID": "TestInFxMix", "type": "float",
              "range": { "min": 0.0, "max": 1.0, "step": 0.01 }, "default": 0.3, "isMain": true }
          ] }
      ],
      "track": [
        { "name": "TestTrkFx", "description": "Track FX",
          "parameters": [
            { "name": "Amount", "parameterID": "TestTrkFxAmount", "type": "float",
              "range": { "min": 0.0, "max": 1.0, "step": 0.01 }, "default": 0.4, "isMain": true }
          ] }
      ]
    })";
  }

  void testCancelRestoresGeneralSetting() {
    MenuStateManager menu;
    expectTrue(menu.loadSettingsFromJSON(makeMinimalMenuJson()),
               "Minimal menu JSON should load");
    menu.setSettingValue("input_gain", 0.25f);
    menu.currentMode = MenuStateManager::MenuMode::SettingsList;
    menu.currentSettingsCategoryIndex = 0;
    menu.currentSettingsIndex = 0;

    juce::String lastId;
    float lastVal = -1.0f;
    menu.settingValueChangedCallback = [&](const juce::String& id, float v) {
      lastId = id;
      lastVal = v;
    };

    menu.enterParameterValueEdit();
    expectTrue(menu.currentMode == MenuStateManager::MenuMode::SettingsValue,
               "Should enter SettingsValue mode");
    menu.adjustSettingValue(0.90f);
    expectNear(menu.getSettingValue("input_gain"), 0.90f, 0.001f,
               "Adjusted value should apply during edit");

    menu.cancelParameterValue();
    expectTrue(menu.currentMode == MenuStateManager::MenuMode::SettingsList,
               "Cancel should return to SettingsList");
    expectNear(menu.getSettingValue("input_gain"), 0.25f, 0.001f,
               "Cancel should restore original general setting value");
    expectTrue(lastId == "input_gain",
               "Cancel should notify setting callback");
    expectNear(lastVal, 0.25f, 0.001f,
               "Callback should receive restored value");
  }

  void testCancelRestoresTrackSetting() {
    MenuStateManager menu;
    expectTrue(menu.loadSettingsFromJSON(makeMinimalMenuJson()),
               "Minimal menu JSON should load");
    menu.setTrackSettingValue(0, "track_volume", 0.35f);
    menu.setCurrentEditingTrackForSettings(0);
    menu.currentMode = MenuStateManager::MenuMode::TrackSettings;
    menu.currentTrackSettingIndex = 0;

    menu.enterParameterValueEdit();
    expectTrue(
        menu.currentMode == MenuStateManager::MenuMode::TrackSettingsValue,
        "Should enter TrackSettingsValue mode");
    menu.adjustTrackSettingValue(0.95f);
    expectNear(menu.getTrackSettingValue(0, "track_volume"), 0.95f, 0.001f,
               "Adjusted track setting should apply during edit");

    menu.cancelParameterValue();
    expectTrue(menu.currentMode == MenuStateManager::MenuMode::TrackSettings,
               "Cancel should return to TrackSettings");
    expectNear(menu.getTrackSettingValue(0, "track_volume"), 0.35f, 0.001f,
               "Cancel should restore original track setting value");
  }

  void testCancelRestoresEffectParams() {
    MenuStateManager menu;
    expectTrue(menu.loadEffectsFromJSON(makeMinimalEffectsJson()),
               "Minimal effects JSON should load");

    juce::String restoredName;
    int restoredIdx = -1;
    float restoredVal = -1.0f;
    bool restoredIsInput = false;
    menu.effectParamRestoredCallback = [&](const juce::String& name, int idx,
                                           float val, bool isInput) {
      restoredName = name;
      restoredIdx = idx;
      restoredVal = val;
      restoredIsInput = isInput;
    };

    // Input FX
    menu.inputEffectParams["TestInFx"].params[0] = 0.2f;
    menu.currentMode = MenuStateManager::MenuMode::InputFxEdit;
    menu.currentEffectIndex = 0;
    menu.currentParamIndex = 0;
    menu.enterParameterValueEdit();
    menu.adjustEffectParam(0.85f);
    expectNear(menu.inputEffectParams["TestInFx"].params[0], 0.85f, 0.001f,
               "Input FX param should change during edit");
    menu.cancelParameterValue();
    expectNear(menu.inputEffectParams["TestInFx"].params[0], 0.2f, 0.001f,
               "Cancel should restore input FX param");
    expectTrue(restoredIsInput && restoredName == "TestInFx" &&
                   restoredIdx == 0,
               "Callback should identify restored input FX param");
    expectNear(restoredVal, 0.2f, 0.001f,
               "Callback should carry restored input FX value");

    // Track FX
    menu.trackEffectParams["TestTrkFx"].params[0] = 0.6f;
    menu.currentMode = MenuStateManager::MenuMode::TrackFxEdit;
    menu.currentEffectIndex = menu.inputEffects.size();
    menu.currentParamIndex = 0;
    menu.enterParameterValueEdit();
    menu.adjustEffectParam(0.1f);
    menu.cancelParameterValue();
    expectNear(menu.trackEffectParams["TestTrkFx"].params[0], 0.6f, 0.001f,
               "Cancel should restore track FX param");
    expectTrue(!restoredIsInput && restoredIdx == 0,
               "Callback should identify restored track FX param");
  }

  void testConfirmKeepsNewValue() {
    MenuStateManager menu;
    expectTrue(menu.loadSettingsFromJSON(makeMinimalMenuJson()),
               "Minimal menu JSON should load");
    menu.setSettingValue("input_gain", 0.2f);
    menu.currentMode = MenuStateManager::MenuMode::SettingsList;
    menu.currentSettingsCategoryIndex = 0;
    menu.currentSettingsIndex = 0;

    menu.enterParameterValueEdit();
    menu.adjustSettingValue(0.75f);
    menu.confirmParameterValue();

    expectTrue(!menu.hasActiveEditSnapshot(),
               "Confirm should clear edit snapshot");
    expectNear(menu.getSettingValue("input_gain"), 0.75f, 0.001f,
               "Confirm should keep the new value");
  }

  void testMenuJsonEntriesHaveHandlers() {
    const std::set<juce::String> knownHandlers = {
        "tempo",
        "metronome_active",
        "metronome_volume",
        "input_gain",
        "main_volume",
        "input_route",
        "track_playback_speed",
        "track_reverse",
        "track_beats",
        "track_volume",
        "track_mute",
        "track_pan"};

    juce::File menuFile =
        juce::File::getCurrentWorkingDirectory().getChildFile("assets/menu.json");
    if (!menuFile.existsAsFile()) {
      menuFile = juce::File::getSpecialLocation(
                     juce::File::currentExecutableFile)
                     .getParentDirectory()
                     .getChildFile("assets/menu.json");
    }
    expectTrue(menuFile.existsAsFile(), "assets/menu.json should exist");

    MenuStateManager menu;
    expectTrue(menu.loadSettingsFromJSON(menuFile),
               "assets/menu.json should parse cleanly");

    for (const auto& cat : menu.settingsCategories) {
      expectTrue(cat.key != "saving" && cat.key != "rythm",
                 ("Removed placeholder category must not appear: " + cat.key)
                     .toStdString());
      for (const auto& setting : cat.settings) {
        expectTrue(knownHandlers.count(setting.parameterID) > 0,
                   ("Unhandled general menu entry: " + setting.parameterID)
                       .toStdString());
      }
    }
    for (const auto& setting : menu.trackSettings) {
      expectTrue(knownHandlers.count(setting.parameterID) > 0,
                 ("Unhandled track menu entry: " + setting.parameterID)
                     .toStdString());
    }
  }

  void testTrackVisualStatesComplete() {
    const Theme::TrackVisualState states[] = {
        Theme::TrackVisualState::Empty,
        Theme::TrackVisualState::Armed,
        Theme::TrackVisualState::Recording,
        Theme::TrackVisualState::Overdubbing,
        Theme::TrackVisualState::Playing,
        Theme::TrackVisualState::Stopped,
        Theme::TrackVisualState::Muted};

    std::set<juce::String> symbols;
    for (auto s : states) {
      const auto v = Theme::getTrackVisual(s);
      expectTrue(juce::String::fromUTF8(v.symbol).isNotEmpty(),
                 "Track visual state must have a symbol");
      expectTrue(juce::String::fromUTF8(v.stateLabel).isNotEmpty(),
                 "Track visual state must have a state label");
      expectTrue(juce::String::fromUTF8(v.nextActionLabel).isNotEmpty(),
                 "Track visual state must have a next-action label");
      symbols.insert(juce::String::fromUTF8(v.symbol));
    }
    expectTrue(symbols.size() == 7,
               "Every track visual state must use a distinct symbol");
  }

  void testMeterPeakHoldAndStickyClip() {
    AdvancedAudioVisualizerComponent meter;
    expectTrue(!meter.isClipping(), "Meter starts without clip");
    meter.setLevel(0.5f);
    expectTrue(!meter.isClipping(), "Normal level must not clip");
    expectTrue(meter.getPeakLevel() > 0.0f, "Peak level should track signal");

    meter.setLevel(1.0f);
    expectTrue(meter.isClipping(), "Full-scale level must latch clip flag");
    meter.setLevel(0.1f);
    expectTrue(meter.isClipping(),
               "Clip flag must stay latched after level drops");
    meter.clearClip();
    expectTrue(!meter.isClipping(), "clearClip() must reset clip indicator");
  }
};
