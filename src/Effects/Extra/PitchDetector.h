#pragma once

#include <JuceHeader.h>

#include <vector>

namespace VirtualLoopStationEffects {

/**
 * @brief Pitch Detection using the YIN algorithm.
 *
 * Provides real-time fundamental frequency (f0) estimation for monophonic audio
 * signals. Optimized for vocal processing with low latency and stability
 * checks.
 */
class PitchDetector {
 public:
  PitchDetector();
  ~PitchDetector() = default;

  /**
   * @brief Initializes the detector with sample rate and buffer sizes.
   */
  void prepareToPlay(double sampleRate, int maxBlockSize);

  /**
   * @brief Detects the fundamental frequency (f0) in an audio buffer.
   *
   * @param buffer Input audio buffer (mono).
   * @return Detected frequency in Hz, or 0.0 if no reliable pitch is found.
   */
  float detectPitch(const juce::AudioBuffer<float>& buffer);

  /**
   * @brief Sets the absolute threshold for YIN detection.
   * Lower values (e.g., 0.1) result in more "hard" snaps but potentially more
   * errors.
   */
  void setThreshold(float newThreshold) { threshold = newThreshold; }

  /**
   * @brief Sets the minimum and maximum expected frequencies.
   */
  void setFrequencyRange(float minHz, float maxHz);

  /**
   * @brief Resets the internal detector state.
   */
  void reset();

 private:
  // YIN steps
  void difference(const float* buffer, int bufferSize);
  void cumulativeMeanNormalizedDifference();
  int absoluteThreshold();
  float parabolicInterpolation(int tauEstimate);

  double sampleRate = 44100.0;
  float threshold = 0.15f;

  int minPolyPeriod = 0;
  int maxPolyPeriod = 0;

  // Working buffers
  std::vector<float> yinBuffer;
  int yinBufferSize = 0;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PitchDetector)
};

}  // namespace VirtualLoopStationEffects
