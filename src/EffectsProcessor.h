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

 private:
  juce::AudioProcessorValueTreeState& apvts;
  double currentSampleRate;
  int currentBlockSize;
  int numChannels;
  bool isTrackProcessor =
      false;  // Flag to indicate if this processor is dedicated to a track

 public:
  void setTrackMode(bool isTrack) { isTrackProcessor = isTrack; }

  enum class EffectId : size_t {
    GranDelay = 0,
    LoFi,
    Reverb,
    Filter,
    Dynamics,
    EQ,
    VocalDist,
    Distortion,
    G2B,
    SlowGear,
    Transpose,
    PitchBend,
    Tremolo,
    Slicer,
    Delay,
    PanningDelay,
    Chorus,
    Radio,
    Electric,
    Robot,
    Warp,
    VoCoder,
    BeatRepeat,
    BeatShift,
    VinylFlick,
    Count
  };

  static constexpr size_t kNumEffects = static_cast<size_t>(EffectId::Count);
  static const std::array<const char*, kNumEffects>& getEffectNameTable();
  static int findEffectIndex(const juce::String& effectName);

  // Lock-free atomic flags indexed by EffectId (H18/H19).
  // Written on the message thread, read on the audio callback thread without
  // locks or allocations.
  std::array<std::atomic<bool>, kNumEffects> effectEnabled{};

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

  // Associated track
  // LoopTrack* associatedTrack = nullptr;
  // int trackIndex = -1;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectsProcessor)
};