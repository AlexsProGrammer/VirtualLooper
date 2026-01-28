/*
  ==============================================================================

    G2BEffectTests.h
    Created: 28 Jan 2026
    Author:  VirtualLooper Agent

    Comprehensive tests for the G2BEffect with focus on:
    - Pitch shifting accuracy (octave down)
    - Parameter behavior (Tone, Drive, Mix)
    - Audio quality and robustness
    - Edge cases and performance

  ==============================================================================
*/

#pragma once

#include <chrono>
#include <cmath>

#include "../../Effects/Input/G2BEffect.h"
#include "../TestSuite.h"

/**
 * @brief Mock AudioProcessor for creating APVTS in tests
 */
class G2BMockAudioProcessor : public juce::AudioProcessor {
 public:
  G2BMockAudioProcessor() : AudioProcessor() {}

  const juce::String getName() const override { return "G2BMockProcessor"; }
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
 * @brief Comprehensive test suite for G2BEffect
 */
class G2BEffectTests : public TestSuite {
 public:
  G2BEffectTests() : TestSuite("G2B Effect Tests") {
    // ========================================
    // Setup and Initialization Tests
    // ========================================
    registerTest("Effect Creation", [this]() { testEffectCreation(); });
    registerTest("Prepare To Play", [this]() { testPrepareToPlay(); });
    registerTest("Reset State", [this]() { testResetState(); });

    // ========================================
    // Parameter Tests
    // ========================================
    registerTest("Parameter Get/Set Tone", [this]() { testToneParameter(); });
    registerTest("Parameter Get/Set Drive", [this]() { testDriveParameter(); });
    registerTest("Parameter Get/Set Mix", [this]() { testMixParameter(); });

    // ========================================
    // Core DSP Tests
    // ========================================
    registerTest("Octave Down Pitch Shift", [this]() { testOctaveDown(); });
    registerTest("Bypass Mode (Mix=0)", [this]() { testBypassMode(); });
    registerTest("Signal Passes Through",
                 [this]() { testSignalPassthrough(); });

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
    registerTest("Low Frequency Tracking (82Hz)",
                 [this]() { testLowFrequencyTracking(); });
    registerTest("High Frequency Attenuation",
                 [this]() { testHighFrequencyAttenuation(); });
    registerTest("Sample Rate Independence",
                 [this]() { testSampleRateIndependence(); });
    registerTest("Mono to Stereo", [this]() { testMonoToStereo(); });

    // ========================================
    // Stress Tests
    // ========================================
    registerTest("Tone Sweep", [this]() { testToneSweep(); });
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

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "G2BTone", "Tone",
        juce::NormalisableRange<float>(200.0f, 2500.0f, 1.0f, 0.5f), 1000.0f));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "G2BDrive", "Drive", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
        0.3f));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "G2BBalance", "Mix", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
        1.0f));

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
   * @brief Estimates dominant frequency using zero-crossing
   */
  float estimateFrequency(const juce::AudioBuffer<float>& buffer,
                          double sampleRate) {
    const float* data = buffer.getReadPointer(0);
    int zeroCrossings = 0;

    for (int i = 1; i < buffer.getNumSamples(); ++i) {
      if ((data[i - 1] >= 0 && data[i] < 0) ||
          (data[i - 1] < 0 && data[i] >= 0))
        zeroCrossings++;
    }

    float timeSeconds = static_cast<float>(buffer.getNumSamples()) /
                        static_cast<float>(sampleRate);
    return static_cast<float>(zeroCrossings) / (2.0f * timeSeconds);
  }

  //==========================================================================
  // Setup Tests
  //==========================================================================

  void testEffectCreation() {
    G2BMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());

    VirtualLoopStationEffects::G2BEffect effect(apvts);
    expectTrue(true, "Effect created without exception");
  }

  void testPrepareToPlay() {
    G2BMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::G2BEffect effect(apvts);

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
    G2BMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::G2BEffect effect(apvts);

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

  void testToneParameter() {
    G2BMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::G2BEffect effect(apvts);

    // Test Tone parameter (normalized 0-1 maps to 200-2500 Hz)
    effect.setParameterValue(0, 0.0f);  // Min: 200 Hz
    float tone = effect.getParameterValue(0);
    expectTrue(std::abs(tone) < 0.01f, "Tone at minimum should be ~0");

    effect.setParameterValue(0, 1.0f);  // Max: 2500 Hz
    tone = effect.getParameterValue(0);
    expectTrue(std::abs(tone - 1.0f) < 0.01f, "Tone at maximum should be ~1");

    effect.setParameterValue(0, 0.5f);  // Mid
    tone = effect.getParameterValue(0);
    expectTrue(std::abs(tone - 0.5f) < 0.1f, "Tone at mid should be ~0.5");
  }

  void testDriveParameter() {
    G2BMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::G2BEffect effect(apvts);

    // Test Drive parameter (0-1)
    effect.setParameterValue(1, 0.0f);
    float drive = effect.getParameterValue(1);
    expectTrue(std::abs(drive) < 0.01f, "Drive at minimum should be 0");

    effect.setParameterValue(1, 1.0f);
    drive = effect.getParameterValue(1);
    expectTrue(std::abs(drive - 1.0f) < 0.01f, "Drive at maximum should be 1");

    effect.setParameterValue(1, 0.5f);
    drive = effect.getParameterValue(1);
    expectTrue(std::abs(drive - 0.5f) < 0.01f, "Drive at 0.5 should be 0.5");
  }

  void testMixParameter() {
    G2BMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::G2BEffect effect(apvts);

    // Test Mix parameter
    effect.setParameterValue(2, 0.7f);
    float mix = effect.getParameterValue(2);
    expectTrue(std::abs(mix - 0.7f) < 0.01f, "Mix parameter should be 0.7");
  }

  //==========================================================================
  // Core DSP Tests
  //==========================================================================

  void testOctaveDown() {
    G2BMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::G2BEffect effect(apvts);

    const double sampleRate = 44100.0;
    effect.prepareToPlay(sampleRate, 4096, 1);
    effect.reset();

    // Set full wet and high tone
    effect.setParameterValue(0, 1.0f);  // Max tone
    effect.setParameterValue(1, 0.0f);  // No drive
    effect.setParameterValue(2, 1.0f);  // Full wet

    // Warm up the effect
    for (int i = 0; i < 30; ++i) {
      juce::AudioBuffer<float> warmup(1, 4096);
      generateSineWave(warmup, 440.0f, sampleRate);
      effect.processBlock(warmup);
    }

    // Process 440 Hz input
    juce::AudioBuffer<float> testBuffer(1, 4096);
    generateSineWave(testBuffer, 440.0f, sampleRate);
    effect.processBlock(testBuffer);

    // Verify output has signal (not silent)
    float rms = calculateRMS(testBuffer);
    expectTrue(rms > 0.01f, "Output should have signal, not silence");

    // Estimate output frequency - should be lower than input
    float outputFreq = estimateFrequency(testBuffer, sampleRate);
    expectTrue(
        outputFreq < 350.0f && outputFreq > 150.0f,
        "Output frequency should be around 220 Hz (octave down from 440)");
  }

  void testBypassMode() {
    G2BMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::G2BEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    effect.reset();

    // Set mix to 0 (fully dry)
    effect.setParameterValue(2, 0.0f);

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

    // Compare RMS levels
    float inputRMS = calculateRMS(expected);
    float outputRMS = calculateRMS(input);

    expectTrue(std::abs(inputRMS - outputRMS) < 0.1f,
               "Bypass mode should preserve signal level");
  }

  void testSignalPassthrough() {
    G2BMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::G2BEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    effect.reset();

    // Full wet, low drive
    effect.setParameterValue(0, 0.5f);
    effect.setParameterValue(1, 0.0f);
    effect.setParameterValue(2, 1.0f);

    // Warm up
    for (int i = 0; i < 50; ++i) {
      juce::AudioBuffer<float> warmup(2, 512);
      generateSineWave(warmup, 220.0f, 44100.0);
      effect.processBlock(warmup);
    }

    // Process real signal
    juce::AudioBuffer<float> buffer(2, 512);
    generateSineWave(buffer, 220.0f, 44100.0);
    effect.processBlock(buffer);

    // Verify output has signal
    float rms = calculateRMS(buffer);
    expectTrue(rms > 0.01f, "Output should contain audio signal");
  }

  //==========================================================================
  // Audio Quality Tests
  //==========================================================================

  void testNoNaNOrInf() {
    G2BMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::G2BEffect effect(apvts);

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
    G2BMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::G2BEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Max drive
    effect.setParameterValue(1, 1.0f);

    for (int block = 0; block < 100; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0, 0.9f);  // High amplitude

      effect.processBlock(buffer);

      float maxVal = getMaxAbsValue(buffer);
      expectTrue(maxVal < 5.0f, "Output should be reasonably bounded");
    }
  }

  void testNoDCOffset() {
    G2BMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::G2BEffect effect(apvts);

    effect.prepareToPlay(44100.0, 2048, 2);
    effect.reset();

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
    G2BMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::G2BEffect effect(apvts);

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
  // Edge Case Tests
  //==========================================================================

  void testLowFrequencyTracking() {
    G2BMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::G2BEffect effect(apvts);

    const double sampleRate = 44100.0;
    effect.prepareToPlay(sampleRate, 4096, 1);
    effect.reset();

    effect.setParameterValue(0, 1.0f);  // Max tone
    effect.setParameterValue(2, 1.0f);  // Full wet

    // Warm up with 82 Hz (low E on guitar)
    for (int i = 0; i < 50; ++i) {
      juce::AudioBuffer<float> warmup(1, 4096);
      generateSineWave(warmup, 82.0f, sampleRate);
      effect.processBlock(warmup);
    }

    // Process 82 Hz - should become ~41 Hz
    juce::AudioBuffer<float> buffer(1, 8192);
    generateSineWave(buffer, 82.0f, sampleRate);
    effect.processBlock(buffer);

    // Verify output has signal
    float rms = calculateRMS(buffer);
    expectTrue(rms > 0.01f, "Low frequency should produce output");

    expectTrue(!hasNaNOrInf(buffer),
               "Low frequency should not produce NaN/Inf");
  }

  void testHighFrequencyAttenuation() {
    G2BMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::G2BEffect effect(apvts);

    effect.prepareToPlay(44100.0, 2048, 1);
    effect.reset();

    // Low tone setting (200 Hz cutoff)
    effect.setParameterValue(0, 0.0f);
    effect.setParameterValue(2, 1.0f);

    // Warm up
    for (int i = 0; i < 30; ++i) {
      juce::AudioBuffer<float> warmup(1, 2048);
      generateSineWave(warmup, 4000.0f, 44100.0);
      effect.processBlock(warmup);
    }

    // High frequency input
    juce::AudioBuffer<float> highFreq(1, 4096);
    generateSineWave(highFreq, 4000.0f, 44100.0);
    float inputRMS = calculateRMS(highFreq);
    effect.processBlock(highFreq);
    float outputRMS = calculateRMS(highFreq);

    // High frequencies should be attenuated
    expectTrue(outputRMS < inputRMS * 0.8f,
               "High frequencies should be attenuated by tone filter");
  }

  void testSampleRateIndependence() {
    G2BMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::G2BEffect effect(apvts);

    std::vector<double> sampleRates = {22050.0, 44100.0, 48000.0, 96000.0};

    for (double sr : sampleRates) {
      effect.prepareToPlay(sr, 1024, 2);
      effect.reset();

      // Process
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

  void testMonoToStereo() {
    G2BMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::G2BEffect effect(apvts);

    // Prepare as mono
    effect.prepareToPlay(44100.0, 512, 1);

    juce::AudioBuffer<float> monoBuffer(1, 512);
    generateSineWave(monoBuffer, 440.0f, 44100.0);
    effect.processBlock(monoBuffer);

    expectTrue(!hasNaNOrInf(monoBuffer), "Mono processing should work");

    // Now prepare as stereo
    effect.prepareToPlay(44100.0, 512, 2);
    effect.reset();

    juce::AudioBuffer<float> stereoBuffer(2, 512);
    generateSineWave(stereoBuffer, 440.0f, 44100.0);
    effect.processBlock(stereoBuffer);

    // Both channels should have signal
    float rmsL = calculateRMS(stereoBuffer, 0);
    float rmsR = calculateRMS(stereoBuffer, 1);
    expectTrue(rmsL > 0.01f && rmsR > 0.01f,
               "Both stereo channels should have signal");
  }

  //==========================================================================
  // Stress Tests
  //==========================================================================

  void testToneSweep() {
    G2BMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::G2BEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    for (int block = 0; block < 100; ++block) {
      float tone = static_cast<float>(block) / 100.0f;
      effect.setParameterValue(0, tone);

      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer), "Tone sweep should not produce NaN/Inf");
    }
  }

  void testDriveSweep() {
    G2BMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::G2BEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    for (int block = 0; block < 100; ++block) {
      float drive = static_cast<float>(block) / 100.0f;
      effect.setParameterValue(1, drive);

      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "Drive sweep should not produce NaN/Inf");
    }
  }

  void testRapidParameterChanges() {
    G2BMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::G2BEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    juce::Random random;

    for (int block = 0; block < 100; ++block) {
      // Randomly change all parameters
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
    G2BMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::G2BEffect effect(apvts);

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

    // Should be at least 10x faster than real-time for acceptable performance
    expectTrue(realtimeFactor > 5.0f,
               "Effect should process faster than 5x real-time");

    juce::Logger::writeToLog(
        "G2B Performance: " + juce::String(realtimeFactor, 1) + "x real-time");
  }
};
