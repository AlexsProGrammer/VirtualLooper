/*
  ==============================================================================

    HeaderComponentTests.h
    Created: 27 Jan 2026
    Author:  VirtualLooper Agent

  ==============================================================================
*/

#pragma once

#include "../../MainComponent.h"
#include "../../UI/HeaderComponent.h"
#include "../TestSuite.h"

class HeaderComponentTests : public TestSuite {
 public:
  HeaderComponentTests() : TestSuite("HeaderComponent Tests") {
    registerTest("Initialization", [this]() { testInitialization(); });
    registerTest("Knob Access", [this]() { testKnobAccess(); });
  }

 private:
  void testInitialization() {
    // Component creation
    MainComponent mainComponent;
    auto* header = mainComponent.getHeaderComponent();

    expectTrue(header != nullptr, "HeaderComponent should be created");
  }

  void testKnobAccess() {
    MainComponent mainComponent;
    auto* header = mainComponent.getHeaderComponent();

    if (header != nullptr) {
      // Check Input FX Knob
      expectTrue(&header->getInputFxKnob() != nullptr,
                 "Input FX Knob should be accessible");
      // Check default range 0-1
      expectEquals(header->getInputFxKnob().getMinimum(), 0.0,
                   "Input FX Knob min should be 0.0");
      expectEquals(header->getInputFxKnob().getMaximum(), 1.0,
                   "Input FX Knob max should be 1.0");

      // Check Output Level Knob
      expectTrue(&header->getOutputLevelSlider() != nullptr,
                 "Output Level Knob should be accessible");
    }
  }
};
