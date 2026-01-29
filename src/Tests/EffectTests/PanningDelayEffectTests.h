/*
  ==============================================================================

    PanningDelayEffectTests.h
    Created: 29 Jan 2026
    Author:  VirtualLooper Agent

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include "../../Effects/Input/PanningDelayEffect.h"
#include "../TestSuite.h"

namespace VirtualLoopStationEffects {

class PanningDelayEffectTests : public TestSuite {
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
  PanningDelayEffectTests() : TestSuite("Panning Delay Tests") {
    registerTest("Parameters Initialization",
                 [this]() { testInitialization(); });
    registerTest("Ping Pong Flow Logic", [this]() { testPingPongFlow(); });
    registerTest("Stereo Width Control", [this]() { testWidth(); });
  }

 private:
  void testInitialization() {
    MockProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Parameters",
                                             createParameterLayout());
    PanningDelayEffect delay(apvts);

    // Check defaults
    expectTrue(std::abs(apvts.getParameter("PanningDelayTime")->getValue() -
                        0.5f) > 0.0f,
               "Time Param exists");  // Just checks access
    // Raw check
    // Time default 375.0
    expectTrue(std::abs((float)*apvts.getRawParameterValue("PanningDelayTime") -
                        375.0f) < 0.1f,
               "Default Time");
    expectTrue(
        std::abs((float)*apvts.getRawParameterValue("PanningDelayFeedback") -
                 0.4f) < 0.01f,
        "Default Fbk");
    expectTrue(
        std::abs((float)*apvts.getRawParameterValue("PanningDelayWidth") -
                 1.0f) < 0.01f,
        "Default Width");
  }

  void testPingPongFlow() {
    MockProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Parameters",
                                             createParameterLayout());
    PanningDelayEffect delay(apvts);

    // 100ms delay time
    delay.prepareToPlay(44100.0, 44100, 2);

    float timeMs = 100.0f;
    float normTime =
        apvts.getParameterRange("PanningDelayTime").convertTo0to1(timeMs);
    apvts.getParameter("PanningDelayTime")->setValueNotifyingHost(normTime);
    apvts.getParameter("PanningDelaySync")
        ->setValueNotifyingHost(0.0f);  // Free
    apvts.getParameter("PanningDelayFeedback")->setValueNotifyingHost(0.5f);
    apvts.getParameter("PanningDelayMix")->setValueNotifyingHost(0.5f);
    apvts.getParameter("PanningDelayWidth")
        ->setValueNotifyingHost(1.0f);  // Full Ping Pong

    // Run smoothing
    juce::AudioBuffer<float> dummy(2, 512);
    for (int i = 0; i < 50; ++i) delay.processBlock(dummy);

    // Impulse Left Only
    juce::AudioBuffer<float> buffer(2, 20000);  // ~0.5s
    buffer.clear();
    buffer.setSample(0, 0, 1.0f);

    delay.processBlock(buffer);

    // Analysis
    // Expect L echo at 100ms (4410 samples)
    // Expect R echo at 200ms (8820 samples)
    // Expect L echo at 300ms (13230 samples)

    int t1 = 4410;
    int t2 = 8820;
    int t3 = 13230;

    float echo1_L = getMaxMagnitude(buffer, 0, t1, 10);
    float echo1_R = getMaxMagnitude(buffer, 1, t1, 10);

    float echo2_L = getMaxMagnitude(buffer, 0, t2, 10);
    float echo2_R = getMaxMagnitude(buffer, 1, t2, 10);

    float echo3_L = getMaxMagnitude(buffer, 0, t3, 10);
    float echo3_R = getMaxMagnitude(buffer, 1, t3, 10);

    // T1: L should be high, R low (since initial input was L)
    // T1: L should be high, R low (since initial input was L)
    expectTrue(echo1_L > 0.1f, "T1: Left Echo Present");
    expectTrue(echo1_R < 0.05f, "T1: Right Echo Silent");

    // T2: L should be low, R high (Ping Pong)
    expectTrue(echo2_L < 0.05f, "T2: Left Echo Silent");
    expectTrue(echo2_R > 0.01f, "T2: Right Echo Present");

    // T3: L high (Pong Ping)
    expectTrue(echo3_L > 0.01f, "T3: Left Echo Return");
  }

  void testWidth() {
    MockProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Parameters",
                                             createParameterLayout());
    PanningDelayEffect delay(apvts);
    delay.prepareToPlay(44100.0, 44100, 2);

    // Width 0 (Mono)
    apvts.getParameter("PanningDelayWidth")->setValueNotifyingHost(0.0f);
    apvts.getParameter("PanningDelaySync")
        ->setValueNotifyingHost(0.0f);  // Free
    apvts.getParameter("PanningDelayTime")
        ->setValueNotifyingHost(
            apvts.getParameterRange("PanningDelayTime").convertTo0to1(100.0f));
    apvts.getParameter("PanningDelayMix")->setValueNotifyingHost(0.5f);

    juce::AudioBuffer<float> dummy(2, 512);
    for (int i = 0; i < 50; ++i) delay.processBlock(dummy);

    // Impulse L
    juce::AudioBuffer<float> buffer(2, 10000);
    buffer.clear();
    buffer.setSample(0, 0, 1.0f);

    delay.processBlock(buffer);

    int t1 = 4410;
    float echoL = getMaxMagnitude(buffer, 0, t1, 10);
    float echoR = getMaxMagnitude(buffer, 1, t1, 10);

    // With Width 0, Mid = (L+R)/2. Side=0. L=Mid, R=Mid.
    // Echo L=1, R=0 (from delay line state at T1 before width).
    // Mid = 0.5. L=0.5, R=0.5.
    // Actually, if delay line is processed:
    // At T1: delL=1, delR=0.
    // Mid = 0.5. Side=0.5.
    // Width 0 -> wetL = Mid + 0 = 0.5. wetR = Mid - 0 = 0.5.
    // So both should be equal.

    expectTrue(echoL > 0.01f, "Echo Present");
    expectTrue(std::abs(echoL - echoR) < 0.01f,
               "Mono Width results in Equal L/R");
  }

  float getMaxMagnitude(const juce::AudioBuffer<float>& buffer, int channel,
                        int centerSample, int window) {
    float maxMag = 0.0f;
    for (int i = centerSample - window; i <= centerSample + window; ++i) {
      if (i >= 0 && i < buffer.getNumSamples())
        maxMag = std::max(maxMag, std::abs(buffer.getSample(channel, i)));
    }
    return maxMag;
  }

  juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "PanningDelayTime", "Panning Delay Time",
        juce::NormalisableRange<float>(10.0f, 2000.0f, 1.0f, 0.5f), 375.0f,
        "ms"));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "PanningDelaySync", "Panning Delay Sync",
        juce::StringArray{"Free", "1/2", "1/4", "1/8", "1/16", "1/32", "1/4T",
                          "1/8T"},
        2));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "PanningDelayFeedback", "Panning Delay Fbk",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.4f, "%"));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "PanningDelayMix", "Panning Delay Mix",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.5f, "%"));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "PanningDelayDamp", "Panning Delay Damp",
        juce::NormalisableRange<float>(1000.0f, 20000.0f, 10.0f, 0.3f), 5000.0f,
        "Hz"));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "PanningDelayWidth", "Panning Delay Width",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 1.0f, "%"));
    return layout;
  }
};

}  // namespace VirtualLoopStationEffects
