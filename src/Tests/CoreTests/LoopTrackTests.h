/*
  ==============================================================================

    LoopTrackTests.h
    Created: 25 Jan 2026
    Author:  VirtualLooper Agent

  ==============================================================================
*/

#pragma once

#include <cmath>
#include <vector>

#include "../../LoopTrack.h"
#include "../Helpers/EngineRig.h"
#include "../TestSuite.h"

class LoopTrackTests : public TestSuite {
 public:
  LoopTrackTests() : TestSuite("LoopTrack Tests") {
    registerTest("Initial State", [this]() { testInitialState(); });
    registerTest("Record State", [this]() { testRecordState(); });
    registerTest("Buffer Handling", [this]() { testBufferHandling(); });
    registerTest("Loop Cycle Completion",
                 [this]() { testLoopCycleCompletion(); });
    registerTest("C8 Stereo Channel Sync",
                 [this]() { testStereoChannelSync(); });
    registerTest("C3 Fixed Loop Length On BPM Change",
                 [this]() { testFixedLoopLengthOnBpmChange(); });
    registerTest("C4 Sample Rate Change Preserves Loop",
                 [this]() { testSampleRateChangePreservesLoop(); });
    registerTest("C7 Overdub Position And Guards",
                 [this]() { testOverdubPositionAndGuards(); });
    registerTest("H5 Seamless Loop Boundary",
                 [this]() { testSeamlessLoopBoundary(); });
    registerTest("H7 Stop Playback Preserves Undo",
                 [this]() { testStopPlaybackPreservesUndo(); });
  }

 private:
  void testInitialState() {
    LoopTrack track(0);
    expectEquals(track.isRecording(), false,
                 "Should not be recording initially");
    expectEquals(track.isPlaying(), false, "Should not be playing initially");
    expectEquals(track.hasContent(), false,
                 "Should not have content initially");
    expectNear(track.getVolume(), 0.8, 1e-5, "Default volume should be 0.8");
  }

  void testRecordState() {
    LoopTrack track(0);
    track.prepareToPlay(512, 44100.0);

    bool started = track.startRecording(120, 44100.0);
    expectTrue(started, "Start recording should return true");
    expectTrue(track.isRecording(), "Should be recording after start");

    track.stopRecording();
    expectEquals(track.isRecording(), false, "Should stop recording");
    expectTrue(track.hasContent(), "Should have content after recording stop");
  }

  void testBufferHandling() {
    LoopTrack track(0);
    track.prepareToPlay(512, 44100.0);
    track.startRecording(120, 44100.0);

    // Simulate processing a block
    juce::AudioBuffer<float> input(2, 512);
    input.clear();
    track.processRecording(input, 512);

    expectTrue(track.getRecordingProgress() > 0.0f,
               "Recording progress should advance");
  }

  void testLoopCycleCompletion() {
    LoopTrack track(0);
    int bpm = 120;
    double sampleRate = 44100.0;
    track.prepareToPlay(512, sampleRate);
    track.setLoopLengthInBeats(
        4);  // 4 beats at 120bpm = 2 seconds = 88200 samples

    track.startRecording(bpm, sampleRate);

    // Calculate expected samples
    // 60/120 * 44100 * 4 = 88200 samples
    int expectedLength = 88200;

    // Process slightly more to trigger completion
    int blockSize = 512;
    int numBlocks = (expectedLength / blockSize) + 2;

    juce::AudioBuffer<float> input(2, blockSize);
    input.clear();

    for (int i = 0; i < numBlocks; ++i) {
      track.processRecording(input, blockSize);
    }

    expectTrue(track.isLoopFinished(),
               "Loop should be finished after recording full length");
    expectTrue(track.hasContent(), "Track should have content");
  }

  void testStereoChannelSync() {
    const double sampleRate = 44100.0;
    const int blockSizes[] = {64, 480, 512, 1024};
    const LoopTrack::PlaybackStretch stretches[] = {
        LoopTrack::PlaybackStretch::x1_8,   LoopTrack::PlaybackStretch::x1_4,
        LoopTrack::PlaybackStretch::x1_2,   LoopTrack::PlaybackStretch::Normal,
        LoopTrack::PlaybackStretch::x2,     LoopTrack::PlaybackStretch::x4,
        LoopTrack::PlaybackStretch::x8};

    LoopTrack track(0);
    track.prepareToPlay(512, sampleRate);
    track.setLoopLengthInBeats(1);  // 22050 samples at 120 BPM
    track.startRecording(120, sampleRate);

    const int len = track.getLengthInSamples();
    juce::AudioBuffer<float> input(2, len);
    input.clear();
    input.setSample(0, 1000, 1.0f);
    input.setSample(1, 1000, 1.0f);
    track.processRecording(input, len);
    track.stopRecording();
    track.startPlayback();

    for (int bs : blockSizes) {
      juce::AudioBuffer<float> out(2, bs);
      for (bool forward : {true, false}) {
        track.setPlaybackDirection(forward);
        for (auto stretch : stretches) {
          track.setPlaybackStretch(stretch);
          track.setPlayPosition(900);
          track.getPlaybackSegment(out, bs);

          bool identical = true;
          for (int i = 0; i < bs; ++i) {
            if (out.getSample(0, i) != out.getSample(1, i)) {
              identical = false;
              break;
            }
          }
          expectTrue(identical,
                     "L and R channels must match for block size " +
                         juce::String(bs));
        }
      }
    }
  }

  void testFixedLoopLengthOnBpmChange() {
    const double sampleRate = 44100.0;
    LoopTrack track(0);
    track.prepareToPlay(512, sampleRate);
    track.setLoopLengthInBeats(1);
    track.startRecording(120, sampleRate);

    const int originalLength = track.getLengthInSamples();
    juce::AudioBuffer<float> input(2, originalLength);
    for (int i = 0; i < originalLength; ++i) {
      const float s = 0.5f * std::sin(2.0f * juce::MathConstants<float>::pi *
                                      440.0f * i /
                                      static_cast<float>(sampleRate));
      input.setSample(0, i, s);
      input.setSample(1, i, s);
    }
    track.processRecording(input, originalLength);
    track.stopRecording();

    std::vector<float> originalLeft(originalLength);
    std::memcpy(originalLeft.data(), track.getLoopBuffer().getReadPointer(0),
                sizeof(float) * originalLength);

    expectEquals(track.getRecordedBPM(), 120,
                 "Recorded BPM should be preserved");

    // Refuse re-recording over existing content
    expectEquals(track.startRecording(150, sampleRate), false,
                 "startRecording must refuse track with existing content");

    // Change BPM and beat count — existing loop must stay bit-identical
    track.updateBPM(150, sampleRate);
    track.setLoopLengthInBeats(8);
    expectEquals(track.getLengthInSamples(), originalLength,
                 "Loop length must not change at 150 BPM");
    expectEquals(track.getRecordedBPM(), 120,
                 "Recorded BPM must stay 120 after BPM change");

    track.updateBPM(90, sampleRate);
    expectEquals(track.getLengthInSamples(), originalLength,
                 "Loop length must not change at 90 BPM");

    bool bitIdentical = true;
    const float* currentLeft = track.getLoopBuffer().getReadPointer(0);
    for (int i = 0; i < originalLength; ++i) {
      if (currentLeft[i] != originalLeft[i]) {
        bitIdentical = false;
        break;
      }
    }
    expectTrue(bitIdentical,
               "Audio samples must stay bit-identical after BPM changes");

    // Undo still works after BPM change
    track.startPlayback();
    track.setPlayPosition(500);
    expectTrue(track.startOverdubbing(), "Overdub should succeed");
    juce::AudioBuffer<float> dub(2, 64);
    dub.clear();
    dub.setSample(0, 0, 0.25f);
    dub.setSample(1, 0, 0.25f);
    track.processRecording(dub, 64);
    track.stopOverdubbing();
    expectTrue(track.undoLastOverdub(), "Undo should work after BPM change");
    expectNear(track.getLoopBuffer().getSample(0, 500), originalLeft[500],
               1e-6, "Undo must restore original sample after BPM change");
  }

  void testSampleRateChangePreservesLoop() {
    const double initialRate = 44100.0;
    const double freqHz = 440.0;
    LoopTrack track(0);
    track.prepareToPlay(512, initialRate);
    track.setLoopLengthInBeats(1);  // 0.5 s at 120 BPM
    track.startRecording(120, initialRate);

    const int initialLen = track.getLengthInSamples();
    const double expectedDurationSec =
        static_cast<double>(initialLen) / initialRate;

    juce::AudioBuffer<float> input(2, initialLen);
    auto sineGen = EngineTestSignals::sine(freqHz, initialRate, 0.5f);
    for (int i = 0; i < initialLen; ++i) {
      const float s = sineGen(i);
      input.setSample(0, i, s);
      input.setSample(1, i, s);
    }
    track.processRecording(input, initialLen);
    track.stopRecording();

    std::vector<float> originalLeft(initialLen);
    std::memcpy(originalLeft.data(), track.getLoopBuffer().getReadPointer(0),
                sizeof(float) * initialLen);

    const double rates[] = {48000.0, 96000.0, 44100.0};
    for (double rate : rates) {
      track.prepareToPlay(512, rate);
      expectTrue(track.hasContent(),
                 "Track must keep content after rate switch to " +
                     juce::String(rate));

      const double actualDurationSec =
          static_cast<double>(track.getLengthInSamples()) / rate;
      expectNear(actualDurationSec, expectedDurationSec, 0.001,
                 "Loop duration in seconds must stay constant at " +
                     juce::String(rate));

      const double measuredFreq = EngineTestMeasure::strongestFrequency(
          track.getLoopBuffer(), 0, rate, 256, 4096);
      expectNear(measuredFreq, freqHz, rate / 4096.0 * 1.5,
                 "Tone frequency must stay preserved at " +
                     juce::String(rate));
    }

    // Returning to 44.1 kHz restores the original snapshot bit-identically
    expectEquals(track.getLengthInSamples(), initialLen,
                 "Length must match original when returning to 44.1 kHz");
    bool exactMatch = true;
    const float* restoredLeft = track.getLoopBuffer().getReadPointer(0);
    for (int i = 0; i < initialLen; ++i) {
      if (restoredLeft[i] != originalLeft[i]) {
        exactMatch = false;
        break;
      }
    }
    expectTrue(exactMatch,
               "Returning to original sample rate must restore original audio");
  }

  void testOverdubPositionAndGuards() {
    const double sampleRate = 44100.0;
    LoopTrack track(0);
    track.prepareToPlay(512, sampleRate);
    track.setLoopLengthInBeats(1);
    track.startRecording(120, sampleRate);

    const int len = track.getLengthInSamples();
    juce::AudioBuffer<float> silence(2, len);
    silence.clear();
    track.processRecording(silence, len);
    track.stopRecording();
    track.startPlayback();

    // Blocked when reversed
    track.setPlaybackDirection(false);
    expectEquals(track.startOverdubbing(), false,
                 "Overdub must be blocked on reversed track");
    track.setPlaybackDirection(true);

    // Blocked when time-stretched
    track.setPlaybackStretch(LoopTrack::PlaybackStretch::x2);
    expectEquals(track.startOverdubbing(), false,
                 "Overdub must be blocked on stretched track");
    track.setPlaybackStretch(LoopTrack::PlaybackStretch::Normal);

    // Three overdubs at distinct playhead positions
    const int positions[] = {1000, 5000, 12345};
    juce::AudioBuffer<float> impulse(2, 16);
    impulse.clear();
    impulse.setSample(0, 0, 0.75f);
    impulse.setSample(1, 0, 0.75f);

    for (int pos : positions) {
      track.setPlayPosition(pos);
      expectTrue(track.startOverdubbing(), "Overdub should start");
      track.processRecording(impulse, 16);
      track.stopOverdubbing();

      expectNear(track.getLoopBuffer().getSample(0, pos), 0.75, 1e-6,
                 "Overdub impulse must land at exact playhead sample " +
                     juce::String(pos));
    }
  }

  void testSeamlessLoopBoundary() {
    const double sampleRate = 44100.0;

    // 1. Constant signal
    {
      LoopTrack track(0);
      track.prepareToPlay(512, sampleRate);
      track.setLoopLengthInBeats(1);
      track.startRecording(120, sampleRate);
      const int len = track.getLengthInSamples();
      juce::AudioBuffer<float> input(2, len);
      for (int i = 0; i < len; ++i) {
        input.setSample(0, i, 0.5f);
        input.setSample(1, i, 0.5f);
      }
      track.processRecording(input, len);
      track.stopRecording();

      const float* data = track.getLoopBuffer().getReadPointer(0);
      const float seamJump = std::abs(data[0] - data[len - 1]);
      const float maxInternal =
          EngineTestMeasure::maxJump(track.getLoopBuffer(), 0, 0, len);
      expectTrue(seamJump <= maxInternal + 1e-5f,
                 "Constant signal seam jump must not exceed max internal jump");
    }

    // 2. Sine tone (non-integer number of cycles in loop)
    {
      LoopTrack track(0);
      track.prepareToPlay(512, sampleRate);
      track.setLoopLengthInBeats(1);
      track.startRecording(120, sampleRate);
      const int len = track.getLengthInSamples();
      auto sineGen = EngineTestSignals::sine(443.0, sampleRate, 0.8f);
      juce::AudioBuffer<float> input(2, len);
      for (int i = 0; i < len; ++i) {
        const float s = sineGen(i);
        input.setSample(0, i, s);
        input.setSample(1, i, s);
      }
      track.processRecording(input, len);
      track.stopRecording();

      const float* data = track.getLoopBuffer().getReadPointer(0);
      const float seamJump = std::abs(data[0] - data[len - 1]);
      const float maxInternal =
          EngineTestMeasure::maxJump(track.getLoopBuffer(), 0, 0, len);
      expectTrue(seamJump <= maxInternal + 1e-5f,
                 "Sine seam jump must not exceed max internal jump");

      // Completing loop cycle again (e.g. after overdub) must not re-fade
      const float beforeSample = track.getLoopBuffer().getSample(0, 10);
      track.completeLoopCycle();
      const float afterSample = track.getLoopBuffer().getSample(0, 10);
      expectNear(afterSample, beforeSample, 1e-6,
                 "Seam fade must only be applied once");
    }
  }

  void testStopPlaybackPreservesUndo() {
    const double sampleRate = 44100.0;
    LoopTrack track(0);
    track.prepareToPlay(512, sampleRate);
    track.setLoopLengthInBeats(1);
    track.startRecording(120, sampleRate);

    const int len = track.getLengthInSamples();
    juce::AudioBuffer<float> input(2, len);
    input.clear();
    input.setSample(0, 2000, 0.5f);
    input.setSample(1, 2000, 0.5f);
    track.processRecording(input, len);
    track.stopRecording();

    // Start playback, overdub at sample 2000, then call stopPlayback() first
    track.startPlayback();
    track.setPlayPosition(2000);
    expectTrue(track.startOverdubbing(), "Overdub should start");
    juce::AudioBuffer<float> dub(2, 64);
    dub.clear();
    dub.setSample(0, 0, 0.4f);
    dub.setSample(1, 0, 0.4f);
    track.processRecording(dub, 64);

    track.stopPlayback();
    track.stopRecording();

    expectTrue(track.canUndo(),
               "Undo must be available after global stop during overdub");
    expectTrue(track.undoLastOverdub(), "Undo should succeed");
    expectNear(track.getLoopBuffer().getSample(0, 2000), 0.5, 1e-6,
               "Undo must restore original sample");
  }
};
