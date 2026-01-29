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
    // Get parameter pointers
    syncParam = processorState.getRawParameterValue("Tremolo_Sync");
    rateParam = processorState.getRawParameterValue("Tremolo_Rate");
    depthParam = processorState.getRawParameterValue("Tremolo_Depth");
    shapeParam = processorState.getRawParameterValue("Tremolo_Shape");
    dutyParam = processorState.getRawParameterValue("Tremolo_Duty");
    smoothParam = processorState.getRawParameterValue("Tremolo_Smooth");

    // Register parameter listeners
    processorState.addParameterListener("Tremolo_Sync", this);
    processorState.addParameterListener("Tremolo_Rate", this);
    processorState.addParameterListener("Tremolo_Depth", this);
    processorState.addParameterListener("Tremolo_Shape", this);
    processorState.addParameterListener("Tremolo_Duty", this);
    processorState.addParameterListener("Tremolo_Smooth", this);

    updateLocalValues();
    juce::Logger::writeToLog("TremoloEffect initialized");
  }

  ~TremoloEffect() override {
    processorState.removeParameterListener("Tremolo_Sync", this);
    processorState.removeParameterListener("Tremolo_Rate", this);
    processorState.removeParameterListener("Tremolo_Depth", this);
    processorState.removeParameterListener("Tremolo_Shape", this);
    processorState.removeParameterListener("Tremolo_Duty", this);
    processorState.removeParameterListener("Tremolo_Smooth", this);
  }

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

  void processBlock(juce::AudioBuffer<float>& buffer) override {
    if (sampleRate <= 0.0) return;

    const int numSamples = buffer.getNumSamples();
    const int channels = juce::jmin(buffer.getNumChannels(), numChannels);

    // Debug: Log once every 50 calls
    static int debugCounter = 0;
    if (++debugCounter % 50 == 0) {
      juce::Logger::writeToLog(
          "Tremolo processBlock: depth=" + juce::String(depth) +
          ", rate=" + juce::String(rate) +
          ", shape=" + juce::String(static_cast<int>(waveShape)) + ", duty=" +
          juce::String(duty) + ", smoothMs=" + juce::String(edgeSmoothMs) +
          ", syncMode=" + juce::String(static_cast<int>(syncMode)));
    }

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

  void setParameterValue(int paramIndex, float normalizedValue) override {
    switch (paramIndex) {
      case 0:  // Sync
        syncMode = static_cast<SyncMode>(
            static_cast<int>(normalizedValue * 5.0f + 0.5f));
        break;
      case 1:                                   // Rate
        rate = 0.1f + normalizedValue * 19.9f;  // 0.1 to 20 Hz
        break;
      case 2:  // Depth
        depth = normalizedValue * 100.0f;
        break;
      case 3:  // Shape
        waveShape = static_cast<WaveShape>(
            static_cast<int>(normalizedValue * 3.0f + 0.5f));
        break;
      case 4:                                    // Duty
        duty = 10.0f + normalizedValue * 80.0f;  // 10 to 90%
        break;
      case 5:                                    // Smooth
        edgeSmoothMs = normalizedValue * 50.0f;  // 0 to 50ms
        break;
    }
  }

  float getParameterValue(int paramIndex) const override {
    switch (paramIndex) {
      case 0:
        return static_cast<float>(syncMode) / 5.0f;
      case 1:
        return (rate - 0.1f) / 19.9f;
      case 2:
        return depth / 100.0f;
      case 3:
        return static_cast<float>(waveShape) / 3.0f;
      case 4:
        return (duty - 10.0f) / 80.0f;
      case 5:
        return edgeSmoothMs / 50.0f;
      default:
        return 0.0f;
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
    if (syncParam)
      syncMode = static_cast<SyncMode>(static_cast<int>(*syncParam));
    if (rateParam) rate = *rateParam;
    if (depthParam) depth = *depthParam;
    if (shapeParam)
      waveShape = static_cast<WaveShape>(static_cast<int>(*shapeParam));
    if (dutyParam) duty = *dutyParam;
    if (smoothParam) edgeSmoothMs = *smoothParam;
  }

  float calculateLFOFrequency() const {
    if (syncMode == SyncMode::Free) {
      return rate;
    }

    // Calculate frequency from tempo
    double beatsPerSecond = tempoBPM / 60.0;

    switch (syncMode) {
      case SyncMode::Quarter:  // 1/4 note = 1 beat
        return static_cast<float>(beatsPerSecond);
      case SyncMode::Eighth:  // 1/8 note = 0.5 beat
        return static_cast<float>(beatsPerSecond * 2.0);
      case SyncMode::Sixteenth:  // 1/16 note = 0.25 beat
        return static_cast<float>(beatsPerSecond * 4.0);
      case SyncMode::EighthTriplet:  // 1/8T = 1/3 of a half note
        return static_cast<float>(beatsPerSecond * 3.0);
      case SyncMode::SixteenthTriplet:  // 1/16T = 1/3 of a quarter note
        return static_cast<float>(beatsPerSecond * 6.0);
      default:
        return rate;
    }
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

  // Parameter pointers
  std::atomic<float>* syncParam = nullptr;
  std::atomic<float>* rateParam = nullptr;
  std::atomic<float>* depthParam = nullptr;
  std::atomic<float>* shapeParam = nullptr;
  std::atomic<float>* dutyParam = nullptr;
  std::atomic<float>* smoothParam = nullptr;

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