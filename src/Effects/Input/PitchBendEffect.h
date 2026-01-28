#pragma once

#include <JuceHeader.h>

#include <cmath>
#include <vector>

#include "../BaseEffect.h"

namespace VirtualLoopStationEffects {

/**
 * @brief Modern Pitch Bend Effect
 *
 * Real-time pitch shifter for dynamic pitch bending via controller or
 * automation. Uses high-quality Lagrange 4-point interpolation with dual-grain
 * overlap-add for smooth, click-free pitch sweeps.
 *
 * @parameters
 * - Bend: Amount of pitch shift (-1.0 to +1.0). Multiplied by Range for
 * semitones.
 * - Range: Maximum bend range (2st / 12st / 24st enum mapped to 0/1/2).
 * - DryWet: Dry/Wet mix (0.0 - 1.0).
 *
 * @usage
 * Perfect for whammy bar effects, expression pedal control, and smooth pitch
 * glides.
 *
 * @algorithm
 * Dual-grain overlap-add with phasor-based positioning and triangle window
 * crossfade. Lagrange 4-point interpolation for high-quality sample retrieval.
 */
class PitchBendEffect : public BaseEffect {
 public:
  PitchBendEffect(juce::AudioProcessorValueTreeState& apvts)
      : BaseEffect(apvts) {
    // Store parameter pointers
    bendParam = processorState.getRawParameterValue("PitchBendBend");
    rangeParam = processorState.getRawParameterValue("PitchBendRange");
    dryWetParam = processorState.getRawParameterValue("PitchBendDryWet");

    // Register parameter listeners
    processorState.addParameterListener("PitchBendBend", this);
    processorState.addParameterListener("PitchBendRange", this);
    processorState.addParameterListener("PitchBendDryWet", this);
  }

  ~PitchBendEffect() override {
    processorState.removeParameterListener("PitchBendBend", this);
    processorState.removeParameterListener("PitchBendRange", this);
    processorState.removeParameterListener("PitchBendDryWet", this);
  }

  void prepareToPlay(double sampleRateIn, int samplesPerBlock,
                     int numChannelsIn) override {
    sampleRate = sampleRateIn;
    numChannels = numChannelsIn;

    // Power-of-2 buffer for efficient bit-masking (65536 samples = ~1.5 sec
    // at 44.1kHz)
    bufferSize = 65536;
    bufferMask = bufferSize - 1;

    // Initialize circular buffer
    circularBuffer.resize(numChannels);
    for (int ch = 0; ch < numChannels; ++ch) {
      circularBuffer[ch].resize(bufferSize, 0.0f);
    }

    // Initialize write position and phasor
    writePos = 0;
    phasor = 0.0f;

    // Default grain/window size: 40ms (good balance between quality and
    // latency)
    windowSizeSamples = static_cast<int>(sampleRate * 0.04);  // 40ms

    // Initialize smoothed values with 5ms ramp time
    float smoothingTime = 0.005f;
    bendSmoothed.reset(sampleRate, smoothingTime);
    dryWetSmoothed.reset(sampleRate, smoothingTime);

    // Set initial values
    updateLocalValues();
    bendSmoothed.setCurrentAndTargetValue(bendValue);
    dryWetSmoothed.setCurrentAndTargetValue(dryWetMix);

    // Reset state
    reset();
  }

  void processBlock(juce::AudioBuffer<float>& buffer) override {
    const int numSamples = buffer.getNumSamples();
    const int numBufferChannels =
        std::min(buffer.getNumChannels(), numChannels);

    if (numBufferChannels == 0 || numSamples == 0) return;

    // Update smoothed target values from atomic parameters
    if (bendParam) bendSmoothed.setTargetValue(*bendParam);
    if (dryWetParam) dryWetSmoothed.setTargetValue(*dryWetParam);

    // Get range in semitones from enum (0=2st, 1=12st, 2=24st)
    float rangeInSemitones = 12.0f;  // Default
    if (rangeParam) {
      int rangeIndex = static_cast<int>(*rangeParam);
      switch (rangeIndex) {
        case 0:
          rangeInSemitones = 2.0f;
          break;
        case 1:
          rangeInSemitones = 12.0f;
          break;
        case 2:
          rangeInSemitones = 24.0f;
          break;
        default:
          rangeInSemitones = 12.0f;
          break;
      }
    }

    // Store dry signal for mixing
    juce::AudioBuffer<float> dryBuffer;
    dryBuffer.makeCopyOf(buffer);

    // Process each sample
    for (int sample = 0; sample < numSamples; ++sample) {
      // Get smoothed parameter values (per-sample for click-free modulation)
      float currentBend = bendSmoothed.getNextValue();
      float currentDryWet = dryWetSmoothed.getNextValue();

      // Calculate target semitones and pitch ratio
      float targetSemitones = currentBend * rangeInSemitones;
      float pitchRatio = std::pow(2.0f, targetSemitones / 12.0f);

      // Calculate phasor delta
      // Phasor rate = (1 - pitchRatio) / windowSizeSamples
      float phasorDelta =
          (1.0f - pitchRatio) / static_cast<float>(windowSizeSamples);

      // Update phasor with wrapping [0, 1)
      phasor += phasorDelta;
      if (phasor >= 1.0f) phasor -= 1.0f;
      if (phasor < 0.0f) phasor += 1.0f;

      // Process each channel
      for (int channel = 0; channel < numBufferChannels; ++channel) {
        float* channelData = buffer.getWritePointer(channel);
        float inputSample = channelData[sample];

        // Add denormal protection bias
        inputSample += 1e-18f;

        // Write to circular buffer
        circularBuffer[channel][writePos] = inputSample;

        // Calculate dual read head positions (Grain A and Grain B, 180° apart)
        float offsetA = phasor * static_cast<float>(windowSizeSamples);
        float offsetB = std::fmod(phasor + 0.5f, 1.0f) *
                        static_cast<float>(windowSizeSamples);

        // Calculate absolute read positions relative to write position
        float readPosA = static_cast<float>(writePos) - offsetA;
        float readPosB = static_cast<float>(writePos) - offsetB;

        // Wrap to buffer bounds
        while (readPosA < 0.0f) readPosA += static_cast<float>(bufferSize);
        while (readPosB < 0.0f) readPosB += static_cast<float>(bufferSize);

        // Read samples with Lagrange 4-point interpolation
        float sampleA = lagrangeInterpolate(circularBuffer[channel], readPosA);
        float sampleB = lagrangeInterpolate(circularBuffer[channel], readPosB);

        // Triangle window crossfade based on phasor
        // Grain A: peaks at phasor=0.5, zero at phasor=0 and 1
        // Grain B: peaks at phasor=0 (or 1), zero at phasor=0.5
        float gainA = 1.0f - 2.0f * std::abs(phasor - 0.5f);
        float gainB =
            1.0f - 2.0f * std::abs(std::fmod(phasor + 0.5f, 1.0f) - 0.5f);

        // Combine grains
        float wetSample = (sampleA * gainA) + (sampleB * gainB);

        // Remove denormal bias
        wetSample -= 1e-18f;

        // Dry/wet mix
        float drySample = dryBuffer.getSample(channel, sample);
        channelData[sample] =
            wetSample * currentDryWet + drySample * (1.0f - currentDryWet);
      }

      // Advance write position with bit-mask wrapping
      writePos = (writePos + 1) & bufferMask;
    }
  }

  void reset() override {
    // Clear circular buffer
    for (auto& channelBuffer : circularBuffer) {
      std::fill(channelBuffer.begin(), channelBuffer.end(), 0.0f);
    }

    // Reset positions
    writePos = 0;
    phasor = 0.0f;

    // Reset smoothed values
    bendSmoothed.reset(sampleRate, 0.005);
    dryWetSmoothed.reset(sampleRate, 0.005);
    updateLocalValues();
    bendSmoothed.setCurrentAndTargetValue(bendValue);
    dryWetSmoothed.setCurrentAndTargetValue(dryWetMix);
  }

  void setParameterValue(int paramIndex, float normalizedValue) override {
    switch (paramIndex) {
      case 0:  // Bend: -1.0 to +1.0
        bendValue = normalizedValue * 2.0f - 1.0f;
        bendSmoothed.setTargetValue(bendValue);
        break;
      case 1:  // Range: 0, 1, 2 (enum)
        rangeIndex = static_cast<int>(normalizedValue * 2.0f);
        break;
      case 2:  // DryWet: 0.0 to 1.0
        dryWetMix = normalizedValue;
        dryWetSmoothed.setTargetValue(dryWetMix);
        break;
      default:
        break;
    }
  }

  float getParameterValue(int paramIndex) const override {
    switch (paramIndex) {
      case 0:
        return (bendValue + 1.0f) / 2.0f;  // Convert back to 0-1
      case 1:
        return static_cast<float>(rangeIndex) / 2.0f;
      case 2:
        return dryWetMix;
      default:
        return 0.0f;
    }
  }

  void processTrackBlock(
      const juce::AudioBuffer<float>& inputBuffer,
      juce::AudioBuffer<float>& outputBuffer, int numSamples,
      int trackPlayPosition, int loopLengthInSamples, double samplesPerBeat,
      const juce::AudioPlayHead::CurrentPositionInfo& posInfo) override {
    // Not used for input effects
    juce::ignoreUnused(inputBuffer, outputBuffer, numSamples, trackPlayPosition,
                       loopLengthInSamples, samplesPerBeat, posInfo);
  }

  void updateTempo(double bpm, double sampleRateIn, int loopLength) override {
    // Not tempo-synced
    juce::ignoreUnused(bpm, sampleRateIn, loopLength);
  }

 private:
  void parameterChanged(const juce::String& parameterID,
                        float newValue) override {
    if (parameterID == "PitchBendBend") {
      bendValue = newValue;
      bendSmoothed.setTargetValue(newValue);
    } else if (parameterID == "PitchBendRange") {
      rangeIndex = static_cast<int>(newValue);
    } else if (parameterID == "PitchBendDryWet") {
      dryWetMix = newValue;
      dryWetSmoothed.setTargetValue(newValue);
    }
  }

  void updateLocalValues() {
    if (bendParam) bendValue = *bendParam;
    if (rangeParam) rangeIndex = static_cast<int>(*rangeParam);
    if (dryWetParam) dryWetMix = *dryWetParam;
  }

  /**
   * @brief Lagrange 4-point interpolation for high-quality sample retrieval
   *
   * Uses cubic interpolation for smoother results than linear interpolation.
   * Accesses 4 samples (x-1, x, x+1, x+2) for each output sample.
   */
  float lagrangeInterpolate(const std::vector<float>& buffer,
                            float position) const {
    // Get integer and fractional parts
    int pos0 = static_cast<int>(position);
    float frac = position - static_cast<float>(pos0);

    // Get 4 samples for cubic interpolation (indices -1, 0, 1, 2 relative to
    // pos0)
    int posM1 = (pos0 - 1) & bufferMask;
    int pos1 = (pos0 + 1) & bufferMask;
    int pos2 = (pos0 + 2) & bufferMask;
    pos0 = pos0 & bufferMask;

    float xm1 = buffer[posM1];
    float x0 = buffer[pos0];
    float x1 = buffer[pos1];
    float x2 = buffer[pos2];

    // Lagrange 4-point interpolation coefficients
    float c0 = x0;
    float c1 = x1 - (1.0f / 3.0f) * xm1 - 0.5f * x0 - (1.0f / 6.0f) * x2;
    float c2 = 0.5f * (xm1 + x1) - x0;
    float c3 = (1.0f / 6.0f) * (x2 - xm1) + 0.5f * (x0 - x1);

    // Evaluate polynomial: c0 + c1*frac + c2*frac^2 + c3*frac^3
    return ((c3 * frac + c2) * frac + c1) * frac + c0;
  }

  // Parameter pointers
  std::atomic<float>* bendParam = nullptr;
  std::atomic<float>* rangeParam = nullptr;
  std::atomic<float>* dryWetParam = nullptr;

  // Local cached parameter values
  double sampleRate = 44100.0;
  int numChannels = 2;
  float bendValue = 0.0f;  // -1.0 to +1.0
  int rangeIndex = 1;      // 0=2st, 1=12st, 2=24st
  float dryWetMix = 1.0f;  // 0.0 to 1.0

  // Smoothed parameters for click-free modulation
  juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> bendSmoothed;
  juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> dryWetSmoothed;

  // Circular buffer - power-of-2 for bit-mask efficiency
  std::vector<std::vector<float>> circularBuffer;
  int bufferSize = 65536;
  int bufferMask = 65535;  // bufferSize - 1 for & masking
  int writePos = 0;

  // Grain window parameters
  int windowSizeSamples = 1764;  // ~40ms at 44.1kHz
  float phasor = 0.0f;           // 0.0 to 1.0, controls grain positioning

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PitchBendEffect)
};

}  // namespace VirtualLoopStationEffects