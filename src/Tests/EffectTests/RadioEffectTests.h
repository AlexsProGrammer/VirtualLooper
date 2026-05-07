/*
  ==============================================================================

    RadioEffectTests.h
    Created: 29 Jan 2026
    Author:  VirtualLooper Agent

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include "../../Effects/Input/RadioEffect.h"
#include "../TestSuite.h"

class RadioEffectTests : public TestSuite {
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
    const juce::String getName() const override { return "MockRadio"; }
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
  RadioEffectTests() : TestSuite("Radio Effect Tests") {
    registerTest("Initialization", [this]() { testInitialization(); });
    registerTest("Noise Generation", [this]() { testNoiseGeneration(); });
    registerTest("Bandwidth Limiting", [this]() { testBandwidthLimiting(); });
    registerTest("Distortion Processing",
                 [this]() { testDistortionProcessing(); });
  }

 private:
  juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout params;
    params.add(std::make_unique<juce::AudioParameterFloat>(
        "RadioFreqLow", "Low Cut", 100.0f, 1000.0f, 400.0f));
    params.add(std::make_unique<juce::AudioParameterFloat>(
        "RadioFreqHigh", "High Cut", 1000.0f, 8000.0f, 3000.0f));
    params.add(std::make_unique<juce::AudioParameterFloat>(
        "RadioDistortion", "Breakup", 0.0f, 24.0f, 0.0f));
    params.add(std::make_unique<juce::AudioParameterFloat>(
        "RadioNoise", "Static", 0.0f, 1.0f, 0.1f));
    params.add(std::make_unique<juce::AudioParameterFloat>(
        "RadioCompress", "Squash", 0.0f, 100.0f, 0.0f));
    params.add(std::make_unique<juce::AudioParameterFloat>("RadioMix", "Mix",
                                                           0.0f, 1.0f, 1.0f));
    return params;
  }

  void testInitialization() {
    MockProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Parameters",
                                             createParameterLayout());
    VirtualLoopStationEffects::RadioEffect radio(apvts);

    radio.prepareToPlay(44100.0, 512, 2);
    expectTrue(true, "RadioEffect initialized without crashing");
  }

  void testNoiseGeneration() {
    MockProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Parameters",
                                             createParameterLayout());
    VirtualLoopStationEffects::RadioEffect radio(apvts);
    radio.prepareToPlay(44100.0, 512, 2);

    // Maximize Noise, Full Mix
    auto* noiseParam = apvts.getParameter("RadioNoise");
    noiseParam->setValueNotifyingHost(1.0f);  // Max noise

    auto* mixParam = apvts.getParameter("RadioMix");
    mixParam->setValueNotifyingHost(1.0f);  // Full Wet

    juce::AudioBuffer<float> buffer(2, 512);
    buffer.clear();  // Silence input

    // Process a few blocks to let smoother ramp up
    radio.processBlock(buffer);
    radio.processBlock(buffer);
    radio.processBlock(buffer);

    float rms = buffer.getRMSLevel(0, 0, 512);
    expectTrue(rms > 0.001f, "Output contains noise signal (RMS > 0.001)");
  }

  void testBandwidthLimiting() {
    MockProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Parameters",
                                             createParameterLayout());
    VirtualLoopStationEffects::RadioEffect radio(apvts);
    radio.prepareToPlay(44100.0, 512, 2);

    // Set High Cut very low (1000 Hz)
    // Parameter range 1000-8000. Value 0.0 -> 1000 Hz.
    auto* freqHighParam = apvts.getParameter("RadioFreqHigh");
    freqHighParam->setValueNotifyingHost(0.0f);

    // Distortion 0, Noise 0
    apvts.getParameter("RadioDistortion")->setValueNotifyingHost(0.0f);
    apvts.getParameter("RadioNoise")->setValueNotifyingHost(0.0f);

    juce::AudioBuffer<float> buffer(2, 512);
    // Generate high freq sine (5000Hz)
    for (int i = 0; i < 512; ++i) {
      buffer.setSample(0, i,
                       std::sin(2.0f * juce::MathConstants<float>::pi *
                                5000.0f * i / 44100.0f));
      buffer.setSample(1, i, buffer.getSample(0, i));
    }
    float inputRMS = buffer.getRMSLevel(0, 0, 512);

    radio.processBlock(buffer);

    float outputRMS = buffer.getRMSLevel(0, 0, 512);

    // Expect significant attenuation
    expectTrue(outputRMS < inputRMS * 0.5f,
               "High frequency signal attenuated by Low Pass filter");
  }

  void testDistortionProcessing() {
    MockProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Parameters",
                                             createParameterLayout());
    VirtualLoopStationEffects::RadioEffect radio(apvts);
    radio.prepareToPlay(44100.0, 512, 2);

    // Max Distortion
    apvts.getParameter("RadioDistortion")
        ->setValueNotifyingHost(1.0f);  // MaxdB
    apvts.getParameter("RadioNoise")->setValueNotifyingHost(0.0f);

    juce::AudioBuffer<float> buffer(2, 512);
    // Sine wave
    for (int i = 0; i < 512; ++i) {
      buffer.setSample(0, i,
                       0.5f * std::sin(2.0f * juce::MathConstants<float>::pi *
                                       440.0f * i / 44100.0f));
      buffer.setSample(1, i, buffer.getSample(0, i));
    }

    // Process
    radio.processBlock(buffer);

    // Check if it processed (just not crashing and not silence)
    float rms = buffer.getRMSLevel(0, 0, 512);
    expectTrue(rms > 0.0f, "Distortion processed without silencing output");
  }
};
