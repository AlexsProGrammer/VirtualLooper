/*
  ==============================================================================

    RadioEffect.h
    Created: 29 Jan 2026
    Author:  VirtualLooper Agent

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include "../BaseEffect.h"

namespace VirtualLoopStationEffects {

/**
 * @brief Radio Effect.
 * Simulates vintage broadcast/telephone sound with bandwidth limiting,
 * distortion, static noise, and compression.
 *
 * Parameters:
 * - Low Cut (100-1000 Hz)
 * - High Cut (1000-8000 Hz)
 * - Breakup (Distortion 0-24dB)
 * - Static (Noise 0-1)
 * - Squash (Compression 0-100%)
 * - Mix (Dry/Wet 0-1)
 */
class RadioEffect : public BaseEffect {
 public:
  RadioEffect(juce::AudioProcessorValueTreeState& apvts);
  ~RadioEffect() override = default;

  void prepareToPlay(double sampleRate, int samplesPerBlock,
                     int numChannels) override;
  void processBlock(juce::AudioBuffer<float>& buffer) override;
  void reset() override;

  void setParameterValue(int paramIndex, float normalizedValue) override;
  float getParameterValue(int paramIndex) const override;

  // Unused track-specific methods
  void processTrackBlock(
      const juce::AudioBuffer<float>&, juce::AudioBuffer<float>&, int, int, int,
      double, const juce::AudioPlayHead::CurrentPositionInfo&) override {};
  void updateTempo(double, double, int) override {};

 private:
  void parameterChanged(const juce::String& parameterID,
                        float newValue) override;
  void updateParameters();

  // DSP Chain Types
  using FilterType =
      juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>,
                                     juce::dsp::IIR::Coefficients<float>>;
  using WaveShaperType =
      juce::dsp::WaveShaper<float>;  // Optional: wrap in Oversampling if needed
  using CompressorType = juce::dsp::Compressor<float>;

  // DSP Components (Individual to allow manual insertion of Distortion)
  FilterType highPassFilter;
  FilterType lowPassFilter;
  CompressorType compressor;

  // Parameters
  std::atomic<float>* freqLowParam = nullptr;
  std::atomic<float>* freqHighParam = nullptr;
  std::atomic<float>* distortionParam = nullptr;
  std::atomic<float>* noiseParam = nullptr;
  std::atomic<float>* compressParam = nullptr;
  std::atomic<float>* mixParam = nullptr;

  // Smoothed values
  juce::LinearSmoothedValue<float> smoothMix;
  juce::LinearSmoothedValue<float> smoothNoiseLevel;

  // Internal state
  double currentSampleRate = 44100.0;
  juce::Random randomGenerator;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RadioEffect)
};

}  // namespace VirtualLoopStationEffects
