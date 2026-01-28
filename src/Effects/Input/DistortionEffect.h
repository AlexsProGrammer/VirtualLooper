#pragma once

#include <JuceHeader.h>

#include <cmath>
#include <memory>
#include <vector>

#include "../BaseEffect.h"

namespace VirtualLoopStationEffects {

/**
 * @brief Professional Distortion Effect with Oversampling
 *
 * Implements high-quality distortion with:
 * - 4x oversampling to prevent aliasing
 * - Pre-distortion highpass filter (removes mud)
 * - Three distortion types: Overdrive, Metal, Fuzz
 * - Post-distortion tone control (variable LPF)
 * - DC blocking filter (essential for asymmetric distortion)
 * - Parameter smoothing for glitch-free automation
 * - Automatic gain compensation
 * - Output soft limiter for safety
 *
 * Signal flow:
 * Input → PreHPF → Drive → Oversample↑ → Waveshaper → Oversample↓ → ToneLPF →
 * DCBlock → Output → Limiter → Mix
 */
class DistortionEffect : public BaseEffect {
 public:
  // Distortion algorithm types
  enum class DistortionType { Overdrive = 0, Metal = 1, Fuzz = 2 };

  DistortionEffect(juce::AudioProcessorValueTreeState& apvts)
      : BaseEffect(apvts) {
    // Get raw parameter pointers
    typeParam = processorState.getRawParameterValue("Distortion_Type");
    driveParam = processorState.getRawParameterValue("Distortion_Drive");
    toneParam = processorState.getRawParameterValue("Distortion_Tone");
    mixParam = processorState.getRawParameterValue("Distortion_Mix");

    updateLocalValues();

    // Register parameter listeners
    processorState.addParameterListener("Distortion_Type", this);
    processorState.addParameterListener("Distortion_Drive", this);
    processorState.addParameterListener("Distortion_Tone", this);
    processorState.addParameterListener("Distortion_Mix", this);
  }

  ~DistortionEffect() override {
    processorState.removeParameterListener("Distortion_Type", this);
    processorState.removeParameterListener("Distortion_Drive", this);
    processorState.removeParameterListener("Distortion_Tone", this);
    processorState.removeParameterListener("Distortion_Mix", this);
  }

  void prepareToPlay(double sampleRateIn, int samplesPerBlock,
                     int numChannelsIn) override {
    sampleRate = sampleRateIn;
    numChannels = numChannelsIn;

    // Initialize 4x oversampling (2^2 = 4x) with polyphase IIR filters
    oversampler = std::make_unique<juce::dsp::Oversampling<float>>(
        static_cast<size_t>(numChannels), 2,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR);
    oversampler->initProcessing(static_cast<size_t>(samplesPerBlock));
    oversampler->reset();

    oversampledRate = sampleRate * 4.0;

    // Pre-distortion highpass filter (100Hz) - removes low-end mud
    auto preHPCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(
        sampleRate, 100.0f, 0.707f);
    preHighpassFilters.clear();
    for (int ch = 0; ch < numChannels; ++ch) {
      preHighpassFilters.push_back(
          std::make_unique<juce::dsp::IIR::Filter<float>>());
      preHighpassFilters.back()->coefficients = preHPCoeffs;
    }

    // Post-distortion tone filter (variable lowpass 1-10kHz)
    toneFilters.clear();
    for (int ch = 0; ch < numChannels; ++ch) {
      toneFilters.push_back(std::make_unique<juce::dsp::IIR::Filter<float>>());
    }
    updateToneFilter();

    // DC blocking filter (20Hz highpass) - essential for asymmetric distortion
    auto dcBlockCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(
        sampleRate, 20.0f, 0.707f);
    dcBlockFilters.clear();
    for (int ch = 0; ch < numChannels; ++ch) {
      dcBlockFilters.push_back(
          std::make_unique<juce::dsp::IIR::Filter<float>>());
      dcBlockFilters.back()->coefficients = dcBlockCoeffs;
    }

    // Initialize parameter smoothing (30ms)
    const float smoothingTime = 0.03f;
    driveSmoothed.reset(sampleRate, smoothingTime);
    toneSmoothed.reset(sampleRate, smoothingTime);
    mixSmoothed.reset(sampleRate, smoothingTime);

    // Set initial smoothed values
    driveSmoothed.setCurrentAndTargetValue(driveLinear);
    toneSmoothed.setCurrentAndTargetValue(toneValue);
    mixSmoothed.setCurrentAndTargetValue(mixValue);

    // Allocate dry buffer
    dryBuffer.setSize(numChannels, samplesPerBlock);

    lastToneValue = toneValue;
  }

  void processBlock(juce::AudioBuffer<float>& buffer) override {
    const int numSamples = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();

    if (numCh == 0 || numSamples == 0) return;

    // Store dry signal for mix
    dryBuffer.makeCopyOf(buffer, true);

    // Get current distortion type
    DistortionType currentType = distortionType;

    // Process in sub-blocks for smooth parameter changes
    constexpr int subBlockSize = 32;
    int samplesRemaining = numSamples;
    int sampleOffset = 0;

    while (samplesRemaining > 0) {
      const int currentBlockSize = std::min(samplesRemaining, subBlockSize);

      // Get smoothed values
      float currentDrive = driveSmoothed.skip(currentBlockSize);
      float currentTone = toneSmoothed.skip(currentBlockSize);

      // Update tone filter if needed
      if (std::abs(currentTone - lastToneValue) > 0.01f) {
        updateToneFilter();
        lastToneValue = currentTone;
      }

      // Calculate automatic gain compensation (louder drive = lower output)
      float gainCompensation = 1.0f / std::sqrt(std::max(1.0f, currentDrive));

      // Process each channel
      for (int ch = 0; ch < numCh; ++ch) {
        float* channelData = buffer.getWritePointer(ch) + sampleOffset;

        for (int i = 0; i < currentBlockSize; ++i) {
          float sample = channelData[i];

          // 1. Pre-distortion highpass (remove mud)
          if (ch < static_cast<int>(preHighpassFilters.size()))
            sample = preHighpassFilters[static_cast<size_t>(ch)]->processSample(
                sample);

          // 2. Apply drive gain
          sample *= currentDrive;

          channelData[i] = sample;
        }
      }

      // 3. Oversampled distortion processing
      {
        juce::AudioBuffer<float> subBuffer(buffer.getArrayOfWritePointers(),
                                           numCh, sampleOffset,
                                           currentBlockSize);
        juce::dsp::AudioBlock<float> block(subBuffer);

        // Upsample
        auto oversampledBlock = oversampler->processSamplesUp(block);

        // Apply waveshaper in oversampled domain
        for (size_t ch = 0; ch < oversampledBlock.getNumChannels(); ++ch) {
          float* data = oversampledBlock.getChannelPointer(ch);
          for (size_t i = 0; i < oversampledBlock.getNumSamples(); ++i) {
            data[i] = applyDistortion(data[i], currentType);
          }
        }

        // Downsample
        oversampler->processSamplesDown(block);
      }

      // 4. Post-processing (tone, DC block, gain compensation)
      for (int ch = 0; ch < numCh; ++ch) {
        float* channelData = buffer.getWritePointer(ch) + sampleOffset;

        for (int i = 0; i < currentBlockSize; ++i) {
          float sample = channelData[i];

          // Apply tone filter (variable lowpass)
          if (ch < static_cast<int>(toneFilters.size()))
            sample =
                toneFilters[static_cast<size_t>(ch)]->processSample(sample);

          // Apply DC blocking
          if (ch < static_cast<int>(dcBlockFilters.size()))
            sample =
                dcBlockFilters[static_cast<size_t>(ch)]->processSample(sample);

          // Apply gain compensation
          sample *= gainCompensation;

          // Soft limiter for safety (prevents intersample peaks)
          sample = softLimit(sample);

          channelData[i] = sample;
        }
      }

      sampleOffset += currentBlockSize;
      samplesRemaining -= currentBlockSize;
    }

    // 5. Apply dry/wet mix
    float currentMix = mixSmoothed.getCurrentValue();
    if (currentMix < 1.0f) {
      for (int ch = 0; ch < numCh; ++ch) {
        float* wetData = buffer.getWritePointer(ch);
        const float* dryData = dryBuffer.getReadPointer(ch);

        for (int i = 0; i < numSamples; ++i) {
          wetData[i] =
              wetData[i] * currentMix + dryData[i] * (1.0f - currentMix);
        }
      }
    }
  }

  void reset() override {
    if (oversampler) oversampler->reset();

    for (auto& f : preHighpassFilters)
      if (f) f->reset();
    for (auto& f : toneFilters)
      if (f) f->reset();
    for (auto& f : dcBlockFilters)
      if (f) f->reset();

    driveSmoothed.reset(sampleRate, 0.03f);
    toneSmoothed.reset(sampleRate, 0.03f);
    mixSmoothed.reset(sampleRate, 0.03f);
  }

  void setParameterValue(int paramIndex, float normalizedValue) override {
    switch (paramIndex) {
      case 0:  // Type (enum 0-2)
        distortionType = static_cast<DistortionType>(
            static_cast<int>(normalizedValue * 2.0f + 0.5f));
        break;
      case 1:  // Drive (0-60 dB)
        driveDB = normalizedValue * 60.0f;
        driveLinear = juce::Decibels::decibelsToGain(driveDB);
        driveSmoothed.setCurrentAndTargetValue(driveLinear);
        break;
      case 2:  // Tone (0-100%)
        toneValue = normalizedValue;
        toneSmoothed.setCurrentAndTargetValue(toneValue);
        updateToneFilter();
        break;
      case 3:  // Mix (0-1)
        mixValue = normalizedValue;
        mixSmoothed.setCurrentAndTargetValue(mixValue);
        break;
    }
  }

  float getParameterValue(int paramIndex) const override {
    switch (paramIndex) {
      case 0:
        return static_cast<float>(static_cast<int>(distortionType)) / 2.0f;
      case 1:
        return driveDB / 60.0f;
      case 2:
        return toneValue;
      case 3:
        return mixValue;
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
    if (parameterID == "Distortion_Type") {
      distortionType = static_cast<DistortionType>(static_cast<int>(newValue));
    } else if (parameterID == "Distortion_Drive") {
      driveDB = newValue;
      driveLinear = juce::Decibels::decibelsToGain(driveDB);
      driveSmoothed.setTargetValue(driveLinear);
    } else if (parameterID == "Distortion_Tone") {
      toneValue = newValue / 100.0f;  // Convert from 0-100 to 0-1
      toneSmoothed.setTargetValue(toneValue);
    } else if (parameterID == "Distortion_Mix") {
      mixValue = newValue;
      mixSmoothed.setTargetValue(mixValue);
    }
  }

  void updateLocalValues() {
    if (typeParam)
      distortionType =
          static_cast<DistortionType>(static_cast<int>(*typeParam));
    if (driveParam) {
      driveDB = *driveParam;
      driveLinear = juce::Decibels::decibelsToGain(driveDB);
    }
    if (toneParam) toneValue = *toneParam / 100.0f;
    if (mixParam) mixValue = *mixParam;
  }

  void updateToneFilter() {
    if (sampleRate <= 0.0 || toneFilters.empty()) return;

    // Map tone 0-1 to frequency 1kHz - 10kHz (logarithmic)
    float toneFreq = 1000.0f * std::pow(10.0f, toneSmoothed.getCurrentValue());
    toneFreq =
        juce::jlimit(500.0f, static_cast<float>(sampleRate * 0.4), toneFreq);

    auto toneCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(
        sampleRate, toneFreq, 0.707f);

    for (auto& f : toneFilters)
      if (f) f->coefficients = toneCoeffs;
  }

  //==========================================================================
  // Waveshaping Functions
  //==========================================================================

  float applyDistortion(float sample, DistortionType type) const {
    switch (type) {
      case DistortionType::Overdrive:
        // Smooth tanh saturation (tube-like)
        return std::tanh(sample);

      case DistortionType::Metal:
        // Hard clipping with exponential edge (transistor-like)
        {
          float sign = (sample > 0.0f) ? 1.0f : -1.0f;
          float absSample = std::abs(sample);
          return sign * (1.0f - std::exp(-absSample * 3.0f));
        }

      case DistortionType::Fuzz:
        // Asymmetric fuzz (vintage transistor)
        {
          if (sample > 0.0f)
            return std::tanh(sample * 2.0f) * 0.9f;
          else
            return std::tanh(sample * 1.2f);
        }

      default:
        return std::tanh(sample);
    }
  }

  // Soft limiter for output safety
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
  std::atomic<float>* typeParam = nullptr;
  std::atomic<float>* driveParam = nullptr;
  std::atomic<float>* toneParam = nullptr;
  std::atomic<float>* mixParam = nullptr;

  // Local parameter values
  double sampleRate = 44100.0;
  double oversampledRate = 176400.0;
  int numChannels = 2;

  DistortionType distortionType = DistortionType::Overdrive;
  float driveDB = 20.0f;
  float driveLinear = 10.0f;
  float toneValue = 0.5f;
  float mixValue = 1.0f;
  float lastToneValue = 0.5f;

  // Smoothed parameters
  juce::SmoothedValue<float> driveSmoothed;
  juce::SmoothedValue<float> toneSmoothed;
  juce::SmoothedValue<float> mixSmoothed;

  // DSP objects
  std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
  std::vector<std::unique_ptr<juce::dsp::IIR::Filter<float>>>
      preHighpassFilters;
  std::vector<std::unique_ptr<juce::dsp::IIR::Filter<float>>> toneFilters;
  std::vector<std::unique_ptr<juce::dsp::IIR::Filter<float>>> dcBlockFilters;

  // Dry buffer for mix
  juce::AudioBuffer<float> dryBuffer;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DistortionEffect)
};

}  // namespace VirtualLoopStationEffects
