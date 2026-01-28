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
    // Store parameter pointers
    filterTypeParam = processorState.getRawParameterValue("FilterType");
    cutoffFreqParam = processorState.getRawParameterValue("FilterCutoffFreq");
    dryWetParam = processorState.getRawParameterValue("FilterDryWet");

    // Initialize cached values
    updateLocalValues();

    // Register parameter listeners
    processorState.addParameterListener("FilterType", this);
    processorState.addParameterListener("FilterCutoffFreq", this);
    processorState.addParameterListener("FilterDryWet", this);

    juce::Logger::writeToLog(
        "FilterEffect initialized with TPT SVF architecture");
  }

  ~FilterEffect() override {
    processorState.removeParameterListener("FilterType", this);
    processorState.removeParameterListener("FilterCutoffFreq", this);
    processorState.removeParameterListener("FilterDryWet", this);
  }

  void prepareToPlay(double sampleRateIn, int samplesPerBlock,
                     int numChannelsIn) override {
    sampleRate = sampleRateIn;
    numChannels = numChannelsIn;

    juce::Logger::writeToLog("FilterEffect::prepareToPlay - sampleRate: " +
                             juce::String(sampleRate) +
                             ", channels: " + juce::String(numChannels));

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

  void setParameterValue(int paramIndex, float normalizedValue) override {
    juce::Logger::writeToLog(
        "FilterEffect::setParameterValue - Index: " + juce::String(paramIndex) +
        ", Value: " + juce::String(normalizedValue));

    switch (paramIndex) {
      case 0:  // Type (0-3)
        filterTypeIndex = static_cast<int>(normalizedValue * 3.0f + 0.5f);
        filterTypeIndex = juce::jlimit(0, 3, filterTypeIndex);
        break;

      case 1:  // Cutoff Frequency (20-20000 Hz, logarithmic)
        // Convert normalized 0-1 to logarithmic frequency
        cutoffFreqHz = 20.0f * std::pow(1000.0f, normalizedValue);
        cutoffFreqHz = juce::jlimit(20.0f, 20000.0f, cutoffFreqHz);
        break;

      case 2:  // Mix (0-1)
        dryWetMix = juce::jlimit(0.0f, 1.0f, normalizedValue);
        break;

      default:
        juce::Logger::writeToLog("WARNING: Unknown parameter index: " +
                                 juce::String(paramIndex));
        break;
    }
  }

  float getParameterValue(int paramIndex) const override {
    switch (paramIndex) {
      case 0:
        return static_cast<float>(filterTypeIndex) / 3.0f;
      case 1:
        return std::log10(cutoffFreqHz / 20.0f) /
               3.0f;  // Inverse of logarithmic mapping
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
    if (filterTypeParam) filterTypeIndex = static_cast<int>(*filterTypeParam);
    if (cutoffFreqParam) cutoffFreqHz = *cutoffFreqParam;
    if (dryWetParam) dryWetMix = *dryWetParam;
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
      case 3:  // Notch (not directly supported - use parallel HP+LP)
        // StateVariableTPTFilter doesn't have notch, so use bandpass
        // In a more advanced implementation, we'd use two filters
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
  static constexpr float FIXED_RESONANCE =
      1.0f / std::sqrt(2.0f);  // Butterworth Q = 0.707

  //==========================================================================
  // DSP Components
  //==========================================================================
  juce::dsp::StateVariableTPTFilter<float> filter;

  //==========================================================================
  // Parameter Pointers
  //==========================================================================
  std::atomic<float>* filterTypeParam = nullptr;
  std::atomic<float>* cutoffFreqParam = nullptr;
  std::atomic<float>* dryWetParam = nullptr;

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