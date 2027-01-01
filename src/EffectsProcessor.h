/*
  ==============================================================================

    EffectsProcessor.h
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Handles effects processing for input and track channels

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <array>
#include <atomic>
#include <memory>
#include <string>

#include "Effects/ParameterBank.h"
#include "Effects/ProcessContext.h"
#include "UI/MenuStateManager.h"

// Forward declare the LoopTrack class
class LoopTrack;

// Forward declare the effect classes
class BaseEffect;
namespace VirtualLoopStationEffects {
class GranularDelayEffect;
class LoFiEffect;
class ReverbEffect;
class FilterEffect;
class DynamicsEffect;
class EQEffect;
class VocalDistortionEffect;
class DistortionEffect;
class G2BEffect;
class SlowGearEffect;
class TransposeEffect;
class PitchBendEffect;
class TremoloEffect;
class SlicerEffect;
class DelayEffect;
class PanningDelayEffect;
class ChorusEffect;
class RadioEffect;
class ElectricEffect;
class RobotEffect;
class WarpEffect;
class VoCoderEffect;
}  // namespace VirtualLoopStationEffects

namespace VirtualLoopStationTrackEffects {
class BeatRepeatEffect;
class BeatShiftEffect;
class VinylFlickEffect;
}  // namespace VirtualLoopStationTrackEffects

/**
 * @brief Processor class that handles audio effects in a processing chain
 */
class EffectsProcessor {
 public:
  EffectsProcessor(juce::AudioProcessorValueTreeState& apvts);
  ~EffectsProcessor();

  // Add static member for distortion
  static float currentDriveAmount;

  // Add static distortion function
  static float staticDistortionFunction(float input);

  // Add instance method for distortion
  float distortionFunction(float input, float driveAmount);

  //==============================================================================
  // Main processing methods
  void prepareToPlay(int samplesPerBlockExpected, double sampleRate);
  void process(juce::AudioBuffer<float>& buffer);
  void process(juce::AudioBuffer<float>& buffer,
               const VirtualLooper::ProcessContext& ctx);
  void releaseResources();

  //==============================================================================
  // Effect control methods
  void enableNamedEffect(const juce::String& effectName, bool enable);
  bool isNamedEffectEnabled(const juce::String& effectName) const;

  // Add methods for handling named effect parameters
  void setNamedEffectParameter(const juce::String& effectName, int paramIndex,
                               float value);
  float getNamedEffectParameter(const juce::String& effectName,
                                int paramIndex) const;

  // Initialize parameters from MenuStateManager defaults
  void initializeDefaultParameters(MenuStateManager* menuManager);

  // This method will now orchestrate track effect processing
  void processTrackEffects(
      int trackIndex,
      const juce::AudioBuffer<float>&
          fullLoopBuffer,  // The full original audio
      juce::AudioBuffer<float>&
          outputBuffer,  // Buffer to write processed audio to
      int numSamples,
      int trackPlayPosition,  // Current position in the full loop
      int loopLengthInSamples, double samplesPerBeat,
      const juce::AudioPlayHead::CurrentPositionInfo&
          posInfo);  // Real-time timing info

  // Method to notify effects of tempo/loop changes
  void updateTrackTempo(int trackIndex, double bpm, double sampleRate,
                        int loopLength);

  //==============================================================================
  // XML state saving/loading
  void saveToXml(juce::XmlElement* xml) const;
  void loadFromXml(const juce::XmlElement* xml);

  // Get a list of available effect names
  juce::StringArray getAvailableEffectNames() const;

  // Method to set track audio buffers
  void setTrackAudioBuffers(std::array<juce::AudioBuffer<float>*, 5> buffers);

  // Supply per-track CarrierViews for VoCoder (H14)
  void setCarrierViews(
      std::array<VirtualLooper::CarrierView, VirtualLooper::kMaxTracks> views);

 private:
  juce::AudioProcessorValueTreeState& apvts;
  VirtualLooper::ParameterBank paramBank;
  void bindAllParameterBanks() noexcept;
  double currentSampleRate;
  int currentBlockSize;
  int numChannels;
  bool isTrackProcessor =
      false;  // Flag to indicate if this processor is dedicated to a track

 public:
  void setTrackMode(bool isTrack) { isTrackProcessor = isTrack; }

  // EffectId aliases the canonical VirtualLooper::EffectId enum.
  using EffectId = VirtualLooper::EffectId;

  static constexpr size_t kNumEffects = VirtualLooper::kNumEffects;
  static const std::array<const char*, kNumEffects>& getEffectNameTable();
  static int findEffectIndex(const juce::String& effectName);

  // Per-processor ParameterBank storing real values (H9/C9).
  VirtualLooper::ParameterBank& getParameterBank() noexcept {
    return paramBank;
  }
  const VirtualLooper::ParameterBank& getParameterBank() const noexcept {
    return paramBank;
  }

  // Resolve an owned effect instance by index (replaces if/else chains).
  BaseEffect* getEffectByIndex(size_t index) const noexcept;
  BaseEffect* getEffectById(EffectId id) const noexcept {
    return getEffectByIndex(static_cast<size_t>(id));
  }

  // Lock-free atomic flags indexed by EffectId (H18/H19).
  // Written on the message thread, read on the audio callback thread without
  // locks or allocations.
  std::array<std::atomic<bool>, kNumEffects> effectEnabled{};

  // Set when an effect transitions from disabled -> enabled so its internal
  // state is reset on the audio thread before its first block (M17).
  std::array<std::atomic<bool>, kNumEffects> effectNeedsReset{};

  bool isEffectEnabled(EffectId id) const noexcept {
    return effectEnabled[static_cast<size_t>(id)].load(
        std::memory_order_relaxed);
  }

  // Modern effects
  std::unique_ptr<VirtualLoopStationEffects::GranularDelayEffect>
      granularDelayEffect;
  std::unique_ptr<VirtualLoopStationEffects::LoFiEffect> loFiEffect;
  std::unique_ptr<VirtualLoopStationEffects::ReverbEffect> reverbEffect;
  std::unique_ptr<VirtualLoopStationEffects::DynamicsEffect> dynamicsEffect;
  std::unique_ptr<VirtualLoopStationEffects::EQEffect> eqEffect;
  std::unique_ptr<VirtualLoopStationEffects::VocalDistortionEffect>
      vocalDistortionEffect;
  std::unique_ptr<VirtualLoopStationEffects::DistortionEffect> distortionEffect;
  std::unique_ptr<VirtualLoopStationEffects::FilterEffect> filterEffect;
  std::unique_ptr<VirtualLoopStationEffects::G2BEffect> g2bEffect;
  std::unique_ptr<VirtualLoopStationEffects::SlowGearEffect> slowGearEffect;
  std::unique_ptr<VirtualLoopStationEffects::TransposeEffect> transposeEffect;
  std::unique_ptr<VirtualLoopStationEffects::PitchBendEffect> pitchBendEffect;
  std::unique_ptr<VirtualLoopStationEffects::SlicerEffect> slicerEffect;
  std::unique_ptr<VirtualLoopStationEffects::TremoloEffect> tremoloEffect;
  std::unique_ptr<VirtualLoopStationEffects::DelayEffect> delayEffect;
  std::unique_ptr<VirtualLoopStationEffects::PanningDelayEffect>
      panningDelayEffect;
  std::unique_ptr<VirtualLoopStationEffects::ChorusEffect> chorusEffect;
  std::unique_ptr<VirtualLoopStationEffects::RadioEffect> radioEffect;
  std::unique_ptr<VirtualLoopStationEffects::ElectricEffect> electricEffect;
  std::unique_ptr<VirtualLoopStationEffects::RobotEffect> robotEffect;
  std::unique_ptr<VirtualLoopStationEffects::WarpEffect> warpEffect;
  std::unique_ptr<VirtualLoopStationEffects::VoCoderEffect> vocoderEffect;

  // Track-specific effects
  std::unique_ptr<VirtualLoopStationTrackEffects::BeatRepeatEffect>
      trackBeatRepeatEffect;
  std::unique_ptr<VirtualLoopStationTrackEffects::BeatShiftEffect>
      beatShiftEffect;
  std::unique_ptr<VirtualLoopStationTrackEffects::VinylFlickEffect>
      vinylFlickEffect;

  // Track audio buffers for vocoder effect
  std::array<juce::AudioBuffer<float>*, 5> trackAudioBuffers{nullptr};
  std::array<VirtualLooper::CarrierView, VirtualLooper::kMaxTracks>
      carrierViews{};

  // Associated track
  // LoopTrack* associatedTrack = nullptr;
  // int trackIndex = -1;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectsProcessor)
};