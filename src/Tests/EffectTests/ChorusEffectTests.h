/*
  ==============================================================================

    ChorusEffectTests.h
    Created: 29 Jan 2026
    Author:  VirtualLooper Agent

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include "../../Effects/Input/ChorusEffect.h"
#include "../TestSuite.h"

class ChorusEffectTests : public TestSuite {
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
  ChorusEffectTests() : TestSuite("Chorus Effect Tests") {
    registerTest("Initialization", [this]() { testInitialization(); });
    registerTest("Processing", [this]() { testProcessing(); });
    registerTest("Stereo Width", [this]() { testStereoWidth(); });
    registerTest("Parameter Modulation",
                 [this]() { testParameterModulation(); });
  }

 private:
  juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout params;
    params.add(std::make_unique<juce::AudioParameterFloat>("ChorusRate", "Rate",
                                                           0.1f, 10.0f, 1.5f));
    params.add(std::make_unique<juce::AudioParameterFloat>(
        "ChorusDepth", "Depth", 0.0f, 1.0f, 0.25f));
    params.add(std::make_unique<juce::AudioParameterFloat>(
        "ChorusCentre", "Centre", 5.0f, 30.0f, 15.0f));
    params.add(std::make_unique<juce::AudioParameterFloat>("ChorusMix", "Mix",
                                                           0.0f, 1.0f, 0.5f));
    params.add(std::make_unique<juce::AudioParameterFloat>(
        "ChorusWidth", "Width", 0.0f, 1.0f, 1.0f));
    params.add(std::make_unique<juce::AudioParameterFloat>(
        "ChorusFeedback", "Feedback", 0.0f, 0.9f, 0.0f));
    return params;
  }

  void testInitialization() {
    MockProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Parameters",
                                             createParameterLayout());

    VirtualLoopStationEffects::ChorusEffect chorus(apvts);
    chorus.prepareToPlay(44100.0, 512, 2);

    // Check initial values match defaults via getParameterValue (normalized)
    // Rate 1.5 in 0.1-10.0 -> (1.5-0.1)/9.9 = 1.4/9.9 = 0.1414
    expectNear(chorus.getParameterValue(0), (1.5f - 0.1f) / 9.9f, 1e-5,
               "Initial Rate Normalized");
    expectNear(chorus.getParameterValue(1), 0.25, 1e-5,
               "Initial Depth Normalized");
  }

  void testProcessing() {
    MockProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Parameters",
                                             createParameterLayout());
    VirtualLoopStationEffects::ChorusEffect chorus(apvts);
    chorus.prepareToPlay(44100.0, 512, 2);

    juce::AudioBuffer<float> buffer(2, 512);

    // Create a sine wave
    for (int i = 0; i < 512; ++i) {
      float sample = std::sin(i * 0.1f);
      buffer.setSample(0, i, sample);
      buffer.setSample(1, i, sample);
    }

    // Copy for comparison
    juce::AudioBuffer<float> original;
    original.makeCopyOf(buffer);

    // Set Mix to 0.5 (default) so we hear effect
    chorus.processBlock(buffer);

    // Check if buffer changed
    bool differenceFound = false;
    for (int i = 0; i < 512; ++i) {
      if (std::abs(buffer.getSample(0, i) - original.getSample(0, i)) >
          0.0001f) {
        differenceFound = true;
        break;
      }
    }

    expectTrue(differenceFound, "Buffer content modified by Chorus");

    // Check for silence (should not be silent)
    float rms = buffer.getRMSLevel(0, 0, 512);
    expectTrue(rms > 0.01f, "Output is not silent");
  }

  void testStereoWidth() {
    // Init with Width = 1.0
    MockProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Parameters",
                                             createParameterLayout());

    // Set Width to 1.0
    auto* widthParam = apvts.getParameter("ChorusWidth");
    widthParam->setValueNotifyingHost(1.0f);

    // Set Mix to 1.0 (wet only)
    auto* mixParam = apvts.getParameter("ChorusMix");
    mixParam->setValueNotifyingHost(1.0f);

    VirtualLoopStationEffects::ChorusEffect chorus(apvts);
    chorus.prepareToPlay(44100.0, 512, 2);

    juce::AudioBuffer<float> buffer(2, 512);
    // Identical input for L and R
    for (int i = 0; i < 512; ++i) {
      float sample = std::sin(i * 0.1f);
      buffer.setSample(0, i, sample);
      buffer.setSample(1, i, sample);
    }

    // Need enough samples for LFO to diverge.
    // Process a few blocks to get past initial smoothing or LFO start
    juce::AudioBuffer<float> dummy(2, 512);
    chorus.processBlock(dummy);
    chorus.processBlock(dummy);

    chorus.processBlock(buffer);

    // With Width=1.0 and identical input, outputs should differ due to LFO
    // phase offset
    bool stereoDiff = false;
    for (int i = 0; i < 512; ++i) {
      if (std::abs(buffer.getSample(0, i) - buffer.getSample(1, i)) > 0.0001f) {
        stereoDiff = true;
        break;
      }
    }

    expectTrue(stereoDiff, "Stereo channels differ when Width is 1.0");
  }

  void testParameterModulation() {
    MockProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Parameters",
                                             createParameterLayout());
    VirtualLoopStationEffects::ChorusEffect chorus(apvts);
    chorus.prepareToPlay(44100.0, 512, 2);

    // Test setParameterValue (normalized)
    chorus.setParameterValue(1, 0.8f);  // Depth
    expectNear(chorus.getParameterValue(1), 0.8, 1e-5,
               "Depth parameter set/get match");

    chorus.setParameterValue(3, 0.2f);  // Mix
    expectNear(chorus.getParameterValue(3), 0.2, 1e-5,
               "Mix parameter set/get match");
  }
};
