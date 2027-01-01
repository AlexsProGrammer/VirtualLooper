/*
  ==============================================================================

    LoopTrackTests.h
    Created: 25 Jan 2026
    Author:  VirtualLooper Agent

  ==============================================================================
*/

#pragma once

#include "../../LoopTrack.h"
#include "../TestSuite.h"

class LoopTrackTests : public TestSuite {
 public:
  LoopTrackTests() : TestSuite("LoopTrack Tests") {
    registerTest("Initial State", [this]() { testInitialState(); });
    registerTest("Record State", [this]() { testRecordState(); });
    registerTest("Buffer Handling", [this]() { testBufferHandling(); });
    registerTest("Loop Cycle Completion",
                 [this]() { testLoopCycleCompletion(); });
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
};
