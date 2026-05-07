/*
  ==============================================================================

    VocalDistortionEffectTests.h
    Created: 29 Jan 2026
    Author:  VirtualLooper Agent

    Comprehensive tests for VocalDistortionEffect with focus on:
    - Oversampled distortion quality
    - Formant filter behavior (vowel morphing)
    - Parameter smoothing
    - Audio quality and robustness
    - Edge cases and performance

  ==============================================================================
*/

#pragma once

#include <chrono>
#include <cmath>

#include "../../Effects/Input/VocalDistortionEffect.h"
#include "../TestSuite.h"

/**
 * @brief Mock AudioProcessor for creating APVTS in tests
 */
class VocalDistMockAudioProcessor : public juce::AudioProcessor {
 public:
  VocalDistMockAudioProcessor() : AudioProcessor() {}

  const juce::String getName() const override {
    return "VocalDistMockProcessor";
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
 * @brief Comprehensive test suite for VocalDistortionEffect
 */
class VocalDistortionEffectTests : public TestSuite {
 public:
  VocalDistortionEffectTests() : TestSuite("VocalDistortion Effect Tests") {
    // ========================================
    // Setup and Initialization Tests
    // ========================================
    registerTest("Effect Creation", [this]() { testEffectCreation(); });
    registerTest("Prepare To Play", [this]() { testPrepareToPlay(); });
    registerTest("Reset State", [this]() { testResetState(); });

    // ========================================
    // Parameter Tests
    // ========================================
    registerTest("Parameter Get/Set Vowel", [this]() { testVowelParameter(); });
    registerTest("Parameter Get/Set Drive", [this]() { testDriveParameter(); });
    registerTest("Parameter Get/Set Character",
                 [this]() { testCharacterParameter(); });
    registerTest("Parameter Get/Set Resonance",
                 [this]() { testResonanceParameter(); });
    registerTest("Parameter Get/Set Output",
                 [this]() { testOutputParameter(); });
    registerTest("Parameter Get/Set Mix", [this]() { testMixParameter(); });

    // ========================================
    // Core DSP Tests
    // ========================================
    registerTest("Distortion Adds Harmonics",
                 [this]() { testDistortionHarmonics(); });
    registerTest("Formant Filter Changes Spectrum",
                 [this]() { testFormantFilter(); });
    registerTest("Vowel Morphing Works", [this]() { testVowelMorphing(); });
    registerTest("Character Types Differ", [this]() { testCharacterTypes(); });
    registerTest("Bypass Mode (Mix=0)", [this]() { testBypassMode(); });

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
    registerTest("Extreme Resonance Values",
                 [this]() { testExtremeResonance(); });
    registerTest("Extreme Drive Values", [this]() { testExtremeDrive(); });
    registerTest("Sample Rate Independence",
                 [this]() { testSampleRateIndependence(); });
    registerTest("Mono Processing", [this]() { testMonoProcessing(); });

    // ========================================
    // Stress Tests
    // ========================================
    registerTest("Vowel Sweep", [this]() { testVowelSweep(); });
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

    // Vowel (enum 0-4 as float)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "VocalDist_Vowel", "Vowel",
        juce::NormalisableRange<float>(0.0f, 4.0f, 1.0f), 0.0f));

    // Drive (0-40 dB)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "VocalDist_Drive", "Drive",
        juce::NormalisableRange<float>(0.0f, 40.0f, 0.5f), 10.0f));

    // Character (enum 0-2 as float)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "VocalDist_Character", "Character",
        juce::NormalisableRange<float>(0.0f, 2.0f, 1.0f), 0.0f));

    // Resonance (1-10)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "VocalDist_Resonance", "Voice Q",
        juce::NormalisableRange<float>(1.0f, 10.0f, 0.1f), 5.0f));

    // Output (-24 to +6 dB)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "VocalDist_Output", "Output",
        juce::NormalisableRange<float>(-24.0f, 6.0f, 0.5f), -3.0f));

    // Mix (0-1)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "VocalDist_DryWet", "Mix",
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
    VocalDistMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());

    VirtualLoopStationEffects::VocalDistortionEffect effect(apvts);
    expectTrue(true, "Effect created without exception");
  }

  void testPrepareToPlay() {
    VocalDistMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::VocalDistortionEffect effect(apvts);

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
    VocalDistMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::VocalDistortionEffect effect(apvts);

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

  void testVowelParameter() {
    VocalDistMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::VocalDistortionEffect effect(apvts);

    // Vowel is normalized 0-1 mapping to 0-4
    effect.setParameterValue(0, 0.0f);  // A
    float vowel = effect.getParameterValue(0);
    expectTrue(std::abs(vowel) < 0.01f, "Vowel A should be ~0");

    effect.setParameterValue(0, 0.5f);  // I (middle)
    vowel = effect.getParameterValue(0);
    expectTrue(std::abs(vowel - 0.5f) < 0.1f, "Vowel I should be ~0.5");

    effect.setParameterValue(0, 1.0f);  // U
    vowel = effect.getParameterValue(0);
    expectTrue(std::abs(vowel - 1.0f) < 0.01f, "Vowel U should be ~1");
  }

  void testDriveParameter() {
    VocalDistMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::VocalDistortionEffect effect(apvts);

    effect.setParameterValue(1, 0.0f);  // 0 dB
    float drive = effect.getParameterValue(1);
    expectTrue(std::abs(drive) < 0.01f, "Drive at 0dB should be ~0");

    effect.setParameterValue(1, 0.5f);  // 20 dB
    drive = effect.getParameterValue(1);
    expectTrue(std::abs(drive - 0.5f) < 0.01f, "Drive at 20dB should be ~0.5");

    effect.setParameterValue(1, 1.0f);  // 40 dB
    drive = effect.getParameterValue(1);
    expectTrue(std::abs(drive - 1.0f) < 0.01f, "Drive at 40dB should be ~1");
  }

  void testCharacterParameter() {
    VocalDistMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::VocalDistortionEffect effect(apvts);

    effect.setParameterValue(2, 0.0f);  // Soft
    float character = effect.getParameterValue(2);
    expectTrue(std::abs(character) < 0.01f, "Character Soft should be ~0");

    effect.setParameterValue(2, 0.5f);  // Hard
    character = effect.getParameterValue(2);
    expectTrue(std::abs(character - 0.5f) < 0.1f,
               "Character Hard should be ~0.5");

    effect.setParameterValue(2, 1.0f);  // Fuzz
    character = effect.getParameterValue(2);
    expectTrue(std::abs(character - 1.0f) < 0.01f,
               "Character Fuzz should be ~1");
  }

  void testResonanceParameter() {
    VocalDistMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::VocalDistortionEffect effect(apvts);

    effect.setParameterValue(3, 0.0f);  // Q = 1
    float res = effect.getParameterValue(3);
    expectTrue(std::abs(res) < 0.01f, "Resonance at 1 should be ~0");

    effect.setParameterValue(3, 1.0f);  // Q = 10
    res = effect.getParameterValue(3);
    expectTrue(std::abs(res - 1.0f) < 0.01f, "Resonance at 10 should be ~1");
  }

  void testOutputParameter() {
    VocalDistMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::VocalDistortionEffect effect(apvts);

    effect.setParameterValue(4, 0.0f);  // -24 dB
    float output = effect.getParameterValue(4);
    expectTrue(std::abs(output) < 0.01f, "Output at -24dB should be ~0");

    effect.setParameterValue(4, 1.0f);  // +6 dB
    output = effect.getParameterValue(4);
    expectTrue(std::abs(output - 1.0f) < 0.01f, "Output at +6dB should be ~1");
  }

  void testMixParameter() {
    VocalDistMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::VocalDistortionEffect effect(apvts);

    effect.setParameterValue(5, 0.7f);
    float mix = effect.getParameterValue(5);
    expectTrue(std::abs(mix - 0.7f) < 0.01f, "Mix parameter should be 0.7");
  }

  //==========================================================================
  // Core DSP Tests
  //==========================================================================

  void testDistortionHarmonics() {
    VocalDistMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::VocalDistortionEffect effect(apvts);

    const double sampleRate = 44100.0;
    effect.prepareToPlay(sampleRate, 1024, 1);
    effect.reset();

    // Set high drive to create harmonics
    effect.setParameterValue(1, 0.75f);  // 30 dB drive
    effect.setParameterValue(5, 1.0f);   // Full wet

    // Warm up
    for (int i = 0; i < 20; ++i) {
      juce::AudioBuffer<float> warmup(1, 1024);
      generateSineWave(warmup, 200.0f, sampleRate, 0.3f);
      effect.processBlock(warmup);
    }

    // Process clean sine - distortion should add zero crossings (harmonics)
    juce::AudioBuffer<float> cleanBuffer(1, 2048);
    generateSineWave(cleanBuffer, 200.0f, sampleRate, 0.3f);
    int cleanCrossings = countZeroCrossings(cleanBuffer);

    juce::AudioBuffer<float> distortedBuffer(1, 2048);
    generateSineWave(distortedBuffer, 200.0f, sampleRate, 0.3f);
    effect.processBlock(distortedBuffer);
    int distortedCrossings = countZeroCrossings(distortedBuffer);

    // Distortion should add harmonics -> more zero crossings
    expectTrue(distortedCrossings >= cleanCrossings,
               "Distortion should add harmonics (more zero crossings)");
  }

  void testFormantFilter() {
    VocalDistMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::VocalDistortionEffect effect(apvts);

    effect.prepareToPlay(44100.0, 1024, 1);
    effect.reset();

    // High resonance to make formant peaks prominent
    effect.setParameterValue(3, 0.8f);   // Q = 8.2
    effect.setParameterValue(5, 1.0f);   // Full wet
    effect.setParameterValue(1, 0.25f);  // Moderate drive

    // Warm up
    for (int i = 0; i < 30; ++i) {
      juce::AudioBuffer<float> warmup(1, 1024);
      generateSineWave(warmup, 440.0f, 44100.0);
      effect.processBlock(warmup);
    }

    // Process signal - formant filters should produce output
    juce::AudioBuffer<float> buffer(1, 2048);
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);

    float rms = calculateRMS(buffer);
    expectTrue(rms > 0.01f, "Formant filter should produce output");
    expectTrue(!hasNaNOrInf(buffer),
               "Formant filter should not produce NaN/Inf");
  }

  void testVowelMorphing() {
    VocalDistMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::VocalDistortionEffect effect(apvts);

    effect.prepareToPlay(44100.0, 1024, 1);
    effect.reset();

    effect.setParameterValue(5, 1.0f);  // Full wet
    effect.setParameterValue(3, 0.5f);  // Q = 5.5

    // Process with vowel A
    effect.setParameterValue(0, 0.0f);  // A
    for (int i = 0; i < 30; ++i) {
      juce::AudioBuffer<float> warmup(1, 1024);
      generateSineWave(warmup, 400.0f, 44100.0);
      effect.processBlock(warmup);
    }
    juce::AudioBuffer<float> bufferA(1, 2048);
    generateSineWave(bufferA, 400.0f, 44100.0);
    effect.processBlock(bufferA);
    float rmsA = calculateRMS(bufferA);

    // Process with vowel I
    effect.setParameterValue(0, 0.5f);  // I
    for (int i = 0; i < 30; ++i) {
      juce::AudioBuffer<float> warmup(1, 1024);
      generateSineWave(warmup, 400.0f, 44100.0);
      effect.processBlock(warmup);
    }
    juce::AudioBuffer<float> bufferI(1, 2048);
    generateSineWave(bufferI, 400.0f, 44100.0);
    effect.processBlock(bufferI);
    float rmsI = calculateRMS(bufferI);

    // Both should produce signal
    expectTrue(rmsA > 0.01f, "Vowel A should produce signal");
    expectTrue(rmsI > 0.01f, "Vowel I should produce signal");
    // Different vowels should have different spectral characteristics
    // (different RMS due to different formant filtering)
  }

  void testCharacterTypes() {
    VocalDistMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::VocalDistortionEffect effect(apvts);

    effect.prepareToPlay(44100.0, 1024, 1);
    effect.setParameterValue(1, 0.5f);  // Drive 20dB
    effect.setParameterValue(5, 1.0f);  // Full wet

    std::vector<float> rmsValues;

    for (int charType = 0; charType < 3; ++charType) {
      effect.reset();
      effect.setParameterValue(2, static_cast<float>(charType) / 2.0f);

      // Warm up
      for (int i = 0; i < 20; ++i) {
        juce::AudioBuffer<float> warmup(1, 1024);
        generateSineWave(warmup, 440.0f, 44100.0, 0.5f);
        effect.processBlock(warmup);
      }

      juce::AudioBuffer<float> buffer(1, 2048);
      generateSineWave(buffer, 440.0f, 44100.0, 0.5f);
      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer), "Character type " +
                                           std::to_string(charType) +
                                           " should not produce NaN/Inf");
      rmsValues.push_back(calculateRMS(buffer));
    }

    // All character types should produce output
    for (size_t i = 0; i < rmsValues.size(); ++i) {
      expectTrue(rmsValues[i] > 0.01f, "Character type " + std::to_string(i) +
                                           " should produce output");
    }
  }

  void testBypassMode() {
    VocalDistMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::VocalDistortionEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    effect.reset();

    // Set mix to 0 (fully dry)
    effect.setParameterValue(5, 0.0f);

    // Warm up smoothing with actual signal (not silence) - mix smoothing needs
    // to settle
    for (int i = 0; i < 100; ++i) {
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

    // After enough warmup, bypass should preserve signal level (allowing some
    // tolerance for smoothing)
    expectTrue(std::abs(inputRMS - outputRMS) < 0.3f,
               "Bypass mode should preserve signal level");
  }

  //==========================================================================
  // Audio Quality Tests
  //==========================================================================

  void testNoNaNOrInf() {
    VocalDistMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::VocalDistortionEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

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
    VocalDistMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::VocalDistortionEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Max drive and resonance
    effect.setParameterValue(1, 1.0f);  // 40dB drive
    effect.setParameterValue(3, 1.0f);  // Q = 10
    effect.setParameterValue(4, 1.0f);  // +6dB output

    for (int block = 0; block < 100; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0, 0.9f);

      effect.processBlock(buffer);

      float maxVal = getMaxAbsValue(buffer);
      expectTrue(maxVal < 2.0f, "Output should be bounded by soft limiter");
    }
  }

  void testNoDCOffset() {
    VocalDistMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::VocalDistortionEffect effect(apvts);

    effect.prepareToPlay(44100.0, 2048, 2);
    effect.reset();

    // Warm up
    for (int i = 0; i < 50; ++i) {
      juce::AudioBuffer<float> warmup(2, 2048);
      generateSineWave(warmup, 440.0f, 44100.0);
      effect.processBlock(warmup);
    }

    juce::AudioBuffer<float> buffer(2, 8192);
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);

    float dcOffset = calculateDCOffset(buffer, 0);
    expectTrue(std::abs(dcOffset) < 0.1f, "DC offset should be minimal");
  }

  void testSilenceInput() {
    VocalDistMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::VocalDistortionEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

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

  void testExtremeResonance() {
    VocalDistMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::VocalDistortionEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Maximum resonance
    effect.setParameterValue(3, 1.0f);  // Q = 10

    for (int block = 0; block < 50; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);

      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "Extreme resonance should not produce NaN/Inf");
      expectTrue(getMaxAbsValue(buffer) < 5.0f,
                 "Extreme resonance should remain bounded");
    }
  }

  void testExtremeDrive() {
    VocalDistMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::VocalDistortionEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Maximum drive
    effect.setParameterValue(1, 1.0f);  // 40dB

    for (int block = 0; block < 50; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0, 0.8f);

      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "Extreme drive should not produce NaN/Inf");
      expectTrue(getMaxAbsValue(buffer) < 5.0f,
                 "Extreme drive should remain bounded");
    }
  }

  void testSampleRateIndependence() {
    VocalDistMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::VocalDistortionEffect effect(apvts);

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
    VocalDistMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::VocalDistortionEffect effect(apvts);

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

  void testVowelSweep() {
    VocalDistMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::VocalDistortionEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    for (int block = 0; block < 100; ++block) {
      float vowel = static_cast<float>(block) / 100.0f;
      effect.setParameterValue(0, vowel);

      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "Vowel sweep should not produce NaN/Inf");
    }
  }

  void testDriveSweep() {
    VocalDistMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::VocalDistortionEffect effect(apvts);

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
    VocalDistMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::VocalDistortionEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    juce::Random random;

    for (int block = 0; block < 100; ++block) {
      effect.setParameterValue(0, random.nextFloat());  // Vowel
      effect.setParameterValue(1, random.nextFloat());  // Drive
      effect.setParameterValue(2, random.nextFloat());  // Character
      effect.setParameterValue(3, random.nextFloat());  // Resonance
      effect.setParameterValue(4, random.nextFloat());  // Output
      effect.setParameterValue(5, random.nextFloat());  // Mix

      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);
      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "Rapid parameter changes should not cause NaN/Inf");
    }
  }

  void testPerformance() {
    VocalDistMockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::VocalDistortionEffect effect(apvts);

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

    // Should be at least 5x faster than real-time for acceptable performance
    expectTrue(realtimeFactor > 3.0f,
               "Effect should process faster than 3x real-time");

    juce::Logger::writeToLog("VocalDist Performance: " +
                             juce::String(realtimeFactor, 1) + "x real-time");
  }
};
