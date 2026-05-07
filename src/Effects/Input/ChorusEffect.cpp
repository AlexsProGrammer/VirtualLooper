#include "ChorusEffect.h"

#include <cmath>

namespace VirtualLoopStationEffects {

ChorusEffect::ChorusEffect(juce::AudioProcessorValueTreeState& apvts)
    : BaseEffect(apvts) {
  // Store parameter pointers
  rateParam = processorState.getRawParameterValue("ChorusRate");
  depthParam = processorState.getRawParameterValue("ChorusDepth");
  centreParam = processorState.getRawParameterValue("ChorusCentre");
  mixParam = processorState.getRawParameterValue("ChorusMix");
  widthParam = processorState.getRawParameterValue("ChorusWidth");
  feedbackParam = processorState.getRawParameterValue("ChorusFeedback");

  // Initialize values
  updateLocalValues();

  // Register parameter listeners
  processorState.addParameterListener("ChorusRate", this);
  processorState.addParameterListener("ChorusDepth", this);
  processorState.addParameterListener("ChorusCentre", this);
  processorState.addParameterListener("ChorusMix", this);
  processorState.addParameterListener("ChorusWidth", this);
  processorState.addParameterListener("ChorusFeedback", this);

  juce::Logger::writeToLog("ChorusEffect initialized (Refactored)");
}

void ChorusEffect::prepareToPlay(double sampleRateIn, int samplesPerBlock,
                                 int numChannelsIn) {
  currentSampleRate = sampleRateIn;
  numChannels = numChannelsIn;
  isPrepared = false;

  juce::Logger::writeToLog("ChorusEffect::prepareToPlay - sampleRate: " +
                           juce::String(currentSampleRate) +
                           ", channels: " + juce::String(numChannels));

  // Setup process spec
  processSpec.sampleRate = currentSampleRate;
  processSpec.maximumBlockSize = samplesPerBlock;
  processSpec.numChannels = numChannels;

  // Initialize Delay Lines
  // Allocate enough for max centre (30ms) + max depth swing (5ms) + safety.
  // 100ms is plenty ~ 0.1s
  delayLines.clear();
  delayLines.resize(numChannels);

  // Resize feedback store
  feedbackStore.resize(numChannels, 0.0f);

  for (int channel = 0; channel < numChannels; ++channel) {
    if (auto* dl =
            new DelayLineType(currentSampleRate * 0.5)) {  // 500ms buffer
      delayLines[channel].reset(dl);
      delayLines[channel]->prepare(processSpec);
    }
  }

  // Setup smoothing (e.g. 20ms smoothing time)
  smoothedCentre.reset(currentSampleRate, 0.02);
  smoothedDepth.reset(currentSampleRate, 0.02);
  smoothedMix.reset(currentSampleRate, 0.02);
  smoothedFeedback.reset(currentSampleRate, 0.02);

  // Initialize smoothed values
  smoothedCentre.setCurrentAndTargetValue(centreValue);
  smoothedDepth.setCurrentAndTargetValue(depthValue);
  smoothedMix.setCurrentAndTargetValue(mixValue);
  smoothedFeedback.setCurrentAndTargetValue(feedbackValue);

  lfoPhase = 0.0f;
  isPrepared = true;

  reset();
}

void ChorusEffect::processBlock(juce::AudioBuffer<float>& buffer) {
  juce::ScopedNoDenormals noDenormals;

  if (!isPrepared || buffer.getNumChannels() == 0) return;

  const int numSamples = buffer.getNumSamples();
  const int totalNumChannels =
      buffer
          .getNumChannels();  // might differ from numChannels if logic changes

  // Update targets for smoothed values
  smoothedCentre.setTargetValue(centreValue);
  smoothedDepth.setTargetValue(depthValue);
  smoothedMix.setTargetValue(mixValue);
  smoothedFeedback.setTargetValue(feedbackValue);

  // LFO Phase Increment
  // We use the rate directly here. Only Rate is not smoothed per sample (could
  // be, but usually fine)
  float rate = rateValue;
  float phaseInc =
      (juce::MathConstants<float>::twoPi * rate) / currentSampleRate;

  // Stereo Width Logic: Phase difference between Left and Right
  // If mono, width doesn't matter much. If stereo, apply offset.
  // We assume ch 0 is L, ch 1 is R. If more channels, valid logic might vary.

  // Prepare buffers
  // Note: We need to write to DelayLine (dry + feedback) and read (wet).
  // Then mix wet and dry into output.

  // To avoid modifying `buffer` in place before reading dry, we can work sample
  // by sample or use a temp buffer. Sample by sample is efficient and fine for
  // this.

  auto* leftData = buffer.getWritePointer(0);
  auto* rightData =
      (totalNumChannels > 1) ? buffer.getWritePointer(1) : nullptr;

  for (int i = 0; i < numSamples; ++i) {
    // Advance smoothed parameters
    float currentCentreMs = smoothedCentre.getNextValue();
    float currentDepth = smoothedDepth.getNextValue();
    float currentMix = smoothedMix.getNextValue();
    float currentFbk = smoothedFeedback.getNextValue();

    // Modulation Swing in ms. Snippet said "5ms * depth".
    float modDepthMs = 5.0f * currentDepth;

    // Update Phase
    lfoPhase += phaseInc;
    if (lfoPhase >= juce::MathConstants<float>::twoPi)
      lfoPhase -= juce::MathConstants<float>::twoPi;

    // Process each channel
    for (int ch = 0; ch < totalNumChannels && ch < numChannels; ++ch) {
      if (!delayLines[ch]) continue;

      // Calculate LFO value
      // Phase offset: Ch 0 = 0, Ch 1 = width * PI
      float phaseOffset =
          (ch == 0) ? 0.0f : (widthValue * juce::MathConstants<float>::pi);
      float lfoVal = std::sin(lfoPhase + phaseOffset);

      // Current Delay Time in MS
      float delayTimeMs = currentCentreMs + (lfoVal * modDepthMs);

      // Limit delay time to prevent negative or too large
      // Minimal delay 0.1ms to avoid risks
      if (delayTimeMs < 0.1f) delayTimeMs = 0.1f;
      // Max is bounded by buffer size, but let's trust it fits (500ms buffer vs
      // 30+5ms)

      // Convert to samples
      float delayInSamples = delayTimeMs * (float(currentSampleRate) / 1000.0f);

      // Sample Data
      float* channelData = (ch == 0) ? leftData : rightData;
      if (!channelData) continue;  // Safety

      float drySample = channelData[i];

      // With feedback: Input to delay = Dry + (LastWet * Feedback)
      // Note: "LastWet" is what we popped in the previous step? Or just
      // feedback buffer? Standard: Push (Dry - Feedback * Output). A positive
      // feedback usually subtracts? User snippet had `Feedback` parameter
      // 0-0.9. Let's implement standard positive feedback: Input + Fbk *
      // LastOutput

      float inputToDelay = drySample + (feedbackStore[ch] * currentFbk);

      // Soft clip or Limit feedback to prevent explosion?
      // Simple hard clip if it gets extreme, but usually 0.9 is safe-ish.
      if (inputToDelay > 2.0f) inputToDelay = 2.0f;
      if (inputToDelay < -2.0f) inputToDelay = -2.0f;

      // Push to delay line
      delayLines[ch]->pushSample(
          0, inputToDelay);  // ch is handled by the vector index, so inside
                             // DelayLine it's ch 0

      // Update delay time
      delayLines[ch]->setDelay(delayInSamples);

      // Pop wet sample
      float wetSample = delayLines[ch]->popSample(0);

      // Store for feedback
      feedbackStore[ch] = wetSample;

      // Mix: (Dry * (1-mix)) + (Wet * mix)
      // Note: Chorus often adds gain. User snippet: "Lautstärkeanstieg ...
      // Compensated Mix". Snippet suggested: `leftOut[i] = inL * (1.0f - mix) +
      // wetL * mix;` which is Equal Power compliant-ish. Let's stick to simple
      // linear morph for now as per snippet logic.

      channelData[i] =
          (drySample * (1.0f - currentMix)) + (wetSample * currentMix);
    }
  }
}

void ChorusEffect::reset() {
  for (auto& dl : delayLines) {
    if (dl) dl->reset();
  }
  std::fill(feedbackStore.begin(), feedbackStore.end(), 0.0f);
  lfoPhase = 0.0f;
}

void ChorusEffect::parameterChanged(const juce::String& parameterID,
                                    float newValue) {
  if (parameterID == "ChorusRate") {
    rateValue = newValue;
  } else if (parameterID == "ChorusDepth") {
    depthValue = newValue;
  } else if (parameterID == "ChorusCentre") {
    centreValue = newValue;
  } else if (parameterID == "ChorusMix") {
    mixValue = newValue;
  } else if (parameterID == "ChorusWidth") {
    widthValue = newValue;
  } else if (parameterID == "ChorusFeedback") {
    feedbackValue = newValue;
  }
}

void ChorusEffect::updateLocalValues() {
  if (rateParam) rateValue = *rateParam;
  if (depthParam) depthValue = *depthParam;
  if (centreParam) centreValue = *centreParam;
  if (mixParam) mixValue = *mixParam;
  if (widthParam) widthValue = *widthParam;
  if (feedbackParam) feedbackValue = *feedbackParam;
}

void ChorusEffect::setParameterValue(int paramIndex, float normalizedValue) {
  // Mapping logic if needed, but usually redundant if parameters are atomic
  // float pointers. This method is for external control (e.g. MIDI mapping) to
  // set internal values, but we rely on AudioProcessorValueTreeState mainly. We
  // can implement mapping reverse logic if needed, but the BaseEffect usually
  // expects normalized 0-1 inputs if this is used by the UI directly without
  // APVTS? Actually, BaseEffect implementation wraps APVTS. This function might
  // be legacy or specific helper.

  // Implementation for "set from normalized"
  switch (paramIndex) {
    case 0:  // Rate: 0.1 to 10.0
      rateValue = 0.1f + normalizedValue * 9.9f;
      break;
    case 1:  // Depth
      depthValue = normalizedValue;
      break;
    case 2:  // Centre: 5.0 to 30.0
      centreValue = 5.0f + normalizedValue * 25.0f;
      break;
    case 3:  // Mix
      mixValue = normalizedValue;
      break;
    case 4:  // Width
      widthValue = normalizedValue;
      break;
    case 5:  // Feedback: 0.0 to 0.9
      feedbackValue = normalizedValue * 0.9f;
      break;
  }
}

float ChorusEffect::getParameterValue(int paramIndex) const {
  switch (paramIndex) {
    case 0:
      return (rateValue - 0.1f) / 9.9f;
    case 1:
      return depthValue;
    case 2:
      return (centreValue - 5.0f) / 25.0f;
    case 3:
      return mixValue;
    case 4:
      return widthValue;
    case 5:
      return feedbackValue / 0.9f;
    default:
      return 0.0f;
  }
}

}  // namespace VirtualLoopStationEffects