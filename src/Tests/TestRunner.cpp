/*
  ==============================================================================

    TestRunner.cpp
    Created: 25 Jan 2026
    Author:  VirtualLooper Agent

  ==============================================================================
*/

#include "TestRunner.h"

#include <iostream>

#include "CoreTests/AudioDeviceAndSettingsTests.h"
#include "CoreTests/AudioEngineTests.h"
#include "CoreTests/EffectsProcessingTests.h"
#include "CoreTests/LoopTrackTests.h"
#include "CoreTests/MidiTests.h"
#include "CoreTests/UiUxTests.h"
#include "CoreTests/ParameterSystemTests.h"
#include "CoreTests/ProjectAndExportTests.h"
#include "CoreTests/RealtimeAndTransportTests.h"
#include "EffectTests/BeatRepeatEffectTests.h"
#include "EffectTests/BeatShiftEffectTests.h"
#include "EffectTests/ChorusEffectTests.h"
#include "EffectTests/DelayEffectTests.h"
#include "EffectTests/DistortionEffectTests.h"
#include "EffectTests/DynamicsEffectTests.h"
#include "EffectTests/EQEffectTests.h"
#include "EffectTests/ElectricEffectTests.h"
#include "EffectTests/FilterEffectTests.h"
#include "EffectTests/G2BEffectTests.h"
#include "EffectTests/GranularDelayTests.h"
#include "EffectTests/LoFiEffectTests.h"
#include "EffectTests/PanningDelayEffectTests.h"
#include "EffectTests/RadioEffectTests.h"
#include "EffectTests/ReverbEffectTests.h"
#include "EffectTests/RobotEffectTests.h"
#include "EffectTests/SlicerEffectTests.h"
#include "EffectTests/SlowGearEffectTests.h"
#include "EffectTests/TransposeEffectTests.h"
#include "EffectTests/TremoloEffectTests.h"
#include "EffectTests/VinylFlickEffectTests.h"
#include "EffectTests/VoCoderEffectTests.h"
#include "EffectTests/VocalDistortionEffectTests.h"
#include "EffectTests/WarpEffectTests.h"
#include "UITests/HeaderComponentTests.h"
#include "UITests/InputControllerTests.h"
#include "UITests/KeyboardAndHoldTests.h"

namespace {
void logSummaryLine(const juce::String& message) {
  juce::Logger::writeToLog(message);
  std::cout << message << std::endl;
}
}  // namespace

TestRunner& TestRunner::getInstance() {
  static TestRunner instance;
  static bool initialized = false;
  if (!initialized) {
    // Run Core Tests
    instance.registerSuite(std::make_shared<LoopTrackTests>());
    instance.registerSuite(std::make_shared<AudioEngineTests>());
    instance.registerSuite(std::make_shared<AudioDeviceAndSettingsTests>());
    instance.registerSuite(std::make_shared<ProjectAndExportTests>());
    instance.registerSuite(std::make_shared<RealtimeAndTransportTests>());
    instance.registerSuite(std::make_shared<ParameterSystemTests>());
    instance.registerSuite(std::make_shared<EffectsProcessingTests>());
    instance.registerSuite(std::make_shared<MidiTests>());
    instance.registerSuite(std::make_shared<UiUxTests>());

    // Run UI Tests
    instance.registerSuite(std::make_shared<InputControllerTests>());
    instance.registerSuite(std::make_shared<HeaderComponentTests>());
    instance.registerSuite(std::make_shared<KeyboardAndHoldTests>());

    // Run Effect Tests
    instance.registerSuite(std::make_shared<GranularDelayTests>());
    instance.registerSuite(std::make_shared<LoFiEffectTests>());
    instance.registerSuite(std::make_shared<ReverbEffectTests>());
    instance.registerSuite(std::make_shared<FilterEffectTests>());
    instance.registerSuite(std::make_shared<G2BEffectTests>());
    instance.registerSuite(std::make_shared<SlowGearEffectTests>());
    instance.registerSuite(std::make_shared<TransposeEffectTests>());
    instance.registerSuite(std::make_shared<DelayEffectTests>());
    instance.registerSuite(std::make_shared<ChorusEffectTests>());
    instance.registerSuite(std::make_shared<PanningDelayEffectTests>());
    instance.registerSuite(std::make_shared<VocalDistortionEffectTests>());
    instance.registerSuite(std::make_shared<DistortionEffectTests>());
    instance.registerSuite(std::make_shared<DynamicsEffectTests>());
    instance.registerSuite(std::make_shared<EQEffectTests>());
    instance.registerSuite(std::make_shared<TremoloEffectTests>());
    instance.registerSuite(std::make_shared<SlicerEffectTests>());
    instance.registerSuite(std::make_shared<ElectricEffectTests>());
    instance.registerSuite(std::make_shared<RobotEffectTests>());
    instance.registerSuite(std::make_shared<WarpEffectTests>());
    instance.registerSuite(std::make_shared<VoCoderEffectTests>());
    instance.registerSuite(std::make_shared<BeatRepeatEffectTests>());
    instance.registerSuite(std::make_shared<BeatShiftEffectTests>());
    instance.registerSuite(std::make_shared<VinylFlickEffectTests>());

    initialized = true;
  }
  return instance;
}

void TestRunner::registerSuite(std::shared_ptr<TestSuite> suite) {
  suites.push_back(std::move(suite));
}

int TestRunner::runAllTests(const juce::String& filter) {
  logSummaryLine("==========================================");
  logSummaryLine("      STARTING SYSTEM TESTS");
  if (filter.isNotEmpty())
    logSummaryLine("      Filter: " + filter);
  logSummaryLine("==========================================");

  int totalPass = 0;
  int totalFail = 0;
  int totalExpectedFail = 0;
  int totalUnexpectedPass = 0;
  int suitesRun = 0;

  for (auto& suite : suites) {
    if (filter.isNotEmpty() &&
        !juce::String(suite->getName()).containsIgnoreCase(filter)) {
      continue;
    }

    suite->resetMetrics();
    suite->runTests();
    totalPass += suite->getPassCount();
    totalFail += suite->getFailCount();
    totalExpectedFail += suite->getExpectedFailCount();
    totalUnexpectedPass += suite->getUnexpectedPassCount();
    suitesRun++;
  }

  logSummaryLine("==========================================");
  logSummaryLine("      TEST RESULTS SUMMARY");
  logSummaryLine("==========================================");
  logSummaryLine("Suites Run:          " + juce::String(suitesRun));
  logSummaryLine("Total Passed:        " + juce::String(totalPass));
  logSummaryLine("Total Expected Fail: " + juce::String(totalExpectedFail));
  logSummaryLine("Total Unexpected Pass: " + juce::String(totalUnexpectedPass));
  logSummaryLine("Total Failed:        " + juce::String(totalFail));

  if (totalFail == 0)
    logSummaryLine("RESULT: ALL TESTS PASSED");
  else
    logSummaryLine("RESULT: THERE WERE FAILURES");

  logSummaryLine("==========================================");

  return totalFail;
}
