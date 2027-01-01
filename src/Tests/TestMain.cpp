/*
  ==============================================================================

    TestMain.cpp
    Console entry point for the VirtualLooperTests target.

  ==============================================================================
*/

#include <JuceHeader.h>

#include <iostream>

#include "TestRunner.h"

int main(int argc, char* argv[]) {
  juce::ScopedJuceInitialiser_GUI juceInit;

  juce::String filter;
  for (int i = 1; i < argc; ++i) {
    juce::String arg(argv[i]);
    if (arg.startsWith("--test-filter=")) {
      filter = arg.fromFirstOccurrenceOf("=", false, false);
    } else if (arg == "--run-tests") {
      // Accepted for backwards compatibility with scripts
    } else if (arg == "--help" || arg == "-h") {
      std::cout << "Usage: VirtualLooperTests [--test-filter=<text>]"
                << std::endl;
      return 0;
    }
  }

  // Isolate user config/data directory for the duration of the test run
  auto tempConfigDir =
      juce::File::getSpecialLocation(juce::File::tempDirectory)
          .getChildFile("VirtualLooperTests_" +
                        juce::String(juce::Time::currentTimeMillis()));
  tempConfigDir.createDirectory();
#if !JUCE_WINDOWS
  setenv("XDG_CONFIG_HOME", tempConfigDir.getFullPathName().toRawUTF8(), 1);
#endif

  juce::File logFile =
      juce::File::getCurrentWorkingDirectory().getChildFile("test_log.txt");
  juce::FileLogger logger(logFile, "VirtualLooper Test Log");
  juce::Logger::setCurrentLogger(&logger);

  const int failures = TestRunner::getInstance().runAllTests(filter);

  juce::Logger::setCurrentLogger(nullptr);
  tempConfigDir.deleteRecursively();

  return failures == 0 ? 0 : 1;
}
