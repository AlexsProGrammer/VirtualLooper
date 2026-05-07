#pragma once

#include <JuceHeader.h>

#include "../BaseEffect.h"

namespace VirtualLoopStationEffects {

/**
 * @brief Vocal Distortion Effect with formant filtering.
 *
 * Combines aggressive saturation with spectral formant filtering to create
 * "talking" sounds. Uses oversampling to prevent aliasing and parameter
 * smoothing to eliminate zipper noise.
 *
 * @parameters
 * - Drive: Input gain before distortion (0-40 dB)
 * - Vowel: Formant character selection (0=A, 1=E, 2=I, 3=O, 4=U as enum)
 * - Character: Distortion curve type (Soft/Hard/Fuzz)
 * - Resonance: Formant filter Q factor (1-10)
 * - Output: Output level (-24 to +6 dB)
 * - Mix: Dry/Wet blend (0-1)
 */
class VocalDistortionEffect : public BaseEffect {
 public:
  // Distortion character types
  enum class DistortionCharacter { Soft = 0, Hard = 1, Fuzz = 2 };

  // Formant data for vowel sounds (F1, F2 frequencies in Hz)
  struct FormantData {
    float f1;
    float f2;
  };

  VocalDistortionEffect(juce::AudioProcessorValueTreeState& apvts)
      : BaseEffect(apvts) {
    // Store parameter pointers
    driveParam = processorState.getRawParameterValue("VocalDist_Drive");
    vowelParam = processorState.getRawParameterValue("VocalDist_Vowel");
    characterParam = processorState.getRawParameterValue("VocalDist_Character");
    resonanceParam = processorState.getRawParameterValue("VocalDist_Resonance");
    outputParam = processorState.getRawParameterValue("VocalDist_Output");
    mixParam = processorState.getRawParameterValue("VocalDist_DryWet");

    updateLocalValues();

    // Register parameter listeners
    processorState.addParameterListener("VocalDist_Drive", this);
    processorState.addParameterListener("VocalDist_Vowel", this);
    processorState.addParameterListener("VocalDist_Character", this);
    processorState.addParameterListener("VocalDist_Resonance", this);
    processorState.addParameterListener("VocalDist_Output", this);
    processorState.addParameterListener("VocalDist_DryWet", this);
  }

  ~VocalDistortionEffect() override {
    processorState.removeParameterListener("VocalDist_Drive", this);
    processorState.removeParameterListener("VocalDist_Vowel", this);
    processorState.removeParameterListener("VocalDist_Character", this);
    processorState.removeParameterListener("VocalDist_Resonance", this);
    processorState.removeParameterListener("VocalDist_Output", this);
    processorState.removeParameterListener("VocalDist_DryWet", this);
  }

  void prepareToPlay(double sampleRateIn, int samplesPerBlock,
                     int numChannelsIn) override {
    sampleRate = sampleRateIn;
    numChannels = numChannelsIn;

    // Initialize oversampling (2x with polyphase IIR)
    oversampler = std::make_unique<juce::dsp::Oversampling<float>>(
        numChannels, 1,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR);
    oversampler->initProcessing(static_cast<size_t>(samplesPerBlock));

    oversampledRate = sampleRate * 2.0;  // 2x oversampling

    // Initialize pre-distortion high-pass filter (~200Hz to remove mud)
    preHPFCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(
        sampleRate, 200.0f, 0.707f);
    preHPFilters.clear();
    for (int ch = 0; ch < numChannels; ++ch) {
      preHPFilters.push_back(std::make_unique<juce::dsp::IIR::Filter<float>>());
      preHPFilters.back()->coefficients = preHPFCoeffs;
    }

    // Initialize formant filters (F1 and F2 per channel)
    formantF1Filters.clear();
    formantF2Filters.clear();
    for (int ch = 0; ch < numChannels; ++ch) {
      formantF1Filters.push_back(
          std::make_unique<juce::dsp::IIR::Filter<float>>());
      formantF2Filters.push_back(
          std::make_unique<juce::dsp::IIR::Filter<float>>());
    }

    // Initialize parameter smoothing (50ms smoothing time)
    const float smoothingTime = 0.05f;
    driveSmoothed.reset(sampleRate, smoothingTime);
    vowelSmoothed.reset(sampleRate, smoothingTime);
    resonanceSmoothed.reset(sampleRate, smoothingTime);
    outputSmoothed.reset(sampleRate, smoothingTime);
    mixSmoothed.reset(sampleRate, smoothingTime);

    // Set initial smoothed values
    updateLocalValues();
    driveSmoothed.setCurrentAndTargetValue(driveLin);
    vowelSmoothed.setCurrentAndTargetValue(vowelValue);
    resonanceSmoothed.setCurrentAndTargetValue(resonanceValue);
    outputSmoothed.setCurrentAndTargetValue(outputLin);
    mixSmoothed.setCurrentAndTargetValue(mixValue);

    // Update formant filter coefficients
    updateFormantFilters(vowelValue, resonanceValue);

    reset();
  }

  void processBlock(juce::AudioBuffer<float>& buffer) override {
    const int numSamples = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();

    if (numCh == 0 || numSamples == 0) return;

    // Update parameter targets
    updateLocalValues();
    driveSmoothed.setTargetValue(driveLin);
    vowelSmoothed.setTargetValue(vowelValue);
    resonanceSmoothed.setTargetValue(resonanceValue);
    outputSmoothed.setTargetValue(outputLin);
    mixSmoothed.setTargetValue(mixValue);

    // Store dry signal for mix
    juce::AudioBuffer<float> dryBuffer(numCh, numSamples);
    dryBuffer.makeCopyOf(buffer);

    // Process in sub-blocks for smooth parameter changes (every 32 samples)
    constexpr int subBlockSize = 32;
    int samplesRemaining = numSamples;
    int sampleOffset = 0;

    while (samplesRemaining > 0) {
      const int currentBlockSize = std::min(samplesRemaining, subBlockSize);

      // Get smoothed parameter values for this sub-block
      float currentDrive = driveSmoothed.skip(currentBlockSize);
      float currentVowel = vowelSmoothed.skip(currentBlockSize);
      float currentResonance = resonanceSmoothed.skip(currentBlockSize);
      float currentOutput = outputSmoothed.skip(currentBlockSize);

      // Update formant filter coefficients (only when parameters change
      // significantly)
      if (std::abs(currentVowel - lastVowel) > 0.01f ||
          std::abs(currentResonance - lastResonance) > 0.01f) {
        updateFormantFilters(currentVowel, currentResonance);
        lastVowel = currentVowel;
        lastResonance = currentResonance;
      }

      // Process each channel
      for (int channel = 0; channel < numCh; ++channel) {
        float* channelData = buffer.getWritePointer(channel) + sampleOffset;

        for (int i = 0; i < currentBlockSize; ++i) {
          float sample = channelData[i];

          // 1. Pre-distortion high-pass filter (remove mud)
          if (channel < static_cast<int>(preHPFilters.size()))
            sample = preHPFilters[channel]->processSample(sample);

          // 2. Apply drive
          sample *= currentDrive;

          // Store for later (before oversampled distortion)
          channelData[i] = sample;
        }
      }

      // 3. Oversampled distortion processing
      {
        // Create sub-buffer view for oversampling
        juce::AudioBuffer<float> subBuffer(buffer.getArrayOfWritePointers(),
                                           numCh, sampleOffset,
                                           currentBlockSize);
        juce::dsp::AudioBlock<float> block(subBuffer);

        // Upsample
        auto oversampledBlock = oversampler->processSamplesUp(block);

        // Apply distortion in oversampled domain
        for (size_t ch = 0; ch < oversampledBlock.getNumChannels(); ++ch) {
          float* data = oversampledBlock.getChannelPointer(ch);
          for (size_t i = 0; i < oversampledBlock.getNumSamples(); ++i) {
            data[i] = applyDistortion(data[i], characterType);
          }
        }

        // Downsample
        oversampler->processSamplesDown(block);
      }

      // 4. Formant filtering and output gain
      for (int channel = 0; channel < numCh; ++channel) {
        float* channelData = buffer.getWritePointer(channel) + sampleOffset;

        for (int i = 0; i < currentBlockSize; ++i) {
          float sample = channelData[i];

          // Apply formant filters (parallel F1 + F2)
          float f1Out = 0.0f, f2Out = 0.0f;
          if (channel < static_cast<int>(formantF1Filters.size()))
            f1Out = formantF1Filters[channel]->processSample(sample);
          if (channel < static_cast<int>(formantF2Filters.size()))
            f2Out = formantF2Filters[channel]->processSample(sample);

          // Mix formants (weighted sum)
          float formantMix = f1Out * 0.6f + f2Out * 0.4f;

          // Blend distorted with formant-filtered
          sample = sample * 0.3f + formantMix * 0.7f;

          // Apply gain compensation (formant BP removes energy)
          float gainComp = 1.0f + (currentResonance - 1.0f) * 0.15f;
          sample *= gainComp;

          // Apply output gain
          sample *= currentOutput;

          // Soft limiter for safety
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
      for (int channel = 0; channel < numCh; ++channel) {
        float* wetData = buffer.getWritePointer(channel);
        const float* dryData = dryBuffer.getReadPointer(channel);

        for (int i = 0; i < numSamples; ++i) {
          wetData[i] =
              wetData[i] * currentMix + dryData[i] * (1.0f - currentMix);
        }
      }
    }
  }

  void reset() override {
    // Reset oversampler
    if (oversampler) oversampler->reset();

    // Reset pre-HP filters
    for (auto& filter : preHPFilters) filter->reset();

    // Reset formant filters
    for (auto& filter : formantF1Filters) filter->reset();
    for (auto& filter : formantF2Filters) filter->reset();

    // Reset smoothing
    driveSmoothed.reset(sampleRate, 0.05f);
    vowelSmoothed.reset(sampleRate, 0.05f);
    resonanceSmoothed.reset(sampleRate, 0.05f);
    outputSmoothed.reset(sampleRate, 0.05f);
    mixSmoothed.reset(sampleRate, 0.05f);

    lastVowel = -1.0f;
    lastResonance = -1.0f;
  }

  void setParameterValue(int paramIndex, float normalizedValue) override {
    switch (paramIndex) {
      case 0:  // Vowel (enum 0-4)
        vowelValue = normalizedValue * 4.0f;
        vowelSmoothed.setCurrentAndTargetValue(vowelValue);
        break;
      case 1:  // Drive (0-40 dB)
        driveDB = normalizedValue * 40.0f;
        driveLin = juce::Decibels::decibelsToGain(driveDB);
        driveSmoothed.setCurrentAndTargetValue(driveLin);
        break;
      case 2:  // Character (enum 0-2)
        characterType = static_cast<DistortionCharacter>(
            static_cast<int>(normalizedValue * 2.0f + 0.5f));
        break;
      case 3:  // Resonance (1-10)
        resonanceValue = 1.0f + normalizedValue * 9.0f;
        resonanceSmoothed.setCurrentAndTargetValue(resonanceValue);
        break;
      case 4:  // Output (-24 to +6 dB)
        outputDB = normalizedValue * 30.0f - 24.0f;
        outputLin = juce::Decibels::decibelsToGain(outputDB);
        outputSmoothed.setCurrentAndTargetValue(outputLin);
        break;
      case 5:  // Mix (0-1)
        mixValue = normalizedValue;
        mixSmoothed.setCurrentAndTargetValue(mixValue);
        break;
    }
  }

  float getParameterValue(int paramIndex) const override {
    switch (paramIndex) {
      case 0:
        return vowelValue / 4.0f;
      case 1:
        return driveDB / 40.0f;
      case 2:
        return static_cast<float>(static_cast<int>(characterType)) / 2.0f;
      case 3:
        return (resonanceValue - 1.0f) / 9.0f;
      case 4:
        return (outputDB + 24.0f) / 30.0f;
      case 5:
        return mixValue;
      default:
        return 0.0f;
    }
  }

  void processTrackBlock(
      const juce::AudioBuffer<float>& inputBuffer,
      juce::AudioBuffer<float>& outputBuffer, int numSamples,
      int trackPlayPosition, int loopLengthInSamples, double samplesPerBeat,
      const juce::AudioPlayHead::CurrentPositionInfo& posInfo) override {
    juce::ignoreUnused(inputBuffer, outputBuffer, numSamples, trackPlayPosition,
                       loopLengthInSamples, samplesPerBeat, posInfo);
  }

  void updateTempo(double bpm, double sampleRateIn, int loopLength) override {
    juce::ignoreUnused(bpm, sampleRateIn, loopLength);
  }

 private:
  void parameterChanged(const juce::String& parameterID,
                        float newValue) override {
    if (parameterID == "VocalDist_Drive") {
      driveDB = newValue;
      driveLin = juce::Decibels::decibelsToGain(driveDB);
      driveSmoothed.setTargetValue(driveLin);
    } else if (parameterID == "VocalDist_Vowel") {
      vowelValue = newValue;
      vowelSmoothed.setTargetValue(vowelValue);
    } else if (parameterID == "VocalDist_Character") {
      characterType =
          static_cast<DistortionCharacter>(static_cast<int>(newValue));
    } else if (parameterID == "VocalDist_Resonance") {
      resonanceValue = newValue;
      resonanceSmoothed.setTargetValue(resonanceValue);
    } else if (parameterID == "VocalDist_Output") {
      outputDB = newValue;
      outputLin = juce::Decibels::decibelsToGain(outputDB);
      outputSmoothed.setTargetValue(outputLin);
    } else if (parameterID == "VocalDist_DryWet") {
      mixValue = newValue;
      mixSmoothed.setTargetValue(mixValue);
    }
  }

  void updateLocalValues() {
    if (driveParam) {
      driveDB = *driveParam;
      driveLin = juce::Decibels::decibelsToGain(driveDB);
    }
    if (vowelParam) vowelValue = *vowelParam;
    if (characterParam)
      characterType =
          static_cast<DistortionCharacter>(static_cast<int>(*characterParam));
    if (resonanceParam) resonanceValue = *resonanceParam;
    if (outputParam) {
      outputDB = *outputParam;
      outputLin = juce::Decibels::decibelsToGain(outputDB);
    }
    if (mixParam) mixValue = *mixParam;
  }

  // Formant lookup table (male voice approximation)
  FormantData getFormantForVowel(float vowelIndex) const {
    // Formant frequencies: A, E, I, O, U
    static const std::array<FormantData, 5> formants = {{
        {730.0f, 1090.0f},  // A
        {530.0f, 1840.0f},  // E
        {270.0f, 2290.0f},  // I
        {570.0f, 840.0f},   // O
        {300.0f, 870.0f}    // U
    }};

    // Clamp and interpolate
    vowelIndex = juce::jlimit(0.0f, 4.0f, vowelIndex);
    int indexA = static_cast<int>(vowelIndex);
    int indexB = std::min(indexA + 1, 4);
    float frac = vowelIndex - static_cast<float>(indexA);

    return {formants[indexA].f1 * (1.0f - frac) + formants[indexB].f1 * frac,
            formants[indexA].f2 * (1.0f - frac) + formants[indexB].f2 * frac};
  }

  void updateFormantFilters(float vowel, float resonance) {
    FormantData formant = getFormantForVowel(vowel);

    // Clamp frequencies to safe range
    float f1 =
        juce::jlimit(100.0f, static_cast<float>(sampleRate) * 0.4f, formant.f1);
    float f2 =
        juce::jlimit(100.0f, static_cast<float>(sampleRate) * 0.4f, formant.f2);
    float q = juce::jlimit(1.0f, 10.0f, resonance);

    // Create peak filter coefficients
    auto f1Coeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
        sampleRate, f1, q,
        juce::Decibels::decibelsToGain(12.0f));  // +12dB boost at formant
    auto f2Coeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
        sampleRate, f2, q,
        juce::Decibels::decibelsToGain(9.0f));  // +9dB boost at F2

    // Apply to all channels
    for (auto& filter : formantF1Filters) filter->coefficients = f1Coeffs;
    for (auto& filter : formantF2Filters) filter->coefficients = f2Coeffs;
  }

  // Distortion functions
  float applyDistortion(float sample, DistortionCharacter type) const {
    switch (type) {
      case DistortionCharacter::Soft:
        // Smooth tanh saturation
        return std::tanh(sample);

      case DistortionCharacter::Hard:
        // Hard clipping with slight rounding
        return juce::jlimit(-1.0f, 1.0f, sample * 1.5f);

      case DistortionCharacter::Fuzz:
        // Asymmetric fuzz (more positive clipping)
        if (sample > 0.0f)
          return std::tanh(sample * 2.0f) * 0.8f;
        else
          return std::tanh(sample * 1.2f);

      default:
        return std::tanh(sample);
    }
  }

  // Soft limiter to prevent clipping
  float softLimit(float sample) const {
    const float threshold = 0.9f;
    if (std::abs(sample) > threshold) {
      float sign = sample > 0.0f ? 1.0f : -1.0f;
      float excess = std::abs(sample) - threshold;
      return sign * (threshold + std::tanh(excess * 5.0f) * (1.0f - threshold));
    }
    return sample;
  }

  // Parameter pointers
  std::atomic<float>* driveParam = nullptr;
  std::atomic<float>* vowelParam = nullptr;
  std::atomic<float>* characterParam = nullptr;
  std::atomic<float>* resonanceParam = nullptr;
  std::atomic<float>* outputParam = nullptr;
  std::atomic<float>* mixParam = nullptr;

  // Local parameter values
  double sampleRate = 44100.0;
  double oversampledRate = 88200.0;
  int numChannels = 2;

  float driveDB = 10.0f;
  float driveLin = 3.16f;
  float vowelValue = 0.0f;
  DistortionCharacter characterType = DistortionCharacter::Soft;
  float resonanceValue = 5.0f;
  float outputDB = -3.0f;
  float outputLin = 0.708f;
  float mixValue = 1.0f;

  // Parameter smoothing
  juce::SmoothedValue<float> driveSmoothed;
  juce::SmoothedValue<float> vowelSmoothed;
  juce::SmoothedValue<float> resonanceSmoothed;
  juce::SmoothedValue<float> outputSmoothed;
  juce::SmoothedValue<float> mixSmoothed;

  // Filter state tracking for coefficient updates
  float lastVowel = -1.0f;
  float lastResonance = -1.0f;

  // Oversampling
  std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;

  // Pre-distortion high-pass filter
  juce::dsp::IIR::Coefficients<float>::Ptr preHPFCoeffs;
  std::vector<std::unique_ptr<juce::dsp::IIR::Filter<float>>> preHPFilters;

  // Formant filters (F1 and F2)
  std::vector<std::unique_ptr<juce::dsp::IIR::Filter<float>>> formantF1Filters;
  std::vector<std::unique_ptr<juce::dsp::IIR::Filter<float>>> formantF2Filters;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VocalDistortionEffect)
};

}  // namespace VirtualLoopStationEffects