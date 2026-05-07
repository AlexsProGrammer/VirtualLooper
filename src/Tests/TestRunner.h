/*
  ==============================================================================

    TestRunner.h
    Created: 25 Jan 2026
    Author:  VirtualLooper Agent

    Main runner for all registered test suites.

  ==============================================================================
*/

#pragma once

#include "TestSuite.h"
#include <vector>
#include <memory>

class TestRunner
{
public:
    static TestRunner& getInstance();

    void registerSuite(std::shared_ptr<TestSuite> suite);
    void runAllTests();

private:
    TestRunner() = default;
    std::vector<std::shared_ptr<TestSuite>> suites;
};
