#pragma once

#include <JuceHeader.h>

#include "../../AudioEngine.h"
#include "../../SettingsManager.h"
#include "../TestSuite.h"

class AudioDeviceAndSettingsTests : public TestSuite {
 public:
  AudioDeviceAndSettingsTests() : TestSuite("AudioDeviceAndSettingsTests") {}

  void runTests() override {
    testCanonicalDefaultsAndClamping();
    testSharedSettingsWithAudioEngine();
    testAudioDeviceXmlPersistenceAndLegacyIgnored();
    testEffectBindingsByNameAndMigration();
    testLiveSessionDefaultsIsolation();
  }

 private:
  static juce::File makeTempSettingsDir(const juce::String& tag) {
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                   .getChildFile("vl_plan07_" + tag + "_" +
                                 juce::String::toHexString(
                                     juce::Random::getSystemRandom().nextInt64()));
    dir.createDirectory();
    return dir;
  }

  void testCanonicalDefaultsAndClamping() {
    auto dir = makeTempSettingsDir("defaults");
    {
      SettingsManager sm(dir);

      expect(sm.getDefaultBPM() == SettingsManager::Defaults::bpm,
             "Default BPM should match canonical constant (120)");
      expect(sm.getDefaultTrackLoopLengthInBeats() ==
                 SettingsManager::Defaults::loopLengthInBeats,
             "Default loop length should match canonical constant (4)");
      expectNear(sm.getButtonHoldDuration(),
                 SettingsManager::Defaults::buttonHoldDuration, 1e-4,
                 "Default hold duration should be 0.5 s (M7)");

      // Hold duration clamping (0.3 .. 2.0 s)
      sm.setButtonHoldDuration(0.05f);
      expectNear(sm.getButtonHoldDuration(),
                 SettingsManager::Defaults::holdDurationMin, 1e-4,
                 "Hold duration below min should clamp to 0.3 s");

      sm.setButtonHoldDuration(5.0f);
      expectNear(sm.getButtonHoldDuration(),
                 SettingsManager::Defaults::holdDurationMax, 1e-4,
                 "Hold duration above max should clamp to 2.0 s");

      sm.setButtonHoldDuration(1.25f);
      expectNear(sm.getButtonHoldDuration(), 1.25f, 1e-4,
                 "Valid hold duration should round-trip");
      sm.flushSync();
    }

    // Verify persisted value reloads cleanly
    {
      SettingsManager sm2(dir);
      expectNear(sm2.getButtonHoldDuration(), 1.25f, 1e-4,
                 "Hold duration should persist across SettingsManager reload");
    }

    dir.deleteRecursively();
  }

  void testSharedSettingsWithAudioEngine() {
    auto dir = makeTempSettingsDir("shared");
    {
      SettingsManager sm(dir);
      sm.setDefaultBPM(96);
      sm.setDefaultInputGain(0.55f);
      sm.setDefaultInputRouteVolume(0.45f);
      sm.setDefaultMainVolume(0.65f);
      sm.setDefaultMetronomeEnabled(true);
      sm.setDefaultMetronomeVolume(0.35f);

      AudioEngine engine(&sm);
      expect(engine.getBPM() == 96,
             "AudioEngine should initialize BPM from shared SettingsManager (M26)");
      expectNear(engine.getInputGain(), 0.55f, 1e-4,
                 "AudioEngine should initialize inputGain from shared SettingsManager");
      expectNear(engine.getInputRouteVolume(), 0.45f, 1e-4,
                 "AudioEngine should initialize inputRouteVolume from shared SettingsManager");
      expectNear(engine.getMainVolume(), 0.65f, 1e-4,
                 "AudioEngine should initialize mainVolume from shared SettingsManager");
      expect(engine.isMetronomeActive(),
             "AudioEngine should initialize metronomeActive from shared SettingsManager");
      expectNear(engine.getMetronomeVolume(), 0.35f, 1e-4,
                 "AudioEngine should initialize metronomeVolume from shared SettingsManager");
    }
    dir.deleteRecursively();
  }

  void testAudioDeviceXmlPersistenceAndLegacyIgnored() {
    auto dir = makeTempSettingsDir("audioxml");
    {
      SettingsManager sm(dir);

      // Legacy keys (which could contain "Default Input"/"Default Output") must be ignored
      sm.setRawValue("audioDeviceSetup",
                     "<DEVICESETUP audioDeviceName=\"Default Output\" "
                     "audioInputDeviceName=\"Default Input\"/>");
      sm.setRawValue("inputDeviceName", "Default Input");
      sm.setRawValue("outputDeviceName", "Default Output");

      expect(sm.getAudioDeviceStateXml() == nullptr,
             "Legacy audio device keys must be ignored (C10)");

      // Valid DEVICESETUP XML round-trips
      juce::XmlElement deviceXml("DEVICESETUP");
      deviceXml.setAttribute("deviceType", "ALSA");
      deviceXml.setAttribute("audioOutputDeviceName", "Test Out");
      deviceXml.setAttribute("audioInputDeviceName", "Test In");
      deviceXml.setAttribute("audioDeviceRate", 48000.0);
      deviceXml.setAttribute("audioDeviceBufferSize", 256);

      sm.setAudioDeviceStateXml(&deviceXml);
      auto loaded = sm.getAudioDeviceStateXml();
      expect(loaded != nullptr, "Saved DEVICESETUP XML should load back");
      if (loaded != nullptr) {
        expect(loaded->getStringAttribute("audioOutputDeviceName") == "Test Out",
               "Output device name should match");
        expect(loaded->getIntAttribute("audioDeviceBufferSize") == 256,
               "Buffer size should match");
        expectNear(loaded->getDoubleAttribute("audioDeviceRate"), 48000.0, 1e-6,
                   "Sample rate should match");
      }

      // Invalid XML tag is rejected
      juce::XmlElement wrongTag("SOMETHINGELSE");
      sm.setAudioDeviceStateXml(&wrongTag);
      expect(sm.getAudioDeviceStateXml() == nullptr,
             "Non-DEVICESETUP XML should be rejected");

      sm.clearAudioDeviceStateXml();
      expect(sm.getAudioDeviceStateXml() == nullptr,
             "Clearing audio device XML should return nullptr");
    }
    dir.deleteRecursively();
  }

  void testEffectBindingsByNameAndMigration() {
    auto dir = makeTempSettingsDir("bindings");
    {
      SettingsManager sm(dir);

      juce::StringArray inputFx{ "GranularDelay", "LoFi", "Delay", "Chorus",
                                 "Reverb", "Filter", "Tremolo", "Radio" };
      juce::StringArray trackFx{ "BeatRepeat", "BeatShift", "VinylFlick",
                                 "Slicer", "Delay", "Chorus", "Reverb", "Filter" };

      // Seed legacy integer bindings before migration
      sm.setRawValue("inputFxA_click", "2");  // Delay
      sm.setRawValue("inputFxB_hold", "7");   // Radio
      sm.setRawValue("trackFxC_click", "1");  // BeatShift
      sm.setRawValue("trackFxD_hold", "99");  // Out of range -> empty

      sm.migrateEffectBindings(inputFx, trackFx);

      expect(sm.getInputFxButtonBindingName(0, false) == "Delay",
             "Legacy inputFxA_click=2 should migrate to 'Delay' (M27)");
      expect(sm.getInputFxButtonBindingName(1, true) == "Radio",
             "Legacy inputFxB_hold=7 should migrate to 'Radio' (M27)");
      expect(sm.getTrackFxButtonBindingName(2, false) == "BeatShift",
             "Legacy trackFxC_click=1 should migrate to 'BeatShift' (M27)");
      expect(sm.getTrackFxButtonBindingName(3, true).isEmpty(),
             "Out-of-range legacy binding should migrate to empty name");

      // Resolving a removed effect returns -1 (shown as empty/None)
      expect(SettingsManager::resolveEffectIndex("RemovedEffect", inputFx) == -1,
             "Missing effect name must resolve to -1");
      expect(SettingsManager::resolveEffectIndex("Delay", inputFx) == 2,
             "Existing effect name must resolve to its current index");

      // Reordering the list must NOT change which effect is selected by name
      juce::StringArray reordered{ "Chorus", "LoFi", "Reverb", "Delay" };
      expect(SettingsManager::resolveEffectIndex(
                 sm.getInputFxButtonBindingName(0, false), reordered) == 3,
             "Name binding should follow the effect after list reordering");
    }
    dir.deleteRecursively();
  }

  void testLiveSessionDefaultsIsolation() {
    auto dir = makeTempSettingsDir("isolation");
    {
      SettingsManager sm(dir);
      AudioEngine engine(&sm);

      // Change live session values
      engine.setBPM(142);
      engine.setMainVolume(0.42f);
      engine.setInputGain(0.31f);
      engine.setMetronomeActive(true);

      // Mutate defaults in SettingsManager (simulating user editing Defaults tab)
      sm.setDefaultBPM(88);
      sm.setDefaultMainVolume(0.95f);
      sm.setDefaultInputGain(0.90f);
      sm.setDefaultMetronomeEnabled(false);

      // Live engine values must remain untouched
      expect(engine.getBPM() == 142,
             "Changing default BPM must not alter live session BPM");
      expectNear(engine.getMainVolume(), 0.42f, 1e-4,
                 "Changing default main volume must not alter live session volume");
      expectNear(engine.getInputGain(), 0.31f, 1e-4,
                 "Changing default input gain must not alter live session input gain");
      expect(engine.isMetronomeActive(),
             "Changing default metronome must not alter live session metronome");
    }
    dir.deleteRecursively();
  }
};
