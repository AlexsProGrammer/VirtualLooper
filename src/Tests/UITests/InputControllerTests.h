/*
  ==============================================================================

    InputControllerTests.h
    Created: 27 Jan 2026
    Author:  VirtualLooper Agent

  ==============================================================================
*/

#pragma once

#include "../../MainComponent.h"
#include "../TestSuite.h"

class InputControllerTests : public TestSuite {
 public:
  InputControllerTests() : TestSuite("InputController Tests") {
    registerTest("Input Edit Action", [this]() { testInputEditAction(); });
    registerTest("Track Edit Action", [this]() { testTrackEditAction(); });
  }

 private:
  struct TempSettingsDir {
    juce::File dir;
    TempSettingsDir() {
      dir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                .getChildFile("VLInputTest_" +
                              juce::String(juce::Uuid().toString()));
      dir.createDirectory();
    }
    ~TempSettingsDir() { dir.deleteRecursively(); }
  };

  void testInputEditAction() {
    TempSettingsDir tmp;
    MainComponent mainComponent(false, tmp.dir);

    // Get InputController
    auto* controller = mainComponent.getInputController();
    expectTrue(controller != nullptr, "InputController should exist");

    // Initial state check
    auto& menuState = mainComponent.getMenuStateManager();
    expectEquals((int)menuState.currentMode,
                 (int)MenuStateManager::MenuMode::None,
                 "Initial menu mode should be None");

    // Simulate Input Edit Key Press (Hold opens menu)
    controller->performInputEditMenu();

    // Verify state change
    expectEquals(
        (int)menuState.currentMode,
        (int)MenuStateManager::MenuMode::InputFxList,
        "Menu mode should be InputFxList after Input Edit Menu action");
  }

  void testTrackEditAction() {
    TempSettingsDir tmp;
    MainComponent mainComponent(false, tmp.dir);
    auto* controller = mainComponent.getInputController();

    // Reset state just in case
    mainComponent.getMenuStateManager().currentMode =
        MenuStateManager::MenuMode::None;

    controller->performTrackEditMenu();

    // Verify state change to TrackFxList
    expectEquals(
        (int)mainComponent.getMenuStateManager().currentMode,
        (int)MenuStateManager::MenuMode::TrackFxList,
        "Menu mode should be TrackFxList after Track Edit Menu action");
  }
};
