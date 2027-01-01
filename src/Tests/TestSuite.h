/*
  ==============================================================================

    TestSuite.h
    Created: 25 Jan 2026
    Author:  VirtualLooper Agent

    Base class for test suites.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include <cmath>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

class TestSuite {
 public:
  struct TestCase {
    std::string name;
    std::function<void()> func;
    bool expectFailure = false;
    std::string expectedFailureReason;
  };

  TestSuite(const std::string& name) : suiteName(name) {}
  virtual ~TestSuite() = default;

  virtual void runTests() {
    logLine("Running Suite: " + juce::String(suiteName));
    for (const auto& test : tests) {
      try {
        test.func();
        if (test.expectFailure) {
          unexpectedPassCount++;
          failCount++;
          juce::String reason = test.expectedFailureReason.empty()
                                    ? ""
                                    : " [" + juce::String(test.expectedFailureReason) + "]";
          logLine("  [UNEXPECTED PASS] " + juce::String(test.name) + reason +
                  " - test passed; remove expected failure marker");
        } else {
          passCount++;
        }
      } catch (const std::exception& e) {
        if (test.expectFailure) {
          expectedFailCount++;
          juce::String reason = test.expectedFailureReason.empty()
                                    ? ""
                                    : " [" + juce::String(test.expectedFailureReason) + "]";
          logLine("  [EXPECTED FAIL] " + juce::String(test.name) + reason +
                  " - " + e.what());
        } else {
          failCount++;
          logLine("  [FAIL] " + juce::String(test.name) + " - " + e.what());
        }
      } catch (...) {
        if (test.expectFailure) {
          expectedFailCount++;
          juce::String reason = test.expectedFailureReason.empty()
                                    ? ""
                                    : " [" + juce::String(test.expectedFailureReason) + "]";
          logLine("  [EXPECTED FAIL] " + juce::String(test.name) + reason +
                  " - Unknown exception");
        } else {
          failCount++;
          logLine("  [FAIL] " + juce::String(test.name) +
                  " - Unknown exception");
        }
      }
    }
  }

  int getPassCount() const { return passCount; }
  int getFailCount() const { return failCount; }
  int getExpectedFailCount() const { return expectedFailCount; }
  int getUnexpectedPassCount() const { return unexpectedPassCount; }
  std::string getName() const { return suiteName; }
  void resetMetrics() {
    passCount = 0;
    failCount = 0;
    expectedFailCount = 0;
    unexpectedPassCount = 0;
  }

 protected:
  void registerTest(const std::string& testName,
                    std::function<void()> testFunc) {
    tests.push_back({testName, std::move(testFunc), false, {}});
  }

  void registerExpectedFailure(const std::string& testName,
                               const std::string& reason,
                               std::function<void()> testFunc) {
    tests.push_back({testName, std::move(testFunc), true, reason});
  }

  void markExpectedFailure(const std::string& testName,
                           const std::string& reason) {
    for (auto& test : tests) {
      if (test.name == testName) {
        test.expectFailure = true;
        test.expectedFailureReason = reason;
        return;
      }
    }
  }

  template <typename T>
  void expectEquals(T actual, T expected, const std::string& message = "") {
    if (actual != expected) {
      std::ostringstream oss;
      oss << "Expected " << expected << ", got " << actual;
      if (!message.empty()) oss << " (" << message << ")";
      throw std::runtime_error(oss.str());
    }
  }

  void expectNear(double actual, double expected, double tolerance,
                  const std::string& message = "") {
    if (std::isnan(actual) || std::isnan(expected) ||
        std::abs(actual - expected) > tolerance) {
      std::ostringstream oss;
      oss << "Expected " << expected << " (+/- " << tolerance << "), got "
          << actual;
      if (!message.empty()) oss << " (" << message << ")";
      throw std::runtime_error(oss.str());
    }
  }

  void expectTrue(bool condition, const std::string& message = "") {
    if (!condition) {
      throw std::runtime_error(
          "Expected condition to be true" +
          (message.empty() ? "" : " (" + message + ")"));
    }
  }

  static void logLine(const juce::String& message) {
    juce::Logger::writeToLog(message);
    std::cout << message << std::endl;
  }

 private:
  std::string suiteName;
  std::vector<TestCase> tests;
  int passCount = 0;
  int failCount = 0;
  int expectedFailCount = 0;
  int unexpectedPassCount = 0;
};
