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
    : BaseEffect(apvts) {
  // Retrieve parameter pointers
  freqLowParam = processorState.getRawParameterValue("RadioFreqLow");
  freqHighParam = processorState.getRawParameterValue("RadioFreqHigh");
  distortionParam = processorState.getRawParameterValue("RadioDistortion");
  noiseParam = processorState.getRawParameterValue("RadioNoise");
  compressParam = processorState.getRawParameterValue("RadioCompress");
  mixParam = processorState.getRawParameterValue("RadioMix");

  // Register listeners
  processorState.addParameterListener("RadioFreqLow", this);
  processorState.addParameterListener("RadioFreqHigh", this);
  processorState.addParameterListener("RadioDistortion", this);
  processorState.addParameterListener("RadioNoise", this);
  processorState.addParameterListener("RadioCompress", this);
  processorState.addParameterListener("RadioMix", this);

  juce::Logger::writeToLog(
      "RadioEffect initialized with granular DSP components");
}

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

  if (mixParam) smoothMix.setCurrentAndTargetValue(*mixParam);
  if (noiseParam) smoothNoiseLevel.setCurrentAndTargetValue(*noiseParam);
}

void RadioEffect::processBlock(juce::AudioBuffer<float>& buffer) {
  juce::ScopedNoDenormals noDenormals;

  // Update smoothers targets
  if (mixParam) smoothMix.setTargetValue(*mixParam);
  if (noiseParam) smoothNoiseLevel.setTargetValue(*noiseParam);

  // Per-block parameter updates
  updateParameters();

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
  // Applied manually to buffer
  float driveDb = distortionParam ? distortionParam->load() : 0.0f;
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
  if (currentSampleRate <= 0.0) return;

  // 1. High Pass
  if (freqLowParam) {
    auto newCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(
        currentSampleRate, freqLowParam->load(), 1.5f);
    if (highPassFilter.state) {
      *highPassFilter.state = *newCoeffs;
    } else {
      highPassFilter.state = newCoeffs;
    }
  }

  // 2. Low Pass
  if (freqHighParam) {
    auto newCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(
        currentSampleRate, freqHighParam->load(), 1.5f);
    if (lowPassFilter.state) {
      *lowPassFilter.state = *newCoeffs;
    } else {
      lowPassFilter.state = newCoeffs;
    }
  }

  // 3. Compressor
  if (compressParam) {
    float squash = *compressParam;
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

void RadioEffect::parameterChanged(const juce::String& parameterID,
                                   float newValue) {
  // Handled in processBlock
}

void RadioEffect::setParameterValue(int paramIndex, float normalizedValue) {
  juce::String paramID;
  switch (paramIndex) {
    case 0:
      paramID = "RadioFreqLow";
      break;
    case 1:
      paramID = "RadioFreqHigh";
      break;
    case 2:
      paramID = "RadioDistortion";
      break;
    case 3:
      paramID = "RadioNoise";
      break;
    case 4:
      paramID = "RadioCompress";
      break;
    case 5:
      paramID = "RadioMix";
      break;
    default:
      return;
  }

  if (auto* param = processorState.getParameter(paramID)) {
    param->setValueNotifyingHost(normalizedValue);
  }
}

float RadioEffect::getParameterValue(int paramIndex) const {
  juce::String paramID;
  switch (paramIndex) {
    case 0:
      paramID = "RadioFreqLow";
      break;
    case 1:
      paramID = "RadioFreqHigh";
      break;
    case 2:
      paramID = "RadioDistortion";
      break;
    case 3:
      paramID = "RadioNoise";
      break;
    case 4:
      paramID = "RadioCompress";
      break;
    case 5:
      paramID = "RadioMix";
      break;
    default:
      return 0.0f;
  }

  if (auto* param = processorState.getParameter(paramID)) {
    return param->getValue();
  }
  return 0.0f;
}

}  // namespace VirtualLoopStationEffects
