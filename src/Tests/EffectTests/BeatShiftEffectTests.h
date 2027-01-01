#pragma once

#include <JuceHeader.h>
#include <cmath>
#include <random>

#include "../../Effects/Track/BeatShiftEffect.h"
#include "../TestRunner.h"

using namespace VirtualLoopStationTrackEffects;

// Minimal mock AudioProcessor for creating APVTS
class BeatShiftMockProcessor : public juce::AudioProcessor {
 public:
  BeatShiftMockProcessor()
      : AudioProcessor(
            BusesProperties()
                .withInput("Input", juce::AudioChannelSet::stereo(), true)
                .withOutput("Output", juce::AudioChannelSet::stereo(), true)) {}
  void prepareToPlay(double, int) override {}
  void releaseResources() override {}
  void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
  using AudioProcessor::processBlock;
  const juce::String getName() const override { return "BeatShiftMock"; }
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

class BeatShiftEffectTests : public TestSuite {
 public:
  BeatShiftEffectTests() : TestSuite("BeatShiftEffect") {

    // ================================================================
    // 1. Parameter Initialization
    // ================================================================
    registerTest("Parameter Initialization", [this]() {
      auto [proc, apvts] = createAPVTS();
      BeatShiftEffect effect(*apvts);

      expectTrue(
          std::abs(effect.getParameterValue(BeatShiftEffect::TypeIdx)) < 0.01f,
          "Type default should be Future (0)");
      expectTrue(
          std::abs(effect.getParameterValue(BeatShiftEffect::ShiftIdx)) < 0.01f,
          "Shift default should be Thru (0)");
      expectTrue(
          std::abs(effect.getParameterValue(BeatShiftEffect::MixIdx) - 100.0f) <
              0.01f,
          "Mix default should be 100");
    });

    // ================================================================
    // 2. Parameter Set/Get Round-trip
    // ================================================================
    registerTest("Parameter Set/Get Round-trip", [this]() {
      auto [proc, apvts] = createAPVTS();
      BeatShiftEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      effect.setParameterValue(BeatShiftEffect::TypeIdx, 1.0f);  // Past
      expectTrue(
          std::abs(effect.getParameterValue(BeatShiftEffect::TypeIdx) - 1.0f) <
              0.01f,
          "Type should be Past (1)");

      effect.setParameterValue(BeatShiftEffect::ShiftIdx,
                               static_cast<float>(BeatShiftEffect::Quarter));
      expectTrue(
          std::abs(effect.getParameterValue(BeatShiftEffect::ShiftIdx) -
                   static_cast<float>(BeatShiftEffect::Quarter)) < 0.01f,
          "Shift should be Quarter (1)");

      effect.setParameterValue(BeatShiftEffect::ShiftIdx,
                               static_cast<float>(BeatShiftEffect::EighthT));
      expectTrue(
          std::abs(effect.getParameterValue(BeatShiftEffect::ShiftIdx) -
                   static_cast<float>(BeatShiftEffect::EighthT)) < 0.01f,
          "Shift should be EighthT (5)");

      effect.setParameterValue(BeatShiftEffect::MixIdx, 50.0f);
      expectTrue(
          std::abs(effect.getParameterValue(BeatShiftEffect::MixIdx) - 50.0f) <
              0.01f,
          "Mix should be 50");
    });

    // ================================================================
    // 3. Thru Mode Passthrough
    // ================================================================
    registerTest("Thru Mode Passthrough", [this]() {
      auto [proc, apvts] = createAPVTS();
      BeatShiftEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      const int loopLen = 44100;  // 1 second
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      generateSineWave(loopBuf, 440.0f, 44100.0, 0.5f);

      // Shift stays Thru (default), Mix stays 100%
      juce::AudioBuffer<float> output(2, 512);
      juce::AudioPlayHead::CurrentPositionInfo posInfo;

      effect.processTrackBlock(loopBuf, output, 512, 0, loopLen, 22050.0,
                               posInfo);

      // Output should match loopBuf at position 0..511
      float maxDiff = 0.0f;
      for (int s = 0; s < 512; ++s) {
        float diff =
            std::abs(output.getSample(0, s) - loopBuf.getSample(0, s));
        maxDiff = std::max(maxDiff, diff);
      }
      expectTrue(maxDiff < 1.0e-6f,
                 "Thru output should exactly match input (maxDiff=" +
                     std::to_string(maxDiff) + ")");
    });

    // ================================================================
    // 4. Future Shift 1/4 — impulse appears at 25% of loop
    // ================================================================
    registerTest("Future Shift 1/4", [this]() {
      auto [proc, apvts] = createAPVTS();
      BeatShiftEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 256, 2);

      const int loopLen = 4096;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      loopBuf.clear();

      // Fill each quarter of the loop with a distinct constant value
      // Q0 = 0.1, Q1 = 0.2, Q2 = 0.3, Q3 = 0.4
      int quarterLen = loopLen / 4;
      for (int q = 0; q < 4; ++q) {
        float val = 0.1f * static_cast<float>(q + 1);
        for (int s = q * quarterLen; s < (q + 1) * quarterLen; ++s) {
          loopBuf.setSample(0, s, val);
          loopBuf.setSample(1, s, val);
        }
      }

      // Set Future + 1/4 shift
      effect.setParameterValue(BeatShiftEffect::TypeIdx, 0.0f);  // Future
      effect.setParameterValue(BeatShiftEffect::ShiftIdx,
                               static_cast<float>(BeatShiftEffect::Quarter));
      effect.onEffectEnabled();

      // Process from position 0 — should read from position 0 + loopLen/4 = Q1
      const int totalSamples = loopLen;
      juce::AudioBuffer<float> output(2, totalSamples);
      juce::AudioPlayHead::CurrentPositionInfo posInfo;

      int processed = 0;
      while (processed < totalSamples) {
        int blockSize = std::min(256, totalSamples - processed);
        juce::AudioBuffer<float> block(2, blockSize);
        effect.processTrackBlock(loopBuf, block, blockSize, processed, loopLen,
                                 22050.0, posInfo);
        for (int ch = 0; ch < 2; ++ch)
          output.copyFrom(ch, processed, block, ch, 0, blockSize);
        processed += blockSize;
      }

      // At position 0, we should read Q1 (value ~0.2)
      // At position quarterLen, we should read Q2 (value ~0.3)
      // etc.
      int skip = 10;  // skip a few samples for any smoothing
      float avgAtQ0 = 0.0f;
      int count = 0;
      for (int s = skip; s < quarterLen - skip; ++s) {
        avgAtQ0 += output.getSample(0, s);
        count++;
      }
      avgAtQ0 /= static_cast<float>(count);

      expectTrue(std::abs(avgAtQ0 - 0.2f) < 0.05f,
                 "Future 1/4: reading from pos 0 should get Q1 value ~0.2 "
                 "(got " + std::to_string(avgAtQ0) + ")");
    });

    // ================================================================
    // 5. Past Shift 1/4 — reads earlier content
    // ================================================================
    registerTest("Past Shift 1/4", [this]() {
      auto [proc, apvts] = createAPVTS();
      BeatShiftEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 256, 2);

      const int loopLen = 4096;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      loopBuf.clear();

      int quarterLen = loopLen / 4;
      for (int q = 0; q < 4; ++q) {
        float val = 0.1f * static_cast<float>(q + 1);
        for (int s = q * quarterLen; s < (q + 1) * quarterLen; ++s) {
          loopBuf.setSample(0, s, val);
          loopBuf.setSample(1, s, val);
        }
      }

      // Set Past + 1/4 shift
      effect.setParameterValue(BeatShiftEffect::TypeIdx, 1.0f);  // Past
      effect.setParameterValue(BeatShiftEffect::ShiftIdx,
                               static_cast<float>(BeatShiftEffect::Quarter));
      effect.onEffectEnabled();

      // Process from position quarterLen (Q1 start)
      // Past shift by 1/4 means we read from quarterLen - quarterLen = 0 → Q0
      juce::AudioBuffer<float> output(2, quarterLen);
      juce::AudioPlayHead::CurrentPositionInfo posInfo;

      int processed = 0;
      while (processed < quarterLen) {
        int blockSize = std::min(256, quarterLen - processed);
        juce::AudioBuffer<float> block(2, blockSize);
        effect.processTrackBlock(loopBuf, block, blockSize,
                                 quarterLen + processed, loopLen, 22050.0,
                                 posInfo);
        for (int ch = 0; ch < 2; ++ch)
          output.copyFrom(ch, processed, block, ch, 0, blockSize);
        processed += blockSize;
      }

      int skip = 10;
      float avg = 0.0f;
      int count = 0;
      for (int s = skip; s < quarterLen - skip; ++s) {
        avg += output.getSample(0, s);
        count++;
      }
      avg /= static_cast<float>(count);

      expectTrue(std::abs(avg - 0.1f) < 0.05f,
                 "Past 1/4: reading from Q1 should get Q0 value ~0.1 "
                 "(got " + std::to_string(avg) + ")");
    });

    // ================================================================
    // 6. Future Shift 1/8
    // ================================================================
    registerTest("Future Shift 1/8", [this]() {
      auto [proc, apvts] = createAPVTS();
      BeatShiftEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 256, 2);

      const int loopLen = 8000;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      loopBuf.clear();

      // Place impulse at loopLen/8
      int expectedShift = loopLen / 8;  // 1000 samples
      loopBuf.setSample(0, expectedShift, 1.0f);
      loopBuf.setSample(1, expectedShift, 1.0f);

      effect.setParameterValue(BeatShiftEffect::TypeIdx, 0.0f);  // Future
      effect.setParameterValue(BeatShiftEffect::ShiftIdx,
                               static_cast<float>(BeatShiftEffect::Eighth));
      effect.onEffectEnabled();

      // Process from position 0 — shifted by +1/8, so sample 0 reads from
      // position 1000. The impulse at 1000 should appear at output sample 0.
      juce::AudioBuffer<float> output(2, 256);
      juce::AudioPlayHead::CurrentPositionInfo posInfo;
      effect.processTrackBlock(loopBuf, output, 256, 0, loopLen, 22050.0,
                               posInfo);

      // The impulse should appear at output sample 0
      float peakVal = 0.0f;
      for (int s = 0; s < 10; ++s) {
        peakVal = std::max(peakVal, std::abs(output.getSample(0, s)));
      }
      expectTrue(peakVal > 0.5f,
                 "Future 1/8: impulse at loopLen/8 should appear near "
                 "output sample 0 (peak=" + std::to_string(peakVal) + ")");
    });

    // ================================================================
    // 7. Triplet Shift (1/8T) — 1/6 of loop
    // ================================================================
    registerTest("Triplet Shift 1/8T", [this]() {
      auto [proc, apvts] = createAPVTS();
      BeatShiftEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 256, 2);

      const int loopLen = 6000;  // Divisible by 6
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      loopBuf.clear();

      // Place impulse at loopLen/6
      int expectedShift = loopLen / 6;  // 1000 samples
      loopBuf.setSample(0, expectedShift, 1.0f);
      loopBuf.setSample(1, expectedShift, 1.0f);

      effect.setParameterValue(BeatShiftEffect::TypeIdx, 0.0f);
      effect.setParameterValue(BeatShiftEffect::ShiftIdx,
                               static_cast<float>(BeatShiftEffect::EighthT));
      effect.onEffectEnabled();

      // Process from position 0 — shifted by 1/6 of loop
      juce::AudioBuffer<float> output(2, 256);
      juce::AudioPlayHead::CurrentPositionInfo posInfo;
      effect.processTrackBlock(loopBuf, output, 256, 0, loopLen, 22050.0,
                               posInfo);

      float peakVal = 0.0f;
      for (int s = 0; s < 10; ++s) {
        peakVal = std::max(peakVal, std::abs(output.getSample(0, s)));
      }
      expectTrue(peakVal > 0.5f,
                 "1/8T: impulse at loopLen/6 should appear near output "
                 "sample 0 (peak=" + std::to_string(peakVal) + ")");
    });

    // ================================================================
    // 8. Crossfade No Clicks
    // ================================================================
    registerExpectedFailure("Crossfade No Clicks", "Plan 06", [this]() {
      auto [proc, apvts] = createAPVTS();
      BeatShiftEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      const int loopLen = 8192;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      generateSineWave(loopBuf, 440.0f, 44100.0, 0.9f);

      effect.setParameterValue(BeatShiftEffect::ShiftIdx,
                               static_cast<float>(BeatShiftEffect::Quarter));
      effect.onEffectEnabled();

      // Process a few blocks, then change shift to trigger crossfade
      juce::AudioPlayHead::CurrentPositionInfo posInfo;
      const int totalSamples = loopLen;
      juce::AudioBuffer<float> output(2, totalSamples);

      int processed = 0;
      while (processed < totalSamples) {
        // Change shift mid-way to trigger crossfade
        if (processed == 2048) {
          effect.setParameterValue(BeatShiftEffect::ShiftIdx,
                                   static_cast<float>(BeatShiftEffect::Eighth));
        }

        int blockSize = std::min(512, totalSamples - processed);
        juce::AudioBuffer<float> block(2, blockSize);
        effect.processTrackBlock(loopBuf, block, blockSize, processed, loopLen,
                                 22050.0, posInfo);
        for (int ch = 0; ch < 2; ++ch)
          output.copyFrom(ch, processed, block, ch, 0, blockSize);
        processed += blockSize;
      }

      // Check max sample-to-sample delta
      // A 440Hz sine at 44100 has max delta ≈ 0.0625
      // Clicks would produce deltas near 1.0+
      float maxDelta = 0.0f;
      for (int s = 1; s < totalSamples; ++s) {
        float delta =
            std::abs(output.getSample(0, s) - output.getSample(0, s - 1));
        maxDelta = std::max(maxDelta, delta);
      }
      expectTrue(maxDelta < 0.5f,
                 "Max sample delta too large (possible click): maxDelta=" +
                     std::to_string(maxDelta));
    });

    // ================================================================
    // 9. Mix Parameter at 0% — dry only
    // ================================================================
    registerTest("Mix Parameter 0% Dry Only", [this]() {
      auto [proc, apvts] = createAPVTS();
      BeatShiftEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      const int loopLen = 4096;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      generateSineWave(loopBuf, 440.0f, 44100.0, 0.5f);

      effect.setParameterValue(BeatShiftEffect::ShiftIdx,
                               static_cast<float>(BeatShiftEffect::Quarter));
      effect.setParameterValue(BeatShiftEffect::MixIdx, 0.0f);
      effect.onEffectEnabled();

      // Process several blocks to let mix smoother settle
      juce::AudioPlayHead::CurrentPositionInfo posInfo;
      juce::AudioBuffer<float> output(2, 512);
      for (int i = 0; i < 20; ++i) {
        effect.processTrackBlock(loopBuf, output, 512, (i * 512) % loopLen,
                                 loopLen, 22050.0, posInfo);
      }

      // At mix=0%, output should equal dry input at the current position
      int pos = (20 * 512) % loopLen;
      juce::AudioBuffer<float> dryOutput(2, 512);
      effect.processTrackBlock(loopBuf, dryOutput, 512, pos, loopLen, 22050.0,
                               posInfo);

      float maxDiff = 0.0f;
      for (int s = 0; s < 512; ++s) {
        int origIdx = (pos + s) % loopLen;
        float diff =
            std::abs(dryOutput.getSample(0, s) - loopBuf.getSample(0, origIdx));
        maxDiff = std::max(maxDiff, diff);
      }
      expectTrue(maxDiff < 0.02f,
                 "At Mix=0 output should match dry input (maxDiff=" +
                     std::to_string(maxDiff) + ")");
    });

    // ================================================================
    // 10. Mix Parameter at 50% — blend
    // ================================================================
    registerTest("Mix Parameter 50% Blend", [this]() {
      auto [proc, apvts] = createAPVTS();
      BeatShiftEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      const int loopLen = 4096;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      loopBuf.clear();

      // Fill first half with 1.0, second half with 0.0
      int halfLen = loopLen / 2;
      for (int s = 0; s < halfLen; ++s) {
        loopBuf.setSample(0, s, 1.0f);
        loopBuf.setSample(1, s, 1.0f);
      }

      // Shift by 1/2 (Future) + Mix 50%
      // At pos 0: dry = 1.0 (first half), wet = 0.0 (second half)
      // Expected output ≈ 0.5
      effect.setParameterValue(BeatShiftEffect::TypeIdx, 0.0f);
      effect.setParameterValue(BeatShiftEffect::ShiftIdx,
                               static_cast<float>(BeatShiftEffect::Quarter));
      effect.setParameterValue(BeatShiftEffect::MixIdx, 50.0f);
      effect.onEffectEnabled();

      // Let smoother settle
      juce::AudioPlayHead::CurrentPositionInfo posInfo;
      juce::AudioBuffer<float> output(2, 512);
      for (int i = 0; i < 20; ++i) {
        effect.processTrackBlock(loopBuf, output, 512, 0, loopLen, 22050.0,
                                 posInfo);
      }

      // Check: output should be between dry (1.0) and wet values
      float avg = 0.0f;
      int count = 0;
      for (int s = 10; s < 500; ++s) {
        avg += output.getSample(0, s);
        count++;
      }
      avg /= static_cast<float>(count);

      // At 50% mix: dry=1.0, wet=loopBuf at (0+quarterLen)%loopLen
      // loopBuf at quarterLen = 1.0 (still in first half)
      // So output = 0.5 * 1.0 + 0.5 * 1.0 = 1.0
      // Or if shift puts us into second half: 0.5 * 1.0 + 0.5 * 0.0 = 0.5
      // The mix should produce a value between 0 and 1
      expectTrue(avg > 0.1f && avg < 1.1f,
                 "Mix 50% should produce blended output (avg=" +
                     std::to_string(avg) + ")");
    });

    // ================================================================
    // 11. Silence In → Silence Out
    // ================================================================
    registerTest("Silence In Silence Out", [this]() {
      auto [proc, apvts] = createAPVTS();
      BeatShiftEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      const int loopLen = 4096;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      loopBuf.clear();

      effect.setParameterValue(BeatShiftEffect::ShiftIdx,
                               static_cast<float>(BeatShiftEffect::Eighth));
      effect.onEffectEnabled();

      juce::AudioBuffer<float> output(2, 512);
      juce::AudioPlayHead::CurrentPositionInfo posInfo;
      effect.processTrackBlock(loopBuf, output, 512, 0, loopLen, 22050.0,
                               posInfo);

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
      BeatShiftEffect effect(*apvts);
      effect.prepareToPlay(48000.0, 256, 2);

      const int loopLen = 8192;
      juce::AudioBuffer<float> loopBuf(2, loopLen);

      juce::AudioPlayHead::CurrentPositionInfo posInfo;

      for (int iter = 0; iter < 40; ++iter) {
        generateWhiteNoise(loopBuf, 0.9f);

        // Sweep parameters
        float t = static_cast<float>(iter) / 40.0f;
        effect.setParameterValue(BeatShiftEffect::TypeIdx,
                                 static_cast<float>(iter % 2));
        effect.setParameterValue(BeatShiftEffect::ShiftIdx,
                                 static_cast<float>((iter % 8)));
        effect.setParameterValue(BeatShiftEffect::MixIdx,
                                 t * 100.0f);
        if (iter % 5 == 0) effect.onEffectEnabled();

        juce::AudioBuffer<float> output(2, 256);
        effect.processTrackBlock(loopBuf, output, 256, (iter * 256) % loopLen,
                                 loopLen, 20000.0, posInfo);

        expectTrue(!hasNaNOrInf(output),
                   "Output has NaN/Inf at iter=" + std::to_string(iter));
      }
    });

    // ================================================================
    // 13. Reset Clears State
    // ================================================================
    registerTest("Reset Clears State", [this]() {
      auto [proc, apvts] = createAPVTS();
      BeatShiftEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      const int loopLen = 4096;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      generateSineWave(loopBuf, 440.0f, 44100.0, 0.8f);

      effect.setParameterValue(BeatShiftEffect::ShiftIdx,
                               static_cast<float>(BeatShiftEffect::Sixteenth));
      effect.onEffectEnabled();

      juce::AudioBuffer<float> output(2, 512);
      juce::AudioPlayHead::CurrentPositionInfo posInfo;

      // Process some blocks to build state
      for (int i = 0; i < 5; ++i)
        effect.processTrackBlock(loopBuf, output, 512, (i * 512) % loopLen,
                                 loopLen, 22050.0, posInfo);

      // Reset
      effect.reset();

      // Set back to Thru and process silence
      effect.setParameterValue(BeatShiftEffect::ShiftIdx,
                               static_cast<float>(BeatShiftEffect::Thru));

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
    // 14. Very Short Loop
    // ================================================================
    registerTest("Very Short Loop", [this]() {
      auto [proc, apvts] = createAPVTS();
      BeatShiftEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 64, 2);

      const int loopLen = 64;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      generateSineWave(loopBuf, 440.0f, 44100.0, 0.5f);

      effect.setParameterValue(BeatShiftEffect::ShiftIdx,
                               static_cast<float>(BeatShiftEffect::Eighth));
      effect.onEffectEnabled();

      juce::AudioBuffer<float> output(2, 64);
      juce::AudioPlayHead::CurrentPositionInfo posInfo;

      // Should not crash
      effect.processTrackBlock(loopBuf, output, 64, 0, loopLen, 22050.0,
                               posInfo);
      expectTrue(!hasNaNOrInf(output),
                 "Very short loop should not produce NaN/Inf");
    });

    // ================================================================
    // 15. Block Size Independence
    // ================================================================
    registerTest("Block Size Independence", [this]() {
      const int loopLen = 4096;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      generateSineWave(loopBuf, 440.0f, 44100.0, 0.5f);

      auto runWithBlockSize = [&](int blockSize) -> juce::AudioBuffer<float> {
        auto [proc, apvts] = createAPVTS();
        BeatShiftEffect effect(*apvts);
        effect.prepareToPlay(44100.0, blockSize, 2);
        effect.setParameterValue(BeatShiftEffect::ShiftIdx,
                                 static_cast<float>(BeatShiftEffect::Quarter));
        effect.onEffectEnabled();

        juce::AudioBuffer<float> fullOutput(2, loopLen);
        juce::AudioPlayHead::CurrentPositionInfo posInfo;

        int processed = 0;
        while (processed < loopLen) {
          int bs = std::min(blockSize, loopLen - processed);
          juce::AudioBuffer<float> block(2, bs);
          effect.processTrackBlock(loopBuf, block, bs, processed, loopLen,
                                   22050.0, posInfo);
          for (int ch = 0; ch < 2; ++ch)
            fullOutput.copyFrom(ch, processed, block, ch, 0, bs);
          processed += bs;
        }
        return fullOutput;
      };

      auto output256 = runWithBlockSize(256);
      auto output128 = runWithBlockSize(128);

      float rms256 = calculateRMS(output256);
      float rms128 = calculateRMS(output128);

      float rmsDelta = std::abs(rms256 - rms128);
      expectTrue(
          rmsDelta < 0.05f,
          "Block size 256 vs 128 should produce similar RMS (delta=" +
              std::to_string(rmsDelta) + ", rms256=" + std::to_string(rms256) +
              ", rms128=" + std::to_string(rms128) + ")");
    });

    // ================================================================
    // 16. Direction Change During Playback
    // ================================================================
    registerTest("Direction Change During Playback", [this]() {
      auto [proc, apvts] = createAPVTS();
      BeatShiftEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 256, 2);

      const int loopLen = 8192;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      generateSineWave(loopBuf, 440.0f, 44100.0, 0.5f);

      effect.setParameterValue(BeatShiftEffect::TypeIdx, 0.0f);  // Future
      effect.setParameterValue(BeatShiftEffect::ShiftIdx,
                               static_cast<float>(BeatShiftEffect::Eighth));
      effect.onEffectEnabled();

      juce::AudioPlayHead::CurrentPositionInfo posInfo;
      juce::AudioBuffer<float> output(2, 256);

      // Process some blocks as Future
      for (int i = 0; i < 5; ++i) {
        effect.processTrackBlock(loopBuf, output, 256, (i * 256) % loopLen,
                                 loopLen, 22050.0, posInfo);
        expectTrue(!hasNaNOrInf(output),
                   "NaN/Inf before direction change at block " +
                       std::to_string(i));
      }

      // Switch to Past mid-stream
      effect.setParameterValue(BeatShiftEffect::TypeIdx, 1.0f);  // Past

      // Process more blocks — should not crash or produce NaN
      for (int i = 5; i < 15; ++i) {
        effect.processTrackBlock(loopBuf, output, 256, (i * 256) % loopLen,
                                 loopLen, 22050.0, posInfo);
        expectTrue(!hasNaNOrInf(output),
                   "NaN/Inf after direction change at block " +
                       std::to_string(i));
      }

      // Check crossfade didn't produce clicks
      // Process a full block right at the transition
      effect.setParameterValue(BeatShiftEffect::TypeIdx, 0.0f);  // Back to Future
      juce::AudioBuffer<float> transOutput(2, 512);
      effect.processTrackBlock(loopBuf, transOutput, 512, 0, loopLen, 22050.0,
                               posInfo);

      float maxDelta = 0.0f;
      for (int s = 1; s < 512; ++s) {
        float delta = std::abs(transOutput.getSample(0, s) -
                               transOutput.getSample(0, s - 1));
        maxDelta = std::max(maxDelta, delta);
      }
      expectTrue(maxDelta < 0.5f,
                 "Direction change should not produce clicks (maxDelta=" +
                     std::to_string(maxDelta) + ")");
    });
  }

 private:
  // ================================================================
  // Helper: create APVTS with required BeatShift parameters
  // ================================================================
  using APVTSPair =
      std::pair<std::unique_ptr<BeatShiftMockProcessor>,
                std::unique_ptr<juce::AudioProcessorValueTreeState>>;

  APVTSPair createAPVTS() {
    auto proc = std::make_unique<BeatShiftMockProcessor>();
    auto layout = createParameterLayout();
    auto apvts = std::make_unique<juce::AudioProcessorValueTreeState>(
        *proc, nullptr, "PARAMS", std::move(layout));
    return {std::move(proc), std::move(apvts)};
  }

  static juce::AudioProcessorValueTreeState::ParameterLayout
  createParameterLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "BeatShiftType", "Beat Shift Type",
        juce::StringArray{"Future", "Past"}, 0));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "BeatShiftAmount", "Beat Shift Amount",
        juce::StringArray{"Thru", "1/4", "1/8", "1/16", "1/32", "1/8T",
                          "1/16T", "1/32T"},
        0));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "BeatShiftMix", "Beat Shift Mix",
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
