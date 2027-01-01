/*
  ==============================================================================

    RadioEffect.cpp
    Refactored: 29 Jan 2026
    Author:  VirtualLooper Agent

  ==============================================================================
*/

#include "RadioEffect.h"

namespace VirtualLoopStationEffects {

RadioEffect::RadioEffect(juce::AudioProcessorValueTreeState& apvts)
    : BaseEffect(apvts) {}

void RadioEffect::prepareToPlay(double sampleRate, int samplesPerBlock,
                                int numChannels) {
  currentSampleRate = sampleRate;

  juce::dsp::ProcessSpec spec;
  spec.sampleRate = sampleRate;
  spec.maximumBlockSize = static_cast<juce::uint32>(samplesPerBlock);
  spec.numChannels = static_cast<juce::uint32>(numChannels);

  // Prepare components
  highPassFilter.prepare(spec);
  lowPassFilter.prepare(spec);
  compressor.prepare(spec);

  // Initialize smoothers
  smoothMix.reset(sampleRate, 0.05);  // 50ms smoothing
  smoothNoiseLevel.reset(sampleRate, 0.05);

  // Initial parameter update
  updateParameters();

  smoothMix.setCurrentAndTargetValue(mixValue);
  smoothNoiseLevel.setCurrentAndTargetValue(noiseValue);
}

void RadioEffect::processBlock(juce::AudioBuffer<float>& buffer) {
  juce::ScopedNoDenormals noDenormals;

  // Per-block parameter updates from isolated ParameterBank (H9/C9)
  updateParameters();
  smoothMix.setTargetValue(mixValue);
  smoothNoiseLevel.setTargetValue(noiseValue);

  // Prepare Dry Buffer
  juce::AudioBuffer<float> dryBuffer;
  dryBuffer.makeCopyOf(buffer);

  juce::dsp::AudioBlock<float> block(buffer);
  juce::dsp::ProcessContextReplacing<float> context(block);

  // 1. Noise Generator
  int numSamples = buffer.getNumSamples();
  int numChannels = buffer.getNumChannels();

  for (int i = 0; i < numSamples; ++i) {
    float noiseGain = smoothNoiseLevel.getNextValue();
    if (noiseGain > 0.001f) {
      for (int ch = 0; ch < numChannels; ++ch) {
        float noise =
            (randomGenerator.nextFloat() * 2.0f - 1.0f) * noiseGain * 0.2f;
        if (ch % 2 != 0) noise = -noise;  // Stereo widener
        buffer.addSample(ch, i, noise);
      }
    }
  }

  // 2. High Pass Filter
  highPassFilter.process(context);

  // 3. Distortion (Waveshaper)
  float driveDb = distortionValue;
  float drive = juce::Decibels::decibelsToGain(driveDb);

  if (driveDb > 0.0f) {
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch) {
      auto* data = buffer.getWritePointer(ch);
      for (int i = 0; i < buffer.getNumSamples(); ++i) {
        // Soft clipping: tanh(input * drive)
        // We might want to compensate gain slightly if drive is huge,
        // but for radio effect, getting loud is okay (compressor follows).
        data[i] = std::tanh(data[i] * drive);
      }
    }
  }

  // 4. Low Pass Filter
  lowPassFilter.process(context);

  // 5. Compressor
  compressor.process(context);

  // 6. Mix Dry/Wet
  for (int i = 0; i < numSamples; ++i) {
    float mix = smoothMix.getNextValue();
    float dryGain = 1.0f - mix;
    float wetGain = mix;

    for (int ch = 0; ch < numChannels; ++ch) {
      float dry = dryBuffer.getSample(ch, i);
      float wet = buffer.getSample(ch, i);
      buffer.setSample(ch, i, (dry * dryGain) + (wet * wetGain));
    }
  }
}

void RadioEffect::reset() {
  highPassFilter.reset();
  lowPassFilter.reset();
  compressor.reset();
  smoothMix.reset(currentSampleRate, 0.05);
  smoothNoiseLevel.reset(currentSampleRate, 0.05);
}

void RadioEffect::updateParameters() {
  if (parameterBank != nullptr) {
    // effects.json order: 0=FreqLow, 1=FreqHigh, 2=Distortion, 3=Noise, 4=Compress, 5=Mix
    freqLowValue = getBankParam(0);
    freqHighValue = getBankParam(1);
    distortionValue = getBankParam(2);
    noiseValue = getBankParam(3);
    compressValue = getBankParam(4);
    mixValue = getBankParam(5);
  }

  if (currentSampleRate <= 0.0) return;

  // 1. High Pass
  {
    const float fc = juce::jlimit(20.0f, static_cast<float>(currentSampleRate * 0.45), freqLowValue);
    auto newCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(
        currentSampleRate, fc, 1.5f);
    if (highPassFilter.state) {
      *highPassFilter.state = *newCoeffs;
    } else {
      highPassFilter.state = newCoeffs;
    }
  }

  // 2. Low Pass
  {
    const float fc = juce::jlimit(20.0f, static_cast<float>(currentSampleRate * 0.45), freqHighValue);
    auto newCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(
        currentSampleRate, fc, 1.5f);
    if (lowPassFilter.state) {
      *lowPassFilter.state = *newCoeffs;
    } else {
      lowPassFilter.state = newCoeffs;
    }
  }

  // 3. Compressor
  {
    float squash = compressValue;
    if (squash > 0.0f) {
      compressor.setRatio(2.0f + (squash * 0.1f));
      compressor.setThreshold(-5.0f - (squash * 0.3f));
      compressor.setAttack(5.0f);
      compressor.setRelease(100.0f);
    } else {
      // Bypass-ish
      compressor.setRatio(1.0f);
    }
  }
}

void RadioEffect::parameterChanged(const juce::String& /*parameterID*/,
                                   float /*newValue*/) {
  // Handled via ParameterBank in processBlock
}

void RadioEffect::setParameterValue(int paramIndex, float value) {
  if (parameterBank != nullptr)
    parameterBank->set(boundEffectId, static_cast<size_t>(paramIndex), value);

  switch (paramIndex) {
    case 0: freqLowValue = value; break;
    case 1: freqHighValue = value; break;
    case 2: distortionValue = value; break;
    case 3: noiseValue = value; break;
    case 4: compressValue = value; break;
    case 5: mixValue = value; break;
    default: break;
  }
}

float RadioEffect::getParameterValue(int paramIndex) const {
  if (parameterBank != nullptr)
    return parameterBank->get(boundEffectId, static_cast<size_t>(paramIndex));

  switch (paramIndex) {
    case 0: return freqLowValue;
    case 1: return freqHighValue;
    case 2: return distortionValue;
    case 3: return noiseValue;
    case 4: return compressValue;
    case 5: return mixValue;
    default: return 0.0f;
  }
}

}  // namespace VirtualLoopStationEffects
