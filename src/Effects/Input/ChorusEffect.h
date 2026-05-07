#pragma once

#include <JuceHeader.h>

#include <vector>

#include "../BaseEffect.h"

namespace VirtualLoopStationEffects {

/**
 * @brief Chorus Effect.
 * Implements a modulated delay line chorus effect based on the JUCE DSP
 * Knowledge Base. Features Lagrange 3rd order interpolation for high fidelity
 * and stereo spread control.
 *
 * @parameters
 * - Rate: LFO Frequency (0.1 - 10.0 Hz)
 * - Depth: Modulation intensity (0.0 - 1.0)
 * - Centre: Base delay time (5.0 - 30.0 ms)
 * - Mix: Dry/Wet mix (0.0 - 1.0)
 * - Width: Stereo LFO phase offset (0.0 - 1.0)
 * - Feedback: Feedback amount (0.0 - 0.9)
 */
class ChorusEffect : public BaseEffect {
 public:
  ChorusEffect(juce::AudioProcessorValueTreeState& apvts);
  ~ChorusEffect() override = default;

  void prepareToPlay(double sampleRate, int samplesPerBlock,
                     int numChannels) override;
  void processBlock(juce::AudioBuffer<float>& buffer) override;
  void reset() override;

  void setParameterValue(int paramIndex, float normalizedValue) override;
  float getParameterValue(int paramIndex) const override;

  // Unused abstract methods from BaseEffect
  void processTrackBlock(
      const juce::AudioBuffer<float>& inputBuffer,
      juce::AudioBuffer<float>& outputBuffer, int numSamples,
      int trackPlayPosition, int loopLengthInSamples, double samplesPerBeat,
      const juce::AudioPlayHead::CurrentPositionInfo& posInfo) override {};
  void updateTempo(double bpm, double sampleRate, int loopLength) override {};

 private:
  void parameterChanged(const juce::String& parameterID,
                        float newValue) override;
  void updateLocalValues();

  // Parameter pointers
  std::atomic<float>* rateParam = nullptr;
  std::atomic<float>* depthParam = nullptr;
  std::atomic<float>* centreParam = nullptr;
  std::atomic<float>* mixParam = nullptr;
  std::atomic<float>* widthParam = nullptr;
  std::atomic<float>* feedbackParam = nullptr;

  // Cached Parameter values
  float rateValue = 1.5f;
  float depthValue = 0.25f;
  float centreValue = 15.0f;
  float mixValue = 0.5f;
  float widthValue = 1.0f;
  float feedbackValue = 0.0f;

  // Smoothing
  juce::LinearSmoothedValue<float> smoothedCentre;
  juce::LinearSmoothedValue<float> smoothedDepth;
  juce::LinearSmoothedValue<float> smoothedMix;
  juce::LinearSmoothedValue<float> smoothedFeedback;

  // DSP State
  double currentSampleRate = 44100.0;
  int numChannels = 2;  // Default to stereo

  // Use Lagrange3rd for high quality interpolation as requested
  using DelayLineType =
      juce::dsp::DelayLine<float,
                           juce::dsp::DelayLineInterpolationTypes::Lagrange3rd>;
  std::vector<std::unique_ptr<DelayLineType>> delayLines;
  std::vector<float>
      feedbackStore;  // Store last output sample for feedback loop

  float lfoPhase = 0.0f;  // 0..2PI

  juce::dsp::ProcessSpec processSpec;
  bool isPrepared = false;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChorusEffect)
};

}  // namespace VirtualLoopStationEffects