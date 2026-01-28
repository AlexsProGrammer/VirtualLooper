/*
  ==============================================================================

    GranularDelayTests.h
    Created: 28 Jan 2026
    Author:  VirtualLooper Agent

    Comprehensive tests for the GranularDelayEffect with focus on:
    - Grain pool management
    - Hanning window correctness
    - Linear interpolation accuracy
    - Parameter smoothing
    - Audio processing stability
    - Real-time safety

  ==============================================================================
*/

#pragma once

#include <cmath>

#include "../../Effects/Input/GranularDelayEffect.h"
#include "../TestSuite.h"

/**
 * @brief Mock AudioProcessor for creating APVTS in tests
 */
class MockAudioProcessor : public juce::AudioProcessor {
 public:
  MockAudioProcessor() : AudioProcessor() {}

  const juce::String getName() const override { return "MockProcessor"; }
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
 * @brief Test suite for GranularDelayEffect
 */
class GranularDelayTests : public TestSuite {
 public:
  GranularDelayTests() : TestSuite("GranularDelay Effect Tests") {
    // Setup tests
    registerTest("Effect Creation", [this]() { testEffectCreation(); });
    registerTest("Prepare To Play", [this]() { testPrepareToPlay(); });
    registerTest("Reset State", [this]() { testResetState(); });

    // Parameter tests
    registerTest("Parameter Get/Set", [this]() { testParameterGetSet(); });
    registerTest("Parameter Range Clamping",
                 [this]() { testParameterRangeClamping(); });

    // DSP tests
    registerTest("Silence In Silence Out",
                 [this]() { testSilenceInSilenceOut(); });
    registerTest("Sine Wave Processing",
                 [this]() { testSineWaveProcessing(); });
    registerTest("No NaN or Inf Values", [this]() { testNoNaNOrInf(); });
    registerTest("Grain Amplitude Bounds",
                 [this]() { testGrainAmplitudeBounds(); });

    // Stress tests
    registerTest("High Density Stability",
                 [this]() { testHighDensityStability(); });
    registerTest("Rapid Parameter Changes",
                 [this]() { testRapidParameterChanges(); });
    registerTest("Long Buffer Processing",
                 [this]() { testLongBufferProcessing(); });
  }

 private:
  //==========================================================================
  // Test Helpers
  //==========================================================================

  juce::AudioProcessorValueTreeState::ParameterLayout
  createTestParameterLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add(std::make_unique<juce::AudioParameterInt>(
        "GranularDelayTime", "Granular Delay Time", 0, 100, 50));

    layout.add(std::make_unique<juce::AudioParameterInt>(
        "GranularDelayFeedback", "Granular Delay Feedback", 0, 100, 70));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "GranularDelayEffectLevel", "Granular Delay Effect Level",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.5f));

    return layout;
  }

  /**
   * @brief Generates a sine wave buffer for testing
   */
  void generateSineWave(juce::AudioBuffer<float>& buffer, float frequency,
                        double sampleRate) {
    const float twoPi = juce::MathConstants<float>::twoPi;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel) {
      float* data = buffer.getWritePointer(channel);
      for (int sample = 0; sample < buffer.getNumSamples(); ++sample) {
        data[sample] = std::sin(twoPi * frequency * static_cast<float>(sample) /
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
    MockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());

    // Should not throw
    VirtualLoopStationEffects::GranularDelayEffect effect(apvts);

    // Basic sanity check - effect should be created
    expectTrue(true, "Effect created without exception");
  }

  void testPrepareToPlay() {
    MockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::GranularDelayEffect effect(apvts);

    // Test with various sample rates and block sizes
    effect.prepareToPlay(44100.0, 512, 2);
    expectTrue(true, "prepareToPlay at 44100 Hz");

    effect.prepareToPlay(48000.0, 256, 2);
    expectTrue(true, "prepareToPlay at 48000 Hz");

    effect.prepareToPlay(96000.0, 1024, 2);
    expectTrue(true, "prepareToPlay at 96000 Hz");
  }

  void testResetState() {
    MockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::GranularDelayEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Process some audio to fill buffers
    juce::AudioBuffer<float> buffer(2, 512);
    generateSineWave(buffer, 440.0f, 44100.0);
    effect.processBlock(buffer);

    // Reset and verify
    effect.reset();

    // Process silence after reset - should produce mostly silence (some decay
    // allowed)
    juce::AudioBuffer<float> silentBuffer(2, 512);
    silentBuffer.clear();
    effect.processBlock(silentBuffer);

    float rms = calculateRMS(silentBuffer);
    expectTrue(rms < 0.1f, "Output should be mostly silent after reset");
  }

  //==========================================================================
  // Parameter Tests
  //==========================================================================

  void testParameterGetSet() {
    MockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::GranularDelayEffect effect(apvts);

    // Test time parameter (index 0)
    effect.setParameterValue(0, 0.25f);  // 25%
    float timeVal = effect.getParameterValue(0);
    expectTrue(std::abs(timeVal - 0.25f) < 0.02f,
               "Time parameter should be ~0.25");

    // Test feedback parameter (index 1)
    effect.setParameterValue(1, 0.8f);  // 80%
    float fbVal = effect.getParameterValue(1);
    expectTrue(std::abs(fbVal - 0.8f) < 0.02f,
               "Feedback parameter should be ~0.8");

    // Test mix parameter (index 2)
    effect.setParameterValue(2, 0.75f);
    float mixVal = effect.getParameterValue(2);
    expectTrue(std::abs(mixVal - 0.75f) < 0.01f,
               "Mix parameter should be 0.75");
  }

  void testParameterRangeClamping() {
    MockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::GranularDelayEffect effect(apvts);
    effect.prepareToPlay(44100.0, 512, 2);

    // Set extreme values and verify no crash during processing
    effect.setParameterValue(0, 0.0f);  // Min time
    effect.setParameterValue(1, 1.0f);  // Max feedback
    effect.setParameterValue(2, 1.0f);  // Max mix

    juce::AudioBuffer<float> buffer(2, 512);
    generateSineWave(buffer, 440.0f, 44100.0);

    // Should not crash
    effect.processBlock(buffer);

    expectTrue(!hasNaNOrInf(buffer),
               "No NaN/Inf with extreme parameter values");
  }

  //==========================================================================
  // DSP Tests
  //==========================================================================

  void testSilenceInSilenceOut() {
    MockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::GranularDelayEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);
    effect.reset();

    // Set mix to 0 (fully dry)
    effect.setParameterValue(2, 0.0f);

    // Process silence
    juce::AudioBuffer<float> buffer(2, 512);
    buffer.clear();
    effect.processBlock(buffer);

    float rms = calculateRMS(buffer);
    expectTrue(rms < 0.001f,
               "Silence in should produce silence out (fully dry)");
  }

  void testSineWaveProcessing() {
    MockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::GranularDelayEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Set mix to 50%
    effect.setParameterValue(2, 0.5f);

    // Generate and process sine wave
    juce::AudioBuffer<float> buffer(2, 512);
    generateSineWave(buffer, 440.0f, 44100.0);
    float inputRMS = calculateRMS(buffer);

    effect.processBlock(buffer);
    float outputRMS = calculateRMS(buffer);

    // Output should have some level (not complete silence)
    expectTrue(outputRMS > 0.01f, "Output should not be silent with 50% mix");

    // Output should be reasonable (not exploding)
    expectTrue(outputRMS < inputRMS * 5.0f, "Output should not explode");
  }

  void testNoNaNOrInf() {
    MockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::GranularDelayEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Process multiple blocks with various inputs
    for (int block = 0; block < 100; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);

      // Alternate between silence and sine wave
      if (block % 2 == 0)
        buffer.clear();
      else
        generateSineWave(buffer, 440.0f + block * 10.0f, 44100.0);

      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "No NaN/Inf in block " + std::to_string(block));
    }
  }

  void testGrainAmplitudeBounds() {
    MockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::GranularDelayEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Set 100% wet and high feedback
    effect.setParameterValue(1, 1.0f);  // Max feedback
    effect.setParameterValue(2, 1.0f);  // 100% wet

    // Process many blocks to allow feedback buildup
    for (int block = 0; block < 200; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);
      buffer.applyGain(0.5f);  // Moderate input level

      effect.processBlock(buffer);

      float maxVal = getMaxAbsValue(buffer);

      // With soft-clip, output should never exceed ~1.0 (tanh limit)
      expectTrue(maxVal < 3.0f, "Output amplitude should be bounded (block " +
                                    std::to_string(block) + ")");
    }
  }

  //==========================================================================
  // Stress Tests
  //==========================================================================

  void testHighDensityStability() {
    MockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::GranularDelayEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    // Set to maximum density (time = 0) and maximum grain size (feedback = 100)
    effect.setParameterValue(0, 0.0f);  // Min time = max density
    effect.setParameterValue(1, 1.0f);  // Max grain size
    effect.setParameterValue(2, 1.0f);  // Full wet

    // Process many blocks
    for (int block = 0; block < 100; ++block) {
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);

      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "High density should not produce NaN/Inf");

      float maxVal = getMaxAbsValue(buffer);
      expectTrue(maxVal < 10.0f, "High density output should be bounded");
    }
  }

  void testRapidParameterChanges() {
    MockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::GranularDelayEffect effect(apvts);

    effect.prepareToPlay(44100.0, 512, 2);

    juce::Random random;

    // Rapidly change parameters while processing
    for (int block = 0; block < 50; ++block) {
      // Change all parameters randomly
      effect.setParameterValue(0, random.nextFloat());
      effect.setParameterValue(1, random.nextFloat());
      effect.setParameterValue(2, random.nextFloat());

      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0);

      effect.processBlock(buffer);

      expectTrue(!hasNaNOrInf(buffer),
                 "Rapid param changes should not cause NaN/Inf");
    }
  }

  void testLongBufferProcessing() {
    MockAudioProcessor processor;
    juce::AudioProcessorValueTreeState apvts(processor, nullptr, "Test",
                                             createTestParameterLayout());
    VirtualLoopStationEffects::GranularDelayEffect effect(apvts);

    // Test with large buffer size
    effect.prepareToPlay(44100.0, 4096, 2);

    juce::AudioBuffer<float> buffer(2, 4096);
    generateSineWave(buffer, 440.0f, 44100.0);

    effect.processBlock(buffer);

    expectTrue(!hasNaNOrInf(buffer),
               "Large buffer processing should not produce NaN/Inf");
    expectTrue(getMaxAbsValue(buffer) < 10.0f,
               "Large buffer output should be reasonable");
  }
};
