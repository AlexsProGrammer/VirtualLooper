#pragma once

#include <JuceHeader.h>

#include "../BaseEffect.h"

namespace VirtualLoopStationEffects {

/**
 * @brief Professional Reverb Effect
 *
 * Uses JUCE's built-in Reverb DSP class with optimized architecture.
 *
 * Features:
 * - Pre-allocated buffers (no audio-thread allocations)
 * - Parameter smoothing for zipper-free automation
 * - Denormal protection for CPU stability
 * - Pre-delay with efficient delay line
 * - Proper JUCE Reverb parameter mapping
 *
 * @parameters (UI simplified to 3 essential controls)
 * - Size: Room size and decay (0-1)
 * - Tone: High-frequency damping (0-1)
 * - Mix: Dry/wet blend (0-1)
 */
class ReverbEffect : public BaseEffect {
 public:
  ReverbEffect(juce::AudioProcessorValueTreeState& apvts) : BaseEffect(apvts) {
    // Store parameter pointers
    roomSizeParam = processorState.getRawParameterValue("ReverbRoomSize");
    dampingParam = processorState.getRawParameterValue("ReverbDamping");
    dryWetParam = processorState.getRawParameterValue("ReverbDryWet");

    // Initialize values
    updateLocalValues();

    // Register parameter listeners
    processorState.addParameterListener("ReverbRoomSize", this);
    processorState.addParameterListener("ReverbDamping", this);
    processorState.addParameterListener("ReverbDryWet", this);

    juce::Logger::writeToLog(
        "ReverbEffect initialized with professional DSP architecture");
  }

  ~ReverbEffect() override {
    processorState.removeParameterListener("ReverbRoomSize", this);
    processorState.removeParameterListener("ReverbDamping", this);
    processorState.removeParameterListener("ReverbDryWet", this);
  }

  void prepareToPlay(double sampleRateIn, int samplesPerBlock,
                     int numChannelsIn) override {
    sampleRate = sampleRateIn;
    numChannels = numChannelsIn;

    juce::Logger::writeToLog("ReverbEffect::prepareToPlay - sampleRate: " +
                             juce::String(sampleRate) +
                             ", channels: " + juce::String(numChannels));

    // Prepare JUCE DSP spec
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32>(samplesPerBlock);
    spec.numChannels = static_cast<juce::uint32>(numChannels);

    // Prepare reverb processor
    reverbProcessor.prepare(spec);

    // Set up pre-delay line (fixed at 20ms for natural sound)
    const int maxPreDelaySamples =
        static_cast<int>(0.1 * sampleRate);  // 100ms max
    preDelayLine.setMaximumDelayInSamples(maxPreDelaySamples);
    preDelayLine.prepare(spec);

    // Set fixed pre-delay (20ms is a sweet spot for natural reverb)
    const float preDelayMs = 20.0f;
    preDelaySamples = static_cast<float>(preDelayMs * sampleRate / 1000.0);

    // Initialize smoothed values
    smoothedMix.reset(sampleRate, 0.02);  // 20ms smoothing
    smoothedMix.setCurrentAndTargetValue(dryWetMix);

    // Pre-allocate buffers
    dryBuffer.setSize(numChannels, samplesPerBlock);

    // Set initial reverb parameters
    updateReverbParameters();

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
    smoothedMix.setTargetValue(dryWetMix);

    // Update reverb parameters
    updateReverbParameters();

    // Apply pre-delay (sample-by-sample for smooth operation)
    for (int ch = 0; ch < bufferChannels; ++ch) {
      float* channelData = buffer.getWritePointer(ch);

      for (int sample = 0; sample < numSamples; ++sample) {
        // Push current sample and get delayed
        preDelayLine.pushSample(ch, channelData[sample]);
        channelData[sample] = preDelayLine.popSample(ch, preDelaySamples);
      }
    }

    // Process reverb
    juce::dsp::AudioBlock<float> block(buffer);
    juce::dsp::ProcessContextReplacing<float> context(block);
    reverbProcessor.process(context);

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
    reverbProcessor.reset();
    preDelayLine.reset();
    smoothedMix.setCurrentAndTargetValue(dryWetMix);
  }

  void setParameterValue(int paramIndex, float normalizedValue) override {
    juce::Logger::writeToLog(
        "ReverbEffect::setParameterValue - Index: " + juce::String(paramIndex) +
        ", Value: " + juce::String(normalizedValue));

    switch (paramIndex) {
      case 0:  // Size (Room Size)
        roomSizeValue = juce::jlimit(0.0f, 1.0f, normalizedValue);
        break;

      case 1:  // Tone (Damping)
        dampingValue = juce::jlimit(0.0f, 1.0f, normalizedValue);
        break;

      case 2:  // Mix (Dry/Wet)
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
        return roomSizeValue;
      case 1:
        return dampingValue;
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
    if (parameterID == "ReverbRoomSize") {
      roomSizeValue = newValue;
    } else if (parameterID == "ReverbDamping") {
      dampingValue = newValue;
    } else if (parameterID == "ReverbDryWet") {
      dryWetMix = newValue;
    }
  }

  void updateLocalValues() {
    if (roomSizeParam) roomSizeValue = *roomSizeParam;
    if (dampingParam) dampingValue = *dampingParam;
    if (dryWetParam) dryWetMix = *dryWetParam;
  }

  void updateReverbParameters() {
    // Map our simplified parameters to JUCE Reverb::Parameters
    juce::dsp::Reverb::Parameters params;

    // Room size controls the feedback (decay time)
    params.roomSize = roomSizeValue;

    // Damping controls high-frequency absorption
    params.damping = dampingValue;

    // Fixed stereo width for natural sound
    params.width = 1.0f;

    // Wet/Dry handled separately with smoothing
    params.wetLevel = 1.0f;  // Full wet level (we mix manually)
    params.dryLevel = 0.0f;  // No dry (we mix manually)

    // Clamp feedback to prevent explosion (never > 0.99)
    params.roomSize = juce::jmin(params.roomSize, 0.99f);

    reverbProcessor.setParameters(params);
  }

  //==========================================================================
  // DSP Components
  //==========================================================================
  juce::dsp::Reverb reverbProcessor;
  juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear>
      preDelayLine{4410};  // 100ms @ 44.1k

  //==========================================================================
  // Parameter Pointers
  //==========================================================================
  std::atomic<float>* roomSizeParam = nullptr;
  std::atomic<float>* dampingParam = nullptr;
  std::atomic<float>* dryWetParam = nullptr;

  //==========================================================================
  // Parameter Values
  //==========================================================================
  double sampleRate = 44100.0;
  int numChannels = 2;
  float roomSizeValue = 0.5f;      // 0.0-1.0 (size/decay)
  float dampingValue = 0.5f;       // 0.0-1.0 (high-freq damping)
  float dryWetMix = 0.3f;          // 0.0-1.0 (mix)
  float preDelaySamples = 882.0f;  // Fixed 20ms @ 44.1kHz

  //==========================================================================
  // Smoothing & Buffers
  //==========================================================================
  juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedMix;
  juce::AudioBuffer<float> dryBuffer;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ReverbEffect)
};

}  // namespace VirtualLoopStationEffects