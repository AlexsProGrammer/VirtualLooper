#pragma once

#include <JuceHeader.h>

#include <cmath>
#include <complex>
#include <vector>

#include "../BaseEffect.h"

namespace VirtualLoopStationEffects {

//==============================================================================
/**
 * @brief Transpose Effect - Robust Pitch Shifter
 *
 * Implements two pitch shifting algorithms:
 * - Mode 1 (Classic): Time-Domain SOLA using dual-head granular processing
 *   with Hanning windowing. Fast, low latency, "vintage" artifacts.
 * - Mode 2 (Advanced): Frequency-Domain Phase Vocoder with phase locking.
 *   Smoother, higher latency, better for polyphonic material.
 *
 * Key Features:
 * - Pre-calculated Hanning window LUT for efficient windowing
 * - Cubic Hermite interpolation for high-quality sample reading
 * - Parameter smoothing to prevent zipper noise
 * - Anti-aliasing pre-filter for pitch-up scenarios
 * - Denormal protection for CPU efficiency
 * - Proper buffer pre-allocation (no allocations in processBlock)
 *
 * @parameters
 * - Semitones: Pitch shift amount (-12 to +12)
 * - Cents: Fine tuning (-100 to +100, used internally)
 * - Mode: Algorithm selection (0=Classic, 1=Advanced)
 * - Mix: Dry/wet blend (0-1)
 */
class TransposeEffect : public BaseEffect {
 public:
  TransposeEffect(juce::AudioProcessorValueTreeState& apvts)
      : BaseEffect(apvts) {
    // Parameter retrieval - these may return nullptr if parameter doesn't exist
    semitonesParam = processorState.getRawParameterValue("TransposeSemitones");
    centsParam = processorState.getRawParameterValue("TransposeCents");
    modeParam = processorState.getRawParameterValue("TransposeMode");
    dryWetParam = processorState.getRawParameterValue("TransposeDryWet");

    // Parameter Listeners - only add if parameter exists
    if (semitonesParam)
      processorState.addParameterListener("TransposeSemitones", this);
    if (centsParam) processorState.addParameterListener("TransposeCents", this);
    if (modeParam) processorState.addParameterListener("TransposeMode", this);
    if (dryWetParam)
      processorState.addParameterListener("TransposeDryWet", this);

    updateLocalValues();

    // Debug: Log initial values
    juce::Logger::writeToLog(
        "TransposeEffect initialized: semitones=" + juce::String(semitones) +
        ", mode=" + juce::String(currentMode) +
        ", mix=" + juce::String(dryWetMix));
  }

  ~TransposeEffect() override {
    if (semitonesParam)
      processorState.removeParameterListener("TransposeSemitones", this);
    if (centsParam)
      processorState.removeParameterListener("TransposeCents", this);
    if (modeParam)
      processorState.removeParameterListener("TransposeMode", this);
    if (dryWetParam)
      processorState.removeParameterListener("TransposeDryWet", this);
  }

  void prepareToPlay(double sampleRateIn, int samplesPerBlock,
                     int numChannelsIn) override {
    sampleRate = sampleRateIn;
    numChannels = numChannelsIn;
    maxBlockSize = samplesPerBlock;

    // ========================================
    // Mode 1: Time Domain Setup
    // ========================================

    // Window size: 40ms for good general purpose pitch shifting
    windowSizeSamples = static_cast<int>(sampleRate * WINDOW_SIZE_MS / 1000.0);
    windowSizeSamples = juce::jmax(512, windowSizeSamples);

    // Delay buffer: Power of 2 for efficient modulo with bitmask
    delayBufferSize = 32768;  // ~740ms at 44.1kHz
    while (delayBufferSize < windowSizeSamples * 4) delayBufferSize *= 2;
    delayBufferMask = delayBufferSize - 1;

    delayBuffer.setSize(numChannels, delayBufferSize);
    delayBuffer.clear();

    // Pre-calculate Hanning window lookup table
    hanningLUT.resize(LUT_SIZE);
    for (int i = 0; i < LUT_SIZE; ++i) {
      float phase = static_cast<float>(i) / static_cast<float>(LUT_SIZE);
      hanningLUT[static_cast<size_t>(i)] =
          0.5f * (1.0f - std::cos(juce::MathConstants<float>::twoPi * phase));
    }

    // Anti-aliasing pre-filter for pitch-up
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32>(samplesPerBlock);
    spec.numChannels = static_cast<juce::uint32>(numChannels);

    antiAliasFilter.prepare(spec);
    antiAliasFilter.setType(juce::dsp::StateVariableTPTFilterType::lowpass);
    antiAliasFilter.setCutoffFrequency(static_cast<float>(sampleRate * 0.4));
    antiAliasFilter.setResonance(0.5f);

    // ========================================
    // Mode 2: Frequency Domain Setup
    // ========================================

    // Use fixed FFT size of 2048 for good balance of quality/latency
    fftSize = 2048;
    fftOrder = 11;          // 2^11 = 2048
    hopSize = fftSize / 4;  // 75% overlap
    numBins = fftSize / 2 + 1;

    // Create FFT object
    fft = std::make_unique<juce::dsp::FFT>(fftOrder);

    // Pre-allocate FFT buffers
    fftWorkspace.resize(static_cast<size_t>(fftSize * 2), 0.0f);
    windowedInput.resize(static_cast<size_t>(fftSize), 0.0f);

    // Create window function
    windowFunction.resize(static_cast<size_t>(fftSize));
    for (int i = 0; i < fftSize; ++i) {
      windowFunction[static_cast<size_t>(i)] =
          0.5f * (1.0f - std::cos(juce::MathConstants<float>::twoPi *
                                  static_cast<float>(i) /
                                  static_cast<float>(fftSize)));
    }

    // Pre-allocate phase vectors for all channels - CRITICAL FIX
    initializePhaseVectors();

    // Ring buffers for Mode 2 FIFO
    fifoBufferSize = 65536;  // Large enough for any scenario
    inputRingBuffer.setSize(numChannels, fifoBufferSize);
    outputRingBuffer.setSize(numChannels, fifoBufferSize);
    inputRingBuffer.clear();
    outputRingBuffer.clear();

    // Pre-allocate per-frame workspace
    newMagnitudes.resize(static_cast<size_t>(numBins), 0.0f);
    newPhases.resize(static_cast<size_t>(numBins), 0.0f);

    // Dry buffer for mixing
    dryBuffer.setSize(numChannels, samplesPerBlock);

    // Initialize parameter smoothing
    smoothedSemitones.reset(sampleRate, 0.05);  // 50ms smoothing
    smoothedSemitones.setCurrentAndTargetValue(semitones);

    smoothedCents.reset(sampleRate, 0.05);
    smoothedCents.setCurrentAndTargetValue(cents);

    smoothedMix.reset(sampleRate, 0.02);  // 20ms smoothing
    smoothedMix.setCurrentAndTargetValue(dryWetMix);

    reset();
  }

  void processBlock(juce::AudioBuffer<float>& buffer) override {
    juce::ScopedNoDenormals noDenormals;

    const int bufferChannels = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();

    // Safety check for channel count
    if (bufferChannels > numChannels || bufferChannels == 0 ||
        numSamples == 0) {
      return;
    }

    // Update parameter values from APVTS
    updateLocalValues();

    // Update smoothing targets
    smoothedSemitones.setTargetValue(semitones);
    smoothedCents.setTargetValue(cents);
    smoothedMix.setTargetValue(dryWetMix);

    // Ensure dry buffer is large enough
    if (dryBuffer.getNumSamples() < numSamples ||
        dryBuffer.getNumChannels() < bufferChannels) {
      dryBuffer.setSize(bufferChannels, numSamples, false, false, true);
    }

    // Copy dry signal for mixing (only if mixing needed)
    const float currentMix = smoothedMix.getCurrentValue();
    if (currentMix < 0.999f) {
      for (int ch = 0; ch < bufferChannels; ++ch) {
        dryBuffer.copyFrom(ch, 0, buffer, ch, 0, numSamples);
      }
    }

    // Process based on mode
    if (currentMode == 0) {
      processMode1(buffer);
    } else {
      processMode2(buffer);
    }

    // Apply dry/wet mix with smoothing
    if (currentMix < 0.999f) {
      for (int i = 0; i < numSamples; ++i) {
        const float wetMix = smoothedMix.getNextValue();
        const float dryMix = 1.0f - wetMix;

        for (int ch = 0; ch < bufferChannels; ++ch) {
          const float wet = buffer.getSample(ch, i);
          const float dry = dryBuffer.getSample(ch, i);
          buffer.setSample(ch, i, dry * dryMix + wet * wetMix);
        }
      }
    }
  }

  void reset() override {
    // Mode 1 state
    delayBuffer.clear();
    phasor = 0.0f;
    writePos = 0;
    antiAliasFilter.reset();

    // Mode 2 state
    inputRingBuffer.clear();
    outputRingBuffer.clear();
    inputWritePos = 0;
    inputReadPos = 0;
    inputAvailable = 0;
    outputWritePos = 0;
    outputReadPos = 0;
    outputAvailable = 0;

    // Clear phase state
    initializePhaseVectors();

    // Reset smoothing
    smoothedSemitones.setCurrentAndTargetValue(semitones);
    smoothedCents.setCurrentAndTargetValue(cents);
    smoothedMix.setCurrentAndTargetValue(dryWetMix);
  }

  // Unused standard methods
  void processTrackBlock(
      const juce::AudioBuffer<float>&, juce::AudioBuffer<float>&, int, int, int,
      double, const juce::AudioPlayHead::CurrentPositionInfo&) override {}
  void updateTempo(double, double, int) override {}

  void setParameterValue(int paramIndex, float normalizedValue) override {
    switch (paramIndex) {
      case 0:  // Semitones
        semitones = juce::jmap(normalizedValue, -12.0f, 12.0f);
        break;
      case 1:  // Cents
        cents = juce::jmap(normalizedValue, -100.0f, 100.0f);
        break;
      case 2:  // Mode
        currentMode = static_cast<int>(std::round(normalizedValue));
        break;
      case 3:  // Mix (0-1)
        dryWetMix = juce::jlimit(0.0f, 1.0f, normalizedValue);
        break;
    }
  }

  float getParameterValue(int paramIndex) const override {
    switch (paramIndex) {
      case 0:
        return (semitones + 12.0f) / 24.0f;
      case 1:
        return (cents + 100.0f) / 200.0f;
      case 2:
        return static_cast<float>(currentMode);
      case 3:
        return dryWetMix;
      default:
        return 0.0f;
    }
  }

  /**
   * @brief Get latency in samples for PDC (Plugin Delay Compensation)
   * Mode 1 has minimal latency, Mode 2 has significant latency
   */
  int getLatencyInSamples() const {
    if (currentMode == 0) {
      return 0;  // Mode 1: Minimal latency
    }
    return hopSize;  // Mode 2: One hop of latency
  }

 private:
  //==========================================================================
  // Constants
  //==========================================================================
  static constexpr float WINDOW_SIZE_MS = 40.0f;  // 40ms grain window
  static constexpr int LUT_SIZE = 1024;           // Window lookup table size

  //==========================================================================
  // Parameter Handling
  //==========================================================================
  std::atomic<float>* semitonesParam = nullptr;
  std::atomic<float>* centsParam = nullptr;
  std::atomic<float>* modeParam = nullptr;
  std::atomic<float>* dryWetParam = nullptr;

  void parameterChanged(const juce::String& parameterID,
                        float newValue) override {
    if (parameterID == "TransposeSemitones") {
      semitones = newValue;
      juce::Logger::writeToLog("Transpose: semitones changed to " +
                               juce::String(semitones));
    } else if (parameterID == "TransposeCents") {
      cents = newValue;
    } else if (parameterID == "TransposeMode") {
      currentMode = static_cast<int>(newValue);
      juce::Logger::writeToLog("Transpose: mode changed to " +
                               juce::String(currentMode));
    } else if (parameterID == "TransposeDryWet") {
      // Handle both 0-100 and 0-1 range
      dryWetMix = (newValue > 1.0f) ? (newValue / 100.0f) : newValue;
      juce::Logger::writeToLog("Transpose: mix changed to " +
                               juce::String(dryWetMix));
    }
  }

  void updateLocalValues() {
    if (semitonesParam) semitones = *semitonesParam;
    if (centsParam) cents = *centsParam;
    if (modeParam) currentMode = static_cast<int>(*modeParam);
    if (dryWetParam) {
      float val = *dryWetParam;
      dryWetMix = (val > 1.0f) ? (val / 100.0f) : val;
    }
  }

  //==========================================================================
  // Local cached values
  //==========================================================================
  float semitones = 0.0f;
  float cents = 0.0f;
  int currentMode = 0;  // 0=Classic, 1=Advanced
  float dryWetMix = 1.0f;

  double sampleRate = 44100.0;
  int numChannels = 2;
  int maxBlockSize = 512;

  //==========================================================================
  // Parameter Smoothing
  //==========================================================================
  juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>
      smoothedSemitones;
  juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedCents;
  juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedMix;

  //==========================================================================
  // Mode 1: Time Domain (SOLA) State
  //==========================================================================
  juce::AudioBuffer<float> delayBuffer;
  int delayBufferSize = 32768;
  int delayBufferMask = 32767;
  int writePos = 0;
  int windowSizeSamples = 2048;
  float phasor = 0.0f;
  std::vector<float> hanningLUT;
  juce::dsp::StateVariableTPTFilter<float> antiAliasFilter;

  /**
   * @brief Process using Time-Domain SOLA algorithm
   * Dual-head granular pitch shifting with Hanning window crossfade
   */
  void processMode1(juce::AudioBuffer<float>& buffer) {
    const int numSamples = buffer.getNumSamples();
    const int bufferChannels = buffer.getNumChannels();

    // Calculate pitch ratio with smoothing
    float currentSemitones = smoothedSemitones.getCurrentValue();
    float currentCents = smoothedCents.getCurrentValue();

    for (int i = 0; i < numSamples; ++i) {
      // Get smoothed parameters
      currentSemitones = smoothedSemitones.getNextValue();
      currentCents = smoothedCents.getNextValue();

      const float pitchRatio =
          std::pow(2.0f, (currentSemitones + currentCents * 0.01f) / 12.0f);

      // Clamp pitch ratio to safe range
      const float safePitchRatio = juce::jlimit(0.25f, 4.0f, pitchRatio);

      // Phasor increment: controls how fast we traverse the overlap window
      const float phasorInc =
          (1.0f - safePitchRatio) / static_cast<float>(windowSizeSamples);

      // Calculate window gains for dual heads
      const float windowA = getWindowGain(phasor);
      const float phasorB = std::fmod(phasor + 0.5f, 1.0f);
      const float windowB = getWindowGain(phasorB);

      // Calculate read offsets
      const float offsetA = phasor * static_cast<float>(windowSizeSamples);
      const float offsetB = phasorB * static_cast<float>(windowSizeSamples);

      for (int ch = 0; ch < bufferChannels; ++ch) {
        float inputSample = buffer.getSample(ch, i);

        // Anti-aliasing filter for pitch-up (only when pitching up)
        if (safePitchRatio > 1.0f) {
          inputSample = antiAliasFilter.processSample(ch, inputSample);
        }

        // Write to circular delay buffer
        delayBuffer.setSample(ch, writePos, inputSample);

        // Calculate read positions with wraparound
        float readPosA = static_cast<float>(writePos) - offsetA;
        if (readPosA < 0.0f) readPosA += static_cast<float>(delayBufferSize);

        float readPosB = static_cast<float>(writePos) - offsetB;
        if (readPosB < 0.0f) readPosB += static_cast<float>(delayBufferSize);

        // Read with cubic interpolation
        const float sampleA = readInterpolatedCubic(ch, readPosA);
        const float sampleB = readInterpolatedCubic(ch, readPosB);

        // Crossfade the two grains
        const float output = (sampleA * windowA) + (sampleB * windowB);
        buffer.setSample(ch, i, output);
      }

      // Advance write position (circular)
      writePos = (writePos + 1) & delayBufferMask;

      // Advance phasor
      phasor += phasorInc;
      if (phasor >= 1.0f)
        phasor -= 1.0f;
      else if (phasor < 0.0f)
        phasor += 1.0f;
    }
  }

  /**
   * @brief Get Hanning window gain from lookup table
   */
  float getWindowGain(float phase) const {
    phase = std::fmod(phase, 1.0f);
    if (phase < 0.0f) phase += 1.0f;
    const int idx = static_cast<int>(phase * static_cast<float>(LUT_SIZE - 1));
    return hanningLUT[static_cast<size_t>(juce::jlimit(0, LUT_SIZE - 1, idx))];
  }

  /**
   * @brief Cubic Hermite interpolation for smooth delay buffer reading
   */
  float readInterpolatedCubic(int channel, float pos) const {
    const int i0 = (static_cast<int>(pos) - 1) & delayBufferMask;
    const int i1 = static_cast<int>(pos) & delayBufferMask;
    const int i2 = (i1 + 1) & delayBufferMask;
    const int i3 = (i1 + 2) & delayBufferMask;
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

  //==========================================================================
  // Mode 2: Frequency Domain (Phase Vocoder) State
  //==========================================================================
  std::unique_ptr<juce::dsp::FFT> fft;
  int fftSize = 2048;
  int fftOrder = 11;
  int hopSize = 512;
  int numBins = 1025;

  // Ring buffers
  juce::AudioBuffer<float> inputRingBuffer;
  juce::AudioBuffer<float> outputRingBuffer;
  int fifoBufferSize = 65536;
  int inputWritePos = 0;
  int inputReadPos = 0;
  int inputAvailable = 0;
  int outputWritePos = 0;
  int outputReadPos = 0;
  int outputAvailable = 0;

  // FFT workspace (pre-allocated)
  std::vector<float> fftWorkspace;
  std::vector<float> windowedInput;
  std::vector<float> windowFunction;
  std::vector<float> newMagnitudes;
  std::vector<float> newPhases;

  // Phase vocoder state - per channel
  std::vector<std::vector<float>> lastInputPhase;
  std::vector<std::vector<float>> lastOutputPhase;
  std::vector<std::vector<float>> accumulatedPhase;

  // Dry buffer for mixing
  juce::AudioBuffer<float> dryBuffer;

  /**
   * @brief Initialize phase vectors for all channels - CRITICAL for avoiding
   * crash
   */
  void initializePhaseVectors() {
    const size_t numCh = static_cast<size_t>(juce::jmax(1, numChannels));
    const size_t bins = static_cast<size_t>(numBins);

    lastInputPhase.clear();
    lastInputPhase.resize(numCh);

    lastOutputPhase.clear();
    lastOutputPhase.resize(numCh);

    accumulatedPhase.clear();
    accumulatedPhase.resize(numCh);

    for (size_t ch = 0; ch < numCh; ++ch) {
      lastInputPhase[ch].resize(bins, 0.0f);
      lastOutputPhase[ch].resize(bins, 0.0f);
      accumulatedPhase[ch].resize(bins, 0.0f);
    }
  }

  /**
   * @brief Process using Frequency-Domain Phase Vocoder
   */
  void processMode2(juce::AudioBuffer<float>& buffer) {
    const int numSamples = buffer.getNumSamples();
    const int bufferChannels = buffer.getNumChannels();

    // Safety checks
    if (fft == nullptr || inputRingBuffer.getNumSamples() == 0) {
      return;
    }

    // Calculate current pitch ratio
    const float currentSemitones = smoothedSemitones.getCurrentValue();
    const float currentCents = smoothedCents.getCurrentValue();
    const float pitchRatio =
        std::pow(2.0f, (currentSemitones + currentCents * 0.01f) / 12.0f);
    const float safePitchRatio = juce::jlimit(0.25f, 4.0f, pitchRatio);

    const int fifoLen = fifoBufferSize;

    // 1. Write input to ring buffer
    for (int i = 0; i < numSamples; ++i) {
      for (int ch = 0; ch < bufferChannels; ++ch) {
        inputRingBuffer.setSample(ch, (inputWritePos + i) % fifoLen,
                                  buffer.getSample(ch, i));
      }
    }
    inputWritePos = (inputWritePos + numSamples) % fifoLen;
    inputAvailable += numSamples;

    // 2. Process FFT frames while we have enough input
    while (inputAvailable >= fftSize) {
      processFFTFrame(bufferChannels, safePitchRatio);

      inputReadPos = (inputReadPos + hopSize) % fifoLen;
      inputAvailable -= hopSize;
      outputWritePos = (outputWritePos + hopSize) % fifoLen;
      outputAvailable += hopSize;
    }

    // 3. Read output from ring buffer
    for (int i = 0; i < numSamples; ++i) {
      for (int ch = 0; ch < bufferChannels; ++ch) {
        if (outputAvailable > 0) {
          const int idx = (outputReadPos + i) % fifoLen;
          const float val = outputRingBuffer.getSample(ch, idx);
          outputRingBuffer.setSample(ch, idx, 0.0f);  // Clear for next OLA
          buffer.setSample(ch, i, val);
        } else {
          buffer.setSample(ch, i, 0.0f);  // Latency fill with silence
        }
      }
    }

    if (outputAvailable >= numSamples) {
      outputReadPos = (outputReadPos + numSamples) % fifoLen;
      outputAvailable -= numSamples;
    }
  }

  /**
   * @brief Process a single FFT frame for Phase Vocoder
   */
  void processFFTFrame(int bufferChannels, float pitchRatio) {
    const int fifoLen = fifoBufferSize;
    const float twoPi = juce::MathConstants<float>::twoPi;

    for (int ch = 0; ch < bufferChannels; ++ch) {
      // Safety check for channel bounds
      if (ch >= static_cast<int>(lastInputPhase.size())) continue;

      // 1. Gather and window input
      for (int i = 0; i < fftSize; ++i) {
        const int idx = (inputReadPos + i) % fifoLen;
        windowedInput[static_cast<size_t>(i)] =
            inputRingBuffer.getSample(ch, idx) *
            windowFunction[static_cast<size_t>(i)];
      }

      // 2. Prepare FFT workspace
      std::fill(fftWorkspace.begin(), fftWorkspace.end(), 0.0f);
      std::copy(windowedInput.begin(), windowedInput.end(),
                fftWorkspace.begin());

      // 3. Forward FFT
      fft->performRealOnlyForwardTransform(fftWorkspace.data());

      // 4. Analysis: Extract magnitude and phase, calculate true frequency
      std::fill(newMagnitudes.begin(), newMagnitudes.end(), 0.0f);
      std::fill(newPhases.begin(), newPhases.end(), 0.0f);

      for (int k = 0; k < numBins; ++k) {
        const size_t kIdx = static_cast<size_t>(k);
        const float re = fftWorkspace[2 * k];
        const float im = fftWorkspace[2 * k + 1];

        const float mag = std::sqrt(re * re + im * im);
        float phase = std::atan2(im, re);

        // Phase difference from last frame
        float phaseDiff = phase - lastInputPhase[static_cast<size_t>(ch)][kIdx];
        lastInputPhase[static_cast<size_t>(ch)][kIdx] = phase;

        // Expected phase increment for this bin
        const float expectedPhaseInc = twoPi * static_cast<float>(k) *
                                       static_cast<float>(hopSize) /
                                       static_cast<float>(fftSize);

        // Phase deviation (heterodyne)
        phaseDiff -= expectedPhaseInc;

        // Wrap to [-pi, pi]
        while (phaseDiff > juce::MathConstants<float>::pi) phaseDiff -= twoPi;
        while (phaseDiff < -juce::MathConstants<float>::pi) phaseDiff += twoPi;

        // True frequency deviation
        const float trueFreqDev = phaseDiff * static_cast<float>(fftSize) /
                                  (twoPi * static_cast<float>(hopSize));

        // 5. Pitch shift: map to new bin
        const float newBinFloat = static_cast<float>(k) * pitchRatio;
        const int newBin = static_cast<int>(std::floor(newBinFloat));

        if (newBin >= 0 && newBin < numBins) {
          const size_t newBinIdx = static_cast<size_t>(newBin);

          // Accumulate magnitude
          newMagnitudes[newBinIdx] += mag;

          // Calculate new phase with phase locking
          const float newFreqDev = trueFreqDev * pitchRatio;
          const float newExpectedPhaseInc = twoPi * static_cast<float>(newBin) *
                                            static_cast<float>(hopSize) /
                                            static_cast<float>(fftSize);
          const float newPhaseInc =
              newExpectedPhaseInc + newFreqDev * twoPi *
                                        static_cast<float>(hopSize) /
                                        static_cast<float>(fftSize);

          accumulatedPhase[static_cast<size_t>(ch)][newBinIdx] += newPhaseInc;
          newPhases[newBinIdx] =
              accumulatedPhase[static_cast<size_t>(ch)][newBinIdx];
        }
      }

      // 6. Rebuild complex spectrum
      std::fill(fftWorkspace.begin(), fftWorkspace.end(), 0.0f);
      for (int k = 0; k < numBins; ++k) {
        const size_t kIdx = static_cast<size_t>(k);
        const float mag = newMagnitudes[kIdx];
        const float phase = newPhases[kIdx];
        fftWorkspace[2 * k] = mag * std::cos(phase);
        fftWorkspace[2 * k + 1] = mag * std::sin(phase);
      }

      // 7. Inverse FFT
      fft->performRealOnlyInverseTransform(fftWorkspace.data());

      // 8. Overlap-Add to output buffer
      // Hanning with 75% overlap sums to 1.5, so scale by 2/3
      const float overlapScale = 2.0f / 3.0f;

      for (int i = 0; i < fftSize; ++i) {
        const int outIdx = (outputWritePos + i) % fifoLen;
        const float current = outputRingBuffer.getSample(ch, outIdx);
        const float newVal =
            current + fftWorkspace[static_cast<size_t>(i)] *
                          windowFunction[static_cast<size_t>(i)] * overlapScale;
        outputRingBuffer.setSample(ch, outIdx, newVal);
      }
    }
  }
};

}  // namespace VirtualLoopStationEffects