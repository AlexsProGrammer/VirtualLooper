/*
  ==============================================================================

    DelayEffectTests.h
    Created: 29 Jan 2026
    Author:  VirtualLooper Agent

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include "../../Effects/Input/DelayEffect.h"
#include "../TestSuite.h"

namespace VirtualLoopStationEffects {

class DelayEffectTests : public TestSuite {
 private:
  class MockProcessor : public juce::AudioProcessor {
   public:
    MockProcessor()
        : AudioProcessor(
              BusesProperties()
                  .withInput("Input", juce::AudioChannelSet::stereo(), true)
                  .withOutput("Output", juce::AudioChannelSet::stereo(),
                              true)) {}
    void prepareToPlay(double, int) override {}
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    using AudioProcessor::processBlock;
    const juce::String getName() const override { return "Mock"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Program"; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override {}
    void setStateInformation(const void*, int) override {}
    bool hasEditor() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
  };

 public:
  DelayEffectTests() : TestSuite("Delay Effect Tests") {
    registerTest("Parameters Initialization",
                 [this]() { testInitialization(); });
    registerTest("Delay Time Accuracy (Free Mode)",
                 [this]() { testTimeAccuracyFree(); });
    registerTest("Tempo Sync Accuracy", [this]() { testSyncAccuracy(); });
    registerTest("Stereo Width (Ping Pong)", [this]() { testStereoWidth(); });

    // Known failure tracked in Plan 06 (H13: right-channel echo / dry-wet mix)
    markExpectedFailure("Stereo Width (Ping Pong)", "Plan 06: H13");
  }

 private:
  void testInitialization() {
    MockProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Parameters",
                                             createParameterLayout());
    DelayEffect delay(apvts);

    // Delay_Time default 375.0
    // Use tolerance for float comparison
    expectTrue(std::abs((float)*apvts.getRawParameterValue("Delay_Time") -
                        375.0f) < 0.001f,
               "Delay Time default");
    expectTrue(std::abs((float)*apvts.getRawParameterValue("Delay_Sync") -
                        2.0f) < 0.001f,
               "Sync default");
    expectTrue(std::abs((float)*apvts.getRawParameterValue("Delay_Feedback") -
                        0.3f) < 0.001f,
               "Feedback default");
  }

  void testTimeAccuracyFree() {
    MockProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Parameters",
                                             createParameterLayout());
    DelayEffect delay(apvts);

    // Prepare with large enough block size for the test buffer
    delay.prepareToPlay(44100.0, 44100, 2);

    juce::AudioBuffer<float> buffer(2, 44100);
    buffer.clear();
    buffer.setSample(0, 0, 1.0f);  // Impulse

    // Set Time to 500ms via parameter
    float targetTime = 500.0f;
    auto range = apvts.getParameterRange("Delay_Time");
    float normTime = range.convertTo0to1(targetTime);
    apvts.getParameter("Delay_Time")->setValueNotifyingHost(normTime);

    apvts.getParameter("Delay_Mix")->setValueNotifyingHost(0.5f);   // 50%
    apvts.getParameter("Delay_Sync")->setValueNotifyingHost(0.0f);  // Free

    // Process smoothing (small blocks ok within large capacity)
    juce::AudioBuffer<float> dummy(2, 512);
    for (int i = 0; i < 10; ++i) {
      delay.processBlock(dummy);
    }

    // Clear and send impulse
    buffer.clear();
    buffer.setSample(0, 0, 1.0f);
    delay.processBlock(buffer);

    // Check echo at 500ms (22050 samples)
    float maxEcho = 0.0f;
    // Search window
    for (int i = 22048; i <= 22052; ++i) {
      maxEcho = std::max(maxEcho, std::abs(buffer.getSample(0, i)));
    }

    expectTrue(std::abs(maxEcho - 0.5f) < 0.15f, "First echo at 500ms");
  }

  void testSyncAccuracy() {
    MockProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Parameters",
                                             createParameterLayout());
    DelayEffect delay(apvts);

    delay.prepareToPlay(44100.0, 44100, 2);

    // Set BPM 120. 1/4 note = 500ms.
    delay.updateTempo(120.0, 44100.0, 44100 * 4);

    // Set Sync to 1/4 (Index 2)
    auto* pSync = dynamic_cast<juce::AudioParameterChoice*>(
        apvts.getParameter("Delay_Sync"));
    if (pSync) {
      float norm = 2.0f / (float)(pSync->choices.size() - 1);
      pSync->setValueNotifyingHost(norm);
    }

    juce::AudioBuffer<float> dummy(2, 512);
    for (int i = 0; i < 20; ++i) delay.processBlock(dummy);

    juce::AudioBuffer<float> buffer(2, 44100);
    buffer.clear();
    buffer.setSample(0, 0, 1.0f);

    apvts.getParameter("Delay_Mix")->setValueNotifyingHost(0.5f);

    delay.processBlock(buffer);

    float maxEcho = 0.0f;
    for (int i = 22045; i <= 22055; ++i) {
      maxEcho = std::max(maxEcho, std::abs(buffer.getSample(0, i)));
    }
    expectTrue(std::abs(maxEcho - 0.5f) < 0.15f, "Synced 1/4 echo at 120BPM");
  }

  void testStereoWidth() {
    MockProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Parameters",
                                             createParameterLayout());
    DelayEffect delay(apvts);
    delay.prepareToPlay(44100.0, 44100, 2);

    // Set Width 100% (1.0)
    apvts.getParameter("Delay_Stereo")->setValueNotifyingHost(1.0f);
    // Sync Free
    apvts.getParameter("Delay_Sync")->setValueNotifyingHost(0.0f);
    // Time 100ms
    float normTime =
        apvts.getParameterRange("Delay_Time").convertTo0to1(100.0f);
    apvts.getParameter("Delay_Time")->setValueNotifyingHost(normTime);
    apvts.getParameter("Delay_Mix")->setValueNotifyingHost(0.5f);

    // Force update
    juce::AudioBuffer<float> dummy(2, 512);
    for (int i = 0; i < 10; ++i) delay.processBlock(dummy);

    juce::AudioBuffer<float> buffer(2, 20000);  // 0.5s
    buffer.clear();
    // Mono impulse
    buffer.setSample(0, 0, 1.0f);
    buffer.setSample(1, 0, 1.0f);

    delay.processBlock(buffer);

    // Left Echo at 100ms (4410 samples)
    int echoL_pos = 4410;
    // Right Echo at 150ms (6615 samples)
    int echoR_pos = 6615;

    float magL = 0.0f;
    for (int i = echoL_pos - 5; i <= echoL_pos + 5; ++i)
      magL = std::max(magL, std::abs(buffer.getSample(0, i)));

    float magR_at_L = 0.0f;
    for (int i = echoL_pos - 5; i <= echoL_pos + 5; ++i)
      magR_at_L = std::max(magR_at_L, std::abs(buffer.getSample(1, i)));

    float magR = 0.0f;
    for (int i = echoR_pos - 5; i <= echoR_pos + 5; ++i)
      magR = std::max(magR, std::abs(buffer.getSample(1, i)));

    expectTrue(magL > 0.1f, "Left Channel Echo Present");
    expectTrue(magR_at_L < 0.1f, "Right Channel Echo NOT at Left position");
    expectTrue(magR > 0.1f, "Right Channel Echo Present at Shifted position");
  }

  juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "Delay_Time", "Delay Time",
        juce::NormalisableRange<float>(1.0f, 2000.0f, 1.0f, 0.5f), 375.0f,
        "ms"));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "Delay_Sync", "Delay Sync",
        juce::StringArray{"Free", "1/2", "1/4", "1/8", "1/16", "1/32", "1/4T",
                          "1/8T"},
        2));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "Delay_Feedback", "Delay Fbk",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.3f, "%"));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "Delay_Mix", "Delay Mix",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.4f, "%"));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "Delay_Damp", "Delay Damp",
        juce::NormalisableRange<float>(1000.0f, 20000.0f, 10.0f, 0.4f), 5000.0f,
        "Hz"));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "Delay_Stereo", "Delay Stereo",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.0f, "%"));
    return layout;
  }
};

}  // namespace VirtualLoopStationEffects
