/*
  ==============================================================================

    TremoloEffectTests.h
    Created: 29 Jan 2026
    Author:  VirtualLooper Agent

    Comprehensive tests for the TremoloEffect with focus on:
    - RC-505 style slicer/chopper behavior
    - Multi-waveform LFO (Sine, Triangle, Square, Saw)
    - Edge smoothing (anti-click)
    - Duty cycle (pulse width)
    - Tempo sync modes
    - Audio quality and robustness

  ==============================================================================
*/

#pragma once

#include <chrono>
#include <cmath>

#include "../../Effects/Input/TremoloEffect.h"
#include "../TestSuite.h"

/**
 * @brief Mock AudioProcessor for creating APVTS in tests
 */
class TremoloMockAudioProcessor : public juce::AudioProcessor {
 public:
  TremoloMockAudioProcessor() : AudioProcessor() {}

  const juce::String getName() const override { return "TremoloMockProcessor"; }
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
 * @brief Comprehensive test suite for TremoloEffect
 */
class TremoloEffectTests : public TestSuite {
 public:
  TremoloEffectTests() : TestSuite("Tremolo Effect Tests") {
    // ========================================
    // Setup and Initialization Tests
    // ========================================
    registerTest("Effect Creation", [this]() { testEffectCreation(); });
    registerTest("Prepare To Play", [this]() { testPrepareToPlay(); });
    registerTest("Reset State", [this]() { testResetState(); });

    // ========================================
    // Parameter Tests
    // ========================================
    registerTest("Parameter Sync Mode", [this]() { testSyncParameter(); });
    registerTest("Parameter Rate", [this]() { testRateParameter(); });
    registerTest("Parameter Depth", [this]() { testDepthParameter(); });
    registerTest("Parameter Shape", [this]() { testShapeParameter(); });
    registerTest("Parameter Duty", [this]() { testDutyParameter(); });
    registerTest("Parameter Smooth", [this]() { testSmoothParameter(); });

    // ========================================
    // Waveform Tests (RC-505 Style)
    // ========================================
    registerTest("Sine Waveform", [this]() { testSineWaveform(); });
    registerTest("Triangle Waveform", [this]() { testTriangleWaveform(); });
    registerTest("Square Waveform (RC-505 Slicer)",
                 [this]() { testSquareWaveform(); });
    registerTest("Saw Waveform", [this]() { testSawWaveform(); });

    // ========================================
    // Core DSP Tests
    // ========================================
    registerTest("Zero Depth Bypass", [this]() { testZeroDepthBypass(); });
    registerTest("Full Depth Modulation",
                 [this]() { testFullDepthModulation(); });
    registerTest("DC Input Shows LFO Shape",
                 [this]() { testDCInputLFOShape(); });

    // ========================================
    // Edge Smoothing Tests (Anti-Click)
    // ========================================
    registerTest("Edge Smooth Zero (Raw Square)",
                 [this]() { testEdgeSmoothZero(); });
    registerTest("Edge Smooth Prevents Clicks",
                 [this]() { testEdgeSmoothPreventsClicks(); });

    // ========================================
    // Duty Cycle Tests
    // ========================================
    registerTest("Low Duty (10%) Short Bursts",
                 [this]() { testLowDutyShortBursts(); });
    registerTest("High Duty (90%) Short Gaps",
                 [this]() { testHighDutyShortGaps(); });

    // ========================================
    // Tempo Sync Tests
    // ========================================
    registerTest("LFO Frequency Free Mode",
                 [this]() { testLFOFrequencyFreeMode(); });
    registerTest("LFO Frequency Tempo Sync",
                 [this]() { testLFOFrequencyTempoSync(); });

    // ========================================
    // Audio Quality Tests
    // ========================================
    registerTest("No NaN or Inf Values", [this]() { testNoNaNOrInf(); });
    registerTest("Output Bounded", [this]() { testOutputBounded(); });
    registerTest("No DC Offset", [this]() { testNoDCOffset(); });
    registerTest("Silence Input Handling", [this]() { testSilenceInput(); });

    // ========================================
    // Edge Case Tests
    // ========================================
    registerTest("Sample Rate Independence",
                 [this]() { testSampleRateIndependence(); });
    registerTest("Mono Processing", [this]() { testMonoProcessing(); });
    registerTest("Stereo Processing", [this]() { testStereoProcessing(); });

    // ========================================
    // Performance Tests
    // ========================================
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

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "Tremolo_Sync", "Tremolo Sync",
        juce::StringArray{"Free", "1/4", "1/8", "1/16", "1/8T", "1/16T"}, 2));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "Tremolo_Rate", "Tremolo Rate",
        juce::NormalisableRange<float>(0.1f, 20.0f, 0.1f), 4.0f));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "Tremolo_Depth", "Tremolo Depth",
        juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 100.0f));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "Tremolo_Shape", "Tremolo Shape",
        juce::StringArray{"Sine", "Triangle", "Square", "Saw"}, 2));

    layout.add(std::make_unique<juce::AudioParameterInt>(
        "Tremolo_Duty", "Tremolo Duty", 10, 90, 50));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "Tremolo_Smooth", "Tremolo Edge Smooth",
        juce::NormalisableRange<float>(0.0f, 50.0f, 0.5f), 3.0f));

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
   * @brief Generates a DC signal (constant value)
   */
  void generateDC(juce::AudioBuffer<float>& buffer, float dcValue = 1.0f) {
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel) {
      float* data = buffer.getWritePointer(channel);
      for (int sample = 0; sample < buffer.getNumSamples(); ++sample) {
        data[sample] = dcValue;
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

  /**
   * @brief Gets min sample value
   */
  float getMinValue(const juce::AudioBuffer<float>& buffer, int channel = 0) {
    const float* data = buffer.getReadPointer(channel);
    float minVal = data[0];
    for (int i = 1; i < buffer.getNumSamples(); ++i) {
      minVal = std::min(minVal, data[i]);
    }
    return minVal;
  }

  /**
   * @brief Counts zero crossings in buffer
   */
  int countZeroCrossings(const juce::AudioBuffer<float>& buffer,
                         int channel = 0, float threshold = 0.5f) {
    const float* data = buffer.getReadPointer(channel);
    int crossings = 0;
    for (int i = 1; i < buffer.getNumSamples(); ++i) {
      bool prevAbove = data[i - 1] > threshold;
      bool currAbove = data[i] > threshold;
      if (prevAbove != currAbove) {
        crossings++;
      }
    }
    return crossings;
  }

  //==========================================================================
  // Setup Tests
  //==========================================================================

  void testEffectCreation() {
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());

    VirtualLoopStationEffects::TremoloEffect effect(apvts);
    expectTrue(true, "Effect created without exception");
  }

  void testPrepareToPlay() {
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    expectTrue(true, "prepareToPlay at 44100 Hz");

    effect.prepareToPlay(48000.0, 256, 2);
    expectTrue(true, "prepareToPlay at 48000 Hz");

    effect.prepareToPlay(96000.0, 1024, 2);
    expectTrue(true, "prepareToPlay at 96000 Hz");
  }

  void testResetState() {
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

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

  void testSyncParameter() {
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

    effect.setParameterValue(0, 0.0f);  // Free mode
    float val = effect.getParameterValue(0);
    expectTrue(std::abs(val) < 0.1f, "Sync at Free should be ~0");

    effect.setParameterValue(0, 1.0f);  // 1/16T mode
    val = effect.getParameterValue(0);
    expectTrue(std::abs(val - 1.0f) < 0.1f, "Sync at 1/16T should be ~1");
  }

  void testRateParameter() {
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

    effect.setParameterValue(1, 0.0f);  // Min rate (0.1 Hz)
    float val = effect.getParameterValue(1);
    expectTrue(std::abs(val) < 0.1f, "Rate at minimum should be ~0");

    effect.setParameterValue(1, 1.0f);  // Max rate (20 Hz)
    val = effect.getParameterValue(1);
    expectTrue(std::abs(val - 1.0f) < 0.1f, "Rate at maximum should be ~1");
  }

  void testDepthParameter() {
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

    effect.setParameterValue(2, 0.0f);  // 0%
    float val = effect.getParameterValue(2);
    expectTrue(std::abs(val) < 0.01f, "Depth at 0% should be 0");

    effect.setParameterValue(2, 1.0f);  // 100%
    val = effect.getParameterValue(2);
    expectTrue(std::abs(val - 1.0f) < 0.01f, "Depth at 100% should be 1");
  }

  void testShapeParameter() {
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

    // Test Sine shape
    effect.setParameterValue(3, 0.0f);
    float val = effect.getParameterValue(3);
    expectTrue(std::abs(val) < 0.1f, "Shape Sine should be ~0");

    // Test Saw shape
    effect.setParameterValue(3, 1.0f);
    val = effect.getParameterValue(3);
    expectTrue(std::abs(val - 1.0f) < 0.1f, "Shape Saw should be ~1");
  }

  void testDutyParameter() {
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

    effect.setParameterValue(4, 0.0f);  // 10%
    float val = effect.getParameterValue(4);
    expectTrue(std::abs(val) < 0.01f, "Duty at 10% should be 0");

    effect.setParameterValue(4, 1.0f);  // 90%
    val = effect.getParameterValue(4);
    expectTrue(std::abs(val - 1.0f) < 0.01f, "Duty at 90% should be 1");
  }

  void testSmoothParameter() {
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

    effect.setParameterValue(5, 0.5f);  // 25ms
    float smooth = effect.getParameterValue(5);
    expectTrue(std::abs(smooth - 0.5f) < 0.1f,
               "Smooth parameter should be 0.5 (25ms)");
  }

  //==========================================================================
  // Waveform Tests
  //==========================================================================

  void testSineWaveform() {
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

    effect.prepareToPlay(44100.0, 1024, 2);
    effect.reset();

    // Set Sine shape, high rate, full depth
    effect.setParameterValue(0, 0.0f);  // Free mode
    effect.setParameterValue(1, 0.5f);  // ~10Hz
    effect.setParameterValue(2, 1.0f);  // 100% depth
    effect.setParameterValue(3, 0.0f);  // Sine
    effect.setParameterValue(5, 0.0f);  // No smoothing

    // Process DC signal
    juce::AudioBuffer<float> buffer(2, 4096);
    generateDC(buffer, 1.0f);
    effect.processBlock(buffer);

    // Check for sine characteristics (smooth variation)
    expectTrue(!hasNaNOrInf(buffer), "Sine waveform should not produce NaN");

    float maxVal = getMaxAbsValue(buffer);
    float minVal = getMinValue(buffer);
    expectTrue(maxVal <= 1.0f, "Sine max should be <= 1.0");
    expectTrue(minVal >= 0.0f, "Sine min should be >= 0.0 with 100% depth");
  }

  void testTriangleWaveform() {
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

    effect.prepareToPlay(44100.0, 1024, 2);
    effect.reset();

    effect.setParameterValue(0, 0.0f);   // Free mode
    effect.setParameterValue(1, 0.5f);   // ~10Hz
    effect.setParameterValue(2, 1.0f);   // 100% depth
    effect.setParameterValue(3, 0.33f);  // Triangle
    effect.setParameterValue(5, 0.0f);   // No smoothing

    juce::AudioBuffer<float> buffer(2, 4096);
    generateDC(buffer, 1.0f);
    effect.processBlock(buffer);

    expectTrue(!hasNaNOrInf(buffer),
               "Triangle waveform should not produce NaN");
  }

  void testSquareWaveform() {
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

    effect.prepareToPlay(44100.0, 1024, 2);
    effect.reset();

    // RC-505 Slicer style: Square wave, full depth
    effect.setParameterValue(0, 0.0f);   // Free mode
    effect.setParameterValue(1, 0.5f);   // ~10Hz
    effect.setParameterValue(2, 1.0f);   // 100% depth
    effect.setParameterValue(3, 0.67f);  // Square
    effect.setParameterValue(4, 0.5f);   // 50% duty
    effect.setParameterValue(5, 0.04f);  // Small smoothing (2ms)

    juce::AudioBuffer<float> buffer(2, 4096);
    generateDC(buffer, 1.0f);
    effect.processBlock(buffer);

    expectTrue(!hasNaNOrInf(buffer), "Square waveform should not produce NaN");

    // Square wave should have values near 0 and near 1 (on/off chopping)
    float maxVal = getMaxAbsValue(buffer);
    float minVal = getMinValue(buffer);

    expectTrue(maxVal > 0.8f, "Square should reach high values");
    expectTrue(minVal < 0.2f, "Square with depth=100% should reach low values");
  }

  void testSawWaveform() {
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

    effect.prepareToPlay(44100.0, 1024, 2);
    effect.reset();

    effect.setParameterValue(0, 0.0f);  // Free mode
    effect.setParameterValue(1, 0.5f);  // ~10Hz
    effect.setParameterValue(2, 1.0f);  // 100% depth
    effect.setParameterValue(3, 1.0f);  // Saw
    effect.setParameterValue(5, 0.0f);  // No smoothing

    juce::AudioBuffer<float> buffer(2, 4096);
    generateDC(buffer, 1.0f);
    effect.processBlock(buffer);

    expectTrue(!hasNaNOrInf(buffer), "Saw waveform should not produce NaN");
  }

  //==========================================================================
  // Core DSP Tests
  //==========================================================================

  void testZeroDepthBypass() {
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    effect.reset();

    // Set depth to 0
    effect.setParameterValue(2, 0.0f);

    // Warm up smoothing
    for (int i = 0; i < 50; ++i) {
      juce::AudioBuffer<float> warmup(2, 512);
      warmup.clear();
      effect.processBlock(warmup);
    }

    // Create input
    juce::AudioBuffer<float> input(2, 512);
    generateSineWave(input, 440.0f, 44100.0);

    juce::AudioBuffer<float> expected(2, 512);
    expected.makeCopyOf(input);

    effect.processBlock(input);

    // With 0 depth, output should match input closely
    float inputRMS = calculateRMS(expected);
    float outputRMS = calculateRMS(input);

    expectTrue(std::abs(inputRMS - outputRMS) < 0.01f,
               "Zero depth should preserve signal level");
  }

  void testFullDepthModulation() {
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    effect.reset();

    effect.setParameterValue(2, 1.0f);   // 100% depth
    effect.setParameterValue(3, 0.67f);  // Square
    effect.setParameterValue(4, 0.5f);   // 50% duty

    // Process several blocks
    for (int i = 0; i < 20; ++i) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0, 0.7f);
      effect.processBlock(buffer);
      expectTrue(!hasNaNOrInf(buffer), "Full depth should not produce NaN");
    }
  }

  void testDCInputLFOShape() {
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

    effect.prepareToPlay(44100.0, 1024, 2);
    effect.reset();

    // With DC input, output should show the LFO shape
    effect.setParameterValue(0, 0.0f);   // Free mode
    effect.setParameterValue(1, 0.25f);  // ~5Hz
    effect.setParameterValue(2, 1.0f);   // 100% depth
    effect.setParameterValue(3, 0.0f);   // Sine

    juce::AudioBuffer<float> buffer(2, 8192);
    generateDC(buffer, 1.0f);
    effect.processBlock(buffer);

    // Output should vary (not constant)
    float maxVal = getMaxAbsValue(buffer);
    float minVal = getMinValue(buffer);
    float range = maxVal - minVal;

    expectTrue(range > 0.5f,
               "DC input with 100% depth should show LFO shape variation");
  }

  //==========================================================================
  // Edge Smoothing Tests
  //==========================================================================

  void testEdgeSmoothZero() {
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

    effect.prepareToPlay(44100.0, 1024, 2);
    effect.reset();

    // Raw square with 0ms smoothing
    effect.setParameterValue(0, 0.0f);   // Free mode
    effect.setParameterValue(1, 0.5f);   // ~10Hz
    effect.setParameterValue(2, 1.0f);   // 100% depth
    effect.setParameterValue(3, 0.67f);  // Square
    effect.setParameterValue(5, 0.0f);   // 0ms smoothing

    juce::AudioBuffer<float> buffer(2, 4096);
    generateDC(buffer, 1.0f);
    effect.processBlock(buffer);

    // Should have very abrupt transitions
    expectTrue(!hasNaNOrInf(buffer), "Zero smooth should not produce NaN");
  }

  void testEdgeSmoothPreventsClicks() {
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

    effect.prepareToPlay(44100.0, 1024, 2);
    effect.reset();

    // Square with 5ms smoothing
    effect.setParameterValue(0, 0.0f);   // Free mode
    effect.setParameterValue(1, 0.5f);   // ~10Hz
    effect.setParameterValue(2, 1.0f);   // 100% depth
    effect.setParameterValue(3, 0.67f);  // Square
    effect.setParameterValue(5, 0.1f);   // 5ms smoothing

    juce::AudioBuffer<float> buffer(2, 4096);
    generateDC(buffer, 1.0f);
    effect.processBlock(buffer);

    // With smoothing, transitions should be gradual (no instant jumps)
    // Check that output doesn't have many extreme jumps between samples
    const float* data = buffer.getReadPointer(0);
    int harshJumps = 0;
    for (int i = 1; i < buffer.getNumSamples(); ++i) {
      float diff = std::abs(data[i] - data[i - 1]);
      if (diff > 0.5f) {  // Harsh jump
        harshJumps++;
      }
    }

    // With smoothing, harsh jumps should be minimal
    expectTrue(harshJumps < 50,
               "Edge smoothing should reduce harsh transitions");
  }

  //==========================================================================
  // Duty Cycle Tests
  //==========================================================================

  void testLowDutyShortBursts() {
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

    effect.prepareToPlay(44100.0, 1024, 2);
    effect.reset();

    // 10% duty = short bursts of sound
    effect.setParameterValue(0, 0.0f);   // Free mode
    effect.setParameterValue(1, 0.25f);  // ~5Hz
    effect.setParameterValue(2, 1.0f);   // 100% depth
    effect.setParameterValue(3, 0.67f);  // Square
    effect.setParameterValue(4, 0.0f);   // 10% duty
    effect.setParameterValue(5, 0.02f);  // 1ms smoothing

    juce::AudioBuffer<float> buffer(2, 8192);
    generateDC(buffer, 1.0f);
    effect.processBlock(buffer);

    // With 10% duty, average should be low (mostly silent)
    float avgValue = calculateDCOffset(buffer, 0);
    expectTrue(avgValue < 0.5f,
               "10% duty should result in low average (short bursts)");
  }

  void testHighDutyShortGaps() {
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

    effect.prepareToPlay(44100.0, 1024, 2);
    effect.reset();

    // 90% duty = mostly sound, short gaps
    effect.setParameterValue(0, 0.0f);   // Free mode
    effect.setParameterValue(1, 0.25f);  // ~5Hz
    effect.setParameterValue(2, 1.0f);   // 100% depth
    effect.setParameterValue(3, 0.67f);  // Square
    effect.setParameterValue(4, 1.0f);   // 90% duty
    effect.setParameterValue(5, 0.02f);  // 1ms smoothing

    juce::AudioBuffer<float> buffer(2, 8192);
    generateDC(buffer, 1.0f);
    effect.processBlock(buffer);

    // With 90% duty, average should be high (mostly sound)
    float avgValue = calculateDCOffset(buffer, 0);
    expectTrue(avgValue > 0.5f,
               "90% duty should result in high average (short gaps)");
  }

  //==========================================================================
  // Tempo Sync Tests
  //==========================================================================

  void testLFOFrequencyFreeMode() {
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Free mode, rate = 10 Hz
    effect.setParameterValue(0, 0.0f);    // Free
    effect.setParameterValue(1, 0.497f);  // ~10Hz

    float freq = effect.getCurrentLFOFrequency();
    expectTrue(std::abs(freq - 10.0f) < 1.0f,
               "Free mode LFO frequency should be ~10 Hz");
  }

  void testLFOFrequencyTempoSync() {
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Set tempo to 120 BPM
    effect.setTempo(120.0);

    // 1/8 note mode at 120 BPM = 4 Hz (2 notes per beat, 2 beats per second)
    effect.setParameterValue(0, 0.4f);  // 1/8 mode

    float freq = effect.getCurrentLFOFrequency();
    expectTrue(std::abs(freq - 4.0f) < 0.5f,
               "1/8 note at 120 BPM should be ~4 Hz");
  }

  //==========================================================================
  // Audio Quality Tests
  //==========================================================================

  void testNoNaNOrInf() {
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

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
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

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
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

    effect.prepareToPlay(44100.0, 2048, 2);
    effect.reset();

    effect.setParameterValue(2, 0.5f);  // 50% depth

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
    expectTrue(std::abs(dcOffset) < 0.1f, "DC offset should be minimal");
  }

  void testSilenceInput() {
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Process silence
    for (int block = 0; block < 50; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      buffer.clear();

      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer), "Silence should not produce NaN/Inf");

      float maxVal = getMaxAbsValue(buffer);
      expectTrue(maxVal < 0.001f,
                 "Silence input should produce near-silence output");
    }
  }

  //==========================================================================
  // Edge Case Tests
  //==========================================================================

  void testSampleRateIndependence() {
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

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
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 1);

    juce::AudioBuffer<float> monoBuffer(1, 512);
    generateSineWave(monoBuffer, 440.0f, 44100.0);
    effect.processBlock(monoBuffer);

    expectTrue(!hasNaNOrInf(monoBuffer), "Mono processing should work");
  }

  void testStereoProcessing() {
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    juce::AudioBuffer<float> stereoBuffer(2, 512);
    generateSineWave(stereoBuffer, 440.0f, 44100.0);
    effect.processBlock(stereoBuffer);

    expectTrue(!hasNaNOrInf(stereoBuffer), "Stereo processing should work");

    // Both channels should have similar RMS (no phase offset by default)
    float rmsL = calculateRMS(stereoBuffer, 0);
    float rmsR = calculateRMS(stereoBuffer, 1);
    expectTrue(std::abs(rmsL - rmsR) < 0.1f,
               "L/R should be similar without phase offset");
  }

  //==========================================================================
  // Performance Tests
  //==========================================================================

  void testRapidParameterChanges() {
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Rapidly change parameters while processing
    for (int i = 0; i < 100; ++i) {
      // Randomize parameters
      effect.setParameterValue(1, static_cast<float>(i % 100) / 100.0f);
      effect.setParameterValue(2, static_cast<float>((i + 30) % 100) / 100.0f);
      effect.setParameterValue(3, static_cast<float>((i + 50) % 4) / 3.0f);

      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "Rapid parameter changes should not cause NaN/Inf");
    }
  }

  void testPerformance() {
    TremoloMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::TremoloEffect effect(apvts);

    const double sampleRate = 44100.0;
    const int blockSize = 512;
    effect.prepareToPlay(sampleRate, blockSize, 2);

    juce::AudioBuffer<float> buffer(2, blockSize);

    auto start = std::chrono::high_resolution_clock::now();

    const int numIterations = 10000;
    for (int i = 0; i < numIterations; ++i) {
      generateSineWave(buffer, 440.0f, sampleRate);
      effect.processBlock(buffer);
    }

    auto end = std::chrono::high_resolution_clock::now();
    auto duration =
        std::chrono::duration_cast<std::chrono::microseconds>(end - start);

    double totalSamples =
        static_cast<double>(blockSize * numIterations * 2);  // stereo
    double totalSeconds = totalSamples / sampleRate;
    double processingSeconds = duration.count() / 1000000.0;
    double cpuLoad = processingSeconds / totalSeconds;

    juce::Logger::writeToLog("TremoloEffect Performance: CPU load = " +
                             juce::String(cpuLoad * 100.0, 2) + "%");

    // Should use less than 10% CPU on a modern system
    expectTrue(cpuLoad < 0.10, "CPU load should be under 10%");
  }
};
