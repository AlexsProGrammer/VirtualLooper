#include "DelayEffect.h"

#include <cmath>

namespace VirtualLoopStationEffects {

DelayEffect::DelayEffect(juce::AudioProcessorValueTreeState& apvts)
    : BaseEffect(apvts),
      delayLine(static_cast<int>(
          std::ceil(VirtualLooper::maxDelaySecondsForTempo() * 96000.0)) + 16) {
  updateLocalValues();
}

void DelayEffect::prepareToPlay(double sampleRate, int samplesPerBlock,
                                int numChannels) {
  currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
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

  for (auto& filter : feedbackFilters) {
    filter.prepare(spec);
    filter.setType(juce::dsp::FirstOrderTPTFilterType::lowpass);
  }

  // Initialize smoothed values
  smoothedTimeMs.reset(sampleRate,
                       0.05);  // 50ms smoothing for time (tape effect)
  smoothedFeedback.reset(sampleRate, 0.02);
  smoothedMix.reset(sampleRate, 0.02);
  smoothedDampFreq.reset(sampleRate, 0.02);
  smoothedStereoWidth.reset(sampleRate, 0.02);

  // Initial sync
  updateLocalValues();
  smoothedTimeMs.setCurrentAndTargetValue(targetTimeMs);
  smoothedFeedback.setCurrentAndTargetValue(feedback);
  smoothedMix.setCurrentAndTargetValue(mix);
  smoothedDampFreq.setCurrentAndTargetValue(dampFreq);
  smoothedStereoWidth.setCurrentAndTargetValue(stereoWidth);

  reset();
}

void DelayEffect::reset() {
  delayLine.reset();
  for (auto& filter : feedbackFilters) {
    filter.reset();
  }
}

void DelayEffect::process(juce::AudioBuffer<float>& audio,
                          const VirtualLooper::ProcessContext& ctx) {
  if (ctx.sampleRate > 0.0) currentSampleRate = ctx.sampleRate;
  if (ctx.samplesPerBeat > 0.0) {
    currentSamplesPerBeat = ctx.samplesPerBeat;
    currentBPM = (currentSampleRate * 60.0) / currentSamplesPerBeat;
  }
  processBlock(audio);
}

void DelayEffect::processBlock(juce::AudioBuffer<float>& buffer) {
  // 1. Update Parameters (if changed via GUI)
  updateLocalValues();

  // Calculate target time based on Sync (clamped to real buffer max, M18)
  const float actualTargetTimeMs =
      juce::jlimit(1.0f, static_cast<float>(maxDelayMs),
                   static_cast<float>(getSyncedTimeMs()));
  smoothedTimeMs.setTargetValue(actualTargetTimeMs);

  smoothedFeedback.setTargetValue(feedback);
  smoothedMix.setTargetValue(mix);
  smoothedDampFreq.setTargetValue(dampFreq);
  smoothedStereoWidth.setTargetValue(stereoWidth);

  auto numSamples = buffer.getNumSamples();
  auto numChannels = buffer.getNumChannels();
  const float maxDelaySamples =
      static_cast<float>(delayLine.getMaximumDelayInSamples());

  // Context for processing
  auto* leftChannel = buffer.getWritePointer(0);
  auto* rightChannel = (numChannels > 1) ? buffer.getWritePointer(1) : nullptr;

  for (int i = 0; i < numSamples; ++i) {
    // Update smoothed params per sample
    float currentTimeMs = smoothedTimeMs.getNextValue();
    float currentFeedback = smoothedFeedback.getNextValue();
    float currentMix = smoothedMix.getNextValue();
    float currentDamp = smoothedDampFreq.getNextValue();
    float currentStereo = smoothedStereoWidth.getNextValue();

    // Calculate delay times in samples (clamped to buffer capacity)
    float delaySamplesL = juce::jlimit(
        0.0f, maxDelaySamples,
        (currentTimeMs / 1000.0f) * static_cast<float>(currentSampleRate));
    float delaySamplesR = juce::jlimit(
        0.0f, maxDelaySamples, delaySamplesL * (1.0f + (currentStereo * 0.5f)));

    // 1. Pop old samples from delay line (advance read pointer on both
    // channels so the right channel echoes properly — H13).
    float delayedL = delayLine.popSample(0, delaySamplesL, true);
    float delayedR =
        (numChannels > 1) ? delayLine.popSample(1, delaySamplesR, true) : 0.0f;

    // 2. Feedback Filters (Dampening)
    feedbackFilters[0].setCutoffFrequency(currentDamp);
    float filteredL = feedbackFilters[0].processSample(0, delayedL);

    float filteredR = 0.0f;
    if (numChannels > 1) {
      feedbackFilters[1].setCutoffFrequency(currentDamp);
      filteredR = feedbackFilters[1].processSample(0, delayedR);
    }

    // 3. Process Feedback & Saturation
    float inputL = leftChannel[i];
    float inputR = (rightChannel) ? rightChannel[i] : inputL;

    // Soft clipper on feedback to prevent explosion
    float feedbackSignalL = std::tanh(filteredL * currentFeedback);
    float feedbackSignalR = std::tanh(filteredR * currentFeedback);

    float toDelayL = inputL + feedbackSignalL;
    float toDelayR = inputR + feedbackSignalR;

    // 4. Push to Line
    delayLine.pushSample(0, toDelayL);
    if (numChannels > 1) delayLine.pushSample(1, toDelayR);

    // 5. Output Mix
    leftChannel[i] = (inputL * (1.0f - currentMix)) + (delayedL * currentMix);
    if (rightChannel) {
      rightChannel[i] =
          (inputR * (1.0f - currentMix)) + (delayedR * currentMix);
    }
  }
}

void DelayEffect::processTrackBlock(
    const juce::AudioBuffer<float>& inputBuffer,
    juce::AudioBuffer<float>& outputBuffer, int numSamples,
    int trackPlayPosition, int loopLengthInSamples, double samplesPerBeat,
    const juce::AudioPlayHead::CurrentPositionInfo& posInfo) {
  // For now, simpler implementation: call processBlock.
  // We update tempo info if available (though updateTempo usually called
  // separately)
  if (posInfo.bpm > 0) currentBPM = posInfo.bpm;
  processBlock(outputBuffer);
}

void DelayEffect::updateTempo(double bpm, double sampleRate, int /*loopLength*/) {
  currentBPM = bpm;
  if (sampleRate > 0.0) currentSampleRate = sampleRate;
  if (bpm > 0.1) currentSamplesPerBeat = (currentSampleRate * 60.0) / bpm;
}

void DelayEffect::parameterChanged(const juce::String& parameterID,
                                   float newValue) {
  updateLocalValues();
}

void DelayEffect::updateLocalValues() {
  if (parameterBank == nullptr) return;
  // effects.json order: 0=Time, 1=Sync, 2=Feedback, 3=Mix, 4=Damp, 5=Stereo
  targetTimeMs = getBankParam(0);
  syncMode = getBankParamInt(1);
  feedback = getBankParam(2);
  mix = getBankParam(3);
  dampFreq = getBankParam(4);
  stereoWidth = getBankParam(5);
}

double DelayEffect::getSyncedTimeMs() {
  return VirtualLooper::delaySyncMs(syncMode, currentSamplesPerBeat,
                                    currentSampleRate, targetTimeMs);
}

void DelayEffect::setParameterValue(int paramIndex, float value) {
  if (parameterBank != nullptr) {
    parameterBank->set(boundEffectId, static_cast<size_t>(paramIndex), value);
  }
  updateLocalValues();
}

float DelayEffect::getParameterValue(int paramIndex) const {
  if (parameterBank != nullptr) {
    return parameterBank->get(boundEffectId, static_cast<size_t>(paramIndex));
  }
  switch (paramIndex) {
    case 0: return targetTimeMs;
    case 1: return static_cast<float>(syncMode);
    case 2: return feedback;
    case 3: return mix;
    case 4: return dampFreq;
    case 5: return stereoWidth;
    default: return 0.0f;
  }
}

}  // namespace VirtualLoopStationEffects
