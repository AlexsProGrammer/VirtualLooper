#pragma once

#include <JuceHeader.h>

#include "../BaseEffect.h"

namespace VirtualLoopStationEffects {

/**
 * @brief Professional Multi-Mode Filter Effect
 *
 * Uses JUCE's StateVariableTPTFilter for superior audio quality.
 * TPT (Topology Preserving Transform) provides:
 * - Better frequency response near Nyquist
 * - Stable under fast parameter modulation
 * - Smooth filter sweeps without artifacts
 *
 * Supported filter types:
 * - Low-pass: Attenuates frequencies above cutoff
 * - High-pass: Attenuates frequencies below cutoff
 * - Band-pass: Isolates frequencies around cutoff
 * - Notch: Removes frequencies around cutoff
 *
 * @parameters (UI simplified to 3 essential controls)
 * - Type: Filter type (LP/HP/BP/Notch)
 * - Freq: Cutoff/center frequency (20Hz - 20kHz)
 * - Mix: Dry/wet blend (0-1)
 */
class FilterEffect : public BaseEffect {
 public:
  FilterEffect(juce::AudioProcessorValueTreeState& apvts) : BaseEffect(apvts) {
    updateLocalValues();
  }

  ~FilterEffect() override = default;

  void prepareToPlay(double sampleRateIn, int samplesPerBlock,
                     int numChannelsIn) override {
    sampleRate = sampleRateIn;
    numChannels = numChannelsIn;

    // Prepare filter
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32>(samplesPerBlock);
    spec.numChannels = static_cast<juce::uint32>(numChannels);

    filter.prepare(spec);

    // Set fixed resonance (Butterworth/flat response)
    filter.setResonance(FIXED_RESONANCE);

    // Initialize smoothed values
    // Use multiplicative smoothing for frequency (better for log scale)
    smoothedCutoff.reset(sampleRate, 0.02);  // 20ms smoothing
    smoothedCutoff.setCurrentAndTargetValue(cutoffFreqHz);

    smoothedMix.reset(sampleRate, 0.02);  // 20ms smoothing
    smoothedMix.setCurrentAndTargetValue(dryWetMix);

    // Pre-allocate dry buffer
    dryBuffer.setSize(numChannels, samplesPerBlock);

    // Set initial filter state
    updateFilterType();
    filter.setCutoffFrequency(cutoffFreqHz);

    reset();
  }

  void processBlock(juce::AudioBuffer<float>& buffer) override {
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int bufferChannels = buffer.getNumChannels();

    // Ensure dry buffer is large enough
    if (dryBuffer.getNumSamples() < numSamples ||
        dryBuffer.getNumChannels() < bufferChannels) {
      dryBuffer.setSize(bufferChannels, numSamples, false, false, true);
    }

    // Copy input to dry buffer for later mixing
    for (int ch = 0; ch < bufferChannels; ++ch) {
      dryBuffer.copyFrom(ch, 0, buffer, ch, 0, numSamples);
    }

    // Update smoothed targets
    smoothedCutoff.setTargetValue(cutoffFreqHz);
    smoothedMix.setTargetValue(dryWetMix);

    // Update filter type (no smoothing needed - discrete)
    updateFilterType();

    // Sub-block processing for smooth coefficient updates
    // Update every ~32 samples to balance quality vs CPU
    const int updateInterval = 32;

    for (int startSample = 0; startSample < numSamples;
         startSample += updateInterval) {
      const int blockSize =
          juce::jmin(updateInterval, numSamples - startSample);

      // Update cutoff frequency from smoothed value
      float currentCutoff = smoothedCutoff.skip(blockSize);

      // Clamp to safe range (avoid instability near Nyquist)
      currentCutoff = juce::jlimit(20.0f, static_cast<float>(sampleRate * 0.49),
                                   currentCutoff);
      filter.setCutoffFrequency(currentCutoff);

      // Process sub-block
      juce::dsp::AudioBlock<float> block(buffer);
      auto subBlock = block.getSubBlock(static_cast<size_t>(startSample),
                                        static_cast<size_t>(blockSize));
      juce::dsp::ProcessContextReplacing<float> context(subBlock);
      filter.process(context);
    }

    // Real Notch filter: notch = input - (1/Q) * bandpass (M13).
    // For StateVariableTPTFilter with resonance Q, bandpass peak gain is Q
    // at cutoff with zero phase shift, so input - (1/Q) * bp == lp + hp,
    // giving exact cancellation at cutoff and unity gain at DC and Nyquist.
    if (filterTypeIndex == 3) {
      constexpr float kInvQ = 1.0f / FIXED_RESONANCE;
      for (int ch = 0; ch < bufferChannels; ++ch) {
        for (int sample = 0; sample < numSamples; ++sample) {
          const float dry = dryBuffer.getSample(ch, sample);
          const float bp = buffer.getSample(ch, sample);
          buffer.setSample(ch, sample, dry - kInvQ * bp);
        }
      }
    }

    // Apply dry/wet mix with smoothing
    for (int sample = 0; sample < numSamples; ++sample) {
      const float wetMix = smoothedMix.getNextValue();
      const float dryMix = 1.0f - wetMix;

      for (int ch = 0; ch < bufferChannels; ++ch) {
        const float wet = buffer.getSample(ch, sample);
        const float dry = dryBuffer.getSample(ch, sample);
        buffer.setSample(ch, sample, dry * dryMix + wet * wetMix);
      }
    }
  }

  void reset() override {
    filter.reset();
    smoothedCutoff.setCurrentAndTargetValue(cutoffFreqHz);
    smoothedMix.setCurrentAndTargetValue(dryWetMix);
  }

  void setParameterValue(int paramIndex, float value) override {
    if (parameterBank != nullptr)
      parameterBank->set(boundEffectId, static_cast<size_t>(paramIndex), value);

    switch (paramIndex) {
      case 0:  // Type (0-3)
        filterTypeIndex = juce::jlimit(0, 3, juce::roundToInt(value));
        break;

      case 1:  // Cutoff Frequency (20-20000 Hz, real value)
        cutoffFreqHz = juce::jlimit(20.0f, 20000.0f, value);
        break;

      case 2:  // Mix (0-1)
        dryWetMix = juce::jlimit(0.0f, 1.0f, value);
        break;

      default:
        break;
    }
  }

  float getParameterValue(int paramIndex) const override {
    if (parameterBank != nullptr)
      return parameterBank->get(boundEffectId, static_cast<size_t>(paramIndex));

    switch (paramIndex) {
      case 0:
        return static_cast<float>(filterTypeIndex);
      case 1:
        return cutoffFreqHz;
      case 2:
        return dryWetMix;
      default:
        return 0.0f;
    }
  }

  void processTrackBlock(
      const juce::AudioBuffer<float>& /*inputBuffer*/,
      juce::AudioBuffer<float>& /*outputBuffer*/, int /*numSamples*/,
      int /*trackPlayPosition*/, int /*loopLengthInSamples*/,
      double /*samplesPerBeat*/,
      const juce::AudioPlayHead::CurrentPositionInfo& /*posInfo*/) override {}
  void updateTempo(double /*bpm*/, double /*sampleRateIn*/,
                   int /*loopLength*/) override {}

 private:
  //==========================================================================
  // Parameter Handling
  //==========================================================================

  void parameterChanged(const juce::String& parameterID,
                        float newValue) override {
    if (parameterID == "FilterType") {
      filterTypeIndex = static_cast<int>(newValue);
    } else if (parameterID == "FilterCutoffFreq") {
      cutoffFreqHz = newValue;
    } else if (parameterID == "FilterDryWet") {
      dryWetMix = newValue;
    }
  }

  void updateLocalValues() {
    if (parameterBank == nullptr) return;
    filterTypeIndex = getBankParamInt(0);
    cutoffFreqHz = getBankParam(1);
    dryWetMix = getBankParam(2);
  }

  void updateFilterType() {
    using Type = juce::dsp::StateVariableTPTFilterType;

    switch (filterTypeIndex) {
      case 0:  // Low-pass
        filter.setType(Type::lowpass);
        break;
      case 1:  // High-pass
        filter.setType(Type::highpass);
        break;
      case 2:  // Band-pass
        filter.setType(Type::bandpass);
        break;
      case 3:  // Notch (computed as input - (1/Q) * bandpass in processBlock)
        filter.setType(Type::bandpass);
        break;
      default:
        filter.setType(Type::lowpass);
        break;
    }
  }

  //==========================================================================
  // Constants
  //==========================================================================
  static constexpr float FIXED_RESONANCE = 1.0f / juce::MathConstants<float>::sqrt2; // Butterworth Q = 0.707

  //==========================================================================
  // DSP Components
  //==========================================================================
  juce::dsp::StateVariableTPTFilter<float> filter;

  //==========================================================================
  // Parameter Values
  //==========================================================================
  double sampleRate = 44100.0;
  int numChannels = 2;
  int filterTypeIndex = 0;       // 0=LP, 1=HP, 2=BP, 3=Notch
  float cutoffFreqHz = 1000.0f;  // 20-20000 Hz
  float dryWetMix = 1.0f;        // 0-1

  //==========================================================================
  // Smoothing & Buffers
  //==========================================================================
  juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative>
      smoothedCutoff;
  juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedMix;
  juce::AudioBuffer<float> dryBuffer;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FilterEffect)
};

}  // namespace VirtualLoopStationEffects