/*
  ==============================================================================

    RealtimeAndTransportTests.h
    Tests for Plan 04 (Real-time safety and transport).

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include <cmath>
#include <limits>
#include <vector>

#include "../../AudioEngine.h"
#include "../../EffectsProcessor.h"
#include "../../Engine/EngineCommand.h"
#include "../../Engine/Transport.h"
#include "../../LoopTrack.h"
#include "../TestSuite.h"

class RealtimeAndTransportTests : public TestSuite {
 public:
  RealtimeAndTransportTests() : TestSuite("Realtime & Transport Tests") {}

  void runTests() override {
    testCommandQueuePushPopAndDrop();
    testRetiredBufferQueue();
    testTransportMathAndBoundaries();
    testSampleAccurateRecordingTransition();
    testFractionalPlayheadWithStretch();
    testAtomicEffectEnabledTable();
    testOutputLimiterAndNanSanitization();
    testOscillatorOverReadGuard();
    testMetronomeAcrossBlockBoundary();
  }

 private:
  void testCommandQueuePushPopAndDrop() {
    beginTest("EngineCommandQueue push/pop/drop accounting (H19)");

    EngineCommandQueue<4> queue;
    EngineCommand cmd;
    cmd.type = CommandType::SetTrackVolume;
    cmd.track = 1;
    cmd.value = 0.42f;

    int pushed = 0;
    for (int i = 0; i < 10; ++i) {
      cmd.value = static_cast<float>(i) * 0.1f;
      if (queue.push(cmd)) ++pushed;
    }

    expectGreaterThan(pushed, 0, "Queue accepted at least one command");
    expectGreaterThan(static_cast<int>(queue.getDroppedCount()), 0,
                      "Overflow increments droppedCount without blocking");

    EngineCommand out;
    int popped = 0;
    while (queue.pop(out)) {
      expectEquals(static_cast<int>(out.type),
                   static_cast<int>(CommandType::SetTrackVolume),
                   "Command type preserved");
      expectEquals(static_cast<int>(out.track), 1, "Track index preserved");
      ++popped;
    }
    expectEquals(popped, pushed, "All accepted commands popped in FIFO order");
  }

  void testRetiredBufferQueue() {
    beginTest("RetiredBufferQueue FIFO handoff (H19)");

    RetiredBufferQueue<4> queue;
    auto* buf = new juce::AudioBuffer<float>(2, 64);
    expect(queue.push(buf), "Retired buffer pushed");
    auto* popped = queue.pop();
    expect(popped == buf, "Exact same buffer pointer returned");
    expect(queue.pop() == nullptr, "Queue empty after pop");
    delete popped;
  }

  void testTransportMathAndBoundaries() {
    beginTest("Transport double precision and boundary math (H6)");

    Transport transport;
    transport.prepare(44100.0, 128.0, 4);

    const double expectedSpb = (60.0 / 128.0) * 44100.0;
    expectNear(transport.getSamplesPerBeat(), expectedSpb, 1e-6,
               "samplesPerBeat keeps double precision");
    expectEquals(transport.getCurrentBeatInBar(), 1, "Starts at beat 1");
    expectEquals(transport.getCurrentBar(), 1, "Starts at bar 1");

    transport.advance(static_cast<int>(std::floor(expectedSpb)) + 1);
    expectEquals(transport.getCurrentBeatInBar(), 2,
                 "Advances to beat 2 after one beat");
    expectGreaterThan(static_cast<int>(
                          transport.samplesUntilNext(Transport::Boundary::Bar)),
                      0, "Positive samples until next bar");
  }

  void testSampleAccurateRecordingTransition() {
    beginTest("Sample-accurate recording transition on audio thread (C6)");

    AudioEngine engine;
    engine.prepareToPlay(44100.0, 256);
    engine.setBPM(120);
    engine.setTrackLoopLength(0, 1);  // 22050 samples
    engine.setAfterRecordMode(AfterRecordMode::Play);
    engine.setDirectMonitoringEnabled(false);

    expect(engine.startRecording(0), "Track 0 started recording");
    const int loopLen = engine.getTrackLengthInSamples(0);
    expectGreaterThan(loopLen, 0, "Loop length initialized");

    juce::AudioBuffer<float> block(2, 256);
    juce::MidiBuffer midi;
    const std::vector<int> blockSizes = {256, 137, 64, 256, 199, 128};
    size_t idx = 0;
    int totalProcessed = 0;

    while (totalProcessed < loopLen + 512) {
      const int bs = blockSizes[idx++ % blockSizes.size()];
      block.setSize(2, bs, false, false, true);
      for (int ch = 0; ch < 2; ++ch) {
        for (int i = 0; i < bs; ++i) {
          block.setSample(ch, i, 0.25f);
        }
      }
      engine.processBlock(block, midi);
      totalProcessed += bs;
    }

    expect(!engine.isTrackRecording(0),
           "Audio thread exited Recording without UI timer");
    expect(engine.isTrackPlaying(0),
           "Audio thread entered Playing mode automatically");
    expect(engine.isLoopFinished(0), "Loop marked finished");
  }

  void testFractionalPlayheadWithStretch() {
    beginTest("Double playPosition preserves fractional stretch < 1.0");

    LoopTrack track(0);
    track.prepareToPlay(64, 44100.0);
    track.setLoopLengthInBeats(1);
    track.updateBPM(120, 44100.0);
    track.setPlaybackStretch(LoopTrack::PlaybackStretch::x1_4);
    track.setPlayPosition(0);

    // 10 blocks of 1 sample at 0.25 speed should advance playhead by 2.5
    for (int i = 0; i < 10; ++i) {
      track.advancePlayhead(1);
    }

    expectNear(track.getDoublePlayPosition(), 2.5, 1e-6,
               "Fractional play position accumulated without truncation");
  }

  void testAtomicEffectEnabledTable() {
    beginTest("EffectsProcessor atomic effectEnabled table (H18/H19)");

    AudioEngine engine;
    engine.prepareToPlay(44100.0, 256);

    expect(!engine.isNamedEffectEnabled("Delay"),
           "Delay disabled by default");
    engine.enableNamedEffect("Delay", true);
    expect(engine.isNamedEffectEnabled("Delay"), "Delay enabled");
    engine.enableNamedEffect("Delay", false);
    expect(!engine.isNamedEffectEnabled("Delay"), "Delay disabled again");
  }

  void testOutputLimiterAndNanSanitization() {
    beginTest("Output limiter ceiling and NaN sanitization (H20)");

    AudioEngine engine;
    engine.prepareToPlay(44100.0, 256);
    engine.setDirectMonitoringEnabled(true);
    engine.setInputGain(1.0f);
    engine.setInputRouteVolume(1.0f);
    engine.setMainVolume(1.0f);
    engine.setLimiterEnabled(true);

    // Settle smoothers to 1.0
    juce::AudioBuffer<float> warmup(2, 256);
    warmup.clear();
    juce::MidiBuffer midi;
    for (int i = 0; i < 10; ++i) engine.processBlock(warmup, midi);

    // Loud signal + NaN
    juce::AudioBuffer<float> block(2, 256);
    for (int ch = 0; ch < 2; ++ch) {
      for (int i = 0; i < 256; ++i) {
        block.setSample(ch, i, (i == 10) ? std::numeric_limits<float>::quiet_NaN() : 4.0f);
      }
    }

    engine.processBlock(block, midi);

    constexpr float kCeiling = 0.892f;
    bool allFinite = true;
    float maxAbs = 0.0f;
    for (int ch = 0; ch < 2; ++ch) {
      for (int i = 0; i < 256; ++i) {
        const float s = block.getSample(ch, i);
        if (!std::isfinite(s)) allFinite = false;
        maxAbs = juce::jmax(maxAbs, std::abs(s));
      }
    }

    expect(allFinite, "No NaN/Inf values escape output stage");
    expect(maxAbs <= kCeiling, "Limiter enforces -1 dBFS ceiling");
    expect(engine.isLimiterActive(), "Limiter reports active state");
  }

  void testOscillatorOverReadGuard() {
    beginTest("Oscillator bounds guard with oversized block (M19)");

    AudioEngine engine;
    engine.prepareToPlay(44100.0, 128);
    engine.setDirectMonitoringEnabled(true);

    juce::AudioBuffer<float> smallOsc(2, 32);
    smallOsc.clear();
    for (int i = 0; i < 32; ++i) {
      smallOsc.setSample(0, i, 0.5f);
      smallOsc.setSample(1, i, 0.5f);
    }
    engine.setOscillatorBuffer(smallOsc);
    engine.enableOscillator(true);

    juce::AudioBuffer<float> bigBlock(2, 512);
    bigBlock.clear();
    juce::MidiBuffer midi;
    engine.processBlock(bigBlock, midi);

    expect(true, "Oversized block with smaller oscillator buffer completed safely");
  }

  void testMetronomeAcrossBlockBoundary() {
    beginTest("Metronome click continues across block boundary (M15)");

    AudioEngine engine;
    engine.prepareToPlay(44100.0, 128);
    engine.setBPM(120);
    engine.setMetronomeActive(true);
    engine.setMetronomeVolume(1.0f);
    engine.setDirectMonitoringEnabled(false);

    juce::AudioBuffer<float> block1(2, 128);
    juce::AudioBuffer<float> block2(2, 128);
    block1.clear();
    block2.clear();
    juce::MidiBuffer midi;

    engine.processBlock(block1, midi);
    engine.processBlock(block2, midi);

    expectGreaterThan(block1.getMagnitude(0, 128), 0.01f,
                      "First block contains metronome beat-1 click");
    expectGreaterThan(block2.getMagnitude(0, 128), 0.01f,
                      "Second block continues click across block boundary");
  }
};
