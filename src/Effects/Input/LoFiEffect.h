#pragma once

#include <JuceHeader.h>

#include <array>
#include <cmath>

#include "../BaseEffect.h"

namespace VirtualLoopStationEffects {

/**
 * @brief Professional Lo-Fi Effect
 *
 * Degrades audio to emulate vintage samplers (Akai MPC60, SP-1200) character.
 *
 * Features:
 * - Bit depth reduction (quantization) with pre-calculated levels
 * - Sample rate reduction (sample-and-hold) with per-channel state
 * - Soft-clip saturation for warmth
 * - Post-processing low-pass filter to tame aliasing
 * - DC offset blocking (20Hz high-pass)
 * - Parameter smoothing for zipper-free automation
 *
 * @parameters (UI simplified, internal processing advanced)
 * - Crush (BitDepth): OFF, 8, 4, 2 bits
 * - Rate (SampleRate): OFF, 1/2, 1/4, 1/8, 1/16
 * - Mix (Balance): 0-100% dry/wet blend
 */
class LoFiEffect : public BaseEffect {
 public:
  LoFiEffect(juce::AudioProcessorValueTreeState& apvts) : BaseEffect(apvts) {
    // Store parameter pointers
    bitDepthParam = processorState.getRawParameterValue("LoFiBitDepth");
    sampleRateParam = processorState.getRawParameterValue("LoFiSampleRate");
    balanceParam = processorState.getRawParameterValue("LoFiBalance");

    // Initialize cached values
    updateLocalValues();

    // Register parameter listeners
    processorState.addParameterListener("LoFiBitDepth", this);
    processorState.addParameterListener("LoFiSampleRate", this);
    processorState.addParameterListener("LoFiBalance", this);

    juce::Logger::writeToLog(
        "LoFiEffect initialized with professional DSP architecture");
  }

  ~LoFiEffect() override {
    processorState.removeParameterListener("LoFiBitDepth", this);
    processorState.removeParameterListener("LoFiSampleRate", this);
    processorState.removeParameterListener("LoFiBalance", this);
  }

  void prepareToPlay(double sampleRateIn, int samplesPerBlock,
                     int numChannelsIn) override {
    sampleRate = sampleRateIn;
    numChannels = numChannelsIn;

    juce::Logger::writeToLog(
        "LoFiEffect::prepareToPlay - sampleRate: " + juce::String(sampleRate) +
        ", channels: " + juce::String(numChannels));

    // Initialize smoothed values
    smoothedMix.reset(sampleRate, 0.02);  // 20ms smoothing
    smoothedMix.setCurrentAndTargetValue(balance / 100.0f);

    // Setup post-filter (low-pass for tone control)
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32>(samplesPerBlock);
    spec.numChannels = static_cast<juce::uint32>(numChannels);

    postFilter.prepare(spec);
    postFilter.setType(juce::dsp::StateVariableTPTFilterType::lowpass);
    postFilter.setCutoffFrequency(
        static_cast<float>(sampleRate * 0.45f));  // Near Nyquist
    postFilter.setResonance(0.707f);              // Butterworth

    // Setup DC blocker (20Hz high-pass)
    dcBlocker.prepare(spec);
    dcBlocker.setType(juce::dsp::StateVariableTPTFilterType::highpass);
    dcBlocker.setCutoffFrequency(20.0f);
    dcBlocker.setResonance(0.707f);

    // Pre-allocate dry buffer
    dryBuffer.setSize(numChannels, samplesPerBlock);

    // Update reduction interval
    updateReductionInterval();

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

    // Update smoothed mix target
    smoothedMix.setTargetValue(balance / 100.0f);

    // Pre-calculate quantization parameters (once per block, not per sample)
    const float numLevels =
        (bitDepth > 0) ? std::pow(2.0f, static_cast<float>(bitDepth)) : 0.0f;
    const float quantStep =
        (numLevels > 1.0f) ? 2.0f / (numLevels - 1.0f) : 0.0f;
    const bool doBitcrush = (bitDepth > 0 && numLevels > 1.0f);
    const bool doDownsample = (reductionInterval > 1);

    // Process each channel with independent state
    for (int ch = 0; ch < bufferChannels && ch < MAX_CHANNELS; ++ch) {
      float* channelData = buffer.getWritePointer(ch);
      ChannelState& state = channelStates[static_cast<size_t>(ch)];

      for (int sample = 0; sample < numSamples; ++sample) {
        float inputSample = channelData[sample];
        float processed = inputSample;

        // --- A. Sample Rate Reduction (Sample-and-Hold) ---
        if (doDownsample) {
          if (state.sampleCounter >= reductionInterval) {
            state.heldSample = inputSample;
            state.sampleCounter = 0;
          }
          processed = state.heldSample;
          state.sampleCounter++;
        }

        // --- B. Bit Depth Reduction (Quantization) ---
        if (doBitcrush) {
          // Quantize: y = round(x / step) * step
          processed = std::round(processed / quantStep) * quantStep;

          // Clamp to valid range
          processed = juce::jlimit(-1.0f, 1.0f, processed);
        }

        // --- C. Soft Saturation ---
        // Subtle warmth - only apply if we are degrading the signal
        // or if the user explicitly wants "LoFi" character.
        // For "Bypass" (All OFF), we skip this to keep it clean.
        if (doBitcrush || doDownsample) {
          processed = std::tanh(processed * 1.1f) / std::tanh(1.1f);
        }

        channelData[sample] = processed;
      }
    }

    // --- D. Post-processing Filters ---
    juce::dsp::AudioBlock<float> audioBlock(buffer);
    juce::dsp::ProcessContextReplacing<float> context(audioBlock);

    // Apply post-filter to tame harsh aliasing (only if downsampling active)
    if (doDownsample) {
      // Adjust cutoff based on reduction - lower rate = lower cutoff
      float effectiveNyquist = static_cast<float>(sampleRate) /
                               static_cast<float>(reductionInterval * 2);
      postFilter.setCutoffFrequency(juce::jmin(
          effectiveNyquist * 0.9f, static_cast<float>(sampleRate * 0.45f)));
      postFilter.process(context);
    }

    // Apply DC blocker
    dcBlocker.process(context);

    // --- E. Dry/Wet Mix with Smoothing ---
    for (int sample = 0; sample < numSamples; ++sample) {
      const float wetMix = smoothedMix.getNextValue();
      const float dryMix = 1.0f - wetMix;

      for (int ch = 0; ch < bufferChannels; ++ch) {
        float wet = buffer.getSample(ch, sample);
        float dry = dryBuffer.getSample(ch, sample);
        buffer.setSample(ch, sample, dry * dryMix + wet * wetMix);
      }
    }
  }

  void reset() override {
    // Reset per-channel state
    for (auto& state : channelStates) {
      state.sampleCounter = 0;
      state.heldSample = 0.0f;
    }

    // Reset filters
    postFilter.reset();
    dcBlocker.reset();

    // Reset smoothed values to current targets
    smoothedMix.setCurrentAndTargetValue(balance / 100.0f);
  }

  void setParameterValue(int paramIndex, float normalizedValue) override {
    juce::Logger::writeToLog(
        "LoFiEffect::setParameterValue - Index: " + juce::String(paramIndex) +
        ", Value: " + juce::String(normalizedValue));

    switch (paramIndex) {
      case 0:  // BitDepth parameter (enum)
      {
        int enumIndex = static_cast<int>(std::round(normalizedValue * 3.0f));
        enumIndex = juce::jlimit(0, 3, enumIndex);
        switch (enumIndex) {
          case 0:
            bitDepth = 0;
            break;  // OFF
          case 1:
            bitDepth = 8;
            break;  // 8-bit
          case 2:
            bitDepth = 4;
            break;  // 4-bit
          case 3:
            bitDepth = 2;
            break;  // 2-bit
          default:
            bitDepth = 0;
            break;
        }
      } break;

      case 1:  // SampleRate parameter (enum)
      {
        int enumIndex = static_cast<int>(std::round(normalizedValue * 4.0f));
        enumIndex = juce::jlimit(0, 4, enumIndex);
        switch (enumIndex) {
          case 0:
            sampleRateFactor = 1.0f;
            break;  // OFF
          case 1:
            sampleRateFactor = 0.5f;
            break;  // 1/2
          case 2:
            sampleRateFactor = 0.25f;
            break;  // 1/4
          case 3:
            sampleRateFactor = 0.125f;
            break;  // 1/8
          case 4:
            sampleRateFactor = 0.0625f;
            break;  // 1/16
          default:
            sampleRateFactor = 1.0f;
            break;
        }
        updateReductionInterval();
      } break;

      case 2:  // Balance/Mix parameter
        balance = normalizedValue * 100.0f;
        break;

      default:
        juce::Logger::writeToLog("WARNING: Unknown parameter index: " +
                                 juce::String(paramIndex));
        break;
    }
  }

  float getParameterValue(int paramIndex) const override {
    switch (paramIndex) {
      case 0:  // BitDepth
        if (bitDepth == 0) return 0.0f;
        if (bitDepth == 8) return 0.33f;
        if (bitDepth == 4) return 0.67f;
        if (bitDepth == 2) return 1.0f;
        return 0.0f;

      case 1:  // SampleRate
        if (sampleRateFactor >= 1.0f) return 0.0f;
        if (sampleRateFactor == 0.5f) return 0.25f;
        if (sampleRateFactor == 0.25f) return 0.5f;
        if (sampleRateFactor == 0.125f) return 0.75f;
        if (sampleRateFactor == 0.0625f) return 1.0f;
        return 0.0f;

      case 2:  // Balance/Mix
        return balance / 100.0f;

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
  // Constants
  //==========================================================================
  static constexpr int MAX_CHANNELS = 2;

  //==========================================================================
  // Per-channel state for sample-and-hold
  //==========================================================================
  struct ChannelState {
    int sampleCounter = 0;
    float heldSample = 0.0f;
  };
  std::array<ChannelState, MAX_CHANNELS> channelStates;

  //==========================================================================
  // Parameter Handling
  //==========================================================================
  void parameterChanged(const juce::String& parameterID,
                        float newValue) override {
    if (parameterID == "LoFiBitDepth") {
      int enumIndex = static_cast<int>(newValue);
      switch (enumIndex) {
        case 0:
          bitDepth = 0;
          break;  // OFF
        case 1:
          bitDepth = 8;
          break;  // 8-bit
        case 2:
          bitDepth = 4;
          break;  // 4-bit
        case 3:
          bitDepth = 2;
          break;  // 2-bit
        default:
          bitDepth = 0;
          break;
      }
    } else if (parameterID == "LoFiSampleRate") {
      int enumIndex = static_cast<int>(newValue);
      switch (enumIndex) {
        case 0:
          sampleRateFactor = 1.0f;
          break;  // OFF
        case 1:
          sampleRateFactor = 0.5f;
          break;  // 1/2
        case 2:
          sampleRateFactor = 0.25f;
          break;  // 1/4
        case 3:
          sampleRateFactor = 0.125f;
          break;  // 1/8
        case 4:
          sampleRateFactor = 0.0625f;
          break;  // 1/16
        default:
          sampleRateFactor = 1.0f;
          break;
      }
      updateReductionInterval();
    } else if (parameterID == "LoFiBalance") {
      balance = newValue;
    }
  }

  void updateLocalValues() {
    if (bitDepthParam) {
      int enumIndex = static_cast<int>(*bitDepthParam);
      switch (enumIndex) {
        case 0:
          bitDepth = 0;
          break;
        case 1:
          bitDepth = 8;
          break;
        case 2:
          bitDepth = 4;
          break;
        case 3:
          bitDepth = 2;
          break;
        default:
          bitDepth = 0;
          break;
      }
    }

    if (sampleRateParam) {
      int enumIndex = static_cast<int>(*sampleRateParam);
      switch (enumIndex) {
        case 0:
          sampleRateFactor = 1.0f;
          break;
        case 1:
          sampleRateFactor = 0.5f;
          break;
        case 2:
          sampleRateFactor = 0.25f;
          break;
        case 3:
          sampleRateFactor = 0.125f;
          break;
        case 4:
          sampleRateFactor = 0.0625f;
          break;
        default:
          sampleRateFactor = 1.0f;
          break;
      }
      updateReductionInterval();
    }

    if (balanceParam) balance = *balanceParam;
  }

  void updateReductionInterval() {
    reductionInterval = (sampleRateFactor >= 1.0f)
                            ? 1
                            : static_cast<int>(1.0f / sampleRateFactor);
    reductionInterval = juce::jmax(1, reductionInterval);
  }

  //==========================================================================
  // Parameter Pointers
  //==========================================================================
  std::atomic<float>* bitDepthParam = nullptr;
  std::atomic<float>* sampleRateParam = nullptr;
  std::atomic<float>* balanceParam = nullptr;

  //==========================================================================
  // Parameter Values
  //==========================================================================
  double sampleRate = 44100.0;
  int numChannels = 2;
  int bitDepth = 0;               // 0=OFF, 2, 4, 8
  float sampleRateFactor = 1.0f;  // 1.0=OFF, 0.5, 0.25, 0.125, 0.0625
  float balance = 100.0f;         // 0-100 range

  //==========================================================================
  // Internal State
  //==========================================================================
  int reductionInterval = 1;

  // Smoothed parameters for zipper-free automation
  juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedMix;

  // Post-processing filters
  juce::dsp::StateVariableTPTFilter<float> postFilter;
  juce::dsp::StateVariableTPTFilter<float> dcBlocker;

  // Pre-allocated dry buffer
  juce::AudioBuffer<float> dryBuffer;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LoFiEffect);
};

}  // namespace VirtualLoopStationEffects