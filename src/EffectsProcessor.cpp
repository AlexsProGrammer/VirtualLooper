/*
  ==============================================================================

    EffectsProcessor.cpp
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Implementation of the effects processor

  ==============================================================================
*/

#include "EffectsProcessor.h"
// Include effect headers
#include "Effects/Input/ChorusEffect.h"
#include "Effects/Input/DelayEffect.h"
#include "Effects/Input/DistortionEffect.h"
#include "Effects/Input/DynamicsEffect.h"
#include "Effects/Input/EQEffect.h"
#include "Effects/Input/ElectricEffect.h"
#include "Effects/Input/FilterEffect.h"
#include "Effects/Input/G2BEffect.h"
#include "Effects/Input/GranularDelayEffect.h"
#include "Effects/Input/LoFiEffect.h"
#include "Effects/Input/PanningDelayEffect.h"
#include "Effects/Input/PitchBendEffect.h"
#include "Effects/Input/RadioEffect.h"
#include "Effects/Input/ReverbEffect.h"
#include "Effects/Input/RobotEffect.h"
#include "Effects/Input/SlicerEffect.h"
#include "Effects/Input/SlowGearEffect.h"
#include "Effects/Input/TransposeEffect.h"
#include "Effects/Input/TremoloEffect.h"
#include "Effects/Input/VoCoderEffect.h"
#include "Effects/Input/VocalDistortionEffect.h"
#include "Effects/Input/WarpEffect.h"

// Track Effects headers
#include "Effects/Track/BeatRepeatEffect.h"
#include "Effects/Track/BeatShiftEffect.h"
#include "Effects/Track/VinylFlickEffect.h"
#include "LoopTrack.h"  // Include LoopTrack header for track effects

// Initialize the static member for distortion
float EffectsProcessor::currentDriveAmount = 2.0f;

// Static distortion function that can be used as a function pointer
float EffectsProcessor::staticDistortionFunction(float input) {
  return std::tanh(input * currentDriveAmount) / std::tanh(currentDriveAmount);
}

// Instance method for distortion
float EffectsProcessor::distortionFunction(float input, float driveAmount) {
  return std::tanh(input * driveAmount) / std::tanh(driveAmount);
}

const std::array<const char*, EffectsProcessor::kNumEffects>&
EffectsProcessor::getEffectNameTable() {
  return VirtualLooper::EffectSpecRegistry::getEffectNameTable();
}

int EffectsProcessor::findEffectIndex(const juce::String& effectName) {
  return VirtualLooper::EffectSpecRegistry::findEffectIndex(effectName);
}

BaseEffect* EffectsProcessor::getEffectByIndex(size_t index) const noexcept {
  switch (static_cast<EffectId>(index)) {
    case EffectId::GranDelay:    return granularDelayEffect.get();
    case EffectId::LoFi:         return loFiEffect.get();
    case EffectId::Reverb:       return reverbEffect.get();
    case EffectId::Filter:       return filterEffect.get();
    case EffectId::Dynamics:     return dynamicsEffect.get();
    case EffectId::EQ:           return eqEffect.get();
    case EffectId::VocalDist:    return vocalDistortionEffect.get();
    case EffectId::Distortion:   return distortionEffect.get();
    case EffectId::G2B:          return g2bEffect.get();
    case EffectId::SlowGear:     return slowGearEffect.get();
    case EffectId::Transpose:    return transposeEffect.get();
    case EffectId::PitchBend:    return pitchBendEffect.get();
    case EffectId::Tremolo:      return tremoloEffect.get();
    case EffectId::Slicer:       return slicerEffect.get();
    case EffectId::Delay:        return delayEffect.get();
    case EffectId::PanningDelay: return panningDelayEffect.get();
    case EffectId::Chorus:       return chorusEffect.get();
    case EffectId::Radio:        return radioEffect.get();
    case EffectId::Electric:     return electricEffect.get();
    case EffectId::Robot:        return robotEffect.get();
    case EffectId::Warp:         return warpEffect.get();
    case EffectId::VoCoder:      return vocoderEffect.get();
    case EffectId::BeatRepeat:   return trackBeatRepeatEffect.get();
    case EffectId::BeatShift:    return beatShiftEffect.get();
    case EffectId::VinylFlick:   return vinylFlickEffect.get();
    case EffectId::Count:
    default:                     return nullptr;
  }
}

void EffectsProcessor::bindAllParameterBanks() noexcept {
  for (size_t i = 0; i < kNumEffects; ++i) {
    if (auto* fx = getEffectByIndex(i)) {
      fx->bindParameterBank(&paramBank, static_cast<EffectId>(i));
    }
  }
}

//==============================================================================
EffectsProcessor::EffectsProcessor(juce::AudioProcessorValueTreeState& apvtsRef)
    : apvts(apvtsRef),
      currentSampleRate(44100.0),
      currentBlockSize(512),
      numChannels(2) {
  // Initialize atomic effect enablement flags
  for (auto& flag : effectEnabled) {
    flag.store(false, std::memory_order_relaxed);
  }

  // Create new effect instances - with additional error checking
  try {
    granularDelayEffect =
        std::make_unique<VirtualLoopStationEffects::GranularDelayEffect>(apvts);
    juce::Logger::writeToLog("Granular delay effect created");
  } catch (std::exception& e) {
    juce::Logger::writeToLog("ERROR creating Granular delay effect: " +
                             juce::String(e.what()));
    granularDelayEffect = nullptr;
  }

  try {
    loFiEffect = std::make_unique<VirtualLoopStationEffects::LoFiEffect>(apvts);
    juce::Logger::writeToLog("LoFi effect created");
  } catch (std::exception& e) {
    juce::Logger::writeToLog("ERROR creating LoFi effect: " +
                             juce::String(e.what()));
    loFiEffect = nullptr;
  }

  try {
    dynamicsEffect =
        std::make_unique<VirtualLoopStationEffects::DynamicsEffect>(apvts);
    juce::Logger::writeToLog("Dynamics effect created");
  } catch (std::exception& e) {
    juce::Logger::writeToLog("ERROR creating Dynamics effect: " +
                             juce::String(e.what()));
    dynamicsEffect = nullptr;
  }

  try {
    eqEffect = std::make_unique<VirtualLoopStationEffects::EQEffect>(apvts);
    juce::Logger::writeToLog("EQ effect created");
  } catch (std::exception& e) {
    juce::Logger::writeToLog("ERROR creating EQ effect: " +
                             juce::String(e.what()));
    eqEffect = nullptr;
  }

  try {
    vocalDistortionEffect =
        std::make_unique<VirtualLoopStationEffects::VocalDistortionEffect>(
            apvts);
    juce::Logger::writeToLog("Vocal distortion effect created");
  } catch (std::exception& e) {
    juce::Logger::writeToLog("ERROR creating Vocal distortion effect: " +
                             juce::String(e.what()));
    vocalDistortionEffect = nullptr;
  }

  // Add Distortion effect creation
  try {
    distortionEffect =
        std::make_unique<VirtualLoopStationEffects::DistortionEffect>(apvts);
    juce::Logger::writeToLog("Distortion effect created");
  } catch (std::exception& e) {
    juce::Logger::writeToLog("ERROR creating Distortion effect: " +
                             juce::String(e.what()));
    distortionEffect = nullptr;
  }

  try {
    reverbEffect =
        std::make_unique<VirtualLoopStationEffects::ReverbEffect>(apvts);
    juce::Logger::writeToLog("Reverb effect created");
  } catch (std::exception& e) {
    juce::Logger::writeToLog("ERROR creating Reverb effect: " +
                             juce::String(e.what()));
    reverbEffect = nullptr;
  }

  try {
    filterEffect =
        std::make_unique<VirtualLoopStationEffects::FilterEffect>(apvts);
    juce::Logger::writeToLog("Filter effect created");
  } catch (std::exception& e) {
    juce::Logger::writeToLog("ERROR creating Filter effect: " +
                             juce::String(e.what()));
    filterEffect = nullptr;
  }

  try {
    g2bEffect = std::make_unique<VirtualLoopStationEffects::G2BEffect>(apvts);
    juce::Logger::writeToLog("G2B effect created");
  } catch (std::exception& e) {
    juce::Logger::writeToLog("ERROR creating G2B effect: " +
                             juce::String(e.what()));
    g2bEffect = nullptr;
  }

  // Add SlowGear effect creation
  try {
    slowGearEffect =
        std::make_unique<VirtualLoopStationEffects::SlowGearEffect>(apvts);
    juce::Logger::writeToLog("SlowGear effect created");
  } catch (std::exception& e) {
    juce::Logger::writeToLog("ERROR creating SlowGear effect: " +
                             juce::String(e.what()));
    slowGearEffect = nullptr;
  }

  // Add Transpose effect creation
  try {
    transposeEffect =
        std::make_unique<VirtualLoopStationEffects::TransposeEffect>(apvts);
    juce::Logger::writeToLog("Transpose effect created");
  } catch (std::exception& e) {
    juce::Logger::writeToLog("ERROR creating Transpose effect: " +
                             juce::String(e.what()));
    transposeEffect = nullptr;
  }

  // Add PitchBend effect creation
  try {
    pitchBendEffect =
        std::make_unique<VirtualLoopStationEffects::PitchBendEffect>(apvts);
    juce::Logger::writeToLog("PitchBend effect created");
  } catch (std::exception& e) {
    juce::Logger::writeToLog("ERROR creating PitchBend effect: " +
                             juce::String(e.what()));
    pitchBendEffect = nullptr;
  }

  // Add Tremolo effect creation
  try {
    tremoloEffect =
        std::make_unique<VirtualLoopStationEffects::TremoloEffect>(apvts);
    juce::Logger::writeToLog("Tremolo effect created");
  } catch (std::exception& e) {
    juce::Logger::writeToLog("ERROR creating Tremolo effect: " +
                             juce::String(e.what()));
    tremoloEffect = nullptr;
  }

  // Add Slicer effect creation
  try {
    slicerEffect =
        std::make_unique<VirtualLoopStationEffects::SlicerEffect>(apvts);
    juce::Logger::writeToLog("Slicer effect created");
  } catch (std::exception& e) {
    juce::Logger::writeToLog("ERROR creating Slicer effect: " +
                             juce::String(e.what()));
    slicerEffect = nullptr;
  }

  // Add Delay effect creation
  try {
    delayEffect =
        std::make_unique<VirtualLoopStationEffects::DelayEffect>(apvts);
    juce::Logger::writeToLog("Delay effect created");
  } catch (std::exception& e) {
    juce::Logger::writeToLog("ERROR creating Delay effect: " +
                             juce::String(e.what()));
    delayEffect = nullptr;
  }

  // Add PanningDelay effect creation
  try {
    panningDelayEffect =
        std::make_unique<VirtualLoopStationEffects::PanningDelayEffect>(apvts);
    juce::Logger::writeToLog("PanningDelay effect created");
  } catch (std::exception& e) {
    juce::Logger::writeToLog("ERROR creating PanningDelay effect: " +
                             juce::String(e.what()));
    panningDelayEffect = nullptr;
  }

  // Create Chorus effect
  try {
    chorusEffect =
        std::make_unique<VirtualLoopStationEffects::ChorusEffect>(apvts);
    juce::Logger::writeToLog("Chorus effect created");
  } catch (std::exception& e) {
    juce::Logger::writeToLog("ERROR creating Chorus effect: " +
                             juce::String(e.what()));
    chorusEffect = nullptr;
  }

  // Create Radio effect
  try {
    radioEffect =
        std::make_unique<VirtualLoopStationEffects::RadioEffect>(apvts);
    juce::Logger::writeToLog("Radio effect created");
  } catch (std::exception& e) {
    juce::Logger::writeToLog("ERROR creating Radio effect: " +
                             juce::String(e.what()));
    radioEffect = nullptr;
  }

  // Add Electric effect creation
  try {
    electricEffect =
        std::make_unique<VirtualLoopStationEffects::ElectricEffect>(apvts);
    juce::Logger::writeToLog("Electric effect created");
  } catch (std::exception& e) {
    juce::Logger::writeToLog("ERROR creating Electric effect: " +
                             juce::String(e.what()));
    electricEffect = nullptr;
  }

  // Add Robot effect creation
  try {
    robotEffect =
        std::make_unique<VirtualLoopStationEffects::RobotEffect>(apvts);
    juce::Logger::writeToLog("Robot effect created");
  } catch (std::exception& e) {
    juce::Logger::writeToLog("ERROR creating Robot effect: " +
                             juce::String(e.what()));
    robotEffect = nullptr;
  }

  // Create Warp effect
  try {
    warpEffect = std::make_unique<VirtualLoopStationEffects::WarpEffect>(apvts);
    juce::Logger::writeToLog("Warp effect created");
  } catch (std::exception& e) {
    juce::Logger::writeToLog("ERROR creating Warp effect: " +
                             juce::String(e.what()));
    warpEffect = nullptr;
  }

  // VoCoder Effect
  try {
    vocoderEffect =
        std::make_unique<VirtualLoopStationEffects::VoCoderEffect>(apvts);
    juce::Logger::writeToLog("VoCoder effect created");
  } catch (std::exception& e) {
    juce::Logger::writeToLog("ERROR creating VoCoder effect: " +
                             juce::String(e.what()));
    vocoderEffect = nullptr;
  }

  // Track effects
  // BeatRepeat Effect
  try {
    trackBeatRepeatEffect =
        std::make_unique<VirtualLoopStationTrackEffects::BeatRepeatEffect>(
            apvts);
    juce::Logger::writeToLog("Beat Repeat effect created");
  } catch (std::exception& e) {
    juce::Logger::writeToLog("ERROR creating Beat Repeat effect: " +
                             juce::String(e.what()));
    trackBeatRepeatEffect = nullptr;
  }

  // BeatShift Effect
  try {
    beatShiftEffect =
        std::make_unique<VirtualLoopStationTrackEffects::BeatShiftEffect>(
            apvts);
    juce::Logger::writeToLog("Beat Shift effect created");
  } catch (std::exception& e) {
    juce::Logger::writeToLog("ERROR creating Beat Shift effect: " +
                             juce::String(e.what()));
    beatShiftEffect = nullptr;
  }

  // VinylFlick Effect
  try {
    vinylFlickEffect =
        std::make_unique<VirtualLoopStationTrackEffects::VinylFlickEffect>(
            apvts);
    juce::Logger::writeToLog("Vinyl Flick effect created");
  } catch (std::exception& e) {
    juce::Logger::writeToLog("ERROR creating Vinyl Flick effect: " +
                             juce::String(e.what()));
    vinylFlickEffect = nullptr;
  }

  // Apply defaults from assets/effects.json and bind isolated ParameterBank
  // to every owned effect instance (H9/C9/H17).
  paramBank.applyDefaults();
  bindAllParameterBanks();

  // Log successful initialization
  juce::Logger::writeToLog("EffectsProcessor initialized successfully");
}

EffectsProcessor::~EffectsProcessor() { releaseResources(); }

//==============================================================================
void EffectsProcessor::prepareToPlay(int samplesPerBlockExpected,
                                     double sampleRate) {
  currentSampleRate = sampleRate;
  currentBlockSize = samplesPerBlockExpected;
  numChannels = 2;

  // Prepare new effect instances
  if (granularDelayEffect != nullptr)
    granularDelayEffect->prepareToPlay(sampleRate, samplesPerBlockExpected,
                                       numChannels);

  if (loFiEffect != nullptr)
    loFiEffect->prepareToPlay(sampleRate, samplesPerBlockExpected, numChannels);

  if (dynamicsEffect != nullptr)
    dynamicsEffect->prepareToPlay(sampleRate, samplesPerBlockExpected,
                                  numChannels);

  if (eqEffect != nullptr)
    eqEffect->prepareToPlay(sampleRate, samplesPerBlockExpected, numChannels);

  if (vocalDistortionEffect != nullptr)
    vocalDistortionEffect->prepareToPlay(sampleRate, samplesPerBlockExpected,
                                         numChannels);

  if (distortionEffect != nullptr)  // Add this block
    distortionEffect->prepareToPlay(sampleRate, samplesPerBlockExpected,
                                    numChannels);

  if (reverbEffect != nullptr)
    reverbEffect->prepareToPlay(sampleRate, samplesPerBlockExpected,
                                numChannels);

  if (filterEffect != nullptr)
    filterEffect->prepareToPlay(sampleRate, samplesPerBlockExpected,
                                numChannels);

  if (g2bEffect != nullptr)
    g2bEffect->prepareToPlay(sampleRate, samplesPerBlockExpected, numChannels);

  if (slowGearEffect != nullptr)
    slowGearEffect->prepareToPlay(sampleRate, samplesPerBlockExpected,
                                  numChannels);

  if (transposeEffect != nullptr)
    transposeEffect->prepareToPlay(sampleRate, samplesPerBlockExpected,
                                   numChannels);

  if (pitchBendEffect != nullptr)
    pitchBendEffect->prepareToPlay(sampleRate, samplesPerBlockExpected,
                                   numChannels);

  if (tremoloEffect != nullptr)
    tremoloEffect->prepareToPlay(sampleRate, samplesPerBlockExpected,
                                 numChannels);

  if (slicerEffect != nullptr)
    slicerEffect->prepareToPlay(sampleRate, samplesPerBlockExpected,
                                numChannels);

  if (delayEffect != nullptr)  // Add this block
    delayEffect->prepareToPlay(sampleRate, samplesPerBlockExpected,
                               numChannels);

  if (panningDelayEffect != nullptr)  // Add this block
    panningDelayEffect->prepareToPlay(sampleRate, samplesPerBlockExpected,
                                      numChannels);

  if (chorusEffect != nullptr)
    chorusEffect->prepareToPlay(sampleRate, samplesPerBlockExpected,
                                numChannels);

  if (radioEffect != nullptr)
    radioEffect->prepareToPlay(sampleRate, samplesPerBlockExpected,
                               numChannels);

  if (electricEffect != nullptr)
    electricEffect->prepareToPlay(sampleRate, samplesPerBlockExpected,
                                  numChannels);

  if (robotEffect != nullptr)
    robotEffect->prepareToPlay(sampleRate, samplesPerBlockExpected,
                               numChannels);

  if (warpEffect != nullptr)
    warpEffect->prepareToPlay(sampleRate, samplesPerBlockExpected, numChannels);

  if (vocoderEffect != nullptr)
    vocoderEffect->prepareToPlay(sampleRate, samplesPerBlockExpected,
                                 numChannels);

  // Track effects
  if (trackBeatRepeatEffect != nullptr)
    trackBeatRepeatEffect->prepareToPlay(sampleRate, samplesPerBlockExpected,
                                         numChannels);

  if (beatShiftEffect != nullptr)
    beatShiftEffect->prepareToPlay(sampleRate, samplesPerBlockExpected,
                                   numChannels);

  if (vinylFlickEffect != nullptr)
    vinylFlickEffect->prepareToPlay(sampleRate, samplesPerBlockExpected,
                                    numChannels);
}

void EffectsProcessor::process(juce::AudioBuffer<float>& buffer) {
  VirtualLooper::ProcessContext ctx;
  ctx.sampleRate = currentSampleRate;
  ctx.samplesPerBeat = currentSampleRate * 0.5;  // 120 BPM fallback
  ctx.carriers = carrierViews;
  process(buffer, ctx);
}

void EffectsProcessor::process(juce::AudioBuffer<float>& buffer,
                               const VirtualLooper::ProcessContext& ctx) {
  auto runIfEnabled = [&](EffectId id, BaseEffect* fx) {
    if (fx == nullptr) return;
    const auto idx = static_cast<size_t>(id);
    if (!effectEnabled[idx].load(std::memory_order_relaxed)) return;
    if (effectNeedsReset[idx].exchange(false, std::memory_order_acq_rel)) {
      fx->reset();
    }
    fx->process(buffer, ctx);
  };

  // Lock-free, allocation-free processing using atomic flags (H18/H19).
  runIfEnabled(EffectId::GranDelay, granularDelayEffect.get());
  runIfEnabled(EffectId::LoFi, loFiEffect.get());
  runIfEnabled(EffectId::Dynamics, dynamicsEffect.get());
  runIfEnabled(EffectId::EQ, eqEffect.get());
  runIfEnabled(EffectId::VocalDist, vocalDistortionEffect.get());
  runIfEnabled(EffectId::Distortion, distortionEffect.get());
  runIfEnabled(EffectId::Reverb, reverbEffect.get());
  runIfEnabled(EffectId::Filter, filterEffect.get());
  runIfEnabled(EffectId::G2B, g2bEffect.get());
  runIfEnabled(EffectId::SlowGear, slowGearEffect.get());
  runIfEnabled(EffectId::Transpose, transposeEffect.get());
  runIfEnabled(EffectId::PitchBend, pitchBendEffect.get());
  runIfEnabled(EffectId::Tremolo, tremoloEffect.get());

  // Slicer Effect: in track mode, Slicer is handled in processTrackEffects
  // for loop synchronization, so we only process here if NOT in track mode.
  if (!isTrackProcessor) {
    runIfEnabled(EffectId::Slicer, slicerEffect.get());
  }

  runIfEnabled(EffectId::Delay, delayEffect.get());
  runIfEnabled(EffectId::PanningDelay, panningDelayEffect.get());
  runIfEnabled(EffectId::Chorus, chorusEffect.get());
  runIfEnabled(EffectId::Radio, radioEffect.get());
  runIfEnabled(EffectId::Electric, electricEffect.get());
  runIfEnabled(EffectId::Robot, robotEffect.get());
  runIfEnabled(EffectId::Warp, warpEffect.get());

  // Special handling for VoCoder effect - pass track audio buffers when
  // callers haven't supplied CarrierViews via ProcessContext.
  if (isEffectEnabled(EffectId::VoCoder) && vocoderEffect != nullptr) {
    for (int i = 0; i < 5; ++i) {
      const auto idx = static_cast<std::size_t>(i);
      if (trackAudioBuffers[idx] != nullptr) {
        vocoderEffect->setTrackAudioBuffer(i, *trackAudioBuffers[idx]);
      }
    }
    runIfEnabled(EffectId::VoCoder, vocoderEffect.get());
  }
}

//==============================================================================
// Process Track Effects (Chained in-place via ProcessContext — H10, H11, H12)
void EffectsProcessor::processTrackEffects(
    int trackIndex,
    const juce::AudioBuffer<float>& fullLoopBuffer,  // Pre-rendered loop view
    juce::AudioBuffer<float>& outputBuffer,  // Segment to process (read/write)
    int /*numSamples*/, int trackPlayPosition, int loopLengthInSamples,
    double samplesPerBeat,
    const juce::AudioPlayHead::CurrentPositionInfo& posInfo) {
  VirtualLooper::ProcessContext ctx;
  ctx.sampleRate = currentSampleRate;
  ctx.samplesPerBeat = samplesPerBeat;
  ctx.beatPosition = posInfo.ppqPosition;
  ctx.loopLengthInSamples = loopLengthInSamples;
  ctx.loopPosition = trackPlayPosition;
  ctx.preRenderedLoop = &fullLoopBuffer;
  ctx.trackIndex = trackIndex;
  ctx.carriers = carrierViews;

  auto runTimingEffect = [&](EffectId id, BaseEffect* fx) {
    if (fx == nullptr) return;
    const auto idx = static_cast<size_t>(id);
    if (!effectEnabled[idx].load(std::memory_order_relaxed)) return;
    if (effectNeedsReset[idx].exchange(false, std::memory_order_acq_rel)) {
      fx->reset();
    }
    fx->process(outputBuffer, ctx);
  };

  // BeatShift MUST run first in the chain so "Future" lookahead can read
  // ctx.preRenderedLoop cleanly; all subsequent effects operate strictly on
  // the incoming outputBuffer (H10/H11).
  runTimingEffect(EffectId::BeatShift, beatShiftEffect.get());
  runTimingEffect(EffectId::BeatRepeat, trackBeatRepeatEffect.get());
  runTimingEffect(EffectId::VinylFlick, vinylFlickEffect.get());
  runTimingEffect(EffectId::Slicer, slicerEffect.get());
}

//==============================================================================
// Update Tempo for Track Effects
void EffectsProcessor::updateTrackTempo(int trackIndex, double bpm,
                                        double sampleRate, int loopLength) {
  juce::Logger::writeToLog(
      "EffectsProcessor::updateTrackTempo (Track " + juce::String(trackIndex) +
      ") - BPM: " + juce::String(bpm) + ", Rate: " + juce::String(sampleRate) +
      ", LoopLen: " + juce::String(loopLength));

  // Guard against invalid loop length or Input FX (Track -1) which shouldn't
  // have track effects
  if (loopLength <= 0 || trackIndex < 0) {
    return;
  }

  // Pass the update to relevant effects
  if (trackBeatRepeatEffect) {
    trackBeatRepeatEffect->updateTempo(bpm, sampleRate, loopLength);
  }
  if (beatShiftEffect) {
    beatShiftEffect->updateTempo(bpm, sampleRate, loopLength);
  }
  if (vinylFlickEffect) {
    vinylFlickEffect->updateTempo(bpm, sampleRate, loopLength);
  }
  // Update other track effects...

  // Also update input effects if trackIndex is -1 (or handle separately)
  // no use case currently
  // if (trackIndex == -1) {
  //      if (granularDelayEffect) granularDelayEffect->updateTempo(bpm,
  //      sampleRate, loopLength); if (loFiEffect) loFiEffect->updateTempo(bpm,
  //      sampleRate, loopLength); if (reverbEffect)
  //      reverbEffect->updateTempo(bpm, sampleRate, loopLength); if
  //      (filterEffect) filterEffect->updateTempo(bpm, sampleRate, loopLength);
  //      if (dynamicsEffect) dynamicsEffect->updateTempo(bpm, sampleRate,
  //      loopLength); if (eqEffect) eqEffect->updateTempo(bpm, sampleRate,
  //      loopLength); if (vocalDistortionEffect)
  //      vocalDistortionEffect->updateTempo(bpm, sampleRate, loopLength); if
  //      (distortionEffect) distortionEffect->updateTempo(bpm, sampleRate,
  //      loopLength); if (g2bEffect) g2bEffect->updateTempo(bpm, sampleRate,
  //      loopLength); if (slowGearEffect) slowGearEffect->updateTempo(bpm,
  //      sampleRate, loopLength); if (transposeEffect)
  //      transposeEffect->updateTempo(bpm, sampleRate, loopLength); if
  //      (pitchBendEffect) pitchBendEffect->updateTempo(bpm, sampleRate,
  //      loopLength); if (tremoloEffect) tremoloEffect->updateTempo(bpm,
  //      sampleRate, loopLength); if (slicerEffect)
  //      slicerEffect->updateTempo(bpm, sampleRate, loopLength); if
  //      (delayEffect) delayEffect->updateTempo(bpm, sampleRate, loopLength);
  //      if (panningDelayEffect) panningDelayEffect->updateTempo(bpm,
  //      sampleRate, loopLength); if (chorusEffect)
  //      chorusEffect->updateTempo(bpm, sampleRate, loopLength); if
  //      (radioEffect) radioEffect->updateTempo(bpm, sampleRate, loopLength);
  //      if (electricEffect) electricEffect->updateTempo(bpm, sampleRate,
  //      loopLength); if (robotEffect) robotEffect->updateTempo(bpm,
  //      sampleRate, loopLength); if (warpEffect) warpEffect->updateTempo(bpm,
  //      sampleRate, loopLength); if (vocoderEffect)
  //      vocoderEffect->updateTempo(bpm, sampleRate, loopLength);
  // }
}

//==============================================================================

void EffectsProcessor::releaseResources() {
  // Release new effect resources
  if (granularDelayEffect != nullptr) granularDelayEffect->reset();

  if (loFiEffect != nullptr) loFiEffect->reset();

  if (dynamicsEffect != nullptr) dynamicsEffect->reset();

  if (eqEffect != nullptr) eqEffect->reset();

  if (vocalDistortionEffect != nullptr) vocalDistortionEffect->reset();

  if (distortionEffect != nullptr)  // Add this block
    distortionEffect->reset();

  if (reverbEffect != nullptr) reverbEffect->reset();

  if (filterEffect != nullptr) filterEffect->reset();

  if (g2bEffect != nullptr) g2bEffect->reset();

  if (slowGearEffect != nullptr) slowGearEffect->reset();

  if (transposeEffect != nullptr) transposeEffect->reset();

  if (pitchBendEffect != nullptr) pitchBendEffect->reset();

  if (tremoloEffect != nullptr) tremoloEffect->reset();

  if (slicerEffect != nullptr) slicerEffect->reset();

  if (delayEffect != nullptr)  // Add this block
    delayEffect->reset();

  if (panningDelayEffect != nullptr)  // Add this block
    panningDelayEffect->reset();

  if (chorusEffect != nullptr) chorusEffect->reset();

  if (radioEffect != nullptr) radioEffect->reset();

  if (electricEffect != nullptr) electricEffect->reset();

  if (robotEffect != nullptr) robotEffect->reset();

  if (warpEffect != nullptr) warpEffect->reset();

  if (vocoderEffect != nullptr) vocoderEffect->reset();

  if (trackBeatRepeatEffect != nullptr) trackBeatRepeatEffect->reset();

  if (beatShiftEffect != nullptr) beatShiftEffect->reset();
}

//==============================================================================
void EffectsProcessor::enableNamedEffect(const juce::String& effectName,
                                         bool enable) {
  const int index = findEffectIndex(effectName);
  if (index >= 0) {
    const auto idx = static_cast<size_t>(index);
    const bool wasEnabled = effectEnabled[idx].load(std::memory_order_relaxed);
    effectEnabled[idx].store(enable, std::memory_order_relaxed);
    // Reset internal state on the audio thread before the first block when an
    // effect is turned on so old delay/reverb tails never return (M17).
    if (enable && !wasEnabled) {
      effectNeedsReset[idx].store(true, std::memory_order_release);
    }
  }

  // Call for Track Effects onEffectEnabled
  if (effectName == "BeatRepeat" && trackBeatRepeatEffect != nullptr &&
      enable) {
    trackBeatRepeatEffect->onEffectEnabled();
  } else if (effectName == "BeatShift" && beatShiftEffect != nullptr &&
             enable) {
    beatShiftEffect->onEffectEnabled();
  } else if (effectName == "VinylFlick" && vinylFlickEffect != nullptr) {
    // Reset on every toggle so the scratch head re-syncs to the transport
    vinylFlickEffect->reset();
  }

  #if JUCE_DEBUG
  juce::Logger::writeToLog((enable ? "Effect " + effectName + " enabled"
                                   : "Effect " + effectName + " disabled"));
  #endif
}

bool EffectsProcessor::isNamedEffectEnabled(
    const juce::String& effectName) const {
  const int index = findEffectIndex(effectName);
  if (index >= 0) {
    return effectEnabled[static_cast<size_t>(index)].load(
        std::memory_order_relaxed);
  }
  return false;
}

// Add methods for setting/getting named effect parameters
void EffectsProcessor::setNamedEffectParameter(const juce::String& effectName,
                                               int paramIndex, float value) {
  const int idx = findEffectIndex(effectName);
  if (idx < 0 || paramIndex < 0 ||
      paramIndex >= static_cast<int>(VirtualLooper::kMaxEffectParams)) {
    #if JUCE_DEBUG
    juce::Logger::writeToLog(
        "WARNING: Unknown effect name or invalid parameter index: " +
        effectName + "[" + juce::String(paramIndex) + "]");
    #endif
    return;
  }

  // Store real value in this processor's isolated ParameterBank (clamped to
  // ParamSpec bounds when available).
  paramBank.set(static_cast<size_t>(idx), static_cast<size_t>(paramIndex),
                value);

  // Forward to the effect instance.
  if (auto* fx = getEffectByIndex(static_cast<size_t>(idx))) {
    const float clamped =
        paramBank.get(static_cast<size_t>(idx), static_cast<size_t>(paramIndex));
    fx->setParameterValue(paramIndex, clamped);
  }
}

float EffectsProcessor::getNamedEffectParameter(const juce::String& effectName,
                                                int paramIndex) const {
  const int idx = findEffectIndex(effectName);
  if (idx < 0 || paramIndex < 0 ||
      paramIndex >= static_cast<int>(VirtualLooper::kMaxEffectParams)) {
    return 0.0f;
  }
  return paramBank.get(static_cast<size_t>(idx),
                       static_cast<size_t>(paramIndex));
}

//==============================================================================
void EffectsProcessor::saveToXml(juce::XmlElement* xml) const {
  if (xml == nullptr) return;

  // Save new effect enablement states
  auto* newEffectsXml = xml->createNewChildElement("NamedEffects");
  const auto& names = getEffectNameTable();
  for (size_t i = 0; i < names.size(); ++i) {
    newEffectsXml->setAttribute(
        juce::String(names[i]) + "Enabled",
        effectEnabled[i].load(std::memory_order_relaxed));
  }
}

void EffectsProcessor::loadFromXml(const juce::XmlElement* xml) {
  if (xml == nullptr) return;

  // Load new effect states
  if (auto* newEffectsXml = xml->getChildByName("NamedEffects")) {
    const auto& names = getEffectNameTable();
    for (size_t i = 0; i < names.size(); ++i) {
      enableNamedEffect(
          names[i],
          newEffectsXml->getBoolAttribute(juce::String(names[i]) + "Enabled",
                                          false));
    }
  }
}

//==============================================================================
juce::StringArray EffectsProcessor::getAvailableEffectNames() const {
  juce::StringArray names;
  for (const char* name : getEffectNameTable()) {
    names.add(name);
  }
  return names;
}

void EffectsProcessor::initializeDefaultParameters(
    MenuStateManager* menuManager) {
  // Apply validated defaults from assets/effects.json directly into this
  // processor's isolated ParameterBank (real units, never 0..1 normalized).
  paramBank.applyDefaults();

  for (size_t e = 0; e < kNumEffects; ++e) {
    const auto& spec =
        VirtualLooper::EffectSpecRegistry::instance().getEffectSpec(
            static_cast<EffectId>(e));
    if (auto* fx = getEffectByIndex(e)) {
      for (size_t p = 0; p < spec.params.size(); ++p) {
        fx->setParameterValue(static_cast<int>(p), spec.params[p].defaultValue);
      }
    }
  }

  // Keep MenuStateManager's normalized UI cache synced if provided.
  if (menuManager != nullptr) {
    for (int i = 0; i < menuManager->inputEffects.size(); ++i) {
      const juce::String effectName = menuManager->inputEffects[i];
      auto infoIt = menuManager->inputEffectInfos.find(effectName);
      auto paramIt = menuManager->inputEffectParams.find(effectName);
      if (infoIt == menuManager->inputEffectInfos.end() ||
          paramIt == menuManager->inputEffectParams.end()) {
        continue;
      }
      const auto& effectInfo = infoIt->second;
      for (size_t p = 0; p < effectInfo.parameters.size(); ++p) {
        const auto& paramInfo = effectInfo.parameters[p];
        paramIt->second.params[p] = menuManager->actualToNormalizedValue(
            paramInfo.defaultValue, paramInfo);
      }
    }
  }
}

void EffectsProcessor::setTrackAudioBuffers(
    std::array<juce::AudioBuffer<float>*, 5> buffers) {
  trackAudioBuffers = buffers;
}

void EffectsProcessor::setCarrierViews(
    std::array<VirtualLooper::CarrierView, VirtualLooper::kMaxTracks> views) {
  carrierViews = views;
}