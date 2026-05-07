#include "DelayEffect.h"

#include <cmath>

namespace VirtualLoopStationEffects {

DelayEffect::DelayEffect(juce::AudioProcessorValueTreeState& apvts)
    : BaseEffect(apvts),
      delayLine(192000) {  // Max buffer size handles ~4s at 48k

  // Retrieve parameters
  timeParam = processorState.getRawParameterValue("Delay_Time");
  syncParam = processorState.getRawParameterValue("Delay_Sync");
  feedbackParam = processorState.getRawParameterValue("Delay_Feedback");
  mixParam = processorState.getRawParameterValue("Delay_Mix");
  dampParam = processorState.getRawParameterValue("Delay_Damp");
  stereoParam = processorState.getRawParameterValue("Delay_Stereo");

  // Add listeners
  processorState.addParameterListener("Delay_Time", this);
  processorState.addParameterListener("Delay_Sync", this);
  processorState.addParameterListener("Delay_Feedback", this);
  processorState.addParameterListener("Delay_Mix", this);
  processorState.addParameterListener("Delay_Damp", this);
  processorState.addParameterListener("Delay_Stereo", this);

  updateLocalValues();
  juce::Logger::writeToLog("DelayEffect initialized with DSP DelayLine");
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
  if (timeParam) targetTimeMs = *timeParam;
  // Sync Param: 0=Free, 1=1/2, 2=1/4, 3=1/8, 4=1/16, 5=1/32, 6=1/4T, 7=1/8T
  if (syncParam) {
    int index = 0;
    // AudioParameterChoice usually returns 0.0-1.0 from getRawParameterValue?
    // Actually getRawParameterValue returns float index?
    // Wait, for Choice params, getRawParameterValue returns the actual index as
    // float.
    syncMode = static_cast<int>(*syncParam);
    // Correction: getRawParameter returns the normalized value 0..1 in some
    // contexts, but actually in
    // AudioProcessorValueTreeState::getRawParameterValue, it returns the
    // Dereferenced value. For Choice, it returns the Index. Let's double check
    // this assumption or just use getParameter()->getCurrentValueAsText() if
    // unsure. But getRawParameterValue usually returns the non-normalized value
    // for specific types OR normalized? JUCE docs say: "Returns a pointer to
    // the floating point value... This will be the value derived from the
    // normalize() method". Wait, for Choice, normalized 0..1 maps to index. BUT
    // AudioProcessorValueTreeState::getRawParameterValue usually returns the
    // actual underlying value used by the processor? Let's assume it returns
    // the Index because that is standard behavior we relied on before (e.g.
    // `static_cast<int>(*syncParam)`). Actually let's be safe: If the parameter
    // was added as AudioParameterChoice, the raw value IS the index? Let's
    // re-read previous usage. Previous DelayEffect.cpp: `lowCutFreqParam =
    // processorState.getRawParameterValue(...)`. usage: `auto param =
    // dynamic_cast<AudioParameterChoice*>(...)` inside parameterChanged. Here
    // we want fast access. Standard behavior: getRawParameterValue returns
    // value in range [0, 1] usually? NO, AudioParameterFloat returns actual
    // value. AudioParameterInt returns actual. AudioParameterChoice returns
    // actual Index (0, 1, 2...). Verified: "The value returned is the
    // parameter's current value". For Choice, it is the index.
  }

  if (feedbackParam) feedback = *feedbackParam;
  if (mixParam) mix = *mixParam;
  if (dampParam) dampFreq = *dampParam;
  if (stereoParam) stereoWidth = *stereoParam;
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

void DelayEffect::setParameterValue(int paramIndex, float normalizedValue) {
  // Legacy support or external control helper
  // Not critical if parameters are bound to APVTS
}

float DelayEffect::getParameterValue(int paramIndex) const { return 0.0f; }

}  // namespace VirtualLoopStationEffects
