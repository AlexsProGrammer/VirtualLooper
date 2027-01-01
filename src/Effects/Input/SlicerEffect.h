#pragma once

#include <JuceHeader.h>

#include <array>
#include <cmath>

#include "../BaseEffect.h"

namespace VirtualLoopStationEffects {

/**
 * @brief RC-505 style Pattern Slicer - rhythmic gating effect.
 *
 * Applies 16-step rhythmic patterns to gate audio, creating chopped/stuttered
 * effects. Features edge smoothing to prevent clicks.
 */
class SlicerEffect : public BaseEffect {
 public:
  // Rate divisions (musical subdivisions)
  enum class RateDivision {
    Quarter = 0,      // 1/4 note
    Eighth,           // 1/8 note
    Sixteenth,        // 1/16 note
    EighthTriplet,    // 1/8T
    SixteenthTriplet  // 1/16T
  };

  SlicerEffect(juce::AudioProcessorValueTreeState& apvts) : BaseEffect(apvts) {
    initializePatterns();
    updateLocalValues();
  }

  ~SlicerEffect() override = default;

  void prepareToPlay(double sampleRateIn, int samplesPerBlockIn,
                     int numChannelsIn) override {
    sampleRate = sampleRateIn;
    this->samplesPerBlock = samplesPerBlockIn;
    numChannels = numChannelsIn;

    juce::Logger::writeToLog("SlicerEffect::prepareToPlay - sampleRate: " +
                             juce::String(sampleRate) +
                             ", channels: " + juce::String(numChannels));

    // Setup smoothed values
    const double smoothTime = 0.05;
    smoothedDepth.reset(sampleRate, smoothTime);
    smoothedSmoothMs.reset(sampleRate, 0.01);

    // Set initial values
    updateLocalValues();
    smoothedDepth.setCurrentAndTargetValue(depth);
    smoothedSmoothMs.setCurrentAndTargetValue(smoothMs);

    // Reset gain smoother for click prevention
    for (int i = 0; i < 2; ++i) {
      smoothedGain[i] = 1.0f;
    }

    reset();
  }

  void processBlock(juce::AudioBuffer<float>& buffer) override {
    if (sampleRate <= 0.0) return;

    const int numSamples = buffer.getNumSamples();
    const int channels = juce::jmin(buffer.getNumChannels(), numChannels);

    // Update smoothed parameter targets
    smoothedDepth.setTargetValue(depth);
    smoothedSmoothMs.setTargetValue(smoothMs);

    // Calculate step duration in samples
    double stepDurationSamples = calculateStepDurationSamples();
    if (stepDurationSamples <= 0) stepDurationSamples = 1.0;

    // Process each sample
    for (int sample = 0; sample < numSamples; ++sample) {
      // Get smoothed parameters
      const float currentDepth = smoothedDepth.getNextValue() / 100.0f;
      const float currentSmoothMs = smoothedSmoothMs.getNextValue();

      // Calculate smoothing coefficient (one-pole filter)
      float smoothCoeff = 1.0f;
      if (currentSmoothMs > 0.0f) {
        float timeConstant = currentSmoothMs * 0.001f;
        smoothCoeff =
            1.0f -
            std::exp(-1.0f / (static_cast<float>(sampleRate) * timeConstant));
      }

      // Calculate current step index (0-15)
      int stepIndex =
          static_cast<int>(phasePosition / stepDurationSamples) % 16;

      // Get step state from bitmask
      bool stepOn = getStepState(patternIndex, stepIndex);

      // Target gain: 1.0 when on, (1-depth) when off
      float targetGain = stepOn ? 1.0f : (1.0f - currentDepth);

      // Apply gain to all channels with per-sample smoothing
      for (int channel = 0; channel < channels; ++channel) {
        float* channelData = buffer.getWritePointer(channel);

        // Smooth the gain to prevent clicks
        smoothedGain[channel] +=
            smoothCoeff * (targetGain - smoothedGain[channel]);

        // Apply gain with denormal protection
        float inputSample = channelData[sample];
        channelData[sample] = inputSample * smoothedGain[channel] + 1e-20f;
      }

      // Advance phase
      phasePosition += 1.0;

      // Wrap phase at pattern length (16 steps)
      double patternLength = stepDurationSamples * 16.0;
      while (phasePosition >= patternLength) {
        phasePosition -= patternLength;
      }
    }
  }

  void reset() override {
    phasePosition = 0.0;
    for (int i = 0; i < 2; ++i) {
      smoothedGain[i] = 1.0f;
    }

    if (sampleRate > 0.0) {
      smoothedDepth.reset(sampleRate, 0.05);
      smoothedSmoothMs.reset(sampleRate, 0.01);
    }
  }

  void setParameterValue(int paramIndex, float value) override {
    if (parameterBank != nullptr)
      parameterBank->set(boundEffectId, static_cast<size_t>(paramIndex), value);

    switch (paramIndex) {
      case 0:  // Pattern (0..19)
        patternIndex = juce::jlimit(0, 19, juce::roundToInt(value));
        break;
      case 1:  // Rate (enum 0..4)
        rateDivision =
            static_cast<RateDivision>(juce::jlimit(0, 4, juce::roundToInt(value)));
        break;
      case 2:  // Depth (0..100%)
        depth = juce::jlimit(0.0f, 100.0f, value);
        break;
      case 3:  // Smooth (0..50ms)
        smoothMs = juce::jlimit(0.0f, 50.0f, value);
        break;
      default:
        break;
    }
  }

  float getParameterValue(int paramIndex) const override {
    if (parameterBank != nullptr)
      return parameterBank->get(boundEffectId, static_cast<size_t>(paramIndex));

    switch (paramIndex) {
      case 0: return static_cast<float>(patternIndex);
      case 1: return static_cast<float>(rateDivision);
      case 2: return depth;
      case 3: return smoothMs;
      default: return 0.0f;
    }
  }

  void process(juce::AudioBuffer<float>& audio,
               const VirtualLooper::ProcessContext& ctx) override {
    const double sr = (ctx.sampleRate > 0.0) ? ctx.sampleRate : sampleRate;
    if (sr <= 0.0) return;

    const int numSamples = audio.getNumSamples();
    const int channels = juce::jmin(audio.getNumChannels(), numChannels);
    if (numSamples <= 0 || channels <= 0) return;

    smoothedDepth.setTargetValue(depth);
    smoothedSmoothMs.setTargetValue(smoothMs);

    const double stepsPerBeat =
        VirtualLooper::slicerStepsPerBeat(static_cast<int>(rateDivision));
    const double samplesPerBeat =
        (ctx.samplesPerBeat > 0.0)
            ? ctx.samplesPerBeat
            : (tempoBPM > 0.0 ? (sr * 60.0 / tempoBPM) : (sr * 0.5));
    const double stepDurationSamples = juce::jmax(1.0, samplesPerBeat / stepsPerBeat);
    const double patternLengthSamples = stepDurationSamples * 16.0;

    // Derive starting phase from transport beat position (input FX) or loop
    // position (track FX) so slicing stays locked to the loop start (A2).
    double baseSamplePos = (ctx.loopLengthInSamples > 0)
                               ? static_cast<double>(ctx.loopPosition)
                               : (ctx.beatPosition * samplesPerBeat);
    if (baseSamplePos < 0.0) baseSamplePos = 0.0;

    for (int sample = 0; sample < numSamples; ++sample) {
      const float currentDepth = smoothedDepth.getNextValue() / 100.0f;
      const float currentSmoothMs = smoothedSmoothMs.getNextValue();

      float smoothCoeff = 1.0f;
      if (currentSmoothMs > 0.0f) {
        const float timeConstant = currentSmoothMs * 0.001f;
        smoothCoeff =
            1.0f - std::exp(-1.0f / (static_cast<float>(sr) * timeConstant));
      }

      const double posInPattern =
          std::fmod(baseSamplePos + static_cast<double>(sample),
                    patternLengthSamples);
      const int stepIndex =
          static_cast<int>(posInPattern / stepDurationSamples) % 16;

      const bool stepOn = getStepState(patternIndex, stepIndex);
      const float targetGain = stepOn ? 1.0f : (1.0f - currentDepth);

      // Process incoming audio IN PLACE — no fullLoopBuffer read (H10/H11).
      for (int channel = 0; channel < channels; ++channel) {
        float* channelData = audio.getWritePointer(channel);
        smoothedGain[channel] +=
            smoothCoeff * (targetGain - smoothedGain[channel]);
        channelData[sample] = channelData[sample] * smoothedGain[channel];
      }

      phasePosition = posInPattern;
    }
  }

  void processTrackBlock(
      const juce::AudioBuffer<float>& /*fullLoopBuffer*/,
      juce::AudioBuffer<float>& outputBuffer, int /*numSamples*/,
      int trackPlayPosition, int loopLengthInSamples, double samplesPerBeat,
      const juce::AudioPlayHead::CurrentPositionInfo& /*posInfo*/) override {
    VirtualLooper::ProcessContext ctx;
    ctx.sampleRate = sampleRate;
    ctx.samplesPerBeat = samplesPerBeat;
    ctx.loopLengthInSamples = loopLengthInSamples;
    ctx.loopPosition = trackPlayPosition;
    process(outputBuffer, ctx);
  }

  void updateTempo(double bpm, double sr, int loopLength) override {
    juce::ignoreUnused(sr, loopLength);
    tempoBPM = bpm;
  }

 private:
  void parameterChanged(const juce::String& parameterID,
                        float newValue) override {
    if (parameterID == "Slicer_Pattern") {
      patternIndex = juce::jlimit(0, 19, static_cast<int>(newValue));
    } else if (parameterID == "Slicer_Rate") {
      rateDivision = static_cast<RateDivision>(static_cast<int>(newValue));
    } else if (parameterID == "Slicer_Depth") {
      depth = newValue;
    } else if (parameterID == "Slicer_Smooth") {
      smoothMs = newValue;
    }
  }

  void updateLocalValues() {
    if (parameterBank == nullptr) return;
    patternIndex = juce::jlimit(0, 19, getBankParamInt(0));
    rateDivision = static_cast<RateDivision>(juce::jlimit(0, 4, getBankParamInt(1)));
    depth = getBankParam(2);
    smoothMs = getBankParam(3);
  }

  void initializePatterns() {
    // 20 patterns as 16-bit bitmasks (bit 15 = step 0, bit 0 = step 15)
    // 1 = gate open, 0 = gate closed
    // Read left to right: step 0, 1, 2, ... 15

    // Basic patterns
    patterns[0] = 0b1000100010001000;  // P01: Quarter notes
    patterns[1] = 0b1100110011001100;  // P02: 8th note pairs
    patterns[2] = 0b1010101010101010;  // P03: 16th notes (basic)
    patterns[3] = 0b1111000011110000;  // P04: Half measures
    patterns[4] = 0b1000000010000000;  // P05: Sparse (2 hits)
    patterns[5] = 0b1100100011001000;  // P06: Syncopated
    patterns[6] = 0b1010100010101000;  // P07: Dotted feel
    patterns[7] = 0b1110111011101110;  // P08: Dense 3+1
    patterns[8] = 0b1001100110011001;  // P09: Swing feel
    patterns[9] = 0b1101101011011010;  // P10: Complex groove

    // Trance/EDM patterns
    patterns[10] = 0b1011101110111011;  // P11: Trance gate 1
    patterns[11] = 0b1111111100000000;  // P12: First half
    patterns[12] = 0b1000000000000001;  // P13: Bookends
    patterns[13] = 0b1000000110000001;  // P14: Sparse symmetrical
    patterns[14] = 0b1000100000100010;  // P15: Offset quarters
    patterns[15] = 0b1001001001001001;  // P16: Triplet feel
    patterns[16] = 0b1010010110100101;  // P17: Complex triplet
    patterns[17] = 0b1010101000000000;  // P18: Front half 16ths
    patterns[18] = 0b1111111111111111;  // P19: All on (bypass)
    patterns[19] = 0b1110001110001110;  // P20: Dub stutter
  }

  bool getStepState(int pattern, int step) const {
    if (pattern < 0 || pattern >= 20 || step < 0 || step >= 16) return true;
    // Bit 15 is step 0, bit 0 is step 15
    return (patterns[pattern] & (1 << (15 - step))) != 0;
  }

  double calculateStepDurationSamples() const {
    if (tempoBPM <= 0.0 || sampleRate <= 0.0)
      return sampleRate * 0.125;  // Default 1/8 at 120

    double beatsPerSecond = tempoBPM / 60.0;
    double samplesPerBeat = sampleRate / beatsPerSecond;
    double stepsPerBeat =
        VirtualLooper::slicerStepsPerBeat(static_cast<int>(rateDivision));
    return samplesPerBeat / stepsPerBeat;
  }

  // State
  double sampleRate = 44100.0;
  int numChannels = 2;
  int samplesPerBlock = 512;
  double tempoBPM = 120.0;
  double phasePosition = 0.0;

  // Parameters
  int patternIndex = 0;
  RateDivision rateDivision = RateDivision::Sixteenth;
  float depth = 100.0f;   // 0-100%
  float smoothMs = 5.0f;  // 0-50ms

  // Pattern storage (20 patterns, 16 steps each as bitmask)
  std::array<uint16_t, 20> patterns{};

  // Smoothed values
  juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedDepth;
  juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>
      smoothedSmoothMs;
  float smoothedGain[2] = {1.0f, 1.0f};
};

}  // namespace VirtualLoopStationEffects