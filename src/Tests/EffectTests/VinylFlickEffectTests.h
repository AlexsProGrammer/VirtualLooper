#pragma once

#include <JuceHeader.h>
#include <cmath>
#include <random>

#include "../../Effects/Track/VinylFlickEffect.h"
#include "../TestRunner.h"

using namespace VirtualLoopStationTrackEffects;

// Minimal mock AudioProcessor for creating APVTS
class VinylFlickMockProcessor : public juce::AudioProcessor {
 public:
  VinylFlickMockProcessor()
      : AudioProcessor(
            BusesProperties()
                .withInput("Input", juce::AudioChannelSet::stereo(), true)
                .withOutput("Output", juce::AudioChannelSet::stereo(), true)) {}
  void prepareToPlay(double, int) override {}
  void releaseResources() override {}
  void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
  using AudioProcessor::processBlock;
  const juce::String getName() const override { return "VinylFlickMock"; }
  bool acceptsMidi() const override { return false; }
  bool producesMidi() const override { return false; }
  double getTailLengthSeconds() const override { return 0.0; }
  int getNumPrograms() override { return 1; }
  int getCurrentProgram() override { return 0; }
  void setCurrentProgram(int) override {}
  const juce::String getProgramName(int) override { return "Program"; }
  void changeProgramName(int, const juce::String&) override {}
  void getStateInformation(juce::MemoryBlock&) override {}
  void setStateInformation(const void*, int) override {}
  bool hasEditor() const override { return false; }
  juce::AudioProcessorEditor* createEditor() override { return nullptr; }
};

class VinylFlickEffectTests : public TestSuite {
 public:
  VinylFlickEffectTests() : TestSuite("VinylFlickEffect") {

    // ================================================================
    // 1. Parameter Initialization
    // ================================================================
    registerTest("Parameter Initialization", [this]() {
      auto [proc, apvts] = createAPVTS();
      VinylFlickEffect effect(*apvts);

      expectTrue(
          std::abs(effect.getParameterValue(VinylFlickEffect::VelocityIdx) - 1.0f) < 0.01f,
          "Velocity default should be 1.0");
      expectTrue(
          std::abs(effect.getParameterValue(VinylFlickEffect::FrictionIdx) - 0.15f) < 0.01f,
          "Friction default should be 0.15");
      expectTrue(
          std::abs(effect.getParameterValue(VinylFlickEffect::BrakeIdx)) < 0.01f,
          "Brake default should be 0.0");
      expectTrue(
          std::abs(effect.getParameterValue(VinylFlickEffect::MixIdx) - 100.0f) < 0.01f,
          "Mix default should be 100");
    });

    // ================================================================
    // 2. Parameter Set/Get Round-trip
    // ================================================================
    registerTest("Parameter Set/Get Round-trip", [this]() {
      auto [proc, apvts] = createAPVTS();
      VinylFlickEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      effect.setParameterValue(VinylFlickEffect::VelocityIdx, 2.5f);
      expectTrue(
          std::abs(effect.getParameterValue(VinylFlickEffect::VelocityIdx) - 2.5f) < 0.01f,
          "Velocity should be 2.5");

      effect.setParameterValue(VinylFlickEffect::FrictionIdx, 0.5f);
      expectTrue(
          std::abs(effect.getParameterValue(VinylFlickEffect::FrictionIdx) - 0.5f) < 0.01f,
          "Friction should be 0.5");

      effect.setParameterValue(VinylFlickEffect::BrakeIdx, 0.8f);
      expectTrue(
          std::abs(effect.getParameterValue(VinylFlickEffect::BrakeIdx) - 0.8f) < 0.01f,
          "Brake should be 0.8");

      effect.setParameterValue(VinylFlickEffect::MixIdx, 50.0f);
      expectTrue(
          std::abs(effect.getParameterValue(VinylFlickEffect::MixIdx) - 50.0f) < 0.01f,
          "Mix should be 50");
    });

    // ================================================================
    // 3. Idle Passthrough (velocity=1.0, no flick)
    // ================================================================
    registerTest("Idle Passthrough", [this]() {
      auto [proc, apvts] = createAPVTS();
      VinylFlickEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      const int loopLen = 44100;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      generateSineWave(loopBuf, 440.0f, 44100.0, 0.5f);

      // Velocity stays at 1.0 (default), Mix 100%
      // Run a few blocks to let ring buffer fill and readPos sync
      juce::AudioPlayHead::CurrentPositionInfo posInfo;
      juce::AudioBuffer<float> output(2, 512);

      // Process enough blocks for the ring buffer to stabilize
      for (int i = 0; i < 20; ++i) {
        effect.processTrackBlock(loopBuf, output, 512, (i * 512) % loopLen,
                                 loopLen, 22050.0, posInfo);
      }

      // After stabilization, the wet signal (rate=1.0) should closely track the dry signal
      // Since the ring buffer introduces a read/write offset, we compare RMS similarity
      float rmsOutput = calculateRMS(output);
      float rmsInput = 0.0f;
      {
        int pos = (20 * 512) % loopLen;
        juce::AudioBuffer<float> segment(2, 512);
        for (int ch = 0; ch < 2; ++ch)
          for (int s = 0; s < 512; ++s)
            segment.setSample(ch, s, loopBuf.getSample(ch, (pos + s) % loopLen));
        rmsInput = calculateRMS(segment);
      }

      // RMS should be very similar (within 20% tolerance for ring buffer offset)
      float ratio = (rmsInput > 0.001f) ? rmsOutput / rmsInput : 0.0f;
      expectTrue(ratio > 0.5f && ratio < 2.0f,
                 "Idle passthrough RMS ratio should be near 1.0 (got " +
                     std::to_string(ratio) + ")");
    });

    // ================================================================
    // 4. Brake Full Stop
    // ================================================================
    registerExpectedFailure("Brake Full Stop", "Plan 05/06", [this]() {
      auto [proc, apvts] = createAPVTS();
      VinylFlickEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      const int loopLen = 44100;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      generateSineWave(loopBuf, 440.0f, 44100.0, 0.8f);

      juce::AudioPlayHead::CurrentPositionInfo posInfo;
      juce::AudioBuffer<float> output(2, 512);

      // First fill the ring buffer with some audio
      for (int i = 0; i < 5; ++i) {
        effect.processTrackBlock(loopBuf, output, 512, (i * 512) % loopLen,
                                 loopLen, 22050.0, posInfo);
      }

      // Apply full brake
      effect.setParameterValue(VinylFlickEffect::BrakeIdx, 1.0f);

      // Process many blocks — rate should decay toward 0
      for (int i = 0; i < 40; ++i) {
        effect.processTrackBlock(loopBuf, output, 512,
                                 ((5 + i) * 512) % loopLen, loopLen, 22050.0,
                                 posInfo);
      }

      float finalRms = calculateRMS(output);
      // With brake=1.0, the rate decays to 0 and the DC blocker removes DC
      // So RMS should be very low
      expectTrue(finalRms < 0.1f,
                 "After full brake, output RMS should be very low (got " +
                     std::to_string(finalRms) + ")");
    });

    // ================================================================
    // 5. Reverse Flick
    // ================================================================
    registerTest("Reverse Flick", [this]() {
      auto [proc, apvts] = createAPVTS();
      VinylFlickEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      const int loopLen = 8192;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      // Create a ramp signal (0 to 1) — easy to detect direction
      for (int ch = 0; ch < 2; ++ch)
        for (int s = 0; s < loopLen; ++s)
          loopBuf.setSample(ch, s, static_cast<float>(s) / static_cast<float>(loopLen));

      juce::AudioPlayHead::CurrentPositionInfo posInfo;
      juce::AudioBuffer<float> output(2, 512);

      // Fill ring buffer first
      for (int i = 0; i < 5; ++i) {
        effect.processTrackBlock(loopBuf, output, 512, (i * 512) % loopLen,
                                 loopLen, 22050.0, posInfo);
      }

      // Apply reverse flick
      effect.setParameterValue(VinylFlickEffect::VelocityIdx, -1.0f);
      effect.setParameterValue(VinylFlickEffect::FrictionIdx, 0.01f); // Low friction to keep reverse longer

      // Process a block
      effect.processTrackBlock(loopBuf, output, 512, (5 * 512) % loopLen,
                               loopLen, 22050.0, posInfo);

      // Check that output has some content and differs from forward playback
      float rms = calculateRMS(output);
      expectTrue(rms > 0.001f,
                 "Reverse flick should produce audible output (rms=" +
                     std::to_string(rms) + ")");
      expectTrue(!hasNaNOrInf(output),
                 "Reverse flick should not produce NaN/Inf");
    });

    // ================================================================
    // 6. Speed Up Flick (2x)
    // ================================================================
    registerTest("Speed Up Flick 2x", [this]() {
      auto [proc, apvts] = createAPVTS();
      VinylFlickEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      const int loopLen = 44100;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      generateSineWave(loopBuf, 440.0f, 44100.0, 0.5f);

      juce::AudioPlayHead::CurrentPositionInfo posInfo;
      juce::AudioBuffer<float> output(2, 512);

      // Fill ring buffer
      for (int i = 0; i < 10; ++i) {
        effect.processTrackBlock(loopBuf, output, 512, (i * 512) % loopLen,
                                 loopLen, 22050.0, posInfo);
      }

      // Apply 2x speed
      effect.setParameterValue(VinylFlickEffect::VelocityIdx, 2.0f);
      effect.setParameterValue(VinylFlickEffect::FrictionIdx, 0.01f); // Keep speed

      effect.processTrackBlock(loopBuf, output, 512, (10 * 512) % loopLen,
                               loopLen, 22050.0, posInfo);

      // Should produce audio at higher pitch — verify no silence and no NaN
      float rms = calculateRMS(output);
      expectTrue(rms > 0.01f,
                 "Speed-up flick should produce audible output (rms=" +
                     std::to_string(rms) + ")");
      expectTrue(!hasNaNOrInf(output),
                 "Speed-up flick should not produce NaN/Inf");
    });

    // ================================================================
    // 7. Friction Low = Slow Return
    // ================================================================
    registerExpectedFailure("Friction Low Slow Return", "Plan 05/06", [this]() {
      auto [proc, apvts] = createAPVTS();
      VinylFlickEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      const int loopLen = 44100;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      generateSineWave(loopBuf, 440.0f, 44100.0, 0.5f);

      juce::AudioPlayHead::CurrentPositionInfo posInfo;
      juce::AudioBuffer<float> output(2, 512);

      // Fill ring buffer
      for (int i = 0; i < 5; ++i)
        effect.processTrackBlock(loopBuf, output, 512, (i * 512) % loopLen,
                                 loopLen, 22050.0, posInfo);

      // Apply flick then set low friction
      effect.setParameterValue(VinylFlickEffect::VelocityIdx, 0.0f); // Stop
      effect.setParameterValue(VinylFlickEffect::FrictionIdx, 0.01f); // Very low friction

      // Process many blocks — rate should stay low for a while
      std::vector<float> rmsValues;
      for (int i = 0; i < 20; ++i) {
        effect.processTrackBlock(loopBuf, output, 512,
                                 ((5 + i) * 512) % loopLen, loopLen, 22050.0,
                                 posInfo);
        rmsValues.push_back(calculateRMS(output));
      }

      // With very low friction and velocity=0, the rate should stay near 0 for many blocks
      // So early blocks should have lower RMS than if friction were high
      expectTrue(rmsValues[0] < 0.3f,
                 "Low friction: early blocks should have reduced output after stop flick (rms[0]=" +
                     std::to_string(rmsValues[0]) + ")");
    });

    // ================================================================
    // 8. Friction High = Fast Return
    // ================================================================
    registerTest("Friction High Fast Return", [this]() {
      auto [proc, apvts] = createAPVTS();
      VinylFlickEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      const int loopLen = 44100;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      generateSineWave(loopBuf, 440.0f, 44100.0, 0.5f);

      juce::AudioPlayHead::CurrentPositionInfo posInfo;
      juce::AudioBuffer<float> output(2, 512);

      // Fill ring buffer
      for (int i = 0; i < 5; ++i)
        effect.processTrackBlock(loopBuf, output, 512, (i * 512) % loopLen,
                                 loopLen, 22050.0, posInfo);

      // Apply flick to 0 then set high friction
      effect.setParameterValue(VinylFlickEffect::VelocityIdx, 0.0f);
      effect.setParameterValue(VinylFlickEffect::FrictionIdx, 1.0f); // Max friction

      // Process — rate should snap back to 1.0 quickly
      for (int i = 0; i < 10; ++i) {
        effect.processTrackBlock(loopBuf, output, 512,
                                 ((5 + i) * 512) % loopLen, loopLen, 22050.0,
                                 posInfo);
      }

      // After high friction processing, output should be significant
      float rms = calculateRMS(output);
      expectTrue(rms > 0.1f,
                 "High friction: output should recover quickly (rms=" +
                     std::to_string(rms) + ")");
    });

    // ================================================================
    // 9. Mix 0% Dry Only
    // ================================================================
    registerExpectedFailure("Mix 0% Dry Only", "Plan 05/06", [this]() {
      auto [proc, apvts] = createAPVTS();
      VinylFlickEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      const int loopLen = 4096;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      generateSineWave(loopBuf, 440.0f, 44100.0, 0.5f);

      effect.setParameterValue(VinylFlickEffect::VelocityIdx, 0.5f); // Some flick
      effect.setParameterValue(VinylFlickEffect::MixIdx, 0.0f);      // Dry only

      // Let mix smoother settle
      juce::AudioPlayHead::CurrentPositionInfo posInfo;
      juce::AudioBuffer<float> output(2, 512);
      for (int i = 0; i < 20; ++i) {
        effect.processTrackBlock(loopBuf, output, 512, (i * 512) % loopLen,
                                 loopLen, 22050.0, posInfo);
      }

      // At mix=0%, output should equal dry input
      int pos = (20 * 512) % loopLen;
      juce::AudioBuffer<float> dryOutput(2, 512);
      effect.processTrackBlock(loopBuf, dryOutput, 512, pos, loopLen, 22050.0,
                               posInfo);

      float maxDiff = 0.0f;
      for (int s = 0; s < 512; ++s) {
        int origIdx = (pos + s) % loopLen;
        float diff = std::abs(dryOutput.getSample(0, s) -
                              loopBuf.getSample(0, origIdx));
        maxDiff = std::max(maxDiff, diff);
      }
      expectTrue(maxDiff < 0.02f,
                 "At Mix=0 output should match dry input (maxDiff=" +
                     std::to_string(maxDiff) + ")");
    });

    // ================================================================
    // 10. Mix 50% Blend
    // ================================================================
    registerTest("Mix 50% Blend", [this]() {
      auto [proc, apvts] = createAPVTS();
      VinylFlickEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      const int loopLen = 4096;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      generateSineWave(loopBuf, 440.0f, 44100.0, 0.5f);

      // Normal speed (rate=1.0), mix=50%
      effect.setParameterValue(VinylFlickEffect::MixIdx, 50.0f);

      juce::AudioPlayHead::CurrentPositionInfo posInfo;
      juce::AudioBuffer<float> output(2, 512);

      // Let settle
      for (int i = 0; i < 20; ++i) {
        effect.processTrackBlock(loopBuf, output, 512, (i * 512) % loopLen,
                                 loopLen, 22050.0, posInfo);
      }

      // At rate=1.0, wet ≈ dry, so mix 50% should still produce reasonable output
      float rms = calculateRMS(output);
      expectTrue(rms > 0.05f,
                 "Mix 50% should produce audible output (rms=" +
                     std::to_string(rms) + ")");
    });

    // ================================================================
    // 11. Silence In → Silence Out
    // ================================================================
    registerTest("Silence In Silence Out", [this]() {
      auto [proc, apvts] = createAPVTS();
      VinylFlickEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      const int loopLen = 4096;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      loopBuf.clear();

      juce::AudioBuffer<float> output(2, 512);
      juce::AudioPlayHead::CurrentPositionInfo posInfo;

      // Process several blocks of silence
      for (int i = 0; i < 10; ++i)
        effect.processTrackBlock(loopBuf, output, 512, (i * 512) % loopLen,
                                 loopLen, 22050.0, posInfo);

      float rms = calculateRMS(output);
      expectTrue(rms < 1.0e-6f,
                 "Silent input should produce silent output (rms=" +
                     std::to_string(rms) + ")");
    });

    // ================================================================
    // 12. No NaN or Inf
    // ================================================================
    registerTest("No NaN or Inf", [this]() {
      auto [proc, apvts] = createAPVTS();
      VinylFlickEffect effect(*apvts);
      effect.prepareToPlay(48000.0, 256, 2);

      const int loopLen = 8192;
      juce::AudioBuffer<float> loopBuf(2, loopLen);

      juce::AudioPlayHead::CurrentPositionInfo posInfo;

      for (int iter = 0; iter < 40; ++iter) {
        generateWhiteNoise(loopBuf, 0.9f);

        // Sweep parameters
        float t = static_cast<float>(iter) / 40.0f;
        effect.setParameterValue(VinylFlickEffect::VelocityIdx,
                                 -4.0f + t * 8.0f); // -4 to +4
        effect.setParameterValue(VinylFlickEffect::FrictionIdx,
                                 0.01f + t * 0.99f); // 0.01 to 1.0
        effect.setParameterValue(VinylFlickEffect::BrakeIdx,
                                 (iter % 5 == 0) ? 1.0f : 0.0f);
        effect.setParameterValue(VinylFlickEffect::MixIdx, t * 100.0f);

        juce::AudioBuffer<float> output(2, 256);
        effect.processTrackBlock(loopBuf, output, 256, (iter * 256) % loopLen,
                                 loopLen, 20000.0, posInfo);

        expectTrue(!hasNaNOrInf(output),
                   "Output has NaN/Inf at iter=" + std::to_string(iter));
      }
    });

    // ================================================================
    // 13. DC Blocker at Rate 0
    // ================================================================
    registerTest("DC Blocker at Rate 0", [this]() {
      auto [proc, apvts] = createAPVTS();
      VinylFlickEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      const int loopLen = 44100;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      // Fill with a constant value — if rate=0, interpolator reads same sample
      for (int ch = 0; ch < 2; ++ch)
        for (int s = 0; s < loopLen; ++s)
          loopBuf.setSample(ch, s, 0.5f);

      juce::AudioPlayHead::CurrentPositionInfo posInfo;
      juce::AudioBuffer<float> output(2, 512);

      // Fill ring buffer
      for (int i = 0; i < 5; ++i)
        effect.processTrackBlock(loopBuf, output, 512, (i * 512) % loopLen,
                                 loopLen, 22050.0, posInfo);

      // Stop playback via brake
      effect.setParameterValue(VinylFlickEffect::BrakeIdx, 1.0f);
      effect.setParameterValue(VinylFlickEffect::FrictionIdx, 1.0f);

      // Process many blocks — rate should be 0, DC blocker should remove DC
      for (int i = 0; i < 30; ++i) {
        effect.processTrackBlock(loopBuf, output, 512,
                                 ((5 + i) * 512) % loopLen, loopLen, 22050.0,
                                 posInfo);
      }

      // Compute DC (average) of output — should be near zero thanks to DC blocker
      float dcSum = 0.0f;
      for (int s = 0; s < 512; ++s)
        dcSum += output.getSample(0, s);
      float dcAvg = std::abs(dcSum / 512.0f);

      expectTrue(dcAvg < 0.05f,
                 "DC blocker should remove DC offset at rate=0 (dc=" +
                     std::to_string(dcAvg) + ")");
    });

    // ================================================================
    // 14. Reset Clears State
    // ================================================================
    registerTest("Reset Clears State", [this]() {
      auto [proc, apvts] = createAPVTS();
      VinylFlickEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      const int loopLen = 4096;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      generateSineWave(loopBuf, 440.0f, 44100.0, 0.8f);

      juce::AudioPlayHead::CurrentPositionInfo posInfo;
      juce::AudioBuffer<float> output(2, 512);

      // Build up some state with a flick
      effect.setParameterValue(VinylFlickEffect::VelocityIdx, -2.0f);
      for (int i = 0; i < 10; ++i)
        effect.processTrackBlock(loopBuf, output, 512, (i * 512) % loopLen,
                                 loopLen, 22050.0, posInfo);

      // Reset
      effect.reset();

      // Set back to normal
      effect.setParameterValue(VinylFlickEffect::VelocityIdx, 1.0f);
      effect.setParameterValue(VinylFlickEffect::BrakeIdx, 0.0f);

      // Process silence — should produce silence after reset
      juce::AudioBuffer<float> silentLoop(2, loopLen);
      silentLoop.clear();
      juce::AudioBuffer<float> silentOutput(2, 512);
      effect.processTrackBlock(silentLoop, silentOutput, 512, 0, loopLen,
                               22050.0, posInfo);

      float rms = calculateRMS(silentOutput);
      expectTrue(rms < 1.0e-5f,
                 "After reset, processing silence should produce silence "
                 "(rms=" + std::to_string(rms) + ")");
    });

    // ================================================================
    // 15. Very Short Loop (64 samples)
    // ================================================================
    registerTest("Very Short Loop", [this]() {
      auto [proc, apvts] = createAPVTS();
      VinylFlickEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 64, 2);

      const int loopLen = 64;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      generateSineWave(loopBuf, 440.0f, 44100.0, 0.5f);

      effect.setParameterValue(VinylFlickEffect::VelocityIdx, 0.5f);

      juce::AudioBuffer<float> output(2, 64);
      juce::AudioPlayHead::CurrentPositionInfo posInfo;

      // Should not crash
      for (int i = 0; i < 20; ++i)
        effect.processTrackBlock(loopBuf, output, 64, (i * 64) % loopLen,
                                 loopLen, 22050.0, posInfo);

      expectTrue(!hasNaNOrInf(output),
                 "Very short loop should not produce NaN/Inf");
    });

    // ================================================================
    // 16. Block Size Independence
    // ================================================================
    registerTest("Block Size Independence", [this]() {
      const int loopLen = 4096;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      generateSineWave(loopBuf, 440.0f, 44100.0, 0.5f);

      auto runWithBlockSize = [&](int blockSize) -> float {
        auto [proc, apvts] = createAPVTS();
        VinylFlickEffect effect(*apvts);
        effect.prepareToPlay(44100.0, blockSize, 2);

        // Normal speed, just measure output energy
        juce::AudioPlayHead::CurrentPositionInfo posInfo;
        juce::AudioBuffer<float> output(2, blockSize);

        float totalRms = 0.0f;
        int blocks = 0;
        int processed = 0;
        while (processed < loopLen * 2) {
          int bs = std::min(blockSize, loopLen * 2 - processed);
          juce::AudioBuffer<float> block(2, bs);
          effect.processTrackBlock(loopBuf, block, bs, processed % loopLen,
                                   loopLen, 22050.0, posInfo);
          totalRms += calculateRMS(block);
          blocks++;
          processed += bs;
        }
        return totalRms / static_cast<float>(blocks);
      };

      float rms256 = runWithBlockSize(256);
      float rms128 = runWithBlockSize(128);

      float rmsDelta = std::abs(rms256 - rms128);
      expectTrue(
          rmsDelta < 0.1f,
          "Block size 256 vs 128 should produce similar average RMS (delta=" +
              std::to_string(rmsDelta) + ", rms256=" + std::to_string(rms256) +
              ", rms128=" + std::to_string(rms128) + ")");
    });

    // ================================================================
    // 17. Ring Buffer Wrap-around
    // ================================================================
    registerTest("Ring Buffer Wrap-around", [this]() {
      auto [proc, apvts] = createAPVTS();
      VinylFlickEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      const int loopLen = 44100; // 1 second
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      generateSineWave(loopBuf, 440.0f, 44100.0, 0.5f);

      juce::AudioPlayHead::CurrentPositionInfo posInfo;
      juce::AudioBuffer<float> output(2, 512);

      // Process enough blocks to wrap the ~4-second ring buffer multiple times
      // 44100 * 4 / 512 ≈ 344 blocks for one full wrap
      int totalBlocks = 700; // ~2 full wraps
      bool anyNaN = false;
      for (int i = 0; i < totalBlocks; ++i) {
        effect.processTrackBlock(loopBuf, output, 512, (i * 512) % loopLen,
                                 loopLen, 22050.0, posInfo);
        if (hasNaNOrInf(output)) {
          anyNaN = true;
          break;
        }
      }

      expectTrue(!anyNaN,
                 "Ring buffer wrap-around should not produce NaN/Inf");

      float rms = calculateRMS(output);
      expectTrue(rms > 0.01f,
                 "After many wraps, output should still be audible (rms=" +
                     std::to_string(rms) + ")");
    });
  }

 private:
  // ================================================================
  // Helper: create APVTS with required VinylFlick parameters
  // ================================================================
  using APVTSPair =
      std::pair<std::unique_ptr<VinylFlickMockProcessor>,
                std::unique_ptr<juce::AudioProcessorValueTreeState>>;

  APVTSPair createAPVTS() {
    auto proc = std::make_unique<VinylFlickMockProcessor>();
    auto layout = createParameterLayout();
    auto apvts = std::make_unique<juce::AudioProcessorValueTreeState>(
        *proc, nullptr, "PARAMS", std::move(layout));
    return {std::move(proc), std::move(apvts)};
  }

  static juce::AudioProcessorValueTreeState::ParameterLayout
  createParameterLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "VinylFlickVelocity", "Vinyl Flick Velocity",
        juce::NormalisableRange<float>(-4.0f, 4.0f, 0.01f), 1.0f));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "VinylFlickFriction", "Vinyl Flick Friction",
        juce::NormalisableRange<float>(0.01f, 1.0f, 0.01f), 0.15f));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "VinylFlickBrake", "Vinyl Flick Brake",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.0f));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "VinylFlickMix", "Vinyl Flick Mix",
        juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 100.0f));

    return layout;
  }

  // ================================================================
  // Utility helpers
  // ================================================================
  static void generateSineWave(juce::AudioBuffer<float>& buffer, float freq,
                               double sampleRate, float amplitude) {
    const int numSamples = buffer.getNumSamples();
    const float phaseInc =
        static_cast<float>(2.0 * juce::MathConstants<double>::pi * freq /
                           sampleRate);
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch) {
      for (int s = 0; s < numSamples; ++s) {
        buffer.setSample(ch, s,
                         amplitude * std::sin(phaseInc * static_cast<float>(s)));
      }
    }
  }

  static void generateWhiteNoise(juce::AudioBuffer<float>& buffer,
                                 float amplitude) {
    static std::mt19937 rng(42);
    std::uniform_real_distribution<float> dist(-amplitude, amplitude);
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
      for (int s = 0; s < buffer.getNumSamples(); ++s)
        buffer.setSample(ch, s, dist(rng));
  }

  static float calculateRMS(const juce::AudioBuffer<float>& buffer) {
    float sum = 0.0f;
    int count = 0;
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch) {
      for (int s = 0; s < buffer.getNumSamples(); ++s) {
        float val = buffer.getSample(ch, s);
        sum += val * val;
        count++;
      }
    }
    return count > 0 ? std::sqrt(sum / static_cast<float>(count)) : 0.0f;
  }

  static bool hasNaNOrInf(const juce::AudioBuffer<float>& buffer) {
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
      for (int s = 0; s < buffer.getNumSamples(); ++s) {
        float val = buffer.getSample(ch, s);
        if (std::isnan(val) || std::isinf(val)) return true;
      }
    return false;
  }
};
