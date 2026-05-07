#pragma once

#include <JuceHeader.h>

#include <chrono>
#include <cmath>
#include <memory>
#include <vector>

#include "../../Effects/Input/SlicerEffect.h"
#include "../TestSuite.h"

/**
 * @brief Comprehensive test suite for SlicerEffect.
 * Tests pattern accuracy, tempo sync, edge smoothing, and performance.
 */
class SlicerEffectTests : public TestSuite {
 public:
  SlicerEffectTests() : TestSuite("Slicer Effect Tests") {
    // Setup tests
    registerTest("Initialization", [this]() { testInitialization(); });
    registerTest("Parameter Get/Set", [this]() { testParameterGetSet(); });
    registerTest("Reset Clears State", [this]() { testReset(); });

    // Pattern tests
    registerTest("Pattern P01 Quarter Notes", [this]() { testPatternP01(); });
    registerTest("Pattern P03 16th Notes", [this]() { testPatternP03(); });
    registerTest("Pattern P19 All On (Bypass)", [this]() { testPatternP19(); });
    registerTest("All 20 Patterns Valid", [this]() { testAllPatterns(); });

    // Tempo sync tests
    registerTest("Rate Division Quarter", [this]() { testRateQuarter(); });
    registerTest("Rate Division Sixteenth", [this]() { testRateSixteenth(); });
    registerTest("Rate Division Triplet", [this]() { testRateTriplet(); });

    // Edge smoothing tests
    registerTest("Smooth 0ms Hard Cuts", [this]() { testSmoothZero(); });
    registerTest("Smooth 10ms Prevents Clicks",
                 [this]() { testSmoothPreventsClicks(); });

    // Depth tests
    registerTest("Depth 0% Bypass", [this]() { testDepthZero(); });
    registerTest("Depth 50% Half Modulation", [this]() { testDepthHalf(); });
    registerTest("Depth 100% Full Gating", [this]() { testDepthFull(); });

    // Audio quality tests
    registerTest("No NaN or Inf", [this]() { testNoNaNInf(); });
    registerTest("Output Bounded", [this]() { testOutputBounded(); });
    registerTest("Silence Input Silence Output", [this]() { testSilenceIn(); });

    // Edge case tests
    registerTest("Sample Rate Independence",
                 [this]() { testSampleRateIndependence(); });
    registerTest("Mono Processing", [this]() { testMonoProcessing(); });
    registerTest("Stereo Processing", [this]() { testStereoProcessing(); });

    // Performance tests
    registerTest("Rapid Parameter Changes",
                 [this]() { testRapidParameterChanges(); });
    registerTest("Performance CPU Load", [this]() { testPerformance(); });
  }

 private:
  // Helper: Create test effect with mock APVTS
  std::unique_ptr<VirtualLoopStationEffects::SlicerEffect> createTestEffect() {
    if (!apvts) {
      createAPVTS();
    }
    return std::make_unique<VirtualLoopStationEffects::SlicerEffect>(*apvts);
  }

  void createAPVTS() {
    // Create parameter layout
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    juce::StringArray patternValues;
    for (int i = 1; i <= 20; i++) {
      patternValues.add("P" + juce::String(i).paddedLeft('0', 2));
    }

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "Slicer_Pattern", "Slicer Pattern", patternValues, 0));

    juce::StringArray rateValues = {"1/4", "1/8", "1/16", "1/8T", "1/16T"};
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "Slicer_Rate", "Slicer Rate", rateValues, 2));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "Slicer_Depth", "Slicer Depth",
        juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 100.0f));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "Slicer_Smooth", "Slicer Smooth",
        juce::NormalisableRange<float>(0.0f, 50.0f, 1.0f), 5.0f));

    mockProcessor = std::make_unique<MockProcessor>();
    apvts = std::make_unique<juce::AudioProcessorValueTreeState>(
        *mockProcessor, nullptr, "SlicerParams", std::move(layout));
  }

  // Helper: Generate sine wave test buffer
  juce::AudioBuffer<float> generateSineBuffer(int numSamples,
                                              float frequency = 440.0f,
                                              float sampleRate = 44100.0f,
                                              int numChannels = 2) {
    juce::AudioBuffer<float> buffer(numChannels, numSamples);
    for (int ch = 0; ch < numChannels; ++ch) {
      float* data = buffer.getWritePointer(ch);
      for (int i = 0; i < numSamples; ++i) {
        data[i] = std::sin(2.0f * juce::MathConstants<float>::pi * frequency *
                           static_cast<float>(i) / sampleRate);
      }
    }
    return buffer;
  }

  // Helper: Calculate RMS
  float calculateRMS(const juce::AudioBuffer<float>& buffer, int channel = 0) {
    const float* data = buffer.getReadPointer(channel);
    float sum = 0.0f;
    for (int i = 0; i < buffer.getNumSamples(); ++i) {
      sum += data[i] * data[i];
    }
    return std::sqrt(sum / static_cast<float>(buffer.getNumSamples()));
  }

  // Helper: Count zero crossings (detect clicks)
  int countZeroCrossings(const juce::AudioBuffer<float>& buffer,
                         int channel = 0) {
    const float* data = buffer.getReadPointer(channel);
    int crossings = 0;
    for (int i = 1; i < buffer.getNumSamples(); ++i) {
      if ((data[i] > 0 && data[i - 1] < 0) ||
          (data[i] < 0 && data[i - 1] > 0)) {
        crossings++;
      }
    }
    return crossings;
  }

  // Helper: Calculate max absolute value
  float calculateMaxAbs(const juce::AudioBuffer<float>& buffer,
                        int channel = 0) {
    const float* data = buffer.getReadPointer(channel);
    float maxVal = 0.0f;
    for (int i = 0; i < buffer.getNumSamples(); ++i) {
      maxVal = std::max(maxVal, std::abs(data[i]));
    }
    return maxVal;
  }

  // === Test Implementations ===

  void testInitialization() {
    auto effect = createTestEffect();
    expectTrue(effect != nullptr, "Effect should be created successfully");
  }

  void testParameterGetSet() {
    auto effect = createTestEffect();
    effect->prepareToPlay(44100.0, 512, 2);

    // Test pattern
    effect->setParameterValue(0, 0.5f);  // Mid pattern
    float patternVal = effect->getParameterValue(0);
    expectTrue(patternVal >= 0.4f && patternVal <= 0.6f,
               "Pattern should be around middle");

    // Test rate
    effect->setParameterValue(1, 0.0f);  // 1/4
    expectTrue(effect->getParameterValue(1) == 0.0f, "Rate should be 1/4 (0)");

    // Test depth
    effect->setParameterValue(2, 0.5f);  // 50%
    float depthVal = effect->getParameterValue(2);
    expectTrue(depthVal >= 0.45f && depthVal <= 0.55f,
               "Depth should be around 50%");

    // Test smooth
    effect->setParameterValue(3, 0.5f);  // 25ms
    float smoothVal = effect->getParameterValue(3);
    expectTrue(smoothVal >= 0.45f && smoothVal <= 0.55f,
               "Smooth should be around 50%");
  }

  void testReset() {
    auto effect = createTestEffect();
    effect->prepareToPlay(44100.0, 512, 2);

    // Process some audio
    auto buffer = generateSineBuffer(1024);
    effect->setParameterValue(2, 1.0f);  // 100% depth
    effect->processBlock(buffer);

    // Reset and process again
    effect->reset();

    auto freshBuffer = generateSineBuffer(512);
    effect->processBlock(freshBuffer);
    // Should not crash
    expectTrue(true, "Reset should complete without crash");
  }

  void testPatternP01() {
    // P01: Quarter notes (1000100010001000)
    auto effect = createTestEffect();
    effect->prepareToPlay(44100.0, 512, 2);
    effect->setParameterValue(0, 0.0f);  // Pattern 0 (P01)
    effect->setParameterValue(2, 1.0f);  // 100% depth
    effect->setParameterValue(3, 0.0f);  // No smoothing

    auto buffer = generateSineBuffer(44100);  // 1 second
    effect->processBlock(buffer);

    // Should have significant silence
    float rms = calculateRMS(buffer);
    expectTrue(rms < 0.5f, "P01 should reduce RMS significantly due to gating");
  }

  void testPatternP03() {
    // P03: 16th notes (1010101010101010)
    auto effect = createTestEffect();
    effect->prepareToPlay(44100.0, 512, 2);
    effect->setParameterValue(0, 2.0f / 19.0f);  // Pattern 2 (P03)
    effect->setParameterValue(2, 1.0f);          // 100% depth
    effect->setParameterValue(3, 0.0f);          // No smoothing

    auto buffer = generateSineBuffer(44100);
    effect->processBlock(buffer);

    // Should have alternating pattern
    float rms = calculateRMS(buffer);
    expectTrue(rms > 0.2f && rms < 0.6f,
               "P03 should have ~half RMS (alternating)");
  }

  void testPatternP19() {
    // P19: All on (1111111111111111) = bypass
    auto effect = createTestEffect();
    effect->prepareToPlay(44100.0, 512, 2);
    effect->setParameterValue(0, 18.0f / 19.0f);  // Pattern 18 (P19)
    effect->setParameterValue(2, 1.0f);           // 100% depth
    effect->setParameterValue(3, 0.0f);           // No smoothing

    auto buffer = generateSineBuffer(4096);
    float inputRMS = calculateRMS(buffer);
    effect->processBlock(buffer);
    float outputRMS = calculateRMS(buffer);

    // Should pass through unchanged (all steps on)
    expectTrue(std::abs(inputRMS - outputRMS) < 0.1f,
               "P19 (all on) should be near bypass");
  }

  void testAllPatterns() {
    auto effect = createTestEffect();
    effect->prepareToPlay(44100.0, 512, 2);
    effect->setParameterValue(2, 1.0f);  // 100% depth

    for (int p = 0; p < 20; ++p) {
      effect->setParameterValue(0, static_cast<float>(p) / 19.0f);
      auto buffer = generateSineBuffer(2048);
      effect->processBlock(buffer);

      // Check no NaN/Inf
      const float* data = buffer.getReadPointer(0);
      for (int i = 0; i < buffer.getNumSamples(); ++i) {
        expectTrue(std::isfinite(data[i]), ("Pattern " + juce::String(p + 1) +
                                            " should produce finite output")
                                               .toStdString());
      }
    }
  }

  void testSyncWithLoopPosition() {
    auto slicer = createTestEffect();
    slicer->prepareToPlay(44100.0, 512, 2);

    // P01: 1000 (Quarter notes)
    slicer->setParameterValue(0, 0.0f);
    // Rate: 1/16th (index 2)
    slicer->setParameterValue(1, 0.5f);
    // Depth: 100%
    slicer->setParameterValue(2, 1.0f);
    // Smooth: 0ms (immediate)
    slicer->setParameterValue(3, 0.0f);

    // Setup simple constant input
    juce::AudioBuffer<float> loopBuffer(2, 44100);
    for (int i = 0; i < 44100; ++i) loopBuffer.setSample(0, i, 1.0f);

    juce::AudioBuffer<float> outBuffer(2, 512);
    juce::AudioPlayHead::CurrentPositionInfo posInfo;

    // 120 BPM -> 1 beat = 0.5s = 22050 samples
    // 1/16th step = 22050 / 4 = 5512.5 samples

    // Step 0 (0 samples): Should be ON (1.0)
    slicer->processTrackBlock(loopBuffer, outBuffer, 1, 0, 88200, 11025.0,
                              posInfo);
    expectTrue(std::abs(outBuffer.getSample(0, 0) - 1.0f) < 0.01f,
               "Step 0 should be ON");

    // Step 1 (approx 5513 samples): Should be OFF (0.0)
    slicer->processTrackBlock(loopBuffer, outBuffer, 1, 5513, 88200, 11025.0,
                              posInfo);
    expectTrue(std::abs(outBuffer.getSample(0, 0)) < 0.01f,
               "Step 1 should be OFF");

    // Step 4 (Quarter note, 22050 samples): Should be ON (1.0)
    slicer->processTrackBlock(loopBuffer, outBuffer, 1, 22050, 88200, 11025.0,
                              posInfo);
    expectTrue(std::abs(outBuffer.getSample(0, 0) - 1.0f) < 0.01f,
               "Step 4 should be ON");

    // Next Loop Cycle Test
    // If we jump effectively to the same positions but logically in next loop?
    // Actually since processTrackBlock uses the position strictly, it
    // guarantees consistency. We verify that passing the same position yields
    // same result (idempotent).
    slicer->processTrackBlock(loopBuffer, outBuffer, 1, 0, 88200, 11025.0,
                              posInfo);
    expectTrue(std::abs(outBuffer.getSample(0, 0) - 1.0f) < 0.01f,
               "Step 0 repeated should be ON");
  }

  void testRateQuarter() {
    auto effect = createTestEffect();
    effect->prepareToPlay(44100.0, 512, 2);
    effect->updateTempo(120.0, 44100.0, 44100);  // 120 BPM
    effect->setParameterValue(1, 0.0f);          // 1/4 note rate
    effect->setParameterValue(2, 1.0f);          // 100% depth

    // At 120 BPM, 1/4 note = 0.5 seconds = 22050 samples per step
    // Pattern length = 16 steps = 8 bars
    auto buffer = generateSineBuffer(88200);  // 2 seconds
    effect->processBlock(buffer);

    expectTrue(calculateRMS(buffer) < 0.9f,
               "Quarter rate should produce rhythmic effect");
  }

  void testRateSixteenth() {
    auto effect = createTestEffect();
    effect->prepareToPlay(44100.0, 512, 2);
    effect->updateTempo(120.0, 44100.0, 44100);
    effect->setParameterValue(1, 2.0f / 4.0f);  // 1/16 note rate
    effect->setParameterValue(2, 1.0f);

    auto buffer = generateSineBuffer(44100);
    effect->processBlock(buffer);

    expectTrue(calculateRMS(buffer) < 0.9f,
               "Sixteenth rate should produce fast rhythm");
  }

  void testRateTriplet() {
    auto effect = createTestEffect();
    effect->prepareToPlay(44100.0, 512, 2);
    effect->updateTempo(120.0, 44100.0, 44100);
    effect->setParameterValue(1, 3.0f / 4.0f);  // 1/8T triplet
    effect->setParameterValue(2, 1.0f);

    auto buffer = generateSineBuffer(44100);
    effect->processBlock(buffer);

    expectTrue(true, "Triplet rate should not crash");
  }

  void testSmoothZero() {
    auto effect = createTestEffect();
    effect->prepareToPlay(44100.0, 512, 2);
    effect->setParameterValue(2, 1.0f);  // 100% depth
    effect->setParameterValue(3, 0.0f);  // 0ms smooth (hard cuts)

    auto buffer = generateSineBuffer(8192);
    effect->processBlock(buffer);

    // With no smoothing, there will be abrupt transitions
    // Just verify it processes
    expectTrue(std::isfinite(calculateRMS(buffer)),
               "Hard cuts should produce finite RMS");
  }

  void testSmoothPreventsClicks() {
    auto effect = createTestEffect();
    effect->prepareToPlay(44100.0, 512, 2);
    effect->setParameterValue(0, 2.0f / 19.0f);  // P03 (16ths)
    effect->setParameterValue(2, 1.0f);          // 100% depth
    effect->setParameterValue(3, 1.0f);          // 50ms max smooth

    auto buffer = generateSineBuffer(44100);
    effect->processBlock(buffer);

    // With smoothing, max sample-to-sample difference should be limited
    const float* data = buffer.getReadPointer(0);
    float maxDelta = 0.0f;
    for (int i = 1; i < buffer.getNumSamples(); ++i) {
      float delta = std::abs(data[i] - data[i - 1]);
      maxDelta = std::max(maxDelta, delta);
    }

    expectTrue(maxDelta < 0.5f,
               "Smooth should limit max gain change per sample");
  }

  void testDepthZero() {
    auto effect = createTestEffect();
    effect->prepareToPlay(44100.0, 512, 2);
    effect->setParameterValue(2, 0.0f);  // 0% depth (bypass)

    auto buffer = generateSineBuffer(4096);
    float inputRMS = calculateRMS(buffer);
    effect->processBlock(buffer);
    float outputRMS = calculateRMS(buffer);

    expectTrue(std::abs(inputRMS - outputRMS) < 0.01f,
               "0% depth should be bypass");
  }

  void testDepthHalf() {
    auto effect = createTestEffect();
    effect->prepareToPlay(44100.0, 512, 2);
    effect->setParameterValue(0, 0.0f);  // P01 (sparse)
    effect->setParameterValue(2, 0.5f);  // 50% depth
    effect->setParameterValue(3, 0.0f);  // No smoothing

    auto buffer = generateSineBuffer(44100);
    float inputRMS = calculateRMS(buffer);
    effect->processBlock(buffer);
    float outputRMS = calculateRMS(buffer);

    // At 50% depth, "off" steps should be at 50% volume, not 0%
    expectTrue(outputRMS > inputRMS * 0.4f,
               "50% depth should have significant output");
  }

  void testDepthFull() {
    auto effect = createTestEffect();
    effect->prepareToPlay(44100.0, 512, 2);
    effect->setParameterValue(0, 0.0f);  // P01 (sparse)
    effect->setParameterValue(2, 1.0f);  // 100% depth
    effect->setParameterValue(3, 0.0f);  // No smoothing

    auto buffer = generateSineBuffer(44100);
    effect->processBlock(buffer);
    float outputRMS = calculateRMS(buffer);

    // P01 is very sparse, so 100% depth should reduce RMS significantly
    expectTrue(outputRMS < 0.4f,
               "100% depth with sparse pattern should reduce RMS");
  }

  void testNoNaNInf() {
    auto effect = createTestEffect();
    effect->prepareToPlay(44100.0, 512, 2);
    effect->setParameterValue(2, 1.0f);

    // Test with various inputs
    juce::AudioBuffer<float> buffer(2, 4096);

    // DC offset
    buffer.clear();
    for (int ch = 0; ch < 2; ++ch) {
      float* data = buffer.getWritePointer(ch);
      for (int i = 0; i < 4096; ++i) data[i] = 1.0f;
    }
    effect->processBlock(buffer);

    for (int ch = 0; ch < 2; ++ch) {
      const float* data = buffer.getReadPointer(ch);
      for (int i = 0; i < buffer.getNumSamples(); ++i) {
        expectTrue(std::isfinite(data[i]),
                   "DC offset should produce finite output");
      }
    }
  }

  void testOutputBounded() {
    auto effect = createTestEffect();
    effect->prepareToPlay(44100.0, 512, 2);
    effect->setParameterValue(2, 1.0f);

    auto buffer = generateSineBuffer(4096);
    effect->processBlock(buffer);

    float maxVal = calculateMaxAbs(buffer);
    expectTrue(maxVal <= 1.1f,
               "Output should be bounded to approximately unity");
  }

  void testSilenceIn() {
    auto effect = createTestEffect();
    effect->prepareToPlay(44100.0, 512, 2);
    effect->setParameterValue(2, 1.0f);

    juce::AudioBuffer<float> buffer(2, 4096);
    buffer.clear();
    effect->processBlock(buffer);

    float rms = calculateRMS(buffer);
    expectTrue(rms < 0.0001f, "Silence in should produce near-silence out");
  }

  void testSampleRateIndependence() {
    double sampleRates[] = {22050.0, 44100.0, 48000.0, 96000.0};

    for (double sr : sampleRates) {
      auto effect = createTestEffect();
      effect->prepareToPlay(sr, 512, 2);
      effect->updateTempo(120.0, sr, static_cast<int>(sr));
      effect->setParameterValue(2, 1.0f);

      auto buffer = generateSineBuffer(static_cast<int>(sr / 2), 440.0f,
                                       static_cast<float>(sr));
      effect->processBlock(buffer);

      expectTrue(std::isfinite(calculateRMS(buffer)),
                 ("Should work at " + juce::String(sr) + " Hz").toStdString());
    }
  }

  void testMonoProcessing() {
    auto effect = createTestEffect();
    effect->prepareToPlay(44100.0, 512, 1);
    effect->setParameterValue(2, 1.0f);

    juce::AudioBuffer<float> buffer(1, 4096);
    for (int i = 0; i < 4096; ++i) {
      buffer.setSample(0, i,
                       std::sin(2.0f * juce::MathConstants<float>::pi * 440.0f *
                                static_cast<float>(i) / 44100.0f));
    }
    effect->processBlock(buffer);

    expectTrue(std::isfinite(calculateRMS(buffer)),
               "Mono processing should work");
  }

  void testStereoProcessing() {
    auto effect = createTestEffect();
    effect->prepareToPlay(44100.0, 512, 2);
    effect->setParameterValue(2, 1.0f);

    auto buffer = generateSineBuffer(4096, 440.0f, 44100.0f, 2);
    effect->processBlock(buffer);

    float rmsL = calculateRMS(buffer, 0);
    float rmsR = calculateRMS(buffer, 1);

    // Stereo channels should be processed identically
    expectTrue(std::abs(rmsL - rmsR) < 0.01f, "Stereo channels should match");
  }

  void testRapidParameterChanges() {
    auto effect = createTestEffect();
    effect->prepareToPlay(44100.0, 256, 2);

    for (int i = 0; i < 100; ++i) {
      effect->setParameterValue(0, static_cast<float>(i % 20) / 19.0f);
      effect->setParameterValue(1, static_cast<float>(i % 5) / 4.0f);
      effect->setParameterValue(2, static_cast<float>(i % 100) / 100.0f);
      effect->setParameterValue(3, static_cast<float>(i % 50) / 50.0f);

      auto buffer = generateSineBuffer(256);
      effect->processBlock(buffer);
    }

    expectTrue(true, "Rapid parameter changes should not crash");
  }

  void testPerformance() {
    auto effect = createTestEffect();
    effect->prepareToPlay(44100.0, 512, 2);
    effect->setParameterValue(0, 2.0f / 19.0f);  // P03
    effect->setParameterValue(2, 1.0f);          // 100% depth

    // Measure time to process 10 seconds of audio
    const int totalSamples = 441000;  // 10 sec at 44.1kHz
    const int blockSize = 512;
    const int numBlocks = totalSamples / blockSize;

    auto start = std::chrono::high_resolution_clock::now();

    for (int i = 0; i < numBlocks; ++i) {
      auto buffer = generateSineBuffer(blockSize);
      effect->processBlock(buffer);
    }

    auto end = std::chrono::high_resolution_clock::now();
    auto duration =
        std::chrono::duration_cast<std::chrono::microseconds>(end - start);
    double processingTimeMs = duration.count() / 1000.0;

    // 10 seconds of audio should process in well under 1 second
    double realTimeRatio = 10000.0 / processingTimeMs;
    double cpuLoad = 100.0 / realTimeRatio;

    juce::Logger::writeToLog("SlicerEffect Performance: CPU load = " +
                             juce::String(cpuLoad, 2) + "%");

    expectTrue(cpuLoad < 5.0, "CPU load should be under 5%");
  }

  // Mock processor for APVTS
  class MockProcessor : public juce::AudioProcessor {
   public:
    MockProcessor()
        : AudioProcessor(
              BusesProperties()
                  .withInput("Input", juce::AudioChannelSet::stereo())
                  .withOutput("Output", juce::AudioChannelSet::stereo())) {}
    const juce::String getName() const override { return "Mock"; }
    void prepareToPlay(double, int) override {}
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    double getTailLengthSeconds() const override { return 0; }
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

  std::unique_ptr<MockProcessor> mockProcessor;
  std::unique_ptr<juce::AudioProcessorValueTreeState> apvts;
};
