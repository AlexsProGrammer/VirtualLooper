/*
  ==============================================================================

    PanningDelayEffect.cpp
    Created: 29 Jan 2026
    Author:  VirtualLooper Agent

  ==============================================================================
*/

#include "PanningDelayEffect.h"

#include <cmath>

namespace VirtualLoopStationEffects {

PanningDelayEffect::PanningDelayEffect(
    juce::AudioProcessorValueTreeState& apvts)
    : BaseEffect(apvts),
      delayLine(static_cast<int>(
          std::ceil(VirtualLooper::maxDelaySecondsForTempo() * 96000.0)) + 16)
{
  // Initialize Smoothed Values
  smoothedFeedback.setCurrentAndTargetValue(0.4f);
  smoothedMix.setCurrentAndTargetValue(0.5f);
  smoothedDamp.setCurrentAndTargetValue(5000.0f);
  smoothedWidth.setCurrentAndTargetValue(1.0f);
  smoothedTime.setCurrentAndTargetValue(375.0f);

  updateDelayTime();
}

void PanningDelayEffect::prepareToPlay(double sampleRate, int samplesPerBlock,
                                       int numChannels) {
  currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
  this->numChannels = numChannels;
  currentSamplesPerBeat =
      (currentBPM > 0.1) ? (currentSampleRate * 60.0 / currentBPM)
                         : (currentSampleRate * 0.5);

  const double maxSec = VirtualLooper::maxDelaySecondsForTempo();
  maxDelayMs = maxSec * 1000.0;
  const int maxDelaySamples =
      static_cast<int>(std::ceil(maxSec * currentSampleRate));

  juce::dsp::ProcessSpec spec;
  spec.sampleRate = currentSampleRate;
  spec.maximumBlockSize = static_cast<juce::uint32>(samplesPerBlock);
  spec.numChannels = static_cast<juce::uint32>(numChannels);

  delayLine.prepare(spec);
  delayLine.setMaximumDelayInSamples(maxDelaySamples);

  for (auto& filter : dampingFilters) {
    filter.prepare(spec);
    filter.setType(juce::dsp::FirstOrderTPTFilterType::lowpass);
  }

  updateLocalValues();
  reset();
}

void PanningDelayEffect::reset() {
  delayLine.reset();
  for (auto& filter : dampingFilters) filter.reset();

  smoothedFeedback.reset(currentSampleRate, 0.05);  // 50ms smoothing
  smoothedMix.reset(currentSampleRate, 0.05);
  smoothedDamp.reset(currentSampleRate, 0.05);
  smoothedWidth.reset(currentSampleRate, 0.05);
  smoothedTime.reset(currentSampleRate,
                     0.2);  // Slower smoothing for time to minimize pitch warp
                            // artifacts (or embrace them)

  // Snap to targets
  smoothedTime.setCurrentAndTargetValue(smoothedTime.getTargetValue());
  smoothedFeedback.setCurrentAndTargetValue(smoothedFeedback.getTargetValue());
  smoothedMix.setCurrentAndTargetValue(smoothedMix.getTargetValue());
  smoothedDamp.setCurrentAndTargetValue(smoothedDamp.getTargetValue());
  smoothedWidth.setCurrentAndTargetValue(smoothedWidth.getTargetValue());
}

void PanningDelayEffect::updateTempo(double bpm, double sampleRate,
                                     int /*loopLength*/) {
  if (sampleRate > 0.0) currentSampleRate = sampleRate;
  if (bpm > 0.0) {
    currentBPM = bpm;
    currentSamplesPerBeat = (currentSampleRate * 60.0) / bpm;
    updateDelayTime();
  }
}

void PanningDelayEffect::updateLocalValues() {
  if (parameterBank == nullptr) return;
  // effects.json order: 0=Time, 1=Sync, 2=Feedback, 3=Mix, 4=Damp, 5=Width
  targetDelayTimeMs = getBankParam(0);
  syncChoiceIndex = juce::jlimit(0, 7, getBankParamInt(1));
  smoothedFeedback.setTargetValue(getBankParam(2));
  smoothedMix.setTargetValue(getBankParam(3));
  smoothedDamp.setTargetValue(getBankParam(4));
  smoothedWidth.setTargetValue(getBankParam(5));
  updateDelayTime();
}

void PanningDelayEffect::updateDelayTime() {
  const double syncedMs = VirtualLooper::delaySyncMs(
      syncChoiceIndex, currentSamplesPerBeat, currentSampleRate,
      targetDelayTimeMs);
  smoothedTime.setTargetValue(static_cast<float>(
      juce::jlimit(10.0, maxDelayMs, syncedMs)));
}

void PanningDelayEffect::process(juce::AudioBuffer<float>& audio,
                                 const VirtualLooper::ProcessContext& ctx) {
  if (ctx.sampleRate > 0.0) currentSampleRate = ctx.sampleRate;
  if (ctx.samplesPerBeat > 0.0) {
    currentSamplesPerBeat = ctx.samplesPerBeat;
    currentBPM = (currentSampleRate * 60.0) / currentSamplesPerBeat;
  }
  processBlock(audio);
}

void PanningDelayEffect::processBlock(juce::AudioBuffer<float>& buffer) {
  updateLocalValues();
  const int numSamples = buffer.getNumSamples();
  int ch = buffer.getNumChannels();
  const float maxDelaySamples =
      static_cast<float>(delayLine.getMaximumDelayInSamples());

  auto* L = buffer.getWritePointer(0);
  auto* R = (ch > 1) ? buffer.getWritePointer(1) : nullptr;

  for (int i = 0; i < numSamples; ++i) {
    // 1. Update Parameters per sample
    float timeMs = smoothedTime.getNextValue();
    float fbk = smoothedFeedback.getNextValue();
    float mix = smoothedMix.getNextValue();
    float dampFreq = smoothedDamp.getNextValue();
    float width = smoothedWidth.getNextValue();

    // Update filters
    dampingFilters[0].setCutoffFrequency(dampFreq);
    if (ch > 1) dampingFilters[1].setCutoffFrequency(dampFreq);

    // Update delay line time
    // Note: setting delay per sample is heavy for Lagrange?
    // It's designed for it, but let's see. Pitch shifting occurs.
    float delaySamples = juce::jlimit(
        0.0f, maxDelaySamples,
        static_cast<float>(timeMs * currentSampleRate / 1000.0));
    delayLine.setDelay(delaySamples);

    // 2. Read Inputs
    float inL = L[i];
    float inR = (R) ? R[i] : inL;

    // 3. Pop from Delay (Read Heads)
    // For Ping Pong:
    // We typically want to READ from the delay lines first.
    float delL = delayLine.popSample(0);
    float delR = (ch > 1) ? delayLine.popSample(1) : delL;

    // 4. Feedback Processing (Filter + Saturation)
    // Apply damping to the delayed signal
    float filtL = dampingFilters[0].processSample(0, delL);
    float filtR = (ch > 1) ? dampingFilters[1].processSample(0, delR) : filtL;

    // 5. Cross-Feedback Matrix
    // Ping-Pong: Left input + Right Delay -> Left Line
    //            Right input + Left Delay -> Right Line
    // A simpler method for true Ping-Pong (L->R->L):
    //   Line L input = InL + (FiltR * fbk)
    //   Line R input = InR + (FiltL * fbk)

    float feedL = inL + (filtR * fbk);
    float feedR = inR + (filtL * fbk);

    // Soft Clip / Saturation to prevent explosion
    feedL = std::tanh(feedL);
    feedR = std::tanh(feedR);

    // 6. Push to Delay (Write Heads)
    delayLine.pushSample(0, feedL);
    if (ch > 1) delayLine.pushSample(1, feedR);

    // 7. Output Logic & Width
    // The "Wet" signal is the delayed signal (filtL/filtR).
    // Width Control:
    //   Width 1.0: L=FiltL, R=FiltR
    //   Width 0.0: L=Mid, R=Mid

    float mid = (filtL + filtR) * 0.5f;
    float side = (filtL - filtR) * 0.5f;

    float wetL = mid + side * width;
    float wetR = mid - side * width;

    // 8. Mix
    L[i] = inL * (1.0f - mix) + wetL * mix;
    if (R) R[i] = inR * (1.0f - mix) + wetR * mix;
  }
}

void PanningDelayEffect::parameterChanged(const juce::String& parameterID,
                                          float newValue) {
  if (parameterID == "PanningDelayTime") {
    targetDelayTimeMs = newValue;
    updateDelayTime();
  } else if (parameterID == "PanningDelaySync") {
    syncChoiceIndex = juce::jlimit(0, 7, juce::roundToInt(newValue));
    updateDelayTime();
  } else if (parameterID == "PanningDelayFeedback") {
    smoothedFeedback.setTargetValue(newValue);
  } else if (parameterID == "PanningDelayMix") {
    smoothedMix.setTargetValue(newValue);
  } else if (parameterID == "PanningDelayDamp") {
    smoothedDamp.setTargetValue(newValue);
  } else if (parameterID == "PanningDelayWidth") {
    smoothedWidth.setTargetValue(newValue);
  }
}

void PanningDelayEffect::setParameterValue(int paramIndex, float value) {
  if (parameterBank != nullptr)
    parameterBank->set(boundEffectId, static_cast<size_t>(paramIndex), value);

  switch (paramIndex) {
    case 0:
      targetDelayTimeMs = value;
      updateDelayTime();
      break;
    case 1:
      syncChoiceIndex = juce::jlimit(0, 7, juce::roundToInt(value));
      updateDelayTime();
      break;
    case 2:
      smoothedFeedback.setTargetValue(value);
      break;
    case 3:
      smoothedMix.setTargetValue(value);
      break;
    case 4:
      smoothedDamp.setTargetValue(value);
      break;
    case 5:
      smoothedWidth.setTargetValue(value);
      break;
    default:
      break;
  }
}

float PanningDelayEffect::getParameterValue(int paramIndex) const {
  if (parameterBank != nullptr)
    return parameterBank->get(boundEffectId, static_cast<size_t>(paramIndex));

  switch (paramIndex) {
    case 0: return targetDelayTimeMs;
    case 1: return static_cast<float>(syncChoiceIndex);
    case 2: return smoothedFeedback.getTargetValue();
    case 3: return smoothedMix.getTargetValue();
    case 4: return smoothedDamp.getTargetValue();
    case 5: return smoothedWidth.getTargetValue();
    default: return 0.0f;
  }
}

}  // namespace VirtualLoopStationEffects
