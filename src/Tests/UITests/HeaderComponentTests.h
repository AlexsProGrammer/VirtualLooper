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
  struct TempSettingsDir {
    juce::File dir;
    TempSettingsDir() {
      dir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                .getChildFile("VLHeaderTest_" +
                              juce::String(juce::Uuid().toString()));
      dir.createDirectory();
    }
    ~TempSettingsDir() { dir.deleteRecursively(); }
  };

  void testInitialization() {
    TempSettingsDir tmp;
    MainComponent mainComponent(false, tmp.dir);
    auto* header = mainComponent.getHeaderComponent();

    expectTrue(header != nullptr, "HeaderComponent should be created");
  }

  void testKnobAccess() {
    TempSettingsDir tmp;
    MainComponent mainComponent(false, tmp.dir);
    auto* header = mainComponent.getHeaderComponent();

    if (header != nullptr) {
      // Check Input FX Knob
      expectTrue(&header->getInputFxKnob() != nullptr,
                 "Input FX Knob should be accessible");
      // Check default range 0-1
      expectNear(header->getInputFxKnob().getMinimum(), 0.0, 1e-6,
                 "Input FX Knob min should be 0.0");
      expectNear(header->getInputFxKnob().getMaximum(), 1.0, 1e-6,
                 "Input FX Knob max should be 1.0");

      // Check Output Level Knob
      expectTrue(&header->getOutputLevelSlider() != nullptr,
                 "Output Level Knob should be accessible");
    }
  }
};
