#pragma once

#include <JuceHeader.h>

#include <array>
#include <cmath>
#include <random>

#include "../BaseEffect.h"

namespace VirtualLoopStationEffects {

/**
 * @brief Granular Delay Effect.
 * Combines a circular delay line with granular synthesis. Extracts short audio
 * segments (grains) from the delay buffer with individual envelopes for smooth
 * playback. Creates textures ranging from stuttering repeats to lush,
 * cloud-like effects.
 *
 * Based on professional granular synthesis principles:
 * - Pre-allocated grain pool for real-time safety
 * - Hanning window for click-free grain playback
 * - Linear interpolation for smooth buffer reading
 * - Parameter smoothing to prevent zipper noise
 * - Soft-clip feedback to prevent runaway
 *
 * @parameters (UI-exposed)
 * - Time: Sets the spacing/interval between grain repetitions (0-100)
 * - Feedback: Determines the duration of each grain (0-100)
 * - E.Level: Controls the dry/wet mix (0.0-1.0)
 */
class GranularDelayEffect : public BaseEffect {
 public:
  //==========================================================================
  // Constants
  //==========================================================================
  static constexpr int MAX_GRAINS = 64;
  static constexpr int WINDOW_LUT_SIZE = 1024;
  static constexpr float MAX_DELAY_SECONDS = 5.0f;
  static constexpr float MIN_GRAIN_MS = 10.0f;
  static constexpr float MAX_GRAIN_MS = 500.0f;
  static constexpr float MIN_INTERVAL_MS = 10.0f;
  static constexpr float MAX_INTERVAL_MS = 500.0f;
  static constexpr float MAX_SPRAY_MS = 200.0f;
  static constexpr float MAX_FEEDBACK = 0.95f;  // Prevent runaway

  //==========================================================================
  // Grain Structure
  //==========================================================================
  struct Grain {
    bool active = false;
    float position = 0.0f;   // Current playback position (0.0 to lengthSamples)
    float increment = 1.0f;  // Playback speed (1.0 = normal pitch)
    int startSample = 0;     // Read offset in circular buffer
    int lengthSamples = 0;   // Total length of this grain in samples
    float invLengthSamples =
        0.0f;  // Pre-calculated 1.0f / lengthSamples for fast windowing
    float amplitude = 1.0f;  // Gain for this grain

    void reset() {
      active = false;
      position = 0.0f;
      increment = 1.0f;
      startSample = 0;
      lengthSamples = 0;
      invLengthSamples = 0.0f;
      amplitude = 1.0f;
    }
  };

  //==========================================================================
  // Constructor / Destructor
  //==========================================================================
  GranularDelayEffect(juce::AudioProcessorValueTreeState& apvts)
      : BaseEffect(apvts), rng(std::random_device{}()) {
    // Store parameter pointers
    timeParam = processorState.getRawParameterValue("GranularDelayTime");
    feedbackParam =
        processorState.getRawParameterValue("GranularDelayFeedback");
    effectLevelParam =
        processorState.getRawParameterValue("GranularDelayEffectLevel");

    // Initialize cached values
    updateLocalValues();

    // Pre-calculate Hanning window LUT
    for (int i = 0; i < WINDOW_LUT_SIZE; ++i) {
      float phase =
          static_cast<float>(i) / static_cast<float>(WINDOW_LUT_SIZE - 1);
      windowLUT[i] =
          0.5f *
          (1.0f - std::cos(2.0f * juce::MathConstants<float>::pi * phase));
    }

    // Initialize grain pool
    for (auto& grain : grainPool) {
      grain.reset();
    }

    // Register parameter listeners
    processorState.addParameterListener("GranularDelayTime", this);
    processorState.addParameterListener("GranularDelayFeedback", this);
    processorState.addParameterListener("GranularDelayEffectLevel", this);

    juce::Logger::writeToLog("GranularDelayEffect initialized with " +
                             juce::String(MAX_GRAINS) + " grain pool");
  }

  ~GranularDelayEffect() override = default;

  //==========================================================================
  // Audio Processing
  //==========================================================================
  void prepareToPlay(double sampleRateIn, int samplesPerBlock,
                     int numChannelsIn) override {
    sampleRate = sampleRateIn;
    numChannels = numChannelsIn;

    juce::Logger::writeToLog(
        "GranularDelayEffect::prepareToPlay - sampleRate: " +
        juce::String(sampleRate) + ", channels: " + juce::String(numChannels));

    // Calculate buffer size (5 seconds)
    maxDelaySamples = static_cast<int>(sampleRate * MAX_DELAY_SECONDS);

    // Initialize circular delay buffer
    delayBuffer.setSize(numChannels, maxDelaySamples);
    delayBuffer.clear();

    writePosition = 0;
    samplesSinceLastSpawn = 0;

    // Update derived parameters from current values
    updateGrainParameters();

    // Setup smoothed values
    mixSmoothed.reset(sampleRate, 0.05);  // 50ms smoothing
    mixSmoothed.setCurrentAndTargetValue(effectLevelValue);

    feedbackSmoothed.reset(sampleRate, 0.05);
    feedbackSmoothed.setCurrentAndTargetValue(feedbackLevel);

    // Reset all grains
    reset();
  }

  void processBlock(juce::AudioBuffer<float>& buffer) override {
    const int numSamples = buffer.getNumSamples();
    const int bufferChannels = juce::jmin(buffer.getNumChannels(), numChannels);

    // Update smoothed parameter targets
    mixSmoothed.setTargetValue(effectLevelValue);
    feedbackSmoothed.setTargetValue(feedbackLevel);

    // Make a copy of the input for dry/wet mixing
    juce::AudioBuffer<float> dryBuffer(bufferChannels, numSamples);
    for (int ch = 0; ch < bufferChannels; ++ch) {
      dryBuffer.copyFrom(ch, 0, buffer, ch, 0, numSamples);
    }

    // Clear output for wet signal accumulation
    buffer.clear();

    // Process sample by sample
    for (int sample = 0; sample < numSamples; ++sample) {
      // Get smoothed parameter values for this sample
      const float currentMix = mixSmoothed.getNextValue();
      const float currentFeedback = feedbackSmoothed.getNextValue();

      // ====== GRAIN SPAWNING ======
      samplesSinceLastSpawn++;
      if (samplesSinceLastSpawn >= grainIntervalSamples) {
        spawnGrain();
        samplesSinceLastSpawn = 0;
      }

      // ====== PROCESS ALL CHANNELS ======
      for (int ch = 0; ch < bufferChannels; ++ch) {
        const float inputSample = dryBuffer.getSample(ch, sample);
        float grainOutput = 0.0f;

        // ====== SUM ALL ACTIVE GRAINS ======
        for (auto& grain : grainPool) {
          if (grain.active) {
            grainOutput += processGrain(grain, ch);
          }
        }

        // ====== NORMALIZE OVERLAPPING GRAINS ======
        // Prevent amplitude explosion when many grains overlap
        int activeCount = countActiveGrains();
        if (activeCount > 4) {
          grainOutput *= 4.0f / static_cast<float>(activeCount);
        }

        // ====== WRITE TO DELAY BUFFER WITH FEEDBACK ======
        float feedbackSample = inputSample + (grainOutput * currentFeedback);
        // Soft-clip to prevent runaway feedback
        feedbackSample = std::tanh(feedbackSample);
        delayBuffer.setSample(ch, writePosition, feedbackSample);

        // ====== DRY/WET MIX ======
        float output =
            (inputSample * (1.0f - currentMix)) + (grainOutput * currentMix);
        buffer.setSample(ch, sample, output);
      }

      // ====== ADVANCE WRITE POSITION ======
      writePosition++;
      if (writePosition >= maxDelaySamples) {
        writePosition = 0;
      }
    }
  }

  void reset() override {
    delayBuffer.clear();

    for (auto& grain : grainPool) {
      grain.reset();
    }

    writePosition = 0;
    samplesSinceLastSpawn = 0;
  }

  //==========================================================================
  // Parameter Interface
  //==========================================================================
  void setParameterValue(int paramIndex, float normalizedValue) override {
    juce::Logger::writeToLog(
        "GranularDelayEffect::setParameterValue - Index: " +
        juce::String(paramIndex) + ", Value: " + juce::String(normalizedValue));

    switch (paramIndex) {
      case 0:  // Time parameter (grain interval)
        timeValue = static_cast<int>(normalizedValue * 100.0f);
        updateGrainParameters();
        break;

      case 1:  // Feedback parameter (grain size)
        feedbackValue = static_cast<int>(normalizedValue * 100.0f);
        updateGrainParameters();
        break;

      case 2:  // Effect Level parameter (mix)
        effectLevelValue = normalizedValue;
        break;

      default:
        juce::Logger::writeToLog("WARNING: Unknown parameter index: " +
                                 juce::String(paramIndex));
        return;
    }
  }

  float getParameterValue(int paramIndex) const override {
    switch (paramIndex) {
      case 0:
        return static_cast<float>(timeValue) / 100.0f;
      case 1:
        return static_cast<float>(feedbackValue) / 100.0f;
      case 2:
        return effectLevelValue;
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
  // Parameter Listener
  //==========================================================================
  void parameterChanged(const juce::String& parameterID,
                        float newValue) override {
    if (parameterID == "GranularDelayTime") {
      timeValue = static_cast<int>(newValue);
      updateGrainParameters();
    } else if (parameterID == "GranularDelayFeedback") {
      feedbackValue = static_cast<int>(newValue);
      updateGrainParameters();
    } else if (parameterID == "GranularDelayEffectLevel") {
      effectLevelValue = newValue;
    }
  }

  //==========================================================================
  // Internal Methods
  //==========================================================================
  void updateLocalValues() {
    if (timeParam) timeValue = static_cast<int>(*timeParam);
    if (feedbackParam) feedbackValue = static_cast<int>(*feedbackParam);
    if (effectLevelParam) effectLevelValue = *effectLevelParam;

    updateGrainParameters();
  }

  void updateGrainParameters() {
    // Time parameter controls grain interval (spacing/density)
    // Lower time = faster/denser grains, Higher time = slower/sparser
    float intervalMs = juce::jmap(static_cast<float>(timeValue), 0.0f, 100.0f,
                                  MIN_INTERVAL_MS, MAX_INTERVAL_MS);
    grainIntervalSamples =
        juce::jmax(1, static_cast<int>((intervalMs / 1000.0f) * sampleRate));

    // Feedback parameter controls grain size (duration)
    // Higher feedback = longer grains (smoother), Lower = shorter (choppier)
    float sizeMs = juce::jmap(static_cast<float>(feedbackValue), 0.0f, 100.0f,
                              MIN_GRAIN_MS, MAX_GRAIN_MS);
    grainSizeSamples =
        juce::jmax(1, static_cast<int>((sizeMs / 1000.0f) * sampleRate));

    // Calculate internal feedback level (derived from feedback param with
    // safety limit) Use a portion of the feedback for actual audio feedback
    feedbackLevel = (static_cast<float>(feedbackValue) / 100.0f) * MAX_FEEDBACK;

    // Calculate delay time from grain interval (grains read from past)
    delayTimeSamples =
        grainIntervalSamples * 2;  // 2x interval gives natural spacing

    // Calculate spray (randomization) from time parameter
    // More time = less randomization, less time = more randomization for
    // density
    float sprayMs = juce::jmap(static_cast<float>(100 - timeValue), 0.0f,
                               100.0f, 0.0f, MAX_SPRAY_MS);
    spraySamples = static_cast<int>((sprayMs / 1000.0f) * sampleRate);
  }

  void spawnGrain() {
    // Find an inactive grain slot
    Grain* newGrain = nullptr;
    for (auto& grain : grainPool) {
      if (!grain.active) {
        newGrain = &grain;
        break;
      }
    }

    if (newGrain == nullptr) {
      // All grains active - find oldest (highest position ratio)
      float maxProgress = -1.0f;
      for (auto& grain : grainPool) {
        float progress = grain.position * grain.invLengthSamples;
        if (progress > maxProgress) {
          maxProgress = progress;
          newGrain = &grain;
        }
      }
    }

    if (newGrain == nullptr) return;

    // Reset and configure the grain
    newGrain->active = true;
    newGrain->position = 0.0f;
    newGrain->increment = 1.0f;  // Normal pitch
    newGrain->lengthSamples = grainSizeSamples;
    newGrain->invLengthSamples =
        (grainSizeSamples > 0) ? (1.0f / static_cast<float>(grainSizeSamples))
                               : 0.0f;
    newGrain->amplitude = 1.0f;

    // Calculate read position with spray (jitter)
    int jitter = 0;
    if (spraySamples > 0) {
      std::uniform_int_distribution<int> dist(-spraySamples / 2,
                                              spraySamples / 2);
      jitter = dist(rng);
    }

    // Calculate start sample in circular buffer
    // Must be behind write position to read past audio
    int minOffset = grainSizeSamples + 64;  // Safety margin
    int baseOffset = juce::jmax(minOffset, delayTimeSamples);
    int startOffset = baseOffset + jitter;

    newGrain->startSample = writePosition - startOffset;
    while (newGrain->startSample < 0) {
      newGrain->startSample += maxDelaySamples;
    }
  }

  float processGrain(Grain& grain, int channel) {
    if (!grain.active || grain.lengthSamples <= 0) {
      return 0.0f;
    }

    // Calculate read position in circular buffer
    float readPos = static_cast<float>(grain.startSample) + grain.position;

    // Wrap around circular buffer
    while (readPos >= static_cast<float>(maxDelaySamples)) {
      readPos -= static_cast<float>(maxDelaySamples);
    }
    while (readPos < 0.0f) {
      readPos += static_cast<float>(maxDelaySamples);
    }

    // Linear interpolation for smooth reading
    float sample = readInterpolated(channel, readPos);

    // Apply Hanning window using LUT
    float normalizedPos = grain.position * grain.invLengthSamples;
    float window = getWindowValue(normalizedPos);

    // Advance grain position
    grain.position += grain.increment;

    // Deactivate if grain is complete
    if (grain.position >= static_cast<float>(grain.lengthSamples)) {
      grain.active = false;
    }

    return sample * window * grain.amplitude;
  }

  float readInterpolated(int channel, float readPos) {
    int indexA = static_cast<int>(readPos);
    int indexB = (indexA + 1) % maxDelaySamples;
    float frac = readPos - static_cast<float>(indexA);

    indexA = indexA % maxDelaySamples;
    if (indexA < 0) indexA += maxDelaySamples;

    const float* bufferData = delayBuffer.getReadPointer(channel);
    return bufferData[indexA] * (1.0f - frac) + bufferData[indexB] * frac;
  }

  float getWindowValue(float normalizedPos) {
    // Clamp to valid range
    normalizedPos = juce::jlimit(0.0f, 1.0f, normalizedPos);

    // LUT lookup with linear interpolation
    float lutPos = normalizedPos * static_cast<float>(WINDOW_LUT_SIZE - 1);
    int indexA = static_cast<int>(lutPos);
    int indexB = juce::jmin(indexA + 1, WINDOW_LUT_SIZE - 1);
    float frac = lutPos - static_cast<float>(indexA);

    return windowLUT[indexA] * (1.0f - frac) + windowLUT[indexB] * frac;
  }

  int countActiveGrains() const {
    int count = 0;
    for (const auto& grain : grainPool) {
      if (grain.active) count++;
    }
    return count;
  }

  //==========================================================================
  // Member Variables
  //==========================================================================

  // Parameter pointers
  std::atomic<float>* timeParam = nullptr;
  std::atomic<float>* feedbackParam = nullptr;
  std::atomic<float>* effectLevelParam = nullptr;

  // UI parameter values (0-100 or 0-1)
  int timeValue = 50;
  int feedbackValue = 70;
  float effectLevelValue = 0.5f;

  // Derived DSP parameters
  int grainIntervalSamples = 4410;  // Interval between grain spawns
  int grainSizeSamples = 4410;      // Duration of each grain
  int delayTimeSamples = 8820;      // Base delay time
  int spraySamples = 0;             // Position jitter
  float feedbackLevel = 0.5f;       // Actual feedback level (0-0.95)

  // Smoothed values for parameter changes
  juce::SmoothedValue<float> mixSmoothed;
  juce::SmoothedValue<float> feedbackSmoothed;

  // Audio state
  double sampleRate = 44100.0;
  int numChannels = 2;
  int maxDelaySamples = 220500;  // 5 seconds at 44.1kHz
  int writePosition = 0;
  int samplesSinceLastSpawn = 0;

  // Circular delay buffer
  juce::AudioBuffer<float> delayBuffer;

  // Pre-allocated grain pool (real-time safe)
  std::array<Grain, MAX_GRAINS> grainPool;

  // Pre-calculated Hanning window LUT
  std::array<float, WINDOW_LUT_SIZE> windowLUT;

  // Random number generator for spray
  std::mt19937 rng;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GranularDelayEffect)
};

}  // namespace VirtualLoopStationEffects