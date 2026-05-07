/*
  ==============================================================================

    TestRunner.cpp
    Created: 25 Jan 2026
    Author:  VirtualLooper Agent

  ==============================================================================
*/

#include "TestRunner.h"

#include "CoreTests/AudioEngineTests.h"
#include "CoreTests/LoopTrackTests.h"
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
#include "EffectTests/WarpEffectTests.h"
#include "EffectTests/SlicerEffectTests.h"
#include "EffectTests/SlowGearEffectTests.h"
#include "EffectTests/TransposeEffectTests.h"
#include "EffectTests/TremoloEffectTests.h"
#include "EffectTests/VocalDistortionEffectTests.h"
#include "EffectTests/VoCoderEffectTests.h"
#include "EffectTests/BeatRepeatEffectTests.h"
#include "EffectTests/BeatShiftEffectTests.h"
#include "EffectTests/VinylFlickEffectTests.h"
#include "UITests/HeaderComponentTests.h"
#include "UITests/InputControllerTests.h"

TestRunner& TestRunner::getInstance() {
  static TestRunner instance;
  static bool initialized = false;
  if (!initialized) {
    // Run Core Tests
    instance.registerSuite(std::make_shared<LoopTrackTests>());
    instance.registerSuite(std::make_shared<AudioEngineTests>());

    // Run UI Tests
    instance.registerSuite(std::make_shared<InputControllerTests>());
    instance.registerSuite(std::make_shared<HeaderComponentTests>());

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
  suites.push_back(suite);
}

void TestRunner::runAllTests() {
  juce::Logger::writeToLog("==========================================");
  juce::Logger::writeToLog("      STARTING SYSTEM TESTS");
  juce::Logger::writeToLog("==========================================");

  int totalPass = 0;
  int totalFail = 0;

  for (auto& suite : suites) {
    suite->resetMetrics();
    suite->runTests();
    totalPass += suite->getPassCount();
    totalFail += suite->getFailCount();
  }

  juce::Logger::writeToLog("==========================================");
  juce::Logger::writeToLog("      TEST RESULTS SUMMARY");
  juce::Logger::writeToLog("==========================================");
  juce::Logger::writeToLog("Total Passed: " + juce::String(totalPass));
  juce::Logger::writeToLog("Total Failed: " + juce::String(totalFail));

  if (totalFail == 0)
    juce::Logger::writeToLog("RESULT: ALL TESTS PASSED");
  else
    juce::Logger::writeToLog("RESULT: THERE WERE FAILURES");

  juce::Logger::writeToLog("==========================================");
}
