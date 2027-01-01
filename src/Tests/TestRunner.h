/*
  ==============================================================================

    TestRunner.h
    Created: 25 Jan 2026
    Author:  VirtualLooper Agent

    Main runner for all registered test suites.

  ==============================================================================
*/

#pragma once

#include <memory>
#include <vector>

#include "TestSuite.h"

class TestRunner {
 public:
  static TestRunner& getInstance();

  void registerSuite(std::shared_ptr<TestSuite> suite);

  // Runs registered suites matching `filter` (case-insensitive substring match;
  // empty runs all). Returns the number of unexpected failures (including any
  // expected-failure tests that unexpectedly passed).
  int runAllTests(const juce::String& filter = {});

 private:
  TestRunner() = default;
  std::vector<std::shared_ptr<TestSuite>> suites;
};
