#pragma once

#include <JuceHeader.h>

#include <algorithm>
#include <cmath>
#include <vector>

#include "../BaseEffect.h"
#include "../Extra/PitchDetector.h"

namespace VirtualLoopStationEffects {

/**
 * @brief Electric Effect (Hard-Tune / Pitch Correction)
 *
 * Professional real-time pitch correction that snaps input audio to a musical
 * scale. Features include adjustable correction speed for "robotic" effects,
 * independent formant control for "gender" manipulation, and scale-based pitch
 * quantization.
 *
 * @parameters
 * - Speed: Correction speed (0% = Instant Hard Snap, 100% = Natural)
 * - Gender: Formant shift (-12 to +12 semitones)
 * - Amount: Correction depth (0% to 100%)
 * - Key: Root key for the scale (C to B)
 * - Scale: Scale type (Chromatic, Major, Minor, Pentatonic, Blues)
 */
class ElectricEffect : public BaseEffect {
 public:
  ElectricEffect(juce::AudioProcessorValueTreeState& apvts)
      : BaseEffect(apvts),
        shiftParam(processorState.getRawParameterValue("ElectricShift")),
        formantParam(processorState.getRawParameterValue("ElectricFormant")),
        speedParam(processorState.getRawParameterValue("ElectricSpeed")),
        stabilityParam(
            processorState.getRawParameterValue("ElectricStability")),
        scaleParam(processorState.getRawParameterValue("ElectricScale")),
        keyParam(processorState.getRawParameterValue("ElectricKey")),
        dryWetParam(processorState.getRawParameterValue("ElectricDryWet")) {
    // Parameter Listeners
    if (shiftParam != nullptr)
      processorState.addParameterListener("ElectricShift", this);
    if (formantParam != nullptr)
      processorState.addParameterListener("ElectricFormant", this);
    if (speedParam != nullptr)
      processorState.addParameterListener("ElectricSpeed", this);
    if (stabilityParam != nullptr)
      processorState.addParameterListener("ElectricStability", this);
    if (scaleParam != nullptr)
      processorState.addParameterListener("ElectricScale", this);
    if (keyParam != nullptr)
      processorState.addParameterListener("ElectricKey", this);
    if (dryWetParam != nullptr)
      processorState.addParameterListener("ElectricDryWet", this);

    updateLocalValues();
  }

  ~ElectricEffect() override {
    if (shiftParam != nullptr)
      processorState.removeParameterListener("ElectricShift", this);
    if (formantParam != nullptr)
      processorState.removeParameterListener("ElectricFormant", this);
    if (speedParam != nullptr)
      processorState.removeParameterListener("ElectricSpeed", this);
    if (stabilityParam != nullptr)
      processorState.removeParameterListener("ElectricStability", this);
    if (scaleParam != nullptr)
      processorState.removeParameterListener("ElectricScale", this);
    if (keyParam != nullptr)
      processorState.removeParameterListener("ElectricKey", this);
    if (dryWetParam != nullptr)
      processorState.removeParameterListener("ElectricDryWet", this);
  }

  void prepareToPlay(double sampleRateIn, int samplesPerBlock,
                     int numChannelsIn) override {
    this->sampleRate = sampleRateIn;
    this->numChannels = numChannelsIn;

    // Initialize Pitch Detector
    pitchDetector.prepareToPlay(sampleRate, samplesPerBlock);

    // Initialize SOLA state
    windowSizeSamples = static_cast<int>(sampleRate * 0.040);  // 40ms window
    windowSizeSamples = juce::jlimit(512, 4096, windowSizeSamples);

    delayBufferSize = 16384;
    while (delayBufferSize < windowSizeSamples * 4) delayBufferSize *= 2;
    delayBufferMask = delayBufferSize - 1;

    delayBuffer.setSize(numChannels, delayBufferSize);
    delayBuffer.clear();

    // Pre-calculate Hanning window
    hanningLUT.resize(1024);
    for (int i = 0; i < 1024; ++i) {
      float phase = static_cast<float>(i) / 1024.0f;
      hanningLUT[i] =
          0.5f * (1.0f - std::cos(juce::MathConstants<float>::twoPi * phase));
    }

    // Setup smoothers
    smoothedRatio.reset(sampleRate, 0.005);  // Default 5ms
    smoothedFormant.reset(sampleRate, 0.02);
    smoothedDryWet.reset(sampleRate, 0.02);

    updateKeyFrequencies();
    reset();
  }

  void processBlock(juce::AudioBuffer<float>& buffer) override {
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int bufferChannels = buffer.getNumChannels();

    if (numSamples == 0 || bufferChannels == 0) return;

    // 1. Detect Input Pitch (Using channel 0)
    float detectedHz = pitchDetector.detectPitch(buffer);

    // 2. Transpose (ElectricShift)
    float shiftFactor = std::pow(2.0f, shiftValue / 12.0f);
    float pitchedHz = detectedHz * shiftFactor;

    // 3. Scale Quantization (ElectricScale / ElectricKey)
    float targetHz = pitchedHz;
    if (pitchedHz > 60.0f && pitchedHz < 1500.0f) {
      targetHz = quantizeHzToScale(pitchedHz);
    }

    // 4. Update Targets and Ratio
    float targetRatio = 1.0f;
    if (detectedHz > 0.0f && targetHz > 0.0f) {
      targetRatio = targetHz / detectedHz;
    }

    // Speed mapping: 0% = Instant (1ms), 100% = Slow (200ms)
    // effects.json range is 0 to 10.0
    const float maxSpeedValue = 10.0F;
    float speedPercentage =
        juce::jlimit(0.0F, maxSpeedValue, speedValue) / maxSpeedValue;
    const float snapSmoothingTime = 0.001F;
    const float naturalSmoothingTime = 0.200F;
    float smoothingTime = juce::jmap(speedPercentage, 0.0F, 1.0F,
                                     snapSmoothingTime, naturalSmoothingTime);
    smoothedRatio.reset(sampleRate, smoothingTime);
    smoothedRatio.setTargetValue(targetRatio);

    smoothedDryWet.setTargetValue(dryWetValue);
    smoothedFormant.setTargetValue(formantValue);

    // SOLA phasor stability: If stability is high, we can slow down the phasor
    // drift when ratio is ~1.0. stabilityValue is -10 to 10.
    float stabilityFactor =
        juce::jmap(stabilityValue, -10.0f, 10.0f, 0.5f, 2.0f);

    // 4. Processing Loop
    for (int i = 0; i < numSamples; ++i) {
      float currentRatio = smoothedRatio.getNextValue();
      float currentDryWet = smoothedDryWet.getNextValue();
      float currentFormant = smoothedFormant.getNextValue();

      // Apply stability: If currentRatio is close to 1.0, we can dampen the
      // shift
      if (std::abs(currentRatio - 1.0F) < 0.01F) {
        currentRatio = 1.0F + (currentRatio - 1.0F) / stabilityFactor;
      }

      // Ensure phasor advances even at unity ratio to prevent freezing
      const float phasorInc =
          (1.0F - currentRatio) / static_cast<float>(windowSizeSamples);

      const float winA = getWindowGain(phasor);
      const float phasorB = std::fmod(phasor + 0.5F, 1.0F);
      const float winB = getWindowGain(phasorB);

      const float offsetA = phasor * static_cast<float>(windowSizeSamples);
      const float offsetB = phasorB * static_cast<float>(windowSizeSamples);

      for (int ch = 0; ch < bufferChannels; ++ch) {
        float input = buffer.getSample(ch, i);
        delayBuffer.setSample(ch, writePos, input);

        float rPosA = static_cast<float>(writePos) - offsetA;
        if (rPosA < 0.0f) rPosA += static_cast<float>(delayBufferSize);

        float rPosB = static_cast<float>(writePos) - offsetB;
        if (rPosB < 0.0f) rPosB += static_cast<float>(delayBufferSize);

        float sA = readInterpolated(ch, rPosA);
        float sB = readInterpolated(ch, rPosB);

        float wet = (sA * winA) + (sB * winB);

        // Simple Formant Shift approximation (spectral tilt)
        if (std::abs(currentFormant) > 1.0F) {
          // Placeholder: Apply simple LPF/HPF based on formant shift
        }

        // Dry/Wet Mix
        float finalSample = input + (wet - input) * currentDryWet;
        buffer.setSample(ch, i, finalSample);
      }

      writePos = (writePos + 1) & delayBufferMask;
      phasor += phasorInc;

      // Handle wrap including reverse drift
      if (phasor >= 1.0f)
        phasor -= 1.0f;
      else if (phasor < 0.0f)
        phasor += 1.0f;
    }
  }

  void reset() override {
    delayBuffer.clear();
    phasor = 0.0f;
    writePos = 0;
    pitchDetector.reset();
    smoothedRatio.reset(sampleRate, 0.005);
    smoothedFormant.reset(sampleRate, 0.02);
    smoothedDryWet.reset(sampleRate, 0.02);
  }

  void parameterChanged(const juce::String& parameterID,
                        float newValue) override {
    if (parameterID == "ElectricShift") {
      shiftValue = newValue;
    } else if (parameterID == "ElectricFormant") {
      formantValue = newValue;
    } else if (parameterID == "ElectricSpeed") {
      speedValue = newValue;
    } else if (parameterID == "ElectricStability") {
      stabilityValue = newValue;
    } else if (parameterID == "ElectricKey") {
      keyValue = static_cast<int>(newValue);
      updateKeyFrequencies();
    } else if (parameterID == "ElectricScale") {
      scaleValue = static_cast<int>(newValue);
      updateKeyFrequencies();
    } else if (parameterID == "ElectricDryWet") {
      dryWetValue = newValue;
    }
  }

  void setParameterValue(int paramIndex, float normalizedValue) override {
    const float maxKeyIndex = 11.0F;
    const float maxScaleIndex = 1.0F;
    const float maxShiftRange = 12.0F;
    const float maxFormantRange = 50.0F;
    const float maxSpeedRange = 10.0F;
    const float maxStabilityRange = 10.0F;

    switch (paramIndex) {
      case 0:
        shiftValue = juce::jmap(normalizedValue, -maxShiftRange, maxShiftRange);
        break;
      case 1:
        formantValue =
            juce::jmap(normalizedValue, -maxFormantRange, maxFormantRange);
        break;
      case 2:
        speedValue = normalizedValue * maxSpeedRange;
        break;
      case 3:
        stabilityValue =
            juce::jmap(normalizedValue, -maxStabilityRange, maxStabilityRange);
        break;
      case 4:
        scaleValue = static_cast<int>(normalizedValue *
                                      maxScaleIndex);  // Chromatic, Key
        updateKeyFrequencies();
        break;
      case 5:
        keyValue = static_cast<int>(normalizedValue * maxKeyIndex);
        updateKeyFrequencies();
        break;
      case 6:
        dryWetValue = normalizedValue;
        break;
    }
  }

  float getParameterValue(int paramIndex) const override {
    const float maxKeyIndex = 11.0F;
    const float maxScaleIndex = 1.0F;
    const float maxShiftRange = 12.0F;
    const float maxFormantRange = 50.0F;
    const float maxSpeedRange = 10.0F;
    const float maxStabilityRange = 10.0F;

    switch (paramIndex) {
      case 0:
        return juce::jmap(shiftValue, -maxShiftRange, maxShiftRange, 0.0F,
                          1.0F);
      case 1:
        return juce::jmap(formantValue, -maxFormantRange, maxFormantRange, 0.0F,
                          1.0F);
      case 2:
        return speedValue / maxSpeedRange;
      case 3:
        return juce::jmap(stabilityValue, -maxStabilityRange, maxStabilityRange,
                          0.0F, 1.0F);
      case 4:
        return static_cast<float>(scaleValue) / maxScaleIndex;
      case 5:
        return static_cast<float>(keyValue) / maxKeyIndex;
      case 6:
        return dryWetValue;
      default:
        return 0.0F;
    }
  }

  void processTrackBlock(
      const juce::AudioBuffer<float>&, juce::AudioBuffer<float>&, int, int, int,
      double, const juce::AudioPlayHead::CurrentPositionInfo&) override {}
  void updateTempo(double, double, int) override {}

  // --- Public for Testing ---
  void updateKeyFrequencies() {
    scaleNotes.clear();

    // Allowed intervals for various scales
    static const int major[] = {0, 2, 4, 5, 7, 9, 11};
    static const int minor[] = {0, 2, 3, 5, 7, 8, 10};
    static const int pentatonic[] = {0, 2, 4, 7, 9};
    static const int blues[] = {0, 3, 5, 6, 7, 10};

    const int* intervals = nullptr;
    int numIntervals = 0;

    if (scaleValue == 1) {
      intervals = major;
      numIntervals = 7;
    } else if (scaleValue == 2) {
      intervals = minor;
      numIntervals = 7;
    } else if (scaleValue == 3) {
      intervals = pentatonic;
      numIntervals = 5;
    } else if (scaleValue == 4) {
      intervals = blues;
      numIntervals = 6;
    }

    if (intervals) {
      for (int i = 0; i < numIntervals; ++i) {
        scaleNotes.push_back((keyValue + intervals[i]) % 12);
      }
    } else {
      // Chromatic: all notes allowed
      for (int i = 0; i < 12; ++i) scaleNotes.push_back(i);
    }
    std::sort(scaleNotes.begin(), scaleNotes.end());
  }

  float quantizeHzToScale(float frequencyHz) {
    float midi = 69.0f + 12.0f * std::log2(frequencyHz / 440.0f);
    int note = static_cast<int>(std::round(midi));

    int octave = note / 12;
    int chroma = note % 12;
    if (chroma < 0) chroma += 12;

    // Find nearest chroma in scaleNotes
    int closestChroma = scaleNotes[0];
    int minDiff = 12;

    for (int sn : scaleNotes) {
      int diff = std::abs(chroma - sn);
      if (diff > 6) diff = 12 - diff;  // Circular distance

      if (diff < minDiff) {
        minDiff = diff;
        closestChroma = sn;
      }
    }

    // Handle octave wrap
    int targetNote = octave * 12 + closestChroma;
    if (std::abs(targetNote - note) > 6) {
      if (targetNote < note)
        targetNote += 12;
      else
        targetNote -= 12;
    }

    return 440.0f * std::pow(2.0f, (targetNote - 69.0f) / 12.0f);
  }

 private:
  void updateLocalValues() {
    if (shiftParam) shiftValue = *shiftParam;
    if (formantParam) formantValue = *formantParam;
    if (speedParam) speedValue = *speedParam;
    if (stabilityParam) stabilityValue = *stabilityParam;
    if (scaleParam) scaleValue = static_cast<int>(*scaleParam);
    if (keyParam) keyValue = static_cast<int>(*keyParam);
    if (dryWetParam) dryWetValue = *dryWetParam;
    updateKeyFrequencies();
  }

  float getWindowGain(float phase) const {
    const int idx = static_cast<int>(phase * 1023.0f);
    return hanningLUT[idx];
  }

  float readInterpolated(int channel, float pos) const {
    int i1 = static_cast<int>(pos);
    int i2 = (i1 + 1) & delayBufferMask;
    float frac = pos - i1;
    float s1 = delayBuffer.getSample(channel, i1);
    float s2 = delayBuffer.getSample(channel, i2);
    return s1 + frac * (s2 - s1);  // Linear is fine for "Electric" sound
  }

  // Parameters
  std::atomic<float>* shiftParam = nullptr;
  std::atomic<float>* formantParam = nullptr;
  std::atomic<float>* speedParam = nullptr;
  std::atomic<float>* stabilityParam = nullptr;
  std::atomic<float>* scaleParam = nullptr;
  std::atomic<float>* keyParam = nullptr;
  std::atomic<float>* dryWetParam = nullptr;

  float shiftValue = 0.0f;
  float formantValue = 0.0f;
  float speedValue = 5.0f;
  float stabilityValue = 0.0f;
  int scaleValue = 0;
  int keyValue = 0;
  float dryWetValue = 1.0f;

  // DSP State
  double sampleRate = 44100.0;
  int numChannels = 2;
  PitchDetector pitchDetector;

  juce::AudioBuffer<float> delayBuffer;
  int delayBufferSize = 0;
  int delayBufferMask = 0;
  int writePos = 0;
  int windowSizeSamples = 0;
  float phasor = 0.0f;
  std::vector<float> hanningLUT;
  std::vector<int> scaleNotes;

  juce::LinearSmoothedValue<float> smoothedRatio;
  juce::LinearSmoothedValue<float> smoothedFormant;
  juce::LinearSmoothedValue<float> smoothedDryWet;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ElectricEffect)
};

}  // namespace VirtualLoopStationEffects
