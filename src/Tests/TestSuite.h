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
#include <functional>
#include <map>
#include <string>
#include <vector>

class TestSuite
{
public:
    TestSuite(const std::string& name) : suiteName(name) {}
    virtual ~TestSuite() = default;

    virtual void runTests()
    {
        juce::Logger::writeToLog("Running Suite: " + juce::String(suiteName));
        for (const auto& test : tests)
        {
            try
            {
                test.second();
                passCount++;
                // juce::Logger::writeToLog("  [PASS] " + juce::String(test.first));
            }
            catch (const std::exception& e)
            {
                failCount++;
                juce::Logger::writeToLog("  [FAIL] " + juce::String(test.first) + " - " + e.what());
            }
            catch (...)
            {
                failCount++;
                juce::Logger::writeToLog("  [FAIL] " + juce::String(test.first) + " - Unknown exception");
            }
        }
    }

    int getPassCount() const { return passCount; }
    int getFailCount() const { return failCount; }
    std::string getName() const { return suiteName; }
    void resetMetrics() { passCount = 0; failCount = 0; }

protected:
    void registerTest(const std::string& testName, std::function<void()> testFunc)
    {
        tests.push_back({testName, testFunc});
    }

    template <typename T>
    void expectEquals(T actual, T expected, const std::string& message = "")
    {
        if (actual != expected)
        {
            throw std::runtime_error("Expected " + std::to_string(expected) + ", got " + std::to_string(actual) + (message.empty() ? "" : " (" + message + ")"));
        }
    }

    void expectTrue(bool condition, const std::string& message = "")
    {
        if (!condition)
        {
            throw std::runtime_error("Expected condition to be true" + (message.empty() ? "" : " (" + message + ")"));
        }
    }

private:
    std::string suiteName;
    std::vector<std::pair<std::string, std::function<void()>>> tests;
    int passCount = 0;
    int failCount = 0;
};
