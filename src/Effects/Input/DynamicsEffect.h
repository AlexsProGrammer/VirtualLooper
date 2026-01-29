#pragma once

#include <JuceHeader.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

#include "../BaseEffect.h"

namespace VirtualLoopStationEffects {

/**
 * @brief Professional Dynamics Effect with Sidechain Filtering
 *
 * Implements high-quality compression/limiting with:
 * - 3 simple modes: Natural, Punch, Limiter
 * - Sidechain highpass filter to prevent bass pumping
 * - Stereo linking for stable stereo image
 * - Auto-makeup gain for consistent perceived volume
 * - One-knob Amount control for easy operation
 * - Parameter smoothing for glitch-free automation
 * - Output safety limiter
 *
 * Signal flow:
 * Input → Sidechain(HPF) → Envelope → StereoLink → GainCalc → Apply →
 * AutoMakeup → Limiter → Output
 */
class DynamicsEffect : public BaseEffect {
 public:
  // Simplified dynamics modes
  enum class DynamicsMode {
    Natural = 0,  // Transparent, musical compression
    Punch = 1,    // Aggressive, percussive
    Limiter = 2   // Brickwall limiting
  };

  DynamicsEffect(juce::AudioProcessorValueTreeState& apvts)
      : BaseEffect(apvts) {
    // Get raw parameter pointers
    modeParam = processorState.getRawParameterValue("Dynamics_Mode");
    amountParam = processorState.getRawParameterValue("Dynamics_Amount");
    outputParam = processorState.getRawParameterValue("Dynamics_Output");

    updateLocalValues();

    // Register parameter listeners
    processorState.addParameterListener("Dynamics_Mode", this);
    processorState.addParameterListener("Dynamics_Amount", this);
    processorState.addParameterListener("Dynamics_Output", this);
  }

  ~DynamicsEffect() override {
    processorState.removeParameterListener("Dynamics_Mode", this);
    processorState.removeParameterListener("Dynamics_Amount", this);
    processorState.removeParameterListener("Dynamics_Output", this);
  }

  void prepareToPlay(double sampleRateIn, int samplesPerBlock,
                     int numChannelsIn) override {
    sampleRate = sampleRateIn;
    numChannels = numChannelsIn;

    // Initialize sidechain highpass filters (100Hz) per channel
    auto scHPCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(
        sampleRate, 100.0f, 0.707f);
    sidechainHPFilters.clear();
    for (int ch = 0; ch < numChannels; ++ch) {
      sidechainHPFilters.push_back(
          std::make_unique<juce::dsp::IIR::Filter<float>>());
      sidechainHPFilters.back()->coefficients = scHPCoeffs;
    }

    // Initialize envelope followers (one per channel for stereo linking)
    envelopeFollowers.resize(static_cast<size_t>(numChannels), 0.0f);

    // Initialize parameter smoothing (30ms)
    const float smoothingTime = 0.03f;
    thresholdSmoothed.reset(sampleRate, smoothingTime);
    ratioSmoothed.reset(sampleRate, smoothingTime);
    makeupSmoothed.reset(sampleRate, smoothingTime);
    outputSmoothed.reset(sampleRate, smoothingTime);

    // Set initial values
    updateCompressionParams();
    thresholdSmoothed.setCurrentAndTargetValue(currentThreshold);
    ratioSmoothed.setCurrentAndTargetValue(currentRatio);
    makeupSmoothed.setCurrentAndTargetValue(calculateAutoMakeup());
    outputSmoothed.setCurrentAndTargetValue(outputGainLinear);

    // Calculate envelope coefficients based on mode
    updateEnvelopeCoeffs();
  }

  void processBlock(juce::AudioBuffer<float>& buffer) override {
    const int numSamples = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();

    if (numCh == 0 || numSamples == 0) return;

    // Update compression parameters from Amount
    updateCompressionParams();

    // Get current mode settings
    float attackCoeff = currentAttackCoeff;
    float releaseCoeff = currentReleaseCoeff;

    // Process sample by sample for accurate envelope following
    for (int i = 0; i < numSamples; ++i) {
      // Get smoothed values
      float threshold = thresholdSmoothed.getNextValue();
      float ratio = ratioSmoothed.getNextValue();
      float makeup = makeupSmoothed.getNextValue();
      float outputGain = outputSmoothed.getNextValue();

      // 1. Detect peak level across all channels (stereo linking)
      float peakLevel = 0.0f;
      for (int ch = 0; ch < numCh; ++ch) {
        float sample = buffer.getSample(ch, i);

        // Apply sidechain HPF (prevents bass pumping)
        if (ch < static_cast<int>(sidechainHPFilters.size())) {
          sample = sidechainHPFilters[static_cast<size_t>(ch)]->processSample(
              sample);
        }

        // Track peak (absolute value)
        peakLevel = std::max(peakLevel, std::abs(sample));
      }

      // 2. Convert to dB
      float peakDB =
          (peakLevel > 1e-10f) ? 20.0f * std::log10(peakLevel) : -100.0f;

      // 3. Calculate gain reduction
      float gainReductionDB = 0.0f;
      if (peakDB > threshold) {
        // Compression formula: excess * (1 - 1/ratio)
        float excess = peakDB - threshold;
        gainReductionDB = excess * (1.0f - 1.0f / ratio);
      }

      // 4. Apply envelope (attack/release ballistics) with stereo linking
      // Use max envelope across channels for stable stereo image
      float targetEnvelope = gainReductionDB;
      for (int ch = 0;
           ch < numCh && ch < static_cast<int>(envelopeFollowers.size());
           ++ch) {
        float& envelope = envelopeFollowers[static_cast<size_t>(ch)];
        float coeff = (targetEnvelope > envelope) ? attackCoeff : releaseCoeff;
        envelope = envelope + coeff * (targetEnvelope - envelope);
      }

      // Get max envelope for stereo linking
      float linkedEnvelope = 0.0f;
      for (int ch = 0;
           ch < numCh && ch < static_cast<int>(envelopeFollowers.size());
           ++ch) {
        linkedEnvelope = std::max(linkedEnvelope,
                                  envelopeFollowers[static_cast<size_t>(ch)]);
      }

      // 5. Convert gain reduction to linear gain
      float gainLinear = juce::Decibels::decibelsToGain(-linkedEnvelope);

      // 6. Apply gain to all channels (with makeup and output)
      float totalGain = gainLinear * makeup * outputGain;

      for (int ch = 0; ch < numCh; ++ch) {
        float sample = buffer.getSample(ch, i);
        sample *= totalGain;

        // Soft limiter for safety
        sample = softLimit(sample);

        buffer.setSample(ch, i, sample);
      }
    }
  }

  void reset() override {
    for (auto& f : sidechainHPFilters)
      if (f) f->reset();

    std::fill(envelopeFollowers.begin(), envelopeFollowers.end(), 0.0f);

    thresholdSmoothed.reset(sampleRate, 0.03f);
    ratioSmoothed.reset(sampleRate, 0.03f);
    makeupSmoothed.reset(sampleRate, 0.03f);
    outputSmoothed.reset(sampleRate, 0.03f);
  }

  void setParameterValue(int paramIndex, float normalizedValue) override {
    switch (paramIndex) {
      case 0:  // Mode (0-2)
        dynamicsMode = static_cast<DynamicsMode>(
            static_cast<int>(normalizedValue * 2.0f + 0.5f));
        updateEnvelopeCoeffs();
        break;
      case 1:  // Amount (0-100%)
        amountValue = normalizedValue * 100.0f;
        updateCompressionParams();
        break;
      case 2:  // Output (-12 to +12 dB)
        outputGainDB = (normalizedValue - 0.5f) * 24.0f;
        outputGainLinear = juce::Decibels::decibelsToGain(outputGainDB);
        outputSmoothed.setCurrentAndTargetValue(outputGainLinear);
        break;
    }
  }

  float getParameterValue(int paramIndex) const override {
    switch (paramIndex) {
      case 0:
        return static_cast<float>(static_cast<int>(dynamicsMode)) / 2.0f;
      case 1:
        return amountValue / 100.0f;
      case 2:
        return (outputGainDB + 12.0f) / 24.0f;
      default:
        return 0.0f;
    }
  }

  void processTrackBlock(
      const juce::AudioBuffer<float>&, juce::AudioBuffer<float>&, int, int, int,
      double, const juce::AudioPlayHead::CurrentPositionInfo&) override {}

  void updateTempo(double, double, int) override {}

 private:
  void parameterChanged(const juce::String& parameterID,
                        float newValue) override {
    if (parameterID == "Dynamics_Mode") {
      dynamicsMode = static_cast<DynamicsMode>(static_cast<int>(newValue));
      updateEnvelopeCoeffs();
    } else if (parameterID == "Dynamics_Amount") {
      amountValue = newValue;
      updateCompressionParams();
    } else if (parameterID == "Dynamics_Output") {
      outputGainDB = newValue;
      outputGainLinear = juce::Decibels::decibelsToGain(outputGainDB);
      outputSmoothed.setTargetValue(outputGainLinear);
    }
  }

  void updateLocalValues() {
    if (modeParam)
      dynamicsMode = static_cast<DynamicsMode>(static_cast<int>(*modeParam));
    if (amountParam) amountValue = *amountParam;
    if (outputParam) {
      outputGainDB = *outputParam;
      outputGainLinear = juce::Decibels::decibelsToGain(outputGainDB);
    }
  }

  void updateCompressionParams() {
    // One-knob Amount mapping (0-100%)
    // Amount 0% = threshold -10dB, ratio 2:1 (gentle)
    // Amount 100% = threshold -40dB, ratio 12:1 (heavy)
    float normalizedAmount = amountValue / 100.0f;

    currentThreshold = juce::jmap(normalizedAmount, -10.0f, -40.0f);
    currentRatio = juce::jmap(normalizedAmount, 2.0f, 12.0f);

    thresholdSmoothed.setTargetValue(currentThreshold);
    ratioSmoothed.setTargetValue(currentRatio);

    // Update auto-makeup gain
    makeupSmoothed.setTargetValue(calculateAutoMakeup());
  }

  void updateEnvelopeCoeffs() {
    float attackMs, releaseMs;

    switch (dynamicsMode) {
      case DynamicsMode::Natural:
        attackMs = 10.0f;
        releaseMs = 100.0f;
        break;
      case DynamicsMode::Punch:
        attackMs = 2.0f;
        releaseMs = 50.0f;
        break;
      case DynamicsMode::Limiter:
        attackMs = 0.1f;
        releaseMs = 30.0f;
        break;
      default:
        attackMs = 10.0f;
        releaseMs = 100.0f;
    }

    // Convert ms to one-pole filter coefficients
    if (sampleRate > 0) {
      currentAttackCoeff =
          1.0f - std::exp(-1.0f /
                          (attackMs * 0.001f * static_cast<float>(sampleRate)));
      currentReleaseCoeff =
          1.0f - std::exp(-1.0f / (releaseMs * 0.001f *
                                   static_cast<float>(sampleRate)));
    }
  }

  float calculateAutoMakeup() const {
    // Auto-makeup formula: compensate for typical gain reduction
    // makeup = -threshold * (1 - 1/ratio) / 2
    float avgReduction =
        -currentThreshold * (1.0f - 1.0f / currentRatio) / 2.0f;
    return juce::Decibels::decibelsToGain(avgReduction *
                                          0.7f);  // 70% compensation
  }

  float softLimit(float sample) const {
    const float threshold = 0.95f;
    if (std::abs(sample) > threshold) {
      float sign = (sample > 0.0f) ? 1.0f : -1.0f;
      float excess = std::abs(sample) - threshold;
      return sign * (threshold + std::tanh(excess * 5.0f) * (1.0f - threshold));
    }
    return sample;
  }

  //==========================================================================
  // Member Variables
  //==========================================================================

  // Parameter pointers
  std::atomic<float>* modeParam = nullptr;
  std::atomic<float>* amountParam = nullptr;
  std::atomic<float>* outputParam = nullptr;

  // Local parameter values
  double sampleRate = 44100.0;
  int numChannels = 2;

  DynamicsMode dynamicsMode = DynamicsMode::Natural;
  float amountValue = 50.0f;
  float outputGainDB = 0.0f;
  float outputGainLinear = 1.0f;

  // Compression parameters (derived from Amount)
  float currentThreshold = -25.0f;
  float currentRatio = 4.0f;

  // Envelope coefficients (derived from Mode)
  float currentAttackCoeff = 0.01f;
  float currentReleaseCoeff = 0.001f;

  // Smoothed parameters
  juce::SmoothedValue<float> thresholdSmoothed;
  juce::SmoothedValue<float> ratioSmoothed;
  juce::SmoothedValue<float> makeupSmoothed;
  juce::SmoothedValue<float> outputSmoothed;

  // DSP objects
  std::vector<std::unique_ptr<juce::dsp::IIR::Filter<float>>>
      sidechainHPFilters;
  std::vector<float> envelopeFollowers;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DynamicsEffect)
};

}  // namespace VirtualLoopStationEffects