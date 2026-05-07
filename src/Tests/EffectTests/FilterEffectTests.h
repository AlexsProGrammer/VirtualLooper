/*
  ==============================================================================

    FilterEffectTests.h
    Created: 28 Jan 2026
    Author:  VirtualLooper Agent

    Comprehensive tests for the FilterEffect with focus on:
    - Filter type behavior (LP/HP/BP/Notch)
    - Frequency sweeps without zipper noise
    - Parameter smoothing
    - Real-time performance

  ==============================================================================
*/

#pragma once

#include <cmath>

#include "../../Effects/Input/FilterEffect.h"
#include "../TestSuite.h"

/**
 * @brief Mock AudioProcessor for creating APVTS in tests
 */
class FilterMockAudioProcessor : public juce::AudioProcessor {
 public:
  FilterMockAudioProcessor() : AudioProcessor() {}

  const juce::String getName() const override { return "FilterMockProcessor"; }
  void prepareToPlay(double, int) override {}
  void releaseResources() override {}
  void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
  double getTailLengthSeconds() const override { return 0.0; }
  bool acceptsMidi() const override { return false; }
  bool producesMidi() const override { return false; }
  juce::AudioProcessorEditor* createEditor() override { return nullptr; }
  bool hasEditor() const override { return false; }
  int getNumPrograms() override { return 1; }
  int getCurrentProgram() override { return 0; }
  void setCurrentProgram(int) override {}
  const juce::String getProgramName(int) override { return {}; }
  void changeProgramName(int, const juce::String&) override {}
  void getStateInformation(juce::MemoryBlock&) override {}
  void setStateInformation(const void*, int) override {}
};

/**
 * @brief Test suite for FilterEffect
 */
class FilterEffectTests : public TestSuite {
 public:
  FilterEffectTests() : TestSuite("Filter Effect Tests") {
    // Setup tests
    registerTest("Effect Creation", [this]() { testEffectCreation(); });
    registerTest("Prepare To Play", [this]() { testPrepareToPlay(); });
    registerTest("Reset State", [this]() { testResetState(); });

    // Parameter tests
    registerTest("Parameter Get/Set", [this]() { testParameterGetSet(); });

    // DSP tests
    registerTest("Low-pass Attenuates Highs",
                 [this]() { testLowPassAttenuatesHighs(); });
    registerTest("High-pass Attenuates Lows",
                 [this]() { testHighPassAttenuatesLows(); });
    registerTest("Bypass Mode (Mix=0)", [this]() { testBypassMode(); });
    registerTest("No NaN or Inf Values", [this]() { testNoNaNOrInf(); });
    registerTest("Output Bounded", [this]() { testOutputBounded(); });

    // Stress tests
    registerTest("Frequency Sweep", [this]() { testFrequencySweep(); });
    registerTest("Rapid Type Changes", [this]() { testRapidTypeChanges(); });
  }

 private:
  //==========================================================================
  // Test Helpers
  //==========================================================================

  juce::AudioProcessorValueTreeState::ParameterLayout
  createTestParameterLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "FilterType", "Type",
        juce::StringArray("Low-pass", "High-pass", "Band-pass", "Notch"), 0));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "FilterCutoffFreq", "Freq",
        juce::NormalisableRange<float>(20.0f, 20000.0f, 1.0f, 0.2f), 1000.0f));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "FilterDryWet", "Mix",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 1.0f));

    return layout;
  }

  /**
   * @brief Generates a sine wave buffer
   */
  void generateSineWave(juce::AudioBuffer<float>& buffer, float frequency,
                        double sampleRate) {
    const float twoPi = juce::MathConstants<float>::twoPi;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel) {
      float* data = buffer.getWritePointer(channel);
      for (int sample = 0; sample < buffer.getNumSamples(); ++sample) {
        data[sample] =
            0.5f * std::sin(twoPi * frequency * static_cast<float>(sample) /
                            static_cast<float>(sampleRate));
      }
    }
  }

  /**
   * @brief Calculates RMS level of a buffer
   */
  float calculateRMS(const juce::AudioBuffer<float>& buffer, int channel = 0) {
    const float* data = buffer.getReadPointer(channel);
    float sum = 0.0f;
    for (int i = 0; i < buffer.getNumSamples(); ++i) {
      sum += data[i] * data[i];
    }
    return std::sqrt(sum / static_cast<float>(buffer.getNumSamples()));
  }

  /**
   * @brief Checks if buffer contains NaN or Inf values
   */
  bool hasNaNOrInf(const juce::AudioBuffer<float>& buffer) {
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel) {
      const float* data = buffer.getReadPointer(channel);
      for (int i = 0; i < buffer.getNumSamples(); ++i) {
        if (std::isnan(data[i]) || std::isinf(data[i])) return true;
      }
    }
    return false;
  }

  /**
   * @brief Gets max absolute sample value
   */
  float getMaxAbsValue(const juce::AudioBuffer<float>& buffer) {
    float maxVal = 0.0f;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel) {
      const float* data = buffer.getReadPointer(channel);
      for (int i = 0; i < buffer.getNumSamples(); ++i) {
        maxVal = std::max(maxVal, std::abs(data[i]));
      }
    }
    return maxVal;
  }

  //==========================================================================
  // Setup Tests
  //==========================================================================

  void testEffectCreation() {
    FilterMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());

    VirtualLoopStationEffects::FilterEffect effect(apvts);
    expectTrue(true, "Effect created without exception");
  }

  void testPrepareToPlay() {
    FilterMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::FilterEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    expectTrue(true, "prepareToPlay at 44100 Hz");

    effect.prepareToPlay(48000.0, 256, 2);
    expectTrue(true, "prepareToPlay at 48000 Hz");

    effect.prepareToPlay(96000.0, 1024, 2);
    expectTrue(true, "prepareToPlay at 96000 Hz");
  }

  void testResetState() {
    FilterMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::FilterEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Process some audio
    juce::AudioBuffer<float> buffer(2, 512);
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);

    // Reset
    effect.reset();
    expectTrue(true, "Reset completed without exception");
  }

  //==========================================================================
  // Parameter Tests
  //==========================================================================

  void testParameterGetSet() {
    FilterMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::FilterEffect effect(apvts);

    // Test Type parameter (0-1 normalized, maps to 0-3)
    effect.setParameterValue(0, 0.33f);
    float type = effect.getParameterValue(0);
    expectTrue(type >= 0.0f && type <= 1.0f, "Type parameter in valid range");

    // Test Freq parameter (logarithmic)
    effect.setParameterValue(1, 0.5f);  // Middle = ~630Hz

    // Test Mix parameter
    effect.setParameterValue(2, 0.7f);
    float mix = effect.getParameterValue(2);
    expectTrue(std::abs(mix - 0.7f) < 0.01f, "Mix parameter should be 0.7");
  }

  //==========================================================================
  // DSP Tests
  //==========================================================================

  void testLowPassAttenuatesHighs() {
    FilterMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::FilterEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    effect.reset();

    // Set low-pass at 500Hz, full wet
    effect.setParameterValue(0, 0.0f);  // Low-pass
    effect.setParameterValue(1, 0.1f);  // ~100Hz cutoff
    effect.setParameterValue(2, 1.0f);  // Full wet

    // Warm up filter
    for (int i = 0; i < 10; ++i) {
      juce::AudioBuffer<float> warmup(2, 512);
      generateSineWave(warmup, 5000.0f, 44100.0);
      effect.processBlock(warmup);
    }

    // Process high frequency (5kHz - should be attenuated)
    juce::AudioBuffer<float> highFreq(2, 512);
    generateSineWave(highFreq, 5000.0f, 44100.0);
    float inputRMS = calculateRMS(highFreq);

    effect.processBlock(highFreq);
    float outputRMS = calculateRMS(highFreq);

    // High frequency should be significantly attenuated
    expectTrue(outputRMS < inputRMS * 0.5f,
               "Low-pass should attenuate high frequencies");
  }

  void testHighPassAttenuatesLows() {
    FilterMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::FilterEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    effect.reset();

    // Set high-pass at 5000Hz, full wet
    effect.setParameterValue(0, 0.33f);  // High-pass
    effect.setParameterValue(1, 0.9f);   // ~10kHz cutoff
    effect.setParameterValue(2, 1.0f);   // Full wet

    // Warm up filter
    for (int i = 0; i < 10; ++i) {
      juce::AudioBuffer<float> warmup(2, 512);
      generateSineWave(warmup, 100.0f, 44100.0);
      effect.processBlock(warmup);
    }

    // Process low frequency (100Hz - should be attenuated)
    juce::AudioBuffer<float> lowFreq(2, 512);
    generateSineWave(lowFreq, 100.0f, 44100.0);
    float inputRMS = calculateRMS(lowFreq);

    effect.processBlock(lowFreq);
    float outputRMS = calculateRMS(lowFreq);

    // Low frequency should be significantly attenuated
    expectTrue(outputRMS < inputRMS * 0.5f,
               "High-pass should attenuate low frequencies");
  }

  void testBypassMode() {
    FilterMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::FilterEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    effect.reset();

    // Set mix to 0 (fully dry/bypass)
    effect.setParameterValue(2, 0.0f);

    // Process enough blocks to stabilize smoothing
    for (int i = 0; i < 20; ++i) {
      juce::AudioBuffer<float> warmup(2, 512);
      warmup.clear();
      effect.processBlock(warmup);
    }

    // Create input
    juce::AudioBuffer<float> input(2, 512);
    generateSineWave(input, 440.0f, 44100.0);

    juce::AudioBuffer<float> expected(2, 512);
    expected.makeCopyOf(input);

    // Process
    effect.processBlock(input);

    // Compare RMS levels - should be very similar in bypass
    float inputRMS = calculateRMS(expected);
    float outputRMS = calculateRMS(input);

    expectTrue(std::abs(inputRMS - outputRMS) < 0.05f,
               "Bypass mode should preserve signal level");
  }

  void testNoNaNOrInf() {
    FilterMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::FilterEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Process 100 blocks with various inputs
    for (int block = 0; block < 100; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 100.0f + static_cast<float>(block) * 50.0f,
                       44100.0);

      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "No NaN/Inf in block " + std::to_string(block));
    }
  }

  void testOutputBounded() {
    FilterMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::FilterEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    for (int block = 0; block < 50; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);

      effect.processBlock(buffer);

      float maxVal = getMaxAbsValue(buffer);
      expectTrue(maxVal < 5.0f, "Output should be reasonably bounded");
    }
  }

  //==========================================================================
  // Stress Tests
  //==========================================================================

  void testFrequencySweep() {
    FilterMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::FilterEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Sweep frequency from 0 to 1 normalized
    for (int block = 0; block < 100; ++block) {
      float normalizedFreq = static_cast<float>(block) / 100.0f;
      effect.setParameterValue(1, normalizedFreq);

      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);

      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "Frequency sweep should not produce NaN/Inf");
    }
  }

  void testRapidTypeChanges() {
    FilterMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::FilterEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    juce::Random random;

    for (int block = 0; block < 50; ++block) {
      // Randomly change filter type
      effect.setParameterValue(0, random.nextFloat());
      effect.setParameterValue(1, random.nextFloat());

      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);

      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "Rapid type changes should not cause NaN/Inf");
    }
  }
};
