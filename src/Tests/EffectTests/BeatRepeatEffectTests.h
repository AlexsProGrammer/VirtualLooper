#pragma once

#include <JuceHeader.h>
#include <cmath>
#include <random>

#include "../../Effects/Track/BeatRepeatEffect.h"
#include "../TestRunner.h"

using namespace VirtualLoopStationTrackEffects;

// Minimal mock AudioProcessor for creating APVTS
class BeatRepeatMockProcessor : public juce::AudioProcessor {
 public:
  BeatRepeatMockProcessor()
      : AudioProcessor(
            BusesProperties()
                .withInput("Input", juce::AudioChannelSet::stereo(), true)
                .withOutput("Output", juce::AudioChannelSet::stereo(), true)) {}
  void prepareToPlay(double, int) override {}
  void releaseResources() override {}
  void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
  using AudioProcessor::processBlock;
  const juce::String getName() const override { return "BeatRepeatMock"; }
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

class BeatRepeatEffectTests : public TestSuite {
 public:
  BeatRepeatEffectTests() : TestSuite("BeatRepeatEffect") {
    // ================================================================
    // 1. Parameter Initialization
    // ================================================================
    registerTest("Parameter Initialization", [this]() {
      auto [proc, apvts] = createAPVTS();
      BeatRepeatEffect effect(*apvts);

      expectTrue(std::abs(effect.getParameterValue(BeatRepeatEffect::TypeIdx)) < 0.01f,
                 "Type default should be Forward (0)");
      expectTrue(std::abs(effect.getParameterValue(BeatRepeatEffect::LengthIdx)) < 0.01f,
                 "Length default should be Thru (0)");
      expectTrue(
          std::abs(effect.getParameterValue(BeatRepeatEffect::GateIdx) -
                   100.0f) < 0.01f,
          "Gate default should be 100");
      expectTrue(
          std::abs(effect.getParameterValue(BeatRepeatEffect::MixIdx) -
                   100.0f) < 0.01f,
          "Mix default should be 100");
    });

    // ================================================================
    // 2. Parameter Set/Get Round-trip
    // ================================================================
    registerTest("Parameter Set/Get Round-trip", [this]() {
      auto [proc, apvts] = createAPVTS();
      BeatRepeatEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      effect.setParameterValue(BeatRepeatEffect::TypeIdx, 1.0f);  // Reverse
      expectTrue(std::abs(effect.getParameterValue(BeatRepeatEffect::TypeIdx) - 1.0f) < 0.01f,
                 "Type should be Reverse (1)");

      effect.setParameterValue(BeatRepeatEffect::LengthIdx, 3.0f);  // Eighth
      expectTrue(std::abs(effect.getParameterValue(BeatRepeatEffect::LengthIdx) - 3.0f) < 0.01f,
                 "Length should be Eighth (3)");

      effect.setParameterValue(BeatRepeatEffect::TypeIdx, 2.0f);  // Mix
      expectTrue(std::abs(effect.getParameterValue(BeatRepeatEffect::TypeIdx) - 2.0f) < 0.01f,
                 "Type should be Mix (2)");

      effect.setParameterValue(BeatRepeatEffect::TypeIdx, 3.0f);  // Saw
      expectTrue(std::abs(effect.getParameterValue(BeatRepeatEffect::TypeIdx) - 3.0f) < 0.01f,
                 "Type should be Saw (3)");
    });

    // ================================================================
    // 3. Thru Mode Passthrough
    // ================================================================
    registerTest("Thru Mode Passthrough", [this]() {
      auto [proc, apvts] = createAPVTS();
      BeatRepeatEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      const int loopLen = 44100;  // 1 second
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      generateSineWave(loopBuf, 440.0f, 44100.0, 0.5f);

      effect.updateTempo(120.0, 44100.0, loopLen);
      // Length stays Thru (default)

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
    // 4. Forward Repeat Periodicity (Impulse Test)
    // ================================================================
    registerExpectedFailure("Forward Repeat Periodicity", "Plan 06", [this]() {
      auto [proc, apvts] = createAPVTS();
      BeatRepeatEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 256, 2);

      const int loopLen = 4096;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      loopBuf.clear();
      // Place impulse at sample 0
      loopBuf.setSample(0, 0, 1.0f);
      loopBuf.setSample(1, 0, 1.0f);

      effect.updateTempo(120.0, 44100.0, loopLen);

      // Set to Quarter length (1/4 of loop = 1024 samples)
      effect.setParameterValue(BeatRepeatEffect::LengthIdx,
                               static_cast<float>(BeatRepeatLength::Quarter));
      effect.onEffectEnabled();

      // Process enough samples to see repetitions
      const int totalSamples = 4096;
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

      // The impulse at position 0 should repeat at period = 1024
      // Check that the impulse appears near samples 0, 1024, 2048, 3072
      // (with crossfade, it may be slightly attenuated near boundaries)
      int repeatLen = loopLen / 4;
      int foundRepeats = 0;
      for (int seg = 0; seg < 4; ++seg) {
        int center = seg * repeatLen;
        // Check for a peak near the boundary
        float peakVal = 0.0f;
        for (int offset = 0; offset < std::min(10, repeatLen); ++offset) {
          int idx = center + offset;
          if (idx < totalSamples)
            peakVal = std::max(peakVal, std::abs(output.getSample(0, idx)));
        }
        if (peakVal > 0.1f) foundRepeats++;
      }
      expectTrue(foundRepeats >= 3,
                 "Impulse should repeat at least 3 times in 4 segments "
                 "(found=" +
                     std::to_string(foundRepeats) + ")");
    });

    // ================================================================
    // 5. Reverse Mode — ascending ramp becomes descending
    // ================================================================
    registerTest("Reverse Mode Ramp", [this]() {
      auto [proc, apvts] = createAPVTS();
      BeatRepeatEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      const int loopLen = 2048;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      // Ascending ramp 0..1
      for (int s = 0; s < loopLen; ++s) {
        float val = static_cast<float>(s) / static_cast<float>(loopLen - 1);
        loopBuf.setSample(0, s, val);
        loopBuf.setSample(1, s, val);
      }

      effect.updateTempo(120.0, 44100.0, loopLen);
      effect.setParameterValue(BeatRepeatEffect::TypeIdx,
                               static_cast<float>(BeatRepeatType::Reverse));
      effect.setParameterValue(BeatRepeatEffect::LengthIdx,
                               static_cast<float>(BeatRepeatLength::Half));
      effect.onEffectEnabled();

      juce::AudioBuffer<float> output(2, loopLen);
      juce::AudioPlayHead::CurrentPositionInfo posInfo;

      int processed = 0;
      while (processed < loopLen) {
        int blockSize = std::min(512, loopLen - processed);
        juce::AudioBuffer<float> block(2, blockSize);
        effect.processTrackBlock(loopBuf, block, blockSize, processed, loopLen,
                                 22050.0, posInfo);
        for (int ch = 0; ch < 2; ++ch)
          output.copyFrom(ch, processed, block, ch, 0, blockSize);
        processed += blockSize;
      }

      // In reverse mode, the ramp in the first half (0..1023) should go
      // descending. Skip crossfade region at edges.
      int halfLen = loopLen / 2;
      int skipEdge = std::max(10, static_cast<int>(44100.0 * 0.005));
      int descendingCount = 0;
      int totalChecks = 0;
      for (int s = skipEdge; s < halfLen - skipEdge - 1; ++s) {
        float a = output.getSample(0, s);
        float b = output.getSample(0, s + 1);
        if (b <= a + 1.0e-5f) descendingCount++;
        totalChecks++;
      }
      float descendFrac =
          totalChecks > 0
              ? static_cast<float>(descendingCount) /
                    static_cast<float>(totalChecks)
              : 0.0f;
      expectTrue(descendFrac > 0.85f,
                 "Reverse mode should produce mostly descending ramp "
                 "(descendFrac=" +
                     std::to_string(descendFrac) + ")");
    });

    // ================================================================
    // 6. Mix/PingPong Mode — direction alternates per cycle
    // ================================================================
    registerTest("Mix PingPong Mode", [this]() {
      auto [proc, apvts] = createAPVTS();
      BeatRepeatEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      const int loopLen = 4096;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      // Ascending ramp 0..1
      for (int s = 0; s < loopLen; ++s) {
        float val = static_cast<float>(s) / static_cast<float>(loopLen - 1);
        loopBuf.setSample(0, s, val);
        loopBuf.setSample(1, s, val);
      }

      effect.updateTempo(120.0, 44100.0, loopLen);
      effect.setParameterValue(BeatRepeatEffect::TypeIdx,
                               static_cast<float>(BeatRepeatType::Mix));
      effect.setParameterValue(BeatRepeatEffect::LengthIdx,
                               static_cast<float>(BeatRepeatLength::Quarter));
      effect.onEffectEnabled();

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

      // With 1/4 length we have 4 segments.
      // Cycle 0 = forward (ascending), cycle 1 = reverse (descending), etc.
      int segLen = loopLen / 4;
      int skipEdge = std::max(10, static_cast<int>(44100.0 * 0.005));

      // Check segment 0 is ascending (forward)
      int ascCount = 0, totalSeg0 = 0;
      for (int s = skipEdge; s < segLen - skipEdge - 1; ++s) {
        float a = output.getSample(0, s);
        float b = output.getSample(0, s + 1);
        if (b >= a - 1e-5f) ascCount++;
        totalSeg0++;
      }
      float ascFrac = totalSeg0 > 0
                          ? static_cast<float>(ascCount) /
                                static_cast<float>(totalSeg0)
                          : 0.0f;

      // Check segment 1 is descending (reverse)
      int descCount = 0, totalSeg1 = 0;
      for (int s = segLen + skipEdge; s < 2 * segLen - skipEdge - 1; ++s) {
        float a = output.getSample(0, s);
        float b = output.getSample(0, s + 1);
        if (b <= a + 1e-5f) descCount++;
        totalSeg1++;
      }
      float descFrac = totalSeg1 > 0
                           ? static_cast<float>(descCount) /
                                 static_cast<float>(totalSeg1)
                           : 0.0f;

      expectTrue(ascFrac > 0.8f,
                 "Mix mode cycle 0 should be ascending (frac=" +
                     std::to_string(ascFrac) + ")");
      expectTrue(descFrac > 0.8f,
                 "Mix mode cycle 1 should be descending (frac=" +
                     std::to_string(descFrac) + ")");
    });

    // ================================================================
    // 7. Saw Mode — triangular phasor
    // ================================================================
    registerTest("Saw Mode Triangular", [this]() {
      auto [proc, apvts] = createAPVTS();
      BeatRepeatEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      const int loopLen = 4096;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      for (int s = 0; s < loopLen; ++s) {
        float val = static_cast<float>(s) / static_cast<float>(loopLen - 1);
        loopBuf.setSample(0, s, val);
        loopBuf.setSample(1, s, val);
      }

      effect.updateTempo(120.0, 44100.0, loopLen);
      effect.setParameterValue(BeatRepeatEffect::TypeIdx,
                               static_cast<float>(BeatRepeatType::Saw));
      effect.setParameterValue(BeatRepeatEffect::LengthIdx,
                               static_cast<float>(BeatRepeatLength::Half));
      effect.onEffectEnabled();

      int halfLen = loopLen / 2;
      juce::AudioBuffer<float> output(2, halfLen);
      juce::AudioPlayHead::CurrentPositionInfo posInfo;

      int processed = 0;
      while (processed < halfLen) {
        int blockSize = std::min(256, halfLen - processed);
        juce::AudioBuffer<float> block(2, blockSize);
        effect.processTrackBlock(loopBuf, block, blockSize, processed, loopLen,
                                 22050.0, posInfo);
        for (int ch = 0; ch < 2; ++ch)
          output.copyFrom(ch, processed, block, ch, 0, blockSize);
        processed += blockSize;
      }

      // Triangular: first half ascending, second half descending
      int quarter = halfLen / 2;
      int skipEdge = std::max(10, static_cast<int>(44100.0 * 0.005));

      int ascCount = 0, ascTotal = 0;
      for (int s = skipEdge; s < quarter - skipEdge - 1; ++s) {
        if (output.getSample(0, s + 1) >= output.getSample(0, s) - 1e-5f)
          ascCount++;
        ascTotal++;
      }
      int descCount = 0, descTotal = 0;
      for (int s = quarter + skipEdge; s < halfLen - skipEdge - 1; ++s) {
        if (output.getSample(0, s + 1) <= output.getSample(0, s) + 1e-5f)
          descCount++;
        descTotal++;
      }

      float ascFrac = ascTotal > 0
                          ? static_cast<float>(ascCount) /
                                static_cast<float>(ascTotal)
                          : 0.0f;
      float descFrac = descTotal > 0
                           ? static_cast<float>(descCount) /
                                 static_cast<float>(descTotal)
                           : 0.0f;

      expectTrue(ascFrac > 0.8f,
                 "Saw first half should be ascending (frac=" +
                     std::to_string(ascFrac) + ")");
      expectTrue(descFrac > 0.8f,
                 "Saw second half should be descending (frac=" +
                     std::to_string(descFrac) + ")");
    });

    // ================================================================
    // 8. Crossfade / No Clicks
    // ================================================================
    registerTest("Crossfade No Clicks", [this]() {
      auto [proc, apvts] = createAPVTS();
      BeatRepeatEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      const int loopLen = 8192;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      // Use a sine wave that doesn't align with the repeat boundary
      generateSineWave(loopBuf, 440.0f, 44100.0, 0.9f);

      effect.updateTempo(120.0, 44100.0, loopLen);
      effect.setParameterValue(BeatRepeatEffect::LengthIdx,
                               static_cast<float>(BeatRepeatLength::Eighth));
      effect.onEffectEnabled();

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

      // Check max sample-to-sample delta
      // A 440Hz sine at 44100 has max delta ≈ sin(2π·440/44100) ≈ 0.0625
      // Clicks would produce deltas near 1.0+
      float maxDelta = 0.0f;
      for (int s = 1; s < totalSamples; ++s) {
        float delta =
            std::abs(output.getSample(0, s) - output.getSample(0, s - 1));
        maxDelta = std::max(maxDelta, delta);
      }
      // Allow reasonable delta for sine + crossfade, but no hard clicks
      expectTrue(maxDelta < 0.5f,
                 "Max sample delta too large (possible click): maxDelta=" +
                     std::to_string(maxDelta));
    });

    // ================================================================
    // 9. Gate Parameter — at 50%, second half of each repeat is silent
    // ================================================================
    registerTest("Gate Parameter", [this]() {
      auto [proc, apvts] = createAPVTS();
      BeatRepeatEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 256, 2);

      const int loopLen = 4096;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      // Fill with constant amplitude
      for (int s = 0; s < loopLen; ++s) {
        loopBuf.setSample(0, s, 0.5f);
        loopBuf.setSample(1, s, 0.5f);
      }

      effect.updateTempo(120.0, 44100.0, loopLen);
      effect.setParameterValue(BeatRepeatEffect::LengthIdx,
                               static_cast<float>(BeatRepeatLength::Half));
      effect.setParameterValue(BeatRepeatEffect::GateIdx, 50.0f);
      effect.onEffectEnabled();

      // Process enough for smoother to settle
      int totalSamples = loopLen * 2;
      juce::AudioBuffer<float> output(2, totalSamples);
      juce::AudioPlayHead::CurrentPositionInfo posInfo;

      int processed = 0;
      while (processed < totalSamples) {
        int blockSize = std::min(256, totalSamples - processed);
        juce::AudioBuffer<float> block(2, blockSize);
        effect.processTrackBlock(loopBuf, block, blockSize,
                                 processed % loopLen, loopLen, 22050.0,
                                 posInfo);
        for (int ch = 0; ch < 2; ++ch)
          output.copyFrom(ch, processed, block, ch, 0, blockSize);
        processed += blockSize;
      }

      // Check the last full repeat segment (should be settled)
      int halfLen = loopLen / 2;
      int lastSegStart = totalSamples - halfLen;
      int firstHalfEnd = lastSegStart + halfLen / 2;
      int secondHalfStart = firstHalfEnd;

      // First ~50% should be audible (non-zero)
      float firstHalfRms = 0.0f;
      int skip = 50;  // skip initial crossfade
      for (int s = lastSegStart + skip; s < firstHalfEnd - skip; ++s) {
        float val = output.getSample(0, s);
        firstHalfRms += val * val;
      }
      firstHalfRms = std::sqrt(firstHalfRms / std::max(1, firstHalfEnd - lastSegStart - 2 * skip));

      // Second ~50% should be near-silent
      float secondHalfRms = 0.0f;
      for (int s = secondHalfStart + skip; s < lastSegStart + halfLen - skip;
           ++s) {
        float val = output.getSample(0, s);
        secondHalfRms += val * val;
      }
      secondHalfRms = std::sqrt(secondHalfRms / std::max(1, halfLen / 2 - 2 * skip));

      expectTrue(firstHalfRms > 0.1f,
                 "First half with gate=50% should be audible (rms=" +
                     std::to_string(firstHalfRms) + ")");
      expectTrue(secondHalfRms < firstHalfRms * 0.3f,
                 "Second half with gate=50% should be much quieter (rms=" +
                     std::to_string(secondHalfRms) + " vs first=" +
                     std::to_string(firstHalfRms) + ")");
    });

    // ================================================================
    // 10. Mix Parameter — dry/wet blend
    // ================================================================
    registerTest("Mix Parameter Blend", [this]() {
      auto [proc, apvts] = createAPVTS();
      BeatRepeatEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      const int loopLen = 4096;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      generateSineWave(loopBuf, 440.0f, 44100.0, 0.5f);

      effect.updateTempo(120.0, 44100.0, loopLen);
      effect.setParameterValue(BeatRepeatEffect::LengthIdx,
                               static_cast<float>(BeatRepeatLength::Quarter));
      effect.setParameterValue(BeatRepeatEffect::MixIdx, 0.0f);
      effect.onEffectEnabled();

      // Process several blocks to let mix smoother settle
      juce::AudioPlayHead::CurrentPositionInfo posInfo;
      juce::AudioBuffer<float> output(2, 512);
      for (int i = 0; i < 20; ++i) {
        effect.processTrackBlock(loopBuf, output, 512, (i * 512) % loopLen,
                                 loopLen, 22050.0, posInfo);
      }

      // At mix=0%, output should equal dry input
      juce::AudioBuffer<float> dryOutput(2, 512);
      int pos = (20 * 512) % loopLen;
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
    // 11. Silence In → Silence Out
    // ================================================================
    registerTest("Silence In Silence Out", [this]() {
      auto [proc, apvts] = createAPVTS();
      BeatRepeatEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      const int loopLen = 4096;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      loopBuf.clear();

      effect.updateTempo(120.0, 44100.0, loopLen);
      effect.setParameterValue(BeatRepeatEffect::LengthIdx,
                               static_cast<float>(BeatRepeatLength::Eighth));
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
      BeatRepeatEffect effect(*apvts);
      effect.prepareToPlay(48000.0, 256, 2);

      const int loopLen = 8192;
      juce::AudioBuffer<float> loopBuf(2, loopLen);

      juce::AudioPlayHead::CurrentPositionInfo posInfo;

      for (int iter = 0; iter < 40; ++iter) {
        // Generate random noise
        generateWhiteNoise(loopBuf, 0.9f);

        // Sweep parameters
        float t = static_cast<float>(iter) / 40.0f;
        effect.setParameterValue(BeatRepeatEffect::TypeIdx,
                                 static_cast<float>(iter % 4));
        effect.setParameterValue(BeatRepeatEffect::LengthIdx,
                                 static_cast<float>((iter % 5) + 1));
        effect.setParameterValue(BeatRepeatEffect::GateIdx,
                                 10.0f + t * 90.0f);
        effect.setParameterValue(BeatRepeatEffect::MixIdx, t * 100.0f);
        effect.updateTempo(60.0 + t * 180.0, 48000.0, loopLen);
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
      BeatRepeatEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      const int loopLen = 4096;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      generateSineWave(loopBuf, 440.0f, 44100.0, 0.8f);

      effect.updateTempo(120.0, 44100.0, loopLen);
      effect.setParameterValue(BeatRepeatEffect::LengthIdx,
                               static_cast<float>(BeatRepeatLength::Sixteenth));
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
      effect.setParameterValue(BeatRepeatEffect::LengthIdx,
                               static_cast<float>(BeatRepeatLength::Thru));

      juce::AudioBuffer<float> silentLoop(2, loopLen);
      silentLoop.clear();
      juce::AudioBuffer<float> silentOutput(2, 512);
      effect.processTrackBlock(silentLoop, silentOutput, 512, 0, loopLen,
                               22050.0, posInfo);

      float rms = calculateRMS(silentOutput);
      expectTrue(rms < 1.0e-5f,
                 "After reset, processing silence should produce silence "
                 "(rms=" +
                     std::to_string(rms) + ")");
    });

    // ================================================================
    // 14. Tempo Change During Active Repeat
    // ================================================================
    registerTest("Tempo Change During Repeat", [this]() {
      auto [proc, apvts] = createAPVTS();
      BeatRepeatEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 256, 2);

      const int loopLen = 8192;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      generateSineWave(loopBuf, 440.0f, 44100.0, 0.5f);

      effect.updateTempo(120.0, 44100.0, loopLen);
      effect.setParameterValue(BeatRepeatEffect::LengthIdx,
                               static_cast<float>(BeatRepeatLength::Quarter));
      effect.onEffectEnabled();

      juce::AudioBuffer<float> output(2, 256);
      juce::AudioPlayHead::CurrentPositionInfo posInfo;

      // Process a few blocks, then change tempo
      for (int i = 0; i < 5; ++i)
        effect.processTrackBlock(loopBuf, output, 256, (i * 256) % loopLen,
                                 loopLen, 22050.0, posInfo);

      // Drastic tempo change
      effect.updateTempo(180.0, 44100.0, loopLen);

      // Process more blocks — should not crash or produce NaN
      for (int i = 5; i < 15; ++i) {
        effect.processTrackBlock(loopBuf, output, 256, (i * 256) % loopLen,
                                 loopLen, 22050.0, posInfo);
        expectTrue(!hasNaNOrInf(output),
                   "NaN/Inf after tempo change at block " + std::to_string(i));
      }
    });

    // ================================================================
    // 15. Edge Case: Very Short Loop
    // ================================================================
    registerTest("Very Short Loop", [this]() {
      auto [proc, apvts] = createAPVTS();
      BeatRepeatEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 64, 2);

      const int loopLen = 64;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      generateSineWave(loopBuf, 440.0f, 44100.0, 0.5f);

      effect.updateTempo(120.0, 44100.0, loopLen);
      effect.setParameterValue(BeatRepeatEffect::LengthIdx,
                               static_cast<float>(BeatRepeatLength::Sixteenth));
      effect.onEffectEnabled();

      juce::AudioBuffer<float> output(2, 64);
      juce::AudioPlayHead::CurrentPositionInfo posInfo;

      // Should not crash
      effect.processTrackBlock(loopBuf, output, 64, 0, loopLen, 22050.0,
                               posInfo);
      expectTrue(!hasNaNOrInf(output), "Very short loop should not produce NaN/Inf");
    });

    // ================================================================
    // 16. Edge Case: Division Larger Than Loop Segment
    // ================================================================
    registerTest("Division on Short Loop", [this]() {
      auto [proc, apvts] = createAPVTS();
      BeatRepeatEffect effect(*apvts);
      effect.prepareToPlay(44100.0, 128, 2);

      const int loopLen = 128;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      for (int s = 0; s < loopLen; ++s) {
        loopBuf.setSample(0, s, 0.3f);
        loopBuf.setSample(1, s, 0.3f);
      }

      effect.updateTempo(120.0, 44100.0, loopLen);
      // 1/2 of 128 = 64 samples. Should work fine.
      effect.setParameterValue(BeatRepeatEffect::LengthIdx,
                               static_cast<float>(BeatRepeatLength::Half));
      effect.onEffectEnabled();

      juce::AudioBuffer<float> output(2, 128);
      juce::AudioPlayHead::CurrentPositionInfo posInfo;

      effect.processTrackBlock(loopBuf, output, 128, 0, loopLen, 22050.0,
                               posInfo);
      expectTrue(!hasNaNOrInf(output),
                 "Short loop with 1/2 division should not produce NaN/Inf");

      float rms = calculateRMS(output);
      expectTrue(rms > 0.01f,
                 "Output should not be silent for non-silent input (rms=" +
                     std::to_string(rms) + ")");
    });

    // ================================================================
    // 17. Block Size Independence
    // ================================================================
    registerTest("Block Size Independence", [this]() {
      const int loopLen = 4096;
      juce::AudioBuffer<float> loopBuf(2, loopLen);
      generateSineWave(loopBuf, 440.0f, 44100.0, 0.5f);

      auto runWithBlockSize = [&](int blockSize) -> juce::AudioBuffer<float> {
        auto [proc, apvts] = createAPVTS();
        BeatRepeatEffect effect(*apvts);
        effect.prepareToPlay(44100.0, blockSize, 2);
        effect.updateTempo(120.0, 44100.0, loopLen);
        effect.setParameterValue(BeatRepeatEffect::LengthIdx,
                                 static_cast<float>(BeatRepeatLength::Quarter));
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

      // Compare RMS (should be similar)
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
    // 18. Length Change Subdivides Current Segment
    // ================================================================
    registerTest("Length Change Subdivides Current Segment", [this]() {
      // Scenario: loop has 4 distinct beats (constant values 1,2,3,4).
      // Set to 1/2 → repeats beats "1 2" over and over.
      // Advance phasor into beat "2" region, then change to 1/4.
      // Expected: it should now repeat beat "2", not jump to beat "4".
      auto [proc, apvts] = createAPVTS();
      BeatRepeatEffect effect(*apvts);

      const int beatLen = 1024;
      const int loopLen = beatLen * 4;  // 4 beats
      effect.prepareToPlay(44100.0, 256, 2);

      juce::AudioBuffer<float> loopBuf(2, loopLen);
      // Fill each beat with a distinct constant value: 0.1, 0.2, 0.3, 0.4
      for (int beat = 0; beat < 4; ++beat) {
        float val = 0.1f * static_cast<float>(beat + 1);
        for (int s = beat * beatLen; s < (beat + 1) * beatLen; ++s) {
          loopBuf.setSample(0, s, val);
          loopBuf.setSample(1, s, val);
        }
      }

      effect.updateTempo(120.0, 44100.0, loopLen);

      // Set to 1/2 (repeats 2 beats = 2048 samples)
      effect.setParameterValue(BeatRepeatEffect::LengthIdx,
                               static_cast<float>(BeatRepeatLength::Half));
      effect.onEffectEnabled();

      juce::AudioPlayHead::CurrentPositionInfo posInfo;
      juce::AudioBuffer<float> block(2, 256);

      // Process blocks until phasor is in beat "2" region of the 1/2 segment.
      // The 1/2 segment covers beats 1-2 (samples 0..2047).
      // Beat 2 is the second half: phasor 0.5..1.0.
      // We need to process ~1.5 * halfLen worth of samples to get to beat 2
      // in the 2nd repetition, but since phasor wraps, we just need to
      // advance until phasor is in the 0.5-0.8 range.

      // Process 6 blocks of 256 = 1536 samples → phasor ≈ 1536/2048 = 0.75
      // That puts us at 75% through the 1/2 segment, which is in beat "2".
      for (int i = 0; i < 6; ++i) {
        effect.processTrackBlock(loopBuf, block, 256, (i * 256) % loopLen,
                                 loopLen, 22050.0, posInfo);
      }

      // Now change to 1/4. Should subdivide within the current 1/2 segment.
      // Current phasor ≈ 0.75 → read pos ≈ 0 + 0.75 * 2048 = 1536 (beat 2).
      // New 1/4 segment = 1024 samples. Snap: 1536 / 1024 = segment 1
      // → loopStart = 1024 (beat 2). Should now repeat beat "2" (value ≈ 0.2).
      effect.setParameterValue(BeatRepeatEffect::LengthIdx,
                               static_cast<float>(BeatRepeatLength::Quarter));

      // Process several more blocks and collect output
      // Use original playhead positions that continue advancing (simulating
      // the real scenario where the loop keeps playing underneath)
      int startSample = 6 * 256;  // = 1536
      juce::AudioBuffer<float> testOutput(2, 2048);
      int processed = 0;
      while (processed < 2048) {
        int bs = std::min(256, 2048 - processed);
        juce::AudioBuffer<float> b(2, bs);
        int playPos = (startSample + processed) % loopLen;
        effect.processTrackBlock(loopBuf, b, bs, playPos, loopLen, 22050.0,
                                 posInfo);
        for (int ch = 0; ch < 2; ++ch)
          testOutput.copyFrom(ch, processed, b, ch, 0, bs);
        processed += bs;
      }

      // The output should be repeating beat "2" (value ≈ 0.2).
      // Skip some samples for crossfade/smoothing settling.
      int skip = 100;
      float avgVal = 0.0f;
      int count = 0;
      for (int s = skip; s < 2048 - skip; ++s) {
        avgVal += testOutput.getSample(0, s);
        count++;
      }
      avgVal /= static_cast<float>(count);

      // Should be near 0.2 (beat 2), NOT 0.4 (beat 4)
      expectTrue(
          std::abs(avgVal - 0.2f) < 0.08f,
          "After 1/2→1/4 change in beat 2 region, should repeat beat 2 "
          "(avg=" +
              std::to_string(avgVal) +
              ", expected ~0.2). If ~0.4 then it jumped to beat 4 (bug).");
    });

    // ================================================================
    // 19. Length Increase Stays In Parent Segment
    // ================================================================
    registerTest("Length Increase Stays In Parent Segment", [this]() {
      // Scenario: 4 beats. Set to 1/4 repeating beat 2, then increase to 1/2.
      // Should expand to beats 1-2 (the parent half), not jump elsewhere.
      auto [proc, apvts] = createAPVTS();
      BeatRepeatEffect effect(*apvts);

      const int beatLen = 1024;
      const int loopLen = beatLen * 4;
      effect.prepareToPlay(44100.0, 256, 2);

      juce::AudioBuffer<float> loopBuf(2, loopLen);
      for (int beat = 0; beat < 4; ++beat) {
        float val = 0.1f * static_cast<float>(beat + 1);
        for (int s = beat * beatLen; s < (beat + 1) * beatLen; ++s) {
          loopBuf.setSample(0, s, val);
          loopBuf.setSample(1, s, val);
        }
      }

      effect.updateTempo(120.0, 44100.0, loopLen);

      // Start at 1/4, snap at beat 2 by processing from position beatLen
      effect.setParameterValue(BeatRepeatEffect::LengthIdx,
                               static_cast<float>(BeatRepeatLength::Quarter));
      effect.onEffectEnabled();

      juce::AudioPlayHead::CurrentPositionInfo posInfo;
      juce::AudioBuffer<float> block(2, 256);

      // First snap happens with trackPlayPosition. Process starting at beat 2.
      effect.processTrackBlock(loopBuf, block, 256, beatLen, loopLen, 22050.0,
                               posInfo);
      // Now repeating beat 2 (loopStart = beatLen)

      // Process a couple more blocks to advance phasor
      for (int i = 1; i < 3; ++i) {
        effect.processTrackBlock(loopBuf, block, 256,
                                 (beatLen + i * 256) % loopLen, loopLen,
                                 22050.0, posInfo);
      }

      // Increase to 1/2
      effect.setParameterValue(BeatRepeatEffect::LengthIdx,
                               static_cast<float>(BeatRepeatLength::Half));

      // Process and collect output
      int startPos = beatLen + 3 * 256;
      juce::AudioBuffer<float> testOutput(2, 2048);
      int processed = 0;
      while (processed < 2048) {
        int bs = std::min(256, 2048 - processed);
        juce::AudioBuffer<float> b(2, bs);
        int playPos = (startPos + processed) % loopLen;
        effect.processTrackBlock(loopBuf, b, bs, playPos, loopLen, 22050.0,
                                 posInfo);
        for (int ch = 0; ch < 2; ++ch)
          testOutput.copyFrom(ch, processed, b, ch, 0, bs);
        processed += bs;
      }

      // Average should be ~0.15 (mix of beat 1=0.1 and beat 2=0.2)
      int skip = 100;
      float avgVal = 0.0f;
      int count = 0;
      for (int s = skip; s < 2048 - skip; ++s) {
        avgVal += testOutput.getSample(0, s);
        count++;
      }
      avgVal /= static_cast<float>(count);

      // Should be near 0.15 (beats 1-2 average), not 0.35 (beats 3-4)
      expectTrue(
          std::abs(avgVal - 0.15f) < 0.08f,
          "After 1/4→1/2 increase from beat 2, should play beats 1-2 "
          "(avg=" +
              std::to_string(avgVal) + ", expected ~0.15)");
    });
  }

 private:
  // ================================================================
  // Helper: create APVTS with required BeatRepeat parameters
  // ================================================================
  using APVTSPair = std::pair<std::unique_ptr<BeatRepeatMockProcessor>,
                              std::unique_ptr<juce::AudioProcessorValueTreeState>>;

  APVTSPair createAPVTS() {
    auto proc = std::make_unique<BeatRepeatMockProcessor>();
    auto layout = createParameterLayout();
    auto apvts = std::make_unique<juce::AudioProcessorValueTreeState>(
        *proc, nullptr, "PARAMS", std::move(layout));
    return {std::move(proc), std::move(apvts)};
  }

  static juce::AudioProcessorValueTreeState::ParameterLayout
  createParameterLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "BeatRepeatType", "Beat Repeat Type",
        juce::StringArray{"Forward", "Reverse", "Mix", "Saw"}, 0));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "BeatRepeatLength", "Beat Repeat Length",
        juce::StringArray{"Thru", "1/2", "1/4", "1/8", "1/16", "1/32", "1/64", "1/128", "1/256"}, 0));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "BeatRepeatGate", "Beat Repeat Gate",
        juce::NormalisableRange<float>(10.0f, 100.0f, 1.0f), 100.0f));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "BeatRepeatMix", "Beat Repeat Mix",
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

  static float rmsDiff(const juce::AudioBuffer<float>& a,
                       const juce::AudioBuffer<float>& b) {
    float sum = 0.0f;
    int count = 0;
    int channels = std::min(a.getNumChannels(), b.getNumChannels());
    int samples = std::min(a.getNumSamples(), b.getNumSamples());
    for (int ch = 0; ch < channels; ++ch) {
      for (int s = 0; s < samples; ++s) {
        float d = a.getSample(ch, s) - b.getSample(ch, s);
        sum += d * d;
        count++;
      }
    }
    return count > 0 ? std::sqrt(sum / static_cast<float>(count)) : 0.0f;
  }
};
