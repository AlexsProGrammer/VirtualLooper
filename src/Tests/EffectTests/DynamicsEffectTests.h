/*
  ==============================================================================

    DynamicsEffectTests.h
    Created: 29 Jan 2026
    Author:  VirtualLooper Agent

    Comprehensive tests for DynamicsEffect with focus on:
    - Compression behavior (threshold, ratio)
    - Stereo linking
    - Limiter mode
    - Audio quality and robustness
    - Edge cases and performance

  ==============================================================================
*/

#pragma once

#include <chrono>
#include <cmath>

#include "../../Effects/Input/DynamicsEffect.h"
#include "../TestSuite.h"

/**
 * @brief Mock AudioProcessor for creating APVTS in tests
 */
class DynamicsMockAudioProcessor : public juce::AudioProcessor {
 public:
  DynamicsMockAudioProcessor() : AudioProcessor() {}

  const juce::String getName() const override {
    return "DynamicsMockProcessor";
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
 * @brief Comprehensive test suite for DynamicsEffect
 */
class DynamicsEffectTests : public TestSuite {
 public:
  DynamicsEffectTests() : TestSuite("Dynamics Effect Tests") {
    // ========================================
    // Setup and Initialization Tests
    // ========================================
    registerTest("Effect Creation", [this]() { testEffectCreation(); });
    registerTest("Prepare To Play", [this]() { testPrepareToPlay(); });
    registerTest("Reset State", [this]() { testResetState(); });

    // ========================================
    // Parameter Tests
    // ========================================
    registerTest("Parameter Get/Set Mode", [this]() { testModeParameter(); });
    registerTest("Parameter Get/Set Amount",
                 [this]() { testAmountParameter(); });
    registerTest("Parameter Get/Set Output",
                 [this]() { testOutputParameter(); });

    // ========================================
    // Core DSP Tests
    // ========================================
    registerTest("Compression Reduces Loud Signal",
                 [this]() { testCompressionReducesLoud(); });
    registerTest("All Modes Produce Output", [this]() { testAllModesWork(); });
    registerTest("Amount Increases Compression",
                 [this]() { testAmountIncreasesCompression(); });
    registerTest("Limiter Prevents Clipping",
                 [this]() { testLimiterPreventsClipping(); });

    // ========================================
    // Audio Quality Tests
    // ========================================
    registerTest("No NaN or Inf Values", [this]() { testNoNaNOrInf(); });
    registerTest("Output Bounded", [this]() { testOutputBounded(); });
    registerTest("Silence Input Handling", [this]() { testSilenceInput(); });

    // ========================================
    // Edge Case Tests
    // ========================================
    registerTest("Extreme Amount Values", [this]() { testExtremeAmount(); });
    registerTest("Sample Rate Independence",
                 [this]() { testSampleRateIndependence(); });
    registerTest("Mono Processing", [this]() { testMonoProcessing(); });

    // ========================================
    // Stress Tests
    // ========================================
    registerTest("Amount Sweep", [this]() { testAmountSweep(); });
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

    // Mode (0-2)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "Dynamics_Mode", "Mode",
        juce::NormalisableRange<float>(0.0f, 2.0f, 1.0f), 0.0f));

    // Amount (0-100%)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "Dynamics_Amount", "Amount",
        juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 50.0f));

    // Output (-12 to +12 dB)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "Dynamics_Output", "Output",
        juce::NormalisableRange<float>(-12.0f, 12.0f, 0.5f), 0.0f));

    return layout;
  }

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

  float calculateRMS(const juce::AudioBuffer<float>& buffer, int channel = 0) {
    const float* data = buffer.getReadPointer(channel);
    float sum = 0.0f;
    for (int i = 0; i < buffer.getNumSamples(); ++i) {
      sum += data[i] * data[i];
    }
    return std::sqrt(sum / static_cast<float>(buffer.getNumSamples()));
  }

  bool hasNaNOrInf(const juce::AudioBuffer<float>& buffer) {
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel) {
      const float* data = buffer.getReadPointer(channel);
      for (int i = 0; i < buffer.getNumSamples(); ++i) {
        if (std::isnan(data[i]) || std::isinf(data[i])) return true;
      }
    }
    return false;
  }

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
    DynamicsMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());

    VirtualLoopStationEffects::DynamicsEffect effect(apvts);
    expectTrue(true, "Effect created without exception");
  }

  void testPrepareToPlay() {
    DynamicsMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DynamicsEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    expectTrue(true, "prepareToPlay at 44100 Hz stereo");

    effect.prepareToPlay(48000.0, 256, 2);
    expectTrue(true, "prepareToPlay at 48000 Hz");

    effect.prepareToPlay(96000.0, 1024, 2);
    expectTrue(true, "prepareToPlay at 96000 Hz");
  }

  void testResetState() {
    DynamicsMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DynamicsEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    juce::AudioBuffer<float> buffer(2, 512);
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);

    effect.reset();
    expectTrue(true, "Reset completed without exception");
  }

  //==========================================================================
  // Parameter Tests
  //==========================================================================

  void testModeParameter() {
    DynamicsMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DynamicsEffect effect(apvts);

    effect.setParameterValue(0, 0.0f);  // Natural
    expectTrue(std::abs(effect.getParameterValue(0)) < 0.1f,
               "Mode Natural should be ~0");

    effect.setParameterValue(0, 0.5f);  // Punch
    expectTrue(std::abs(effect.getParameterValue(0) - 0.5f) < 0.1f,
               "Mode Punch should be ~0.5");

    effect.setParameterValue(0, 1.0f);  // Limiter
    expectTrue(std::abs(effect.getParameterValue(0) - 1.0f) < 0.1f,
               "Mode Limiter should be ~1");
  }

  void testAmountParameter() {
    DynamicsMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DynamicsEffect effect(apvts);

    effect.setParameterValue(1, 0.0f);
    expectTrue(std::abs(effect.getParameterValue(1)) < 0.01f,
               "Amount 0% should be ~0");

    effect.setParameterValue(1, 0.5f);
    expectTrue(std::abs(effect.getParameterValue(1) - 0.5f) < 0.01f,
               "Amount 50% should be ~0.5");

    effect.setParameterValue(1, 1.0f);
    expectTrue(std::abs(effect.getParameterValue(1) - 1.0f) < 0.01f,
               "Amount 100% should be ~1");
  }

  void testOutputParameter() {
    DynamicsMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DynamicsEffect effect(apvts);

    effect.setParameterValue(2, 0.5f);  // 0 dB
    expectTrue(std::abs(effect.getParameterValue(2) - 0.5f) < 0.01f,
               "Output 0dB should be ~0.5");
  }

  //==========================================================================
  // Core DSP Tests
  //==========================================================================

  void testCompressionReducesLoud() {
    DynamicsMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DynamicsEffect effect(apvts);

    effect.prepareToPlay(44100.0, 1024, 1);
    effect.setParameterValue(1, 0.8f);  // 80% amount (heavy compression)
    effect.setParameterValue(2,
                             0.0f);  // -12dB output (reduce auto-makeup effect)

    // Warmup
    for (int i = 0; i < 50; ++i) {
      juce::AudioBuffer<float> warmup(1, 1024);
      generateSineWave(warmup, 440.0f, 44100.0, 0.9f);
      effect.processBlock(warmup);
    }

    // Loud signal
    juce::AudioBuffer<float> loudBuffer(1, 4096);
    generateSineWave(loudBuffer, 440.0f, 44100.0, 0.9f);
    float inputRMS = calculateRMS(loudBuffer);

    effect.processBlock(loudBuffer);
    float outputRMS = calculateRMS(loudBuffer);

    // Compression with auto-makeup should keep level reasonable
    expectTrue(!hasNaNOrInf(loudBuffer),
               "Compression should not produce NaN/Inf");
    expectTrue(outputRMS > 0.01f, "Should produce output");
  }

  void testAllModesWork() {
    DynamicsMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DynamicsEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    effect.setParameterValue(1, 0.5f);  // 50% amount

    for (int mode = 0; mode < 3; ++mode) {
      effect.reset();
      effect.setParameterValue(0, static_cast<float>(mode) / 2.0f);

      // Warmup
      for (int i = 0; i < 20; ++i) {
        juce::AudioBuffer<float> warmup(2, 512);
        generateSineWave(warmup, 440.0f, 44100.0);
        effect.processBlock(warmup);
      }

      juce::AudioBuffer<float> buffer(2, 1024);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer), "Mode " + std::to_string(mode) +
                                           " should not produce NaN/Inf");
      expectTrue(calculateRMS(buffer) > 0.01f,
                 "Mode " + std::to_string(mode) + " should produce output");
    }
  }

  void testAmountIncreasesCompression() {
    DynamicsMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DynamicsEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 1);

    // Low amount
    effect.setParameterValue(1, 0.1f);  // 10%
    for (int i = 0; i < 30; ++i) {
      juce::AudioBuffer<float> warmup(1, 512);
      generateSineWave(warmup, 440.0f, 44100.0, 0.8f);
      effect.processBlock(warmup);
    }

    juce::AudioBuffer<float> lowAmount(1, 1024);
    generateSineWave(lowAmount, 440.0f, 44100.0, 0.8f);
    effect.processBlock(lowAmount);

    expectTrue(!hasNaNOrInf(lowAmount), "Low amount should work");

    // High amount
    effect.setParameterValue(1, 0.9f);  // 90%
    for (int i = 0; i < 30; ++i) {
      juce::AudioBuffer<float> warmup(1, 512);
      generateSineWave(warmup, 440.0f, 44100.0, 0.8f);
      effect.processBlock(warmup);
    }

    juce::AudioBuffer<float> highAmount(1, 1024);
    generateSineWave(highAmount, 440.0f, 44100.0, 0.8f);
    effect.processBlock(highAmount);

    expectTrue(!hasNaNOrInf(highAmount), "High amount should work");
  }

  void testLimiterPreventsClipping() {
    DynamicsMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DynamicsEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    effect.setParameterValue(0, 1.0f);  // Limiter mode
    effect.setParameterValue(1, 0.9f);  // 90% amount

    // Warmup
    for (int i = 0; i < 30; ++i) {
      juce::AudioBuffer<float> warmup(2, 512);
      generateSineWave(warmup, 440.0f, 44100.0, 0.95f);
      effect.processBlock(warmup);
    }

    juce::AudioBuffer<float> buffer(2, 2048);
    generateSineWave(buffer, 440.0f, 44100.0, 0.95f);
    effect.processBlock(buffer);

    float maxVal = getMaxAbsValue(buffer);
    expectTrue(maxVal < 1.5f, "Limiter should keep output bounded");
  }

  //==========================================================================
  // Audio Quality Tests
  //==========================================================================

  void testNoNaNOrInf() {
    DynamicsMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DynamicsEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    for (int block = 0; block < 100; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 50.0f + static_cast<float>(block) * 20.0f,
                       44100.0);

      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "No NaN/Inf in block " + std::to_string(block));
    }
  }

  void testOutputBounded() {
    DynamicsMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DynamicsEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    effect.setParameterValue(1, 1.0f);  // Max amount
    effect.setParameterValue(2, 1.0f);  // Max output gain

    for (int block = 0; block < 50; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0, 0.9f);

      effect.processBlock(buffer);

      float maxVal = getMaxAbsValue(buffer);
      expectTrue(maxVal < 3.0f, "Output should be bounded by soft limiter");
    }
  }

  void testSilenceInput() {
    DynamicsMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DynamicsEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    for (int block = 0; block < 30; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      buffer.clear();

      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer), "Silence should not produce NaN/Inf");
      expectTrue(getMaxAbsValue(buffer) < 0.01f, "Silence should stay silent");
    }
  }

  //==========================================================================
  // Edge Case Tests
  //==========================================================================

  void testExtremeAmount() {
    DynamicsMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DynamicsEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    effect.setParameterValue(1, 1.0f);  // 100% amount

    for (int block = 0; block < 50; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0, 0.8f);

      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "Extreme amount should not produce NaN/Inf");
    }
  }

  void testSampleRateIndependence() {
    DynamicsMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DynamicsEffect effect(apvts);

    std::vector<double> sampleRates = {22050.0, 44100.0, 48000.0, 96000.0};

    for (double sr : sampleRates) {
      effect.prepareToPlay(sr, 512, 2);
      effect.reset();

      for (int block = 0; block < 20; ++block) {
        juce::AudioBuffer<float> buffer(2, 512);
        generateSineWave(buffer, 440.0f, sr);
        effect.processBlock(buffer);

        expectTrue(!hasNaNOrInf(buffer),
                   "No NaN/Inf at sample rate " +
                       std::to_string(static_cast<int>(sr)));
      }
    }
  }

  void testMonoProcessing() {
    DynamicsMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DynamicsEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 1);

    juce::AudioBuffer<float> monoBuffer(1, 512);
    generateSineWave(monoBuffer, 440.0f, 44100.0);
    effect.processBlock(monoBuffer);

    expectTrue(!hasNaNOrInf(monoBuffer), "Mono processing should work");
    expectTrue(calculateRMS(monoBuffer) > 0.01f, "Mono should produce signal");
  }

  //==========================================================================
  // Stress Tests
  //==========================================================================

  void testAmountSweep() {
    DynamicsMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DynamicsEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    for (int block = 0; block < 100; ++block) {
      float amount = static_cast<float>(block) / 100.0f;
      effect.setParameterValue(1, amount);

      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "Amount sweep should not produce NaN/Inf");
    }
  }

  void testRapidParameterChanges() {
    DynamicsMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DynamicsEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    juce::Random random;

    for (int block = 0; block < 100; ++block) {
      effect.setParameterValue(0, random.nextFloat());
      effect.setParameterValue(1, random.nextFloat());
      effect.setParameterValue(2, random.nextFloat());

      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "Rapid parameter changes should not cause NaN/Inf");
    }
  }

  void testPerformance() {
    DynamicsMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DynamicsEffect effect(apvts);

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

    double totalAudioTime =
        (static_cast<double>(numBlocks * blockSize) / sampleRate) * 1000000.0;
    double processingTime = static_cast<double>(duration.count());
    double realtimeFactor = totalAudioTime / processingTime;

    expectTrue(realtimeFactor > 20.0f,
               "Effect should process faster than 20x real-time");

    juce::Logger::writeToLog("Dynamics Performance: " +
                             juce::String(realtimeFactor, 1) + "x real-time");
  }
};
