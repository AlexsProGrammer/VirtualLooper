#pragma once

#include <JuceHeader.h>
#include <juce_dsp/juce_dsp.h>

#include "../BaseEffect.h"

namespace VirtualLoopStationEffects {

class DelayEffect : public BaseEffect {
 public:
  DelayEffect(juce::AudioProcessorValueTreeState& apvts);
  ~DelayEffect() override = default;

  void prepareToPlay(double sampleRate, int samplesPerBlock,
                     int numChannels) override;
  void processBlock(juce::AudioBuffer<float>& buffer) override;
  void reset() override;

  void setParameterValue(int paramIndex, float normalizedValue) override;
  float getParameterValue(int paramIndex) const override;

  // We do not strictly need processTrackBlock for the core delay interpolation
  // unless we want perfect sample-accurate sync, but usually standard
  // processBlock with tempo info is sufficient. However, to match Slicer
  // architecture, we can keep it available.
  void processTrackBlock(
      const juce::AudioBuffer<float>& inputBuffer,
      juce::AudioBuffer<float>& outputBuffer, int numSamples,
      int trackPlayPosition, int loopLengthInSamples, double samplesPerBeat,
      const juce::AudioPlayHead::CurrentPositionInfo& posInfo)
      override;  // Empty impl or usage if needed

  void updateTempo(double bpm, double sampleRate, int loopLength) override;

 private:
  void parameterChanged(const juce::String& parameterID,
                        float newValue) override;
  void updateLocalValues();
  void updateDelayLineProperties();

  // DSP Objects
  juce::dsp::DelayLine<float,
                       juce::dsp::DelayLineInterpolationTypes::Lagrange3rd>
      delayLine;

  // Feedback path filters (Stereo)
  std::array<juce::dsp::FirstOrderTPTFilter<float>, 2> feedbackFilters;

  // Smoothed Parameters
  juce::SmoothedValue<float> smoothedTimeMs;
  juce::SmoothedValue<float> smoothedFeedback;
  juce::SmoothedValue<float> smoothedMix;
  juce::SmoothedValue<float> smoothedDampFreq;
  juce::SmoothedValue<float>
      smoothedStereoWidth;  // 0.0=Mono/Normal, 1.0=Wide/PingPong

  // State
  double currentSampleRate = 44100.0;
  double currentBPM = 120.0;

  // Parameter Local Values
  float targetTimeMs = 375.0f;
  int syncMode = 2;  // 1/4 default
  float feedback = 0.3f;
  float mix = 0.4f;
  float dampFreq = 5000.0f;
  float stereoWidth = 0.0f;

  // Parameter Pointers
  std::atomic<float>* timeParam = nullptr;
  std::atomic<float>* syncParam = nullptr;  // Choice Index
  std::atomic<float>* feedbackParam = nullptr;
  std::atomic<float>* mixParam = nullptr;
  std::atomic<float>* dampParam = nullptr;
  std::atomic<float>* stereoParam = nullptr;

  double getSyncedTimeMs();

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DelayEffect)
};

}  // namespace VirtualLoopStationEffects