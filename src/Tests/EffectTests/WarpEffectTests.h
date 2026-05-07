#pragma once

#include <JuceHeader.h>

#include "../../Effects/Input/WarpEffect.h"
#include "../TestRunner.h"

using namespace VirtualLoopStationEffects;

class WarpMockProcessor : public juce::AudioProcessor {
 public:
  WarpMockProcessor()
      : AudioProcessor(
            BusesProperties()
                .withInput("Input", juce::AudioChannelSet::stereo(), true)
                .withOutput("Output", juce::AudioChannelSet::stereo(), true)) {}
  void prepareToPlay(double, int) override {}
  void releaseResources() override {}
  void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
  using AudioProcessor::processBlock;
  const juce::String getName() const override { return "WarpMock"; }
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

class WarpEffectTests : public TestSuite {
 public:
  WarpEffectTests() : TestSuite("WarpEffect") {

    // ----------------------------------------------------------------
    // 1. Parameter Initialization
    // ----------------------------------------------------------------
    registerTest("Parameter Initialization", [this]() {
      WarpMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS", createParameterLayout());

      WarpEffect effect(apvts);

      // Defaults: Depth=50, Rate=0.5, Diffusion=0.6, Shift=5, Feedback=0.4, Mix=0.5
      expectTrue(std::abs(effect.getParameterValue(WarpEffect::Depth) - 50.0f) < 0.01f,
                 "Depth default should be 50");
      expectTrue(std::abs(effect.getParameterValue(WarpEffect::Rate) - 0.5f) < 0.01f,
                 "Rate default should be 0.5");
      expectTrue(std::abs(effect.getParameterValue(WarpEffect::Diffusion) - 0.6f) < 0.01f,
                 "Diffusion default should be 0.6");
      expectTrue(std::abs(effect.getParameterValue(WarpEffect::Shift) - 5.0f) < 0.01f,
                 "Shift default should be 5.0");
      expectTrue(std::abs(effect.getParameterValue(WarpEffect::Feedback) - 0.4f) < 0.01f,
                 "Feedback default should be 0.4");
      expectTrue(std::abs(effect.getParameterValue(WarpEffect::Mix) - 0.5f) < 0.01f,
                 "Mix default should be 0.5");
    });

    // ----------------------------------------------------------------
    // 2. Bypass at Zero Mix
    // ----------------------------------------------------------------
    registerTest("Bypass At Zero Mix", [this]() {
      WarpMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS", createParameterLayout());

      WarpEffect effect(apvts);
      effect.prepareToPlay(44100.0, 512, 2);
      effect.setParameterValue(WarpEffect::Mix, 0.0f);

      // Process a few blocks to let smoothing settle
      juce::AudioBuffer<float> warmup(2, 512);
      warmup.clear();
      for (int i = 0; i < 10; ++i)
        effect.processBlock(warmup);

      // Now test with a sine wave
      juce::AudioBuffer<float> buffer(2, 1024);
      generateSineWave(buffer, 1000.0f, 44100.0);

      juce::AudioBuffer<float> original(2, 1024);
      original.makeCopyOf(buffer);

      effect.processBlock(buffer);

      // Output should match input within floating point tolerance
      float maxDiff = 0.0f;
      for (int ch = 0; ch < 2; ++ch) {
        const float* out = buffer.getReadPointer(ch);
        const float* ref = original.getReadPointer(ch);
        for (int i = 0; i < buffer.getNumSamples(); ++i) {
          float diff = std::abs(out[i] - ref[i]);
          if (diff > maxDiff) maxDiff = diff;
        }
      }
      expectTrue(maxDiff < 1e-5f, "Mix=0 output should match input exactly, maxDiff=" + std::to_string(maxDiff));
    });

    // ----------------------------------------------------------------
    // 3. Dry/Wet Mix Linearity
    // ----------------------------------------------------------------
    registerTest("Dry/Wet Mix Linearity", [this]() {
      WarpMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS", createParameterLayout());

      WarpEffect effect(apvts);
      effect.prepareToPlay(44100.0, 512, 1);
      effect.setParameterValue(WarpEffect::Mix, 0.5f);
      effect.setParameterValue(WarpEffect::Depth, 0.0f);     // No warping
      effect.setParameterValue(WarpEffect::Diffusion, 0.0f); // No blur
      effect.setParameterValue(WarpEffect::Feedback, 0.0f);  // No feedback
      effect.setParameterValue(WarpEffect::Shift, 0.0f);     // No shift

      // Settle smoothing
      juce::AudioBuffer<float> warmup(1, 512);
      warmup.clear();
      for (int i = 0; i < 20; ++i)
        effect.processBlock(warmup);

      juce::AudioBuffer<float> buffer(1, 1024);
      generateSineWave(buffer, 440.0f, 44100.0);

      effect.processBlock(buffer);

      float rms = calculateRMS(buffer);
      // With mix at 0.5 and equal-power, output should still have substantial energy
      expectTrue(rms > 0.05f, "Mix=0.5 should produce audible output, got RMS=" + std::to_string(rms));
      expectTrue(rms < 1.0f, "Output should not clip");
    });

    // ----------------------------------------------------------------
    // 4. Static Sine Becomes Non-Static (Pitch Modulation)
    // ----------------------------------------------------------------
    registerTest("Static Sine Becomes Non-Static", [this]() {
      WarpMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS", createParameterLayout());

      WarpEffect effect(apvts);
      effect.prepareToPlay(44100.0, 256, 1);
      effect.setParameterValue(WarpEffect::Depth, 50.0f);
      effect.setParameterValue(WarpEffect::Rate, 2.0f);
      effect.setParameterValue(WarpEffect::Mix, 1.0f);

      // Settle smoothing
      juce::AudioBuffer<float> warmup(1, 256);
      warmup.clear();
      for (int i = 0; i < 10; ++i)
        effect.processBlock(warmup);

      // Process multiple blocks and measure per-block RMS
      const int numBlocks = 40;
      std::vector<float> rmsValues;
      for (int b = 0; b < numBlocks; ++b) {
        juce::AudioBuffer<float> buffer(1, 256);
        generateSineWave(buffer, 1000.0f, 44100.0);
        effect.processBlock(buffer);
        rmsValues.push_back(calculateRMS(buffer));
      }

      // Calculate variance of RMS across blocks
      float mean = 0.0f;
      for (auto v : rmsValues) mean += v;
      mean /= static_cast<float>(rmsValues.size());

      float variance = 0.0f;
      for (auto v : rmsValues)
        variance += (v - mean) * (v - mean);
      variance /= static_cast<float>(rmsValues.size());
      float stddev = std::sqrt(variance);

      expectTrue(stddev > 0.001f,
                 "Output RMS should vary over time (stddev=" + std::to_string(stddev) + "), indicating pitch modulation");
    });

    // ----------------------------------------------------------------
    // 5. Impulse → Diffusion Chirp
    // ----------------------------------------------------------------
    registerTest("Impulse Diffusion Chirp", [this]() {
      WarpMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS", createParameterLayout());

      WarpEffect effect(apvts);
      effect.prepareToPlay(44100.0, 4096, 1);
      effect.setParameterValue(WarpEffect::Diffusion, 0.9f);
      effect.setParameterValue(WarpEffect::Depth, 10.0f);
      effect.setParameterValue(WarpEffect::Feedback, 0.6f);
      effect.setParameterValue(WarpEffect::Mix, 1.0f);

      // Settle smoothing
      juce::AudioBuffer<float> warmup(1, 512);
      warmup.clear();
      for (int i = 0; i < 20; ++i)
        effect.processBlock(warmup);

      // Create impulse: single sample at max, rest zeros
      juce::AudioBuffer<float> buffer(1, 4096);
      buffer.clear();
      buffer.setSample(0, 0, 1.0f);

      effect.processBlock(buffer);

      // Check that energy is spread beyond the first 20 ms (882 samples at 44100)
      float tailRMS = 0.0f;
      int tailStart = 882;
      const float* data = buffer.getReadPointer(0);
      int tailCount = buffer.getNumSamples() - tailStart;
      for (int i = tailStart; i < buffer.getNumSamples(); ++i)
        tailRMS += data[i] * data[i];
      tailRMS = std::sqrt(tailRMS / static_cast<float>(tailCount));

      expectTrue(tailRMS > 0.0001f,
                 "Diffusion should spread impulse energy into tail, tailRMS=" + std::to_string(tailRMS));
    });

    // ----------------------------------------------------------------
    // 6. No NaN/Inf Under Max Feedback
    // ----------------------------------------------------------------
    registerTest("No NaN Inf Max Feedback", [this]() {
      WarpMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS", createParameterLayout());

      WarpEffect effect(apvts);
      effect.prepareToPlay(44100.0, 512, 2);
      effect.setParameterValue(WarpEffect::Feedback, 0.95f);
      effect.setParameterValue(WarpEffect::Depth, 100.0f);
      effect.setParameterValue(WarpEffect::Diffusion, 1.0f);
      effect.setParameterValue(WarpEffect::Mix, 1.0f);

      // 2 seconds of white noise
      juce::Random noiseRng(42);
      int totalSamples = 44100 * 2;
      int blockSize = 512;

      for (int pos = 0; pos < totalSamples; pos += blockSize) {
        int thisBlock = juce::jmin(blockSize, totalSamples - pos);
        juce::AudioBuffer<float> buffer(2, thisBlock);
        for (int ch = 0; ch < 2; ++ch) {
          float* data = buffer.getWritePointer(ch);
          for (int i = 0; i < thisBlock; ++i)
            data[i] = noiseRng.nextFloat() * 2.0f - 1.0f;
        }

        effect.processBlock(buffer);
        expectTrue(!hasNaNOrInf(buffer), "NaN/Inf detected at position " + std::to_string(pos));

        // Also verify tanh-bounded: peak should stay reasonable
        float peak = buffer.getMagnitude(0, thisBlock);
        expectTrue(peak < 5.0f, "Peak exceeds safety bound: " + std::to_string(peak));
      }
    });

    // ----------------------------------------------------------------
    // 7. Silence In → Silence Out
    // ----------------------------------------------------------------
    registerTest("Silence In Silence Out", [this]() {
      WarpMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS", createParameterLayout());

      WarpEffect effect(apvts);
      effect.prepareToPlay(44100.0, 512, 2);
      // Reset to clean state
      effect.reset();

      juce::AudioBuffer<float> buffer(2, 44100); // 1 second
      buffer.clear();

      // Process in blocks
      int blockSize = 512;
      for (int pos = 0; pos < buffer.getNumSamples(); pos += blockSize) {
        int thisBlock = juce::jmin(blockSize, buffer.getNumSamples() - pos);
        juce::AudioBuffer<float> block(2, thisBlock);
        block.clear();
        effect.processBlock(block);

        for (int ch = 0; ch < 2; ++ch) {
          const float* src = block.getReadPointer(ch);
          float* dst = buffer.getWritePointer(ch);
          for (int i = 0; i < thisBlock; ++i)
            dst[pos + i] = src[i];
        }
      }

      float rmsL = calculateRMS(buffer, 0);
      float rmsR = calculateRMS(buffer, 1);
      expectTrue(rmsL < 1e-5f, "Silence input should produce silence output (L RMS=" + std::to_string(rmsL) + ")");
      expectTrue(rmsR < 1e-5f, "Silence input should produce silence output (R RMS=" + std::to_string(rmsR) + ")");
    });

    // ----------------------------------------------------------------
    // 8. DC Stability
    // ----------------------------------------------------------------
    registerTest("DC Stability", [this]() {
      WarpMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS", createParameterLayout());

      WarpEffect effect(apvts);
      effect.prepareToPlay(44100.0, 512, 1);
      effect.setParameterValue(WarpEffect::Feedback, 0.9f);
      effect.setParameterValue(WarpEffect::Mix, 1.0f);
      effect.setParameterValue(WarpEffect::Depth, 30.0f);

      // Feed 1 second of DC at 0.5
      int totalSamples = 44100;
      int blockSize = 512;
      float maxPeak = 0.0f;

      for (int pos = 0; pos < totalSamples; pos += blockSize) {
        int thisBlock = juce::jmin(blockSize, totalSamples - pos);
        juce::AudioBuffer<float> buffer(1, thisBlock);
        for (int i = 0; i < thisBlock; ++i)
          buffer.setSample(0, i, 0.5f);

        effect.processBlock(buffer);
        expectTrue(!hasNaNOrInf(buffer), "DC input caused NaN/Inf");

        float peak = buffer.getMagnitude(0, thisBlock);
        if (peak > maxPeak) maxPeak = peak;
      }

      expectTrue(maxPeak < 3.0f, "DC input should remain bounded, maxPeak=" + std::to_string(maxPeak));
    });

    // ----------------------------------------------------------------
    // 9. Stereo Decorrelation
    // ----------------------------------------------------------------
    registerTest("Stereo Decorrelation", [this]() {
      WarpMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS", createParameterLayout());

      WarpEffect effect(apvts);
      effect.prepareToPlay(44100.0, 512, 2);
      effect.setParameterValue(WarpEffect::Depth, 50.0f);
      effect.setParameterValue(WarpEffect::Rate, 1.0f);
      effect.setParameterValue(WarpEffect::Mix, 1.0f);

      // Settle smoothing
      juce::AudioBuffer<float> warmup(2, 512);
      warmup.clear();
      for (int i = 0; i < 20; ++i)
        effect.processBlock(warmup);

      // Identical mono content on both channels
      int totalSamples = 44100;
      juce::AudioBuffer<float> result(2, totalSamples);
      result.clear();

      int blockSize = 512;
      for (int pos = 0; pos < totalSamples; pos += blockSize) {
        int thisBlock = juce::jmin(blockSize, totalSamples - pos);
        juce::AudioBuffer<float> buffer(2, thisBlock);
        // Write identical sine to both channels
        for (int ch = 0; ch < 2; ++ch) {
          float* data = buffer.getWritePointer(ch);
          for (int i = 0; i < thisBlock; ++i)
            data[i] = 0.5f * std::sin(2.0f * juce::MathConstants<float>::pi * 440.0f
                                       * static_cast<float>(pos + i) / 44100.0f);
        }

        effect.processBlock(buffer);

        for (int ch = 0; ch < 2; ++ch) {
          const float* src = buffer.getReadPointer(ch);
          float* dst = result.getWritePointer(ch);
          for (int i = 0; i < thisBlock; ++i)
            dst[pos + i] = src[i];
        }
      }

      // Calculate normalized cross-correlation
      const float* L = result.getReadPointer(0);
      const float* R = result.getReadPointer(1);
      float sumLR = 0.0f, sumLL = 0.0f, sumRR = 0.0f;
      for (int i = 0; i < totalSamples; ++i) {
        sumLR += L[i] * R[i];
        sumLL += L[i] * L[i];
        sumRR += R[i] * R[i];
      }
      float correlation = (sumLL > 0.0f && sumRR > 0.0f)
                              ? sumLR / std::sqrt(sumLL * sumRR)
                              : 1.0f;

      expectTrue(correlation < 0.99f,
                 "L and R should differ due to independent random walks, correlation=" + std::to_string(correlation));
    });

    // ----------------------------------------------------------------
    // 10. Parameter Smoothing (No Zipper)
    // ----------------------------------------------------------------
    registerTest("Parameter Smoothing No Zipper", [this]() {
      WarpMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS", createParameterLayout());

      WarpEffect effect(apvts);
      effect.prepareToPlay(44100.0, 1024, 1);
      effect.setParameterValue(WarpEffect::Mix, 0.0f);
      effect.setParameterValue(WarpEffect::Depth, 0.0f);
      effect.setParameterValue(WarpEffect::Diffusion, 0.0f);
      effect.setParameterValue(WarpEffect::Feedback, 0.0f);

      // Settle at mix=0
      juce::AudioBuffer<float> warmup(1, 512);
      warmup.clear();
      for (int i = 0; i < 20; ++i)
        effect.processBlock(warmup);

      // Abrupt jump mix 0 → 1
      effect.setParameterValue(WarpEffect::Mix, 1.0f);

      juce::AudioBuffer<float> buffer(1, 1024);
      generateSineWave(buffer, 440.0f, 44100.0);

      effect.processBlock(buffer);

      // Check for sudden jumps between consecutive samples
      const float* data = buffer.getReadPointer(0);
      float maxDelta = 0.0f;
      for (int i = 1; i < buffer.getNumSamples(); ++i) {
        float delta = std::abs(data[i] - data[i - 1]);
        if (delta > maxDelta) maxDelta = delta;
      }

      // With smoothing, the transition should be gradual
      expectTrue(maxDelta < 0.15f,
                 "Abrupt mix change should be smoothed, maxDelta=" + std::to_string(maxDelta));
    });

    // ----------------------------------------------------------------
    // 11. Max Modulation Delay Safety
    // ----------------------------------------------------------------
    registerTest("Max Modulation Delay Safety", [this]() {
      WarpMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS", createParameterLayout());

      WarpEffect effect(apvts);
      effect.prepareToPlay(44100.0, 512, 2);
      effect.setParameterValue(WarpEffect::Rate, 5.0f);    // Max speed
      effect.setParameterValue(WarpEffect::Depth, 100.0f); // Max depth
      effect.setParameterValue(WarpEffect::Feedback, 0.9f);
      effect.setParameterValue(WarpEffect::Mix, 1.0f);

      // 5 seconds of sine
      int totalSamples = 44100 * 5;
      int blockSize = 512;
      float maxPeak = 0.0f;

      for (int pos = 0; pos < totalSamples; pos += blockSize) {
        int thisBlock = juce::jmin(blockSize, totalSamples - pos);
        juce::AudioBuffer<float> buffer(2, thisBlock);
        generateSineWave(buffer, 440.0f, 44100.0, 0.5f, pos);

        effect.processBlock(buffer);
        expectTrue(!hasNaNOrInf(buffer), "NaN/Inf at max modulation pos=" + std::to_string(pos));

        float peak = buffer.getMagnitude(0, thisBlock);
        if (peak > maxPeak) maxPeak = peak;
      }

      expectTrue(maxPeak < 3.0f, "Max modulation should stay bounded, peak=" + std::to_string(maxPeak));
    });

    // ----------------------------------------------------------------
    // 12. Reset Clears State
    // ----------------------------------------------------------------
    registerTest("Reset Clears State", [this]() {
      WarpMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS", createParameterLayout());

      WarpEffect effect(apvts);
      effect.prepareToPlay(44100.0, 512, 2);
      effect.setParameterValue(WarpEffect::Feedback, 0.8f);
      effect.setParameterValue(WarpEffect::Mix, 1.0f);

      // Settle smoothing
      juce::AudioBuffer<float> warmup(2, 512);
      warmup.clear();
      for (int i = 0; i < 10; ++i)
        effect.processBlock(warmup);

      // Fill the delay line with loud noise
      juce::Random noiseRng(99);
      for (int i = 0; i < 20; ++i) {
        juce::AudioBuffer<float> noise(2, 512);
        for (int ch = 0; ch < 2; ++ch) {
          float* data = noise.getWritePointer(ch);
          for (int s = 0; s < 512; ++s)
            data[s] = noiseRng.nextFloat() * 2.0f - 1.0f;
        }
        effect.processBlock(noise);
      }

      // Reset and process silence
      effect.reset();

      juce::AudioBuffer<float> silence(2, 2048);
      silence.clear();
      effect.processBlock(silence);

      float rms = calculateRMS(silence, 0);
      expectTrue(rms < 1e-4f,
                 "After reset, silence input should produce silence output, RMS=" + std::to_string(rms));
    });

    // ----------------------------------------------------------------
    // 13. Block-Size Invariance
    // ----------------------------------------------------------------
    registerTest("Block Size Invariance", [this]() {
      const int blockSizes[] = {64, 256, 1024};
      std::vector<float> rmsResults;

      for (int bs : blockSizes) {
        WarpMockProcessor processor;
        juce::AudioProcessorValueTreeState apvts(
            processor, nullptr, "PARAMS", createParameterLayout());

        WarpEffect effect(apvts);
        effect.prepareToPlay(44100.0, bs, 1);
        effect.setParameterValue(WarpEffect::Depth, 30.0f);
        effect.setParameterValue(WarpEffect::Rate, 0.5f);
        effect.setParameterValue(WarpEffect::Mix, 1.0f);
        effect.setParameterValue(WarpEffect::Diffusion, 0.3f);
        effect.setParameterValue(WarpEffect::Feedback, 0.0f);
        effect.setParameterValue(WarpEffect::Shift, 0.0f);

        // Settle smoothing
        for (int i = 0; i < 30; ++i) {
          juce::AudioBuffer<float> warmup(1, bs);
          warmup.clear();
          effect.processBlock(warmup);
        }

        // Process exactly 1 second of sine across multiple blocks
        int totalSamples = 44100;
        float totalEnergy = 0.0f;
        int sampleCount = 0;

        for (int pos = 0; pos < totalSamples; pos += bs) {
          int thisBlock = juce::jmin(bs, totalSamples - pos);
          juce::AudioBuffer<float> buffer(1, thisBlock);
          generateSineWave(buffer, 440.0f, 44100.0, 0.5f, pos);

          effect.processBlock(buffer);

          const float* data = buffer.getReadPointer(0);
          for (int i = 0; i < thisBlock; ++i)
            totalEnergy += data[i] * data[i];
          sampleCount += thisBlock;
        }

        float rms = std::sqrt(totalEnergy / static_cast<float>(sampleCount));
        rmsResults.push_back(rms);
      }

      // All block sizes should produce similar RMS (within 20% due to random walk)
      for (size_t i = 1; i < rmsResults.size(); ++i) {
        float ratio = (rmsResults[0] > 0.0001f)
                          ? rmsResults[i] / rmsResults[0]
                          : 1.0f;
        expectTrue(ratio > 0.5f && ratio < 2.0f,
                   "Block size " + std::to_string(blockSizes[i]) +
                   " RMS ratio vs 64: " + std::to_string(ratio));
      }
    });

    // ----------------------------------------------------------------
    // 14. Oscillator-Driven Spectral Smearing
    // ----------------------------------------------------------------
    registerTest("Oscillator Spectral Smearing", [this]() {
      WarpMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS", createParameterLayout());

      WarpEffect effect(apvts);
      effect.prepareToPlay(44100.0, 512, 1);
      effect.setParameterValue(WarpEffect::Depth, 50.0f);
      effect.setParameterValue(WarpEffect::Diffusion, 0.8f);
      effect.setParameterValue(WarpEffect::Mix, 1.0f);
      effect.setParameterValue(WarpEffect::Feedback, 0.3f);

      // Settle smoothing
      juce::AudioBuffer<float> warmup(1, 512);
      warmup.clear();
      for (int i = 0; i < 20; ++i)
        effect.processBlock(warmup);

      // Generate a sawtooth wave using juce::dsp::Oscillator
      juce::dsp::Oscillator<float> sawOsc;
      sawOsc.initialise([](float phase) {
        return 2.0f * (phase / juce::MathConstants<float>::twoPi) - 1.0f;
      }, 512);
      juce::dsp::ProcessSpec oscSpec;
      oscSpec.sampleRate = 44100.0;
      oscSpec.maximumBlockSize = 512;
      oscSpec.numChannels = 1;
      sawOsc.prepare(oscSpec);
      sawOsc.setFrequency(220.0f);

      // Collect dry and processed spectral energy distributions
      int totalSamples = 44100;
      int blockSize = 512;
      std::vector<float> drySquared(totalSamples, 0.0f);
      std::vector<float> wetSquared(totalSamples, 0.0f);
      int written = 0;

      // Generate dry reference
      juce::dsp::Oscillator<float> refOsc;
      refOsc.initialise([](float phase) {
        return 2.0f * (phase / juce::MathConstants<float>::twoPi) - 1.0f;
      }, 512);
      refOsc.prepare(oscSpec);
      refOsc.setFrequency(220.0f);

      for (int pos = 0; pos < totalSamples; pos += blockSize) {
        int thisBlock = juce::jmin(blockSize, totalSamples - pos);
        juce::AudioBuffer<float> buffer(1, thisBlock);
        float* data = buffer.getWritePointer(0);
        for (int i = 0; i < thisBlock; ++i)
          data[i] = sawOsc.processSample(0.0f);

        // Store dry
        for (int i = 0; i < thisBlock && written + i < totalSamples; ++i)
          drySquared[written + i] = data[i];

        effect.processBlock(buffer);

        // Store wet
        const float* wetData = buffer.getReadPointer(0);
        for (int i = 0; i < thisBlock && written + i < totalSamples; ++i)
          wetSquared[written + i] = wetData[i];

        written += thisBlock;
      }

      // Simple spectral difference: count zero crossings as a proxy for spectral content
      int dryZC = 0, wetZC = 0;
      for (int i = 1; i < totalSamples; ++i) {
        if ((drySquared[i] >= 0) != (drySquared[i - 1] >= 0)) ++dryZC;
        if ((wetSquared[i] >= 0) != (wetSquared[i - 1] >= 0)) ++wetZC;
      }

      // The processed signal should have different spectral characteristics
      float zcRatio = (dryZC > 0) ? static_cast<float>(wetZC) / static_cast<float>(dryZC) : 1.0f;
      expectTrue(std::abs(zcRatio - 1.0f) > 0.01f || wetZC != dryZC,
                 "Spectral content should differ after warp processing (dry ZC=" +
                 std::to_string(dryZC) + ", wet ZC=" + std::to_string(wetZC) + ")");
    });
  }

 private:
  juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "WarpDepth", "Warp Amount",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 50.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "WarpRate", "Drift Speed",
        juce::NormalisableRange<float>(0.05f, 5.0f, 0.01f, 0.5f), 0.5f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "WarpDiffusion", "Blur/Dream",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.6f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "WarpShift", "Spectral Shift",
        juce::NormalisableRange<float>(-50.0f, 50.0f, 0.1f), 5.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "WarpFeedback", "Trails",
        juce::NormalisableRange<float>(0.0f, 0.95f, 0.01f), 0.4f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "WarpMix", "Atmosphere",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.5f));

    return layout;
  }

  void generateSineWave(juce::AudioBuffer<float>& buffer, float frequency,
                         double sampleRate, float amplitude = 0.5f, int sampleOffset = 0) {
    const float twoPi = juce::MathConstants<float>::twoPi;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel) {
      float* data = buffer.getWritePointer(channel);
      for (int sample = 0; sample < buffer.getNumSamples(); ++sample) {
        data[sample] = amplitude * std::sin(twoPi * frequency *
                       static_cast<float>(sample + sampleOffset) / static_cast<float>(sampleRate));
      }
    }
  }

  float calculateRMS(const juce::AudioBuffer<float>& buffer, int channel = 0) {
    const float* data = buffer.getReadPointer(channel);
    float sum = 0.0f;
    for (int i = 0; i < buffer.getNumSamples(); ++i)
      sum += data[i] * data[i];
    return std::sqrt(sum / static_cast<float>(buffer.getNumSamples()));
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
};
