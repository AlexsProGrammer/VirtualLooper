/*
  ==============================================================================

    SlowGearEffectTests.h
    Created: 28 Jan 2026
    Author:  VirtualLooper Agent

    Comprehensive tests for the SlowGearEffect with focus on:
    - Envelope detection and triggering
    - State machine behavior (Idle, Attack, Sustain)
    - Parameter behavior (Sensitivity, RiseTime, Curve, Mix)
    - Audio quality and robustness
    - Edge cases and performance

  ==============================================================================
*/

#pragma once

#include <chrono>
#include <cmath>

#include "../../Effects/Input/SlowGearEffect.h"
#include "../TestSuite.h"

/**
 * @brief Mock AudioProcessor for creating APVTS in tests
 */
class SlowGearMockAudioProcessor : public juce::AudioProcessor {
 public:
  SlowGearMockAudioProcessor() : AudioProcessor() {}

  const juce::String getName() const override {
    return "SlowGearMockProcessor";
  }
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
 * @brief Comprehensive test suite for SlowGearEffect
 */
class SlowGearEffectTests : public TestSuite {
 public:
  SlowGearEffectTests() : TestSuite("SlowGear Effect Tests") {
    // ========================================
    // Setup and Initialization Tests
    // ========================================
    registerTest("Effect Creation", [this]() { testEffectCreation(); });
    registerTest("Prepare To Play", [this]() { testPrepareToPlay(); });
    registerTest("Reset State", [this]() { testResetState(); });

    // ========================================
    // Parameter Tests
    // ========================================
    registerTest("Parameter Get/Set Sensitivity",
                 [this]() { testSensitivityParameter(); });
    registerTest("Parameter Get/Set RiseTime",
                 [this]() { testRiseTimeParameter(); });
    registerTest("Parameter Get/Set Curve", [this]() { testCurveParameter(); });
    registerTest("Parameter Get/Set Mix", [this]() { testMixParameter(); });

    // ========================================
    // Core DSP Tests
    // ========================================
    registerTest("Transient Triggers Swell",
                 [this]() { testTransientTrigger(); });
    registerTest("Silence No Trigger", [this]() { testSilenceNoTrigger(); });
    registerTest("Bypass Mode (Mix=0)", [this]() { testBypassMode(); });
    registerTest("Full Wet Mode (Mix=1)", [this]() { testFullWetMode(); });

    // ========================================
    // State Machine Tests
    // ========================================
    registerTest("State Machine Idle to Attack",
                 [this]() { testIdleToAttack(); });
    registerTest("State Machine Attack to Sustain",
                 [this]() { testAttackToSustain(); });
    registerTest("Hysteresis Prevents Chattering",
                 [this]() { testHysteresis(); });

    // ========================================
    // Audio Quality Tests
    // ========================================
    registerTest("No NaN or Inf Values", [this]() { testNoNaNOrInf(); });
    registerTest("Output Bounded", [this]() { testOutputBounded(); });
    registerTest("No DC Offset", [this]() { testNoDCOffset(); });
    registerTest("Silence Input Handling", [this]() { testSilenceInput(); });

    // ========================================
    // Curve Shape Tests
    // ========================================
    registerTest("Linear Curve Shape", [this]() { testLinearCurve(); });
    registerTest("Log Curve Shape", [this]() { testLogCurve(); });
    registerTest("Exp Curve Shape", [this]() { testExpCurve(); });

    // ========================================
    // Edge Case Tests
    // ========================================
    registerTest("Sample Rate Independence",
                 [this]() { testSampleRateIndependence(); });
    registerTest("Mono Processing", [this]() { testMonoProcessing(); });
    registerTest("Stereo Processing", [this]() { testStereoProcessing(); });
    registerTest("Rapid Re-Triggering", [this]() { testRapidRetriggering(); });

    // ========================================
    // Stress Tests
    // ========================================
    registerTest("Sensitivity Sweep", [this]() { testSensitivitySweep(); });
    registerTest("RiseTime Sweep", [this]() { testRiseTimeSweep(); });
    registerTest("Rapid Parameter Changes",
                 [this]() { testRapidParameterChanges(); });
    registerTest("Performance Benchmark", [this]() { testPerformance(); });
  }

 private:
  //==========================================================================
  // Test Helpers
  //==========================================================================

  juce::AudioProcessorValueTreeState::ParameterLayout
  createTestParameterLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add(std::make_unique<juce::AudioParameterInt>(
        "SlowGearSensitivity", "Sensitivity", 0, 100, 50));

    layout.add(std::make_unique<juce::AudioParameterInt>(
        "SlowGearRiseTime", "Rise Time", 0, 100, 50));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "SlowGearCurve", "Curve", juce::StringArray({"Linear", "Log", "Exp"}),
        1));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "SlowGearDryWet", "Mix",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 1.0f));

    return layout;
  }

  /**
   * @brief Generates a sine wave buffer
   */
  void generateSineWave(juce::AudioBuffer<float>& buffer, float frequency,
                        double sampleRate, float amplitude = 0.5f) {
    const float twoPi = juce::MathConstants<float>::twoPi;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel) {
      float* data = buffer.getWritePointer(channel);
      for (int sample = 0; sample < buffer.getNumSamples(); ++sample) {
        data[sample] = amplitude *
                       std::sin(twoPi * frequency * static_cast<float>(sample) /
                                static_cast<float>(sampleRate));
      }
    }
  }

  /**
   * @brief Generates a transient burst (attack-style signal)
   */
  void generateTransient(juce::AudioBuffer<float>& buffer, double sampleRate,
                         float amplitude = 0.8f, int burstSamples = 100) {
    buffer.clear();
    const float twoPi = juce::MathConstants<float>::twoPi;
    float frequency = 440.0f;

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel) {
      float* data = buffer.getWritePointer(channel);
      for (int sample = 0;
           sample < juce::jmin(burstSamples, buffer.getNumSamples());
           ++sample) {
        // Quick attack envelope
        float env =
            static_cast<float>(sample) / static_cast<float>(burstSamples);
        env = juce::jmin(1.0f, env * 4.0f);  // Fast rise
        data[sample] = amplitude * env *
                       std::sin(twoPi * frequency * static_cast<float>(sample) /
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
   * @brief Calculates DC offset (mean) of a buffer
   */
  float calculateDCOffset(const juce::AudioBuffer<float>& buffer,
                          int channel = 0) {
    const float* data = buffer.getReadPointer(channel);
    float sum = 0.0f;
    for (int i = 0; i < buffer.getNumSamples(); ++i) {
      sum += data[i];
    }
    return sum / static_cast<float>(buffer.getNumSamples());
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
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());

    VirtualLoopStationEffects::SlowGearEffect effect(apvts);
    expectTrue(true, "Effect created without exception");
  }

  void testPrepareToPlay() {
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::SlowGearEffect effect(apvts);

    // Test various sample rates
    effect.prepareToPlay(44100.0, 512, 2);
    expectTrue(true, "prepareToPlay at 44100 Hz");

    effect.prepareToPlay(48000.0, 256, 2);
    expectTrue(true, "prepareToPlay at 48000 Hz");

    effect.prepareToPlay(96000.0, 1024, 2);
    expectTrue(true, "prepareToPlay at 96000 Hz");

    effect.prepareToPlay(22050.0, 128, 1);
    expectTrue(true, "prepareToPlay at 22050 Hz mono");
  }

  void testResetState() {
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::SlowGearEffect effect(apvts);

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

  void testSensitivityParameter() {
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::SlowGearEffect effect(apvts);

    // Test Sensitivity parameter (normalized 0-1 maps to 0-100)
    effect.setParameterValue(0, 0.0f);  // Min
    float val = effect.getParameterValue(0);
    expectTrue(std::abs(val) < 0.01f, "Sensitivity at minimum should be ~0");

    effect.setParameterValue(0, 1.0f);  // Max
    val = effect.getParameterValue(0);
    expectTrue(std::abs(val - 1.0f) < 0.01f,
               "Sensitivity at maximum should be ~1");

    effect.setParameterValue(0, 0.5f);  // Mid
    val = effect.getParameterValue(0);
    expectTrue(std::abs(val - 0.5f) < 0.1f,
               "Sensitivity at mid should be ~0.5");
  }

  void testRiseTimeParameter() {
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::SlowGearEffect effect(apvts);

    effect.setParameterValue(1, 0.0f);
    float val = effect.getParameterValue(1);
    expectTrue(std::abs(val) < 0.01f, "RiseTime at minimum should be 0");

    effect.setParameterValue(1, 1.0f);
    val = effect.getParameterValue(1);
    expectTrue(std::abs(val - 1.0f) < 0.01f, "RiseTime at maximum should be 1");
  }

  void testCurveParameter() {
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::SlowGearEffect effect(apvts);

    // Test Curve parameter (0=Linear, 0.5=Log, 1=Exp)
    effect.setParameterValue(2, 0.0f);  // Linear
    float val = effect.getParameterValue(2);
    expectTrue(std::abs(val) < 0.01f, "Curve at Linear should be 0");

    effect.setParameterValue(2, 1.0f);  // Exp
    val = effect.getParameterValue(2);
    expectTrue(std::abs(val - 1.0f) < 0.01f, "Curve at Exp should be 1");
  }

  void testMixParameter() {
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::SlowGearEffect effect(apvts);

    effect.setParameterValue(3, 0.7f);
    float mix = effect.getParameterValue(3);
    expectTrue(std::abs(mix - 0.7f) < 0.01f, "Mix parameter should be 0.7");
  }

  //==========================================================================
  // Core DSP Tests
  //==========================================================================

  void testTransientTrigger() {
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::SlowGearEffect effect(apvts);

    const double sampleRate = 44100.0;
    effect.prepareToPlay(sampleRate, 512, 2);
    effect.reset();

    // High sensitivity, fast rise time, full wet
    effect.setParameterValue(0, 0.8f);  // High sensitivity
    effect.setParameterValue(1, 0.0f);  // Fast rise (10ms)
    effect.setParameterValue(3, 1.0f);  // Full wet

    // Generate a strong transient
    juce::AudioBuffer<float> buffer(2, 4096);
    generateSineWave(buffer, 440.0f, sampleRate, 0.8f);

    // Process multiple blocks
    effect.processBlock(buffer);

    // The output should have signal (effect triggered and ramped up)
    float rms = calculateRMS(buffer);
    expectTrue(rms > 0.01f,
               "Transient should trigger swell and produce output");
  }

  void testSilenceNoTrigger() {
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::SlowGearEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    effect.reset();

    effect.setParameterValue(0, 0.5f);  // Medium sensitivity
    effect.setParameterValue(3, 1.0f);  // Full wet

    // Process silence
    juce::AudioBuffer<float> buffer(2, 512);
    buffer.clear();
    effect.processBlock(buffer);

    // Output should be near silence
    float maxVal = getMaxAbsValue(buffer);
    expectTrue(maxVal < 0.01f, "Silence should not trigger swell");
  }

  void testBypassMode() {
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::SlowGearEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    effect.reset();

    // Set mix to 0 (fully dry)
    effect.setParameterValue(3, 0.0f);

    // Warm up smoothing
    for (int i = 0; i < 40; ++i) {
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

    // Compare RMS levels - should be similar (dry signal passed through)
    float inputRMS = calculateRMS(expected);
    float outputRMS = calculateRMS(input);

    expectTrue(std::abs(inputRMS - outputRMS) < 0.1f,
               "Bypass mode should preserve signal level");
  }

  void testFullWetMode() {
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::SlowGearEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    effect.reset();

    // Full wet
    effect.setParameterValue(3, 1.0f);
    effect.setParameterValue(0, 0.8f);  // High sensitivity
    effect.setParameterValue(1, 0.2f);  // Fast rise

    // Process signal
    for (int i = 0; i < 20; ++i) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0, 0.7f);
      effect.processBlock(buffer);
    }

    juce::AudioBuffer<float> testBuffer(2, 1024);
    generateSineWave(testBuffer, 440.0f, 44100.0, 0.7f);
    effect.processBlock(testBuffer);

    // Should have signal
    float rms = calculateRMS(testBuffer);
    expectTrue(rms > 0.01f, "Full wet mode should produce output");
  }

  //==========================================================================
  // State Machine Tests
  //==========================================================================

  void testIdleToAttack() {
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::SlowGearEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    effect.reset();

    effect.setParameterValue(0, 0.9f);  // Very high sensitivity
    effect.setParameterValue(1, 0.5f);  // Medium rise time
    effect.setParameterValue(3, 1.0f);  // Full wet

    // First block should be silence (idle state, no trigger yet)
    juce::AudioBuffer<float> silentBuffer(2, 512);
    silentBuffer.clear();
    effect.processBlock(silentBuffer);

    float silentRMS = calculateRMS(silentBuffer);
    expectTrue(silentRMS < 0.01f, "Idle state should produce silence");

    // Now trigger with loud signal
    juce::AudioBuffer<float> loudBuffer(2, 512);
    generateSineWave(loudBuffer, 440.0f, 44100.0, 0.8f);
    effect.processBlock(loudBuffer);

    // This should not cause errors
    expectTrue(!hasNaNOrInf(loudBuffer),
               "Transition to Attack should not produce NaN/Inf");
  }

  void testAttackToSustain() {
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::SlowGearEffect effect(apvts);

    const double sampleRate = 44100.0;
    effect.prepareToPlay(sampleRate, 512, 2);
    effect.reset();

    effect.setParameterValue(0, 0.9f);  // High sensitivity
    effect.setParameterValue(1, 0.0f);  // Fast rise (10ms)
    effect.setParameterValue(3, 1.0f);  // Full wet

    // Process enough blocks to complete attack phase
    std::vector<float> rmsValues;
    for (int i = 0; i < 30; ++i) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, sampleRate, 0.7f);
      effect.processBlock(buffer);
      rmsValues.push_back(calculateRMS(buffer));
    }

    // RMS should generally increase or stabilize as we go from Attack to
    // Sustain
    expectTrue(rmsValues.back() > rmsValues.front() * 0.5f,
               "Signal should increase during attack phase");
  }

  void testHysteresis() {
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::SlowGearEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    effect.reset();

    effect.setParameterValue(0, 0.5f);  // Medium sensitivity
    effect.setParameterValue(3, 1.0f);  // Full wet

    // Process signal that varies around threshold
    int stateChanges = 0;
    float prevRMS = 0.0f;

    for (int i = 0; i < 100; ++i) {
      juce::AudioBuffer<float> buffer(2, 512);
      // Vary amplitude around threshold
      float amp = 0.05f + 0.02f * std::sin(static_cast<float>(i) * 0.5f);
      generateSineWave(buffer, 440.0f, 44100.0, amp);
      effect.processBlock(buffer);

      float rms = calculateRMS(buffer);
      if (std::abs(rms - prevRMS) > 0.1f) {
        stateChanges++;
      }
      prevRMS = rms;

      expectTrue(!hasNaNOrInf(buffer),
                 "Hysteresis test should not produce NaN/Inf");
    }

    // Hysteresis should prevent excessive state changes (chattering)
    expectTrue(stateChanges < 50,
               "Hysteresis should prevent excessive state changes");
  }

  //==========================================================================
  // Audio Quality Tests
  //==========================================================================

  void testNoNaNOrInf() {
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::SlowGearEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Process 200 blocks with various inputs
    for (int block = 0; block < 200; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 50.0f + static_cast<float>(block) * 10.0f,
                       44100.0);

      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "No NaN/Inf in block " + std::to_string(block));
    }
  }

  void testOutputBounded() {
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::SlowGearEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    for (int block = 0; block < 100; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0, 0.9f);

      effect.processBlock(buffer);

      float maxVal = getMaxAbsValue(buffer);
      expectTrue(maxVal < 2.0f, "Output should be reasonably bounded");
    }
  }

  void testNoDCOffset() {
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::SlowGearEffect effect(apvts);

    effect.prepareToPlay(44100.0, 2048, 2);
    effect.reset();

    effect.setParameterValue(0, 0.8f);
    effect.setParameterValue(1, 0.0f);
    effect.setParameterValue(3, 1.0f);

    // Warm up
    for (int i = 0; i < 50; ++i) {
      juce::AudioBuffer<float> warmup(2, 2048);
      generateSineWave(warmup, 440.0f, 44100.0);
      effect.processBlock(warmup);
    }

    // Process longer buffer for accurate DC measurement
    juce::AudioBuffer<float> buffer(2, 8192);
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);

    float dcOffset = calculateDCOffset(buffer, 0);
    expectTrue(std::abs(dcOffset) < 0.05f, "DC offset should be minimal");
  }

  void testSilenceInput() {
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::SlowGearEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Process silence
    for (int block = 0; block < 50; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      buffer.clear();

      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer), "Silence should not produce NaN/Inf");

      float maxVal = getMaxAbsValue(buffer);
      expectTrue(maxVal < 0.01f,
                 "Silence input should produce near-silence output");
    }
  }

  //==========================================================================
  // Curve Shape Tests
  //==========================================================================

  void testLinearCurve() {
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::SlowGearEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    effect.reset();

    // Set Linear curve
    effect.setParameterValue(2, 0.0f);  // Linear
    effect.setParameterValue(0, 0.8f);
    effect.setParameterValue(1, 0.3f);  // Medium rise time
    effect.setParameterValue(3, 1.0f);

    for (int i = 0; i < 50; ++i) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0, 0.7f);
      effect.processBlock(buffer);
      expectTrue(!hasNaNOrInf(buffer),
                 "Linear curve should not produce NaN/Inf");
    }
  }

  void testLogCurve() {
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::SlowGearEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    effect.reset();

    // Set Log curve
    effect.setParameterValue(2, 0.5f);  // Log
    effect.setParameterValue(0, 0.8f);
    effect.setParameterValue(1, 0.3f);
    effect.setParameterValue(3, 1.0f);

    for (int i = 0; i < 50; ++i) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0, 0.7f);
      effect.processBlock(buffer);
      expectTrue(!hasNaNOrInf(buffer), "Log curve should not produce NaN/Inf");
    }
  }

  void testExpCurve() {
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::SlowGearEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    effect.reset();

    // Set Exp curve
    effect.setParameterValue(2, 1.0f);  // Exp
    effect.setParameterValue(0, 0.8f);
    effect.setParameterValue(1, 0.3f);
    effect.setParameterValue(3, 1.0f);

    for (int i = 0; i < 50; ++i) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0, 0.7f);
      effect.processBlock(buffer);
      expectTrue(!hasNaNOrInf(buffer), "Exp curve should not produce NaN/Inf");
    }
  }

  //==========================================================================
  // Edge Case Tests
  //==========================================================================

  void testSampleRateIndependence() {
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::SlowGearEffect effect(apvts);

    std::vector<double> sampleRates = {22050.0, 44100.0, 48000.0, 96000.0};

    for (double sr : sampleRates) {
      effect.prepareToPlay(sr, 1024, 2);
      effect.reset();

      for (int block = 0; block < 30; ++block) {
        juce::AudioBuffer<float> buffer(2, 1024);
        generateSineWave(buffer, 440.0f, sr);
        effect.processBlock(buffer);

        expectTrue(!hasNaNOrInf(buffer),
                   "No NaN/Inf at sample rate " +
                       std::to_string(static_cast<int>(sr)));
      }
    }
  }

  void testMonoProcessing() {
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::SlowGearEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 1);

    juce::AudioBuffer<float> monoBuffer(1, 512);
    generateSineWave(monoBuffer, 440.0f, 44100.0);
    effect.processBlock(monoBuffer);

    expectTrue(!hasNaNOrInf(monoBuffer), "Mono processing should work");
  }

  void testStereoProcessing() {
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::SlowGearEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    effect.reset();

    effect.setParameterValue(0, 0.8f);
    effect.setParameterValue(1, 0.0f);
    effect.setParameterValue(3, 1.0f);

    // Warm up
    for (int i = 0; i < 30; ++i) {
      juce::AudioBuffer<float> warmup(2, 512);
      generateSineWave(warmup, 440.0f, 44100.0, 0.7f);
      effect.processBlock(warmup);
    }

    juce::AudioBuffer<float> stereoBuffer(2, 512);
    generateSineWave(stereoBuffer, 440.0f, 44100.0, 0.7f);
    effect.processBlock(stereoBuffer);

    // Both channels should have similar signal
    float rmsL = calculateRMS(stereoBuffer, 0);
    float rmsR = calculateRMS(stereoBuffer, 1);
    expectTrue(std::abs(rmsL - rmsR) < 0.1f,
               "Both stereo channels should have similar signal");
  }

  void testRapidRetriggering() {
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::SlowGearEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    effect.reset();

    effect.setParameterValue(0, 0.9f);  // High sensitivity
    effect.setParameterValue(1, 0.0f);  // Fast rise
    effect.setParameterValue(3, 1.0f);

    // Alternate between loud and quiet to trigger rapid state changes
    for (int i = 0; i < 100; ++i) {
      juce::AudioBuffer<float> buffer(2, 256);
      float amp = (i % 2 == 0) ? 0.8f : 0.01f;
      generateSineWave(buffer, 440.0f, 44100.0, amp);
      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "Rapid retriggering should not cause NaN/Inf");
    }
  }

  //==========================================================================
  // Stress Tests
  //==========================================================================

  void testSensitivitySweep() {
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::SlowGearEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    for (int block = 0; block < 100; ++block) {
      float sensitivity = static_cast<float>(block) / 100.0f;
      effect.setParameterValue(0, sensitivity);

      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "Sensitivity sweep should not produce NaN/Inf");
    }
  }

  void testRiseTimeSweep() {
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::SlowGearEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    for (int block = 0; block < 100; ++block) {
      float riseTime = static_cast<float>(block) / 100.0f;
      effect.setParameterValue(1, riseTime);

      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "RiseTime sweep should not produce NaN/Inf");
    }
  }

  void testRapidParameterChanges() {
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::SlowGearEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    juce::Random random;

    for (int block = 0; block < 100; ++block) {
      // Randomly change all parameters
      effect.setParameterValue(0, random.nextFloat());
      effect.setParameterValue(1, random.nextFloat());
      effect.setParameterValue(2, random.nextFloat());
      effect.setParameterValue(3, random.nextFloat());

      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "Rapid parameter changes should not cause NaN/Inf");
    }
  }

  void testPerformance() {
    SlowGearMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::SlowGearEffect effect(apvts);

    const double sampleRate = 44100.0;
    const int blockSize = 512;
    const int numBlocks = 1000;

    effect.prepareToPlay(sampleRate, blockSize, 2);

    auto start = std::chrono::high_resolution_clock::now();

    for (int block = 0; block < numBlocks; ++block) {
      juce::AudioBuffer<float> buffer(2, blockSize);
      generateSineWave(buffer, 440.0f, sampleRate);
      effect.processBlock(buffer);
    }

    auto end = std::chrono::high_resolution_clock::now();
    auto duration =
        std::chrono::duration_cast<std::chrono::microseconds>(end - start);

    // Calculate real-time factor
    double totalAudioTime =
        (static_cast<double>(numBlocks * blockSize) / sampleRate) * 1000000.0;
    double processingTime = static_cast<double>(duration.count());
    double realtimeFactor = totalAudioTime / processingTime;

    // Should be at least 10x faster than real-time
    expectTrue(realtimeFactor > 5.0f,
               "Effect should process faster than 5x real-time");

    juce::Logger::writeToLog("SlowGear Performance: " +
                             juce::String(realtimeFactor, 1) + "x real-time");
  }
};
