#pragma once

#include <JuceHeader.h>

#include <cmath>

#include "../BaseEffect.h"

namespace VirtualLoopStationEffects {

/**
 * @brief Wrapper for multi-channel IIR filters to ensure independent state
 */
struct StereoIIRWrapper {
  void prepare(const juce::dsp::ProcessSpec& spec) {
    filters.resize(spec.numChannels);
    for (auto& f : filters) {
      f = std::make_unique<juce::dsp::IIR::Filter<float>>();
      f->prepare(spec);
    }
  }

  void reset() {
    for (auto& f : filters) {
      if (f) f->reset();
    }
  }

  template <typename ProcessContext>
  void process(const ProcessContext& context) {
    const auto& inputBlock = context.getInputBlock();
    auto& outputBlock = context.getOutputBlock();
    const int numCh = static_cast<int>(outputBlock.getNumChannels());
    const int numSamples = static_cast<int>(outputBlock.getNumSamples());

    // Ensure we have enough filters (dynamic channel count handling)
    if (filters.size() < static_cast<size_t>(numCh)) {
      // Should ideally be handled in prepare, but for safety:
      return;
    }

    for (int ch = 0; ch < numCh; ++ch) {
      auto* src = inputBlock.getChannelPointer(ch);
      auto* dst = outputBlock.getChannelPointer(ch);

      // If replacing, src and dst are same
      if (filters[ch]) {
        for (int i = 0; i < numSamples; ++i) {
          dst[i] = filters[ch]->processSample(src[i]);
        }
      }
    }
  }

  void setCoefficients(juce::dsp::IIR::Coefficients<float>::Ptr newCoeffs) {
    for (auto& f : filters) {
      if (f) f->coefficients = newCoeffs;
    }
  }

  std::vector<std::unique_ptr<juce::dsp::IIR::Filter<float>>> filters;
};

/**
 * @brief Professional 4-Band Parametric EQ
 */
class EQEffect : public BaseEffect {
 public:
  // Index constants for ProcessorChain
  enum BandIndex {
    LowShelf = 0,
    LowMidPeak = 1,
    HighMidPeak = 2,
    HighShelf = 3,
    OutputGain = 4
  };

  EQEffect(juce::AudioProcessorValueTreeState& apvts) : BaseEffect(apvts) {
    // Get raw parameter pointers
    loGainParam = processorState.getRawParameterValue("EQ_LO");
    loMidGainParam = processorState.getRawParameterValue("EQ_LO_MID");
    hiMidGainParam = processorState.getRawParameterValue("EQ_HI_MID");
    hiGainParam = processorState.getRawParameterValue("EQ_HIGH");
    levelParam = processorState.getRawParameterValue("EQ_LEVEL");

    updateLocalValues();

    // Register parameter listeners
    processorState.addParameterListener("EQ_LO", this);
    processorState.addParameterListener("EQ_LO_MID", this);
    processorState.addParameterListener("EQ_HI_MID", this);
    processorState.addParameterListener("EQ_HIGH", this);
    processorState.addParameterListener("EQ_LEVEL", this);
  }

  ~EQEffect() override {
    processorState.removeParameterListener("EQ_LO", this);
    processorState.removeParameterListener("EQ_LO_MID", this);
    processorState.removeParameterListener("EQ_HI_MID", this);
    processorState.removeParameterListener("EQ_HIGH", this);
    processorState.removeParameterListener("EQ_LEVEL", this);
  }

  void prepareToPlay(double sampleRateIn, int samplesPerBlock,
                     int numChannelsIn) override {
    sampleRate = sampleRateIn;
    numChannels = numChannelsIn;

    juce::dsp::ProcessSpec spec{sampleRateIn,
                                static_cast<juce::uint32>(samplesPerBlock),
                                static_cast<juce::uint32>(numChannelsIn)};

    eqChain.prepare(spec);

    // Initialize parameter smoothing (30ms)
    const float smoothingTime = 0.03f;
    loGainSmoothed.reset(sampleRate, smoothingTime);
    loMidGainSmoothed.reset(sampleRate, smoothingTime);
    hiMidGainSmoothed.reset(sampleRate, smoothingTime);
    hiGainSmoothed.reset(sampleRate, smoothingTime);
    levelSmoothed.reset(sampleRate, smoothingTime);

    // Set initial values
    loGainSmoothed.setCurrentAndTargetValue(loGainDB);
    loMidGainSmoothed.setCurrentAndTargetValue(loMidGainDB);
    hiMidGainSmoothed.setCurrentAndTargetValue(hiMidGainDB);
    hiGainSmoothed.setCurrentAndTargetValue(hiGainDB);
    levelSmoothed.setCurrentAndTargetValue(levelValue);

    updateFilters();
    filtersNeedUpdate = false;
  }

  void processBlock(juce::AudioBuffer<float>& buffer) override {
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();

    if (numCh == 0 || numSamples == 0) return;

    if (filtersNeedUpdate) {
      updateFilters();
      filtersNeedUpdate = false;
    }

    // Process parameter smoothing and update filters per block?
    // Efficiency: Update coefficients only when needed, but smoothing values
    // update every block. If target != current, we could update coefficients
    // per block (zipper noise reduction). For now, simpler approach: Update
    // coefficients if target changed (handled by flags/smoothed value check)
    // Actually, to get true smoothing, we would need to update coefficients
    // every block or sample. Updating IIR coefficients every sample is
    // expensive. Every block is acceptable.

    bool smoothingActive =
        loGainSmoothed.isSmoothing() || loMidGainSmoothed.isSmoothing() ||
        hiMidGainSmoothed.isSmoothing() || hiGainSmoothed.isSmoothing();

    if (smoothingActive) {
      updateFilters();  // Re-calculate coefficients with new smoothed values
    }

    // Update smoothed output level
    float targetLevel =
        levelSmoothed
            .getNextValue();  // One value per block for gain is simplified
    // Better: use skip to get end value, or use ramped gain. ProcessorChain
    // Gain supports ramping? juce::dsp::Gain supports setGainLinear but not
    // automatic ramping over block unless ProcessContext handles it?
    // Simplified: Set gain once per block.
    eqChain.get<OutputGain>().setGainLinear(targetLevel);

    // Advance other smoothers if we didn't use getNextValue above
    // (We used getCurrentValue in updateFilters, so we need to advance them)
    if (smoothingActive) {
      // We only grabbed the current value. We need to advance logic?
      // Actually SmoothedValue::getNextValue() advances it.
      // Let's refactor updateFilters to call getNextValue().
    }

    juce::dsp::AudioBlock<float> block(buffer);
    juce::dsp::ProcessContextReplacing<float> context(block);
    eqChain.process(context);
  }

  void reset() override { eqChain.reset(); }

  void setParameterValue(int paramIndex, float normalizedValue) override {
    switch (paramIndex) {
      case 0:
        loGainDB = (normalizedValue - 0.5f) * 24.0f;
        loGainSmoothed.setTargetValue(loGainDB);
        break;
      case 1:
        loMidGainDB = (normalizedValue - 0.5f) * 24.0f;
        loMidGainSmoothed.setTargetValue(loMidGainDB);
        break;
      case 2:
        hiMidGainDB = (normalizedValue - 0.5f) * 24.0f;
        hiMidGainSmoothed.setTargetValue(hiMidGainDB);
        break;
      case 3:
        hiGainDB = (normalizedValue - 0.5f) * 24.0f;
        hiGainSmoothed.setTargetValue(hiGainDB);
        break;
      case 4:
        levelValue = normalizedValue;
        levelSmoothed.setTargetValue(levelValue);
        break;
    }
    filtersNeedUpdate = true;
  }

  float getParameterValue(int paramIndex) const override {
    switch (paramIndex) {
      case 0:
        return (loGainDB + 12.0f) / 24.0f;
      case 1:
        return (loMidGainDB + 12.0f) / 24.0f;
      case 2:
        return (hiMidGainDB + 12.0f) / 24.0f;
      case 3:
        return (hiGainDB + 12.0f) / 24.0f;
      case 4:
        return levelValue;
      default:
        return 0.0f;
    }
  }

  void processTrackBlock(
      const juce::AudioBuffer<float>&, juce::AudioBuffer<float>&, int, int, int,
      double, const juce::AudioPlayHead::CurrentPositionInfo&) override {}

  void updateTempo(double, double, int) override {}

 private:
  void parameterChanged(const juce::String& parameterID,
                        float newValue) override {
    if (parameterID == "EQ_LO") {
      loGainDB = newValue;
      loGainSmoothed.setTargetValue(loGainDB);
    } else if (parameterID == "EQ_LO_MID") {
      loMidGainDB = newValue;
      loMidGainSmoothed.setTargetValue(loMidGainDB);
    } else if (parameterID == "EQ_HI_MID") {
      hiMidGainDB = newValue;
      hiMidGainSmoothed.setTargetValue(hiMidGainDB);
    } else if (parameterID == "EQ_HIGH") {
      hiGainDB = newValue;
      hiGainSmoothed.setTargetValue(hiGainDB);
    } else if (parameterID == "EQ_LEVEL") {
      levelValue = newValue / 100.0f;
      levelSmoothed.setTargetValue(levelValue);
    }
    filtersNeedUpdate = true;
  }

  void updateLocalValues() {
    if (loGainParam) loGainDB = *loGainParam;
    if (loMidGainParam) loMidGainDB = *loMidGainParam;
    if (hiMidGainParam) hiMidGainDB = *hiMidGainParam;
    if (hiGainParam) hiGainDB = *hiGainParam;
    if (levelParam) levelValue = *levelParam / 100.0f;
  }

  void updateFilters() {
    if (sampleRate <= 0.0) return;

    constexpr float lowShelfFreq = 100.0f;
    constexpr float loMidFreq = 400.0f;
    constexpr float hiMidFreq = 2000.0f;
    constexpr float highShelfFreq = 8000.0f;
    constexpr float shelfQ = 0.707f;
    constexpr float peakQ = 1.0f;

    // Advance smoothers and get new values
    float loGain = loGainSmoothed.getNextValue();
    float loMidGain = loMidGainSmoothed.getNextValue();
    float hiMidGain = hiMidGainSmoothed.getNextValue();
    float hiGain = hiGainSmoothed.getNextValue();

    // Skip level smoothed to keep it in sync (grab one value)
    // levelSmoothed handled in processBlock

    auto loCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowShelf(
        sampleRate, lowShelfFreq, shelfQ,
        juce::Decibels::decibelsToGain(loGain));
    auto loMidCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
        sampleRate, loMidFreq, peakQ,
        juce::Decibels::decibelsToGain(loMidGain));
    auto hiMidCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
        sampleRate, hiMidFreq, peakQ,
        juce::Decibels::decibelsToGain(hiMidGain));
    auto hiCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf(
        sampleRate, highShelfFreq, shelfQ,
        juce::Decibels::decibelsToGain(hiGain));

    eqChain.get<LowShelf>().setCoefficients(loCoeffs);
    eqChain.get<LowMidPeak>().setCoefficients(loMidCoeffs);
    eqChain.get<HighMidPeak>().setCoefficients(hiMidCoeffs);
    eqChain.get<HighShelf>().setCoefficients(hiCoeffs);
  }

  std::atomic<float>* loGainParam = nullptr;
  std::atomic<float>* loMidGainParam = nullptr;
  std::atomic<float>* hiMidGainParam = nullptr;
  std::atomic<float>* hiGainParam = nullptr;
  std::atomic<float>* levelParam = nullptr;

  double sampleRate = 44100.0;
  int numChannels = 2;

  float loGainDB = 0.0f;
  float loMidGainDB = 0.0f;
  float hiMidGainDB = 0.0f;
  float hiGainDB = 0.0f;
  float levelValue = 1.0f;

  juce::SmoothedValue<float> loGainSmoothed;
  juce::SmoothedValue<float> loMidGainSmoothed;
  juce::SmoothedValue<float> hiMidGainSmoothed;
  juce::SmoothedValue<float> hiGainSmoothed;
  juce::SmoothedValue<float> levelSmoothed;

  bool filtersNeedUpdate = true;

  // Chain with explicit wrappers
  juce::dsp::ProcessorChain<StereoIIRWrapper, StereoIIRWrapper,
                            StereoIIRWrapper, StereoIIRWrapper,
                            juce::dsp::Gain<float>>
      eqChain;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EQEffect)
};

}  // namespace VirtualLoopStationEffects