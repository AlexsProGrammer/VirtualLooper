/*
  ==============================================================================

    Transport.h
    Shared sample-accurate transport clock for VirtualLooper.

  ==============================================================================
*/

#pragma once

#include <cmath>
#include <cstdint>

class Transport {
 public:
  enum class Boundary : uint8_t {
    Beat = 0,
    Bar,
    Loop
  };

  void prepare(double newSampleRate, double newBpm, int newBeatsPerBar = 4) noexcept {
    sampleRate = (newSampleRate > 0.0) ? newSampleRate : 44100.0;
    setBpm(newBpm);
    beatsPerBar = (newBeatsPerBar > 0) ? newBeatsPerBar : 4;
  }

  void setBpm(double newBpm) noexcept {
    if (newBpm < 40.0) newBpm = 40.0;
    if (newBpm > 300.0) newBpm = 300.0;
    bpm = newBpm;
    samplesPerBeat = (60.0 / bpm) * sampleRate;
  }

  void setBeatsPerBar(int beats) noexcept {
    if (beats > 0) beatsPerBar = beats;
  }

  void setMasterLoopLengthSamples(int64_t samples) noexcept {
    masterLoopLengthSamples = (samples > 0) ? samples : 0;
  }

  void reset() noexcept {
    samplePosition = 0.0;
    running = false;
  }

  void start() noexcept { running = true; }
  void stop() noexcept { running = false; }
  bool isRunning() const noexcept { return running; }

  void advance(int numSamples) noexcept {
    if (numSamples > 0) {
      samplePosition += static_cast<double>(numSamples);
    }
  }

  double getSamplePosition() const noexcept { return samplePosition; }
  double getBpm() const noexcept { return bpm; }
  double getSampleRate() const noexcept { return sampleRate; }
  double getSamplesPerBeat() const noexcept { return samplesPerBeat; }
  int getBeatsPerBar() const noexcept { return beatsPerBar; }
  int64_t getMasterLoopLengthSamples() const noexcept {
    return masterLoopLengthSamples;
  }

  double getBeatPosition() const noexcept {
    return (samplesPerBeat > 0.0) ? (samplePosition / samplesPerBeat) : 0.0;
  }

  int getCurrentBeatInBar() const noexcept {
    const double totalBeats = std::floor(getBeatPosition());
    const int beatInBar =
        static_cast<int>(std::fmod(totalBeats, static_cast<double>(beatsPerBar)));
    return (beatInBar >= 0 ? beatInBar : beatInBar + beatsPerBar) + 1;
  }

  int getCurrentBar() const noexcept {
    const double totalBeats = std::floor(getBeatPosition());
    return static_cast<int>(std::floor(totalBeats / static_cast<double>(beatsPerBar))) + 1;
  }

  int64_t samplesUntilNext(Boundary boundary) const noexcept {
    if (samplesPerBeat <= 0.0) return 0;

    double period = samplesPerBeat;
    switch (boundary) {
      case Boundary::Beat:
        period = samplesPerBeat;
        break;
      case Boundary::Bar:
        period = samplesPerBeat * static_cast<double>(beatsPerBar);
        break;
      case Boundary::Loop:
        period = (masterLoopLengthSamples > 0)
                     ? static_cast<double>(masterLoopLengthSamples)
                     : (samplesPerBeat * static_cast<double>(beatsPerBar));
        break;
    }

    if (period <= 0.0) return 0;
    const double remainder = std::fmod(samplePosition, period);
    const double normalized = (remainder < 0.0) ? (remainder + period) : remainder;
    if (normalized < 1e-6) return 0;
    return static_cast<int64_t>(std::ceil(period - normalized));
  }

 private:
  double sampleRate = 44100.0;
  double bpm = 120.0;
  double samplesPerBeat = 22050.0;
  double samplePosition = 0.0;
  int beatsPerBar = 4;
  int64_t masterLoopLengthSamples = 0;
  bool running = false;
};
