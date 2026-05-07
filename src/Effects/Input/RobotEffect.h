#pragma once

#include <JuceHeader.h>
#include <atomic>
#include <cmath>
#include <vector>
#include <memory>

#include "../BaseEffect.h"

namespace VirtualLoopStationEffects {

class RobotEffect : public BaseEffect {
 public:
  enum class RobotMode { Vocoder = 0, RingMod = 1, PitchFix = 2 };

  explicit RobotEffect(juce::AudioProcessorValueTreeState& apvts)
      : BaseEffect(apvts),
        noteParam(processorState.getRawParameterValue("RobotNote")),
        formantParam(processorState.getRawParameterValue("RobotFormant")),
        modeParam(processorState.getRawParameterValue("RobotMode")),
        widthParam(processorState.getRawParameterValue("RobotWidth")),
        releaseParam(processorState.getRawParameterValue("RobotRelease")),
        dryWetParam(processorState.getRawParameterValue("RobotDryWet")) {
    
    if (noteParam) processorState.addParameterListener("RobotNote", this);
    if (formantParam) processorState.addParameterListener("RobotFormant", this);
    if (modeParam) processorState.addParameterListener("RobotMode", this);
    if (widthParam) processorState.addParameterListener("RobotWidth", this);
    if (releaseParam) processorState.addParameterListener("RobotRelease", this);
    if (dryWetParam) processorState.addParameterListener("RobotDryWet", this);

    updateLocalValues();
  }

  ~RobotEffect() override {
    if (noteParam) processorState.removeParameterListener("RobotNote", this);
    if (formantParam) processorState.removeParameterListener("RobotFormant", this);
    if (modeParam) processorState.removeParameterListener("RobotMode", this);
    if (widthParam) processorState.removeParameterListener("RobotWidth", this);
    if (releaseParam) processorState.removeParameterListener("RobotRelease", this);
    if (dryWetParam) processorState.removeParameterListener("RobotDryWet", this);
  }

  void prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn) override {
    sampleRate = sampleRateIn;
    numChannels = numChannelsIn;
    
    // Smoothers
    smoothedNote.reset(sampleRate, 0.05); // 50ms
    smoothedWidth.reset(sampleRate, 0.05);
    smoothedMix.reset(sampleRate, 0.02); // 20ms
    
    smoothedNote.setCurrentAndTargetValue(currentNote);
    smoothedWidth.setCurrentAndTargetValue(currentWidth);
    smoothedMix.setCurrentAndTargetValue(currentDryWet);

    // Dry buffer
    dryBuffer.setSize(numChannels, samplesPerBlock);

    // Carriers
    carriers.clear();
    for (int i = 0; i < numChannels; ++i) {
      auto osc = std::make_unique<juce::dsp::Oscillator<float>>([](float x) { return std::sin(x); }, 256);
      juce::dsp::ProcessSpec spec;
      spec.sampleRate = sampleRate;
      spec.maximumBlockSize = static_cast<juce::uint32>(samplesPerBlock);
      spec.numChannels = 1;
      osc->prepare(spec);
      carriers.push_back(std::move(osc));
    }
    
    // Vocoder Setup (16 bands)
    modulatorFilters.clear();
    carrierFilters.clear();
    envelopeFollowers.clear();
    modulatorFilters.resize(static_cast<size_t>(numChannels));
    carrierFilters.resize(static_cast<size_t>(numChannels));
    envelopeFollowers.resize(static_cast<size_t>(numChannels));
    
    const int numBands = 16;
    float minFreq = 80.0f;
    float maxFreq = 8000.0f;
    for (int ch = 0; ch < numChannels; ++ch) {
      for (int i = 0; i < numBands; ++i) {
        float freq = minFreq * std::pow(maxFreq / minFreq, static_cast<float>(i) / static_cast<float>(numBands - 1));
        auto q = 4.0f; // Narrow bands
        
        auto modFilter = std::make_unique<juce::dsp::IIR::Filter<float>>();
        auto carFilter = std::make_unique<juce::dsp::IIR::Filter<float>>();
        
        auto coeffs = juce::dsp::IIR::Coefficients<float>::makeBandPass(sampleRate, freq, q);
        modFilter->coefficients = coeffs;
        carFilter->coefficients = coeffs;
        
        modulatorFilters[static_cast<size_t>(ch)].push_back(std::move(modFilter));
        carrierFilters[static_cast<size_t>(ch)].push_back(std::move(carFilter));
        
        auto env = std::make_unique<juce::dsp::BallisticsFilter<float>>();
        juce::dsp::ProcessSpec envSpec;
        envSpec.sampleRate = sampleRate;
        envSpec.maximumBlockSize = static_cast<juce::uint32>(samplesPerBlock);
        envSpec.numChannels = 1;
        env->prepare(envSpec);
        env->setAttackTime(10.0f);
        env->setReleaseTime(currentReleaseMs);
        envelopeFollowers[static_cast<size_t>(ch)].push_back(std::move(env));
      }
    }

    // FFT Setup for PitchFix
    fft = std::make_unique<juce::dsp::FFT>(fftOrder);
    
    windowFunction.resize(static_cast<size_t>(fftSize));
    for (int i = 0; i < fftSize; ++i) {
      windowFunction[static_cast<size_t>(i)] =
          0.5f * (1.0f - std::cos(juce::MathConstants<float>::twoPi *
                                  static_cast<float>(i) /
                                  static_cast<float>(fftSize)));
    }
        
    inputFifo.resize(static_cast<size_t>(numChannels));
    outputFifo.resize(static_cast<size_t>(numChannels));
    fifoIndex.resize(static_cast<size_t>(numChannels), 0);
    fftWorkspace.resize(static_cast<size_t>(fftSize * 2), 0.0f);
    
    for (int ch = 0; ch < numChannels; ++ch) {
      inputFifo[static_cast<size_t>(ch)].resize(static_cast<size_t>(fftSize), 0.0f);
      outputFifo[static_cast<size_t>(ch)].resize(static_cast<size_t>(fftSize), 0.0f);
    }
    
    lastMode = currentMode;
    initializeOscillators(currentMode);

    reset();
  }

  void processBlock(juce::AudioBuffer<float>& buffer) override {
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();

    if (numSamples == 0 || numCh == 0) return;

    // Check if mode changed to re-init oscillators safely
    if (lastMode != currentMode) {
      initializeOscillators(currentMode);
      lastMode = currentMode;
    }

    // Ensure dry buffer size
    if (dryBuffer.getNumSamples() < numSamples || dryBuffer.getNumChannels() < numCh) {
      dryBuffer.setSize(numCh, numSamples, false, false, true);
    }

    // Copy dry signal
    for (int ch = 0; ch < numCh; ++ch) {
      dryBuffer.copyFrom(ch, 0, buffer, ch, 0, numSamples);
    }

    // Smooth parameters
    smoothedNote.setTargetValue(currentNote);
    smoothedWidth.setTargetValue(currentWidth);
    smoothedMix.setTargetValue(currentDryWet);
    
    if (currentMode == RobotMode::PitchFix) {
      processPitchFix(buffer);
    } else if (currentMode == RobotMode::RingMod) {
      processRingMod(buffer);
    } else {
      processVocoder(buffer);
    }
    
    // Soft Limiter and Mix
    for (int i = 0; i < numSamples; ++i) {
      float mix = smoothedMix.getNextValue();
      for (int ch = 0; ch < numCh; ++ch) {
        float processed = softLimit(buffer.getSample(ch, i));
        float dry = dryBuffer.getSample(ch, i);
        buffer.setSample(ch, i, dry + (processed - dry) * mix);
      }
    }
  }

  void reset() override {
    for (auto& osc : carriers) {
      if (osc) osc->reset();
    }
    
    for (size_t ch = 0; ch < modulatorFilters.size(); ++ch) {
      for (auto& filter : modulatorFilters[ch]) if (filter) filter->reset();
    }
    for (size_t ch = 0; ch < carrierFilters.size(); ++ch) {
      for (auto& filter : carrierFilters[ch]) if (filter) filter->reset();
    }
    for (size_t ch = 0; ch < envelopeFollowers.size(); ++ch) {
      for (auto& env : envelopeFollowers[ch]) if (env) env->reset();
    }
    
    for (size_t ch = 0; ch < inputFifo.size(); ++ch) {
      std::fill(inputFifo[ch].begin(), inputFifo[ch].end(), 0.0f);
    }
    for (size_t ch = 0; ch < outputFifo.size(); ++ch) {
      std::fill(outputFifo[ch].begin(), outputFifo[ch].end(), 0.0f);
    }
    for (size_t ch = 0; ch < fifoIndex.size(); ++ch) {
      fifoIndex[ch] = 0;
    }
    
    smoothedNote.setCurrentAndTargetValue(currentNote);
    smoothedWidth.setCurrentAndTargetValue(currentWidth);
    smoothedMix.setCurrentAndTargetValue(currentDryWet);
  }

  void setParameterValue(int paramIndex, float normalizedValue) override {
    switch (paramIndex) {
      case 0:
        currentMode = static_cast<RobotMode>(static_cast<int>(std::round(normalizedValue * 2.0f)));
        break;
      case 1:
        currentNote = juce::jmap(normalizedValue, 36.0f, 84.0f);
        smoothedNote.setTargetValue(currentNote);
        break;
      case 2:
        currentDryWet = normalizedValue;
        smoothedMix.setTargetValue(currentDryWet);
        break;
    }
  }

  float getParameterValue(int paramIndex) const override {
    switch (paramIndex) {
      case 0: return static_cast<float>(currentMode) / 2.0f;
      case 1: return juce::jmap(currentNote, 36.0f, 84.0f, 0.0f, 1.0f);
      case 2: return currentDryWet;
      default: return 0.0f;
    }
  }

  void processTrackBlock(const juce::AudioBuffer<float>&, juce::AudioBuffer<float>&, int, int, int, double, const juce::AudioPlayHead::CurrentPositionInfo&) override {}
  void updateTempo(double, double, int) override {}

  void updateLocalValues() {
    if (noteParam) currentNote = *noteParam;
    if (formantParam) currentFormant = *formantParam;
    if (modeParam) currentMode = static_cast<RobotMode>(static_cast<int>(*modeParam));
    if (widthParam) currentWidth = *widthParam;
    if (releaseParam) currentReleaseMs = *releaseParam;
    if (dryWetParam) currentDryWet = *dryWetParam;

    smoothedNote.setTargetValue(currentNote);
    smoothedWidth.setTargetValue(currentWidth);
    smoothedMix.setTargetValue(currentDryWet);
    updateEnvelopeRelease();
  }

  void parameterChanged(const juce::String& parameterID, float newValue) override {
    if (parameterID == "RobotNote") {
      currentNote = newValue;
      smoothedNote.setTargetValue(currentNote);
    } else if (parameterID == "RobotFormant") {
      currentFormant = newValue;
    } else if (parameterID == "RobotMode") {
      currentMode = static_cast<RobotMode>(static_cast<int>(newValue));
    } else if (parameterID == "RobotWidth") {
      currentWidth = newValue;
      smoothedWidth.setTargetValue(currentWidth);
    } else if (parameterID == "RobotRelease") {
      currentReleaseMs = newValue;
      updateEnvelopeRelease();
    } else if (parameterID == "RobotDryWet") {
      currentDryWet = newValue;
      smoothedMix.setTargetValue(currentDryWet);
    }
  }

 private:

  void updateEnvelopeRelease() {
    for (int ch = 0; ch < numChannels; ++ch) {
      if (static_cast<size_t>(ch) < envelopeFollowers.size()) {
        for (auto& env : envelopeFollowers[static_cast<size_t>(ch)]) {
          if (env) env->setReleaseTime(currentReleaseMs);
        }
      }
    }
  }

  void initializeOscillators(RobotMode mode) {
    for (auto& osc : carriers) {
      if (!osc) continue;
      if (mode == RobotMode::Vocoder) {
        osc->initialise([](float x) { return x / juce::MathConstants<float>::pi - 1.0f; }); // Sawtooth
      } else {
        osc->initialise([](float x) { return std::sin(x); }); // Sine
      }
    }
  }

  float getFrequencyForNote(float noteNumber) const {
    return 440.0f * std::pow(2.0f, (noteNumber - 69.0f) / 12.0f);
  }

  float softLimit(float sample) const {
    const float threshold = 0.95f;
    if (std::abs(sample) > threshold) {
      float sign = (sample > 0.0f) ? 1.0f : -1.0f;
      float excess = std::abs(sample) - threshold;
      return sign * (threshold + std::tanh(excess * 5.0f) * (1.0f - threshold));
    }
    return sample;
  }

  // === Processing Methods ===

  void processRingMod(juce::AudioBuffer<float>& buffer) {
    const int numSamples = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();

    for (int i = 0; i < numSamples; ++i) {
      float note = smoothedNote.getNextValue();
      float width = smoothedWidth.getNextValue();
      
      float baseFreq = getFrequencyForNote(note);

      for (int ch = 0; ch < numCh; ++ch) {
        if (static_cast<size_t>(ch) >= carriers.size() || !carriers[static_cast<size_t>(ch)]) continue;

        float detune = (ch == 0) ? -width : width;
        float freqMult = std::pow(2.0f, (detune * 0.2f) / 12.0f);
        carriers[static_cast<size_t>(ch)]->setFrequency(baseFreq * freqMult);

        float carrierSample = carriers[static_cast<size_t>(ch)]->processSample(0.0f);
        float inputSample = buffer.getSample(ch, i);
        buffer.setSample(ch, i, inputSample * carrierSample);
      }
    }
  }

  void processVocoder(juce::AudioBuffer<float>& buffer) {
    const int numSamples = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();

    for (int i = 0; i < numSamples; ++i) {
      float note = smoothedNote.getNextValue();
      float width = smoothedWidth.getNextValue();
      float baseFreq = getFrequencyForNote(note);

      for (int ch = 0; ch < numCh; ++ch) {
        if (static_cast<size_t>(ch) >= carriers.size() || !carriers[static_cast<size_t>(ch)]) continue;
        if (static_cast<size_t>(ch) >= modulatorFilters.size()) continue;

        float detune = (ch == 0) ? -width : width;
        float freqMult = std::pow(2.0f, (detune * 0.2f) / 12.0f);
        carriers[static_cast<size_t>(ch)]->setFrequency(baseFreq * freqMult);

        float carrierSample = carriers[static_cast<size_t>(ch)]->processSample(0.0f);
        float inputSample = buffer.getSample(ch, i);
        float outputSample = 0.0f;

        const size_t numBands = modulatorFilters[static_cast<size_t>(ch)].size();
        for (size_t b = 0; b < numBands; ++b) {
          float modBand = modulatorFilters[static_cast<size_t>(ch)][b]->processSample(inputSample);
          float envVal = envelopeFollowers[static_cast<size_t>(ch)][b]->processSample(0, std::abs(modBand));
          float carBand = carrierFilters[static_cast<size_t>(ch)][b]->processSample(carrierSample);
          
          outputSample += carBand * envVal;
        }

        // Output normalization for 16 bands
        // Applying 10x makeup gain because narrow bands + sawtooth carrier result in low energy
        buffer.setSample(ch, i, outputSample * 10.0f);
      }
    }
  }

  void processPitchFix(juce::AudioBuffer<float>& buffer) {
    const int numSamples = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();

    for (int ch = 0; ch < numCh; ++ch) {
      if (static_cast<size_t>(ch) >= inputFifo.size()) continue;
      
      float* channelData = buffer.getWritePointer(ch);
      
      for (int i = 0; i < numSamples; ++i) {
        int idx = fifoIndex[static_cast<size_t>(ch)];
        inputFifo[static_cast<size_t>(ch)][fftSize - hopSize + idx] = channelData[i];
        
        // Output from OLA buffer
        channelData[i] = outputFifo[static_cast<size_t>(ch)][static_cast<size_t>(idx)];
        
        fifoIndex[static_cast<size_t>(ch)]++;
        
        if (fifoIndex[static_cast<size_t>(ch)] >= hopSize) {
          // Process FFT Frame
          processFFTFrame(ch);
          
          // Shift FIFO
          std::copy(inputFifo[static_cast<size_t>(ch)].begin() + hopSize, inputFifo[static_cast<size_t>(ch)].end(), inputFifo[static_cast<size_t>(ch)].begin());
          std::fill(inputFifo[static_cast<size_t>(ch)].end() - hopSize, inputFifo[static_cast<size_t>(ch)].end(), 0.0f);
          
          std::copy(outputFifo[static_cast<size_t>(ch)].begin() + hopSize, outputFifo[static_cast<size_t>(ch)].end(), outputFifo[static_cast<size_t>(ch)].begin());
          std::fill(outputFifo[static_cast<size_t>(ch)].end() - hopSize, outputFifo[static_cast<size_t>(ch)].end(), 0.0f);
          
          fifoIndex[static_cast<size_t>(ch)] = 0;
        }
      }
    }
    
    // Advance smoothers for PitchFix since we didn't call getNextValue per sample
    smoothedNote.skip(numSamples);
    smoothedWidth.skip(numSamples);
  }

  void processFFTFrame(int ch) {
    std::fill(fftWorkspace.begin(), fftWorkspace.end(), 0.0f);
    
    // Window input
    for (int i = 0; i < fftSize; ++i) {
      fftWorkspace[static_cast<size_t>(i)] = inputFifo[static_cast<size_t>(ch)][static_cast<size_t>(i)] * windowFunction[static_cast<size_t>(i)];
    }
    
    // Forward FFT
    fft->performRealOnlyForwardTransform(fftWorkspace.data());
    
    // Zero phase for Robot effect (Monotone buzz)
    const int numBins = fftSize / 2 + 1;
    for (int i = 0; i < numBins; ++i) {
      float re = fftWorkspace[static_cast<size_t>(2 * i)];
      float im = fftWorkspace[static_cast<size_t>(2 * i + 1)];
      float mag = std::sqrt(re * re + im * im);
      
      // PitchFix magic: set phase to 0
      fftWorkspace[static_cast<size_t>(2 * i)] = mag;
      fftWorkspace[static_cast<size_t>(2 * i + 1)] = 0.0f;
    }
    
    // Inverse FFT
    fft->performRealOnlyInverseTransform(fftWorkspace.data());
    
    // OLA with window scaling
    const float overlapScale = 2.0f / 3.0f; // For Hanning 75% overlap
    for (int i = 0; i < fftSize; ++i) {
      outputFifo[static_cast<size_t>(ch)][static_cast<size_t>(i)] += fftWorkspace[static_cast<size_t>(i)] * windowFunction[static_cast<size_t>(i)] * overlapScale;
    }
  }

  // Parameters
  std::atomic<float>* noteParam = nullptr;
  std::atomic<float>* formantParam = nullptr;
  std::atomic<float>* modeParam = nullptr;
  std::atomic<float>* widthParam = nullptr;
  std::atomic<float>* releaseParam = nullptr;
  std::atomic<float>* dryWetParam = nullptr;

  float currentNote = 60.0f;
  float currentFormant = 0.0f;
  RobotMode currentMode = RobotMode::Vocoder;
  RobotMode lastMode = RobotMode::Vocoder;
  float currentWidth = 0.0f;
  float currentReleaseMs = 50.0f;
  float currentDryWet = 1.0f;

  juce::LinearSmoothedValue<float> smoothedNote;
  juce::LinearSmoothedValue<float> smoothedWidth;
  juce::LinearSmoothedValue<float> smoothedMix;

  // DSP
  double sampleRate = 44100.0;
  int numChannels = 2;
  
  std::vector<std::unique_ptr<juce::dsp::Oscillator<float>>> carriers;
  
  // Vocoder State
  std::vector<std::vector<std::unique_ptr<juce::dsp::IIR::Filter<float>>>> modulatorFilters;
  std::vector<std::vector<std::unique_ptr<juce::dsp::IIR::Filter<float>>>> carrierFilters;
  std::vector<std::vector<std::unique_ptr<juce::dsp::BallisticsFilter<float>>>> envelopeFollowers;
  
  // FFT PitchFix State
  static constexpr int fftOrder = 10;
  static constexpr int fftSize = 1 << fftOrder;
  static constexpr int hopSize = fftSize / 4;
  std::unique_ptr<juce::dsp::FFT> fft;
  std::vector<float> windowFunction;
  std::vector<std::vector<float>> inputFifo;
  std::vector<std::vector<float>> outputFifo;
  std::vector<float> fftWorkspace;
  std::vector<int> fifoIndex;

  juce::AudioBuffer<float> dryBuffer;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RobotEffect)
};

}  // namespace VirtualLoopStationEffects
