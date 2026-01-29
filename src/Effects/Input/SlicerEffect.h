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
    // Get parameter pointers
    patternParam = processorState.getRawParameterValue("Slicer_Pattern");
    rateParam = processorState.getRawParameterValue("Slicer_Rate");
    depthParam = processorState.getRawParameterValue("Slicer_Depth");
    smoothParam = processorState.getRawParameterValue("Slicer_Smooth");

    // Register listeners
    processorState.addParameterListener("Slicer_Pattern", this);
    processorState.addParameterListener("Slicer_Rate", this);
    processorState.addParameterListener("Slicer_Depth", this);
    processorState.addParameterListener("Slicer_Smooth", this);

    // Initialize patterns as bitmasks (16 bits each)
    initializePatterns();

    updateLocalValues();
    juce::Logger::writeToLog("SlicerEffect initialized");
  }

  ~SlicerEffect() override {
    processorState.removeParameterListener("Slicer_Pattern", this);
    processorState.removeParameterListener("Slicer_Rate", this);
    processorState.removeParameterListener("Slicer_Depth", this);
    processorState.removeParameterListener("Slicer_Smooth", this);
  }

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

  void setParameterValue(int paramIndex, float normalizedValue) override {
    switch (paramIndex) {
      case 0:  // Pattern (0-19)
        patternIndex = static_cast<int>(normalizedValue * 19.0f + 0.5f);
        patternIndex = juce::jlimit(0, 19, patternIndex);
        break;
      case 1:  // Rate (enum 0-4)
        rateDivision = static_cast<RateDivision>(
            static_cast<int>(normalizedValue * 4.0f + 0.5f));
        break;
      case 2:  // Depth (0-100%)
        depth = normalizedValue * 100.0f;
        break;
      case 3:  // Smooth (0-50ms)
        smoothMs = normalizedValue * 50.0f;
        break;
    }
  }

  float getParameterValue(int paramIndex) const override {
    switch (paramIndex) {
      case 0:
        return static_cast<float>(patternIndex) / 19.0f;
      case 1:
        return static_cast<float>(rateDivision) / 4.0f;
      case 2:
        return depth / 100.0f;
      case 3:
        return smoothMs / 50.0f;
      default:
        return 0.0f;
    }
  }

  void processTrackBlock(
      const juce::AudioBuffer<float>& fullLoopBuffer,
      juce::AudioBuffer<float>& outputBuffer, int numSamples,
      int trackPlayPosition, int loopLengthInSamples, double /*samplesPerBeat*/,
      const juce::AudioPlayHead::CurrentPositionInfo& /*posInfo*/) override {
    if (sampleRate <= 0.0) return;

    const int channels = juce::jmin(outputBuffer.getNumChannels(), numChannels);
    const int inputChannels = fullLoopBuffer.getNumChannels();

    // Update smoothed parameter targets
    smoothedDepth.setTargetValue(depth);
    smoothedSmoothMs.setTargetValue(smoothMs);

    // Calculate step duration in samples
    double stepDurationSamples = calculateStepDurationSamples();
    if (stepDurationSamples <= 0) stepDurationSamples = 1.0;

    // Pattern length in samples
    double patternLengthSamples = stepDurationSamples * 16.0;

    // Process each sample
    for (int sample = 0; sample < numSamples; ++sample) {
      // Get smoothed parameters
      const float currentDepth = smoothedDepth.getNextValue() / 100.0f;
      const float currentSmoothMs = smoothedSmoothMs.getNextValue();

      // Calculate smoothing coefficient
      float smoothCoeff = 1.0f;
      if (currentSmoothMs > 0.0f) {
        float timeConstant = currentSmoothMs * 0.001f;
        smoothCoeff =
            1.0f -
            std::exp(-1.0f / (static_cast<float>(sampleRate) * timeConstant));
      }

      // Calculate absolute position in the loop
      long long currentPos = static_cast<long long>(trackPlayPosition) + sample;

      // Calculate phase relative to pattern length
      // We want the pattern to repeat aligned with the grid
      double positionInPattern =
          std::fmod(static_cast<double>(currentPos), patternLengthSamples);

      // Calculate current step index (0-15)
      int stepIndex =
          static_cast<int>(positionInPattern / stepDurationSamples) % 16;

      // Get step state from bitmask
      bool stepOn = getStepState(patternIndex, stepIndex);

      // Target gain
      float targetGain = stepOn ? 1.0f : (1.0f - currentDepth);

      // Apply gain to all channels
      for (int channel = 0; channel < channels; ++channel) {
        float* channelData = outputBuffer.getWritePointer(channel);

        // Read input sample from full loop buffer (wrapping)
        int readPos = (currentPos % loopLengthInSamples);
        float inputSample =
            fullLoopBuffer.getSample(channel % inputChannels, readPos);

        // Smooth the gain
        smoothedGain[channel] +=
            smoothCoeff * (targetGain - smoothedGain[channel]);

        // Write output
        channelData[sample] = inputSample * smoothedGain[channel] + 1e-20f;
      }

      // Update local phasePosition to match (for visualization or switching
      // back to real-time) Note: This might jump, but it keeps the
      // 'processBlock' somewhat in sync if switched
      phasePosition = positionInPattern;
    }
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
    if (patternParam)
      patternIndex = juce::jlimit(0, 19, static_cast<int>(*patternParam));
    if (rateParam)
      rateDivision = static_cast<RateDivision>(static_cast<int>(*rateParam));
    if (depthParam) depth = *depthParam;
    if (smoothParam) smoothMs = *smoothParam;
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

    // Calculate step duration based on rate division
    // Each step is a fraction of a beat
    double stepsPerBeat = 1.0;

    switch (rateDivision) {
      case RateDivision::Quarter:
        stepsPerBeat = 1.0;  // 1 step per beat (pattern = 16 beats)
        break;
      case RateDivision::Eighth:
        stepsPerBeat = 2.0;  // 2 steps per beat (pattern = 8 beats)
        break;
      case RateDivision::Sixteenth:
        stepsPerBeat = 4.0;  // 4 steps per beat (pattern = 4 beats = 1 bar)
        break;
      case RateDivision::EighthTriplet:
        stepsPerBeat = 3.0;  // 3 steps per beat (triplet 8ths)
        break;
      case RateDivision::SixteenthTriplet:
        stepsPerBeat = 6.0;  // 6 steps per beat (triplet 16ths)
        break;
    }

    return samplesPerBeat / stepsPerBeat;
  }

  // Parameter pointers
  std::atomic<float>* patternParam = nullptr;
  std::atomic<float>* rateParam = nullptr;
  std::atomic<float>* depthParam = nullptr;
  std::atomic<float>* smoothParam = nullptr;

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