/*
  ==============================================================================

    PitchBendEffectTests.h
    Created: 29 Jan 2026
    Author:  VirtualLooper Agent

    Comprehensive tests for the PitchBendEffect with focus on:
    - Crash prevention and stability
    - Modern (Lagrange) pitch shifting quality
    - Parameter smoothing and click-free operation
    - Edge cases and performance

  ==============================================================================
*/

#pragma once

#include <chrono>
#include <cmath>

#include "../../Effects/Input/PitchBendEffect.h"
#include "../TestSuite.h"

/**
 * @brief Mock AudioProcessor for creating APVTS in tests
 */
class PitchBendMockAudioProcessor : public juce::AudioProcessor {
 public:
  PitchBendMockAudioProcessor() : AudioProcessor() {}

  const juce::String getName() const override {
    return "PitchBendMockProcessor";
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
 * @brief Comprehensive test suite for PitchBendEffect
 */
class PitchBendEffectTests : public TestSuite {
 public:
  PitchBendEffectTests() : TestSuite("PitchBend Effect Tests") {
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
    registerTest("Parameter Get/Set Bend", [this]() { testBendParameter(); });
    registerTest("Parameter Get/Set Range", [this]() { testRangeParameter(); });
    registerTest("Parameter Get/Set Mix", [this]() { testMixParameter(); });

    // ========================================
    // Audio Quality Tests
    // ========================================
    registerTest("Silence In = Silence Out", [this]() { testSilenceInOut(); });
    registerTest("Signal Passthrough at Bend = 0",
                 [this]() { testPassthrough(); });
    registerTest("Pitch Up (Bend = +1, Range = 12st)",
                 [this]() { testPitchUp(); });
    registerTest("Pitch Down (Bend = -1, Range = 12st)",
                 [this]() { testPitchDown(); });
    registerTest("No NaN or Inf in Output", [this]() { testNoNaNInf(); });
    registerTest("Smooth Windowing (Minimal Clicks)",
                 [this]() { testSmoothWindowing(); });
    registerTest("Parameter Smoothing Works",
                 [this]() { testParameterSmoothing(); });

    // ========================================
    // Range Parameter Tests
    // ========================================
    registerTest("Range 2st Subtle Shift", [this]() { testRange2st(); });
    registerTest("Range 24st Extreme Shift", [this]() { testRange24st(); });

    // ========================================
    // Edge Case Tests
    // ========================================
    registerTest("Very Small Buffer Size (64 samples)",
                 [this]() { testSmallBufferSize(); });
    registerTest("Very Large Buffer Size (4096 samples)",
                 [this]() { testLargeBufferSize(); });
    registerTest("Sample Rate Independence",
                 [this]() { testSampleRateIndependence(); });
    registerTest("Rapid Bend Changes", [this]() { testRapidBendChanges(); });

    // ========================================
    // Stress Tests
    // ========================================
    registerTest("Bend Sweep (-1 to +1)", [this]() { testBendSweep(); });
    registerTest("Long Playback Session (1000 blocks)",
                 [this]() { testLongPlaybackSession(); });
    registerTest("Output Bounded (No Extreme Clipping)",
                 [this]() { testOutputBounded(); });
    registerTest("No DC Offset", [this]() { testNoDCOffset(); });
    registerTest("Dry/Wet Mix Works Correctly", [this]() { testDryWetMix(); });

    // ========================================
    // Performance Tests
    // ========================================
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

    // Bend (-1.0 to +1.0)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "PitchBendBend", "Bend",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.01f), 0.0f));

    // Range (0=2st, 1=12st, 2=24st)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "PitchBendRange", "Range",
        juce::NormalisableRange<float>(0.0f, 2.0f, 1.0f), 1.0f));

    // Mix (0-1)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "PitchBendDryWet", "Mix",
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
    PitchBendMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());

    PitchBendEffect effect(apvts);
    expectTrue(true, "Effect created without exception");
  }

  void testPrepareToPlay() {
    PitchBendMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    PitchBendEffect effect(apvts);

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
    PitchBendMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    PitchBendEffect effect(apvts);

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

  void testBendParameter() {
    PitchBendMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    PitchBendEffect effect(apvts);
    effect.prepareToPlay(44100.0, 512, 2);

    auto* param = apvts.getParameter("PitchBendBend");

    // Set to -1 (min)
    param->setValueNotifyingHost(0.0f);  // Normalized: 0 = -1.0
    expectTrue(true, "Set bend to -1.0");

    // Set to 0 (center)
    param->setValueNotifyingHost(0.5f);  // Normalized: 0.5 = 0.0
    expectTrue(true, "Set bend to 0.0");

    // Set to +1 (max)
    param->setValueNotifyingHost(1.0f);  // Normalized: 1 = +1.0
    expectTrue(true, "Set bend to +1.0");

    // Process to ensure no crash
    juce::AudioBuffer<float> buffer(2, 512);
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);
    expectTrue(!hasNaNOrInf(buffer),
               "Processing with extreme bend produces valid output");
  }

  void testRangeParameter() {
    PitchBendMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    PitchBendEffect effect(apvts);
    effect.prepareToPlay(44100.0, 512, 2);

    auto* param = apvts.getParameter("PitchBendRange");

    // Range 2st (0)
    param->setValueNotifyingHost(0.0f);
    juce::AudioBuffer<float> buffer(2, 512);
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);
    expectTrue(!hasNaNOrInf(buffer), "Range 2st produces valid output");

    // Range 12st (0.5 normalized)
    param->setValueNotifyingHost(0.5f);
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);
    expectTrue(!hasNaNOrInf(buffer), "Range 12st produces valid output");

    // Range 24st (1)
    param->setValueNotifyingHost(1.0f);
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);
    expectTrue(!hasNaNOrInf(buffer), "Range 24st produces valid output");
  }

  void testMixParameter() {
    PitchBendMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    PitchBendEffect effect(apvts);
    effect.prepareToPlay(44100.0, 512, 2);

    auto* param = apvts.getParameter("PitchBendDryWet");

    // Full wet
    param->setValueNotifyingHost(1.0f);
    juce::AudioBuffer<float> buffer(2, 512);
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);
    expectTrue(!hasNaNOrInf(buffer), "Mix at 1.0 produces valid output");

    // Full dry
    param->setValueNotifyingHost(0.0f);

    // Let smoothing settle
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
  // Audio Quality Tests
  //==========================================================================

  void testSilenceInOut() {
    PitchBendMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    PitchBendEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    juce::AudioBuffer<float> buffer(2, 512);
    buffer.clear();

    effect.processBlock(buffer);

    float maxVal = getMaxAbsValue(buffer);
    expectTrue(maxVal < 0.001f, "Silence input produces near-silence output");
  }

  void testPassthrough() {
    PitchBendMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    PitchBendEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    apvts.getParameter("PitchBendBend")->setValueNotifyingHost(0.5f);  // 0.0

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
    expectTrue(freq > 380.0f && freq < 500.0f,
               "At Bend = 0, frequency should stay near 440 Hz");
  }

  void testPitchUp() {
    PitchBendMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    PitchBendEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    apvts.getParameter("PitchBendBend")->setValueNotifyingHost(1.0f);   // +1.0
    apvts.getParameter("PitchBendRange")->setValueNotifyingHost(0.5f);  // 12st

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
    expectTrue(rms > 0.01f, "Pitch up should produce audio output");

    // Frequency should be higher (near 880 Hz for +12 semitones)
    float freq = estimateFrequency(buffer, 44100.0);
    expectTrue(freq > 600.0f, "Pitch up (+12 st) should increase frequency");
  }

  void testPitchDown() {
    PitchBendMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    PitchBendEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    apvts.getParameter("PitchBendBend")->setValueNotifyingHost(0.0f);   // -1.0
    apvts.getParameter("PitchBendRange")->setValueNotifyingHost(0.5f);  // 12st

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
    expectTrue(rms > 0.01f, "Pitch down should produce audio output");

    // Frequency should be lower (near 220 Hz for -12 semitones)
    float freq = estimateFrequency(buffer, 44100.0);
    expectTrue(freq < 350.0f, "Pitch down (-12 st) should decrease frequency");
  }

  void testNoNaNInf() {
    PitchBendMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    PitchBendEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Process many blocks with various inputs
    for (int block = 0; block < 500; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      float freq = 50.0f + static_cast<float>(block) * 10.0f;
      generateSineWave(buffer, freq, 44100.0);

      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "No NaN/Inf in block " + std::to_string(block));
    }
  }

  void testSmoothWindowing() {
    PitchBendMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    PitchBendEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    apvts.getParameter("PitchBendBend")->setValueNotifyingHost(1.0f);  // +1.0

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
    expectTrue(clicks < 10, "Should have smooth windowing with minimal clicks");
  }

  void testParameterSmoothing() {
    PitchBendMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    PitchBendEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Start at neutral
    apvts.getParameter("PitchBendBend")->setValueNotifyingHost(0.5f);

    for (int i = 0; i < 20; ++i) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);
    }

    // Jump to max bend mid-block
    apvts.getParameter("PitchBendBend")->setValueNotifyingHost(1.0f);

    juce::AudioBuffer<float> buffer(2, 512);
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);

    // Should not have excessive clicks due to smoothing
    int clicks = countClicks(buffer, 0.3f);
    expectTrue(clicks < 20,
               "Parameter smoothing should prevent clicks on abrupt changes");
  }

  //==========================================================================
  // Range Parameter Tests
  //==========================================================================

  void testRange2st() {
    PitchBendMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    PitchBendEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    apvts.getParameter("PitchBendBend")->setValueNotifyingHost(1.0f);   // +1.0
    apvts.getParameter("PitchBendRange")->setValueNotifyingHost(0.0f);  // 2st

    // Warm up
    for (int i = 0; i < 50; ++i) {
      juce::AudioBuffer<float> warmup(2, 512);
      generateSineWave(warmup, 440.0f, 44100.0);
      effect.processBlock(warmup);
    }

    juce::AudioBuffer<float> buffer(2, 4096);
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);

    // +2 semitones should give ~494 Hz (440 * 2^(2/12))
    float freq = estimateFrequency(buffer, 44100.0);
    expectTrue(freq > 460.0f && freq < 530.0f,
               "Range 2st should produce subtle pitch shift");
  }

  void testRange24st() {
    PitchBendMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    PitchBendEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    apvts.getParameter("PitchBendBend")->setValueNotifyingHost(1.0f);   // +1.0
    apvts.getParameter("PitchBendRange")->setValueNotifyingHost(1.0f);  // 24st

    // Warm up
    for (int i = 0; i < 50; ++i) {
      juce::AudioBuffer<float> warmup(2, 512);
      generateSineWave(warmup, 440.0f, 44100.0);
      effect.processBlock(warmup);
    }

    juce::AudioBuffer<float> buffer(2, 4096);
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);

    // +24 semitones (2 octaves) should give ~1760 Hz
    float freq = estimateFrequency(buffer, 44100.0);
    expectTrue(freq > 1200.0f,
               "Range 24st should produce extreme pitch shift up");
  }

  //==========================================================================
  // Edge Case Tests
  //==========================================================================

  void testSmallBufferSize() {
    PitchBendMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    PitchBendEffect effect(apvts);

    effect.prepareToPlay(44100.0, 64, 2);

    for (int block = 0; block < 100; ++block) {
      juce::AudioBuffer<float> buffer(2, 64);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);
      expectTrue(!hasNaNOrInf(buffer), "Small buffer (64) stable");
    }
  }

  void testLargeBufferSize() {
    PitchBendMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    PitchBendEffect effect(apvts);

    effect.prepareToPlay(44100.0, 4096, 2);

    for (int block = 0; block < 20; ++block) {
      juce::AudioBuffer<float> buffer(2, 4096);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);
      expectTrue(!hasNaNOrInf(buffer), "Large buffer (4096) stable");
    }
  }

  void testSampleRateIndependence() {
    PitchBendMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    PitchBendEffect effect(apvts);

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

  void testRapidBendChanges() {
    PitchBendMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    PitchBendEffect effect(apvts);

    effect.prepareToPlay(44100.0, 256, 2);

    // Rapidly change bend parameter
    for (int block = 0; block < 100; ++block) {
      float bend = static_cast<float>(block % 20) / 20.0f;  // Oscillate 0-1
      apvts.getParameter("PitchBendBend")->setValueNotifyingHost(bend);

      juce::AudioBuffer<float> buffer(2, 256);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer), "Stable during rapid bend changes");
    }
  }

  //==========================================================================
  // Stress Tests
  //==========================================================================

  void testBendSweep() {
    PitchBendMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    PitchBendEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Sweep from -1 to +1 over 1000 blocks
    for (int block = 0; block < 1000; ++block) {
      float bendNorm = static_cast<float>(block) / 999.0f;  // 0 to 1
      apvts.getParameter("PitchBendBend")->setValueNotifyingHost(bendNorm);

      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer), "Stable during bend sweep");
    }
  }

  void testLongPlaybackSession() {
    PitchBendMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    PitchBendEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    apvts.getParameter("PitchBendBend")->setValueNotifyingHost(0.75f);

    // Process 1000 blocks (~11.6 seconds at 44100Hz, 512 samples)
    for (int block = 0; block < 1000; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "Long session stable at block " + std::to_string(block));
    }
  }

  void testOutputBounded() {
    PitchBendMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    PitchBendEffect effect(apvts);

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
    PitchBendMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    PitchBendEffect effect(apvts);

    effect.prepareToPlay(44100.0, 2048, 2);

    // Warm up
    for (int i = 0; i < 50; ++i) {
      juce::AudioBuffer<float> warmup(2, 2048);
      generateSineWave(warmup, 440.0f, 44100.0);
      effect.processBlock(warmup);
    }

    juce::AudioBuffer<float> buffer(2, 8192);
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);

    float dcOffset = calculateDCOffset(buffer);
    expectTrue(std::abs(dcOffset) < 0.01f, "Should have minimal DC offset");
  }

  void testDryWetMix() {
    PitchBendMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    PitchBendEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    apvts.getParameter("PitchBendBend")->setValueNotifyingHost(1.0f);  // +1.0

    // Full wet (100%)
    apvts.getParameter("PitchBendDryWet")->setValueNotifyingHost(1.0f);
    for (int i = 0; i < 30; ++i) {
      juce::AudioBuffer<float> warmup(2, 512);
      generateSineWave(warmup, 440.0f, 44100.0);
      effect.processBlock(warmup);
    }

    juce::AudioBuffer<float> wetBuffer(2, 4096);
    generateSineWave(wetBuffer, 440.0f, 44100.0);
    effect.processBlock(wetBuffer);

    float wetFreq = estimateFrequency(wetBuffer, 44100.0);

    // Full dry (0%) - should pass through unchanged
    effect.reset();
    apvts.getParameter("PitchBendDryWet")->setValueNotifyingHost(0.0f);
    for (int i = 0; i < 50; ++i) {
      juce::AudioBuffer<float> warmup(2, 512);
      generateSineWave(warmup, 440.0f, 44100.0);
      effect.processBlock(warmup);
    }

    juce::AudioBuffer<float> dryBuffer(2, 4096);
    generateSineWave(dryBuffer, 440.0f, 44100.0);
    effect.processBlock(dryBuffer);

    float dryFreq = estimateFrequency(dryBuffer, 44100.0);

    expectTrue(dryFreq < wetFreq,
               "Dry (0%) should have lower freq than wet (shifted up)");
    expectTrue(dryFreq > 400.0f && dryFreq < 500.0f,
               "Dry (0%) should be near original 440 Hz");
  }

  //==========================================================================
  // Performance Tests
  //==========================================================================

  void testPerformance() {
    PitchBendMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    PitchBendEffect effect(apvts);

    const double sampleRate = 44100.0;
    const int bufferSize = 512;
    const int numBlocks = 1000;

    effect.prepareToPlay(sampleRate, bufferSize, 2);
    apvts.getParameter("PitchBendBend")->setValueNotifyingHost(0.75f);

    // Warm up
    for (int i = 0; i < 10; ++i) {
      juce::AudioBuffer<float> warmup(2, bufferSize);
      generateSineWave(warmup, 440.0f, sampleRate);
      effect.processBlock(warmup);
    }

    // Benchmark
    auto startTime = std::chrono::high_resolution_clock::now();

    for (int block = 0; block < numBlocks; ++block) {
      juce::AudioBuffer<float> buffer(2, bufferSize);
      generateSineWave(buffer, 440.0f, sampleRate);
      effect.processBlock(buffer);
    }

    auto endTime = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(
                        endTime - startTime)
                        .count();

    // Calculate real-time factor
    double totalSamples = static_cast<double>(numBlocks * bufferSize);
    double audioSeconds = totalSamples / sampleRate;
    double processingSeconds = static_cast<double>(duration) / 1000000.0;
    double realTimeFactor = audioSeconds / processingSeconds;

    expectTrue(realTimeFactor > 5.0, "Should achieve >5x real-time (got " +
                                         std::to_string(realTimeFactor) + "x)");
  }
};
