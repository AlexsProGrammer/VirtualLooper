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

//==============================================================================
EffectsProcessor::EffectsProcessor(juce::AudioProcessorValueTreeState& apvtsRef)
    : apvts(apvtsRef),
      currentSampleRate(44100.0),
      currentBlockSize(512),
      numChannels(2) {
  // Initialize effect enablement map
  effectEnabled["GranDelay"] = false;
  effectEnabled["LoFi"] = false;
  effectEnabled["Reverb"] = false;
  effectEnabled["Filter"] = false;
  effectEnabled["Dynamics"] = false;
  effectEnabled["EQ"] = false;
  effectEnabled["VocalDist"] = false;
  effectEnabled["Distortion"] = false;
  effectEnabled["G2B"] = false;
  effectEnabled["SlowGear"] = false;
  effectEnabled["Transpose"] = false;
  effectEnabled["PitchBend"] = false;
  effectEnabled["Tremolo"] = false;
  effectEnabled["Slicer"] = false;
  effectEnabled["Delay"] = false;
  effectEnabled["VoCoder"] = false;
  effectEnabled["PanningDelay"] = false;
  effectEnabled["Chorus"] = false;
  effectEnabled["Electric"] = false;
  effectEnabled["Robot"] = false;
  effectEnabled["Warp"] = false;  // Add this line

  effectEnabled["BeatRepeat"]  = false;
  effectEnabled["BeatShift"]   = false;
  effectEnabled["VinylFlick"]  = false;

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
  // Take a lock-protected snapshot of the enabled flags once per block so
  // the audio callback thread never races against message-thread writes.
  std::map<juce::String, bool> enabled;
  {
    juce::ScopedLock sl(effectEnabledLock);
    enabled = effectEnabled;
  }

  // Process normal input effects
  if (enabled["GranDelay"] && granularDelayEffect != nullptr)
    granularDelayEffect->processBlock(buffer);
  else if (enabled["GranDelay"])
    juce::Logger::writeToLog(
        "WARNING: Granular delay effect enabled but pointer is null");

  if (enabled["LoFi"] && loFiEffect != nullptr)
    loFiEffect->processBlock(buffer);
  else if (enabled["LoFi"])
    juce::Logger::writeToLog(
        "WARNING: LoFi effect enabled but pointer is null");

  if (enabled["Dynamics"] && dynamicsEffect != nullptr)
    dynamicsEffect->processBlock(buffer);
  else if (enabled["Dynamics"])
    juce::Logger::writeToLog(
        "WARNING: Dynamics effect enabled but pointer is null");

  if (enabled["EQ"] && eqEffect != nullptr)
    eqEffect->processBlock(buffer);
  else if (enabled["EQ"])
    juce::Logger::writeToLog("WARNING: EQ effect enabled but pointer is null");

  if (enabled["VocalDist"] && vocalDistortionEffect != nullptr)
    vocalDistortionEffect->processBlock(buffer);
  else if (enabled["VocalDist"])
    juce::Logger::writeToLog(
        "WARNING: Vocal distortion effect enabled but pointer is null");

  if (enabled["Distortion"] &&
      distortionEffect != nullptr)  // Add this block
    distortionEffect->processBlock(buffer);
  else if (enabled["Distortion"])
    juce::Logger::writeToLog(
        "WARNING: Distortion effect enabled but pointer is null");

  if (enabled["Reverb"] && reverbEffect != nullptr)
    reverbEffect->processBlock(buffer);
  else if (enabled["Reverb"])
    juce::Logger::writeToLog(
        "WARNING: Reverb effect enabled but pointer is null");

  if (enabled["Filter"] && filterEffect != nullptr)
    filterEffect->processBlock(buffer);
  else if (enabled["Filter"])
    juce::Logger::writeToLog(
        "WARNING: Filter effect enabled but pointer is null");

  if (enabled["G2B"] && g2bEffect != nullptr)
    g2bEffect->processBlock(buffer);
  else if (enabled["G2B"])
    juce::Logger::writeToLog("WARNING: G2B effect enabled but pointer is null");

  if (enabled["SlowGear"] && slowGearEffect != nullptr)
    slowGearEffect->processBlock(buffer);
  else if (enabled["SlowGear"])
    juce::Logger::writeToLog(
        "WARNING: SlowGear effect enabled but pointer is null");

  if (enabled["Transpose"] && transposeEffect != nullptr)
    transposeEffect->processBlock(buffer);
  else if (enabled["Transpose"])
    juce::Logger::writeToLog(
        "WARNING: Transpose effect enabled but pointer is null");

  if (enabled["PitchBend"] && pitchBendEffect != nullptr)
    pitchBendEffect->processBlock(buffer);
  else if (enabled["PitchBend"])
    juce::Logger::writeToLog(
        "WARNING: PitchBend effect enabled but pointer is null");

  if (enabled["Tremolo"] && tremoloEffect != nullptr)
    tremoloEffect->processBlock(buffer);
  else if (enabled["Tremolo"])
    juce::Logger::writeToLog(
        "WARNING: Tremolo effect enabled but pointer is null");

  // Slicer Effect
  // If we are in track mode, Slicer is handled in processTrackEffects for
  // synchronization So we only process here if NOT in track mode
  bool shouldProcessSlicer = enabled["Slicer"] && slicerEffect != nullptr;
  if (isTrackProcessor && shouldProcessSlicer) {
    // Skip processing here, handled in processTrackEffects
    shouldProcessSlicer = false;
  }

  if (shouldProcessSlicer)
    slicerEffect->processBlock(buffer);
  else if (enabled["Slicer"] && !isTrackProcessor)
    juce::Logger::writeToLog(
        "WARNING: Slicer effect enabled but pointer is null");

  if (enabled["Delay"] && delayEffect != nullptr)  // Add this block
    delayEffect->processBlock(buffer);
  else if (enabled["Delay"])
    juce::Logger::writeToLog(
        "WARNING: Delay effect enabled but pointer is null");

  if (enabled["PanningDelay"] &&
      panningDelayEffect != nullptr)  // Add this block
    panningDelayEffect->processBlock(buffer);
  else if (enabled["PanningDelay"])
    juce::Logger::writeToLog(
        "WARNING: PanningDelay effect enabled but pointer is null");

  if (enabled["Chorus"] && chorusEffect != nullptr)
    chorusEffect->processBlock(buffer);
  else if (enabled["Chorus"])
    juce::Logger::writeToLog(
        "WARNING: Chorus effect enabled but pointer is null");

  if (enabled["Radio"] && radioEffect != nullptr)
    radioEffect->processBlock(buffer);
  else if (enabled["Radio"])
    juce::Logger::writeToLog(
        "WARNING: Radio effect enabled but pointer is null");

  if (enabled["Electric"] && electricEffect != nullptr)
    electricEffect->processBlock(buffer);
  else if (enabled["Electric"])
    juce::Logger::writeToLog(
        "WARNING: Electric effect enabled but pointer is null");

  if (enabled["Robot"] && robotEffect != nullptr)
    robotEffect->processBlock(buffer);
  else if (enabled["Robot"])
    juce::Logger::writeToLog(
        "WARNING: Robot effect enabled but pointer is null");

  if (enabled["Warp"] && warpEffect != nullptr)
    warpEffect->processBlock(buffer);
  else if (enabled["Warp"])
    juce::Logger::writeToLog(
        "WARNING: Warp effect enabled but pointer is null");

  // Special handling for VoCoder effect - pass track audio
  if (enabled["VoCoder"] && vocoderEffect != nullptr) {
    // Check if we have track audio buffers - check at least the first buffer
    if (trackAudioBuffers.size() > 0 && trackAudioBuffers[0] != nullptr) {
      // Pass track audio to the vocoder
      for (int i = 0; i < 5; ++i) {
        if (trackAudioBuffers[static_cast<std::size_t>(i)] != nullptr) {
          vocoderEffect->setTrackAudioBuffer(
              i, *trackAudioBuffers[static_cast<std::size_t>(i)]);
        }
      }
    }
  }

  if (enabled["VoCoder"] && vocoderEffect != nullptr)
    vocoderEffect->processBlock(buffer);
  else if (enabled["VoCoder"])
    juce::Logger::writeToLog(
        "WARNING: VoCoder effect enabled but pointer is null");

  // // Now process track-specific effects if any are active
  // bool anyTrackEffectsActive = false;

  // if (effectEnabled.find("BeatShift") != effectEnabled.end() &&
  // effectEnabled.at("BeatShift")) {
  //     anyTrackEffectsActive = true;
  // }

  // if (effectEnabled.find("BeatRepeat") != effectEnabled.end() &&
  // effectEnabled.at("BeatRepeat")) {
  //     anyTrackEffectsActive = true;
  // }

  // if (!anyTrackEffectsActive) {
  //     return; // No track effects to process
  // }

  // // Process track-specific effects
  // if (effectEnabled["BeatRepeat"] && trackBeatRepeatEffect != nullptr)
  //     trackBeatRepeatEffect->processBlock(buffer);
  // else if (effectEnabled["BeatRepeat"])
  //     juce::Logger::writeToLog("WARNING: Beat repeat effect enabled but
  //     pointer is null");

  // if (effectEnabled["BeatShift"] && beatShiftEffect != nullptr)
  //     beatShiftEffect->processBlock(buffer);
  // else if (effectEnabled["BeatShift"])
  //     juce::Logger::writeToLog("WARNING: Beat shift effect enabled but
  //     pointer is null");
}

//==============================================================================
// Process Track Effects (Updated Implementation)
void EffectsProcessor::processTrackEffects(
    int /*trackIndex*/,
    const juce::AudioBuffer<float>& fullLoopBuffer,  // Read-only full loop
    juce::AudioBuffer<float>& outputBuffer,  // Segment to process (read/write)
    int numSamples, int trackPlayPosition, int loopLengthInSamples,
    double samplesPerBeat,
    const juce::AudioPlayHead::CurrentPositionInfo& posInfo) {
  // --- Apply Enabled Track Effects Sequentially ---
  // The outputBuffer starts with the raw audio segment. Each effect processes
  // it in place.

  // BeatRepeat
  if (isNamedEffectEnabled("BeatRepeat") && trackBeatRepeatEffect) {
    // Pass the necessary info. The effect reads from fullLoopBuffer for history
    // and reads/writes to outputBuffer for the current segment's processing.
    trackBeatRepeatEffect->processTrackBlock(
        fullLoopBuffer,
        outputBuffer,  // Process this segment in place
        numSamples, trackPlayPosition, loopLengthInSamples,
        samplesPerBeat,  // Pass calculated value
        posInfo);
  }
  // else: If BeatRepeat is not active, outputBuffer remains unchanged (raw
  // audio segment).

  // BeatShift (Apply similarly if implemented)
  if (isNamedEffectEnabled("BeatShift") && beatShiftEffect) {
    beatShiftEffect->processTrackBlock(fullLoopBuffer, outputBuffer, numSamples,
                                       trackPlayPosition, loopLengthInSamples,
                                       samplesPerBeat, posInfo);
  }

  // VinylFlick
  if (isNamedEffectEnabled("VinylFlick") && vinylFlickEffect) {
    vinylFlickEffect->processTrackBlock(fullLoopBuffer, outputBuffer, numSamples,
                                        trackPlayPosition, loopLengthInSamples,
                                        samplesPerBeat, posInfo);
  }

  // Slicer Effect (Synced)
  if (isNamedEffectEnabled("Slicer") && slicerEffect) {
    slicerEffect->processTrackBlock(fullLoopBuffer, outputBuffer, numSamples,
                                    trackPlayPosition, loopLengthInSamples,
                                    samplesPerBeat, posInfo);
  }

  // ... Add other track effects here in the desired processing order ...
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
  // Guard the write: message thread writes, audio callback thread reads.
  {
    juce::ScopedLock sl(effectEnabledLock);
    effectEnabled[effectName] = enable;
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

  juce::Logger::writeToLog((enable ? "Effect " + effectName + " enabled"
                                   : "Effect " + effectName + " disabled"));
}

bool EffectsProcessor::isNamedEffectEnabled(
    const juce::String& effectName) const {
  juce::ScopedLock sl(effectEnabledLock);
  auto it = effectEnabled.find(effectName);
  if (it != effectEnabled.end()) {
    return it->second;
  }
  return false;
}

// Add methods for setting/getting named effect parameters
void EffectsProcessor::setNamedEffectParameter(const juce::String& effectName,
                                               int paramIndex, float value) {
  // Log parameter updates before attempting to apply them
  juce::Logger::writeToLog("EffectsProcessor: Setting " + effectName +
                           " parameter " + juce::String(paramIndex) + " to " +
                           juce::String(value));

  if (effectName == "GranDelay" && granularDelayEffect != nullptr) {
    granularDelayEffect->setParameterValue(paramIndex, value);
  } else if (effectName == "LoFi" && loFiEffect != nullptr) {
    loFiEffect->setParameterValue(paramIndex, value);
  } else if (effectName == "Dynamics" && dynamicsEffect != nullptr) {
    dynamicsEffect->setParameterValue(paramIndex, value);
  } else if (effectName == "EQ" && eqEffect != nullptr) {
    eqEffect->setParameterValue(paramIndex, value);
  } else if (effectName == "VocalDist" && vocalDistortionEffect != nullptr) {
    vocalDistortionEffect->setParameterValue(paramIndex, value);
  } else if (effectName == "Distortion" &&
             distortionEffect != nullptr)  // Add this block
  {
    distortionEffect->setParameterValue(paramIndex, value);
  } else if (effectName == "Reverb" && reverbEffect != nullptr) {
    reverbEffect->setParameterValue(paramIndex, value);
  } else if (effectName == "Filter" && filterEffect != nullptr) {
    filterEffect->setParameterValue(paramIndex, value);
  } else if (effectName == "G2B" && g2bEffect != nullptr) {
    g2bEffect->setParameterValue(paramIndex, value);
  } else if (effectName == "SlowGear" && slowGearEffect != nullptr) {
    slowGearEffect->setParameterValue(paramIndex, value);
  } else if (effectName == "Transpose" && transposeEffect != nullptr) {
    transposeEffect->setParameterValue(paramIndex, value);
  } else if (effectName == "PitchBend" && pitchBendEffect != nullptr) {
    pitchBendEffect->setParameterValue(paramIndex, value);
  } else if (effectName == "Tremolo" && tremoloEffect != nullptr) {
    tremoloEffect->setParameterValue(paramIndex, value);
  } else if (effectName == "Slicer" && slicerEffect != nullptr) {
    slicerEffect->setParameterValue(paramIndex, value);
  } else if (effectName == "Delay" && delayEffect != nullptr)  // Add this block
  {
    delayEffect->setParameterValue(paramIndex, value);
  } else if (effectName == "PanningDelay" &&
             panningDelayEffect != nullptr)  // Add this block
  {
    panningDelayEffect->setParameterValue(paramIndex, value);
  } else if (effectName == "Chorus" && chorusEffect != nullptr) {
    chorusEffect->setParameterValue(paramIndex, value);
  } else if (effectName == "Radio" && radioEffect != nullptr) {
    radioEffect->setParameterValue(paramIndex, value);
  } else if (effectName == "Electric" && electricEffect != nullptr) {
    electricEffect->setParameterValue(paramIndex, value);
  } else if (effectName == "Robot" && robotEffect != nullptr) {
    robotEffect->setParameterValue(paramIndex, value);
  } else if (effectName == "Warp" && warpEffect != nullptr) {
    warpEffect->setParameterValue(paramIndex, value);
  } else if (effectName == "VoCoder" && vocoderEffect != nullptr) {
    vocoderEffect->setParameterValue(paramIndex, value);
  } else if (effectName == "BeatRepeat" && trackBeatRepeatEffect != nullptr) {
    trackBeatRepeatEffect->setParameterValue(paramIndex, value);
  } else if (effectName == "BeatShift" && beatShiftEffect != nullptr) {
    beatShiftEffect->setParameterValue(paramIndex, value);
  } else {
    // If we get here, the effect name doesn't match any known effect
    juce::Logger::writeToLog(
        "WARNING: Unknown effect name or null effect pointer: " + effectName);
  }
}

float EffectsProcessor::getNamedEffectParameter(const juce::String& effectName,
                                                int paramIndex) const {
  if (effectName == "GranDelay" && granularDelayEffect != nullptr) {
    return granularDelayEffect->getParameterValue(paramIndex);
  } else if (effectName == "LoFi" && loFiEffect != nullptr) {
    return loFiEffect->getParameterValue(paramIndex);
  } else if (effectName == "Dynamics" && dynamicsEffect != nullptr) {
    return dynamicsEffect->getParameterValue(paramIndex);
  } else if (effectName == "EQ" && eqEffect != nullptr) {
    return eqEffect->getParameterValue(paramIndex);
  } else if (effectName == "VocalDist" && vocalDistortionEffect != nullptr) {
    return vocalDistortionEffect->getParameterValue(paramIndex);
  } else if (effectName == "Distortion" &&
             distortionEffect != nullptr)  // Add this block
  {
    return distortionEffect->getParameterValue(paramIndex);
  } else if (effectName == "Reverb" && reverbEffect != nullptr) {
    return reverbEffect->getParameterValue(paramIndex);
  } else if (effectName == "Filter" && filterEffect != nullptr) {
    return filterEffect->getParameterValue(paramIndex);
  } else if (effectName == "G2B" && g2bEffect != nullptr) {
    return g2bEffect->getParameterValue(paramIndex);
  } else if (effectName == "SlowGear" && slowGearEffect != nullptr) {
    return slowGearEffect->getParameterValue(paramIndex);
  } else if (effectName == "Transpose" && transposeEffect != nullptr) {
    return transposeEffect->getParameterValue(paramIndex);
  } else if (effectName == "PitchBend" && pitchBendEffect != nullptr) {
    return pitchBendEffect->getParameterValue(paramIndex);
  } else if (effectName == "Tremolo" && tremoloEffect != nullptr) {
    return tremoloEffect->getParameterValue(paramIndex);
  } else if (effectName == "Slicer" && slicerEffect != nullptr) {
    return slicerEffect->getParameterValue(paramIndex);
  } else if (effectName == "Delay" && delayEffect != nullptr)  // Add this block
  {
    return delayEffect->getParameterValue(paramIndex);
  } else if (effectName == "PanningDelay" &&
             panningDelayEffect != nullptr)  // Add this block
  {
    return panningDelayEffect->getParameterValue(paramIndex);
  } else if (effectName == "Chorus" && chorusEffect != nullptr) {
    return chorusEffect->getParameterValue(paramIndex);
  } else if (effectName == "Radio" && radioEffect != nullptr) {
    return radioEffect->getParameterValue(paramIndex);
  } else if (effectName == "Electric" && electricEffect != nullptr) {
    return electricEffect->getParameterValue(paramIndex);
  } else if (effectName == "Robot" && robotEffect != nullptr) {
    return robotEffect->getParameterValue(paramIndex);
  } else if (effectName == "Warp" && warpEffect != nullptr) {
    return warpEffect->getParameterValue(paramIndex);
  } else if (effectName == "VoCoder" && vocoderEffect != nullptr) {
    return vocoderEffect->getParameterValue(paramIndex);
  } else if (effectName == "BeatRepeat" && trackBeatRepeatEffect != nullptr) {
    return trackBeatRepeatEffect->getParameterValue(paramIndex);
  } else if (effectName == "BeatShift" && beatShiftEffect != nullptr) {
    return beatShiftEffect->getParameterValue(paramIndex);
  }

  // Default return
  return 0.0f;
}

//==============================================================================
void EffectsProcessor::saveToXml(juce::XmlElement* xml) const {
  if (xml == nullptr) return;

  // Save new effect enablement states
  auto* newEffectsXml = xml->createNewChildElement("NamedEffects");
  for (const auto& [name, enabled] : effectEnabled) {
    newEffectsXml->setAttribute(name + "Enabled", enabled);
  }
}

void EffectsProcessor::loadFromXml(const juce::XmlElement* xml) {
  if (xml == nullptr) return;

  // Load new effect states
  if (auto* newEffectsXml = xml->getChildByName("NamedEffects")) {
    for (auto& [name, enabled] : effectEnabled) {
      enableNamedEffect(
          name, newEffectsXml->getBoolAttribute(name + "Enabled", false));
    }
  }
}

//==============================================================================
juce::StringArray EffectsProcessor::getAvailableEffectNames() const {
  juce::StringArray names;
  for (const auto& [name, enabled] : effectEnabled) {
    names.add(name);
  }
  return names;
}

void EffectsProcessor::initializeDefaultParameters(
    MenuStateManager* menuManager) {
  // Check for null pointer
  if (!menuManager) {
    juce::Logger::writeToLog(
        "ERROR: Null MenuStateManager in initializeDefaultParameters");
    return;
  }

  juce::Logger::writeToLog(
      "Initializing effect parameters with defaults from MenuStateManager");

  // Apply default values for input effects
  for (int i = 0; i < menuManager->inputEffects.size(); ++i) {
    juce::String effectName = menuManager->inputEffects[i];

    // Check if this effect exists in our effects map
    if (menuManager->inputEffectInfos.find(effectName) !=
        menuManager->inputEffectInfos.end()) {
      const auto& effectInfo = menuManager->inputEffectInfos[effectName];

      // For each parameter, set the default value
      for (size_t paramIndex = 0; paramIndex < effectInfo.parameters.size();
           ++paramIndex) {
        const auto& paramInfo = effectInfo.parameters[paramIndex];

        // Get the normalized default value from MenuStateManager
        float normalizedValue = menuManager->actualToNormalizedValue(
            paramInfo.defaultValue, paramInfo);

        // Store the default in MenuStateManager's parameter map
        if (menuManager->inputEffectParams.find(effectName) !=
            menuManager->inputEffectParams.end()) {
          menuManager->inputEffectParams[effectName].params[paramIndex] =
              normalizedValue;
        }

        // Set the parameter on the effect instance
        setNamedEffectParameter(effectName, static_cast<int>(paramIndex),
                                normalizedValue);

        juce::Logger::writeToLog(
            "Set " + effectName + " param " + juce::String(paramIndex) + " (" +
            paramInfo.label + ") to default: " + juce::String(normalizedValue));
      }
    }
  }

  // Log that initialization is complete
  juce::Logger::writeToLog("Default parameters initialized successfully");
}

void EffectsProcessor::setTrackAudioBuffers(
    std::array<juce::AudioBuffer<float>*, 5> buffers) {
  trackAudioBuffers = buffers;
}