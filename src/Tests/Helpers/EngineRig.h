/*
  ==============================================================================

    EngineRig.h
    Helper harness for deterministic, headless AudioEngine tests.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

#include "../../AudioEngine.h"

namespace EngineTestSignals {

inline std::function<float(juce::int64)> impulse(juce::int64 atSample = 0,
                                                 float amplitude = 1.0f) {
  return [atSample, amplitude](juce::int64 n) {
    return n == atSample ? amplitude : 0.0f;
  };
}

inline std::function<float(juce::int64)> constant(float value) {
  return [value](juce::int64) { return value; };
}

inline std::function<float(juce::int64)> sine(double frequencyHz,
                                              double sampleRate,
                                              float amplitude = 1.0f) {
  const double twoPiOverSr =
      juce::MathConstants<double>::twoPi / sampleRate;
  return [frequencyHz, twoPiOverSr, amplitude](juce::int64 n) {
    return amplitude * static_cast<float>(std::sin(twoPiOverSr * frequencyHz *
                                                   static_cast<double>(n)));
  };
}

inline std::function<float(juce::int64)> sweep(double startFreqHz,
                                               double endFreqHz,
                                               double durationSeconds,
                                               double sampleRate,
                                               float amplitude = 1.0f) {
  const double k = (endFreqHz - startFreqHz) / durationSeconds;
  return [startFreqHz, k, sampleRate, amplitude](juce::int64 n) {
    const double t = static_cast<double>(n) / sampleRate;
    const double phase = juce::MathConstants<double>::twoPi *
                         (startFreqHz * t + 0.5 * k * t * t);
    return amplitude * static_cast<float>(std::sin(phase));
  };
}

}  // namespace EngineTestSignals

namespace EngineTestMeasure {

inline int firstSampleAbove(const juce::AudioBuffer<float>& buffer, int channel,
                            float threshold) {
  const int numSamples = buffer.getNumSamples();
  if (channel < 0 || channel >= buffer.getNumChannels()) return -1;
  const float* data = buffer.getReadPointer(channel);
  for (int i = 0; i < numSamples; ++i) {
    if (std::abs(data[i]) > threshold) return i;
  }
  return -1;
}

inline float rms(const juce::AudioBuffer<float>& buffer, int channel,
                 int startSample = 0, int numSamples = -1) {
  if (channel < 0 || channel >= buffer.getNumChannels()) return 0.0f;
  const int total = buffer.getNumSamples();
  const int start = juce::jlimit(0, total, startSample);
  const int count =
      numSamples < 0 ? (total - start) : juce::jlimit(0, total - start, numSamples);
  if (count <= 0) return 0.0f;

  const float* data = buffer.getReadPointer(channel);
  double sumSq = 0.0;
  for (int i = start; i < start + count; ++i) {
    const double s = static_cast<double>(data[i]);
    sumSq += s * s;
  }
  return static_cast<float>(std::sqrt(sumSq / static_cast<double>(count)));
}

inline float maxJump(const juce::AudioBuffer<float>& buffer, int channel,
                     int startSample = 0, int numSamples = -1) {
  if (channel < 0 || channel >= buffer.getNumChannels()) return 0.0f;
  const int total = buffer.getNumSamples();
  const int start = juce::jlimit(0, total, startSample);
  const int count =
      numSamples < 0 ? (total - start) : juce::jlimit(0, total - start, numSamples);
  if (count < 2) return 0.0f;

  const float* data = buffer.getReadPointer(channel);
  float largest = 0.0f;
  for (int i = start + 1; i < start + count; ++i) {
    largest = std::max(largest, std::abs(data[i] - data[i - 1]));
  }
  return largest;
}

// Estimates the strongest frequency in Hz using a DFT scan over the buffer
// (suitable for short deterministic test buffers without FFT size restrictions).
inline double strongestFrequency(const juce::AudioBuffer<float>& buffer,
                                 int channel, double sampleRate,
                                 int startSample = 0, int numSamples = -1) {
  if (channel < 0 || channel >= buffer.getNumChannels()) return 0.0;
  const int total = buffer.getNumSamples();
  const int start = juce::jlimit(0, total, startSample);
  const int n =
      numSamples < 0 ? (total - start) : juce::jlimit(0, total - start, numSamples);
  if (n < 4) return 0.0;

  const float* data = buffer.getReadPointer(channel);
  const int halfN = n / 2;
  int bestBin = 0;
  double bestMagSq = -1.0;

  for (int k = 1; k < halfN; ++k) {
    double re = 0.0;
    double im = 0.0;
    const double angleStep =
        juce::MathConstants<double>::twoPi * static_cast<double>(k) /
        static_cast<double>(n);
    for (int i = 0; i < n; ++i) {
      const double angle = angleStep * static_cast<double>(i);
      const double sample = static_cast<double>(data[start + i]);
      re += sample * std::cos(angle);
      im -= sample * std::sin(angle);
    }
    const double magSq = re * re + im * im;
    if (magSq > bestMagSq) {
      bestMagSq = magSq;
      bestBin = k;
    }
  }

  return static_cast<double>(bestBin) * sampleRate / static_cast<double>(n);
}

}  // namespace EngineTestMeasure

struct EngineRig {
  AudioEngine engine;
  juce::AudioBuffer<float> block;
  double sampleRate = 44100.0;
  int blockSize = 512;
  juce::int64 time = 0;

  EngineRig(double sr = 44100.0, int bs = 512, int bpm = 120)
      : block(2, bs), sampleRate(sr), blockSize(bs) {
    engine.setBPM(bpm);
    engine.prepareToPlay(sampleRate, blockSize);
  }

  // Runs one audio callback. `input` returns the sample for an absolute time.
  juce::AudioBuffer<float>& run(
      const std::function<float(juce::int64)>& input) {
    block.setSize(2, blockSize, false, false, true);
    for (int i = 0; i < blockSize; ++i) {
      const float sample = input ? input(time + i) : 0.0f;
      block.setSample(0, i, sample);
      block.setSample(1, i, sample);
    }

    juce::AudioSourceChannelInfo info(&block, 0, blockSize);
    engine.getNextAudioBlock(info);
    time += blockSize;
    return block;
  }

  // Records a complete loop of `beats` beats on `track`.
  void recordLoop(int track, const std::function<float(juce::int64)>& input,
                  int beats = 4) {
    engine.setTrackLoopLength(track, beats);
    engine.startRecording(track);

    const double samplesPerBeat = sampleRate * (60.0 / engine.getBPM());
    const juce::int64 targetSamples =
        static_cast<juce::int64>(std::ceil(samplesPerBeat * beats));
    juce::int64 processed = 0;

    while (processed < targetSamples && engine.isTrackRecording(track)) {
      run(input);
      processed += blockSize;
    }

    if (engine.isTrackRecording(track)) engine.stopRecording(track);
  }

  // Renders `numSamples` of audio into a contiguous stereo buffer.
  juce::AudioBuffer<float> runSamples(
      int numSamples, const std::function<float(juce::int64)>& input) {
    juce::AudioBuffer<float> out(2, numSamples);
    out.clear();
    int written = 0;
    while (written < numSamples) {
      auto& b = run(input);
      const int toCopy = std::min(blockSize, numSamples - written);
      out.copyFrom(0, written, b, 0, 0, toCopy);
      out.copyFrom(1, written, b, 1, 0, toCopy);
      written += toCopy;
    }
    return out;
  }
};
