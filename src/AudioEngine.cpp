/*
  ==============================================================================

    AudioEngine.cpp
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Implementation of the audio engine

  ==============================================================================
*/

#include "AudioEngine.h"

#include <array>
#include <cmath>

#include "EffectsProcessor.h"
#include "LoopTrack.h"
#include "SettingsManager.h"
#include "UI/OscillatorComponent.h"

//==============================================================================
AudioEngine::AudioEngine(SettingsManager* settingsManager)
    : currentSampleRate(44100.0),  // Default is set here but will be overridden
                                   // in prepareToPlay
      currentBlockSize(
          512),  // Default is set here but will be overridden in prepareToPlay
      bpm(SettingsManager::Defaults::bpm),
      mainVolume(SettingsManager::Defaults::mainVolume),
      samplePosition(0),
      metronomeActive(SettingsManager::Defaults::metronomeEnabled),
      metronomeVolume(SettingsManager::Defaults::metronomeVolume),
      samplesPerBeat(0),
      inputGain(SettingsManager::Defaults::inputGain),
      currentInputLevel(0.0f),
      inputLevelSmoothing(0.0f),
      currentOutputLevel(0.0f),
      outputLevelSmoothing(0.0f),
      directMonitoringEnabled(false),  // Off by default for safety (Part E)
      inputRouteVolume(SettingsManager::Defaults::inputRouteVolume),
      // Create an APVTS undo manager if needed, otherwise just pass nullptr
      effectsAPVTS(*this, nullptr, "EffectsParameters",
                   createParameterLayout()) {
  // Use the single app-owned SettingsManager when provided; otherwise fall back
  // to the canonical defaults without creating a second file-backed instance (M26).
  const int defaultBeats = settingsManager != nullptr
      ? settingsManager->getDefaultTrackLoopLengthInBeats()
      : SettingsManager::Defaults::loopLengthInBeats;
  const float defaultTrackVolume = settingsManager != nullptr
      ? settingsManager->getDefaultTrackVolume()
      : SettingsManager::Defaults::trackVolume;
  const float defaultTrackPan = settingsManager != nullptr
      ? settingsManager->getDefaultTrackPan()
      : SettingsManager::Defaults::trackPan;
  const bool defaultSyncToTempo = settingsManager != nullptr
      ? settingsManager->getDefaultTrackSyncToTempo()
      : SettingsManager::Defaults::trackSyncToTempo;

  if (settingsManager != nullptr) {
    bpm = settingsManager->getDefaultBPM();
    mainVolume = settingsManager->getDefaultMainVolume();
    inputGain = settingsManager->getDefaultInputGain();
    inputRouteVolume = settingsManager->getDefaultInputRouteVolume();
    metronomeActive = settingsManager->getDefaultMetronomeEnabled();
    metronomeVolume = settingsManager->getDefaultMetronomeVolume();
  }

  // IMPORTANT: Log the initial sample rate to help diagnose issues
  juce::Logger::writeToLog("AudioEngine initial sample rate: " +
                           juce::String(currentSampleRate));

  // Initialize input effects processor
  inputEffects = std::make_unique<EffectsProcessor>(effectsAPVTS);

  enableOscillator(false);  // Initialize oscillator state

  // Initialize loop tracks with settings loaded from the settings manager
  for (int i = 0; i < NUM_TRACKS; ++i) {
    juce::Logger::writeToLog("Initializing track " + juce::String(i));

    loopTracks[i] = std::make_unique<LoopTrack>(i);

    // Set the track properties from settings
    loopTracks[i]->setLoopLengthInBeats(defaultBeats);
    loopTracks[i]->setVolume(defaultTrackVolume);
    loopTracks[i]->setPan(defaultTrackPan);
    loopTracks[i]->setSynchronizedToTempo(defaultSyncToTempo);

    // Explicitly call clear() to ensure proper initialization
    loopTracks[i]->clear();

    // Initialize track effects processor - FIXED: Make sure this never becomes
    // nullptr
    trackEffects[i] = std::make_unique<EffectsProcessor>(effectsAPVTS);
    trackEffects[i]->setTrackMode(true);

    // Verify track effect was created successfully
    if (trackEffects[i] == nullptr) {
      juce::Logger::writeToLog(
          "ERROR: Failed to create effect processor for track " +
          juce::String(i));
    }
  }

  // Validate track effects after initialization
  validateTrackEffects();
}

AudioEngine::~AudioEngine() { releaseResources(); }

// Initialize debug logging flag
bool AudioEngine::enableDebugLogging = false;

// Add a ParameterLayout creation method for the new effects
juce::AudioProcessorValueTreeState::ParameterLayout
AudioEngine::createParameterLayout() {
  juce::AudioProcessorValueTreeState::ParameterLayout layout;

  // Parameters for GranularDelayEffect - update to match the JSON configuration
  layout.add(std::make_unique<juce::AudioParameterInt>(
      "GranularDelayTime", "Granular Delay Time", 0, 100,
      50));  // Range: 0-100, default: 50

  layout.add(std::make_unique<juce::AudioParameterInt>(
      "GranularDelayFeedback", "Granular Delay Feedback", 0, 100,
      70));  // Range: 0-100, default: 70

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "GranularDelayEffectLevel", "Granular Delay Effect Level",
      juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
      0.5f));  // Range: 0-1, default: 0.5

  // Parameters for LoFiEffect
  layout.add(std::make_unique<juce::AudioParameterChoice>(
      "LoFiBitDepth", "Bit Depth", juce::StringArray{"OFF", "8", "4", "2"},
      0));  // Default to OFF

  layout.add(std::make_unique<juce::AudioParameterChoice>(
      "LoFiSampleRate", "Sample Rate",
      juce::StringArray{"OFF", "1/2", "1/4", "1/8", "1/16"},
      0));  // Default to OFF

  layout.add(std::make_unique<juce::AudioParameterInt>(
      "LoFiBalance", "Mix", 0, 100,
      100));  // Range: 0-100, default: 100 (full effect)

  // Parameters for ReverbEffect (simplified to 3 essential controls)
  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "ReverbRoomSize", "Size",
      juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.5f));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "ReverbDamping", "Tone",
      juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.5f));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "ReverbDryWet", "Mix", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
      0.3f));

  // Parameters for DynamicsEffect
  auto dynamicsTypeStrings = juce::StringArray{
      "NATURALCOMP", "MIXERCOMP",  "LIVECOMP",  "NATURAL LIM", "HARD LIM",
      "JINGL COMP",  "HARD COMP",  "SOFT COMP", "CLEAN COMP",  "DANCE COMP",
      "ORCH COMP",   "VOCAL COMP", "ACOUSTIC",  "ROCK",        "BAND",
      "ORCHESTRA",   "LOW BOOST",  "BRIGHTEN",  "DJS VOICE",   "PHONE VOX"};

  layout.add(std::make_unique<juce::AudioParameterChoice>(
      "DynamicsType", "Dynamics Type", dynamicsTypeStrings,
      0));  // Default to first type (NATURALCOMP)

  layout.add(std::make_unique<juce::AudioParameterInt>(
      "DynamicsAmount", "Dynamics Amount", -20, 20,
      0));  // Range: -20 to 20, default: 0

  // Add parameters for EQEffect
  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "EQ_LO", "Low Gain", juce::NormalisableRange<float>(-20.0f, 20.0f, 0.1f),
      0.0f));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "EQ_LO_MID", "Lo-Mid Gain",
      juce::NormalisableRange<float>(-20.0f, 20.0f, 0.1f), 0.0f));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "EQ_LO_MID_FREQ", "Lo-Mid Freq",
      juce::NormalisableRange<float>(20.0f, 10000.0f, 1.0f, 0.3f), 800.0f));

  layout.add(std::make_unique<juce::AudioParameterInt>("EQ_LO_MID_Q",
                                                       "Lo-Mid Q", 0, 5, 1));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "EQ_HI_MID", "Hi-Mid Gain",
      juce::NormalisableRange<float>(-20.0f, 20.0f, 0.1f), 0.0f));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "EQ_HI_MID_FREQ", "Hi-Mid Freq",
      juce::NormalisableRange<float>(20.0f, 10000.0f, 1.0f, 0.3f), 3150.0f));

  layout.add(std::make_unique<juce::AudioParameterInt>("EQ_HI_MID_Q",
                                                       "Hi-Mid Q", 0, 5, 1));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "EQ_HIGH", "High Gain",
      juce::NormalisableRange<float>(-20.0f, 20.0f, 0.1f), 0.0f));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "EQ_LEVEL", "Level", juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f),
      50.0f));

  // Add parameters for VocalDistortionEffect
  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "VocalDist_Drive", "Drive",
      juce::NormalisableRange<float>(1.0f, 10.0f, 0.1f), 2.0f));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "VocalDist_Tone", "Tone",
      juce::NormalisableRange<float>(-1.0f, 1.0f, 0.01f), 0.0f));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "VocalDist_Formant", "Formant",
      juce::NormalisableRange<float>(-1.0f, 1.0f, 0.01f), 0.0f));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "VocalDist_FM", "FM Amount",
      juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.0f));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "VocalDist_DryWet", "Mix",
      juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.5f));

  // Filter Effect parameters (simplified to 3 essential controls)
  layout.add(std::make_unique<juce::AudioParameterChoice>(
      "FilterType", "Type",
      juce::StringArray("Low-pass", "High-pass", "Band-pass", "Notch"),
      0));  // Default to Low-pass

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "FilterCutoffFreq", "Freq",
      juce::NormalisableRange<float>(20.0f, 20000.0f, 1.0f,
                                     0.2f),  // Logarithmic
      1000.0f, "Hz"));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "FilterDryWet", "Mix", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
      1.0f));

  // G2B (Guitar to Bass) Effect parameters
  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "G2BTone", "Tone",
      juce::NormalisableRange<float>(200.0f, 2500.0f, 1.0f, 0.5f), 1000.0f,
      "Hz"));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "G2BDrive", "Drive", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
      0.3f));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "G2BBalance", "Mix", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
      1.0f));

  // Add SlowGear effect parameters
  layout.add(std::make_unique<juce::AudioParameterInt>(
      "SlowGearSensitivity",    // parameter ID
      "Slow Gear Sensitivity",  // parameter name
      0,                        // minimum value
      100,                      // maximum value
      50));                     // default value

  layout.add(std::make_unique<juce::AudioParameterInt>(
      "SlowGearRiseTime",     // parameter ID
      "Slow Gear Rise Time",  // parameter name
      0,                      // minimum value
      100,                    // maximum value
      50));                   // default value

  layout.add(std::make_unique<juce::AudioParameterChoice>(
      "SlowGearCurve",                              // parameter ID
      "Slow Gear Curve",                            // parameter name
      juce::StringArray({"Linear", "Log", "Exp"}),  // options
      1));                                          // default index (Log)

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "SlowGearDryWet",                                   // parameter ID
      "Slow Gear Dry/Wet",                                // parameter name
      juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),  // range
      1.0f));                                             // default value

  // Add Transpose effect parameters
  layout.add(std::make_unique<juce::AudioParameterInt>(
      "TransposeSemitones",   // parameter ID
      "Transpose Semitones",  // parameter name
      -12,                    // minimum value
      12,                     // maximum value
      0));                    // default value

  // Cents for fine tuning (not exposed in UI but available in API)
  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "TransposeCents",                                       // parameter ID
      "Transpose Cents",                                      // parameter name
      juce::NormalisableRange<float>(-100.0f, 100.0f, 1.0f),  // range
      0.0f));                                                 // default value

  layout.add(std::make_unique<juce::AudioParameterInt>(
      "TransposeMode",   // parameter ID
      "Transpose Mode",  // parameter name
      0,                 // minimum value (0 = Classic)
      1,                 // maximum value (1 = Advanced)
      0));               // default value (Classic mode)

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "TransposeDryWet",                                  // parameter ID
      "Transpose Dry/Wet",                                // parameter name
      juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),  // range
      1.0f));  // default value - FULL WET!

  // Parameters for PitchBendEffect (simplified: Bend, Range, DryWet)
  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "PitchBendBend", "Bend",
      juce::NormalisableRange<float>(-1.0f, 1.0f, 0.01f),
      0.0f));  // -1 to +1, default neutral

  layout.add(std::make_unique<juce::AudioParameterChoice>(
      "PitchBendRange", "Range", juce::StringArray{"2st", "12st", "24st"},
      1));  // Default to 12st (one octave)

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "PitchBendDryWet", "Mix",
      juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
      1.0f));  // Default FULL WET!

  // Add parameters for DistortionEffect
  layout.add(std::make_unique<juce::AudioParameterChoice>(
      "DistortionType",   // parameter ID
      "Distortion Type",  // parameter name
      juce::StringArray{"VOCAL", "BOOST", "OD", "DS", "METAL",
                        "FUZZ"},  // options
      2));                        // default index (OD)

  layout.add(std::make_unique<juce::AudioParameterInt>(
      "DistortionTone",   // parameter ID
      "Distortion Tone",  // parameter name
      -50,                // minimum value
      50,                 // maximum value
      0));                // default value

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "DistortionAmount",                                 // parameter ID
      "Distortion Amount",                                // parameter name
      juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),  // range
      0.5f));                                             // default value

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "DistortionDirectLevel",                            // parameter ID
      "Distortion Direct Level",                          // parameter name
      juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),  // range
      0.0f));                                             // default value

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "DistortionEffectLevel",                            // parameter ID
      "Distortion Effect Level",                          // parameter name
      juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),  // range
      0.5f));                                             // default value

  // Tremolo Effect parameters (RC-505 Style Slicer/Chopper)
  layout.add(std::make_unique<juce::AudioParameterChoice>(
      "Tremolo_Sync", "Tremolo Sync",
      juce::StringArray{"Free", "1/4", "1/8", "1/16", "1/8T", "1/16T"},
      2));  // Default to 1/8

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "Tremolo_Rate", "Tremolo Rate",
      juce::NormalisableRange<float>(0.1f, 20.0f, 0.1f), 4.0f, "Hz"));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "Tremolo_Depth", "Tremolo Depth",
      juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 100.0f, "%"));

  layout.add(std::make_unique<juce::AudioParameterChoice>(
      "Tremolo_Shape", "Tremolo Shape",
      juce::StringArray{"Sine", "Triangle", "Square", "Saw"},
      2));  // Default to Square (RC-505 slicer style)

  layout.add(std::make_unique<juce::AudioParameterInt>(
      "Tremolo_Duty", "Tremolo Duty", 10, 90, 50));  // 10-90%, default 50%

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "Tremolo_Smooth", "Tremolo Edge Smooth",
      juce::NormalisableRange<float>(0.0f, 50.0f, 0.5f), 3.0f, "ms"));

  // Add Slicer Effect parameters (RC-505 style pattern gating)
  juce::StringArray slicerPatternValues;
  for (int i = 1; i <= 20; i++) {
    slicerPatternValues.add("P" + juce::String(i).paddedLeft('0', 2));
  }

  layout.add(std::make_unique<juce::AudioParameterChoice>(
      "Slicer_Pattern", "Slicer Pattern", slicerPatternValues,
      0));  // Default to P01

  juce::StringArray slicerRateValues = {"1/4", "1/8", "1/16", "1/8T", "1/16T"};

  layout.add(std::make_unique<juce::AudioParameterChoice>(
      "Slicer_Rate", "Slicer Rate", slicerRateValues,
      2));  // Default to 1/16

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "Slicer_Depth", "Slicer Depth",
      juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 100.0f, "%"));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "Slicer_Smooth", "Slicer Smooth",
      juce::NormalisableRange<float>(0.0f, 50.0f, 1.0f), 5.0f, "ms"));

  // Delay Effect parameters
  // Delay Effect parameters
  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "Delay_Time", "Delay Time",
      juce::NormalisableRange<float>(1.0f, 2000.0f, 1.0f, 0.5f), 375.0f, "ms"));

  layout.add(std::make_unique<juce::AudioParameterChoice>(
      "Delay_Sync", "Delay Sync",
      juce::StringArray{"Free", "1/2", "1/4", "1/8", "1/16", "1/32", "1/4T",
                        "1/8T"},
      2));  // Default to 1/4

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "Delay_Feedback", "Delay Fbk",
      juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.3f, "%"));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "Delay_Mix", "Delay Mix",
      juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.4f, "%"));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "Delay_Damp", "Delay Damp",
      juce::NormalisableRange<float>(1000.0f, 20000.0f, 10.0f, 0.4f), 5000.0f,
      "Hz"));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "Delay_Stereo", "Delay Stereo",
      juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.0f, "%"));

  // Add parameters for PanningDelayEffect
  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "PanningDelayTime", "Panning Delay Time",
      juce::NormalisableRange<float>(10.0f, 2000.0f, 1.0f, 0.5f), 375.0f,
      "ms"));

  layout.add(std::make_unique<juce::AudioParameterChoice>(
      "PanningDelaySync", "Panning Delay Sync",
      juce::StringArray{"Free", "1/2", "1/4", "1/8", "1/16", "1/32", "1/4T",
                        "1/8T"},
      2));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "PanningDelayFeedback", "Panning Delay Fbk",
      juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.4f, "%"));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "PanningDelayMix", "Panning Delay Mix",
      juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.5f, "%"));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "PanningDelayDamp", "Panning Delay Damp",
      juce::NormalisableRange<float>(1000.0f, 20000.0f, 10.0f, 0.3f), 5000.0f,
      "Hz"));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "PanningDelayWidth", "Panning Delay Width",
      juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 1.0f, "%"));

  // Create frequency choice strings for Chorus filters (previously shared with
  // Delay)
  juce::StringArray cutFrequencies;
  cutFrequencies.add("FLAT");
  cutFrequencies.add("20.0 Hz");
  cutFrequencies.add("25.0 Hz");
  cutFrequencies.add("31.5 Hz");
  cutFrequencies.add("40.0 Hz");
  cutFrequencies.add("50.0 Hz");
  cutFrequencies.add("63.0 Hz");
  cutFrequencies.add("80.0 Hz");
  cutFrequencies.add("100 Hz");
  cutFrequencies.add("125 Hz");
  cutFrequencies.add("160 Hz");
  cutFrequencies.add("200 Hz");
  cutFrequencies.add("250 Hz");
  cutFrequencies.add("315 Hz");
  cutFrequencies.add("400 Hz");
  cutFrequencies.add("500 Hz");
  cutFrequencies.add("630 Hz");
  cutFrequencies.add("800 Hz");
  cutFrequencies.add("1.0 kHz");
  cutFrequencies.add("1.25 kHz");
  cutFrequencies.add("1.6 kHz");
  cutFrequencies.add("2.0 kHz");
  cutFrequencies.add("2.5 kHz");
  cutFrequencies.add("3.15 kHz");
  cutFrequencies.add("4.0 kHz");
  cutFrequencies.add("5.0 kHz");
  cutFrequencies.add("6.3 kHz");
  cutFrequencies.add("8.0 kHz");
  cutFrequencies.add("10.0 kHz");
  cutFrequencies.add("12.5 kHz");

  // Add Chorus Effect parameters
  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "ChorusRate", "Chorus Rate",
      juce::NormalisableRange<float>(0.0f, 100.0f, 0.01f), 50.0f, "%"));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "ChorusDepth", "Chorus Depth",
      juce::NormalisableRange<float>(0.0f, 100.0f, 0.01f), 50.0f, "%"));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "ChorusDirectLevel", "Chorus Direct Level",
      juce::NormalisableRange<float>(0.0f, 100.0f, 0.01f), 100.0f, "%"));

  // Create frequency choice strings for low and high cut filters (reuse the
  // same array)
  layout.add(std::make_unique<juce::AudioParameterChoice>(
      "ChorusLowCutFreq", "Chorus Low Cut Frequency", cutFrequencies,
      0));  // Default to FLAT

  layout.add(std::make_unique<juce::AudioParameterChoice>(
      "ChorusHighCutFreq", "Chorus High Cut Frequency", cutFrequencies,
      0));  // Default to FLAT

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "ChorusEffectLevel", "Chorus Effect Level",
      juce::NormalisableRange<float>(0.0f, 100.0f, 0.01f), 50.0f, "%"));

  // Add parameters for RadioEffect
  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "RadioFreqLow", "Radio Low Cut",
      juce::NormalisableRange<float>(100.0f, 1000.0f, 1.0f, 0.5f), 400.0f,
      "Hz"));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "RadioFreqHigh", "Radio High Cut",
      juce::NormalisableRange<float>(1000.0f, 8000.0f, 1.0f, 0.4f), 3000.0f,
      "Hz"));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "RadioDistortion", "Radio Breakup",
      juce::NormalisableRange<float>(0.0f, 24.0f, 0.1f), 0.0f, "dB"));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "RadioNoise", "Radio Noise",
      juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.1f));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "RadioCompress", "Radio Compress",
      juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 50.0f, "%"));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "RadioMix", "Radio Mix",
      juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 1.0f));

  // Add parameters for ElectricEffect
  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "ElectricSpeed", "Electric Speed",
      juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 0.0f, "%"));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "ElectricFormant", "Electric Gender",
      juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 0.0f, "st"));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "ElectricAmount", "Electric Amount",
      juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 100.0f, "%"));

  layout.add(std::make_unique<juce::AudioParameterChoice>(
      "ElectricKey", "Electric Key",
      juce::StringArray(
          {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}),
      0));

  layout.add(std::make_unique<juce::AudioParameterChoice>(
      "ElectricScale", "Electric Scale",
      juce::StringArray({"Chromatic", "Major", "Minor", "Pentatonic", "Blues"}),
      0));

  // Add parameters for RobotEffect
  layout.add(std::make_unique<juce::AudioParameterChoice>(
      "RobotNote",   // parameter ID
      "Robot Note",  // parameter name
      juce::StringArray(
          {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}),
      0));  // default index (C)

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "RobotFormant",   // parameter ID
      "Robot Formant",  // parameter name
      juce::NormalisableRange<float>(-1.0f, 1.0f, 0.01f),
      0.0f));  // default value

  layout.add(std::make_unique<juce::AudioParameterChoice>(
      "RobotMode",   // parameter ID
      "Robot Mode",  // parameter name
      juce::StringArray({"Mode 1", "Mode 2"}),
      0));  // default index (Mode 1)

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "RobotDryWet",    // parameter ID
      "Robot Dry/Wet",  // parameter name
      juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
      1.0f));  // default value

  // Add parameters for WarpEffect
  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "WarpDepth", "Warp Amount",
      juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f),
      50.0f));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "WarpRate", "Drift Speed",
      juce::NormalisableRange<float>(0.05f, 5.0f, 0.01f, 0.5f),  // skew 0.5 for fine slow-drift
      0.5f));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "WarpDiffusion", "Blur/Dream",
      juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
      0.6f));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "WarpShift", "Spectral Shift",
      juce::NormalisableRange<float>(-50.0f, 50.0f, 0.1f),
      5.0f));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "WarpFeedback", "Trails",
      juce::NormalisableRange<float>(0.0f, 0.95f, 0.01f),
      0.4f));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "WarpMix", "Atmosphere",
      juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
      0.5f));

  // Add parameters for BeatRepeatEffect
  juce::StringArray beatRepeatTypeValues = {"Forward", "Reverse", "Mix", "Saw"};

  layout.add(std::make_unique<juce::AudioParameterChoice>(
      "BeatRepeatType", "Beat Repeat Type", beatRepeatTypeValues,
      0));  // Default to Forward

  juce::StringArray beatRepeatLengthValues = {
      "Thru", "1/2", "1/4", "1/8", "1/16", "1/32", "1/64", "1/128", "1/256"};

  layout.add(std::make_unique<juce::AudioParameterChoice>(
      "BeatRepeatLength", "Beat Repeat Length", beatRepeatLengthValues,
      0));  // Default to Thru

  // BeatRepeat Gate (10-100%, controls how much of each repeat is audible)
  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "BeatRepeatGate", "Beat Repeat Gate",
      juce::NormalisableRange<float>(10.0f, 100.0f, 1.0f),
      100.0f));

  // BeatRepeat Mix (0-100%, dry/wet blend)
  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "BeatRepeatMix", "Beat Repeat Mix",
      juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f),
      100.0f));

  // Add parameters for BeatShiftEffect
  juce::StringArray beatShiftTypeValues = {"Future", "Past"};

  layout.add(std::make_unique<juce::AudioParameterChoice>(
      "BeatShiftType", "Beat Shift Type", beatShiftTypeValues,
      0));  // Default to Future

  juce::StringArray beatShiftAmountValues = {"Thru", "1/4",  "1/8",   "1/16",
                                             "1/32", "1/8T", "1/16T", "1/32T"};

  layout.add(std::make_unique<juce::AudioParameterChoice>(
      "BeatShiftAmount", "Beat Shift Amount", beatShiftAmountValues,
      0));  // Default to Thru

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "BeatShiftMix", "Beat Shift Mix",
      juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f),
      100.0f));

  // Add parameters for VinylFlickEffect
  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "VinylFlickVelocity", "Vinyl Flick Velocity",
      juce::NormalisableRange<float>(-4.0f, 4.0f, 0.01f),
      1.0f));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "VinylFlickFriction", "Vinyl Flick Friction",
      juce::NormalisableRange<float>(0.01f, 1.0f, 0.01f),
      0.15f));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "VinylFlickBrake", "Vinyl Flick Brake",
      juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
      0.0f));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "VinylFlickMix", "Vinyl Flick Mix",
      juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f),
      100.0f));

  // Add parameters for VoCoderEffect (channel vocoder with track carrier)
  layout.add(std::make_unique<juce::AudioParameterChoice>(
      "VoCoderCarrierTrack", "VoCoder Carrier",
      juce::StringArray{"TRACK1", "TRACK2", "TRACK3", "TRACK4", "TRACK5"},
      0));  // Default TRACK1

  layout.add(std::make_unique<juce::AudioParameterInt>(
      "VoCoderBands", "VoCoder Bands", 8, 32, 16));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "VoCoderFormant", "VoCoder Formant",
      juce::NormalisableRange<float>(0.5f, 2.0f, 0.01f), 1.0f));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "VoCoderAttack", "VoCoder Attack",
      juce::NormalisableRange<float>(1.0f, 100.0f, 0.1f, 0.5f), 5.0f, "ms"));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "VoCoderRelease", "VoCoder Release",
      juce::NormalisableRange<float>(5.0f, 500.0f, 1.0f, 0.5f), 50.0f, "ms"));

  layout.add(std::make_unique<juce::AudioParameterFloat>(
      "VoCoderMix", "VoCoder Mix",
      juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 1.0f));

  return layout;
}

//==============================================================================
void AudioEngine::prepareToPlay(double sampleRate,
                                int samplesPerBlockExpected) {
  // CRITICAL: Ensure sample rate is valid before using it
  if (sampleRate <= 0) {
    juce::Logger::writeToLog(
        "AudioEngine::prepareToPlay ERROR: Invalid sample rate received: " +
        juce::String(sampleRate) + ". Using 44100.");
    sampleRate = 44100.0;
  }
  if (samplesPerBlockExpected <= 0) {
    juce::Logger::writeToLog(
        "AudioEngine::prepareToPlay ERROR: Invalid block size received: " +
        juce::String(samplesPerBlockExpected) + ". Using 512.");
    samplesPerBlockExpected = 512;
  }

  currentSampleRate = sampleRate;
  currentBlockSize = samplesPerBlockExpected;
  preparedMaxBlockSize = samplesPerBlockExpected;
  preparedChannels = 2;
  samplePosition = 0;  // Reset sample position

  // Prepare shared transport clock (H6)
  transport.prepare(currentSampleRate, static_cast<double>(bpm), 4);
  transport.reset();

  // Pre-allocate callback scratch buffers (H18)
  scratchInputBuffer.setSize(preparedChannels, preparedMaxBlockSize, false, true, false);
  scratchMixedTracksBuffer.setSize(preparedChannels, preparedMaxBlockSize, false, true, false);
  scratchTrackSegmentBuffer.setSize(preparedChannels, preparedMaxBlockSize, false, true, false);
  scratchDirectMonitorBuffer.setSize(preparedChannels, preparedMaxBlockSize, false, true, false);

  // Reset parameter smoothers (~15 ms ramp, M16)
  constexpr double kSmoothSeconds = 0.015;
  smoothedMainVolume.reset(currentSampleRate, kSmoothSeconds);
  smoothedMainVolume.setCurrentAndTargetValue(mainVolume);
  smoothedInputGain.reset(currentSampleRate, kSmoothSeconds);
  smoothedInputGain.setCurrentAndTargetValue(inputGain);
  smoothedInputRouteVolume.reset(currentSampleRate, kSmoothSeconds);
  smoothedInputRouteVolume.setCurrentAndTargetValue(inputRouteVolume);

  // Reset limiter envelope (H20)
  limiterEnvelope = 1.0f;
  publishedEngineState.limiterActive.store(false, std::memory_order_relaxed);
  metronomeClickPos = -1;
  metronomeClickIsAccent = false;

  juce::Logger::writeToLog("AudioEngine::prepareToPlay - Sample Rate: " +
                           juce::String(currentSampleRate) +
                           ", Block Size: " + juce::String(currentBlockSize));

  // Prepare input effects
  if (inputEffects)
    inputEffects->prepareToPlay(samplesPerBlockExpected, currentSampleRate);

  // Prepare metronome buffer
  generateMetronomeSamples();  // Generate based on initial BPM and new sample
                               // rate

  // Prepare loop tracks and their effects processors
  for (int i = 0; i < NUM_TRACKS; ++i) {
    if (loopTracks[i])
      loopTracks[i]->prepareToPlay(samplesPerBlockExpected, currentSampleRate);
    if (trackEffects[i])
      trackEffects[i]->prepareToPlay(samplesPerBlockExpected,
                                     currentSampleRate);
  }

  // Update BPM-dependent calculations for all components
  setBPM(bpm);  // Re-calculate samplesPerBeat and update tracks/effects

  // Provide track buffers AFTER tracks are prepared
  provideTrackBuffersToEffects();

  // Do NOT re-initialize effect parameters on prepareToPlay() (H17):
  // audio device restarts must preserve the user's current effect settings.
  // Defaults are applied once when each EffectsProcessor is constructed.
}

void AudioEngine::generateMetronomeSamples() {
  // Generate regular click (1 kHz) and beat-1 accent click (1.6 kHz)
  const int clickLength =
      static_cast<int>(currentSampleRate * 0.05);  // 50ms click
  metronomeBuffer.setSize(2, clickLength);
  metronomeBuffer.clear();
  metronomeAccentBuffer.setSize(2, clickLength);
  metronomeAccentBuffer.clear();

  const float amplitude = 0.8f;
  const float regularFreq = 1000.0f;
  const float accentFreq = 1600.0f;

  const double regularDelta =
      2.0 * juce::MathConstants<double>::pi * regularFreq / currentSampleRate;
  const double accentDelta =
      2.0 * juce::MathConstants<double>::pi * accentFreq / currentSampleRate;
  double regularAngle = 0.0;
  double accentAngle = 0.0;

  for (int i = 0; i < clickLength; ++i) {
    const float envelope = 1.0f - (static_cast<float>(i) / clickLength);
    const float regularSample =
        static_cast<float>(std::sin(regularAngle) * amplitude) * envelope;
    const float accentSample =
        static_cast<float>(std::sin(accentAngle) * amplitude) * envelope;

    for (int channel = 0; channel < metronomeBuffer.getNumChannels();
         ++channel) {
      metronomeBuffer.setSample(channel, i, regularSample);
      metronomeAccentBuffer.setSample(channel, i, accentSample);
    }

    regularAngle += regularDelta;
    accentAngle += accentDelta;
  }
}

void AudioEngine::getNextAudioBlock(
    const juce::AudioSourceChannelInfo& bufferToFill) {
  // Create a temporary MidiBuffer (usually empty for audio sources).
  juce::MidiBuffer emptyMidiBuffer;

  processBlock(*bufferToFill.buffer, emptyMidiBuffer);
  return;
}

void AudioEngine::processMetronome(juce::AudioBuffer<float>& buffer,
                                   int startSample, int numSamples) {
  const double spb = transport.getSamplesPerBeat();
  if (spb <= 0.0 || metronomeBuffer.getNumSamples() <= 0) return;

  const int numChannels = buffer.getNumChannels();
  const int beatsPerBar = transport.getBeatsPerBar();
  double curSamplePos = transport.getSamplePosition();

  for (int i = 0; i < numSamples; ++i) {
    const double beatIndexDouble = curSamplePos / spb;
    const double prevBeatIndexDouble = (curSamplePos - 1.0) / spb;
    const int64_t curBeat = static_cast<int64_t>(std::floor(beatIndexDouble));
    const int64_t prevBeat =
        (curSamplePos <= 0.0) ? -1 : static_cast<int64_t>(std::floor(prevBeatIndexDouble));

    // Trigger click on exact beat boundary (continues across block borders, M15)
    if (curBeat > prevBeat) {
      metronomeClickPos = 0;
      const int beatInBar =
          static_cast<int>(curBeat % static_cast<int64_t>(beatsPerBar));
      metronomeClickIsAccent = (beatInBar == 0);
    }

    if (metronomeClickPos >= 0) {
      const auto& clickBuf =
          metronomeClickIsAccent ? metronomeAccentBuffer : metronomeBuffer;
      if (metronomeClickPos < clickBuf.getNumSamples()) {
        for (int ch = 0; ch < numChannels; ++ch) {
          const int srcCh = juce::jmin(ch, clickBuf.getNumChannels() - 1);
          buffer.addSample(ch, startSample + i,
                           clickBuf.getSample(srcCh, metronomeClickPos) *
                               metronomeVolume);
        }
        ++metronomeClickPos;
      } else {
        metronomeClickPos = -1;
      }
    }

    curSamplePos += 1.0;
  }
}

void AudioEngine::releaseResources() {
  // Release resources for loop tracks
  for (int i = 0; i < NUM_TRACKS; ++i) {
    if (loopTracks[i] != nullptr) loopTracks[i]->releaseResources();
  }

  // Release resources for effects processors
  if (inputEffects != nullptr) inputEffects->releaseResources();

  for (int i = 0; i < NUM_TRACKS; ++i) {
    if (trackEffects[i] != nullptr) trackEffects[i]->releaseResources();
  }
}

//==============================================================================
bool AudioEngine::startRecording(int trackIndex) {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    // Log the operation for debugging
    logTrackOperation(trackIndex, "Starting recording");

    // If track is already playing, this is an overdub request
    bool isOverdub = loopTracks[trackIndex]->isPlaying();

    if (isOverdub) {
      // For overdubbing, we need special handling
      return loopTracks[trackIndex]->startOverdubbing();
    } else {
      // Normal recording start
      return loopTracks[trackIndex]->startRecording(bpm, currentSampleRate);
    }
  }
  juce::Logger::writeToLog("ERROR: startRecording called with invalid index: " +
                           juce::String(trackIndex));
  return false;
}

void AudioEngine::stopRecording(int trackIndex) {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    // Check if this is actually an overdub operation being stopped
    bool wasOverdubbing = loopTracks[trackIndex]->isOverdubbing();

    if (wasOverdubbing) {
      // Stop overdubbing specifically
      loopTracks[trackIndex]->stopOverdubbing();
    } else {
      // Regular recording stop
      if (!loopTracks[trackIndex]->isLoopFinished()) {
        loopTracks[trackIndex]->fillRemainingWithSilence();
      }
      loopTracks[trackIndex]->stopRecording();
    }
  }
}

void AudioEngine::earlyStopRecordingAndPlay(int trackIndex) {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    // 1. Stop recording but maintain position
    loopTracks[trackIndex]->stopRecordingButMaintainPosition();

    // 2. Fill the rest of the loop with silence
    loopTracks[trackIndex]->fillRemainingWithSilence();

    // 3. Mark loop as complete
    loopTracks[trackIndex]->completeLoopCycle();

    // 4. Start playback from CURRENT position (critical change)
    loopTracks[trackIndex]->startPlaybackFromCurrentPosition();
  }
}

void AudioEngine::startOverdubbingAfterRecording(int trackIndex) {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    // Make sure the loop is properly finished
    loopTracks[trackIndex]->completeLoopCycle();

    // Stop recording
    loopTracks[trackIndex]->stopRecording();

    // Start playback from the beginning
    loopTracks[trackIndex]->startPlayback();

    // Remove the delay and start overdubbing immediately - this was causing
    // state inconsistency
    loopTracks[trackIndex]->startOverdubbing();

    // Log for debugging
    juce::Logger::writeToLog("Auto-transitioned to overdub mode");
  }
}

bool AudioEngine::isTrackOverdubbing(int trackIndex) const {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    return loopTracks[trackIndex]->isOverdubbing();
  }
  return false;
}

void AudioEngine::startPlayback(int trackIndex) {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    loopTracks[trackIndex]->startPlayback();
  }
}

void AudioEngine::stopPlayback(int trackIndex) {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    loopTracks[trackIndex]->stopPlayback();
  }
}

void AudioEngine::clearTrack(int trackIndex) {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    loopTracks[trackIndex]->clear();
  }
}

bool AudioEngine::isTrackPlaying(int trackIndex) const {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    return loopTracks[trackIndex]->isPlaying();
  }
  return false;
}

bool AudioEngine::isTrackRecording(int trackIndex) const {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    return loopTracks[trackIndex]->isRecording();
  }
  return false;
}

float AudioEngine::getTrackProgress(int trackIndex) const {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    return loopTracks[trackIndex]->getPlaybackProgress();
  }
  return 0.0f;
}

int AudioEngine::getTrackLengthInSamples(int trackIndex) const {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    return loopTracks[trackIndex]->getLengthInSamples();
  }
  return 0;
}

void AudioEngine::setTrackVolume(int trackIndex, float volume) {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    loopTracks[trackIndex]->setVolume(volume);
  }
}

void AudioEngine::setTrackMute(int trackIndex, bool mute) {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    loopTracks[trackIndex]->setMute(mute);
  }
}

bool AudioEngine::isTrackMute(int trackIndex) const {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    return loopTracks[trackIndex]->getMute();
  }
  return false;
}

// Add the new getTrackVolume method after the existing setTrackVolume method
float AudioEngine::getTrackVolume(int trackIndex) const {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    return loopTracks[trackIndex]->getVolume();
  }
  return 0.8f;  // Default volume if track index is invalid
}

//==============================================================================
void AudioEngine::setMetronomeActive(bool active) { metronomeActive = active; }

void AudioEngine::setMetronomeVolume(float volume) { metronomeVolume = volume; }

bool AudioEngine::isMetronomeActive() const { return metronomeActive; }

float AudioEngine::getMetronomeVolume() const { return metronomeVolume; }

//==============================================================================
void AudioEngine::setBPM(int newBpm) {
  if (newBpm <= 0) {
    juce::Logger::writeToLog(
        "AudioEngine::setBPM WARNING: Invalid BPM received: " +
        juce::String(newBpm) + ". Ignoring.");
    return;
  }

  const bool bpmChanged = (newBpm != bpm);
  bpm = newBpm;
  juce::Logger::writeToLog("AudioEngine::setBPM - BPM set to: " +
                           juce::String(bpm));

  if (bpmChanged) {
    bool anyHasContent = false;
    for (int i = 0; i < NUM_TRACKS; ++i) {
      if (loopTracks[i] && loopTracks[i]->hasContent()) {
        anyHasContent = true;
        break;
      }
    }
    if (anyHasContent) {
      juce::Logger::writeToLog("Loops keep their original tempo");
    }
  }

  // Recalculate samples per beat based on the potentially updated sample rate
  transport.setBpm(static_cast<double>(bpm));
  if (currentSampleRate > 0) {
    samplesPerBeat =
        static_cast<int>(juce::roundToInt(transport.getSamplesPerBeat()));
    juce::Logger::writeToLog(
        "AudioEngine::setBPM - Calculated samplesPerBeat: " +
        juce::String(samplesPerBeat));
  } else {
    samplesPerBeat = 0;  // Invalid state
    juce::Logger::writeToLog(
        "AudioEngine::setBPM - Warning: Sample rate is zero, cannot calculate "
        "samplesPerBeat.");
  }

  // Update metronome sample if active
  if (metronomeActive) {
    generateMetronomeSamples();
  }

  // Update loop tracks with the new BPM and current sample rate
  for (int i = 0; i < NUM_TRACKS; ++i) {
    if (loopTracks[i]) {
      loopTracks[i]->updateBPM(bpm, currentSampleRate);
    }
    // Also update track effects processors with the new tempo info
    if (trackEffects[i]) {
      // Pass loop length from the track if available, otherwise 0
      int loopLen = loopTracks[i] ? loopTracks[i]->getLengthInSamples() : 0;
      trackEffects[i]->updateTrackTempo(i, bpm, currentSampleRate, loopLen);
    }
  }
  // Tempo flows to all effects (input and track) via ProcessContext::samplesPerBeat
  // on every audio block (Plan 06, A2). No separate input updateTrackTempo call needed.
}

int AudioEngine::getBPM() const { return bpm; }

void AudioEngine::setMainVolume(float volume) {
  mainVolume = juce::jlimit(0.0f, 1.0f, volume);
  smoothedMainVolume.setTargetValue(mainVolume);
}

float AudioEngine::getMainVolume() const { return mainVolume; }

void AudioEngine::setInputGain(float gain) {
  // Constrain the gain value between 0.0 and 1.0
  inputGain = juce::jlimit(0.0f, 1.0f, gain);
  smoothedInputGain.setTargetValue(inputGain);
}

float AudioEngine::getInputGain() const { return inputGain; }

//==============================================================================

// Add methods to enable/disable the specific effects we're focusing on
void AudioEngine::enableInputEffect(const juce::String& effectName,
                                    bool enable) {
  if (inputEffects != nullptr)
    inputEffects->enableNamedEffect(effectName, enable);

  // Debug log
  juce::Logger::writeToLog("Input effect " + effectName +
                           (enable ? " enabled" : " disabled"));
}

void AudioEngine::enableTrackEffect(int trackIndex,
                                    const juce::String& effectName,
                                    bool enable) {
  // Check track index validity
  if (!isTrackIndexValid(trackIndex)) {
    juce::Logger::writeToLog("WARNING: Invalid track index " +
                             juce::String(trackIndex) +
                             " in enableTrackEffect");
    return;
  }

  // Check if track effect exists
  if (trackEffects[trackIndex] == nullptr) {
    juce::Logger::writeToLog(
        "WARNING: Track effect processor is null for track " +
        juce::String(trackIndex));
    return;
  }

  // Enable/disable the track effect
  juce::Logger::writeToLog((enable ? "Enabling" : "Disabling") +
                           juce::String(" track effect '") + effectName +
                           "' for track " + juce::String(trackIndex));

  trackEffects[trackIndex]->enableNamedEffect(effectName, enable);
}

namespace {
struct ParsedProjectData {
  float mainVolume = 0.75f;
  float inputGain = 0.75f;
  int bpm = 120;
  bool metronomeActive = false;
  float metronomeVolume = 0.7f;
  std::unique_ptr<juce::XmlElement> inputEffectsXml;
  static constexpr int kNumTracks = 5;
  std::array<bool, kNumTracks> hasTrackData{};
  std::array<LoopTrack::TrackProjectData, kNumTracks> tracks{};
};

juce::Result parseProjectXml(const juce::XmlElement* xml, double sampleRate,
                             ParsedProjectData& outData) {
  if (xml == nullptr)
    return juce::Result::fail("Project XML is empty or invalid.");

  if (!xml->hasTagName("JUCELoopStationProject")) {
    return juce::Result::fail(
        "Invalid project file: expected root tag 'JUCELoopStationProject', got '" +
        xml->getTagName() + "'.");
  }

  outData = ParsedProjectData{};
  outData.mainVolume = juce::jlimit(
      0.0f, 1.0f, static_cast<float>(xml->getDoubleAttribute("mainVolume", 0.75)));
  if (!std::isfinite(outData.mainVolume)) outData.mainVolume = 0.75f;

  outData.inputGain = juce::jlimit(
      0.0f, 1.0f, static_cast<float>(xml->getDoubleAttribute("inputGain", 0.75)));
  if (!std::isfinite(outData.inputGain)) outData.inputGain = 0.75f;

  outData.bpm = juce::jlimit(20, 300, xml->getIntAttribute("bpm", 120));
  outData.metronomeActive = xml->getBoolAttribute("metronomeActive", false);
  outData.metronomeVolume = juce::jlimit(
      0.0f, 1.0f,
      static_cast<float>(xml->getDoubleAttribute("metronomeVolume", 0.7)));
  if (!std::isfinite(outData.metronomeVolume)) outData.metronomeVolume = 0.7f;

  if (auto* inputEffectsXml = xml->getChildByName("InputEffects")) {
    outData.inputEffectsXml =
        std::make_unique<juce::XmlElement>(*inputEffectsXml);
  }

  if (auto* tracksXml = xml->getChildByName("Tracks")) {
    for (auto* trackXml : tracksXml->getChildIterator()) {
      if (!trackXml->hasTagName("Track")) continue;

      const int index = trackXml->getIntAttribute("index", -1);
      if (index < 0 || index >= ParsedProjectData::kNumTracks) {
        return juce::Result::fail("Project contains invalid track index: " +
                                  juce::String(index) + ".");
      }

      auto trackResult = LoopTrack::parseFromXml(trackXml, sampleRate,
                                                 outData.tracks[index]);
      if (trackResult.failed()) {
        return juce::Result::fail("Track " + juce::String(index + 1) + ": " +
                                  trackResult.getErrorMessage());
      }
      outData.hasTrackData[index] = true;
    }
  }

  return juce::Result::ok();
}
}  // namespace

//==============================================================================
juce::Result AudioEngine::saveProject(const juce::File& file) {
  auto xmlProject =
      std::make_unique<juce::XmlElement>("JUCELoopStationProject");
  saveState(xmlProject.get());

  juce::TemporaryFile temp(file);
  if (!xmlProject->writeTo(temp.getFile())) {
    return juce::Result::fail("Could not write " +
                              temp.getFile().getFullPathName());
  }
  if (!temp.overwriteTargetFileWithTemporary()) {
    return juce::Result::fail("Could not replace " + file.getFullPathName());
  }

  return juce::Result::ok();
}

juce::Result AudioEngine::loadProject(const juce::File& file,
                                      juce::String* recoveryNotice) {
  if (recoveryNotice != nullptr) recoveryNotice->clear();

  if (!file.existsAsFile()) {
    return juce::Result::fail("Project file does not exist: " +
                              file.getFullPathName());
  }

  const juce::String content = file.loadFileAsString();
  if (content.trim().isEmpty())
    return juce::Result::fail("Project file is empty.");

  // Check for projects that were appended multiple times (old save bug C2).
  juce::Array<int> xmlHeaderPositions;
  int searchFrom = 0;
  while (true) {
    const int pos = content.indexOf(searchFrom, "<?xml");
    if (pos < 0) break;
    xmlHeaderPositions.add(pos);
    searchFrom = pos + 5;
  }

  ParsedProjectData parsed;
  bool loadedFromMultipleHeaders = false;

  if (xmlHeaderPositions.size() > 1) {
    juce::String lastError = "No valid project document found in file.";
    bool foundValid = false;

    for (int i = xmlHeaderPositions.size() - 1; i >= 0; --i) {
      const juce::String candidate = content.substring(xmlHeaderPositions[i]);
      if (auto xml = juce::XmlDocument::parse(candidate)) {
        auto result = parseProjectXml(xml.get(), currentSampleRate, parsed);
        if (result.wasOk()) {
          foundValid = true;
          loadedFromMultipleHeaders = true;
          break;
        }
        lastError = result.getErrorMessage();
      }
    }

    if (!foundValid)
      return juce::Result::fail("Could not recover project file: " + lastError);
  } else {
    auto xmlProject = juce::XmlDocument::parse(content);
    if (xmlProject == nullptr)
      return juce::Result::fail("Project file is not valid XML.");

    auto result = parseProjectXml(xmlProject.get(), currentSampleRate, parsed);
    if (result.failed()) return result;
  }

  // Stop and clear all tracks before applying the validated project data.
  for (int i = 0; i < NUM_TRACKS; ++i) {
    if (loopTracks[i] != nullptr) loopTracks[i]->clear();
  }

  mainVolume = parsed.mainVolume;
  inputGain = parsed.inputGain;
  metronomeActive = parsed.metronomeActive;
  metronomeVolume = parsed.metronomeVolume;
  setBPM(parsed.bpm);

  if (inputEffects != nullptr) {
    if (parsed.inputEffectsXml != nullptr) {
      inputEffects->loadFromXml(parsed.inputEffectsXml.get());
    } else {
      juce::XmlElement emptyInputEffects("InputEffects");
      inputEffects->loadFromXml(&emptyInputEffects);
    }
  }

  for (int i = 0; i < NUM_TRACKS; ++i) {
    if (loopTracks[i] != nullptr && parsed.hasTrackData[i]) {
      loopTracks[i]->applyProjectData(parsed.tracks[i]);
    }
  }

  if (loadedFromMultipleHeaders) {
    const juce::String notice =
        "This project file contained multiple saved sessions (from an older "
        "version). The last complete session was loaded without modifying the "
        "original file. Save the project to clean up the file.";
    juce::Logger::writeToLog("WARNING: " + notice);
    if (recoveryNotice != nullptr) *recoveryNotice = notice;
  }

  return juce::Result::ok();
}

juce::Result AudioEngine::exportAudio(const juce::File& file, bool isMP3) {
  const int numChannels = 2;
  juce::int64 maxLength = 0;

  // Find the longest track that actually has recorded content
  for (const auto& track : loopTracks) {
    if (track != nullptr && track->hasContent() &&
        track->getLengthInSamples() > maxLength) {
      maxLength = track->getLengthInSamples();
    }
  }

  // If there's nothing to export, return a readable failure
  if (maxLength == 0)
    return juce::Result::fail("There is nothing to export.");

#if !JUCE_USE_LAME_AUDIO_FORMAT
  if (isMP3)
    return juce::Result::fail("MP3 export is not available in this build.");
#endif

  juce::TemporaryFile temp(file);
  auto stream = temp.getFile().createOutputStream();
  if (stream == nullptr)
    return juce::Result::fail("Could not open " +
                              temp.getFile().getFullPathName());

  std::unique_ptr<juce::AudioFormatWriter> writer;
  if (isMP3) {
#if JUCE_USE_LAME_AUDIO_FORMAT
    juce::MP3AudioFormat mp3Format;
    writer.reset(mp3Format.createWriterFor(stream.get(), currentSampleRate,
                                           numChannels, 24, {}, 0));
#endif
  } else {
    juce::WavAudioFormat wavFormat;
    writer.reset(wavFormat.createWriterFor(stream.get(), currentSampleRate,
                                           numChannels, 24, {}, 0));
  }

  if (writer == nullptr)
    return juce::Result::fail("Could not create the audio writer.");

  stream.release();  // The writer owns the stream now.

  // Create a buffer for the mixed output
  juce::AudioBuffer<float> mixBuffer(numChannels, static_cast<int>(maxLength));
  mixBuffer.clear();

  // Mix all tracks into the buffer
  for (auto& track : loopTracks) {
    if (track != nullptr)
      track->mixToBuffer(mixBuffer, 0, static_cast<int>(maxLength));
  }

  // Apply track effects
  for (auto& fx : trackEffects) {
    if (fx != nullptr) fx->process(mixBuffer);
  }

  // Apply main volume
  mixBuffer.applyGain(mainVolume);

  // Write to the temporary file
  const bool wroteOk = writer->writeFromAudioSampleBuffer(
      mixBuffer, 0, mixBuffer.getNumSamples());
  writer.reset();  // Flush and close before replacing target file.

  if (!wroteOk)
    return juce::Result::fail("Failed while writing audio data to " +
                              file.getFullPathName());

  if (!temp.overwriteTargetFileWithTemporary())
    return juce::Result::fail("Could not replace " + file.getFullPathName());

  return juce::Result::ok();
}

//==============================================================================
// NEW: Implementation of isLoopFinished, delegates to the LoopTrack instance.
// Assumes LoopTrack class has a isLoopFinished() method.
bool AudioEngine::isLoopFinished(int trackIndex) const {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    return loopTracks[trackIndex]->isLoopFinished();
  }
  return false;
}

// NEW: Get recording progress for visualization during recording
float AudioEngine::getRecordingProgress(int trackIndex) const {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    // Get recording position progress from the track
    return loopTracks[trackIndex]->getRecordingProgress();
  }
  return 0.0f;
}

//==============================================================================
// NEW: Track settings methods
void AudioEngine::setTrackLoopLength(int trackIndex, int beats) {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    loopTracks[trackIndex]->setLoopLengthInBeats(beats);

    // If track is empty and not recording, immediately apply the new loop
    // length calculation. Otherwise the new value takes effect on the next
    // recording.
    if (!loopTracks[trackIndex]->hasContent() &&
        !loopTracks[trackIndex]->isRecording() &&
        !loopTracks[trackIndex]->isOverdubbing()) {
      loopTracks[trackIndex]->updateBPM(bpm, currentSampleRate);
    }
  }
}

int AudioEngine::getTrackLoopLength(int trackIndex) const {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    return loopTracks[trackIndex]->getLoopLengthInBeats();
  }
  return 16;  // Default to 16 beats if invalid track index
}

void AudioEngine::setTrackSyncToTempo(int trackIndex, bool syncEnabled) {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    loopTracks[trackIndex]->setSynchronizedToTempo(syncEnabled);
  }
}

bool AudioEngine::getTrackSyncToTempo(int trackIndex) const {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    return loopTracks[trackIndex]->isSynchronizedToTempo();
  }
  return true;  // Default to true if invalid track index
}

// NEW: Track pan control
void AudioEngine::setTrackPan(int trackIndex, float pan) {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    loopTracks[trackIndex]->setPan(pan);
  }
}

float AudioEngine::getTrackPan(int trackIndex) const {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    return loopTracks[trackIndex]->getPan();
  }
  return 0.0f;  // Default to center if invalid track index
}

// NEW: Track input monitoring
void AudioEngine::setTrackInputMonitoring(int trackIndex, bool enabled) {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    loopTracks[trackIndex]->setInputMonitoring(enabled);
  }
}

bool AudioEngine::getTrackInputMonitoring(int trackIndex) const {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    return loopTracks[trackIndex]->isInputMonitoringEnabled();
  }
  return false;  // Default to false if invalid track index
}

bool AudioEngine::hasContent(int trackIndex) const {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    return loopTracks[trackIndex]->hasContent();
  return false;
}

//==============================================================================
void AudioEngine::processInputEffects(juce::AudioBuffer<float>& buffer) {
  // Process input effects
  if (inputEffects != nullptr) {
    inputEffects->process(buffer);
  }

  // Now apply track effects if applicable
  int currentSelectedTrack =
      -1;  // You need a way to determine which track is selected

  // If we have a selected track and it's playing, process its effects
  if (currentSelectedTrack >= 0 && currentSelectedTrack < NUM_TRACKS &&
      loopTracks[currentSelectedTrack] &&
      loopTracks[currentSelectedTrack]->isPlaying()) {
    if (trackEffects[currentSelectedTrack] != nullptr) {
      // Apply track effects to the buffer
      trackEffects[currentSelectedTrack]->process(buffer);
    }
  }
}

void AudioEngine::updateTracks() {
  // Called after processing each block to update track states
  for (auto& track : loopTracks) {
    // Loop completion checks and state updates happen here
  }
}

//==============================================================================
void AudioEngine::saveState(juce::XmlElement* xml) const {
  if (xml == nullptr) return;

  // Save global settings
  xml->setAttribute("mainVolume", mainVolume);
  xml->setAttribute("inputGain", inputGain);
  xml->setAttribute("bpm", bpm);
  xml->setAttribute("metronomeActive", metronomeActive);
  xml->setAttribute("metronomeVolume", metronomeVolume);

  // Save input effects
  auto* inputEffectsXml = xml->createNewChildElement("InputEffects");
  if (inputEffects != nullptr) inputEffects->saveToXml(inputEffectsXml);

  // Save tracks
  auto* tracksXml = xml->createNewChildElement("Tracks");
  for (int i = 0; i < NUM_TRACKS; ++i) {
    auto* trackXml = tracksXml->createNewChildElement("Track");
    trackXml->setAttribute("index", i);
    loopTracks[i]->saveToXml(trackXml);
  }
}

void AudioEngine::loadState(const juce::XmlElement* xml) {
  ParsedProjectData parsed;
  auto result = parseProjectXml(xml, currentSampleRate, parsed);
  if (result.failed()) {
    juce::Logger::writeToLog("AudioEngine::loadState failed: " +
                             result.getErrorMessage());
    return;
  }

  for (int i = 0; i < NUM_TRACKS; ++i) {
    if (loopTracks[i] != nullptr) loopTracks[i]->clear();
  }

  mainVolume = parsed.mainVolume;
  inputGain = parsed.inputGain;
  metronomeActive = parsed.metronomeActive;
  metronomeVolume = parsed.metronomeVolume;
  setBPM(parsed.bpm);

  if (inputEffects != nullptr) {
    if (parsed.inputEffectsXml != nullptr) {
      inputEffects->loadFromXml(parsed.inputEffectsXml.get());
    } else {
      juce::XmlElement emptyInputEffects("InputEffects");
      inputEffects->loadFromXml(&emptyInputEffects);
    }
  }

  for (int i = 0; i < NUM_TRACKS; ++i) {
    if (loopTracks[i] != nullptr && parsed.hasTrackData[i]) {
      loopTracks[i]->applyProjectData(parsed.tracks[i]);
    }
  }
}

//==============================================================================
// Undo functionality
bool AudioEngine::undoLastOverdub(int trackIndex) {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    bool success = loopTracks[trackIndex]->undoLastOverdub();
    if (success)
      juce::Logger::writeToLog("Undid last overdub on track " +
                               juce::String(trackIndex + 1));
    return success;
  }
  return false;
}

bool AudioEngine::canUndoTrack(int trackIndex) const {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    return loopTracks[trackIndex]->canUndo();
  }
  return false;
}

// Add the missing processBlock implementation

// This is the main processing callback from the audio device
void AudioEngine::processBlock(juce::AudioBuffer<float>& buffer,
                               juce::MidiBuffer& /*midiMessages*/) {
  juce::ScopedNoDenormals noDenormals;

  const int totalSamples = buffer.getNumSamples();
  if (totalSamples <= 0) return;

  // 1. Drain lock-free command queues at block start (H19)
  drainCommandQueues();

  // 2. Process in chunks <= preparedMaxBlockSize so scratch buffers never
  // allocate and oscillator reads never go out of bounds (H18, M19).
  const int maxChunk =
      (preparedMaxBlockSize > 0) ? preparedMaxBlockSize : totalSamples;
  int offset = 0;
  while (offset < totalSamples) {
    const int chunkSize = juce::jmin(maxChunk, totalSamples - offset);
    processSubBlock(buffer, offset, chunkSize);
    offset += chunkSize;
  }

  // 3. Publish lock-free state snapshots for the UI thread (H19)
  publishState();
}

void AudioEngine::processSubBlock(juce::AudioBuffer<float>& buffer,
                                  int startSample, int numSamples) {
  const int numChannels = buffer.getNumChannels();
  const int workChannels = juce::jmin(numChannels, scratchInputBuffer.getNumChannels());
  if (workChannels <= 0 || numSamples <= 0) return;

  // Guard against unexpected channel/block mismatch without allocating on
  // normal audio callbacks.
  if (scratchInputBuffer.getNumSamples() < numSamples ||
      scratchMixedTracksBuffer.getNumSamples() < numSamples ||
      scratchTrackSegmentBuffer.getNumSamples() < numSamples ||
      scratchDirectMonitorBuffer.getNumSamples() < numSamples) {
    return;
  }

  juce::AudioPlayHead::CurrentPositionInfo posInfo;
  posInfo.bpm = transport.getBpm();
  posInfo.timeSigNumerator = transport.getBeatsPerBar();
  posInfo.timeSigDenominator = 4;
  posInfo.isPlaying = true;
  posInfo.isRecording = false;
  posInfo.timeInSamples = static_cast<juce::int64>(transport.getSamplePosition());
  posInfo.ppqPosition = transport.getBeatPosition();
  posInfo.ppqPositionOfLastBarStart =
      std::fmod(posInfo.ppqPosition, posInfo.timeSigNumerator);
  posInfo.frameRate = juce::AudioPlayHead::FrameRateType::fps25;

  const double currentSamplesPerBeat = transport.getSamplesPerBeat();

  // --- 1. Prepare Input Buffer (using pre-allocated scratchInputBuffer) ---
  for (int ch = 0; ch < workChannels; ++ch) {
    scratchInputBuffer.copyFrom(ch, 0, buffer, ch, startSample, numSamples);
  }
  if (smoothedInputGain.isSmoothing()) {
    for (int i = 0; i < numSamples; ++i) {
      const float g = smoothedInputGain.getNextValue();
      for (int ch = 0; ch < workChannels; ++ch) {
        scratchInputBuffer.setSample(
            ch, i, scratchInputBuffer.getSample(ch, i) * g);
      }
    }
  } else {
    scratchInputBuffer.applyGain(0, numSamples, smoothedInputGain.getCurrentValue());
  }

  // Mix in oscillator with strict bounds checking (M19)
  if (oscillatorEnabled && oscillatorBuffer.getNumSamples() > 0) {
    const int oscSamples = juce::jmin(numSamples, oscillatorBuffer.getNumSamples());
    const int oscChannels =
        juce::jmin(workChannels, oscillatorBuffer.getNumChannels());
    for (int ch = 0; ch < oscChannels; ++ch) {
      scratchInputBuffer.addFrom(ch, 0, oscillatorBuffer, ch, 0, oscSamples);
    }
  }

  juce::AudioBuffer<float> inputView(scratchInputBuffer.getArrayOfWritePointers(),
                                     workChannels, numSamples);

  // Build per-track CarrierViews once per block for VoCoder (H14).
  std::array<VirtualLooper::CarrierView, NUM_TRACKS> carriers{};
  for (int i = 0; i < NUM_TRACKS; ++i) {
    if (loopTracks[i] != nullptr) {
      const auto idx = static_cast<size_t>(i);
      carriers[idx].buffer = loopTracks[i]->getAudioBufferPtr();
      carriers[idx].loopLengthInSamples = loopTracks[i]->getLengthInSamples();
      carriers[idx].playPosition = loopTracks[i]->getCurrentPlayPosition();
      carriers[idx].isPlaying =
          loopTracks[i]->isPlaying() && loopTracks[i]->hasContent();
    }
  }

  // --- 2. Process Input Effects ---
  if (inputEffects != nullptr) {
    std::array<juce::AudioBuffer<float>*, NUM_TRACKS> trackBufs{nullptr};
    for (int i = 0; i < NUM_TRACKS; ++i) {
      if (loopTracks[i] != nullptr)
        trackBufs[static_cast<size_t>(i)] = loopTracks[i]->getAudioBufferPtr();
    }
    inputEffects->setTrackAudioBuffers(trackBufs);
    inputEffects->setCarrierViews(carriers);

    VirtualLooper::ProcessContext inputCtx;
    inputCtx.sampleRate = currentSampleRate;
    inputCtx.samplesPerBeat = currentSamplesPerBeat;
    inputCtx.beatPosition = posInfo.ppqPosition;
    inputCtx.loopLengthInSamples = 0;
    inputCtx.loopPosition = 0;
    inputCtx.preRenderedLoop = nullptr;
    inputCtx.trackIndex = -1;
    inputCtx.carriers = carriers;
    inputEffects->process(inputView, inputCtx);
  }

  // --- 3. Clear this slice of the output buffer ---
  for (int ch = 0; ch < numChannels; ++ch) {
    buffer.clear(ch, startSample, numSamples);
  }

  // --- 4. Track Processing (Playback & Effects) ---
  scratchMixedTracksBuffer.clear(0, numSamples);
  juce::AudioBuffer<float> mixedTracksView(
      scratchMixedTracksBuffer.getArrayOfWritePointers(), workChannels,
      numSamples);
  juce::AudioBuffer<float> trackSegmentView(
      scratchTrackSegmentBuffer.getArrayOfWritePointers(), workChannels,
      numSamples);

  for (int i = 0; i < NUM_TRACKS; ++i) {
    if (loopTracks[i] && loopTracks[i]->isPlaying() &&
        loopTracks[i]->hasContent()) {
      const int trackPlayPosition = loopTracks[i]->getCurrentPlayPosition();
      const juce::AudioBuffer<float>& fullLoopBuffer =
          loopTracks[i]->getLoopBuffer();
      const int loopLengthInSamples = loopTracks[i]->getLengthInSamples();

      if (loopLengthInSamples > 0 &&
          fullLoopBuffer.getNumSamples() >= loopLengthInSamples) {
        trackSegmentView.clear();

        // 1. Get the raw audio segment for this block
        loopTracks[i]->getPlaybackSegment(trackSegmentView, numSamples);

        // 2. Process Track Effects
        if (trackEffects[i]) {
          trackEffects[i]->setCarrierViews(carriers);
          trackEffects[i]->processTrackEffects(
              i, fullLoopBuffer, trackSegmentView, numSamples,
              trackPlayPosition, loopLengthInSamples, currentSamplesPerBeat,
              posInfo);

          VirtualLooper::ProcessContext trackCtx;
          trackCtx.sampleRate = currentSampleRate;
          trackCtx.samplesPerBeat = currentSamplesPerBeat;
          trackCtx.beatPosition = posInfo.ppqPosition;
          trackCtx.loopLengthInSamples = loopLengthInSamples;
          trackCtx.loopPosition = trackPlayPosition;
          trackCtx.preRenderedLoop = &fullLoopBuffer;
          trackCtx.trackIndex = i;
          trackCtx.carriers = carriers;
          trackEffects[i]->process(trackSegmentView, trackCtx);
        }

        // 3. Apply Track Volume and Pan
        float vol = loopTracks[i]->getVolume();
        if (loopTracks[i]->getMute()) vol = 0.0f;
        trackSegmentView.applyGain(vol);
        if (workChannels >= 2) {
          loopTracks[i]->applyPanToBuffer(trackSegmentView.getWritePointer(0),
                                          trackSegmentView.getWritePointer(1),
                                          numSamples);
        }

        // 4. Meter
        loopTracks[i]->setCurrentRMSLevel(trackSegmentView, numSamples);

        // 5. Mix into combined track buffer
        for (int ch = 0; ch < workChannels; ++ch) {
          mixedTracksView.addFrom(ch, 0, trackSegmentView, ch, 0, numSamples);
        }
      }
    }
  }

  // --- 5. Process Recording with sample-accurate loop-end split (C6) ---
  for (int i = 0; i < NUM_TRACKS; ++i) {
    if (loopTracks[i] == nullptr) continue;

    const bool isInitialRec =
        loopTracks[i]->isRecording() && !loopTracks[i]->isOverdubbing();
    const bool isOverdub = loopTracks[i]->isOverdubbing();

    if (isInitialRec) {
      const int loopLen = loopTracks[i]->getLengthInSamples();
      const int recPos = loopTracks[i]->getRecordPosition();
      const int remainingToEnd = loopLen - recPos;

      if (loopLen > 0 && remainingToEnd > 0 && remainingToEnd <= numSamples) {
        // Record up to exact loop boundary
        loopTracks[i]->processRecording(inputView, 0, remainingToEnd);

        // Transition immediately on the audio thread (no UI timer dependency)
        loopTracks[i]->transitionAfterRecordingComplete(
            afterRecordMode.load(std::memory_order_relaxed));

        // Process remainder of block in new state (Overdubbing or Playing)
        const int remainder = numSamples - remainingToEnd;
        if (remainder > 0) {
          if (loopTracks[i]->isOverdubbing()) {
            loopTracks[i]->processRecording(inputView, remainingToEnd, remainder);
          }
          if (loopTracks[i]->isPlaying()) {
            loopTracks[i]->advancePlayhead(remainder);
          }
        }
        continue;
      }

      loopTracks[i]->processRecording(inputView, 0, numSamples);
    } else if (isOverdub) {
      loopTracks[i]->processRecording(inputView, 0, numSamples);
    }

    // Advance playhead for tracks that were already playing
    if (loopTracks[i]->isPlaying()) {
      loopTracks[i]->advancePlayhead(numSamples);
    }
  }

  // --- 6. Mix Metronome (continuous across block borders, M15) ---
  if (metronomeActive) {
    processMetronome(mixedTracksView, 0, numSamples);
  }

  // --- 7. Final Output Stage ---
  for (int ch = 0; ch < numChannels; ++ch) {
    const int srcCh = juce::jmin(ch, workChannels - 1);
    buffer.addFrom(ch, startSample, mixedTracksView, srcCh, 0, numSamples);
  }

  if (directMonitoringEnabled) {
    for (int ch = 0; ch < workChannels; ++ch) {
      scratchDirectMonitorBuffer.copyFrom(ch, 0, inputView, ch, 0, numSamples);
    }
    if (smoothedInputRouteVolume.isSmoothing()) {
      for (int i = 0; i < numSamples; ++i) {
        const float g = smoothedInputRouteVolume.getNextValue();
        for (int ch = 0; ch < workChannels; ++ch) {
          scratchDirectMonitorBuffer.setSample(
              ch, i, scratchDirectMonitorBuffer.getSample(ch, i) * g);
        }
      }
    } else {
      scratchDirectMonitorBuffer.applyGain(
          0, numSamples, smoothedInputRouteVolume.getCurrentValue());
    }
    for (int ch = 0; ch < numChannels; ++ch) {
      const int srcCh = juce::jmin(ch, workChannels - 1);
      buffer.addFrom(ch, startSample, scratchDirectMonitorBuffer, srcCh, 0,
                     numSamples);
    }
  }

  // Smoothed main volume (M16)
  if (smoothedMainVolume.isSmoothing()) {
    for (int i = 0; i < numSamples; ++i) {
      const float g = smoothedMainVolume.getNextValue();
      for (int ch = 0; ch < numChannels; ++ch) {
        buffer.setSample(ch, startSample + i,
                         buffer.getSample(ch, startSample + i) * g);
      }
    }
  } else {
    buffer.applyGain(startSample, numSamples,
                     smoothedMainVolume.getCurrentValue());
  }

  // NaN/Inf sanitization + -1 dBFS limiter (H20)
  applyOutputProtection(buffer, startSample, numSamples);

  // --- 8. Update State & Levels ---
  transport.advance(numSamples);
  samplePosition = static_cast<juce::int64>(transport.getSamplePosition());

  const float rawInputLevel = inputView.getMagnitude(0, numSamples);
  inputLevelSmoothing = 0.8f * inputLevelSmoothing + 0.2f * rawInputLevel;
  currentInputLevel = inputLevelSmoothing;

  const float rawOutputLevel = buffer.getMagnitude(startSample, numSamples);
  outputLevelSmoothing = 0.8f * outputLevelSmoothing + 0.2f * rawOutputLevel;
  currentOutputLevel = outputLevelSmoothing;

  updateTracks();
}

// Add the missing getTrackRealAudioLevel implementation
float AudioEngine::getTrackRealAudioLevel(int trackIndex) const {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS &&
      loopTracks[trackIndex] != nullptr) {
    // Return the smoothed audio level calculated in
    // processPlayback/processRecording
    return loopTracks[trackIndex]->getCurrentAudioLevel();
  }
  return 0.0f;
}

// Implement new methods for named effects
void AudioEngine::enableNamedEffect(const juce::String& effectName,
                                    bool enable) {
  if (inputEffects != nullptr) {
    inputEffects->enableNamedEffect(effectName, enable);
    juce::Logger::writeToLog("AudioEngine: Input effect " + effectName +
                             (enable ? " enabled" : " disabled"));
  } else {
    juce::Logger::writeToLog("ERROR: Null inputEffects in enableNamedEffect");
  }
}

bool AudioEngine::isNamedEffectEnabled(const juce::String& effectName) const {
  if (inputEffects != nullptr)
    return inputEffects->isNamedEffectEnabled(effectName);

  juce::Logger::writeToLog("ERROR: Null inputEffects in isNamedEffectEnabled");
  return false;
}

void AudioEngine::setNamedEffectParameter(const juce::String& effectName,
                                          int paramIndex, float value) {
  // Add more detailed logging
  juce::Logger::writeToLog("AudioEngine: Setting input effect " + effectName +
                           " param " + juce::String(paramIndex) + " to value " +
                           juce::String(value));

  if (inputEffects != nullptr) {
    inputEffects->setNamedEffectParameter(effectName, paramIndex, value);
  } else {
    juce::Logger::writeToLog(
        "ERROR: Null inputEffects in setNamedEffectParameter");
  }
}

float AudioEngine::getNamedEffectParameter(const juce::String& effectName,
                                           int paramIndex) const {
  if (inputEffects != nullptr)
    return inputEffects->getNamedEffectParameter(effectName, paramIndex);

  juce::Logger::writeToLog(
      "ERROR: Null inputEffects in getNamedEffectParameter");
  return 0.0f;
}

// Track effect methods with named effects
bool AudioEngine::isNamedEffectEnabled(const juce::String& effectName,
                                       int trackIndex) const {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS &&
      trackEffects[trackIndex] != nullptr)
    return trackEffects[trackIndex]->isNamedEffectEnabled(effectName);

  if (trackIndex < 0 || trackIndex >= NUM_TRACKS)
    juce::Logger::writeToLog("ERROR: Invalid track index " +
                             juce::String(trackIndex) +
                             " in isNamedEffectEnabled");
  else
    juce::Logger::writeToLog("ERROR: Null trackEffect for track " +
                             juce::String(trackIndex) +
                             " in isNamedEffectEnabled");

  return false;
}

void AudioEngine::setTrackNamedEffectParameter(int trackIndex,
                                               const juce::String& effectName,
                                               int paramIndex, float value) {
  // Add more detailed logging
  juce::Logger::writeToLog("AudioEngine: Setting track " +
                           juce::String(trackIndex) + " effect " + effectName +
                           " param " + juce::String(paramIndex) + " to value " +
                           juce::String(value));

  if (trackIndex >= 0 && trackIndex < NUM_TRACKS &&
      trackEffects[trackIndex] != nullptr) {
    trackEffects[trackIndex]->setNamedEffectParameter(effectName, paramIndex,
                                                      value);
  } else {
    if (trackIndex < 0 || trackIndex >= NUM_TRACKS)
      juce::Logger::writeToLog("ERROR: Invalid track index " +
                               juce::String(trackIndex) +
                               " in setTrackNamedEffectParameter");
    else
      juce::Logger::writeToLog("ERROR: Null trackEffect for track " +
                               juce::String(trackIndex) +
                               " in setTrackNamedEffectParameter");
  }
}

float AudioEngine::getTrackNamedEffectParameter(int trackIndex,
                                                const juce::String& effectName,
                                                int paramIndex) const {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS &&
      trackEffects[trackIndex] != nullptr)
    return trackEffects[trackIndex]->getNamedEffectParameter(effectName,
                                                             paramIndex);

  if (trackIndex < 0 || trackIndex >= NUM_TRACKS)
    juce::Logger::writeToLog("ERROR: Invalid track index " +
                             juce::String(trackIndex) +
                             " in getTrackNamedEffectParameter");
  else
    juce::Logger::writeToLog("ERROR: Null trackEffect for track " +
                             juce::String(trackIndex) +
                             " in getTrackNamedEffectParameter");

  return 0.0f;
}

// Add new methods for direct monitoring control
void AudioEngine::setDirectMonitoringEnabled(bool enabled) {
  directMonitoringEnabled = enabled;
  juce::Logger::writeToLog("Direct input monitoring " +
                           juce::String(enabled ? "enabled" : "disabled"));
}

bool AudioEngine::isDirectMonitoringEnabled() const {
  return directMonitoringEnabled;
}

void AudioEngine::setLimiterEnabled(bool enabled) noexcept {
  limiterEnabled.store(enabled, std::memory_order_relaxed);
}

bool AudioEngine::isLimiterEnabled() const noexcept {
  return limiterEnabled.load(std::memory_order_relaxed);
}

bool AudioEngine::isLimiterActive() const noexcept {
  return publishedEngineState.limiterActive.load(std::memory_order_relaxed);
}

void AudioEngine::setAfterRecordMode(AfterRecordMode mode) noexcept {
  afterRecordMode.store(mode, std::memory_order_relaxed);
}

AfterRecordMode AudioEngine::getAfterRecordMode() const noexcept {
  return afterRecordMode.load(std::memory_order_relaxed);
}

bool AudioEngine::enqueueCommand(const EngineCommand& cmd) noexcept {
  return messageCommandQueue.push(cmd);
}

bool AudioEngine::enqueueMidiCommand(const EngineCommand& cmd) noexcept {
  return midiCommandQueue.push(cmd);
}

uint64_t AudioEngine::getDroppedCommandCount() const noexcept {
  return publishedEngineState.droppedCommands.load(std::memory_order_relaxed);
}

void AudioEngine::reclaimRetiredBuffers() {
  while (auto* oldBuffer = retiredBufferQueue.pop()) {
    delete oldBuffer;
  }
}

const PublishedTrackState& AudioEngine::getPublishedTrackState(
    int trackIndex) const {
  const int safeIndex = juce::jlimit(0, NUM_TRACKS - 1, trackIndex);
  return publishedTrackStates[static_cast<size_t>(safeIndex)];
}

void AudioEngine::drainCommandQueues() noexcept {
  EngineCommand cmd;
  while (messageCommandQueue.pop(cmd)) {
    applyCommand(cmd);
  }
  while (midiCommandQueue.pop(cmd)) {
    applyCommand(cmd);
  }
}

void AudioEngine::applyCommand(const EngineCommand& cmd) noexcept {
  const int t = static_cast<int>(cmd.track);
  switch (cmd.type) {
    case CommandType::SetTrackVolume:
      if (isTrackIndexValid(t) && loopTracks[t] != nullptr)
        loopTracks[t]->setVolume(cmd.value);
      break;
    case CommandType::SetTrackPan:
      if (isTrackIndexValid(t) && loopTracks[t] != nullptr)
        loopTracks[t]->setPan(cmd.value);
      break;
    case CommandType::SetMute:
      if (isTrackIndexValid(t) && loopTracks[t] != nullptr)
        loopTracks[t]->setMute(cmd.value > 0.5f);
      break;
    case CommandType::Play:
      if (isTrackIndexValid(t) && loopTracks[t] != nullptr)
        loopTracks[t]->startPlayback();
      break;
    case CommandType::Stop:
      if (isTrackIndexValid(t) && loopTracks[t] != nullptr)
        loopTracks[t]->stopPlayback();
      break;
    case CommandType::StartAll:
      for (int i = 0; i < NUM_TRACKS; ++i) {
        if (loopTracks[i] != nullptr && loopTracks[i]->hasContent())
          loopTracks[i]->startPlayback();
      }
      break;
    case CommandType::StopAll:
      for (int i = 0; i < NUM_TRACKS; ++i) {
        if (loopTracks[i] != nullptr) loopTracks[i]->stopPlayback();
      }
      break;
    case CommandType::SetBpm:
      if (cmd.value >= 40.0f && cmd.value <= 300.0f) {
        bpm = static_cast<int>(cmd.value + 0.5f);
        transport.setBpm(static_cast<double>(cmd.value));
        samplesPerBeat =
            static_cast<int>(juce::roundToInt(transport.getSamplesPerBeat()));
      }
      break;
    case CommandType::Record:
    case CommandType::Overdub:
    case CommandType::Clear:
    case CommandType::Undo:
    case CommandType::Redo:
    case CommandType::SwapBuffer:
      // Buffer-allocating or complex transitions remain safe on message thread
      // until dedicated pre-allocated undo/swap buffers land.
      if (cmd.type == CommandType::SwapBuffer && cmd.payload != nullptr) {
        retiredBufferQueue.push(
            static_cast<juce::AudioBuffer<float>*>(cmd.payload));
      }
      break;
  }
}

void AudioEngine::publishState() noexcept {
  for (int i = 0; i < NUM_TRACKS; ++i) {
    auto& pub = publishedTrackStates[static_cast<size_t>(i)];
    if (loopTracks[i] != nullptr) {
      pub.state.store(loopTracks[i]->getTrackState(),
                      std::memory_order_relaxed);
      pub.playPosition.store(loopTracks[i]->getDoublePlayPosition(),
                             std::memory_order_relaxed);
      pub.recordPosition.store(loopTracks[i]->getRecordPosition(),
                               std::memory_order_relaxed);
      pub.loopLengthSamples.store(loopTracks[i]->getLengthInSamples(),
                                  std::memory_order_relaxed);
      pub.level.store(loopTracks[i]->getCurrentAudioLevel(),
                      std::memory_order_relaxed);
    }
  }

  publishedEngineState.bpm.store(transport.getBpm(),
                                 std::memory_order_relaxed);
  publishedEngineState.samplePosition.store(transport.getSamplePosition(),
                                            std::memory_order_relaxed);
  publishedEngineState.currentBeat.store(transport.getCurrentBeatInBar(),
                                         std::memory_order_relaxed);
  publishedEngineState.currentBar.store(transport.getCurrentBar(),
                                        std::memory_order_relaxed);
  publishedEngineState.droppedCommands.store(
      messageCommandQueue.getDroppedCount() +
          midiCommandQueue.getDroppedCount(),
      std::memory_order_relaxed);
}

void AudioEngine::applyOutputProtection(juce::AudioBuffer<float>& buffer,
                                        int startSample,
                                        int numSamples) noexcept {
  // Sanitize NaN/Inf to silence (H20)
  const int numChannels = buffer.getNumChannels();
  for (int ch = 0; ch < numChannels; ++ch) {
    float* data = buffer.getWritePointer(ch) + startSample;
    for (int i = 0; i < numSamples; ++i) {
      if (!std::isfinite(data[i])) data[i] = 0.0f;
    }
  }

  if (!limiterEnabled.load(std::memory_order_relaxed)) {
    publishedEngineState.limiterActive.store(false, std::memory_order_relaxed);
    return;
  }

  // Peak limiter with -1 dBFS ceiling (~0.89125) and smooth release (H20)
  constexpr float kCeiling = 0.891250938f;  // 10^(-1/20)
  const float releaseCoeff =
      (currentSampleRate > 0.0)
          ? static_cast<float>(std::exp(-1.0 / (currentSampleRate * 0.08)))
          : 0.999f;

  bool engaged = false;
  for (int i = 0; i < numSamples; ++i) {
    float peak = 0.0f;
    for (int ch = 0; ch < numChannels; ++ch) {
      const float absSample = std::abs(buffer.getSample(ch, startSample + i));
      if (absSample > peak) peak = absSample;
    }

    const float targetGain = (peak > kCeiling) ? (kCeiling / peak) : 1.0f;
    if (targetGain < limiterEnvelope) {
      limiterEnvelope = targetGain;  // Instant attack to guarantee ceiling
      engaged = true;
    } else {
      limiterEnvelope =
          releaseCoeff * limiterEnvelope + (1.0f - releaseCoeff) * targetGain;
      if (limiterEnvelope < 0.999f) engaged = true;
    }

    if (limiterEnvelope < 1.0f) {
      for (int ch = 0; ch < numChannels; ++ch) {
        const float s = buffer.getSample(ch, startSample + i) * limiterEnvelope;
        buffer.setSample(ch, startSample + i, s);
      }
    }
  }

  publishedEngineState.limiterActive.store(engaged, std::memory_order_relaxed);
}

void AudioEngine::validateTrackEffects() const {
  // Log how many tracks and effects are properly initialized
  juce::String status = "Track effects status: ";
  for (int i = 0; i < NUM_TRACKS; ++i) {
    status += "\nTrack " + juce::String(i) + ": ";
    if (trackEffects[i] != nullptr) {
      status += "Effect processor initialized";
    } else {
      status += "MISSING EFFECT PROCESSOR";
    }
  }
  juce::Logger::writeToLog(status);
}

void AudioEngine::logTrackOperation(int trackIndex,
                                    const juce::String& operation) const {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    juce::Logger::writeToLog("TRACK " + juce::String(trackIndex) + ": " +
                             operation);
  } else {
    juce::Logger::writeToLog("ERROR: Invalid track index " +
                             juce::String(trackIndex) +
                             " for operation: " + operation);
  }
}

// Add the new helper method for initializing effect parameters
void AudioEngine::initializeEffectParameters() {
  if (menuStateManager == nullptr) {
    juce::Logger::writeToLog(
        "ERROR: Cannot initialize effect parameters, MenuStateManager is null");
    return;
  }

  if (inputEffects == nullptr) {
    juce::Logger::writeToLog(
        "ERROR: Cannot initialize effect parameters, inputEffects is null");
    return;
  }

  juce::Logger::writeToLog(
      "Initializing effect parameters from MenuStateManager");

  // Now we can safely call the method
  inputEffects->initializeDefaultParameters(menuStateManager);

  // Initialize default parameters for track effects
  for (int i = 0; i < NUM_TRACKS; ++i) {
    if (trackEffects[i] != nullptr) {
      trackEffects[i]->initializeDefaultParameters(menuStateManager);
    } else {
      juce::Logger::writeToLog("ERROR: Track effect processor for track " +
                               juce::String(i) + " is null");
    }
  }
}

// Playback control
void AudioEngine::setTrackPlaybackDirection(int trackIndex, bool isForward) {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    loopTracks[trackIndex]->setPlaybackDirection(isForward);
    juce::Logger::writeToLog("Track " + juce::String(trackIndex) +
                             " playback direction set to " +
                             (isForward ? "forward" : "reverse"));
  }
}

bool AudioEngine::isTrackPlayingForward(int trackIndex) const {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    return loopTracks[trackIndex]->isPlaybackForward();
  }
  return true;  // Default to forward
}

void AudioEngine::setTrackPlaybackStretch(int trackIndex, int stretch) {
  // translate integ to playback stretch
  LoopTrack::PlaybackStretch playbackStretch =
      static_cast<LoopTrack::PlaybackStretch>(stretch);

  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    DBG("TTest: AE Setting playback stretch for track " +
        juce::String(trackIndex) + " to " + juce::String(stretch));
    loopTracks[trackIndex]->setPlaybackStretch(playbackStretch);
  }
}

int AudioEngine::getTrackPlaybackStretch(int trackIndex) const {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    return static_cast<int>(loopTracks[trackIndex]->getPlaybackStretch());
  return static_cast<int>(LoopTrack::PlaybackStretch::Normal);
}

void AudioEngine::setTrackPlayPosition(int trackIndex, int newPosition) {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    loopTracks[trackIndex]->setPlayPosition(newPosition);
  }
}

int AudioEngine::getTrackPlayPosition(int trackIndex) const {
  if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
    return loopTracks[trackIndex]->getCurrentPlayPosition();
  }
  return 0;
}

void AudioEngine::provideTrackBuffersToEffects() {
  // Create an array of buffer pointers (or const references if effects only
  // read)
  std::array<const juce::AudioBuffer<float>*, NUM_TRACKS> trackBufferPtrs;

  // Fill array with pointers to the original loop buffers
  for (int i = 0; i < NUM_TRACKS; ++i) {
    if (loopTracks[i] != nullptr) {
      trackBufferPtrs[i] =
          loopTracks[i]->getAudioBufferPtr();  // Assuming getAudioBufferPtr()
                                               // returns non-const ptr
    } else {
      trackBufferPtrs[i] = nullptr;
    }
  }

  // Provide these buffers to input effects (e.g., for vocoder
  // carrier/modulator)
  if (inputEffects != nullptr) {
    // EffectsProcessor needs a method like setTrackBufferProvider or similar
    // inputEffects->setTrackBuffers(trackBufferPtrs); // Example method name
  }

  // Track effects generally operate on segments passed via processTrackEffects,
  // but if any *need* access to the full buffers of *other* tracks, provide
  // them here. for (int i = 0; i < NUM_TRACKS; ++i)
  // {
  //     if (trackEffects[i] != nullptr)
  //     {
  //         // trackEffects[i]->setTrackBuffers(trackBufferPtrs); // Example
  //     }
  // }
}

// Add setter/getter implementations for the input route volume
void AudioEngine::setInputRouteVolume(float volume) {
  // Constrain the volume value between 0.0 and 1.0
  DBG("TTest: AE Setting input route volume: " + juce::String(volume));
  inputRouteVolume = juce::jlimit(0.0f, 1.0f, volume);
  smoothedInputRouteVolume.setTargetValue(inputRouteVolume);
}

float AudioEngine::getInputRouteVolume() const { return inputRouteVolume; }

void AudioEngine::setOscillatorBuffer(const juce::AudioBuffer<float>& buffer) {
  // Make sure our buffer is the right size
  if (oscillatorBuffer.getNumSamples() < buffer.getNumSamples() ||
      oscillatorBuffer.getNumChannels() != buffer.getNumChannels()) {
    oscillatorBuffer.setSize(buffer.getNumChannels(), buffer.getNumSamples());
  }

  // Copy the buffer data
  for (int ch = 0; ch < buffer.getNumChannels(); ++ch) {
    oscillatorBuffer.copyFrom(ch, 0, buffer, ch, 0, buffer.getNumSamples());
  }

  // Log the actual peak level for debugging
  float peakLevel = 0.0f;
  for (int ch = 0; ch < buffer.getNumChannels(); ch++) {
    for (int i = 0; i < buffer.getNumSamples(); i++) {
      peakLevel = juce::jmax(peakLevel, std::abs(buffer.getSample(ch, i)));
    }
  }

  juce::Logger::writeToLog(
      "AudioEngine received oscillator buffer with peak level: " +
      juce::String(peakLevel));
}

void AudioEngine::enableOscillator(bool shouldEnable) {
  oscillatorEnabled = shouldEnable;
}

bool AudioEngine::isOscillatorEnabled() const { return oscillatorEnabled; }