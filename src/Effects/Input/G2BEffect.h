#pragma once

#include <JuceHeader.h>

#include <cmath>

#include "../BaseEffect.h"

namespace VirtualLoopStationEffects {

/**
 * @brief G2B (Guitar-to-Bass) Effect - Robust Implementation
 *
 * Transforms guitar audio into bass by pitch shifting one octave down.
 * Uses Dual-Head Granular algorithm (SOLA-style) with proper crossfade.
 *
 * Key Features:
 * - Dual read heads with 180° phase offset for smooth crossfading
 * - Proper phasor calculation for pitch ratio 0.5 (octave down)
 * - Pre-filter to remove high frequencies before shifting
 * - Post-filter chain for bass amp simulation
 * - User-adjustable Drive for saturation/harmonics
 * - Envelope follower for tight transient response
 *
 * @parameters
 * - Tone: Bass character (LPF cutoff 200-2500 Hz)
 * - Drive: Saturation amount (0-1)
 * - Mix: Dry/wet blend (0-1)
 */
class G2BEffect : public BaseEffect {
 public:
  G2BEffect(juce::AudioProcessorValueTreeState& apvts) : BaseEffect(apvts) {
    // Store parameter pointers
    toneParam = processorState.getRawParameterValue("G2BTone");
    driveParam = processorState.getRawParameterValue("G2BDrive");
    balanceParam = processorState.getRawParameterValue("G2BBalance");

    // Initialize cached values
    updateLocalValues();

    // Register parameter listeners
    processorState.addParameterListener("G2BTone", this);
    processorState.addParameterListener("G2BDrive", this);
    processorState.addParameterListener("G2BBalance", this);

    juce::Logger::writeToLog("G2BEffect initialized (Robust SOLA)");
  }

  ~G2BEffect() override {
    processorState.removeParameterListener("G2BTone", this);
    processorState.removeParameterListener("G2BDrive", this);
    processorState.removeParameterListener("G2BBalance", this);
  }

  void prepareToPlay(double sampleRateIn, int samplesPerBlock,
                     int numChannelsIn) override {
    sampleRate = sampleRateIn;
    numChannels = numChannelsIn;

    juce::Logger::writeToLog(
        "G2BEffect::prepareToPlay - sampleRate: " + juce::String(sampleRate) +
        ", channels: " + juce::String(numChannels));

    // Prepare DSP spec
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32>(samplesPerBlock);
    spec.numChannels = static_cast<juce::uint32>(numChannels);

    // Window size: 50ms for bass (E1 = 41Hz needs ~24ms period minimum)
    // 50ms gives clean tracking for low frequencies
    windowSizeSamples = static_cast<int>(sampleRate * WINDOW_SIZE_MS / 1000.0);
    windowSizeSamples = juce::jmax(1024, windowSizeSamples);

    // *** CRITICAL FIX ***
    // For octave down (pitch ratio 0.5), the read head moves at half speed
    // The phasor controls how fast we traverse the overlap window
    // Formula: (1.0 - pitchRatio) / windowSize = 0.5 / windowSize
    phasorIncrement =
        (1.0f - PITCH_RATIO) / static_cast<float>(windowSizeSamples);

    // Delay buffer: large enough for window + safety margin
    // Power of 2 for efficient modulo with bitmask
    bufferSize = 16384;  // ~370ms at 44.1kHz - plenty of margin
    while (bufferSize < windowSizeSamples * 4) bufferSize *= 2;
    bufferMask = bufferSize - 1;

    delayBuffer.setSize(numChannels, bufferSize);
    delayBuffer.clear();
    writePos = 0;
    phasor = 0.0f;

    // Pre-filter: LPF before pitch shifting to reduce aliasing
    // 1.2kHz allows some guitar character while preventing artifacts
    preFilter.prepare(spec);
    preFilter.setType(juce::dsp::StateVariableTPTFilterType::lowpass);
    preFilter.setCutoffFrequency(PRE_FILTER_CUTOFF);
    preFilter.setResonance(0.5f);

    // Post-filter: Tone control (200-2500 Hz)
    postFilter.prepare(spec);
    postFilter.setType(juce::dsp::StateVariableTPTFilterType::lowpass);
    postFilter.setResonance(0.5f);
    postFilter.setCutoffFrequency(toneFreq);

    // High-pass to remove sub-bass rumble (below 35Hz)
    highPassFilter.prepare(spec);
    highPassFilter.setType(juce::dsp::StateVariableTPTFilterType::highpass);
    highPassFilter.setCutoffFrequency(SUB_BASS_CUTOFF);
    highPassFilter.setResonance(0.5f);

    // Initialize smoothed values
    smoothedMix.reset(sampleRate, 0.02);
    smoothedMix.setCurrentAndTargetValue(mix);

    smoothedTone.reset(sampleRate, 0.05);
    smoothedTone.setCurrentAndTargetValue(toneFreq);

    smoothedDrive.reset(sampleRate, 0.02);
    smoothedDrive.setCurrentAndTargetValue(driveAmount);

    // Pre-allocate dry buffer
    dryBuffer.setSize(numChannels, samplesPerBlock);

    // Envelope follower state
    envelopeValue = 0.0f;

    // Pre-calculate Hanning window lookup table
    // Proper Hanning: 0.5 * (1 - cos(2*pi*n/N))
    hanningLUT.resize(LUT_SIZE);
    for (int i = 0; i < LUT_SIZE; ++i) {
      float phase = static_cast<float>(i) / static_cast<float>(LUT_SIZE);
      // Hanning window that peaks at center (phase=0.5)
      hanningLUT[static_cast<size_t>(i)] =
          0.5f * (1.0f - std::cos(juce::MathConstants<float>::twoPi * phase));
    }

    reset();
  }

  void processBlock(juce::AudioBuffer<float>& buffer) override {
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int bufferChannels = buffer.getNumChannels();

    if (numSamples == 0) return;

    // Ensure dry buffer is large enough
    if (dryBuffer.getNumSamples() < numSamples ||
        dryBuffer.getNumChannels() < bufferChannels) {
      dryBuffer.setSize(bufferChannels, numSamples, false, false, true);
    }

    // Copy input to dry buffer for later mixing
    for (int ch = 0; ch < bufferChannels; ++ch) {
      dryBuffer.copyFrom(ch, 0, buffer, ch, 0, numSamples);
    }

    // Update smoothed parameter targets
    smoothedMix.setTargetValue(mix);
    smoothedTone.setTargetValue(toneFreq);
    smoothedDrive.setTargetValue(driveAmount);

    // ========================================
    // 1. PRE-FILTER (anti-aliasing before pitch shift)
    // ========================================
    for (int ch = 0; ch < bufferChannels; ++ch) {
      for (int i = 0; i < numSamples; ++i) {
        float sample = buffer.getSample(ch, i);
        sample = preFilter.processSample(ch, sample);
        buffer.setSample(ch, i, sample);
      }
    }

    // ========================================
    // 2. ENVELOPE FOLLOWER (for transient preservation)
    // ========================================
    // Track the envelope of the input signal
    std::vector<float> inputEnvelope(static_cast<size_t>(numSamples));
    for (int i = 0; i < numSamples; ++i) {
      float maxSample = 0.0f;
      for (int ch = 0; ch < bufferChannels; ++ch) {
        maxSample = std::max(maxSample, std::abs(buffer.getSample(ch, i)));
      }
      // Attack: 1ms, Release: 50ms
      const float attackCoeff =
          std::exp(-1.0f / (static_cast<float>(sampleRate) * 0.001f));
      const float releaseCoeff =
          std::exp(-1.0f / (static_cast<float>(sampleRate) * 0.050f));

      if (maxSample > envelopeValue) {
        envelopeValue =
            attackCoeff * envelopeValue + (1.0f - attackCoeff) * maxSample;
      } else {
        envelopeValue =
            releaseCoeff * envelopeValue + (1.0f - releaseCoeff) * maxSample;
      }
      inputEnvelope[static_cast<size_t>(i)] = envelopeValue;
    }

    // ========================================
    // 3. DUAL-HEAD PITCH SHIFTER (-1 Octave)
    // ========================================
    for (int i = 0; i < numSamples; ++i) {
      // *** FIXED WINDOW CALCULATION ***
      // Head A window: peaks at phasor = 0.5
      // Head B window: peaks at phasor = 0.0/1.0 (180° offset)
      const float windowA = getWindowGain(phasor);
      const float phasorB = std::fmod(phasor + 0.5f, 1.0f);
      const float windowB = getWindowGain(phasorB);

      // Read offsets based on current phasor position in the grain window
      const float offsetA = phasor * static_cast<float>(windowSizeSamples);
      const float offsetB = phasorB * static_cast<float>(windowSizeSamples);

      for (int ch = 0; ch < bufferChannels; ++ch) {
        const float inputSample = buffer.getSample(ch, i);

        // Write to circular buffer
        delayBuffer.setSample(ch, writePos, inputSample);

        // Read from dual heads with cubic interpolation
        float readPosA = static_cast<float>(writePos) - offsetA;
        if (readPosA < 0.0f) readPosA += static_cast<float>(bufferSize);

        float readPosB = static_cast<float>(writePos) - offsetB;
        if (readPosB < 0.0f) readPosB += static_cast<float>(bufferSize);

        const float sampleA = readInterpolatedCubic(ch, readPosA);
        const float sampleB = readInterpolatedCubic(ch, readPosB);

        // Crossfade the two grains
        // The windows should sum to approximately 1.0 for unity gain
        float pitchedSample = (sampleA * windowA) + (sampleB * windowB);

        buffer.setSample(ch, i, pitchedSample);
      }

      // Advance write position (circular)
      writePos = (writePos + 1) & bufferMask;

      // Advance phasor
      phasor += phasorIncrement;
      if (phasor >= 1.0f) phasor -= 1.0f;
    }

    // ========================================
    // 4. APPLY ENVELOPE (transient tightness)
    // ========================================
    for (int i = 0; i < numSamples; ++i) {
      float outputEnv = 0.0f;
      for (int ch = 0; ch < bufferChannels; ++ch) {
        outputEnv = std::max(outputEnv, std::abs(buffer.getSample(ch, i)));
      }

      // Apply envelope ratio to restore original transients
      float envRatio = 1.0f;
      if (outputEnv > 0.0001f) {
        envRatio = inputEnvelope[static_cast<size_t>(i)] / outputEnv;
        envRatio = juce::jlimit(0.1f, 3.0f, envRatio);  // Limit ratio
      }

      for (int ch = 0; ch < bufferChannels; ++ch) {
        buffer.setSample(ch, i, buffer.getSample(ch, i) * envRatio);
      }
    }

    // ========================================
    // 5. POST-PROCESSING (Bass Amp Simulation)
    // ========================================
    for (int ch = 0; ch < bufferChannels; ++ch) {
      for (int i = 0; i < numSamples; ++i) {
        float sample = buffer.getSample(ch, i);

        // Update tone filter (per-block, not per-sample for efficiency)
        if (i == 0) {
          const float currentTone = smoothedTone.getNextValue();
          postFilter.setCutoffFrequency(
              juce::jlimit(200.0f, 2500.0f, currentTone));
        }

        // High-pass to remove sub-bass rumble
        sample = highPassFilter.processSample(ch, sample);

        // Soft saturation for bass harmonics
        const float currentDrive = (i == 0) ? smoothedDrive.getNextValue()
                                            : smoothedDrive.getCurrentValue();
        sample = softSaturate(sample, 1.0f + currentDrive * 3.0f);

        // Tone filter
        sample = postFilter.processSample(ch, sample);

        buffer.setSample(ch, i, sample);
      }
    }

    // ========================================
    // 6. DRY/WET MIX
    // ========================================
    applyMix(buffer, numSamples, bufferChannels);
  }

  void reset() override {
    delayBuffer.clear();
    preFilter.reset();
    postFilter.reset();
    highPassFilter.reset();
    phasor = 0.0f;
    writePos = 0;
    envelopeValue = 0.0f;
    smoothedMix.setCurrentAndTargetValue(mix);
    smoothedTone.setCurrentAndTargetValue(toneFreq);
    smoothedDrive.setCurrentAndTargetValue(driveAmount);
  }

  void setParameterValue(int paramIndex, float normalizedValue) override {
    juce::Logger::writeToLog(
        "G2BEffect::setParameterValue - Index: " + juce::String(paramIndex) +
        ", Value: " + juce::String(normalizedValue));

    switch (paramIndex) {
      case 0:  // Tone (200-2500 Hz)
        toneFreq = 200.0f + normalizedValue * 2300.0f;
        toneFreq = juce::jlimit(200.0f, 2500.0f, toneFreq);
        break;

      case 1:  // Drive (0-1)
        driveAmount = juce::jlimit(0.0f, 1.0f, normalizedValue);
        break;

      case 2:  // Mix (0-1)
        mix = juce::jlimit(0.0f, 1.0f, normalizedValue);
        break;

      default:
        juce::Logger::writeToLog("WARNING: Unknown parameter index: " +
                                 juce::String(paramIndex));
        break;
    }
  }

  float getParameterValue(int paramIndex) const override {
    switch (paramIndex) {
      case 0:
        return (toneFreq - 200.0f) / 2300.0f;
      case 1:
        return driveAmount;
      case 2:
        return mix;
      default:
        return 0.0f;
    }
  }

  void processTrackBlock(
      const juce::AudioBuffer<float>& /*inputBuffer*/,
      juce::AudioBuffer<float>& /*outputBuffer*/, int /*numSamples*/,
      int /*trackPlayPosition*/, int /*loopLengthInSamples*/,
      double /*samplesPerBeat*/,
      const juce::AudioPlayHead::CurrentPositionInfo& /*posInfo*/) override {}
  void updateTempo(double /*bpm*/, double /*sampleRateIn*/,
                   int /*loopLength*/) override {}

 private:
  //==========================================================================
  // Parameter Handling
  //==========================================================================

  void parameterChanged(const juce::String& parameterID,
                        float newValue) override {
    if (parameterID == "G2BTone") {
      toneFreq = newValue;
    } else if (parameterID == "G2BDrive") {
      driveAmount = newValue;
    } else if (parameterID == "G2BBalance") {
      mix = newValue;
    }
  }

  void updateLocalValues() {
    if (toneParam) toneFreq = *toneParam;
    if (driveParam) driveAmount = *driveParam;
    if (balanceParam) mix = *balanceParam;
  }

  //==========================================================================
  // DSP Utilities
  //==========================================================================

  /**
   * @brief Get Hanning window gain from LUT
   * Proper Hanning window that peaks at phase = 0.5
   */
  float getWindowGain(float phase) const {
    // Clamp phase to [0, 1)
    phase = std::fmod(phase, 1.0f);
    if (phase < 0.0f) phase += 1.0f;

    const int idx = static_cast<int>(phase * static_cast<float>(LUT_SIZE - 1));
    return hanningLUT[static_cast<size_t>(juce::jlimit(0, LUT_SIZE - 1, idx))];
  }

  /**
   * @brief Cubic Hermite interpolation for smooth reading from delay buffer
   * Better quality than linear interpolation
   */
  float readInterpolatedCubic(int channel, float pos) const {
    const int i0 = (static_cast<int>(pos) - 1) & bufferMask;
    const int i1 = static_cast<int>(pos) & bufferMask;
    const int i2 = (i1 + 1) & bufferMask;
    const int i3 = (i1 + 2) & bufferMask;
    const float frac = pos - std::floor(pos);

    const float y0 = delayBuffer.getSample(channel, i0);
    const float y1 = delayBuffer.getSample(channel, i1);
    const float y2 = delayBuffer.getSample(channel, i2);
    const float y3 = delayBuffer.getSample(channel, i3);

    // Cubic Hermite interpolation
    const float c0 = y1;
    const float c1 = 0.5f * (y2 - y0);
    const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);

    return ((c3 * frac + c2) * frac + c1) * frac + c0;
  }

  /**
   * @brief Soft saturation using tanh - adds bass warmth
   */
  static float softSaturate(float sample, float drive) {
    if (drive <= 1.0f) return sample;
    const float tanhDrive = std::tanh(drive);
    if (std::abs(tanhDrive) < 0.0001f) return sample;
    return std::tanh(sample * drive) / tanhDrive;
  }

  /**
   * @brief Apply dry/wet mix with smoothing
   */
  void applyMix(juce::AudioBuffer<float>& buffer, int numSamples,
                int channels) {
    for (int i = 0; i < numSamples; ++i) {
      const float wetMix = smoothedMix.getNextValue();
      const float dryMix = 1.0f - wetMix;

      for (int ch = 0; ch < channels; ++ch) {
        const float wet = buffer.getSample(ch, i);
        const float dry = dryBuffer.getSample(ch, i);
        buffer.setSample(ch, i, dry * dryMix + wet * wetMix);
      }
    }
  }

  //==========================================================================
  // Constants
  //==========================================================================
  static constexpr float WINDOW_SIZE_MS = 50.0f;       // 50ms window for bass
  static constexpr float PRE_FILTER_CUTOFF = 1200.0f;  // Pre-filter cutoff
  static constexpr float SUB_BASS_CUTOFF = 35.0f;      // Remove sub-bass rumble
  static constexpr float PITCH_RATIO = 0.5f;           // Octave down
  static constexpr int LUT_SIZE = 1024;                // Window lookup table

  //==========================================================================
  // DSP Components
  //==========================================================================
  juce::dsp::StateVariableTPTFilter<float> preFilter;
  juce::dsp::StateVariableTPTFilter<float> postFilter;
  juce::dsp::StateVariableTPTFilter<float> highPassFilter;

  //==========================================================================
  // Parameter Pointers
  //==========================================================================
  std::atomic<float>* toneParam = nullptr;
  std::atomic<float>* driveParam = nullptr;
  std::atomic<float>* balanceParam = nullptr;

  //==========================================================================
  // Parameter Values
  //==========================================================================
  double sampleRate = 44100.0;
  int numChannels = 2;
  float toneFreq = 1000.0f;
  float driveAmount = 0.3f;
  float mix = 1.0f;

  //==========================================================================
  // Pitch Shifting State
  //==========================================================================
  juce::AudioBuffer<float> delayBuffer;
  int bufferSize = 16384;
  int bufferMask = 16383;
  int writePos = 0;
  int windowSizeSamples = 2048;
  float phasor = 0.0f;
  float phasorIncrement = 0.0f;
  std::vector<float> hanningLUT;

  //==========================================================================
  // Envelope Follower State
  //==========================================================================
  float envelopeValue = 0.0f;

  //==========================================================================
  // Smoothing & Buffers
  //==========================================================================
  juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedMix;
  juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedTone;
  juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedDrive;
  juce::AudioBuffer<float> dryBuffer;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(G2BEffect)
};

}  // namespace VirtualLoopStationEffects