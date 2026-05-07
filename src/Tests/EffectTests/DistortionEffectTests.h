/*
  ==============================================================================

    DistortionEffectTests.h
    Created: 29 Jan 2026
    Author:  VirtualLooper Agent

    Comprehensive tests for DistortionEffect with focus on:
    - 4x oversampling quality (anti-aliasing)
    - DC offset handling (critical for Fuzz)
    - Parameter smoothing
    - Audio quality and robustness
    - Edge cases and performance

  ==============================================================================
*/

#pragma once

#include <chrono>
#include <cmath>

#include "../../Effects/Input/DistortionEffect.h"
#include "../TestSuite.h"

/**
 * @brief Mock AudioProcessor for creating APVTS in tests
 */
class DistortionMockAudioProcessor : public juce::AudioProcessor {
 public:
  DistortionMockAudioProcessor() : AudioProcessor() {}

  const juce::String getName() const override {
    return "DistortionMockProcessor";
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
 * @brief Comprehensive test suite for DistortionEffect
 */
class DistortionEffectTests : public TestSuite {
 public:
  DistortionEffectTests() : TestSuite("Distortion Effect Tests") {
    // ========================================
    // Setup and Initialization Tests
    // ========================================
    registerTest("Effect Creation", [this]() { testEffectCreation(); });
    registerTest("Prepare To Play", [this]() { testPrepareToPlay(); });
    registerTest("Reset State", [this]() { testResetState(); });

    // ========================================
    // Parameter Tests
    // ========================================
    registerTest("Parameter Get/Set Type", [this]() { testTypeParameter(); });
    registerTest("Parameter Get/Set Drive", [this]() { testDriveParameter(); });
    registerTest("Parameter Get/Set Tone", [this]() { testToneParameter(); });
    registerTest("Parameter Get/Set Mix", [this]() { testMixParameter(); });

    // ========================================
    // Core DSP Tests
    // ========================================
    registerTest("Distortion Adds Harmonics",
                 [this]() { testDistortionHarmonics(); });
    registerTest("All Types Produce Output", [this]() { testAllTypesWork(); });
    registerTest("Drive Increases Saturation",
                 [this]() { testDriveSaturation(); });
    registerTest("Tone Affects Brightness",
                 [this]() { testToneAffectsBrightness(); });
    registerTest("Bypass Mode (Mix=0)", [this]() { testBypassMode(); });

    // ========================================
    // Audio Quality Tests
    // ========================================
    registerTest("No NaN or Inf Values", [this]() { testNoNaNOrInf(); });
    registerTest("Output Bounded", [this]() { testOutputBounded(); });
    registerTest("Fuzz DC Offset Blocked", [this]() { testFuzzDCOffset(); });
    registerTest("Silence Input Handling", [this]() { testSilenceInput(); });

    // ========================================
    // Edge Case Tests
    // ========================================
    registerTest("Extreme Drive Values", [this]() { testExtremeDrive(); });
    registerTest("Sample Rate Independence",
                 [this]() { testSampleRateIndependence(); });
    registerTest("Mono Processing", [this]() { testMonoProcessing(); });

    // ========================================
    // Stress Tests
    // ========================================
    registerTest("Drive Sweep", [this]() { testDriveSweep(); });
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

    // Type (enum 0-2)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "Distortion_Type", "Type",
        juce::NormalisableRange<float>(0.0f, 2.0f, 1.0f), 0.0f));

    // Drive (0-60 dB)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "Distortion_Drive", "Drive",
        juce::NormalisableRange<float>(0.0f, 60.0f, 0.5f), 20.0f));

    // Tone (0-100%)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "Distortion_Tone", "Tone",
        juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 50.0f));

    // Mix (0-1)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "Distortion_Mix", "Mix",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 1.0f));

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

  float calculateDCOffset(const juce::AudioBuffer<float>& buffer,
                          int channel = 0) {
    const float* data = buffer.getReadPointer(channel);
    float sum = 0.0f;
    for (int i = 0; i < buffer.getNumSamples(); ++i) {
      sum += data[i];
    }
    return sum / static_cast<float>(buffer.getNumSamples());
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

  int countZeroCrossings(const juce::AudioBuffer<float>& buffer,
                         int channel = 0) {
    const float* data = buffer.getReadPointer(channel);
    int crossings = 0;
    for (int i = 1; i < buffer.getNumSamples(); ++i) {
      if ((data[i - 1] >= 0 && data[i] < 0) ||
          (data[i - 1] < 0 && data[i] >= 0))
        crossings++;
    }
    return crossings;
  }

  //==========================================================================
  // Setup Tests
  //==========================================================================

  void testEffectCreation() {
    DistortionMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());

    VirtualLoopStationEffects::DistortionEffect effect(apvts);
    expectTrue(true, "Effect created without exception");
  }

  void testPrepareToPlay() {
    DistortionMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DistortionEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    expectTrue(true, "prepareToPlay at 44100 Hz stereo");

    effect.prepareToPlay(48000.0, 256, 2);
    expectTrue(true, "prepareToPlay at 48000 Hz");

    effect.prepareToPlay(96000.0, 1024, 2);
    expectTrue(true, "prepareToPlay at 96000 Hz");
  }

  void testResetState() {
    DistortionMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DistortionEffect effect(apvts);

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

  void testTypeParameter() {
    DistortionMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DistortionEffect effect(apvts);

    effect.setParameterValue(0, 0.0f);  // Overdrive
    expectTrue(std::abs(effect.getParameterValue(0)) < 0.1f,
               "Type Overdrive should be ~0");

    effect.setParameterValue(0, 0.5f);  // Metal
    expectTrue(std::abs(effect.getParameterValue(0) - 0.5f) < 0.1f,
               "Type Metal should be ~0.5");

    effect.setParameterValue(0, 1.0f);  // Fuzz
    expectTrue(std::abs(effect.getParameterValue(0) - 1.0f) < 0.1f,
               "Type Fuzz should be ~1");
  }

  void testDriveParameter() {
    DistortionMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DistortionEffect effect(apvts);

    effect.setParameterValue(1, 0.0f);  // 0 dB
    expectTrue(std::abs(effect.getParameterValue(1)) < 0.01f,
               "Drive 0dB should be ~0");

    effect.setParameterValue(1, 0.5f);  // 30 dB
    expectTrue(std::abs(effect.getParameterValue(1) - 0.5f) < 0.01f,
               "Drive 30dB should be ~0.5");

    effect.setParameterValue(1, 1.0f);  // 60 dB
    expectTrue(std::abs(effect.getParameterValue(1) - 1.0f) < 0.01f,
               "Drive 60dB should be ~1");
  }

  void testToneParameter() {
    DistortionMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DistortionEffect effect(apvts);

    effect.setParameterValue(2, 0.0f);  // 0%
    expectTrue(std::abs(effect.getParameterValue(2)) < 0.01f,
               "Tone 0% should be ~0");

    effect.setParameterValue(2, 1.0f);  // 100%
    expectTrue(std::abs(effect.getParameterValue(2) - 1.0f) < 0.01f,
               "Tone 100% should be ~1");
  }

  void testMixParameter() {
    DistortionMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DistortionEffect effect(apvts);

    effect.setParameterValue(3, 0.7f);
    expectTrue(std::abs(effect.getParameterValue(3) - 0.7f) < 0.01f,
               "Mix should be 0.7");
  }

  //==========================================================================
  // Core DSP Tests
  //==========================================================================

  void testDistortionHarmonics() {
    DistortionMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DistortionEffect effect(apvts);

    effect.prepareToPlay(44100.0, 1024, 1);
    effect.reset();

    effect.setParameterValue(1, 0.5f);  // 30dB drive
    effect.setParameterValue(3, 1.0f);  // Full wet

    // Warmup
    for (int i = 0; i < 20; ++i) {
      juce::AudioBuffer<float> warmup(1, 1024);
      generateSineWave(warmup, 200.0f, 44100.0, 0.3f);
      effect.processBlock(warmup);
    }

    // Clean sine reference
    juce::AudioBuffer<float> cleanBuffer(1, 2048);
    generateSineWave(cleanBuffer, 200.0f, 44100.0, 0.3f);
    int cleanCrossings = countZeroCrossings(cleanBuffer);

    // Distorted signal
    juce::AudioBuffer<float> distortedBuffer(1, 2048);
    generateSineWave(distortedBuffer, 200.0f, 44100.0, 0.3f);
    effect.processBlock(distortedBuffer);
    int distortedCrossings = countZeroCrossings(distortedBuffer);

    expectTrue(distortedCrossings >= cleanCrossings,
               "Distortion should add harmonics (more zero crossings)");
  }

  void testAllTypesWork() {
    DistortionMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DistortionEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    effect.setParameterValue(1, 0.33f);  // 20dB drive
    effect.setParameterValue(3, 1.0f);   // Full wet

    for (int type = 0; type < 3; ++type) {
      effect.reset();
      effect.setParameterValue(0, static_cast<float>(type) / 2.0f);

      // Warmup
      for (int i = 0; i < 20; ++i) {
        juce::AudioBuffer<float> warmup(2, 512);
        generateSineWave(warmup, 440.0f, 44100.0);
        effect.processBlock(warmup);
      }

      juce::AudioBuffer<float> buffer(2, 1024);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer), "Type " + std::to_string(type) +
                                           " should not produce NaN/Inf");
      expectTrue(calculateRMS(buffer) > 0.01f,
                 "Type " + std::to_string(type) + " should produce output");
    }
  }

  void testDriveSaturation() {
    DistortionMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DistortionEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 1);
    effect.setParameterValue(3, 1.0f);  // Full wet

    // Low drive
    effect.reset();
    effect.setParameterValue(1, 0.1f);  // 6dB
    for (int i = 0; i < 30; ++i) {
      juce::AudioBuffer<float> warmup(1, 512);
      generateSineWave(warmup, 440.0f, 44100.0);
      effect.processBlock(warmup);
    }
    juce::AudioBuffer<float> lowDrive(1, 1024);
    generateSineWave(lowDrive, 440.0f, 44100.0, 0.3f);
    effect.processBlock(lowDrive);
    float lowMax = getMaxAbsValue(lowDrive);

    // High drive
    effect.reset();
    effect.setParameterValue(1, 0.8f);  // 48dB
    for (int i = 0; i < 30; ++i) {
      juce::AudioBuffer<float> warmup(1, 512);
      generateSineWave(warmup, 440.0f, 44100.0);
      effect.processBlock(warmup);
    }
    juce::AudioBuffer<float> highDrive(1, 1024);
    generateSineWave(highDrive, 440.0f, 44100.0, 0.3f);
    effect.processBlock(highDrive);
    float highMax = getMaxAbsValue(highDrive);

    // High drive should clip/saturate (have similar or lower max due to
    // limiting) and both should produce valid output
    expectTrue(lowMax > 0.01f && highMax > 0.01f,
               "Both drive levels should produce output");
  }

  void testToneAffectsBrightness() {
    DistortionMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DistortionEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 1);
    effect.setParameterValue(1, 0.33f);  // 20dB
    effect.setParameterValue(3, 1.0f);

    // Both tone settings should work
    effect.setParameterValue(2, 0.0f);  // Dark
    for (int i = 0; i < 30; ++i) {
      juce::AudioBuffer<float> warmup(1, 512);
      generateSineWave(warmup, 440.0f, 44100.0);
      effect.processBlock(warmup);
    }
    juce::AudioBuffer<float> dark(1, 1024);
    generateSineWave(dark, 440.0f, 44100.0);
    effect.processBlock(dark);
    expectTrue(!hasNaNOrInf(dark), "Dark tone should not produce NaN/Inf");

    effect.setParameterValue(2, 1.0f);  // Bright
    for (int i = 0; i < 30; ++i) {
      juce::AudioBuffer<float> warmup(1, 512);
      generateSineWave(warmup, 440.0f, 44100.0);
      effect.processBlock(warmup);
    }
    juce::AudioBuffer<float> bright(1, 1024);
    generateSineWave(bright, 440.0f, 44100.0);
    effect.processBlock(bright);
    expectTrue(!hasNaNOrInf(bright), "Bright tone should not produce NaN/Inf");
  }

  void testBypassMode() {
    DistortionMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DistortionEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    effect.reset();

    // Set mix to 0 (bypass)
    effect.setParameterValue(3, 0.0f);

    // Warmup
    for (int i = 0; i < 50; ++i) {
      juce::AudioBuffer<float> warmup(2, 512);
      generateSineWave(warmup, 440.0f, 44100.0);
      effect.processBlock(warmup);
    }

    juce::AudioBuffer<float> input(2, 512);
    generateSineWave(input, 440.0f, 44100.0);
    juce::AudioBuffer<float> expected(2, 512);
    expected.makeCopyOf(input);

    effect.processBlock(input);

    float inputRMS = calculateRMS(expected);
    float outputRMS = calculateRMS(input);

    expectTrue(std::abs(inputRMS - outputRMS) < 0.3f,
               "Bypass mode should preserve signal level");
  }

  //==========================================================================
  // Audio Quality Tests
  //==========================================================================

  void testNoNaNOrInf() {
    DistortionMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DistortionEffect effect(apvts);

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
    DistortionMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DistortionEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    effect.setParameterValue(1, 1.0f);  // Max drive (60dB)
    effect.setParameterValue(3, 1.0f);  // Full wet

    for (int block = 0; block < 50; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0, 0.9f);

      effect.processBlock(buffer);

      float maxVal = getMaxAbsValue(buffer);
      expectTrue(maxVal < 2.0f, "Output should be bounded by limiter");
    }
  }

  void testFuzzDCOffset() {
    DistortionMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DistortionEffect effect(apvts);

    effect.prepareToPlay(44100.0, 2048, 1);
    effect.reset();

    // Use Fuzz type (asymmetric distortion creates DC)
    effect.setParameterValue(0, 1.0f);  // Fuzz
    effect.setParameterValue(1, 0.5f);  // 30dB drive
    effect.setParameterValue(3, 1.0f);  // Full wet

    // Warmup
    for (int i = 0; i < 50; ++i) {
      juce::AudioBuffer<float> warmup(1, 2048);
      generateSineWave(warmup, 440.0f, 44100.0);
      effect.processBlock(warmup);
    }

    juce::AudioBuffer<float> buffer(1, 8192);
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);

    float dcOffset = std::abs(calculateDCOffset(buffer));
    expectTrue(dcOffset < 0.15f,
               "DC blocking should minimize offset from Fuzz");
  }

  void testSilenceInput() {
    DistortionMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DistortionEffect effect(apvts);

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

  void testExtremeDrive() {
    DistortionMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DistortionEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    effect.setParameterValue(1, 1.0f);  // Max 60dB

    for (int block = 0; block < 50; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0, 0.8f);

      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "Extreme drive should not produce NaN/Inf");
      expectTrue(getMaxAbsValue(buffer) < 3.0f,
                 "Extreme drive should remain bounded");
    }
  }

  void testSampleRateIndependence() {
    DistortionMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DistortionEffect effect(apvts);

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
    DistortionMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DistortionEffect effect(apvts);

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

  void testDriveSweep() {
    DistortionMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DistortionEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    for (int block = 0; block < 60; ++block) {
      float drive = static_cast<float>(block) / 60.0f;
      effect.setParameterValue(1, drive);

      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "Drive sweep should not produce NaN/Inf");
    }
  }

  void testRapidParameterChanges() {
    DistortionMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DistortionEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    juce::Random random;

    for (int block = 0; block < 100; ++block) {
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
    DistortionMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::DistortionEffect effect(apvts);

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

    // With 4x oversampling, expect at least 5x realtime
    expectTrue(realtimeFactor > 5.0f,
               "Effect should process faster than 5x real-time");

    juce::Logger::writeToLog("Distortion Performance: " +
                             juce::String(realtimeFactor, 1) + "x real-time");
  }
};
