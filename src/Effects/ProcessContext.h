#pragma once

#include <JuceHeader.h>

#include <array>

namespace VirtualLooper {

static constexpr int kMaxTracks = 5;
static constexpr double kMinTempoBPM = 40.0;
static constexpr double kLongestDelayNoteBeats = 2.0;   // 1/2 note = 2 beats
static constexpr double kMaxDelayStereoFactor = 1.5;    // R = L * (1 + stereo * 0.5)

/**
 * @brief Longest delay time (in seconds) needed to cover the slowest tempo,
 * longest synced note value, and maximum stereo offset (M18).
 * At 40 BPM: 1/2 note = 3.0 s; with 1.5x stereo offset = 4.5 s.
 */
constexpr double maxDelaySecondsForTempo(
    double minBpm = kMinTempoBPM,
    double longestNoteBeats = kLongestDelayNoteBeats,
    double stereoFactor = kMaxDelayStereoFactor) noexcept {
  return (60.0 / minBpm) * longestNoteBeats * stereoFactor;
}

/**
 * @brief Lightweight read-only view of a loop track used as a VoCoder carrier
 * (H14). Passed per audio block from AudioEngine via ProcessContext.
 */
struct CarrierView {
  const juce::AudioBuffer<float>* buffer = nullptr;
  int loopLengthInSamples = 0;
  int playPosition = 0;
  bool isPlaying = false;
};

/**
 * @brief Timing and routing context passed to effects on every block (H10, H12).
 */
struct ProcessContext {
  double sampleRate = 44100.0;
  double samplesPerBeat = 22050.0;
  double beatPosition = 0.0;
  int loopLengthInSamples = 0;  // 0 for input effects
  int loopPosition = 0;

  // Read-only view of the pre-rendered loop (already containing reverse and
  // stretch). ONLY BeatShift "Future" mode may read ahead from this buffer; it
  // must run first in the track effect chain (H10, H11).
  const juce::AudioBuffer<float>* preRenderedLoop = nullptr;

  // -1 for input effects, 0..4 for track effects.
  int trackIndex = -1;

  // Per-track carrier views for VoCoder (H14).
  std::array<CarrierView, kMaxTracks> carriers{};
};

/**
 * @brief Shared musical note division table for Delay and PanningDelay (A2).
 * Indices match assets/effects.json:
 *   0=Free, 1=1/2, 2=1/4, 3=1/8, 4=1/16, 5=1/32, 6=1/4T, 7=1/8T
 * Returns beats per delay repeat (0.0 for Free).
 */
inline double delaySyncBeats(int syncIndex) noexcept {
  switch (syncIndex) {
    case 1: return 2.0;           // 1/2
    case 2: return 1.0;           // 1/4
    case 3: return 0.5;           // 1/8
    case 4: return 0.25;          // 1/16
    case 5: return 0.125;         // 1/32
    case 6: return 2.0 / 3.0;     // 1/4T (quarter-note triplet)
    case 7: return 1.0 / 3.0;     // 1/8T (eighth-note triplet)
    default: return 0.0;          // Free
  }
}

/**
 * @brief Compute delay time in milliseconds from a Delay/PanningDelay sync
 * index, samplesPerBeat, and sampleRate. Falls back to freeTimeMs when Free or
 * timing values are invalid.
 */
inline double delaySyncMs(int syncIndex, double samplesPerBeat,
                          double sampleRate, double freeTimeMs) noexcept {
  const double beats = delaySyncBeats(syncIndex);
  if (beats <= 0.0 || samplesPerBeat <= 0.0 || sampleRate <= 0.0)
    return freeTimeMs;
  const double msPerBeat = (samplesPerBeat / sampleRate) * 1000.0;
  return msPerBeat * beats;
}

/**
 * @brief Shared musical note division table for Tremolo LFO sync (A2).
 * Indices match assets/effects.json:
 *   0=Free, 1=1/4, 2=1/8, 3=1/16, 4=1/8T, 5=1/16T
 * Returns beats per LFO cycle (0.0 for Free).
 */
inline double lfoSyncBeatsPerCycle(int syncIndex) noexcept {
  switch (syncIndex) {
    case 1: return 1.0;           // 1/4
    case 2: return 0.5;           // 1/8
    case 3: return 0.25;          // 1/16
    case 4: return 1.0 / 3.0;     // 1/8T
    case 5: return 1.0 / 6.0;     // 1/16T
    default: return 0.0;          // Free
  }
}

/**
 * @brief Shared musical note division table for Slicer step rate (A2).
 * Indices match assets/effects.json:
 *   0=1/4, 1=1/8, 2=1/16, 3=1/8T, 4=1/16T
 * Returns steps per beat.
 */
inline double slicerStepsPerBeat(int rateIndex) noexcept {
  switch (rateIndex) {
    case 0: return 1.0;  // 1/4
    case 1: return 2.0;  // 1/8
    case 2: return 4.0;  // 1/16
    case 3: return 3.0;  // 1/8T
    case 4: return 6.0;  // 1/16T
    default: return 4.0;
  }
}

}  // namespace VirtualLooper
