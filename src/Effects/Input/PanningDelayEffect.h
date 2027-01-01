/*
  ==============================================================================

    PanningDelayEffect.h
    Created: 29 Jan 2026
    Author:  VirtualLooper Agent

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include "../BaseEffect.h"

namespace VirtualLoopStationEffects {

/**
 * @brief Panning Delay Effect (Ping-Pong).
 * Creates a rhythmic stereo delay that bounces between left and right channels
 * using cross-feedback.
 *
 * @features
 * - DSP DelayLine with Lagrange interpolation (Smoother pitch changes).
 * - Cross-Feedback Matrix (Left output feeds Right input, and vice versa).
 * - Tempo Sync (1/4, 1/8, etc.).
 * - Damping Low-Pass Filter in feedback loop.
 * - Width control (Mono <-> Full Ping-Pong).
 * - Parameter Smoothing.
 */
class PanningDelayEffect : public BaseEffect {
 public:
  PanningDelayEffect(juce::AudioProcessorValueTreeState& apvts);
  ~PanningDelayEffect() override = default;

  void prepareToPlay(double sampleRate, int samplesPerBlock,
                     int numChannels) override;
  void processBlock(juce::AudioBuffer<float>& buffer) override;
  void process(juce::AudioBuffer<float>& audio,
               const VirtualLooper::ProcessContext& ctx) override;
  void reset() override;
  void parameterChanged(const juce::String& parameterID,
                        float newValue) override;

  // BaseEffect overrides (legacy UI support)
  void setParameterValue(int paramIndex, float normalizedValue) override;
  float getParameterValue(int paramIndex) const override;

  void processTrackBlock(
      const juce::AudioBuffer<float>& inputBuffer,
      juce::AudioBuffer<float>& outputBuffer, int numSamples,
      int trackPlayPosition, int loopLengthInSamples, double samplesPerBeat,
      const juce::AudioPlayHead::CurrentPositionInfo& posInfo) override {};

  void updateTempo(double bpm, double sampleRate, int loopLength) override;

 private:
  void updateDelayTime();
  void updateLocalValues();

  // DSP Objects
  // Using Lagrange3rd for high quality, click-free delay time modulation
  juce::dsp::DelayLine<float,
                       juce::dsp::DelayLineInterpolationTypes::Lagrange3rd>
      delayLine;

  // One-Pole Low Pass Filters for Feedback Damping
  std::array<juce::dsp::FirstOrderTPTFilter<float>, 2> dampingFilters;

  // Smoothed Parameters
  juce::LinearSmoothedValue<float> smoothedFeedback;
  juce::LinearSmoothedValue<float> smoothedMix;
  juce::LinearSmoothedValue<float> smoothedDamp;
  juce::LinearSmoothedValue<float> smoothedWidth;
  juce::LinearSmoothedValue<float> smoothedTime;

  // Internal State
  double currentSampleRate = 44100.0;
  int numChannels = 2;
  double currentBPM = 120.0;
  double currentSamplesPerBeat = 22050.0;
  double maxDelayMs = 4500.0;

  // Parameter Caching
  float targetDelayTimeMs = 375.0f;
  int syncChoiceIndex = 2;  // Default 1/4

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PanningDelayEffect)
};

}  // namespace VirtualLoopStationEffects