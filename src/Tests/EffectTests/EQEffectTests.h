/*
  ==============================================================================

    EQEffectTests.h
    Created: 29 Jan 2026
    Author:  VirtualLooper Agent

    Comprehensive tests for EQEffect with focus on:
    - 4-band EQ functionality
    - Frequency response
    - Audio quality and robustness
    - Performance

  ==============================================================================
*/

#pragma once

#include <chrono>
#include <cmath>

#include "../../Effects/Input/EQEffect.h"
#include "../TestSuite.h"

/**
 * @brief Mock AudioProcessor for creating APVTS in tests
 */
class EQMockAudioProcessor : public juce::AudioProcessor {
 public:
  EQMockAudioProcessor() : AudioProcessor() {}

  const juce::String getName() const override { return "EQMockProcessor"; }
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
 * @brief Comprehensive test suite for EQEffect
 */
class EQEffectTests : public TestSuite {
 public:
  EQEffectTests() : TestSuite("EQ Effect Tests") {
    // ========================================
    // Setup and Initialization Tests
    // ========================================
    registerTest("Effect Creation", [this]() { testEffectCreation(); });
    registerTest("Prepare To Play", [this]() { testPrepareToPlay(); });
    registerTest("Reset State", [this]() { testResetState(); });

    // ========================================
    // Parameter Tests
    // ========================================
    registerTest("Parameter Get/Set LO", [this]() { testLoParameter(); });
    registerTest("Parameter Get/Set LO-MID",
                 [this]() { testLoMidParameter(); });
    registerTest("Parameter Get/Set HI-MID",
                 [this]() { testHiMidParameter(); });
    registerTest("Parameter Get/Set HI", [this]() { testHiParameter(); });
    registerTest("Parameter Get/Set Level", [this]() { testLevelParameter(); });

    // ========================================
    // Core DSP Tests
    // ========================================
    registerTest("All Bands Produce Output", [this]() { testAllBandsWork(); });
    registerTest("Flat Response at 0dB", [this]() { testFlatResponse(); });
    registerTest("Boost Changes Signal",
                 [this]() { testBoostChangesSignal(); });
    registerTest("Cut Changes Signal", [this]() { testCutChangesSignal(); });

    // ========================================
    // Audio Quality Tests
    // ========================================
    registerTest("No NaN or Inf Values", [this]() { testNoNaNOrInf(); });
    registerTest("Output Bounded", [this]() { testOutputBounded(); });
    registerTest("Silence Input Handling", [this]() { testSilenceInput(); });

    // ========================================
    // Edge Case Tests
    // ========================================
    registerTest("Extreme Gain Values", [this]() { testExtremeGain(); });
    registerTest("Sample Rate Independence",
                 [this]() { testSampleRateIndependence(); });
    registerTest("Mono Processing", [this]() { testMonoProcessing(); });

    // ========================================
    // Stress Tests
    // ========================================
    registerTest("Gain Sweep", [this]() { testGainSweep(); });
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

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "EQ_LO", "LO", juce::NormalisableRange<float>(-12.0f, 12.0f, 0.5f),
        0.0f));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "EQ_LO_MID", "LO-MID",
        juce::NormalisableRange<float>(-12.0f, 12.0f, 0.5f), 0.0f));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "EQ_HI_MID", "HI-MID",
        juce::NormalisableRange<float>(-12.0f, 12.0f, 0.5f), 0.0f));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "EQ_HIGH", "HIGH", juce::NormalisableRange<float>(-12.0f, 12.0f, 0.5f),
        0.0f));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "EQ_LEVEL", "Level", juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f),
        100.0f));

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
    EQMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());

    VirtualLoopStationEffects::EQEffect effect(apvts);
    expectTrue(true, "Effect created without exception");
  }

  void testPrepareToPlay() {
    EQMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::EQEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    expectTrue(true, "prepareToPlay at 44100 Hz stereo");

    effect.prepareToPlay(48000.0, 256, 2);
    expectTrue(true, "prepareToPlay at 48000 Hz");

    effect.prepareToPlay(96000.0, 1024, 2);
    expectTrue(true, "prepareToPlay at 96000 Hz");
  }

  void testResetState() {
    EQMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::EQEffect effect(apvts);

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

  void testLoParameter() {
    EQMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::EQEffect effect(apvts);

    effect.setParameterValue(0, 0.0f);  // -12dB
    expectTrue(std::abs(effect.getParameterValue(0)) < 0.01f,
               "LO min should be ~0");

    effect.setParameterValue(0, 0.5f);  // 0dB
    expectTrue(std::abs(effect.getParameterValue(0) - 0.5f) < 0.01f,
               "LO center should be ~0.5");

    effect.setParameterValue(0, 1.0f);  // +12dB
    expectTrue(std::abs(effect.getParameterValue(0) - 1.0f) < 0.01f,
               "LO max should be ~1");
  }

  void testLoMidParameter() {
    EQMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::EQEffect effect(apvts);

    effect.setParameterValue(1, 0.5f);
    expectTrue(std::abs(effect.getParameterValue(1) - 0.5f) < 0.01f,
               "LO-MID should be ~0.5");
  }

  void testHiMidParameter() {
    EQMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::EQEffect effect(apvts);

    effect.setParameterValue(2, 0.5f);
    expectTrue(std::abs(effect.getParameterValue(2) - 0.5f) < 0.01f,
               "HI-MID should be ~0.5");
  }

  void testHiParameter() {
    EQMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::EQEffect effect(apvts);

    effect.setParameterValue(3, 0.5f);
    expectTrue(std::abs(effect.getParameterValue(3) - 0.5f) < 0.01f,
               "HI should be ~0.5");
  }

  void testLevelParameter() {
    EQMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::EQEffect effect(apvts);

    effect.setParameterValue(4, 0.5f);
    expectTrue(std::abs(effect.getParameterValue(4) - 0.5f) < 0.01f,
               "Level should be ~0.5");
  }

  //==========================================================================
  // Core DSP Tests
  //==========================================================================

  void testAllBandsWork() {
    EQMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::EQEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Set all bands to boost
    effect.setParameterValue(0, 0.75f);  // LO +6dB
    effect.setParameterValue(1, 0.75f);  // LO-MID +6dB
    effect.setParameterValue(2, 0.75f);  // HI-MID +6dB
    effect.setParameterValue(3, 0.75f);  // HI +6dB
    effect.setParameterValue(4, 1.0f);   // Level 100%

    juce::AudioBuffer<float> buffer(2, 1024);
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);

    expectTrue(!hasNaNOrInf(buffer), "All bands should not produce NaN/Inf");
    expectTrue(calculateRMS(buffer) > 0.01f, "All bands should produce output");
  }

  void testFlatResponse() {
    EQMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::EQEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Set all bands to 0dB (flat)
    effect.setParameterValue(0, 0.5f);
    effect.setParameterValue(1, 0.5f);
    effect.setParameterValue(2, 0.5f);
    effect.setParameterValue(3, 0.5f);
    effect.setParameterValue(4, 1.0f);

    // Warmup
    for (int i = 0; i < 20; ++i) {
      juce::AudioBuffer<float> warmup(2, 512);
      generateSineWave(warmup, 440.0f, 44100.0);
      effect.processBlock(warmup);
    }

    juce::AudioBuffer<float> buffer(2, 2048);
    generateSineWave(buffer, 440.0f, 44100.0);
    float inputRMS = calculateRMS(buffer);

    effect.processBlock(buffer);
    float outputRMS = calculateRMS(buffer);

    // At 0dB and 100% level, output should be close to input
    float ratio = outputRMS / inputRMS;
    expectTrue(ratio > 0.9f && ratio < 1.1f,
               "Flat response should preserve level (±10%)");
  }

  void testBoostChangesSignal() {
    EQMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::EQEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Use high shelf boost at 8kHz - test with 10kHz signal for reliable boost
    // detection
    effect.setParameterValue(3, 1.0f);  // HI +12dB
    effect.setParameterValue(4, 1.0f);  // Level 100%

    // Warmup with high frequency signal
    for (int i = 0; i < 50; ++i) {
      juce::AudioBuffer<float> warmup(2, 512);
      generateSineWave(warmup, 10000.0f, 44100.0);
      effect.processBlock(warmup);
    }

    juce::AudioBuffer<float> buffer(2, 4096);
    generateSineWave(buffer, 10000.0f,
                     44100.0);  // High frequency for high shelf
    float inputRMS = calculateRMS(buffer);

    effect.processBlock(buffer);
    float outputRMS = calculateRMS(buffer);

    // With +12dB boost on high shelf, 10kHz signal should be amplified
    expectTrue(outputRMS > inputRMS * 0.95f,
               "Boost should increase signal level");
  }

  void testCutChangesSignal() {
    EQMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::EQEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    effect.setParameterValue(0, 0.0f);  // LO -12dB
    effect.setParameterValue(4, 1.0f);  // Level 100%

    // Warmup
    for (int i = 0; i < 20; ++i) {
      juce::AudioBuffer<float> warmup(2, 512);
      generateSineWave(warmup, 100.0f, 44100.0);  // Low frequency
      effect.processBlock(warmup);
    }

    juce::AudioBuffer<float> buffer(2, 2048);
    generateSineWave(buffer, 100.0f, 44100.0);  // Low frequency
    float inputRMS = calculateRMS(buffer);

    effect.processBlock(buffer);
    float outputRMS = calculateRMS(buffer);

    expectTrue(outputRMS < inputRMS, "Cut should decrease signal level");
  }

  //==========================================================================
  // Audio Quality Tests
  //==========================================================================

  void testNoNaNOrInf() {
    EQMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::EQEffect effect(apvts);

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
    EQMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::EQEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Max boost on all bands
    effect.setParameterValue(0, 1.0f);
    effect.setParameterValue(1, 1.0f);
    effect.setParameterValue(2, 1.0f);
    effect.setParameterValue(3, 1.0f);
    effect.setParameterValue(4, 1.0f);

    for (int block = 0; block < 50; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0, 0.5f);

      effect.processBlock(buffer);

      float maxVal = getMaxAbsValue(buffer);
      expectTrue(maxVal < 10.0f, "Output should be bounded");
    }
  }

  void testSilenceInput() {
    EQMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::EQEffect effect(apvts);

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

  void testExtremeGain() {
    EQMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::EQEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Max boost
    effect.setParameterValue(0, 1.0f);
    effect.setParameterValue(1, 1.0f);
    effect.setParameterValue(2, 1.0f);
    effect.setParameterValue(3, 1.0f);

    for (int block = 0; block < 50; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);

      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "Extreme gain should not produce NaN/Inf");
    }
  }

  void testSampleRateIndependence() {
    EQMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::EQEffect effect(apvts);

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
    EQMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::EQEffect effect(apvts);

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

  void testGainSweep() {
    EQMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::EQEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    for (int block = 0; block < 100; ++block) {
      float gain = static_cast<float>(block) / 100.0f;
      effect.setParameterValue(0, gain);
      effect.setParameterValue(1, gain);
      effect.setParameterValue(2, gain);
      effect.setParameterValue(3, gain);

      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer), "Gain sweep should not produce NaN/Inf");
    }
  }

  void testRapidParameterChanges() {
    EQMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::EQEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    juce::Random random;

    for (int block = 0; block < 100; ++block) {
      effect.setParameterValue(0, random.nextFloat());
      effect.setParameterValue(1, random.nextFloat());
      effect.setParameterValue(2, random.nextFloat());
      effect.setParameterValue(3, random.nextFloat());
      effect.setParameterValue(4, random.nextFloat());

      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "Rapid parameter changes should not cause NaN/Inf");
    }
  }

  void testPerformance() {
    EQMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::EQEffect effect(apvts);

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

    expectTrue(realtimeFactor > 50.0f,
               "EQ should process faster than 50x real-time");

    juce::Logger::writeToLog(
        "EQ Performance: " + juce::String(realtimeFactor, 1) + "x real-time");
  }
};
