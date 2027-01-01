#include "DelayEffect.h"

#include <cmath>

namespace VirtualLoopStationEffects {

DelayEffect::DelayEffect(juce::AudioProcessorValueTreeState& apvts)
    : BaseEffect(apvts),
      delayLine(192000) {  // Max buffer size handles ~4s at 48k
  updateLocalValues();
}

void DelayEffect::prepareToPlay(double sampleRate, int samplesPerBlock,
                                int numChannels) {
  currentSampleRate = sampleRate;

  juce::dsp::ProcessSpec spec;
  spec.sampleRate = sampleRate;
  spec.maximumBlockSize = static_cast<juce::uint32>(samplesPerBlock);
  spec.numChannels = static_cast<juce::uint32>(numChannels);

  delayLine.prepare(spec);
  delayLine.setMaximumDelayInSamples(2.0 * sampleRate);  // 2 seconds max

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

void DelayEffect::processBlock(juce::AudioBuffer<float>& buffer) {
  // 1. Update Parameters (if changed via GUI)
  // Local values are updated by parameterChanged callback ideally or here if
  // polled Base class handles updates? No, manual update often safer for atomic
  updateLocalValues();

  // Calculate target time based on Sync
  float actualTargetTimeMs = static_cast<float>(getSyncedTimeMs());
  smoothedTimeMs.setTargetValue(actualTargetTimeMs);

  smoothedFeedback.setTargetValue(feedback);
  smoothedMix.setTargetValue(mix);
  smoothedDampFreq.setTargetValue(dampFreq);
  smoothedStereoWidth.setTargetValue(stereoWidth);

  auto numSamples = buffer.getNumSamples();
  auto numChannels = buffer.getNumChannels();

  // Prepare separate dry buffer
  juce::AudioBuffer<float> dryBuffer;
  dryBuffer.makeCopyOf(buffer);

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

    // Calculate delay times in samples
    // Stereo Width Logic: Offset Right channel time to create width
    // Ping-Pongish effect: R channel delay = L * (1 + width*0.5)
    // Or simpler offset: R = L + (width * 20ms) for Haas effect?
    // Let's use ratio for rhythmic "ping pong" feel:
    // If width > 0, we can make R channel 1.5x time (dotted feel) or simply
    // offset. Let's go with a ratio offset: R = L * (1 + width * 0.33) ->
    // Max 1.33x delay on right.
    float delaySamplesL = (currentTimeMs / 1000.0f) * (float)currentSampleRate;
    float delaySamplesR = delaySamplesL * (1.0f + (currentStereo * 0.5f));

    // Push inputs to DelayLine
    // We need to read first to create feedback loop!

    // 1. Pop old samples from delay line
    float delayedL = delayLine.popSample(
        0, delaySamplesL, true);  // Update read pointer? No, push updates write
    // delayLine.popSample(ch, delay, updateReadPointer) -> wait, standard usage
    // is: pushSample, then popSample relative to write addr? JUCE DelayLine:
    // pushSample adds to buffer. popSample gets from (write - delay). Standard
    // feedback delay:
    //   delayed = pop(delay)
    //   out = input + delayed * fbk
    //   push(out)

    float delayedR =
        (numChannels > 1) ? delayLine.popSample(1, delaySamplesR, false) : 0.0f;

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

void DelayEffect::updateTempo(double bpm, double sampleRate, int loopLength) {
  currentBPM = bpm;
  currentSampleRate = sampleRate;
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
  if (syncMode == 0) {  // Free
    return targetTimeMs;
  }

  // Calculate ms per beat
  if (currentBPM <= 0.1) return targetTimeMs;

  double msPerBeat = 60000.0 / currentBPM;

  // "1/2", "1/4", "1/8", "1/16", "1/32", "1/4T", "1/8T"
  // index 1..7

  double multiplier = 1.0;

  switch (syncMode) {
    case 1:
      multiplier = 2.0;
      break;  // 1/2 note = 2 beats
    case 2:
      multiplier = 1.0;
      break;  // 1/4 note = 1 beat
    case 3:
      multiplier = 0.5;
      break;  // 1/8 note
    case 4:
      multiplier = 0.25;
      break;  // 1/16 note
    case 5:
      multiplier = 0.125;
      break;  // 1/32 note
    case 6:
      multiplier = 1.0 * (2.0 / 3.0);
      break;  // 1/4 Triplet? Or 1/4T usually 1 beat triplet?
      // 1/4T usually means 1/4 note triplet -> (1/4) * (2/3) relative to 4/4?
      // Or "Quarter Note Triplet" = 2/3 of a beat (playing 3 in space of 2).
      // Let's assume standard triplet: value * 2/3.
      // 1/4 Note = 1 beat. 1/4T = 0.666 beats.
      multiplier = 2.0 / 3.0;
      break;
    case 7:  // 1/8T
      multiplier = 0.5 * (2.0 / 3.0);
      break;
    default:
      multiplier = 1.0;
      break;
  }

  return msPerBeat * multiplier;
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
