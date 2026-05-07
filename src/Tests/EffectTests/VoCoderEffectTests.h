#pragma once

#include <JuceHeader.h>

#include <cmath>
#include <random>

#include "../../Effects/Input/VoCoderEffect.h"
#include "../TestRunner.h"

using namespace VirtualLoopStationEffects;

class VoCoderMockProcessor : public juce::AudioProcessor {
 public:
  VoCoderMockProcessor()
      : AudioProcessor(
            BusesProperties()
                .withInput("Input", juce::AudioChannelSet::stereo(), true)
                .withOutput("Output", juce::AudioChannelSet::stereo(), true)) {}
  void prepareToPlay(double, int) override {}
  void releaseResources() override {}
  void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
  using AudioProcessor::processBlock;
  const juce::String getName() const override { return "VoCoderMock"; }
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

class VoCoderEffectTests : public TestSuite {
 public:
  VoCoderEffectTests() : TestSuite("VoCoderEffect") {
    // ----------------------------------------------------------------
    // 1. Parameter Initialization — defaults match AudioEngine layout
    // ----------------------------------------------------------------
    registerTest("Parameter Initialization", [this]() {
      VoCoderMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS", createParameterLayout());
      VoCoderEffect effect(apvts);

      // Defaults: Track=TRACK1 (idx 0), Bands=16, Formant=1.0,
      // Attack=5ms, Release=50ms, Mix=1.0
      const float track = effect.getParameterValue(VoCoderEffect::CarrierTrack);
      expectTrue(track < 0.01f, "CarrierTrack default should be 0 (TRACK1)");

      const float bands = effect.getParameterValue(VoCoderEffect::Bands);
      // Bands 16 normalized on [8,32] => (16-8)/24 = 0.333
      expectTrue(std::abs(bands - (8.0f / 24.0f)) < 0.02f,
                 "Bands default should normalize to ~0.333");

      const float formant = effect.getParameterValue(VoCoderEffect::Formant);
      // Formant 1.0 on [0.5,2.0] => (1-0.5)/1.5 = 0.333
      expectTrue(std::abs(formant - (1.0f / 3.0f)) < 0.02f,
                 "Formant default should normalize to ~0.333");

      const float mix = effect.getParameterValue(VoCoderEffect::Mix);
      expectTrue(std::abs(mix - 1.0f) < 0.01f, "Mix default should be 1.0");
    });

    // ----------------------------------------------------------------
    // 2. Bypass at Zero Mix — output should equal dry input
    // ----------------------------------------------------------------
    registerTest("Bypass at Zero Mix", [this]() {
      VoCoderMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS", createParameterLayout());
      VoCoderEffect effect(apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      // Provide a carrier so we know processing runs.
      juce::AudioBuffer<float> carrier(2, 512);
      generateSineWave(carrier, 220.0f, 44100.0, 0.5f);
      effect.setTrackAudioBuffer(0, carrier);

      effect.setParameterValue(VoCoderEffect::Mix, 0.0f);

      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0, 0.5f);
      juce::AudioBuffer<float> original;
      original.makeCopyOf(buffer);

      // Run a few blocks so the Mix smoother settles.
      for (int i = 0; i < 20; ++i) effect.processBlock(buffer);

      // Final block should be ~ equal to input.
      generateSineWave(buffer, 440.0f, 44100.0, 0.5f);
      effect.processBlock(buffer);

      const float diff = rmsDiff(buffer, original);
      expectTrue(diff < 0.01f,
                 "At Mix=0 output should equal dry input (rmsDiff=" +
                     std::to_string(diff) + ")");
    });

    // ----------------------------------------------------------------
    // 3. Silence In → Silence Out
    // ----------------------------------------------------------------
    registerTest("Silence Input Produces Silence", [this]() {
      VoCoderMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS", createParameterLayout());
      VoCoderEffect effect(apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      juce::AudioBuffer<float> carrier(2, 512);
      generateSineWave(carrier, 220.0f, 44100.0, 0.5f);
      effect.setTrackAudioBuffer(0, carrier);

      juce::AudioBuffer<float> buffer(2, 512);
      buffer.clear();
      for (int i = 0; i < 8; ++i) effect.processBlock(buffer);
      expectTrue(calculateRMS(buffer) < 1.0e-4f,
                 "Silent modulator should yield silent output");
    });

    // ----------------------------------------------------------------
    // 4. No Carrier → Dry Passthrough
    // ----------------------------------------------------------------
    registerTest("No Carrier Passes Dry Through", [this]() {
      VoCoderMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS", createParameterLayout());
      VoCoderEffect effect(apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      // Do NOT set a carrier track.
      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0, 0.5f);
      juce::AudioBuffer<float> original;
      original.makeCopyOf(buffer);

      effect.processBlock(buffer);

      const float diff = rmsDiff(buffer, original);
      expectTrue(diff < 0.01f,
                 "With no carrier, output should equal dry input (rmsDiff=" +
                     std::to_string(diff) + ")");
    });

    // ----------------------------------------------------------------
    // 5. Vocoder Gating — carrier is gated by modulator envelope.
    // When modulator is silent, wet output is ~0.
    // ----------------------------------------------------------------
    registerTest("Carrier Gated by Modulator", [this]() {
      VoCoderMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS", createParameterLayout());
      VoCoderEffect effect(apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      // Strong carrier.
      juce::AudioBuffer<float> carrier(2, 512);
      generateSineWave(carrier, 440.0f, 44100.0, 0.7f);
      effect.setTrackAudioBuffer(0, carrier);

      // Silent modulator, full wet.
      effect.setParameterValue(VoCoderEffect::Mix, 1.0f);
      juce::AudioBuffer<float> buffer(2, 512);
      buffer.clear();

      // Run several blocks to let envelopes settle.
      for (int i = 0; i < 20; ++i) {
        buffer.clear();
        effect.processBlock(buffer);
      }
      const float silentRms = calculateRMS(buffer);
      expectTrue(silentRms < 0.02f,
                 "Silent modulator + loud carrier @ Mix=1 should be near "
                 "silent (rms=" +
                     std::to_string(silentRms) + ")");

      // Now drive modulator with noise and verify wet grows above threshold.
      for (int i = 0; i < 20; ++i) {
        generateWhiteNoise(buffer, 0.5f);
        effect.processBlock(buffer);
      }
      const float drivenRms = calculateRMS(buffer);
      expectTrue(drivenRms > silentRms * 5.0f,
                 "Driven modulator should produce much louder wet output "
                 "(driven=" +
                     std::to_string(drivenRms) + ", silent=" +
                     std::to_string(silentRms) + ")");
    });

    // ----------------------------------------------------------------
    // 6. No NaN/Inf under varied signals & params
    // ----------------------------------------------------------------
    registerTest("No NaN or Inf", [this]() {
      VoCoderMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS", createParameterLayout());
      VoCoderEffect effect(apvts);
      effect.prepareToPlay(48000.0, 256, 2);

      juce::AudioBuffer<float> carrier(2, 256);
      generateWhiteNoise(carrier, 0.8f);
      effect.setTrackAudioBuffer(0, carrier);

      juce::AudioBuffer<float> buffer(2, 256);
      // Sweep parameters while processing.
      for (int iter = 0; iter < 40; ++iter) {
        const float t = static_cast<float>(iter) / 40.0f;
        effect.setParameterValue(VoCoderEffect::Bands, t);
        effect.setParameterValue(VoCoderEffect::Formant, t);
        effect.setParameterValue(VoCoderEffect::Attack, 1.0f - t);
        effect.setParameterValue(VoCoderEffect::Release, t);
        effect.setParameterValue(VoCoderEffect::Mix, t);
        generateWhiteNoise(buffer, 0.9f);
        effect.processBlock(buffer);
        expectTrue(!hasNaNOrInf(buffer),
                   "Output contains NaN/Inf at iter=" + std::to_string(iter));
      }
    });

    // ----------------------------------------------------------------
    // 7. Reset clears internal state
    // ----------------------------------------------------------------
    registerTest("Reset Clears State", [this]() {
      VoCoderMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS", createParameterLayout());
      VoCoderEffect effect(apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      juce::AudioBuffer<float> carrier(2, 512);
      generateSineWave(carrier, 440.0f, 44100.0, 0.7f);
      effect.setTrackAudioBuffer(0, carrier);

      juce::AudioBuffer<float> buffer(2, 512);
      // Build up filter/envelope state.
      for (int i = 0; i < 10; ++i) {
        generateWhiteNoise(buffer, 0.5f);
        effect.processBlock(buffer);
      }
      effect.reset();

      // After reset, processing silence should yield silence quickly.
      buffer.clear();
      effect.processBlock(buffer);
      buffer.clear();
      effect.processBlock(buffer);
      expectTrue(calculateRMS(buffer) < 5.0e-4f,
                 "After reset, silent modulator should yield near silence");
    });

    // ----------------------------------------------------------------
    // 8. Block Size Invariance
    // ----------------------------------------------------------------
    registerTest("Block Size Invariance", [this]() {
      const int blocks[] = {32, 128, 256, 1024};
      for (int bs : blocks) {
        VoCoderMockProcessor processor;
        juce::AudioProcessorValueTreeState apvts(
            processor, nullptr, "PARAMS", createParameterLayout());
        VoCoderEffect effect(apvts);
        effect.prepareToPlay(44100.0, bs, 2);

        juce::AudioBuffer<float> carrier(2, bs);
        generateSineWave(carrier, 220.0f, 44100.0, 0.6f);
        effect.setTrackAudioBuffer(0, carrier);

        juce::AudioBuffer<float> buffer(2, bs);
        for (int i = 0; i < 10; ++i) {
          generateWhiteNoise(buffer, 0.4f);
          effect.processBlock(buffer);
          expectTrue(!hasNaNOrInf(buffer),
                     "NaN/Inf at blockSize=" + std::to_string(bs));
        }
      }
    });

    // ----------------------------------------------------------------
    // 9. Band Count Affects Character
    // ----------------------------------------------------------------
    registerTest("Band Count Affects Output", [this]() {
      VoCoderMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS", createParameterLayout());
      VoCoderEffect effect(apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      juce::AudioBuffer<float> carrier(2, 512);
      generateWhiteNoise(carrier, 0.7f);
      effect.setTrackAudioBuffer(0, carrier);

      juce::AudioBuffer<float> inBuf(2, 512);
      generateSineWave(inBuf, 300.0f, 44100.0, 0.6f);

      effect.setParameterValue(VoCoderEffect::Bands, 0.0f);  // 8 bands
      juce::AudioBuffer<float> out8;
      out8.makeCopyOf(inBuf);
      for (int i = 0; i < 15; ++i) {
        out8.makeCopyOf(inBuf);
        effect.processBlock(out8);
      }

      effect.reset();
      effect.setParameterValue(VoCoderEffect::Bands, 1.0f);  // 32 bands
      juce::AudioBuffer<float> out32;
      for (int i = 0; i < 15; ++i) {
        out32.makeCopyOf(inBuf);
        effect.processBlock(out32);
      }

      const float diff = rmsDiff(out8, out32);
      expectTrue(diff > 0.001f,
                 "8 vs 32 bands should produce different output (diff=" +
                     std::to_string(diff) + ")");
    });

    // ----------------------------------------------------------------
    // 10. Formant Shift Changes Output
    // ----------------------------------------------------------------
    registerTest("Formant Shift Changes Output", [this]() {
      VoCoderMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS", createParameterLayout());
      VoCoderEffect effect(apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      juce::AudioBuffer<float> carrier(2, 512);
      generateWhiteNoise(carrier, 0.7f);
      effect.setTrackAudioBuffer(0, carrier);

      juce::AudioBuffer<float> inBuf(2, 512);
      generateSineWave(inBuf, 300.0f, 44100.0, 0.6f);

      effect.setParameterValue(VoCoderEffect::Formant, 0.0f);  // 0.5x
      juce::AudioBuffer<float> outLow;
      for (int i = 0; i < 30; ++i) {
        outLow.makeCopyOf(inBuf);
        effect.processBlock(outLow);
      }

      effect.reset();
      effect.setParameterValue(VoCoderEffect::Formant, 1.0f);  // 2.0x
      juce::AudioBuffer<float> outHigh;
      for (int i = 0; i < 30; ++i) {
        outHigh.makeCopyOf(inBuf);
        effect.processBlock(outHigh);
      }

      const float diff = rmsDiff(outLow, outHigh);
      expectTrue(diff > 0.001f,
                 "Formant 0.5x vs 2.0x should produce different output (diff=" +
                     std::to_string(diff) + ")");
    });

    // ----------------------------------------------------------------
    // 11. Attack/Release Parameters Affect Envelope
    // ----------------------------------------------------------------
    registerTest("Attack Release Affects Envelope", [this]() {
      VoCoderMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS", createParameterLayout());
      VoCoderEffect effect(apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      juce::AudioBuffer<float> carrier(2, 512);
      generateSineWave(carrier, 440.0f, 44100.0, 0.7f);
      effect.setTrackAudioBuffer(0, carrier);

      juce::AudioBuffer<float> inBuf(2, 512);
      generateImpulseTrain(inBuf, 0.8f);

      // Fast attack/release.
      effect.setParameterValue(VoCoderEffect::Attack, 0.0f);
      effect.setParameterValue(VoCoderEffect::Release, 0.0f);
      juce::AudioBuffer<float> outFast;
      for (int i = 0; i < 10; ++i) {
        outFast.makeCopyOf(inBuf);
        effect.processBlock(outFast);
      }

      effect.reset();
      // Slow attack/release.
      effect.setParameterValue(VoCoderEffect::Attack, 1.0f);
      effect.setParameterValue(VoCoderEffect::Release, 1.0f);
      juce::AudioBuffer<float> outSlow;
      for (int i = 0; i < 10; ++i) {
        outSlow.makeCopyOf(inBuf);
        effect.processBlock(outSlow);
      }

      const float diff = rmsDiff(outFast, outSlow);
      expectTrue(diff > 0.001f,
                 "Fast vs slow envelope should differ (diff=" +
                     std::to_string(diff) + ")");
    });

    // ----------------------------------------------------------------
    // 12. Parameter Smoothing — no zipper/clicks when Mix sweeps
    // ----------------------------------------------------------------
    registerTest("Mix Parameter Smoothing", [this]() {
      VoCoderMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS", createParameterLayout());
      VoCoderEffect effect(apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      juce::AudioBuffer<float> carrier(2, 512);
      generateSineWave(carrier, 440.0f, 44100.0, 0.5f);
      effect.setTrackAudioBuffer(0, carrier);

      juce::AudioBuffer<float> buffer(2, 512);

      effect.setParameterValue(VoCoderEffect::Mix, 0.0f);
      generateSineWave(buffer, 300.0f, 44100.0, 0.5f);
      effect.processBlock(buffer);

      // Sudden jump to full wet.
      effect.setParameterValue(VoCoderEffect::Mix, 1.0f);
      generateSineWave(buffer, 300.0f, 44100.0, 0.5f);
      effect.processBlock(buffer);

      // Check for sample-to-sample discontinuity larger than a reasonable
      // threshold (clicks > 0.5 between neighbouring samples).
      bool foundClick = false;
      for (int ch = 0; ch < buffer.getNumChannels() && !foundClick; ++ch) {
        const float* d = buffer.getReadPointer(ch);
        for (int i = 1; i < buffer.getNumSamples(); ++i) {
          if (std::abs(d[i] - d[i - 1]) > 0.8f) {
            foundClick = true;
            break;
          }
        }
      }
      expectTrue(!foundClick, "Mix sweep should not produce audible clicks");
    });

    // ----------------------------------------------------------------
    // 13. DC Input Stability
    // ----------------------------------------------------------------
    registerTest("DC Input Stability", [this]() {
      VoCoderMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS", createParameterLayout());
      VoCoderEffect effect(apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      juce::AudioBuffer<float> carrier(2, 512);
      for (int ch = 0; ch < 2; ++ch) {
        float* d = carrier.getWritePointer(ch);
        for (int i = 0; i < 512; ++i) d[i] = 0.5f;  // DC
      }
      effect.setTrackAudioBuffer(0, carrier);

      juce::AudioBuffer<float> buffer(2, 512);
      for (int ch = 0; ch < 2; ++ch) {
        float* d = buffer.getWritePointer(ch);
        for (int i = 0; i < 512; ++i) d[i] = 0.5f;  // DC
      }

      for (int i = 0; i < 20; ++i) effect.processBlock(buffer);
      expectTrue(!hasNaNOrInf(buffer), "DC input should not blow up");
      expectTrue(calculateRMS(buffer) < 2.0f,
                 "DC input should remain bounded");
    });

    // ----------------------------------------------------------------
    // 14. Track Buffer Edge Cases — empty / oversize / channel mismatch
    // ----------------------------------------------------------------
    registerTest("Track Buffer Edge Cases", [this]() {
      VoCoderMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS", createParameterLayout());
      VoCoderEffect effect(apvts);
      effect.prepareToPlay(44100.0, 512, 2);

      // Empty buffer should not crash / mark ready.
      juce::AudioBuffer<float> empty(2, 0);
      effect.setTrackAudioBuffer(0, empty);

      juce::AudioBuffer<float> buffer(2, 512);
      generateSineWave(buffer, 440.0f, 44100.0, 0.5f);
      juce::AudioBuffer<float> original;
      original.makeCopyOf(buffer);
      effect.processBlock(buffer);
      const float diff = rmsDiff(buffer, original);
      expectTrue(diff < 0.02f, "Empty track buffer => dry passthrough");

      // Mono carrier into stereo output should work.
      juce::AudioBuffer<float> mono(1, 512);
      generateSineWave(mono, 220.0f, 44100.0, 0.5f);
      effect.setTrackAudioBuffer(0, mono);
      generateSineWave(buffer, 440.0f, 44100.0, 0.5f);
      effect.processBlock(buffer);
      expectTrue(!hasNaNOrInf(buffer),
                 "Mono carrier into stereo should not produce NaN");

      // Out-of-range track index should no-op.
      effect.setTrackAudioBuffer(-1, mono);
      effect.setTrackAudioBuffer(99, mono);
      generateSineWave(buffer, 440.0f, 44100.0, 0.5f);
      effect.processBlock(buffer);
      expectTrue(!hasNaNOrInf(buffer),
                 "Out-of-range track index should not crash");
    });
  }

 private:
  juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    juce::StringArray trackNames = {"TRACK1", "TRACK2", "TRACK3", "TRACK4",
                                    "TRACK5"};
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "VoCoderCarrierTrack", "Carrier Track", trackNames, 0));
    layout.add(std::make_unique<juce::AudioParameterInt>(
        "VoCoderBands", "Bands", 8, 32, 16));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "VoCoderFormant", "Formant",
        juce::NormalisableRange<float>(0.5f, 2.0f, 0.01f), 1.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "VoCoderAttack", "Attack",
        juce::NormalisableRange<float>(1.0f, 100.0f, 0.1f, 0.5f), 5.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "VoCoderRelease", "Release",
        juce::NormalisableRange<float>(5.0f, 500.0f, 1.0f, 0.5f), 50.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "VoCoderMix", "Mix",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 1.0f));

    return layout;
  }

  void generateSineWave(juce::AudioBuffer<float>& buffer, float frequency,
                        double sampleRate, float amplitude,
                        int sampleOffset = 0) {
    const float twoPi = juce::MathConstants<float>::twoPi;
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch) {
      float* d = buffer.getWritePointer(ch);
      for (int i = 0; i < buffer.getNumSamples(); ++i) {
        d[i] = amplitude * std::sin(twoPi * frequency *
                                    static_cast<float>(i + sampleOffset) /
                                    static_cast<float>(sampleRate));
      }
    }
  }

  void generateWhiteNoise(juce::AudioBuffer<float>& buffer, float amplitude) {
    static std::mt19937 rng(0xF00D);
    std::uniform_real_distribution<float> dist(-amplitude, amplitude);
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch) {
      float* d = buffer.getWritePointer(ch);
      for (int i = 0; i < buffer.getNumSamples(); ++i) d[i] = dist(rng);
    }
  }

  void generateImpulseTrain(juce::AudioBuffer<float>& buffer, float amplitude) {
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch) {
      float* d = buffer.getWritePointer(ch);
      for (int i = 0; i < buffer.getNumSamples(); ++i) {
        d[i] = (i % 64 == 0) ? amplitude : 0.0f;
      }
    }
  }

  float calculateRMS(const juce::AudioBuffer<float>& buffer, int channel = 0) {
    if (buffer.getNumSamples() <= 0) return 0.0f;
    const float* d = buffer.getReadPointer(channel);
    float sum = 0.0f;
    for (int i = 0; i < buffer.getNumSamples(); ++i) sum += d[i] * d[i];
    return std::sqrt(sum / static_cast<float>(buffer.getNumSamples()));
  }

  float rmsDiff(const juce::AudioBuffer<float>& a,
                const juce::AudioBuffer<float>& b) {
    const int n = juce::jmin(a.getNumSamples(), b.getNumSamples());
    const int ch = juce::jmin(a.getNumChannels(), b.getNumChannels());
    if (n <= 0 || ch <= 0) return 0.0f;
    double sum = 0.0;
    for (int c = 0; c < ch; ++c) {
      const float* pa = a.getReadPointer(c);
      const float* pb = b.getReadPointer(c);
      for (int i = 0; i < n; ++i) {
        const double diff = pa[i] - pb[i];
        sum += diff * diff;
      }
    }
    return static_cast<float>(std::sqrt(sum / (n * ch)));
  }

  bool hasNaNOrInf(const juce::AudioBuffer<float>& buffer) {
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch) {
      const float* d = buffer.getReadPointer(ch);
      for (int i = 0; i < buffer.getNumSamples(); ++i)
        if (!std::isfinite(d[i])) return true;
    }
    return false;
  }
};
