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
      delayLine(192000)  // Max 4 seconds approx to be safe (2s at 96k)
{
  // Initialize Smoothed Values
  smoothedFeedback.setCurrentAndTargetValue(0.4f);
  smoothedMix.setCurrentAndTargetValue(0.5f);
  smoothedDamp.setCurrentAndTargetValue(5000.0f);
  smoothedWidth.setCurrentAndTargetValue(1.0f);
  smoothedTime.setCurrentAndTargetValue(375.0f);

  // Register listeners
  processorState.addParameterListener("PanningDelayTime", this);
  processorState.addParameterListener("PanningDelaySync", this);
  processorState.addParameterListener("PanningDelayFeedback", this);
  processorState.addParameterListener("PanningDelayMix", this);
  processorState.addParameterListener("PanningDelayDamp", this);
  processorState.addParameterListener("PanningDelayWidth", this);

  updateDelayTime();
}

void PanningDelayEffect::prepareToPlay(double sampleRate, int samplesPerBlock,
                                       int numChannels) {
  currentSampleRate = sampleRate;
  this->numChannels = numChannels;

  juce::dsp::ProcessSpec spec;
  spec.sampleRate = sampleRate;
  spec.maximumBlockSize = static_cast<juce::uint32>(samplesPerBlock);
  spec.numChannels = static_cast<juce::uint32>(
      numChannels);  // Stereo strictly needed for PingPong?

  delayLine.prepare(spec);
  delayLine.setMaximumDelayInSamples(2.0 * sampleRate);  // 2.0s buffer

  for (auto& filter : dampingFilters) {
    filter.prepare(spec);
    filter.setType(juce::dsp::FirstOrderTPTFilterType::lowpass);
  }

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
                                     int loopLength) {
  if (bpm > 0.0) {
    currentBPM = bpm;
    updateDelayTime();
  }
}

void PanningDelayEffect::updateDelayTime() {
  // If Sync is Free (index 0), use manual time
  if (syncChoiceIndex == 0) {
    // Manual Time is in targetDelayTimeMs
    smoothedTime.setTargetValue(targetDelayTimeMs);
    return;
  }

  // Calculate synced time
  double msPerBeat = (60.0 / currentBPM) * 1000.0;
  double noteMultiplier = 1.0;

  // "Free", "1/2", "1/4", "1/8", "1/16", "1/32", "1/4T", "1/8T"
  switch (syncChoiceIndex) {
    case 1:
      noteMultiplier = 2.0;
      break;  // 1/2
    case 2:
      noteMultiplier = 1.0;
      break;  // 1/4
    case 3:
      noteMultiplier = 0.5;
      break;  // 1/8
    case 4:
      noteMultiplier = 0.25;
      break;  // 1/16
    case 5:
      noteMultiplier = 0.125;
      break;  // 1/32
    case 6:
      noteMultiplier = 2.0 / 3.0;
      break;  // 1/4T (Triplet)? Usually 1/4T means 1/4 Triplet?
              // 1/4 note triplet = 1 beat * 2/3? Or 1 beat / 3?
              // Standard: "1/4T" often means triplet of 1/2 note? No, "1/4T" =
              // quarter note triplet = 1/4 * 2/3 = 1/6 note duration. Let's
              // assume standard triplet: value * 2/3. 1/4T: 1 beat * 2/3 (makes
              // 3 in space of 2)
      noteMultiplier = 1.0 * (2.0 / 3.0);
      break;
    case 7:
      noteMultiplier = 0.5 * (2.0 / 3.0);
      break;  // 1/8T
    default:
      noteMultiplier = 1.0;
      break;
  }

  double syncedMs = msPerBeat * noteMultiplier;

  // Clamp to 10ms - 2000ms
  syncedMs = juce::jlimit(10.0, 2000.0, syncedMs);

  smoothedTime.setTargetValue(static_cast<float>(syncedMs));
}

void PanningDelayEffect::processBlock(juce::AudioBuffer<float>& buffer) {
  const int numSamples = buffer.getNumSamples();
  int ch = buffer.getNumChannels();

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
    float delaySamples =
        static_cast<float>(timeMs * currentSampleRate / 1000.0);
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
    // Value is normalized 0..1 usually? Or index if AudioParameterChoice logic
    // differs? APVTS listeners get the normalized value usually? No, newValue
    // is the "denormalized" value for float params, but for Choice params it
    // might be index or normalized depending on listener implementation?
    // Actually, AudioProcessorValueTreeState::Listener::parameterChanged sends
    // the *value*. For Choice param, `getValue()` returns normalized. But let's
    // check how we stored it. Easier to safely fetch the parameter index via
    // getParameter().
    auto* param = dynamic_cast<juce::AudioParameterChoice*>(
        processorState.getParameter("PanningDelaySync"));
    if (param) {
      syncChoiceIndex = param->getIndex();
      updateDelayTime();
    }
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

void PanningDelayEffect::setParameterValue(int paramIndex,
                                           float normalizedValue) {
  // Legacy support if needed, map index to ID
  // 0: Time, 1: Sync, 2: Fbk, 3: Mix, 4: Damp, 5: Width
  // But APVTS handles this usually.
  // If needed:
  switch (paramIndex) {
    case 0:
      processorState.getParameter("PanningDelayTime")
          ->setValueNotifyingHost(normalizedValue);
      break;
    case 1:
      processorState.getParameter("PanningDelaySync")
          ->setValueNotifyingHost(normalizedValue);
      break;
    case 2:
      processorState.getParameter("PanningDelayFeedback")
          ->setValueNotifyingHost(normalizedValue);
      break;
    case 3:
      processorState.getParameter("PanningDelayMix")
          ->setValueNotifyingHost(normalizedValue);
      break;
    case 4:
      processorState.getParameter("PanningDelayDamp")
          ->setValueNotifyingHost(normalizedValue);
      break;
    case 5:
      processorState.getParameter("PanningDelayWidth")
          ->setValueNotifyingHost(normalizedValue);
      break;
  }
}

float PanningDelayEffect::getParameterValue(int paramIndex) const {
  switch (paramIndex) {
    case 0:
      return processorState.getParameter("PanningDelayTime")->getValue();
    case 1:
      return processorState.getParameter("PanningDelaySync")->getValue();
    case 2:
      return processorState.getParameter("PanningDelayFeedback")->getValue();
    case 3:
      return processorState.getParameter("PanningDelayMix")->getValue();
    case 4:
      return processorState.getParameter("PanningDelayDamp")->getValue();
    case 5:
      return processorState.getParameter("PanningDelayWidth")->getValue();
    default:
      return 0.0f;
  }
}

}  // namespace VirtualLoopStationEffects
