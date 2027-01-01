#pragma once

#include <JuceHeader.h>

#include <array>
#include <atomic>
#include <memory>
#include <vector>

#include "../BaseEffect.h"

namespace VirtualLoopStationEffects {

/**
 * @brief Classic channel vocoder (filter-bank type).
 *
 * The mic input acts as the MODULATOR; a selected loop track acts as the
 * CARRIER. Each channel owns a bank of N band-pass filters (analysis +
 * synthesis) and a BallisticsFilter envelope follower per band. The per-band
 * carrier is multiplied by the modulator's envelope and summed back to
 * produce the vocoded output.
 *
 * Parameters (APVTS IDs):
 *   - VoCoderCarrierTrack : enum {TRACK1..TRACK5}
 *   - VoCoderBands        : int 8..32
 *   - VoCoderFormant      : float 0.5..2.0 (filter freq multiplier)
 *   - VoCoderAttack       : float 1..100 ms
 *   - VoCoderRelease      : float 5..500 ms
 *   - VoCoderMix          : float 0..1 (equal-power dry/wet)
 */
class VoCoderEffect : public BaseEffect {
 public:
  enum ParamIndex {
    CarrierTrack = 0,
    Bands,
    Formant,
    Attack,
    Release,
    Mix,
    NumParams
  };

  static constexpr int kMinBands = 8;
  static constexpr int kMaxBands = 32;
  static constexpr int kNumTracks = 5;

  explicit VoCoderEffect(juce::AudioProcessorValueTreeState& apvts);
  ~VoCoderEffect() override;

  void prepareToPlay(double sampleRate, int samplesPerBlock,
                     int numChannels) override;
  void processBlock(juce::AudioBuffer<float>& buffer) override;
  void process(juce::AudioBuffer<float>& audio,
               const VirtualLooper::ProcessContext& ctx) override;
  void reset() override;

  void setParameterValue(int paramIndex, float normalizedValue) override;
  float getParameterValue(int paramIndex) const override;

  // Called by EffectsProcessor once per block to hand over the latest
  // audio for each loop track. Safe to call from the audio thread.
  void setTrackAudioBuffer(int trackIndex,
                           const juce::AudioBuffer<float>& trackBuffer);

  // Supply a full CarrierView (buffer, loopLengthInSamples, playPosition,
  // isPlaying) for a carrier track (H14).
  void setCarrierView(int trackIndex, const VirtualLooper::CarrierView& view);

  // True when the selected carrier track is stopped, empty, or self-selected.
  bool isCarrierStopped() const noexcept {
    return carrierStoppedFlag.load(std::memory_order_relaxed);
  }

  void processTrackBlock(
      const juce::AudioBuffer<float>& /*fullLoopBuffer*/,
      juce::AudioBuffer<float>& /*outputBuffer*/, int /*numSamples*/,
      int /*trackPlayPosition*/, int /*loopLengthInSamples*/,
      double /*samplesPerBeat*/,
      const juce::AudioPlayHead::CurrentPositionInfo& /*posInfo*/) override {}
  void updateTempo(double /*bpm*/, double /*sampleRateIn*/,
                   int /*loopLength*/) override {}

 private:
  void parameterChanged(const juce::String& parameterID,
                        float newValue) override;
  void updateLocalValuesFromAPVTS();
  void rebuildFilterCoefficients();
  void updateEnvelopeTimes();
  static float softLimit(float x) noexcept;

  // ---- APVTS parameter pointers ----

  // ---- Cached/target values (set from message or audio thread) ----
  int carrierTrackValue = 0;      // 0..4 (TRACK1..TRACK5)
  int bandsValue = 16;            // 8..32
  float formantValue = 1.0f;      // 0.5..2.0
  float attackMsValue = 5.0f;     // 1..100 ms
  float releaseMsValue = 50.0f;   // 5..500 ms
  float mixValue = 1.0f;          // 0..1

  int currentBands = 16;          // number of bands currently allocated
  float currentFormant = 1.0f;    // formant applied to currently built coeffs

  // ---- Smoothed values ----
  juce::LinearSmoothedValue<float> smoothedMix;
  juce::LinearSmoothedValue<float> smoothedFormant;

  // ---- DSP state ----
  double sampleRate = 44100.0;
  int numChannels = 2;
  int maxBlockSize = 0;

  // Per-channel, per-band filters & envelope followers.
  // Outer index: channel. Inner index: band (size == kMaxBands; only the
  // first currentBands are used).
  using FilterPtr = std::unique_ptr<juce::dsp::IIR::Filter<float>>;
  using EnvPtr = std::unique_ptr<juce::dsp::BallisticsFilter<float>>;
  std::vector<std::vector<FilterPtr>> modulatorFilters;
  std::vector<std::vector<FilterPtr>> carrierFilters;
  std::vector<std::vector<EnvPtr>> envelopeFollowers;

  // Pre-emphasis (one per channel) for boosting consonants on the modulator.
  std::vector<FilterPtr> preEmphasis;

  // Pre-allocated work buffers (no allocation in processBlock).
  juce::AudioBuffer<float> dryBuffer;
  juce::AudioBuffer<float> carrierWorkBuffer;

  // Track audio buffers & CarrierViews provided by EffectsProcessor (zero-copy).
  std::array<const juce::AudioBuffer<float>*, kNumTracks> trackBufferPtrs{};
  std::array<bool, kNumTracks> trackBufferReady{};
  std::array<int, kNumTracks> trackReadPosition{};  // legacy fallback rolling pos
  std::array<VirtualLooper::CarrierView, kNumTracks> carrierViews{};
  std::array<bool, kNumTracks> hasCarrierView{};
  int ownerTrackIndex = -1;
  std::atomic<bool> carrierStoppedFlag{true};

  // Small RNG for subtle sibilance injection.
  juce::Random noiseRng;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VoCoderEffect)
};

}  // namespace VirtualLoopStationEffects
