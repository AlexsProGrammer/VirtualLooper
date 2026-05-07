/*
  ==============================================================================

    AudioEngineTests.h
    Created: 25 Jan 2026
    Author:  VirtualLooper Agent

  ==============================================================================
*/

#pragma once

#include "../TestSuite.h"
#include "../../AudioEngine.h"

class AudioEngineTests : public TestSuite
{
public:
    AudioEngineTests() : TestSuite("AudioEngine Tests")
    {
        registerTest("Track Management", [this]() { testTrackManagement(); });
    }

private:
    void testTrackManagement()
    {
        AudioEngine engine;
        // Basic check that we can set volume without crashing
        engine.setMainVolume(0.5f);
        expectEquals(engine.getMainVolume(), 0.5f, "Main volume should be set correctly");
        
        // Check BPM limits
        engine.setBPM(60);
        expectEquals(engine.getBPM(), 60, "BPM should be set to 60");
    }
};
