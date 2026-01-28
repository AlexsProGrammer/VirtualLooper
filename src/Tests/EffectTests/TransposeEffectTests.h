/*
  ==============================================================================

    TransposeEffectTests.h
    Created: 28 Jan 2026
    Author:  VirtualLooper Agent

    Comprehensive tests for the TransposeEffect with focus on:
    - Crash prevention and stability
    - Both Mode 1 (SOLA) and Mode 2 (Phase Vocoder) processing
    - Pitch accuracy and audio quality
    - Edge cases and performance

  ==============================================================================
*/

#pragma once

#include <chrono>
#include <cmath>

#include "../../Effects/Input/TransposeEffect.h"
#include "../TestSuite.h"

/**
 * @brief Mock AudioProcessor for creating APVTS in tests
 */
class TransposeMockAudioProcessor : public juce::AudioProcessor {
 public:
  TransposeMockAudioProcessor() : AudioProcessor() {}

  const juce::String getName() const override {
    return "TransposeMockProcessor";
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

using namespace VirtualLoopStationEffects;

/**
 * @brief Comprehensive test suite for TransposeEffect
 */
class TransposeEffectTests : public TestSuite {
 public:
  TransposeEffectTests() : TestSuite("Transpose Effect Tests") {
    // ========================================
    // Setup and Initialization Tests
    // ========================================
    registerTest("Effect Creation Without Crash",
                 [this]() { testEffectCreation(); });
    registerTest("Prepare To Play Various Sample Rates",
                 [this]() { testPrepareToPlay(); });
    registerTest("Reset Clears State", [this]() { testResetState(); });

    // ========================================
    // Parameter Tests
    // ========================================
    registerTest("Parameter Get/Set Semitones",
                 [this]() { testSemitonesParameter(); });
    registerTest("Parameter Get/Set Mode", [this]() { testModeParameter(); });
    registerTest("Parameter Get/Set Mix", [this]() { testMixParameter(); });

    // ========================================
    // Mode 1 (Classic/SOLA) Tests
    // ========================================
    registerTest("Mode 1: Silence In = Silence Out",
                 [this]() { testMode1Silence(); });
    registerTest("Mode 1: Signal Passthrough at 0 Semitones",
                 [this]() { testMode1Passthrough(); });
    registerTest("Mode 1: Pitch Up (+12 st)", [this]() { testMode1PitchUp(); });
    registerTest("Mode 1: Pitch Down (-12 st)",
                 [this]() { testMode1PitchDown(); });
    registerTest("Mode 1: No NaN or Inf", [this]() { testMode1NoNaNInf(); });
    registerTest("Mode 1: Smooth Windowing (No Clicks)",
                 [this]() { testMode1SmoothWindowing(); });

    // ========================================
    // Mode 2 (Advanced/Phase Vocoder) Tests
    // ========================================
    registerTest("Mode 2: Produces Output After Warmup",
                 [this]() { testMode2ProducesOutput(); });
    registerTest("Mode 2: No Memory Corruption",
                 [this]() { testMode2NoMemoryCorruption(); });
    registerTest("Mode 2: Stability Under Load",
                 [this]() { testMode2Stability(); });

    // ========================================
    // Edge Case Tests
    // ========================================
    registerTest("Extreme Pitch Ratios",
                 [this]() { testExtremePitchRatios(); });
    registerTest("Very Small Buffer Size (64 samples)",
                 [this]() { testSmallBufferSize(); });
    registerTest("Very Large Buffer Size (4096 samples)",
                 [this]() { testLargeBufferSize(); });
    registerTest("Quick Mode Switching", [this]() { testModeSwitching(); });
    registerTest("Sample Rate Independence",
                 [this]() { testSampleRateIndependence(); });

    // ========================================
    // Audio Quality Tests
    // ========================================
    registerTest("Output Bounded (No Clipping > 6.0)",
                 [this]() { testOutputBounded(); });
    registerTest("No DC Offset", [this]() { testNoDCOffset(); });
    registerTest("Dry/Wet Mix Works Correctly", [this]() { testDryWetMix(); });

    // ========================================
    // Stress Tests
    // ========================================
    registerTest("Semitone Sweep (-12 to +12)",
                 [this]() { testSemitoneSweep(); });
    registerTest("Rapid Parameter Changes",
                 [this]() { testRapidParameterChanges(); });
    registerTest("Long Playback Session (1000 blocks)",
                 [this]() { testLongPlaybackSession(); });
    registerTest("Performance Benchmark (>5x real-time)",
                 [this]() { testPerformance(); });
  }

 private:
  //==========================================================================
  // Test Helpers
  //==========================================================================

  juce::AudioProcessorValueTreeState::ParameterLayout
  createTestParameterLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    // Semitones (-12 to +12)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "TransposeSemitones", "Semitones",
        juce::NormalisableRange<float>(-12.0f, 12.0f, 1.0f), 0.0f));

    // Cents (-100 to +100) - kept in code but not in JSON
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "TransposeCents", "Cents",
        juce::NormalisableRange<float>(-100.0f, 100.0f, 1.0f), 0.0f));

    // Mode (0=Classic, 1=Advanced)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "TransposeMode", "Mode",
        juce::NormalisableRange<float>(0.0f, 1.0f, 1.0f), 0.0f));

    // Window Size (kept in code but not in JSON)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "TransposeWindowSize", "WindowSize",
        juce::NormalisableRange<float>(0.0f, 4.0f, 1.0f), 2.0f));

    // Mix (0-1)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "TransposeDryWet", "Mix",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 1.0f));

    return layout;
  }

  /**
   * @brief Generates a sine wave buffer
   */
  void generateSineWave(juce::AudioBuffer<float>& buffer, float frequency,
                        double sampleRate, float amplitude = 0.5f,
                        float phaseOffset = 0.0f) {
    const float twoPi = juce::MathConstants<float>::twoPi;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel) {
      float* data = buffer.getWritePointer(channel);
      for (int sample = 0; sample < buffer.getNumSamples(); ++sample) {
        data[sample] = amplitude *
                       std::sin(twoPi * frequency * static_cast<float>(sample) /
                                    static_cast<float>(sampleRate) +
                                phaseOffset);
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

  /**
   * @brief Count clicks/discontinuities in buffer
   */
  int countClicks(const juce::AudioBuffer<float>& buffer,
                  float threshold = 0.1f) {
    const float* data = buffer.getReadPointer(0);
    int clicks = 0;
    for (int i = 1; i < buffer.getNumSamples(); ++i) {
      if (std::abs(data[i] - data[i - 1]) > threshold) {
        clicks++;
      }
    }
    return clicks;
  }

  //==========================================================================
  // Setup and Initialization Tests
  //==========================================================================

  void testEffectCreation() {
    TransposeMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());

    TransposeEffect effect(apvts);
    expectTrue(true, "Effect created without exception");
  }

  void testPrepareToPlay() {
    TransposeMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    TransposeEffect effect(apvts);

    // Test various sample rates
    effect.prepareToPlay(22050.0, 512, 2);
    expectTrue(true, "prepareToPlay at 22050 Hz succeeded");

    effect.prepareToPlay(44100.0, 512, 2);
    expectTrue(true, "prepareToPlay at 44100 Hz succeeded");

    effect.prepareToPlay(48000.0, 256, 2);
    expectTrue(true, "prepareToPlay at 48000 Hz succeeded");

    effect.prepareToPlay(96000.0, 1024, 2);
    expectTrue(true, "prepareToPlay at 96000 Hz succeeded");

    effect.prepareToPlay(44100.0, 128, 1);
    expectTrue(true, "prepareToPlay mono at 44100 Hz succeeded");
  }

  void testResetState() {
    TransposeMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    TransposeEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Process some audio
    juce::AudioBuffer<float> buffer(2, 512);
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);

    // Reset
    effect.reset();
    expectTrue(true, "Reset completed without exception");

    // Process again - should not crash
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);
    expectTrue(!hasNaNOrInf(buffer),
               "Processing after reset produces valid output");
  }

  //==========================================================================
  // Parameter Tests
  //==========================================================================

  void testSemitonesParameter() {
    TransposeMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    TransposeEffect effect(apvts);
    effect.prepareToPlay(44100.0, 512, 2);

    // Test setting semitones via APVTS
    auto* param = apvts.getParameter("TransposeSemitones");

    param->setValueNotifyingHost(0.0f);  // -12
    expectTrue(true, "Set semitones to -12");

    param->setValueNotifyingHost(0.5f);  // 0
    expectTrue(true, "Set semitones to 0");

    param->setValueNotifyingHost(1.0f);  // +12
    expectTrue(true, "Set semitones to +12");

    // Process to ensure no crash
    juce::AudioBuffer<float> buffer(2, 512);
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);
    expectTrue(!hasNaNOrInf(buffer),
               "Processing with extreme semitones produces valid output");
  }

  void testModeParameter() {
    TransposeMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    TransposeEffect effect(apvts);
    effect.prepareToPlay(44100.0, 512, 2);

    auto* param = apvts.getParameter("TransposeMode");

    // Mode 0 (Classic)
    param->setValueNotifyingHost(0.0f);
    juce::AudioBuffer<float> buffer(2, 512);
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);
    expectTrue(!hasNaNOrInf(buffer), "Mode 1 (Classic) produces valid output");

    // Mode 1 (Advanced)
    param->setValueNotifyingHost(1.0f);
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);
    expectTrue(!hasNaNOrInf(buffer), "Mode 2 (Advanced) produces valid output");
  }

  void testMixParameter() {
    TransposeMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    TransposeEffect effect(apvts);
    effect.prepareToPlay(44100.0, 512, 2);

    auto* param = apvts.getParameter("TransposeDryWet");

    // Full wet
    param->setValueNotifyingHost(1.0f);
    juce::AudioBuffer<float> buffer(2, 512);
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);
    expectTrue(!hasNaNOrInf(buffer), "Mix at 1.0 produces valid output");

    // Full dry
    param->setValueNotifyingHost(0.0f);
    generateSineWave(buffer, 440.0f, 44100.0);

    // Need to let smoothing settle
    for (int i = 0; i < 50; ++i) {
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);
    }
    expectTrue(!hasNaNOrInf(buffer), "Mix at 0.0 produces valid output");

    // 50% mix
    param->setValueNotifyingHost(0.5f);
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);
    expectTrue(!hasNaNOrInf(buffer), "Mix at 0.5 produces valid output");
  }

  //==========================================================================
  // Mode 1 (Classic/SOLA) Tests
  //==========================================================================

  void testMode1Silence() {
    TransposeMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    TransposeEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    apvts.getParameter("TransposeMode")->setValueNotifyingHost(0.0f);

    juce::AudioBuffer<float> buffer(2, 512);
    buffer.clear();

    effect.processBlock(buffer);

    float maxVal = getMaxAbsValue(buffer);
    expectTrue(maxVal < 0.001f, "Silence input produces near-silence output");
  }

  void testMode1Passthrough() {
    TransposeMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    TransposeEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    apvts.getParameter("TransposeMode")->setValueNotifyingHost(0.0f);
    apvts.getParameter("TransposeSemitones")
        ->setValueNotifyingHost(0.5f);  // 0 st

    // Warm up
    for (int i = 0; i < 30; ++i) {
      juce::AudioBuffer<float> warmup(2, 512);
      generateSineWave(warmup, 440.0f, 44100.0);
      effect.processBlock(warmup);
    }

    juce::AudioBuffer<float> buffer(2, 4096);
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);

    // Frequency should stay around 440 Hz
    float freq = estimateFrequency(buffer, 44100.0);
    expectTrue(freq > 400.0f && freq < 480.0f,
               "At 0 semitones, frequency should stay near 440 Hz");
  }

  void testMode1PitchUp() {
    TransposeMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    TransposeEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    apvts.getParameter("TransposeMode")->setValueNotifyingHost(0.0f);
    apvts.getParameter("TransposeSemitones")
        ->setValueNotifyingHost(1.0f);  // +12 st

    // Warm up
    for (int i = 0; i < 50; ++i) {
      juce::AudioBuffer<float> warmup(2, 512);
      generateSineWave(warmup, 440.0f, 44100.0);
      effect.processBlock(warmup);
    }

    juce::AudioBuffer<float> buffer(2, 4096);
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);

    // Verify output is not silent and contains signal
    float rms = calculateRMS(buffer);
    expectTrue(rms > 0.01f, "Pitch up (+12 st) should produce audio output");

    // Frequency should be higher
    float freq = estimateFrequency(buffer, 44100.0);
    expectTrue(freq > 600.0f, "Pitch up (+12 st) should increase frequency");
  }

  void testMode1PitchDown() {
    TransposeMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    TransposeEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    apvts.getParameter("TransposeMode")->setValueNotifyingHost(0.0f);
    apvts.getParameter("TransposeSemitones")
        ->setValueNotifyingHost(0.0f);  // -12 st

    // Warm up
    for (int i = 0; i < 50; ++i) {
      juce::AudioBuffer<float> warmup(2, 512);
      generateSineWave(warmup, 440.0f, 44100.0);
      effect.processBlock(warmup);
    }

    juce::AudioBuffer<float> buffer(2, 4096);
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);

    // Verify output is not silent
    float rms = calculateRMS(buffer);
    expectTrue(rms > 0.01f, "Pitch down (-12 st) should produce audio output");

    // Frequency should be lower
    float freq = estimateFrequency(buffer, 44100.0);
    expectTrue(freq < 350.0f, "Pitch down (-12 st) should decrease frequency");
  }

  void testMode1NoNaNInf() {
    TransposeMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    TransposeEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    apvts.getParameter("TransposeMode")->setValueNotifyingHost(0.0f);

    // Process many blocks with various inputs
    for (int block = 0; block < 200; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      float freq = 50.0f + static_cast<float>(block) * 20.0f;
      generateSineWave(buffer, freq, 44100.0);

      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "Mode 1: No NaN/Inf in block " + std::to_string(block));
    }
  }

  void testMode1SmoothWindowing() {
    TransposeMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    TransposeEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    apvts.getParameter("TransposeMode")->setValueNotifyingHost(0.0f);
    apvts.getParameter("TransposeSemitones")
        ->setValueNotifyingHost(1.0f);  // +12 st

    // Warm up
    for (int i = 0; i < 50; ++i) {
      juce::AudioBuffer<float> warmup(2, 512);
      generateSineWave(warmup, 440.0f, 44100.0);
      effect.processBlock(warmup);
    }

    // Process and check for clicks
    juce::AudioBuffer<float> buffer(2, 4096);
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);

    int clicks =
        countClicks(buffer, 0.5f);  // High threshold for obvious clicks
    expectTrue(clicks < 10,
               "Mode 1 should have smooth windowing with minimal clicks");
  }

  //==========================================================================
  // Mode 2 (Advanced/Phase Vocoder) Tests
  //==========================================================================

  void testMode2ProducesOutput() {
    TransposeMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    TransposeEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    apvts.getParameter("TransposeMode")
        ->setValueNotifyingHost(1.0f);  // Advanced

    bool hasOutput = false;

    // Phase vocoder needs warmup for latency
    for (int block = 0; block < 100; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);

      if (calculateRMS(buffer) > 0.01f) {
        hasOutput = true;
        break;
      }
    }

    expectTrue(hasOutput,
               "Mode 2 should eventually produce output after warmup");
  }

  void testMode2NoMemoryCorruption() {
    TransposeMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    TransposeEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    apvts.getParameter("TransposeMode")->setValueNotifyingHost(1.0f);

    // Process many blocks - this would crash if there was memory corruption
    for (int block = 0; block < 500; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);

      expectTrue(
          !hasNaNOrInf(buffer),
          "Mode 2: No memory corruption in block " + std::to_string(block));
    }
  }

  void testMode2Stability() {
    TransposeMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    TransposeEffect effect(apvts);

    effect.prepareToPlay(44100.0, 256, 2);
    apvts.getParameter("TransposeMode")->setValueNotifyingHost(1.0f);

    // Change semitones while processing
    for (int block = 0; block < 100; ++block) {
      float st = static_cast<float>(block % 24) / 24.0f;  // Sweep 0-1
      apvts.getParameter("TransposeSemitones")->setValueNotifyingHost(st);

      juce::AudioBuffer<float> buffer(2, 256);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer), "Mode 2 stable during semitone sweep");
    }
  }

  //==========================================================================
  // Edge Case Tests
  //==========================================================================

  void testExtremePitchRatios() {
    TransposeMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    TransposeEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Test -12 semitones
    apvts.getParameter("TransposeSemitones")->setValueNotifyingHost(0.0f);

    for (int block = 0; block < 50; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);
      expectTrue(!hasNaNOrInf(buffer), "Extreme pitch down stable");
    }

    // Test +12 semitones
    apvts.getParameter("TransposeSemitones")->setValueNotifyingHost(1.0f);

    for (int block = 0; block < 50; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);
      expectTrue(!hasNaNOrInf(buffer), "Extreme pitch up stable");
    }
  }

  void testSmallBufferSize() {
    TransposeMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    TransposeEffect effect(apvts);

    effect.prepareToPlay(44100.0, 64, 2);

    for (int block = 0; block < 100; ++block) {
      juce::AudioBuffer<float> buffer(2, 64);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);
      expectTrue(!hasNaNOrInf(buffer), "Small buffer (64) stable");
    }
  }

  void testLargeBufferSize() {
    TransposeMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    TransposeEffect effect(apvts);

    effect.prepareToPlay(44100.0, 4096, 2);

    for (int block = 0; block < 20; ++block) {
      juce::AudioBuffer<float> buffer(2, 4096);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);
      expectTrue(!hasNaNOrInf(buffer), "Large buffer (4096) stable");
    }
  }

  void testModeSwitching() {
    TransposeMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    TransposeEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    for (int i = 0; i < 50; ++i) {
      // Toggle mode
      float mode = static_cast<float>(i % 2);
      apvts.getParameter("TransposeMode")->setValueNotifyingHost(mode);

      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer), "Mode switching stable");
    }
  }

  void testSampleRateIndependence() {
    TransposeMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    TransposeEffect effect(apvts);

    std::vector<double> sampleRates = {22050.0, 44100.0, 48000.0, 96000.0};

    for (double sr : sampleRates) {
      effect.prepareToPlay(sr, 512, 2);
      effect.reset();

      for (int block = 0; block < 30; ++block) {
        juce::AudioBuffer<float> buffer(2, 512);
        generateSineWave(buffer, 440.0f, sr);
        effect.processBlock(buffer);

        expectTrue(
            !hasNaNOrInf(buffer),
            "Stable at sample rate " + std::to_string(static_cast<int>(sr)));
      }
    }
  }

  //==========================================================================
  // Audio Quality Tests
  //==========================================================================

  void testOutputBounded() {
    TransposeMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    TransposeEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    for (int block = 0; block < 100; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0, 0.9f);  // High amplitude
      effect.processBlock(buffer);

      float maxVal = getMaxAbsValue(buffer);
      expectTrue(maxVal < 6.0f, "Output should be reasonably bounded");
    }
  }

  void testNoDCOffset() {
    TransposeMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    TransposeEffect effect(apvts);

    effect.prepareToPlay(44100.0, 2048, 2);
    effect.reset();

    // Warm up
    for (int i = 0; i < 50; ++i) {
      juce::AudioBuffer<float> warmup(2, 2048);
      generateSineWave(warmup, 440.0f, 44100.0);
      effect.processBlock(warmup);
    }

    // Test with longer buffer for accurate measurement
    juce::AudioBuffer<float> buffer(2, 8192);
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);

    float dcOffset = calculateDCOffset(buffer, 0);
    expectTrue(std::abs(dcOffset) < 0.1f, "DC offset should be minimal");
  }

  void testDryWetMix() {
    TransposeMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    TransposeEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Full dry - should pass through original
    apvts.getParameter("TransposeDryWet")->setValueNotifyingHost(0.0f);
    apvts.getParameter("TransposeSemitones")
        ->setValueNotifyingHost(1.0f);  // +12 st

    // Let smoothing settle
    for (int i = 0; i < 50; ++i) {
      juce::AudioBuffer<float> warmup(2, 512);
      generateSineWave(warmup, 440.0f, 44100.0);
      effect.processBlock(warmup);
    }

    juce::AudioBuffer<float> buffer(2, 4096);
    generateSineWave(buffer, 440.0f, 44100.0);
    juce::AudioBuffer<float> original(2, 4096);
    original.makeCopyOf(buffer);

    effect.processBlock(buffer);

    // At 0% wet, the output frequency should be close to 440 Hz (original)
    float freq = estimateFrequency(buffer, 44100.0);
    expectTrue(freq > 350.0f && freq < 550.0f,
               "At 0% wet, frequency should stay near original 440 Hz");
  }

  //==========================================================================
  // Stress Tests
  //==========================================================================

  void testSemitoneSweep() {
    TransposeMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    TransposeEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    for (int st = -12; st <= 12; ++st) {
      float normalized = (static_cast<float>(st) + 12.0f) / 24.0f;
      apvts.getParameter("TransposeSemitones")
          ->setValueNotifyingHost(normalized);

      for (int block = 0; block < 10; ++block) {
        juce::AudioBuffer<float> buffer(2, 512);
        generateSineWave(buffer, 440.0f, 44100.0);
        effect.processBlock(buffer);
        expectTrue(!hasNaNOrInf(buffer),
                   "Semitone sweep stable at " + std::to_string(st) + " st");
      }
    }
  }

  void testRapidParameterChanges() {
    TransposeMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    TransposeEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    juce::Random random;

    for (int block = 0; block < 100; ++block) {
      // Randomly change all parameters
      apvts.getParameter("TransposeSemitones")
          ->setValueNotifyingHost(random.nextFloat());
      apvts.getParameter("TransposeMode")
          ->setValueNotifyingHost(random.nextFloat() > 0.5f ? 1.0f : 0.0f);
      apvts.getParameter("TransposeDryWet")
          ->setValueNotifyingHost(random.nextFloat());

      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "Rapid parameter changes should not cause NaN/Inf");
    }
  }

  void testLongPlaybackSession() {
    TransposeMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    TransposeEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // 1000 blocks = ~11.6 seconds of audio at 44100 Hz
    for (int block = 0; block < 1000; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);

      if (block % 100 == 0) {
        expectTrue(!hasNaNOrInf(buffer),
                   "Long session stable at block " + std::to_string(block));
      }
    }
    expectTrue(true, "Long playback session completed successfully");
  }

  void testPerformance() {
    TransposeMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    TransposeEffect effect(apvts);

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

    // Should be at least 5x faster than real-time
    expectTrue(realtimeFactor > 5.0,
               "Effect should process faster than 5x real-time");

    juce::Logger::writeToLog("Transpose Performance: " +
                             juce::String(realtimeFactor, 1) + "x real-time");
  }
};
