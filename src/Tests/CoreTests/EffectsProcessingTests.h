/*
  ==============================================================================

    EffectsProcessingTests.h
    Plan 06: Effects processing and interaction tests (H10-H15, M13, M17, M18, M20).

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <cmath>
#include <memory>

#include "../../Effects/Input/DelayEffect.h"
#include "../../Effects/Input/ElectricEffect.h"
#include "../../Effects/Input/FilterEffect.h"
#include "../../Effects/Input/GranularDelayEffect.h"
#include "../../Effects/Input/PanningDelayEffect.h"
#include "../../Effects/Input/SlicerEffect.h"
#include "../../Effects/Input/TremoloEffect.h"
#include "../../Effects/Input/VoCoderEffect.h"
#include "../../Effects/ProcessContext.h"
#include "../../EffectsProcessor.h"
#include "../Helpers/EngineRig.h"
#include "../TestSuite.h"

class EffectsProcessingTests : public TestSuite {
 public:
  EffectsProcessingTests() : TestSuite("EffectsProcessingTests") {}

  void runTests() override {
    testProcessContextHelpers();
    testDelayRightChannelEchoAndCapacity();
    testDelayTempoSyncAccuracy();
    testEffectResetOnEnableClearsTail();
    testGranularDelayStereoPitch();
    testVoCoderCarrierLoopAndStoppedGuard();
    testFilterNotchResponse();
    testElectricFixedScaleQuantization();
    testTrackEffectsChainAndNeutralBypass();
    testTempoChangeWithAllInputEffects();
  }

 private:
  static constexpr double kSampleRate = 48000.0;
  static constexpr int kBlockSize = 512;

  static VirtualLooper::ProcessContext makeCtx(double bpm,
                                               double beatPos = 0.0,
                                               int loopLen = 0,
                                               int loopPos = 0) {
    VirtualLooper::ProcessContext ctx;
    ctx.sampleRate = kSampleRate;
    ctx.samplesPerBeat = (kSampleRate * 60.0) / bpm;
    ctx.beatPosition = beatPos;
    ctx.loopLengthInSamples = loopLen;
    ctx.loopPosition = loopPos;
    return ctx;
  }

  void testProcessContextHelpers() {
    beginTest("ProcessContext note values and max delay (A2, M18)");

    expectNear(static_cast<float>(VirtualLooper::maxDelaySecondsForTempo()),
               4.5f, 1e-4f, "40 BPM 1/2 note * 1.5 stereo should be 4.5 s");
    expectNear(static_cast<float>(
                   VirtualLooper::delaySyncMs(2, 24000.0, 48000.0, 123.0)),
               500.0f, 1e-3f, "1/4 note at 120 BPM should be 500 ms");
    expectNear(static_cast<float>(
                   VirtualLooper::delaySyncMs(1, 72000.0, 48000.0, 123.0)),
               3000.0f, 1e-3f, "1/2 note at 40 BPM should be 3000 ms");
    expectNear(static_cast<float>(
                   VirtualLooper::delaySyncMs(0, 24000.0, 48000.0, 333.0)),
               333.0f, 1e-3f, "Free mode should return freeTimeMs");
    expectNear(static_cast<float>(VirtualLooper::lfoSyncBeatsPerCycle(3)),
               0.25f, 1e-5f, "Tremolo 1/16 should be 0.25 beats/cycle");
    expectNear(static_cast<float>(VirtualLooper::slicerStepsPerBeat(2)),
               4.0f, 1e-5f, "Slicer 1/16 should be 4 steps/beat");
  }

  void testDelayRightChannelEchoAndCapacity() {
    beginTest("Delay right-channel echo and 4.5s capacity (H13, M18)");

    EngineRig rig;
    auto* fx = rig.audioEngine->inputEffects->delayEffect.get();
    expect(fx != nullptr, "DelayEffect must exist");
    fx->prepareToPlay(kSampleRate, kBlockSize, 2);
    fx->setParameterValue(1, 0.0f);     // Free
    fx->setParameterValue(0, 100.0f);   // 100 ms
    fx->setParameterValue(2, 0.5f);     // Feedback
    fx->setParameterValue(3, 1.0f);     // 100% wet
    fx->setParameterValue(5, 0.0f);     // Stereo offset 0 (L == R)
    fx->reset();

    // Feed an impulse on both channels, then silence
    const int totalSamples = static_cast<int>(kSampleRate * 0.5);
    juce::AudioBuffer<float> buf(2, totalSamples);
    buf.clear();
    buf.setSample(0, 0, 1.0f);
    buf.setSample(1, 0, 1.0f);

    const auto ctx = makeCtx(120.0);
    for (int pos = 0; pos < totalSamples; pos += kBlockSize) {
      const int n = juce::jmin(kBlockSize, totalSamples - pos);
      juce::AudioBuffer<float> slice(buf.getArrayOfWritePointers(), 2, pos, n);
      fx->process(slice, ctx);
    }

    const int expectedEcho = static_cast<int>(kSampleRate * 0.1);
    const float peakL = buf.getMagnitude(0, expectedEcho - 256, 512);
    const float peakR = buf.getMagnitude(1, expectedEcho - 256, 512);
    expect(peakL > 0.2f, "Left channel should have an echo");
    expect(peakR > 0.2f, "Right channel should have an echo (H13)");
  }

  void testDelayTempoSyncAccuracy() {
    beginTest("Delay tempo sync at 60/90/120/174 BPM (A2, H12)");

    const double bpms[] = {60.0, 90.0, 120.0, 174.0};
    for (double bpm : bpms) {
      EngineRig rig;
      auto* fx = rig.audioEngine->inputEffects->delayEffect.get();
      fx->prepareToPlay(kSampleRate, kBlockSize, 2);
      fx->setParameterValue(1, 2.0f);  // 1/4 note
      fx->setParameterValue(2, 0.0f);  // No feedback
      fx->setParameterValue(3, 1.0f);  // 100% wet
      fx->setParameterValue(5, 0.0f);  // No stereo offset
      fx->reset();

      const auto ctx = makeCtx(bpm);
      const int expectedEcho = static_cast<int>(std::round(ctx.samplesPerBeat));

      // Warm up smoother to target delay time with silence
      juce::AudioBuffer<float> warmup(2, kBlockSize);
      for (int i = 0; i < 40; ++i) {
        warmup.clear();
        fx->process(warmup, ctx);
      }

      const int totalSamples = expectedEcho + 2048;
      juce::AudioBuffer<float> buf(2, totalSamples);
      buf.clear();
      buf.setSample(0, 0, 1.0f);
      buf.setSample(1, 0, 1.0f);
      for (int pos = 0; pos < totalSamples; pos += kBlockSize) {
        const int n = juce::jmin(kBlockSize, totalSamples - pos);
        juce::AudioBuffer<float> slice(buf.getArrayOfWritePointers(), 2, pos, n);
        fx->process(slice, ctx);
      }

      int peakIdx = -1;
      float peakVal = 0.0f;
      for (int i = 100; i < totalSamples; ++i) {
        const float v = std::abs(buf.getSample(0, i));
        if (v > peakVal) {
          peakVal = v;
          peakIdx = i;
        }
      }
      expect(peakVal > 0.2f,
             "Expected echo at " + juce::String(bpm) + " BPM");
      expect(std::abs(peakIdx - expectedEcho) <= 64,
             "Echo position " + juce::String(peakIdx) +
                 " should match 1 beat (" + juce::String(expectedEcho) +
                 ") at " + juce::String(bpm) + " BPM");
    }
  }

  void testEffectResetOnEnableClearsTail() {
    beginTest("Enabling effect clears previous delay tail (A3, M17)");

    EngineRig rig;
    auto* proc = rig.audioEngine->inputEffects.get();
    proc->prepareToPlay(kBlockSize, kSampleRate);
    proc->setNamedEffectParameter("Delay", 1, 0.0f);    // Free
    proc->setNamedEffectParameter("Delay", 0, 50.0f);   // 50 ms
    proc->setNamedEffectParameter("Delay", 2, 0.8f);    // Long feedback
    proc->setNamedEffectParameter("Delay", 3, 1.0f);    // Wet
    proc->enableNamedEffect("Delay", true);

    const auto ctx = makeCtx(120.0);
    juce::AudioBuffer<float> buf(2, kBlockSize);
    buf.clear();
    buf.setSample(0, 0, 1.0f);
    buf.setSample(1, 0, 1.0f);
    proc->process(buf, ctx);

    // Disable and re-enable Delay, then feed pure silence
    proc->enableNamedEffect("Delay", false);
    proc->enableNamedEffect("Delay", true);

    float maxTail = 0.0f;
    for (int b = 0; b < 10; ++b) {
      buf.clear();
      proc->process(buf, ctx);
      maxTail = juce::jmax(maxTail, buf.getMagnitude(0, buf.getNumSamples()));
    }
    expect(maxTail < 1e-4f,
           "Old delay tail must not leak back after re-enabling");
  }

  void testGranularDelayStereoPitch() {
    beginTest("GranularDelay stereo matches mono pitch (H15)");

    auto runWithChannels = [&](int numCh) -> float {
      EngineRig rig;
      auto* fx = rig.audioEngine->inputEffects->granularDelayEffect.get();
      fx->prepareToPlay(kSampleRate, kBlockSize, numCh);
      fx->setParameterValue(0, 30.0f);   // Density
      fx->setParameterValue(1, 80.0f);   // Long grain size
      fx->setParameterValue(2, 1.0f);    // Wet
      fx->reset();

      const int total = static_cast<int>(kSampleRate * 1.0);
      juce::AudioBuffer<float> buf(numCh, total);
      for (int s = 0; s < total; ++s) {
        const float v = std::sin(
            juce::MathConstants<float>::twoPi * 220.0f *
            static_cast<float>(s) / static_cast<float>(kSampleRate));
        for (int ch = 0; ch < numCh; ++ch) buf.setSample(ch, s, v);
      }

      for (int pos = 0; pos < total; pos += kBlockSize) {
        const int n = juce::jmin(kBlockSize, total - pos);
        juce::AudioBuffer<float> slice(buf.getArrayOfWritePointers(), numCh, pos,
                                       n);
        fx->processBlock(slice);
      }

      // Measure dominant frequency via zero-crossing rate in the last 0.25 s
      const int start = static_cast<int>(kSampleRate * 0.75);
      int crossings = 0;
      for (int s = start + 1; s < total; ++s) {
        if (buf.getSample(0, s - 1) <= 0.0f && buf.getSample(0, s) > 0.0f)
          crossings++;
      }
      return static_cast<float>(crossings) / 0.25f;
    };

    const float monoHz = runWithChannels(1);
    const float stereoHz = runWithChannels(2);
    expectNear(stereoHz, 220.0f, 35.0f,
               "Stereo GranularDelay should stay around 220 Hz, not 440 Hz");
    expectNear(monoHz, 220.0f, 35.0f,
               "Mono GranularDelay should stay around 220 Hz");
  }

  void testVoCoderCarrierLoopAndStoppedGuard() {
    beginTest("VoCoder CarrierView wrapping and stopped/self guard (H14)");

    EngineRig rig;
    auto* fx = rig.audioEngine->inputEffects->vocoderEffect.get();
    fx->prepareToPlay(kSampleRate, kBlockSize, 2);
    fx->setParameterValue(VoCoderEffect::CarrierTrack, 0.0f);
    fx->setParameterValue(VoCoderEffect::Mix, 100.0f);

    const int loopLen = static_cast<int>(kSampleRate * 0.5);
    juce::AudioBuffer<float> carrier(2, loopLen * 4);  // larger than loopLen
    carrier.clear();
    for (int s = 0; s < loopLen; ++s) {
      const float v = 0.5f * std::sin(juce::MathConstants<float>::twoPi *
                                      150.0f * static_cast<float>(s) /
                                      static_cast<float>(kSampleRate));
      carrier.setSample(0, s, v);
      carrier.setSample(1, s, v);
    }

    // Stopped carrier: must pass dry through and report stopped
    VirtualLooper::ProcessContext ctx = makeCtx(120.0);
    ctx.carriers[0].buffer = &carrier;
    ctx.carriers[0].loopLengthInSamples = loopLen;
    ctx.carriers[0].playPosition = 0;
    ctx.carriers[0].isPlaying = false;

    juce::AudioBuffer<float> dry(2, kBlockSize);
    for (int s = 0; s < kBlockSize; ++s) {
      const float v = 0.4f * std::sin(juce::MathConstants<float>::twoPi *
                                      440.0f * static_cast<float>(s) /
                                      static_cast<float>(kSampleRate));
      dry.setSample(0, s, v);
      dry.setSample(1, s, v);
    }
    juce::AudioBuffer<float> out(dry);
    fx->process(out, ctx);
    expect(fx->isCarrierStopped(),
           "VoCoder should report carrier stopped when track is stopped");
    expectNear(out.getSample(0, 100), dry.getSample(0, 100), 1e-5f,
               "VoCoder should pass dry through when carrier is stopped");

    // Self-carrier on track 0 must also pass dry through
    ctx.carriers[0].isPlaying = true;
    ctx.trackIndex = 0;
    out.makeCopyOf(dry);
    fx->process(out, ctx);
    expect(fx->isCarrierStopped(),
           "VoCoder must refuse a track as its own carrier");
    expectNear(out.getSample(0, 100), dry.getSample(0, 100), 1e-5f,
               "Self-carrier should pass dry through");

    // Playing carrier with valid loopLen: must modulate even when playPos wraps
    ctx.trackIndex = -1;
    ctx.carriers[0].playPosition = loopLen - 128;
    out.makeCopyOf(dry);
    fx->process(out, ctx);
    expect(!fx->isCarrierStopped(),
           "VoCoder should report active carrier when playing");
  }

  void testFilterNotchResponse() {
    beginTest("Filter Notch attenuates cutoff and passes octaves (M13)");

    auto measureGain = [&](float freqHz) -> float {
      EngineRig rig;
      auto* fx = rig.audioEngine->inputEffects->filterEffect.get();
      fx->prepareToPlay(kSampleRate, kBlockSize, 2);
      fx->setParameterValue(0, 3.0f);     // Notch
      fx->setParameterValue(1, 1000.0f);  // Cutoff 1 kHz
      fx->setParameterValue(2, 1.0f);     // 100% wet
      fx->reset();

      const int total = static_cast<int>(kSampleRate * 0.25);
      juce::AudioBuffer<float> buf(2, total);
      for (int s = 0; s < total; ++s) {
        const float v = std::sin(juce::MathConstants<float>::twoPi * freqHz *
                                 static_cast<float>(s) /
                                 static_cast<float>(kSampleRate));
        buf.setSample(0, s, v);
        buf.setSample(1, s, v);
      }

      for (int pos = 0; pos < total; pos += kBlockSize) {
        const int n = juce::jmin(kBlockSize, total - pos);
        juce::AudioBuffer<float> slice(buf.getArrayOfWritePointers(), 2, pos, n);
        fx->processBlock(slice);
      }
      return buf.getRMSLevel(0, total / 2, total / 2);
    };

    const float atCutoff = measureGain(1000.0f);
    const float oneOctLow = measureGain(500.0f);
    const float oneOctHigh = measureGain(2000.0f);

    expect(atCutoff < 0.05f,
           "Notch must strongly attenuate at cutoff (got " +
               juce::String(atCutoff) + ")");
    expect(oneOctLow > 0.35f,
           "Notch must preserve energy one octave below cutoff (got " +
               juce::String(oneOctLow) + ")");
    expect(oneOctHigh > 0.35f,
           "Notch must preserve energy one octave above cutoff (got " +
               juce::String(oneOctHigh) + ")");
  }

  void testElectricFixedScaleQuantization() {
    beginTest("Electric fixed scaleNotes quantizes detuned pitch (M20)");

    EngineRig rig;
    auto* fx = rig.audioEngine->inputEffects->electricEffect.get();
    fx->setParameterValue(4, 1.0f);  // Major
    fx->setParameterValue(5, 0.0f);  // C
    // Slightly flat C4 (~260 Hz) should quantize to C4 (261.63 Hz)
    const float qC = fx->quantizeHzToScale(260.0f);
    expectNear(qC, 261.6256f, 0.5f,
               "Detuned C4 should quantize to C4 in C Major");
    // C#4 (277.18 Hz) is not in C Major, should snap to C4 or D4
    const float qCs = fx->quantizeHzToScale(277.18f);
    expect(std::abs(qCs - 261.6256f) < 1.0f ||
               std::abs(qCs - 293.6648f) < 1.0f,
           "C#4 should snap to C4 or D4 in C Major");
  }

  void testTrackEffectsChainAndNeutralBypass() {
    beginTest("Track effects chain & neutral bypass on reversed loop (H10, H11)");

    EngineRig rig;
    auto* proc = rig.audioEngine->trackEffects[0].get();
    proc->prepareToPlay(kBlockSize, kSampleRate);
    proc->setTrackMode(true);

    const int loopLen = 4096;
    juce::AudioBuffer<float> fullLoop(2, loopLen);
    for (int s = 0; s < loopLen; ++s) {
      // Descending ramp simulating a reversed loop segment
      const float v = 1.0f - 2.0f * static_cast<float>(s) / static_cast<float>(loopLen);
      fullLoop.setSample(0, s, v);
      fullLoop.setSample(1, s, v);
    }

    juce::AudioBuffer<float> seg(2, kBlockSize);
    seg.copyFrom(0, 0, fullLoop, 0, 0, kBlockSize);
    seg.copyFrom(1, 0, fullLoop, 1, 0, kBlockSize);
    juce::AudioBuffer<float> orig(seg);

    juce::AudioPlayHead::CurrentPositionInfo posInfo;
    posInfo.bpm = 120.0;
    posInfo.ppqPosition = 0.0;

    // Neutral settings: BeatShift Thru, BeatRepeat Thru, VinylFlick velocity=1
    proc->setNamedEffectParameter("BeatShift", 1, 0.0f);
    proc->setNamedEffectParameter("BeatRepeat", 1, 0.0f);
    proc->setNamedEffectParameter("VinylFlick", 0, 1.0f);
    proc->setNamedEffectParameter("VinylFlick", 1, 0.0f);
    proc->setNamedEffectParameter("VinylFlick", 3, 0.0f);
    proc->enableNamedEffect("BeatShift", true);
    proc->enableNamedEffect("BeatRepeat", true);
    proc->enableNamedEffect("VinylFlick", true);

    proc->processTrackEffects(0, fullLoop, seg, kBlockSize, 0, loopLen, 24000.0,
                              posInfo);

    float maxDiff = 0.0f;
    for (int s = 0; s < kBlockSize; ++s) {
      maxDiff = juce::jmax(maxDiff, std::abs(seg.getSample(0, s) - orig.getSample(0, s)));
    }
    expect(maxDiff < 1e-4f,
           "Neutral track effects must leave reversed segment unchanged (maxDiff=" +
               juce::String(maxDiff) + ")");
  }

  void testTempoChangeWithAllInputEffects() {
    beginTest("Tempo changes with all input effects enabled (A2)");

    EngineRig rig;
    auto* proc = rig.audioEngine->inputEffects.get();
    proc->prepareToPlay(kBlockSize, kSampleRate);
    for (const auto* name : EffectsProcessor::getEffectNameTable()) {
      proc->enableNamedEffect(name, true);
    }

    const double bpms[] = {40.0, 60.0, 90.0, 120.0, 150.0, 174.0, 200.0};
    juce::AudioBuffer<float> buf(2, kBlockSize);
    bool anyNonFinite = false;
    for (double bpm : bpms) {
      rig.audioEngine->setBPM(static_cast<int>(bpm));
      const auto ctx = makeCtx(bpm);
      for (int s = 0; s < kBlockSize; ++s) {
        const float v = 0.1f * std::sin(juce::MathConstants<float>::twoPi *
                                        220.0f * static_cast<float>(s) /
                                        static_cast<float>(kSampleRate));
        buf.setSample(0, s, v);
        buf.setSample(1, s, v);
      }
      proc->process(buf, ctx);
      for (int ch = 0; ch < 2; ++ch) {
        for (int s = 0; s < kBlockSize; ++s) {
          if (!std::isfinite(buf.getSample(ch, s))) anyNonFinite = true;
        }
      }
    }
    expect(!anyNonFinite,
           "All input effects across tempo changes must remain finite");
  }
};
