#include "PitchDetector.h"

#include <algorithm>
#include <cmath>

namespace VirtualLoopStationEffects {

PitchDetector::PitchDetector() {
  setFrequencyRange(60.0f, 1000.0f);  // Default vocal range
}

void PitchDetector::prepareToPlay(double rate, int maxBlockSize) {
  sampleRate = rate;

  // YIN needs a window large enough for the lowest frequency.
  // At 60Hz, period is ~735 samples at 44.1kHz.
  // We typically need 2x the period for reliable difference calculation.
  yinBufferSize =
      static_cast<int>(sampleRate / 30.0);  // Safe margin for low E2
  yinBuffer.resize(static_cast<size_t>(yinBufferSize));

  setFrequencyRange(60.0f, 1000.0f);
  reset();
}

void PitchDetector::setFrequencyRange(float minHz, float maxHz) {
  if (sampleRate > 0) {
    maxPolyPeriod = static_cast<int>(sampleRate / std::max(1.0f, minHz));
    minPolyPeriod = static_cast<int>(sampleRate / std::max(1.0f, maxHz));

    // Ensure within buffer bounds
    if (maxPolyPeriod >= yinBufferSize) maxPolyPeriod = yinBufferSize - 1;
  }
}

void PitchDetector::reset() {
  std::fill(yinBuffer.begin(), yinBuffer.end(), 0.0f);
}

float PitchDetector::detectPitch(const juce::AudioBuffer<float>& buffer) {
  if (buffer.getNumSamples() < 1) return 0.0f;

  // For simplicity, we assume the buffer provides enough data.
  // In a production looper, we might use a larger circular buffer to
  // feed the YIN analysis independently of block size.
  const float* data = buffer.getReadPointer(0);
  int bufferSize = buffer.getNumSamples();

  // 1. Difference function
  difference(data, bufferSize);

  // 2. Cumulative Mean Normalized Difference
  cumulativeMeanNormalizedDifference();

  // 3. Absolute threshold
  int tauEstimate = absoluteThreshold();

  if (tauEstimate != -1) {
    // 4. Parabolic Interpolation for fine-tuning
    float refinedTau = parabolicInterpolation(tauEstimate);

    if (refinedTau > 0) {
      return static_cast<float>(sampleRate / refinedTau);
    }
  }

  return 0.0f;
}

void PitchDetector::difference(const float* buffer, int bufferSize) {
  // d[tau] = sum_{j=1}^{W} (x[j] - x[j+tau])^2
  // We limit tau to maxPolyPeriod to cover our lowest frequency.

  int windowSize = bufferSize / 2;  // Analysis window
  if (windowSize < 1) return;

  for (int tau = 0; tau < maxPolyPeriod; ++tau) {
    float diff = 0.0f;
    for (int j = 0; j < windowSize; ++j) {
      if (j + tau < bufferSize) {
        float val = buffer[j] - buffer[j + tau];
        diff += val * val;
      }
    }
    yinBuffer[static_cast<size_t>(tau)] = diff;
  }
}

void PitchDetector::cumulativeMeanNormalizedDifference() {
  // d'[tau] = 1 if tau=0
  // d'[tau] = d[tau] / ((1/tau) * sum_{j=1}^{tau} d[j])

  yinBuffer[0] = 1.0f;
  float runningSum = 0.0f;

  for (int tau = 1; tau < maxPolyPeriod; ++tau) {
    runningSum += yinBuffer[static_cast<size_t>(tau)];
    if (runningSum > 0) {
      yinBuffer[static_cast<size_t>(tau)] *=
          (static_cast<float>(tau) / runningSum);
    } else {
      yinBuffer[static_cast<size_t>(tau)] = 1.0f;
    }
  }
}

int PitchDetector::absoluteThreshold() {
  // Find first tau that is below threshold AND is a local minimum
  for (int tau = minPolyPeriod; tau < maxPolyPeriod; ++tau) {
    if (yinBuffer[static_cast<size_t>(tau)] < threshold) {
      // Find local minimum
      while (tau + 1 < maxPolyPeriod &&
             yinBuffer[static_cast<size_t>(tau + 1)] <
                 yinBuffer[static_cast<size_t>(tau)]) {
        tau++;
      }
      return tau;
    }
  }

  // Fallback: global minimum in range
  int bestTau = -1;
  float minVal = 1.0f;
  for (int tau = minPolyPeriod; tau < maxPolyPeriod; ++tau) {
    if (yinBuffer[static_cast<size_t>(tau)] < minVal) {
      minVal = yinBuffer[static_cast<size_t>(tau)];
      bestTau = tau;
    }
  }

  if (minVal < 0.3f) return bestTau;  // Only return if reasonably confident

  return -1;
}

float PitchDetector::parabolicInterpolation(int tauEstimate) {
  if (tauEstimate <= 0 || tauEstimate >= maxPolyPeriod - 1)
    return static_cast<float>(tauEstimate);

  float s0 = yinBuffer[static_cast<size_t>(tauEstimate - 1)];
  float s1 = yinBuffer[static_cast<size_t>(tauEstimate)];
  float s2 = yinBuffer[static_cast<size_t>(tauEstimate + 1)];

  float denom = s2 - 2.0f * s1 + s0;
  if (std::abs(denom) < 1e-6f) return static_cast<float>(tauEstimate);

  return static_cast<float>(tauEstimate) + (s0 - s2) / (2.0f * denom);
}

}  // namespace VirtualLoopStationEffects
