#pragma once

#include <JuceHeader.h>

#include "../BaseEffect.h"

namespace VirtualLoopStationEffects {

/**
 * @brief Professional Tremolo Effect with RC-505 Style Slicer/Chopper.
 *
 * Creates rhythmic amplitude modulation with the characteristic "chopping"
 * of the Roland RC-505. Features multi-waveform LFO, tempo sync, duty cycle
 * control, and edge smoothing to prevent clicks.
 *
 * @parameters
 * - Sync: Tempo sync mode (Free, 1/4, 1/8, 1/16, 1/8T, 1/16T)
 * - Rate: LFO speed in Hz when Sync=Free (0.1-20 Hz)
 * - Depth: Modulation intensity (0-100%)
 * - Shape: Waveform (Sine, Triangle, Square, Saw)
 * - Duty: Pulse width for Square wave (10-90%)
 * - Smooth: Edge smoothing to prevent clicks (0-50ms)
 */
class TremoloEffect : public BaseEffect {
 public:
  // Sync mode enumeration
  enum class SyncMode {
    Free = 0,
    Quarter,          // 1/4 note
    Eighth,           // 1/8 note
    Sixteenth,        // 1/16 note
    EighthTriplet,    // 1/8T triplet
    SixteenthTriplet  // 1/16T triplet
  };

  // Waveform shape enumeration
  enum class WaveShape { Sine = 0, Triangle, Square, Saw };

  TremoloEffect(juce::AudioProcessorValueTreeState& apvts) : BaseEffect(apvts) {
    updateLocalValues();
  }

  ~TremoloEffect() override = default;

  void prepareToPlay(double sampleRateIn, int samplesPerBlock,
                     int numChannelsIn) override {
    sampleRate = sampleRateIn;
    this->samplesPerBlock = samplesPerBlock;
    numChannels = numChannelsIn;

    juce::Logger::writeToLog("TremoloEffect::prepareToPlay - sampleRate: " +
                             juce::String(sampleRate) +
                             ", channels: " + juce::String(numChannels));

    // Initialize parameter smoothing (50ms ramp time)
    const double smoothTime = 0.05;
    smoothedRate.reset(sampleRate, smoothTime);
    smoothedDepth.reset(sampleRate, smoothTime);
    smoothedDuty.reset(sampleRate, smoothTime);
    smoothedEdgeSmooth.reset(sampleRate, 0.01);  // Faster for edge smooth

    // Set initial values
    updateLocalValues();
    smoothedRate.setCurrentAndTargetValue(rate);
    smoothedDepth.setCurrentAndTargetValue(depth);
    smoothedDuty.setCurrentAndTargetValue(duty);
    smoothedEdgeSmooth.setCurrentAndTargetValue(edgeSmoothMs);

    reset();
  }

  void process(juce::AudioBuffer<float>& audio,
               const VirtualLooper::ProcessContext& ctx) override {
    if (ctx.sampleRate > 0.0 && ctx.samplesPerBeat > 0.0) {
      tempoBPM = (ctx.sampleRate * 60.0) / ctx.samplesPerBeat;

      // Keep synced tremolo phase locked to the transport/loop beat position
      // so it stays aligned with loop start (A2).
      const double beatsPerCycle =
          VirtualLooper::lfoSyncBeatsPerCycle(static_cast<int>(syncMode));
      if (beatsPerCycle > 0.0) {
        const double beatPos =
            (ctx.loopLengthInSamples > 0)
                ? (static_cast<double>(ctx.loopPosition) / ctx.samplesPerBeat)
                : ctx.beatPosition;
        double syncedPhase = std::fmod(beatPos / beatsPerCycle, 1.0);
        if (syncedPhase < 0.0) syncedPhase += 1.0;
        phase[0] = syncedPhase;
        phase[1] = syncedPhase;
      }
    }
    processBlock(audio);
  }

  void processBlock(juce::AudioBuffer<float>& buffer) override {
    if (sampleRate <= 0.0) return;

    const int numSamples = buffer.getNumSamples();
    const int channels = juce::jmin(buffer.getNumChannels(), numChannels);

    // Update smoothed parameter targets
    smoothedRate.setTargetValue(rate);
    smoothedDepth.setTargetValue(depth);
    smoothedDuty.setTargetValue(duty);
    smoothedEdgeSmooth.setTargetValue(edgeSmoothMs);

    // Calculate LFO frequency based on sync mode
    float lfoFrequency = calculateLFOFrequency();

    // Process each sample
    for (int sample = 0; sample < numSamples; ++sample) {
      // Get smoothed parameters
      const float currentDepth = smoothedDepth.getNextValue() / 100.0f;
      const float currentDuty = smoothedDuty.getNextValue() / 100.0f;
      const float currentEdgeSmoothMs = smoothedEdgeSmooth.getNextValue();

      // Calculate edge smoothing coefficient
      // One-pole filter coefficient: 1 - exp(-1 / (sampleRate * timeConstant))
      float smoothCoeff = 1.0f;
      if (currentEdgeSmoothMs > 0.0f) {
        float timeConstant = currentEdgeSmoothMs * 0.001f;
        smoothCoeff =
            1.0f -
            std::exp(-1.0f / (static_cast<float>(sampleRate) * timeConstant));
      }

      // Process each channel
      for (int channel = 0; channel < channels; ++channel) {
        float* channelData = buffer.getWritePointer(channel);

        // Generate raw LFO value (0 to 1)
        float rawLFO = generateLFOValue(phase[channel], currentDuty);

        // Apply edge smoothing to the control signal (prevents clicks)
        smoothedGain[channel] += smoothCoeff * (rawLFO - smoothedGain[channel]);

        // Map depth: gain = 1 - depth * (1 - lfoValue)
        // When LFO=1: gain=1, When LFO=0: gain=1-depth
        float gain = 1.0f - currentDepth * (1.0f - smoothedGain[channel]);

        // Apply to audio with denormal protection
        float inputSample = channelData[sample];
        channelData[sample] = inputSample * gain + 1e-20f;
      }

      // Advance phase for all channels
      double phaseIncrement = lfoFrequency / sampleRate;
      for (int channel = 0; channel < channels; ++channel) {
        phase[channel] += phaseIncrement;
        while (phase[channel] >= 1.0) phase[channel] -= 1.0;
      }
    }
  }

  void reset() override {
    // Reset LFO phase
    for (int i = 0; i < 2; ++i) {
      phase[i] = 0.0;
      smoothedGain[i] = 1.0f;
    }

    // Reset smoothed values
    if (sampleRate > 0.0) {
      smoothedRate.reset(sampleRate, 0.05);
      smoothedDepth.reset(sampleRate, 0.05);
      smoothedDuty.reset(sampleRate, 0.05);
      smoothedEdgeSmooth.reset(sampleRate, 0.01);
    }
  }

  void setParameterValue(int paramIndex, float value) override {
    if (parameterBank != nullptr)
      parameterBank->set(boundEffectId, static_cast<size_t>(paramIndex), value);

    switch (paramIndex) {
      case 0:  // Sync (enum 0..5)
        syncMode = static_cast<SyncMode>(juce::jlimit(0, 5, juce::roundToInt(value)));
        break;
      case 1:  // Rate (0.1..20 Hz)
        rate = juce::jlimit(0.1f, 20.0f, value);
        break;
      case 2:  // Depth (0..100%)
        depth = juce::jlimit(0.0f, 100.0f, value);
        break;
      case 3:  // Shape (enum 0..3)
        waveShape = static_cast<WaveShape>(juce::jlimit(0, 3, juce::roundToInt(value)));
        break;
      case 4:  // Duty (10..90%)
        duty = juce::jlimit(10.0f, 90.0f, value);
        break;
      case 5:  // Smooth (0..50ms)
        edgeSmoothMs = juce::jlimit(0.0f, 50.0f, value);
        break;
      default:
        break;
    }
  }

  float getParameterValue(int paramIndex) const override {
    if (parameterBank != nullptr)
      return parameterBank->get(boundEffectId, static_cast<size_t>(paramIndex));

    switch (paramIndex) {
      case 0: return static_cast<float>(syncMode);
      case 1: return rate;
      case 2: return depth;
      case 3: return static_cast<float>(waveShape);
      case 4: return duty;
      case 5: return edgeSmoothMs;
      default: return 0.0f;
    }
  }

  // Get current LFO frequency (for testing/visualization)
  float getCurrentLFOFrequency() const { return calculateLFOFrequency(); }

  // Set tempo from host
  void setTempo(double bpmValue) { tempoBPM = bpmValue; }

  void processTrackBlock(
      const juce::AudioBuffer<float>& inputBuffer,
      juce::AudioBuffer<float>& outputBuffer, int numSamples,
      int trackPlayPosition, int loopLengthInSamples, double samplesPerBeat,
      const juce::AudioPlayHead::CurrentPositionInfo& posInfo) override {
    juce::ignoreUnused(inputBuffer, outputBuffer, numSamples, trackPlayPosition,
                       loopLengthInSamples, samplesPerBeat, posInfo);
  }

  void updateTempo(double bpm, double sr, int loopLength) override {
    juce::ignoreUnused(sr, loopLength);
    tempoBPM = bpm;
  }

 private:
  void parameterChanged(const juce::String& parameterID,
                        float newValue) override {
    if (parameterID == "Tremolo_Sync") {
      syncMode = static_cast<SyncMode>(static_cast<int>(newValue));
    } else if (parameterID == "Tremolo_Rate") {
      rate = newValue;
    } else if (parameterID == "Tremolo_Depth") {
      depth = newValue;
    } else if (parameterID == "Tremolo_Shape") {
      waveShape = static_cast<WaveShape>(static_cast<int>(newValue));
    } else if (parameterID == "Tremolo_Duty") {
      duty = newValue;
    } else if (parameterID == "Tremolo_Smooth") {
      edgeSmoothMs = newValue;
    }
  }

  void updateLocalValues() {
    if (parameterBank == nullptr) return;
    syncMode = static_cast<SyncMode>(juce::jlimit(0, 5, getBankParamInt(0)));
    rate = getBankParam(1);
    depth = getBankParam(2);
    waveShape = static_cast<WaveShape>(juce::jlimit(0, 3, getBankParamInt(3)));
    duty = getBankParam(4);
    edgeSmoothMs = getBankParam(5);
  }

  float calculateLFOFrequency() const {
    if (syncMode == SyncMode::Free) {
      return rate;
    }

    const double beatsPerCycle =
        VirtualLooper::lfoSyncBeatsPerCycle(static_cast<int>(syncMode));
    if (beatsPerCycle <= 0.0) return rate;

    const double beatsPerSecond = tempoBPM / 60.0;
    return static_cast<float>(beatsPerSecond / beatsPerCycle);
  }

  float generateLFOValue(double currentPhase, float currentDuty) {
    // Phase is 0 to 1
    float phaseFloat = static_cast<float>(currentPhase);

    switch (waveShape) {
      case WaveShape::Sine:
        return generateSineWave(phaseFloat);
      case WaveShape::Triangle:
        return generateTriangleWave(phaseFloat);
      case WaveShape::Square:
        return generateSquareWave(phaseFloat, currentDuty);
      case WaveShape::Saw:
        return generateSawWave(phaseFloat);
      default:
        return 1.0f;
    }
  }

  // Waveform generators (output 0 to 1)

  float generateSineWave(float phaseValue) {
    // Sine from -1 to 1, map to 0 to 1
    return 0.5f +
           0.5f * std::sin(phaseValue * juce::MathConstants<float>::twoPi);
  }

  float generateTriangleWave(float phaseValue) {
    // Triangle: rise from 0 to 0.5, fall from 0.5 to 1
    if (phaseValue < 0.5f)
      return phaseValue * 2.0f;
    else
      return 2.0f - phaseValue * 2.0f;
  }

  float generateSquareWave(float phaseValue, float dutyNormalized) {
    // Square/Pulse with duty cycle (RC-505 slicer style)
    return (phaseValue < dutyNormalized) ? 1.0f : 0.0f;
  }

  float generateSawWave(float phaseValue) {
    // Sawtooth: ramp from 0 to 1
    return phaseValue;
  }

  // Current parameter values
  SyncMode syncMode = SyncMode::Eighth;
  WaveShape waveShape = WaveShape::Square;
  float rate = 4.0f;          // Hz (when Free mode)
  float depth = 100.0f;       // 0-100%
  float duty = 50.0f;         // 10-90%
  float edgeSmoothMs = 3.0f;  // 0-50ms

  // State
  double sampleRate = 44100.0;
  int samplesPerBlock = 512;
  int numChannels = 2;
  double tempoBPM = 120.0;

  // LFO state (per-channel for future stereo phase offset)
  double phase[2] = {0.0, 0.0};

  // Edge smoothing filter state (one-pole per channel)
  // This smooths the control signal to prevent clicks on square waves
  float smoothedGain[2] = {1.0f, 1.0f};

  // Parameter smoothing
  juce::SmoothedValue<float> smoothedRate;
  juce::SmoothedValue<float> smoothedDepth;
  juce::SmoothedValue<float> smoothedDuty;
  juce::SmoothedValue<float> smoothedEdgeSmooth;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TremoloEffect)
};

}  // namespace VirtualLoopStationEffects