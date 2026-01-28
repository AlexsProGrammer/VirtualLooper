#pragma once

#include <JuceHeader.h>

#include "../BaseEffect.h"

namespace VirtualLoopStationEffects {

/**
 * @brief Slow Gear Effect (Auto-Swell).
 * Creates a volume swell effect by detecting note onsets and fading in
 * the signal over a configurable time, similar to the Boss SG-1.
 *
 * @parameters
 * - Sensitivity: Trigger threshold (0-100, maps to -60 to 0 dB)
 * - RiseTime: Duration of the volume swell (0-100, maps to 10ms-2s)
 * - Curve: Shape of swell (0=Linear, 1=Log, 2=Exp)
 * - DryWet: Dry/Wet mix (0-1)
 */
class SlowGearEffect : public BaseEffect {
 public:
  // Curve shape options
  enum class CurveType { Linear = 0, Logarithmic = 1, Exponential = 2 };

  SlowGearEffect(juce::AudioProcessorValueTreeState& apvts)
      : BaseEffect(apvts) {
    // Store parameter pointers for lock-free access
    sensitivityParam =
        processorState.getRawParameterValue("SlowGearSensitivity");
    riseTimeParam = processorState.getRawParameterValue("SlowGearRiseTime");
    curveParam = processorState.getRawParameterValue("SlowGearCurve");
    dryWetParam = processorState.getRawParameterValue("SlowGearDryWet");

    // Initialize cached values
    updateLocalValues();

    // Register parameter listeners
    processorState.addParameterListener("SlowGearSensitivity", this);
    processorState.addParameterListener("SlowGearRiseTime", this);
    processorState.addParameterListener("SlowGearCurve", this);
    processorState.addParameterListener("SlowGearDryWet", this);

    juce::Logger::writeToLog("SlowGearEffect initialized");
  }

  ~SlowGearEffect() override = default;

  void prepareToPlay(double sampleRateIn, int samplesPerBlock,
                     int numChannelsIn) override {
    sampleRate = sampleRateIn;
    numChannels = numChannelsIn;

    juce::Logger::writeToLog("SlowGearEffect::prepareToPlay - sampleRate: " +
                             juce::String(sampleRate) +
                             ", channels: " + juce::String(numChannels));

    // Prepare the ballistics filter for envelope detection
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32>(samplesPerBlock);
    spec.numChannels = static_cast<juce::uint32>(numChannels);

    envelopeFollower.prepare(spec);
    envelopeFollower.setAttackTime(
        1.0f);  // Very fast attack to detect transients
    envelopeFollower.setReleaseTime(
        20.0f);  // Fast release for accurate tracking

    // Setup gain smoother (10ms smoothing time)
    gainSmoother.reset(sampleRate, 0.01);
    gainSmoother.setCurrentAndTargetValue(0.0f);

    // Setup dry/wet smoother
    dryWetSmoother.reset(sampleRate, 0.02);
    dryWetSmoother.setCurrentAndTargetValue(dryWetMixValue);

    // Calculate derived values
    updateThreshold();
    updateRiseTime();

    // Reset state
    reset();
  }

  void processBlock(juce::AudioBuffer<float>& buffer) override {
    const int numSamples = buffer.getNumSamples();
    const int channels = juce::jmin(buffer.getNumChannels(), numChannels);

    if (channels == 0 || numSamples == 0) return;

    // Make a copy of the input for dry/wet mixing
    juce::AudioBuffer<float> dryBuffer;
    dryBuffer.makeCopyOf(buffer);

    // Update smoothed dry/wet target
    dryWetSmoother.setTargetValue(dryWetMixValue);

    // Process sample-by-sample for accurate trigger detection
    for (int sample = 0; sample < numSamples; ++sample) {
      // Get envelope from first channel (mono sidechain for simplicity)
      float inputSample = buffer.getSample(0, sample);

      // Denormal protection
      inputSample += 1e-15f;

      // Get smoothed envelope using ballistics filter
      float envelope = envelopeFollower.processSample(0, std::abs(inputSample));

      // State machine logic
      processStateMachine(envelope);

      // Throttled Debug Logging (approx once per second at 44.1k)
      if (debugCounter++ > 44100) {
        debugCounter = 0;
        juce::Logger::writeToLog(
            "SlowGear Debug - Env: " +
            juce::String(juce::Decibels::gainToDecibels(envelope), 1) + "dB" +
            " | Thr: " +
            juce::String(juce::Decibels::gainToDecibels(triggerThreshold), 1) +
            "dB" + " | State: " +
            (currentState == State::Idle
                 ? "Idle"
                 : (currentState == State::Attack ? "Attack" : "Sustain")) +
            " | Gain: " + juce::String(gainSmoother.getTargetValue(), 2));
      }

      // Get the smoothed gain value
      float currentGain = gainSmoother.getNextValue();

      // Apply gain to all channels
      for (int ch = 0; ch < channels; ++ch) {
        float wetSample = buffer.getSample(ch, sample) * currentGain;
        buffer.setSample(ch, sample, wetSample);
      }
    }

    // Apply dry/wet mix
    for (int sample = 0; sample < numSamples; ++sample) {
      float mix = dryWetSmoother.getNextValue();
      float dryMix = 1.0f - mix;

      for (int ch = 0; ch < channels; ++ch) {
        float wetSample = buffer.getSample(ch, sample);
        float drySample = dryBuffer.getSample(ch, sample);
        buffer.setSample(ch, sample, drySample * dryMix + wetSample * mix);
      }
    }
  }

  void reset() override {
    currentState = State::Idle;
    rampPosition = 0.0f;
    gainSmoother.setCurrentAndTargetValue(0.0f);
    envelopeFollower.reset();

    juce::Logger::writeToLog("SlowGearEffect::reset");
  }

  void setParameterValue(int paramIndex, float normalizedValue) override {
    juce::Logger::writeToLog("SlowGearEffect::setParameterValue - Index: " +
                             juce::String(paramIndex) +
                             ", Value: " + juce::String(normalizedValue));

    switch (paramIndex) {
      case 0:  // Sensitivity: 0-100
        sensitivity = static_cast<int>(normalizedValue * 100.0f);
        updateThreshold();
        break;
      case 1:  // RiseTime: 0-100
        riseTime = static_cast<int>(normalizedValue * 100.0f);
        updateRiseTime();
        break;
      case 2:  // Curve: 0, 1, 2
        curveType = static_cast<CurveType>(
            static_cast<int>(normalizedValue * 2.0f + 0.5f));
        break;
      case 3:  // DryWet: 0.0-1.0
        dryWetMixValue = normalizedValue;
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
        return static_cast<float>(sensitivity) / 100.0f;
      case 1:
        return static_cast<float>(riseTime) / 100.0f;
      case 2:
        return static_cast<float>(static_cast<int>(curveType)) / 2.0f;
      case 3:
        return dryWetMixValue;
      default:
        return 0.0f;
    }
  }

  void processTrackBlock(
      const juce::AudioBuffer<float>& inputBuffer,
      juce::AudioBuffer<float>& outputBuffer, int numSamples,
      int trackPlayPosition, int loopLengthInSamples, double samplesPerBeat,
      const juce::AudioPlayHead::CurrentPositionInfo& posInfo) override {}

  void updateTempo(double bpm, double sampleRate, int loopLength) override {}

 private:
  enum class State { Idle, Attack, Sustain };

  void parameterChanged(const juce::String& parameterID,
                        float newValue) override {
    juce::Logger::writeToLog(
        "SlowGearEffect::parameterChanged - ID: " + parameterID +
        ", Value: " + juce::String(newValue));

    if (parameterID == "SlowGearSensitivity") {
      sensitivity = static_cast<int>(newValue);
      updateThreshold();
    } else if (parameterID == "SlowGearRiseTime") {
      riseTime = static_cast<int>(newValue);
      updateRiseTime();
    } else if (parameterID == "SlowGearCurve") {
      curveType = static_cast<CurveType>(static_cast<int>(newValue));
    } else if (parameterID == "SlowGearDryWet") {
      dryWetMixValue = newValue;
    }
  }

  void updateLocalValues() {
    if (sensitivityParam) sensitivity = static_cast<int>(*sensitivityParam);
    if (riseTimeParam) riseTime = static_cast<int>(*riseTimeParam);
    if (curveParam)
      curveType = static_cast<CurveType>(static_cast<int>(*curveParam));
    if (dryWetParam) dryWetMixValue = *dryWetParam;

    updateThreshold();
    updateRiseTime();
  }

  void updateThreshold() {
    // Map sensitivity (0-100) to threshold in linear amplitude
    // Adjusted range:
    // 0   = -3dB  (Very low sensitivity, needs loud signal)
    // 50  = -25dB (Medium)
    // 100 = -48dB (High sensitivity, triggers on quiet signals)
    float normalizedSensitivity = static_cast<float>(sensitivity) / 100.0f;
    float dbThreshold = juce::jmap(normalizedSensitivity, -3.0f, -48.0f);
    triggerThreshold = juce::Decibels::decibelsToGain(dbThreshold);

    // Hysteresis: reset at 50% of threshold (-6dB lower)
    releaseThreshold = triggerThreshold * 0.5f;
  }

  // Debug helper
  int debugCounter = 0;

  void updateRiseTime() {
    // Map rise time (0-100) to duration in samples
    // 0 = fast (10ms), 100 = slow (2000ms)
    // Use logarithmic mapping for better control at lower values
    float normalizedValue = static_cast<float>(riseTime) / 100.0f;

    // Logarithmic mapping: 10ms to 2000ms
    float minMs = 10.0f;
    float maxMs = 2000.0f;
    float logMin = std::log10(minMs);
    float logMax = std::log10(maxMs);
    float riseDurationMs =
        std::pow(10.0f, logMin + normalizedValue * (logMax - logMin));

    riseTimeSamples = static_cast<int>((riseDurationMs / 1000.0f) * sampleRate);
    riseTimeSamples = juce::jmax(1, riseTimeSamples);

    // Calculate increment per sample
    rampIncrement = 1.0f / static_cast<float>(riseTimeSamples);
  }

  void processStateMachine(float envelope) {
    switch (currentState) {
      case State::Idle:
        // Wait for signal to exceed threshold (trigger condition)
        if (envelope > triggerThreshold) {
          currentState = State::Attack;
          rampPosition = 0.0f;
          gainSmoother.setTargetValue(0.0f);  // Start from silence
        }
        break;

      case State::Attack:
        // Increment ramp position
        rampPosition += rampIncrement;

        // Check if signal dropped below release threshold (abort swell)
        if (envelope < releaseThreshold) {
          currentState = State::Idle;
          gainSmoother.setTargetValue(0.0f);
          rampPosition = 0.0f;
          break;
        }

        // Apply curve shape and update gain target
        {
          float targetGain = applyCurve(rampPosition);
          gainSmoother.setTargetValue(targetGain);
        }

        // Transition to Sustain when ramp complete
        if (rampPosition >= 1.0f) {
          rampPosition = 1.0f;
          currentState = State::Sustain;
          gainSmoother.setTargetValue(1.0f);
        }
        break;

      case State::Sustain:
        // Hold at full volume until signal drops
        if (envelope < releaseThreshold) {
          currentState = State::Idle;
          gainSmoother.setTargetValue(0.0f);
          rampPosition = 0.0f;
        }
        break;
    }
  }

  float applyCurve(float position) {
    // Clamp position to valid range
    position = juce::jlimit(0.0f, 1.0f, position);

    switch (curveType) {
      case CurveType::Linear:
        return position;

      case CurveType::Logarithmic:
        // Log curve: faster initial rise, then slows
        // Using a natural-sounding convex curve
        return 1.0f - std::pow(1.0f - position, 2.0f);

      case CurveType::Exponential:
        // Exp curve: slow initial rise, faster at end
        return std::pow(position, 2.0f);

      default:
        return position;
    }
  }

  // Parameter pointers
  std::atomic<float>* sensitivityParam = nullptr;
  std::atomic<float>* riseTimeParam = nullptr;
  std::atomic<float>* curveParam = nullptr;
  std::atomic<float>* dryWetParam = nullptr;

  // Parameter values
  double sampleRate = 44100.0;
  int numChannels = 2;
  int sensitivity = 50;  // 0-100
  int riseTime = 50;     // 0-100
  CurveType curveType = CurveType::Logarithmic;
  float dryWetMixValue = 1.0f;  // 0.0-1.0

  // DSP components
  juce::dsp::BallisticsFilter<float> envelopeFollower;
  juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> gainSmoother;
  juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> dryWetSmoother;

  // State machine
  State currentState = State::Idle;
  float rampPosition = 0.0f;
  float rampIncrement = 0.0001f;

  // Threshold values
  float triggerThreshold = 0.01f;   // Linear amplitude threshold for trigger
  float releaseThreshold = 0.005f;  // Lower threshold for release (hysteresis)
  int riseTimeSamples = 44100;      // Rise time in samples

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SlowGearEffect)
};

}  // namespace VirtualLoopStationEffects