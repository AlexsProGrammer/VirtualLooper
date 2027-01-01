#pragma once

#include "../../Input/LooperAction.h"
#include "../../KeybindingManager.h"
#include "../../utils/ShortHoldKeyDetector.h"
#include "../TestSuite.h"

class KeyboardAndHoldTests : public TestSuite {
 public:
  KeyboardAndHoldTests() : TestSuite("KeyboardAndHoldTests") {
    registerTest("HoldDetectorShortPress",
                 [this]() { testHoldDetectorShortPress(); });
    registerTest("HoldDetectorFiresOnThresholdNotRelease",
                 [this]() { testHoldDetectorFiresOnThresholdNotRelease(); });
    registerTest("HoldDetectorProgressAndClear",
                 [this]() { testHoldDetectorProgressAndClear(); });
    registerTest("HoldDetectorIgnoresAutoRepeat",
                 [this]() { testHoldDetectorIgnoresAutoRepeat(); });
    registerTest("PresetNoDuplicatesAndValidKeys",
                 [this]() { testPresetNoDuplicatesAndValidKeys(); });
    registerTest("QwertyLayoutReplacements",
                 [this]() { testQwertyLayoutReplacements(); });
    registerTest("LegacyCommandIdsPreserved",
                 [this]() { testLegacyCommandIdsPreserved(); });
    registerTest("RepeatableCommandClassification",
                 [this]() { testRepeatableCommandClassification(); });
  }

 private:
  void testHoldDetectorShortPress() {
    double fakeTime = 10.0;
    ShortHoldKeyDetector det;
    det.setHoldTimeSeconds(0.5);
    det.setClockFunction([&fakeTime]() { return fakeTime; });

    int shortCount = 0;
    int holdCount = 0;
    det.onShortPress = [&](const juce::KeyPress&, double) { shortCount++; };
    det.onHoldPress = [&](const juce::KeyPress&, double) { holdCount++; };

    const juce::KeyPress key('a');
    det.handleKeyDown(key);

    fakeTime = 10.49;
    det.checkHoldStatus();
    expectTrue(holdCount == 0, "Hold must not fire just below threshold");

    det.handleKeyUp(key);
    expectTrue(shortCount == 1, "Short press fires on release below threshold");
    expectTrue(holdCount == 0, "Hold must not fire on short release");
    expectTrue(!det.hasActiveKeys(), "No active keys remain after release");
  }

  void testHoldDetectorFiresOnThresholdNotRelease() {
    double fakeTime = 20.0;
    ShortHoldKeyDetector det;
    det.setHoldTimeSeconds(0.5);
    det.setClockFunction([&fakeTime]() { return fakeTime; });

    int shortCount = 0;
    int holdCount = 0;
    det.onShortPress = [&](const juce::KeyPress&, double) { shortCount++; };
    det.onHoldPress = [&](const juce::KeyPress&, double) { holdCount++; };

    const juce::KeyPress key('s');
    det.handleKeyDown(key);

    // M8: Hold fires while key is still down
    fakeTime = 20.51;
    det.checkHoldStatus();
    expectTrue(holdCount == 1,
               "Hold fires immediately when threshold is reached");
    expectTrue(shortCount == 0, "Short press must not fire while held");

    // Releasing after hold must NOT fire short press (M5)
    det.handleKeyUp(key);
    expectTrue(holdCount == 1, "Hold must not fire a second time on release");
    expectTrue(shortCount == 0,
               "Short press must not fire after hold already ran");
  }

  void testHoldDetectorProgressAndClear() {
    double fakeTime = 5.0;
    ShortHoldKeyDetector det;
    det.setHoldTimeSeconds(1.0);
    det.setClockFunction([&fakeTime]() { return fakeTime; });

    int shortCount = 0;
    int holdCount = 0;
    det.onShortPress = [&](const juce::KeyPress&, double) { shortCount++; };
    det.onHoldPress = [&](const juce::KeyPress&, double) { holdCount++; };

    const juce::KeyPress key('w');
    det.handleKeyDown(key);

    fakeTime = 5.5;
    expectNear(det.getHoldProgress(key), 0.5, 0.01,
               "Hold progress reads 0.5 halfway through hold");

    // A2: Losing focus clears active keys without running callbacks
    det.clearActiveKeys();
    expectTrue(!det.hasActiveKeys(),
               "clearActiveKeys removes all active keys");
    expectNear(det.getHoldProgress(key), 0.0, 0.001,
               "Hold progress resets to 0 after clearActiveKeys");
    expectTrue(shortCount == 0 && holdCount == 0,
               "clearActiveKeys must not trigger short or hold callbacks");
  }

  void testHoldDetectorIgnoresAutoRepeat() {
    double fakeTime = 1.0;
    ShortHoldKeyDetector det;
    det.setHoldTimeSeconds(0.5);
    det.setClockFunction([&fakeTime]() { return fakeTime; });

    int holdCount = 0;
    det.onHoldPress = [&](const juce::KeyPress&, double) { holdCount++; };

    const juce::KeyPress key('q');
    det.handleKeyDown(key);

    // Simulate OS auto-repeat at 0.3s
    fakeTime = 1.3;
    det.handleKeyDown(key);

    // At 0.51s from ORIGINAL press, hold must fire (repeat did not reset timer)
    fakeTime = 1.51;
    det.checkHoldStatus();
    expectTrue(holdCount == 1, "Auto-repeat keyDown must not reset hold timer");
  }

  void testPresetNoDuplicatesAndValidKeys() {
    const auto qwertzDupes = KeybindingManager::findDuplicateBindings(
        KeybindingManager::LayoutPreset::QWERTZ);
    expectTrue(qwertzDupes.isEmpty(),
               ("QWERTZ preset has no duplicate bindings: " +
                qwertzDupes.joinIntoString(", "))
                   .toStdString());

    const auto qwertyDupes = KeybindingManager::findDuplicateBindings(
        KeybindingManager::LayoutPreset::QWERTY);
    expectTrue(qwertyDupes.isEmpty(),
               ("QWERTY preset has no duplicate bindings: " +
                qwertyDupes.joinIntoString(", "))
                   .toStdString());

    juce::Array<juce::CommandID> commands;
    KeybindingManager::collectAllCommandIDs(commands);
    for (auto cmd : commands) {
      const auto cmdId = static_cast<KeybindingManager::CommandIDs>(cmd);
      expectTrue(KeybindingManager::getDefaultKeyPress(
                     cmdId, KeybindingManager::LayoutPreset::QWERTZ)
                     .isValid(),
                 ("QWERTZ default valid for " +
                  KeybindingManager::getCommandName(cmdId))
                     .toStdString());
      expectTrue(KeybindingManager::getDefaultKeyPress(
                     cmdId, KeybindingManager::LayoutPreset::QWERTY)
                     .isValid(),
                 ("QWERTY default valid for " +
                  KeybindingManager::getCommandName(cmdId))
                     .toStdString());
    }
  }

  void testQwertyLayoutReplacements() {
    using Preset = KeybindingManager::LayoutPreset;
    expectEquals(KeybindingManager::getDefaultKeyPress(
                     KeybindingManager::track1Loop, Preset::QWERTZ)
                     .getKeyCode(),
                 static_cast<int>('y'), "QWERTZ Track 1 Loop is 'y'");
    expectEquals(KeybindingManager::getDefaultKeyPress(
                     KeybindingManager::track1Loop, Preset::QWERTY)
                     .getKeyCode(),
                 static_cast<int>('z'), "QWERTY Track 1 Loop is 'z'");
    expectEquals(KeybindingManager::getDefaultKeyPress(
                     KeybindingManager::track3FX, Preset::QWERTZ)
                     .getKeyCode(),
                 static_cast<int>('z'), "QWERTZ Track 3 FX is 'z'");
    expectEquals(KeybindingManager::getDefaultKeyPress(
                     KeybindingManager::track3FX, Preset::QWERTY)
                     .getKeyCode(),
                 static_cast<int>('y'), "QWERTY Track 3 FX is 'y'");
    expectEquals(KeybindingManager::getDefaultKeyPress(
                     KeybindingManager::trackEdit, Preset::QWERTY)
                     .getKeyCode(),
                 static_cast<int>('-'),
                 "QWERTY Track Edit replaces ß with '-'");
    expectEquals(KeybindingManager::getDefaultKeyPress(
                     KeybindingManager::track5Stop, Preset::QWERTY)
                     .getKeyCode(),
                 static_cast<int>(';'),
                 "QWERTY Track 5 Stop replaces ö with ';'");
  }

  void testLegacyCommandIdsPreserved() {
    expectEquals(static_cast<int>(KeybindingManager::inputEdit), 0x1000,
                 "inputEdit command ID preserved");
    expectEquals(static_cast<int>(KeybindingManager::track1Edit), 0x2000,
                 "track1Edit command ID preserved");
    expectEquals(static_cast<int>(KeybindingManager::track1Loop), 0x2002,
                 "track1Loop command ID preserved");
    expectEquals(static_cast<int>(KeybindingManager::track5Undo), 0x2044,
                 "track5Undo command ID preserved");
    expectEquals(static_cast<int>(KeybindingManager::track5Mute), 0x2045,
                 "track5Mute command ID follows track5Undo");
  }

  void testRepeatableCommandClassification() {
    expectTrue(KeybindingManager::isRepeatableCommand(
                   KeybindingManager::menuValueIncButton),
               "Menu value inc allows repeat");
    expectTrue(KeybindingManager::isRepeatableCommand(
                   KeybindingManager::outputVolumeDecButton),
               "Output volume dec allows repeat");
    expectTrue(!KeybindingManager::isRepeatableCommand(
                   KeybindingManager::track1Loop),
               "Track Record/Play ignores repeat");
    expectTrue(!KeybindingManager::isRepeatableCommand(
                   KeybindingManager::track1Stop),
               "Track Stop ignores repeat");
    expectTrue(!KeybindingManager::isRepeatableCommand(
                   KeybindingManager::saveProject),
               "Save Project ignores repeat");
  }
};
