/*
  ==============================================================================

    LoopTrackTests.h
    Created: 25 Jan 2026
    Author:  VirtualLooper Agent

  ==============================================================================
*/

#pragma once

#include "../TestSuite.h"
#include "../../LoopTrack.h"

class LoopTrackTests : public TestSuite
{
public:
    LoopTrackTests() : TestSuite("LoopTrack Tests")
    {
        registerTest("Initial State", [this]() { testInitialState(); });
        registerTest("Record State", [this]() { testRecordState(); });
        registerTest("Buffer Handling", [this]() { testBufferHandling(); });
    }

private:
    void testInitialState()
    {
        LoopTrack track(0);
        expectEquals(track.isRecording(), false, "Should not be recording initially");
        expectEquals(track.isPlaying(), false, "Should not be playing initially");
        expectEquals(track.hasContent(), false, "Should not have content initially");
        expectEquals(track.getVolume(), 0.8f, "Default volume should be 0.8");
    }

    void testRecordState()
    {
        LoopTrack track(0);
        track.prepareToPlay(512, 44100.0);
        
        bool started = track.startRecording(120, 44100.0);
        expectTrue(started, "Start recording should return true");
        expectTrue(track.isRecording(), "Should be recording after start");
        
        track.stopRecording();
        expectEquals(track.isRecording(), false, "Should stop recording");
        expectTrue(track.hasContent(), "Should have content after recording stop");
    }

    void testBufferHandling()
    {
        LoopTrack track(0);
        track.prepareToPlay(512, 44100.0);
        track.startRecording(120, 44100.0);
        
        // Simulate processing a block
        juce::AudioBuffer<float> input(2, 512);
        input.clear();
        track.processRecording(input, 512);
        
        expectTrue(track.getRecordingProgress() > 0.0f, "Recording progress should advance");
    }
};
