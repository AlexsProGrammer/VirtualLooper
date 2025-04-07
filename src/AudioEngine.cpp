/*
  ==============================================================================

    AudioEngine.cpp
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Implementation of the audio engine

  ==============================================================================
*/

#include "AudioEngine.h"
#include "SettingsManager.h"
#include "LoopTrack.h"
#include "EffectsProcessor.h"
#include "UI/OscillatorComponent.h"
#include <array>

//==============================================================================
AudioEngine::AudioEngine()
    : currentSampleRate(44100.0),  // Default is set here but will be overridden in prepareToPlay
      currentBlockSize(512),      // Default is set here but will be overridden in prepareToPlay
      bpm(120),
      mainVolume(0.75f),
      samplePosition(0),
      metronomeActive(false),
      metronomeVolume(0.7f),
      samplesPerBeat(0),
      inputGain(0.75f),
      currentInputLevel(0.0f),
      inputLevelSmoothing(0.0f),
      currentOutputLevel(0.0f),
      outputLevelSmoothing(0.0f),
      directMonitoringEnabled(true), // Initialize direct monitoring flag
      inputRouteVolume(0.75f), // Initialize input route volume
      // Create an APVTS undo manager if needed, otherwise just pass nullptr
      effectsAPVTS(*this, nullptr, "EffectsParameters", createParameterLayout())
{
    // Create a temporary settings manager to get default settings
    SettingsManager settingsManager;
    
    // Initialize with defaults from settings
    bpm = settingsManager.getDefaultBPM();
    mainVolume = settingsManager.getDefaultMainVolume();
    inputGain = settingsManager.getDefaultInputGain();
    metronomeActive = settingsManager.getDefaultMetronomeEnabled();
    metronomeVolume = settingsManager.getDefaultMetronomeVolume();
    
    // IMPORTANT: Log the initial sample rate to help diagnose issues
    juce::Logger::writeToLog("AudioEngine initial sample rate: " + juce::String(currentSampleRate));
    
    // Initialize input effects processor
    inputEffects = std::make_unique<EffectsProcessor>(effectsAPVTS);
    
    enableOscillator(false); // Initialize oscillator state
    
    // Initialize loop tracks with settings loaded from the settings manager
    for (int i = 0; i < NUM_TRACKS; ++i)
    {
        juce::Logger::writeToLog("Initializing track " + juce::String(i));
        
        loopTracks[i] = std::make_unique<LoopTrack>();
        
        // Apply all default track settings
        int defaultBeats = settingsManager.getDefaultTrackLoopLengthInBeats();
        float defaultVolume = settingsManager.getDefaultTrackVolume();
        float defaultPan = settingsManager.getDefaultTrackPan();
        bool defaultSyncToTempo = settingsManager.getDefaultTrackSyncToTempo();
        
        // Set the track properties from settings
        loopTracks[i]->setLoopLengthInBeats(defaultBeats);
        loopTracks[i]->setVolume(defaultVolume);
        loopTracks[i]->setPan(defaultPan);
        loopTracks[i]->setSynchronizedToTempo(defaultSyncToTempo);
        
        // Explicitly call clear() to ensure proper initialization
        loopTracks[i]->clear();
        
        // Initialize track effects processor - FIXED: Make sure this never becomes nullptr
        trackEffects[i] = std::make_unique<EffectsProcessor>(effectsAPVTS);
        
        // Verify track effect was created successfully
        if (trackEffects[i] == nullptr) {
            juce::Logger::writeToLog("ERROR: Failed to create effect processor for track " + juce::String(i));
        }
    }
    
    // Validate track effects after initialization
    validateTrackEffects();
}

AudioEngine::~AudioEngine()
{
    releaseResources();
}

// Initialize debug logging flag
bool AudioEngine::enableDebugLogging = false;

// Add a ParameterLayout creation method for the new effects
juce::AudioProcessorValueTreeState::ParameterLayout AudioEngine::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    // Parameters for GranularDelayEffect - update to match the JSON configuration
    layout.add(std::make_unique<juce::AudioParameterInt>(
        "GranularDelayTime", 
        "Granular Delay Time", 
        0, 100, 
        50)); // Range: 0-100, default: 50
    
    layout.add(std::make_unique<juce::AudioParameterInt>(
        "GranularDelayFeedback", 
        "Granular Delay Feedback", 
        0, 100, 
        70)); // Range: 0-100, default: 70
    
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "GranularDelayEffectLevel", 
        "Granular Delay Effect Level", 
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 
        0.5f)); // Range: 0-1, default: 0.5

    // Parameters for LoFiEffect
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "LoFiBitDepth", 
        "Bit Depth", 
        juce::StringArray{"OFF", "8", "3", "1"}, 
        0)); // Default to OFF
    
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "LoFiSampleRate", 
        "Sample Rate", 
        juce::StringArray{"OFF", "1/2", "1/4", "1/8", "1/16", "1/32"}, 
        0)); // Default to OFF
    
    layout.add(std::make_unique<juce::AudioParameterInt>(
        "LoFiBalance", 
        "Balance", 
        0, 100, 
        50)); // Range: 0-100, default: 50

    // Parameters for ReverbEffect
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "ReverbRoomSize", 
        "Room Size", 
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 
        0.5f));
    
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "ReverbDecayTime", 
        "Decay Time", 
        juce::NormalisableRange<float>(0.1f, 5.0f, 0.1f), 
        1.5f));
    
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "ReverbDamping", 
        "Damping", 
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 
        0.5f));
    
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "ReverbPreDelay", 
        "Pre-Delay", 
        juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 
        20.0f));
    
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "ReverbDryWet", 
        "Dry/Wet", 
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 
        0.0f));

    // Parameters for DynamicsEffect
    auto dynamicsTypeStrings = juce::StringArray{
        "NATURALCOMP", "MIXERCOMP", "LIVECOMP", "NATURAL LIM", "HARD LIM", 
        "JINGL COMP", "HARD COMP", "SOFT COMP", "CLEAN COMP", "DANCE COMP", 
        "ORCH COMP", "VOCAL COMP", "ACOUSTIC", "ROCK", "BAND", "ORCHESTRA", 
        "LOW BOOST", "BRIGHTEN", "DJS VOICE", "PHONE VOX"
    };
    
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "DynamicsType", 
        "Dynamics Type", 
        dynamicsTypeStrings, 
        0)); // Default to first type (NATURALCOMP)
    
    layout.add(std::make_unique<juce::AudioParameterInt>(
        "DynamicsAmount", 
        "Dynamics Amount", 
        -20, 
        20, 
        0)); // Range: -20 to 20, default: 0

    // Add parameters for EQEffect    
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "EQ_LO", 
        "Low Gain", 
        juce::NormalisableRange<float>(-20.0f, 20.0f, 0.1f), 
        0.0f));
        
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "EQ_LO_MID", 
        "Lo-Mid Gain", 
        juce::NormalisableRange<float>(-20.0f, 20.0f, 0.1f), 
        0.0f));
        
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "EQ_LO_MID_FREQ", 
        "Lo-Mid Freq", 
        juce::NormalisableRange<float>(20.0f, 10000.0f, 1.0f, 0.3f), 
        800.0f));
        
    layout.add(std::make_unique<juce::AudioParameterInt>(
        "EQ_LO_MID_Q", 
        "Lo-Mid Q", 
        0, 5, 
        1));
        
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "EQ_HI_MID", 
        "Hi-Mid Gain", 
        juce::NormalisableRange<float>(-20.0f, 20.0f, 0.1f), 
        0.0f));
        
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "EQ_HI_MID_FREQ", 
        "Hi-Mid Freq", 
        juce::NormalisableRange<float>(20.0f, 10000.0f, 1.0f, 0.3f), 
        3150.0f));
        
    layout.add(std::make_unique<juce::AudioParameterInt>(
        "EQ_HI_MID_Q", 
        "Hi-Mid Q", 
        0, 5, 
        1));
        
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "EQ_HIGH", 
        "High Gain", 
        juce::NormalisableRange<float>(-20.0f, 20.0f, 0.1f), 
        0.0f));
        
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "EQ_LEVEL", 
        "Level", 
        juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 
        50.0f));

    // Add parameters for VocalDistortionEffect
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "VocalDist_Drive", 
        "Drive", 
        juce::NormalisableRange<float>(1.0f, 10.0f, 0.1f), 
        2.0f));
        
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "VocalDist_Tone", 
        "Tone", 
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.01f), 
        0.0f));
        
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "VocalDist_Formant", 
        "Formant", 
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.01f), 
        0.0f));
        
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "VocalDist_FM", 
        "FM Amount", 
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 
        0.0f));
        
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "VocalDist_DryWet", 
        "Mix", 
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 
        0.5f));

    // Filter Effect parameters
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "FilterType", "Filter Type", 
        juce::StringArray("Low-pass", "High-pass", "Band-pass", "Notch"),
        0)); // Default to Low-pass
    
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "FilterCutoffFreq", "Cutoff Frequency",
        juce::NormalisableRange<float>(20.0f, 20000.0f, 1.0f, 0.3f), // Logarithmic scaling
        1000.0f, "Hz"));
    
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "FilterResonance", "Resonance",
        juce::NormalisableRange<float>(0.1f, 10.0f, 0.1f),
        1.0f, "Q"));
    
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "FilterGain", "Gain",
        juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f),
        0.0f, "dB"));
    
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "FilterDryWet", "Dry/Wet",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
        0.0f, "%"));

    // G2B (Guitar to Bass) Effect parameters
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "G2BBalance",             // parameter ID
        "G2B Balance",            // parameter name
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),  // range
        0.5f));                   // default value

    layout.add(std::make_unique<juce::AudioParameterInt>(
        "G2BMode",                // parameter ID
        "G2B Mode",               // parameter name
        1,                        // minimum value
        2,                        // maximum value
        2));                      // default value

    
    // Add SlowGear effect parameters
    layout.add(std::make_unique<juce::AudioParameterInt>(
        "SlowGearSensitivity",    // parameter ID
        "Slow Gear Sensitivity",  // parameter name
        0,                        // minimum value
        100,                      // maximum value
        50));                     // default value

    layout.add(std::make_unique<juce::AudioParameterInt>(
        "SlowGearRiseTime",       // parameter ID
        "Slow Gear Rise Time",    // parameter name
        0,                        // minimum value
        100,                      // maximum value
        50));                     // default value

    layout.add(std::make_unique<juce::AudioParameterInt>(
        "SlowGearLevel",          // parameter ID
        "Slow Gear Level",        // parameter name
        0,                        // minimum value
        100,                      // maximum value
        50));                     // default value

    layout.add(std::make_unique<juce::AudioParameterInt>(
        "SlowGearMode",           // parameter ID
        "Slow Gear Mode",         // parameter name
        1,                        // minimum value
        2,                        // maximum value
        2));                      // default value

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "SlowGearDryWet",         // parameter ID
        "Slow Gear Dry/Wet",      // parameter name
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),  // range
        0.0f));                   // default value

    // Add Transpose effect parameters
    layout.add(std::make_unique<juce::AudioParameterInt>(
        "TransposeSemitones",        // parameter ID
        "Transpose Semitones",       // parameter name
        -12,                         // minimum value
        12,                          // maximum value
        0));                         // default value

    layout.add(std::make_unique<juce::AudioParameterInt>(
        "TransposeMode",             // parameter ID
        "Transpose Mode",            // parameter name
        1,                           // minimum value
        2,                           // maximum value
        2));                         // default value (mode 2 by default)

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "TransposeFormantCorrection", // parameter ID
        "Transpose Formant Correction", // parameter name
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), // range
        0.5f));                      // default value

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "TransposeDryWet",           // parameter ID
        "Transpose Dry/Wet",         // parameter name
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), // range
        0.0f));                      // default value

    // Parameters for PitchBendEffect
    layout.add(std::make_unique<juce::AudioParameterInt>(
        "PitchBendPitch", 
        "Pitch", 
        -3, 
        4, 
        0));  // -3 to +4 octaves, default 0
    
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "PitchBendBend", 
        "Bend", 
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 
        0.5f));
    
    layout.add(std::make_unique<juce::AudioParameterInt>(
        "PitchBendMode", 
        "Mode", 
        1, 
        4, 
        1));  // 1-4, default 1
    
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "PitchBendDryWet", 
        "Dry/Wet", 
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 
        0.0f));

    // Add parameters for DistortionEffect
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "DistortionType",          // parameter ID
        "Distortion Type",         // parameter name
        juce::StringArray{"VOCAL", "BOOST", "OD", "DS", "METAL", "FUZZ"}, // options
        2));                       // default index (OD)
    
    layout.add(std::make_unique<juce::AudioParameterInt>(
        "DistortionTone",          // parameter ID
        "Distortion Tone",         // parameter name
        -50,                       // minimum value
        50,                        // maximum value
        0));                       // default value
    
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "DistortionAmount",        // parameter ID
        "Distortion Amount",       // parameter name
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), // range
        0.5f));                    // default value
    
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "DistortionDirectLevel",   // parameter ID
        "Distortion Direct Level", // parameter name
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), // range
        0.0f));                    // default value
    
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "DistortionEffectLevel",   // parameter ID
        "Distortion Effect Level", // parameter name
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), // range
        0.5f));                    // default value

    // Tremolo Effect parameters
    // Rate parameter needs special handling as it uses string values
    juce::StringArray tremoloRateValues;
    tremoloRateValues.add("4MEAS");
    tremoloRateValues.add("2MEAS");
    tremoloRateValues.add("1MEAS");
    tremoloRateValues.add("DOTTED_QUARTER_NOTE");
    tremoloRateValues.add("0-100");
    
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "TremoloRate", 
        "Tremolo Rate", 
        tremoloRateValues, 
        0)); // Default to 4MEAS
    
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "TremoloDepth", 
        "Tremolo Depth", 
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 
        0.5f));
    
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "TremoloWaveform", 
        "Tremolo Waveform", 
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 
        0.5f));

    // Add Slicer Effect parameters
    juce::StringArray slicerRateValues = {
        "4 MEAS", "2 MEAS", "1 MEAS", "1/2", "1/4", "1/8", "1/16", "1/32",
        "1/3", "1/6", "1/12", "1/24", "1/48", "1/96", "0-100 (ms)"
    };
    
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "SlicerRate", "Slicer Rate", slicerRateValues, 4)); // Default to 1/4 note
    
    layout.add(std::make_unique<juce::AudioParameterInt>(
        "SlicerDuty", "Slicer Duty", 1, 99, 50)); // Range: 1-99%, default: 50%
    
    layout.add(std::make_unique<juce::AudioParameterInt>(
        "SlicerAttack", "Slicer Attack", 0, 100, 35)); // Range: 0-100%, default: 35%
    
    juce::StringArray slicerPatternValues;
    for (int i = 1; i <= 20; i++) {
        slicerPatternValues.add("P" + juce::String(i).paddedLeft('0', 2));
    }
    
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "SlicerPattern", "Slicer Pattern", slicerPatternValues, 0)); // Default to P01
    
    layout.add(std::make_unique<juce::AudioParameterInt>(
        "SlicerDepth", "Slicer Depth", 0, 100, 0)); // Range: 0-100%, default: 0%
    
    layout.add(std::make_unique<juce::AudioParameterInt>(
        "SlicerCompThreshold", "Slicer Comp Threshold", -30, 0, -30)); // Range: -30 to 0 dB, default: -30dB
    
    layout.add(std::make_unique<juce::AudioParameterInt>(
        "SlicerCompGain", "Slicer Comp Gain", 0, 20, 2)); // Range: 0 to 20 dB, default: 2dB

    // Delay Effect parameters
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "DelayTime", 
        "Delay Time", 
        juce::NormalisableRange<float>(1.0f, 2000.0f, 1.0f), 
        200.0f, "ms"));
    
    layout.add(std::make_unique<juce::AudioParameterInt>(
        "DelayFeedback", 
        "Delay Feedback", 
        1, 16, 
        8));
    
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "DelayDirectLevel", 
        "Delay Direct Level", 
        juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 
        100.0f, "%"));
    
    // Create frequency choice strings for LowCut and HighCut filters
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
    
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "DelayLowCutFreq", 
        "Delay Low Cut Frequency", 
        cutFrequencies, 
        0)); // Default to FLAT
    
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "DelayHighCutFreq", 
        "Delay High Cut Frequency", 
        cutFrequencies, 
        0)); // Default to FLAT
    
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "DelayEffectLevel", 
        "Delay Effect Level", 
        juce::NormalisableRange<float>(0.0f, 120.0f, 1.0f), 
        50.0f, "%"));

    // Add parameters for PanningDelayEffect
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "PanningDelayTime", 
        "Panning Delay Time", 
        juce::NormalisableRange<float>(1.0f, 2000.0f, 1.0f), 
        200.0f, "ms"));

    layout.add(std::make_unique<juce::AudioParameterInt>(
        "PanningDelayFeedback", 
        "Panning Delay Feedback", 
        1, 16, 
        4, "repeats"));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "PanningDelayDirectLevel", 
        "Panning Delay Direct Level", 
        juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 
        100.0f, "%"));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "PanningDelayLowCutFreq", 
        "Panning Delay Low Cut Frequency", 
        juce::StringArray {"FLAT", "20Hz", "40Hz", "80Hz", "160Hz", "320Hz", "640Hz", "1.25kHz", "2.5kHz", "5kHz", "10kHz", "12.5kHz"}, 
        0)); // Default to FLAT

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "PanningDelayHighCutFreq", 
        "Panning Delay High Cut Frequency", 
        juce::StringArray {"FLAT", "20Hz", "40Hz", "80Hz", "160Hz", "320Hz", "640Hz", "1.25kHz", "2.5kHz", "5kHz", "10kHz", "12.5kHz"}, 
        0)); // Default to FLAT

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "PanningDelayEffectLevel", 
        "Panning Delay Effect Level", 
        juce::NormalisableRange<float>(0.0f, 120.0f, 1.0f), 
        100.0f, "%"));

    // Add Chorus Effect parameters
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "ChorusRate", 
        "Chorus Rate", 
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.01f), 
        50.0f, "%"));
    
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "ChorusDepth", 
        "Chorus Depth", 
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.01f), 
        50.0f, "%"));
    
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "ChorusDirectLevel", 
        "Chorus Direct Level", 
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.01f), 
        100.0f, "%"));
    
    // Create frequency choice strings for low and high cut filters (reuse the same array)
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "ChorusLowCutFreq", 
        "Chorus Low Cut Frequency", 
        cutFrequencies, 
        0)); // Default to FLAT
    
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "ChorusHighCutFreq", 
        "Chorus High Cut Frequency", 
        cutFrequencies, 
        0)); // Default to FLAT
    
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "ChorusEffectLevel", 
        "Chorus Effect Level", 
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.01f), 
        50.0f, "%"));

    // Add parameters for RadioEffect
    layout.add(std::make_unique<juce::AudioParameterInt>(
        "RadioLoFi", 
        "Radio Lo-Fi", 
        1, 10, 
        5)); // Range: 1-10, default: 5
    
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "RadioLevel", 
        "Radio Level", 
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 
        0.5f)); // Range: 0-1, default: 0.5

    // Add parameters for ElectricEffect
    layout.add(std::make_unique<juce::AudioParameterInt>(
        "ElectricShift",           // parameter ID
        "Electric Shift",          // parameter name
        -12,                       // minimum value
        12,                        // maximum value
        0));                       // default value

    layout.add(std::make_unique<juce::AudioParameterInt>(
        "ElectricFormant",         // parameter ID
        "Electric Formant",        // parameter name
        -50,                       // minimum value
        50,                        // maximum value
        0));                       // default value

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "ElectricSpeed",           // parameter ID
        "Electric Speed",          // parameter name
        juce::NormalisableRange<float>(0.0f, 10.0f, 0.1f),
        5.0f));                    // default value

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "ElectricStability",       // parameter ID
        "Electric Stability",      // parameter name
        juce::NormalisableRange<float>(-10.0f, 10.0f, 0.1f),
        0.0f));                    // default value

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "ElectricScale",           // parameter ID
        "Electric Scale",          // parameter name
        juce::StringArray({"Chromatic", "Key"}),
        0));                       // default index (Chromatic)

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "ElectricKey",             // parameter ID
        "Electric Key",            // parameter name
        juce::StringArray({"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}),
        0));                       // default index (C)

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "ElectricDryWet",          // parameter ID
        "Electric Dry/Wet",        // parameter name
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
        1.0f));                    // default value

    // Add parameters for RobotEffect
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "RobotNote",              // parameter ID
        "Robot Note",             // parameter name
        juce::StringArray({"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}),
        0));                      // default index (C)

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "RobotFormant",           // parameter ID
        "Robot Formant",          // parameter name
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.01f),
        0.0f));                   // default value

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "RobotMode",              // parameter ID
        "Robot Mode",             // parameter name
        juce::StringArray({"Mode 1", "Mode 2"}),
        0));                      // default index (Mode 1)

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "RobotDryWet",            // parameter ID
        "Robot Dry/Wet",          // parameter name
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
        1.0f));                   // default value

    // Add parameters for WarpEffect
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "WarpLevel",
        "Warp Level",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
        0.5f)); // Range: 0-1, default: 0.5

    // Add parameters for BeatRepeatEffect
    juce::StringArray beatRepeatTypeValues = { "Forward", "Reverse", "Mix", "Saw" };
    
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "BeatRepeatType", 
        "Beat Repeat Type", 
        beatRepeatTypeValues, 
        0)); // Default to Forward

    juce::StringArray beatRepeatLengthValues = { "Thru", "1/2", "1/4", "1/8", "1/16", "1/32" };

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "BeatRepeatLength", 
        "Beat Repeat Length", 
        beatRepeatLengthValues, 
        0)); // Default to Thru

    // Add parameters for BeatShiftEffect
    juce::StringArray beatShiftTypeValues = { "Future", "Past" };
    
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "BeatShiftType", 
        "Beat Shift Type", 
        beatShiftTypeValues, 
        0)); // Default to Future

    juce::StringArray beatShiftAmountValues = { "Thru", "1/4", "1/8", "1/16", "1/32", "1/8T", "1/16T", "1/32T" };

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "BeatShiftAmount", 
        "Beat Shift Amount", 
        beatShiftAmountValues, 
        0)); // Default to Thru

    return layout;
}

//==============================================================================
void AudioEngine::prepareToPlay(double sampleRate, int samplesPerBlockExpected) 
{
    // CRITICAL FIX: Ensure we're using the correct sample rate from JUCE
    if (sampleRate <= 1000.0) { // If something seems wrong with the sample rate
        juce::Logger::writeToLog("WARNING: Abnormally low sample rate detected: " + juce::String(sampleRate));
        juce::Logger::writeToLog("Forcing standard sample rate of 44100Hz");
        currentSampleRate = 44100.0; // Force a standard sample rate as fallback
    } else {
        currentSampleRate = sampleRate; // Use the provided sample rate
    }
    
    currentBlockSize = samplesPerBlockExpected;
    
    // Log the sample rate being used
    juce::Logger::writeToLog("AudioEngine::prepareToPlay - Using sample rate: " + 
                         juce::String(currentSampleRate) + 
                         "Hz, block size: " + juce::String(currentBlockSize));
    
    // Calculate samples per beat based on BPM
    samplesPerBeat = static_cast<int>((60.0 / bpm) * currentSampleRate);
    
    juce::Logger::writeToLog("Calculated samplesPerBeat: " + juce::String(samplesPerBeat) + 
                         " (BPM: " + juce::String(bpm) + ")");
    
    // Generate metronome samples
    generateMetronomeSamples();
    
    // Prepare each loop track
    for (int i = 0; i < NUM_TRACKS; ++i)
    {
        if (loopTracks[i] != nullptr) {
            juce::Logger::writeToLog("Preparing track " + juce::String(i));
            loopTracks[i]->prepareToPlay(samplesPerBlockExpected, currentSampleRate);
            
            // Force the correct sample rate and recalculate loop lengths
            loopTracks[i]->updateBPM(bpm, currentSampleRate);
        } else {
            juce::Logger::writeToLog("ERROR: Track " + juce::String(i) + " is null during prepareToPlay");
        }
    }
    
    // Prepare effects processors
    if (inputEffects != nullptr)
        inputEffects->prepareToPlay(samplesPerBlockExpected, currentSampleRate);
    
    for (int i = 0; i < NUM_TRACKS; ++i)
    {
        if (trackEffects[i] != nullptr) {
            trackEffects[i]->prepareToPlay(samplesPerBlockExpected, currentSampleRate);
        } else {
            // IMPORTANT FIX: If track effect is null, create it
            juce::Logger::writeToLog("Creating missing effect processor for track " + juce::String(i));
            trackEffects[i] = std::make_unique<EffectsProcessor>(effectsAPVTS);
            trackEffects[i]->prepareToPlay(samplesPerBlockExpected, currentSampleRate);
        }
    }
    
    // Verify effects are properly initialized
    validateTrackEffects();

    // Associate tracks with their effect processors
    for (int i = 0; i < NUM_TRACKS; ++i)
    {
        if (trackEffects[i] != nullptr)
        {
            trackEffects[i]->setAssociatedTrack(loopTracks[i].get(), i);
            juce::Logger::writeToLog("Track " + juce::String(i) + " associated with effects processor");
        }
    }
    
    // Reset sample position
    samplePosition = 0;
}

void AudioEngine::generateMetronomeSamples()
{
    // Generate a simple click sound for the metronome
    const int clickLength = static_cast<int>(currentSampleRate * 0.05); // 50ms click
    metronomeBuffer.setSize(2, clickLength);
    metronomeBuffer.clear();
    
    // Generate a simple sine wave click
    float amplitude = 0.8f;
    float frequency = 1000.0f;  // 1kHz tone for the click
    
    double angleDelta = 2.0 * juce::MathConstants<double>::pi * frequency / currentSampleRate;
    double currentAngle = 0.0;
    
    for (int i = 0; i < clickLength; ++i)
    {
        float sample = static_cast<float>(std::sin(currentAngle) * amplitude);
        
        // Apply envelope (simple linear fade-out)
        float envelope = 1.0f - (static_cast<float>(i) / clickLength);
        sample *= envelope;
        
        for (int channel = 0; channel < metronomeBuffer.getNumChannels(); ++channel)
        {
            metronomeBuffer.setSample(channel, i, sample);
        }
        
        currentAngle += angleDelta;
    }
}

void AudioEngine::getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill)
{
    // DEBUGGING: Add logging for audio engine state
    // static int audioBlockCounter = 0;
    bool shouldLogDebug = false; // (++audioBlockCounter % 200 == 0); // Log every 200 blocks to avoid spam
    
    // if (shouldLogDebug) {
    //     juce::Logger::writeToLog("AudioEngine state: BPM=" + juce::String(bpm) + 
    //                          ", SampleRate=" + juce::String(currentSampleRate) + 
    //                          ", SamplesPerBeat=" + juce::String(samplesPerBeat));
    // }
    
    // Provide track buffers to effects that need them
    provideTrackBuffersToEffects();

    // Process track effects FIRST (before regular processing)
    for (int trackIndex = 0; trackIndex < NUM_TRACKS; ++trackIndex)
    {
        if (trackEffects[trackIndex] != nullptr)
        {
            trackEffects[trackIndex]->processTrackEffects(); // Add this line
        }
    }

    // ---------------------------------------------------------------------------------
    // IMPORTANT FIX:
    // Removing or postponing the call to clearActiveBufferRegion() ensures that
    // we actually read any incoming input data before it gets cleared. Otherwise,
    // our inputBuffer would always be zero.
    //
    // bufferToFill.clearActiveBufferRegion(); // <-- Remove or move this call!
    // ---------------------------------------------------------------------------------
    
    // 1) Copy incoming audio from bufferToFill BEFORE clearing it
    float* outL = nullptr;
    float* outR = nullptr;
    
    if (bufferToFill.buffer->getNumChannels() > 0)
        outL = bufferToFill.buffer->getWritePointer(0, bufferToFill.startSample);

    if (bufferToFill.buffer->getNumChannels() > 1)
        outR = bufferToFill.buffer->getWritePointer(1, bufferToFill.startSample);

    // Safety check
    if (outL == nullptr)
    {
        juce::Logger::writeToLog("ERROR: No output channels available!");
        return;
    }

    // Debug logging for input signal
    // if (enableDebugLogging && shouldLogDebug)
    // {
    //     if (bufferToFill.buffer->getNumChannels() >= 1)
    //     {
    //         float inPeakL = bufferToFill.buffer->getMagnitude(0, bufferToFill.startSample, bufferToFill.numSamples);
    //         if (inPeakL > 0.01f)
    //             juce::Logger::writeToLog("Input peak level: " + juce::String(inPeakL));
    //     }
    // }

    // Create a separate input buffer for processing
    juce::AudioBuffer<float> inputBuffer(2, bufferToFill.numSamples);
    inputBuffer.clear();

    // // Copy input data (if available)
    // for (int ch = 0; ch < juce::jmin(2, bufferToFill.buffer->getNumChannels()); ++ch)
    // {
    //     float* dest = inputBuffer.getWritePointer(ch);
    //     const float* src = bufferToFill.buffer->getReadPointer(ch, bufferToFill.startSample);

    //     for (int i = 0; i < bufferToFill.numSamples; ++i)
    //         dest[i] = src[i] * inputGain;
    // }

    // Now create a separate buffer for each track that will be processed with effects
    std::array<juce::AudioBuffer<float>, NUM_TRACKS> processedTrackBuffers;
    
    // Process each track and apply effects
    for (int trackIndex = 0; trackIndex < NUM_TRACKS; ++trackIndex)
    {
        if (loopTracks[trackIndex] != nullptr && loopTracks[trackIndex]->isPlaying())
        {
            // Get a pointer to the track's internal buffer
            juce::AudioBuffer<float>* trackBuffer = loopTracks[trackIndex]->getAudioBuffer();
            if (trackBuffer != nullptr)
            {
                // Create a buffer with the current block size for processing
                processedTrackBuffers[trackIndex].setSize(2, bufferToFill.numSamples);
                processedTrackBuffers[trackIndex].clear();
                
                // Get current playback position and loop length
                int playPosition = loopTracks[trackIndex]->getCurrentPlayPosition();
                int loopLength = loopTracks[trackIndex]->getLengthInSamples();
                
                if (loopLength > 0)
                {
                    // Copy the relevant section of the loop buffer to our processing buffer
                    for (int channel = 0; channel < juce::jmin(2, trackBuffer->getNumChannels()); ++channel)
                    {
                        float* outputData = processedTrackBuffers[trackIndex].getWritePointer(channel);
                        const float* loopData = trackBuffer->getReadPointer(channel);
                        
                        for (int i = 0; i < bufferToFill.numSamples; ++i)
                        {
                            int readPos = (playPosition + i) % loopLength;
                            outputData[i] = loopData[readPos];
                        }
                    }
                    
                    // Apply track effects to the copied buffer
                    if (trackEffects[trackIndex] != nullptr)
                    {
                        juce::Logger::writeToLog("Processing effects for track " + juce::String(trackIndex));
                        trackEffects[trackIndex]->process(processedTrackBuffers[trackIndex]);
                    }
                    
                    // The processed buffer will be mixed to the output later
                }
            }
        }
    }

    // IMPORTANT: Add oscillator signal directly to input buffer with higher gain
    // This ensures it's treated like a true input source
    if (oscillatorEnabled && oscillatorBuffer.getNumSamples() > 0)
    {
        // Use a higher gain for oscillator to make it more prominent
        const float oscGain = 0.5f; // Adjust this value if needed (0.5 is 50% volume)
        
        // Mix in oscillator signal to input buffer
        for (int ch = 0; ch < juce::jmin(inputBuffer.getNumChannels(), oscillatorBuffer.getNumChannels()); ++ch)
        {
            // Add oscillator signal with appropriate gain
            inputBuffer.addFrom(ch, 0, oscillatorBuffer, ch, 0, 
                juce::jmin(inputBuffer.getNumSamples(), oscillatorBuffer.getNumSamples()), oscGain);
        }
        
        // Log peak level after mixing
        float mixedLevel = inputBuffer.getMagnitude(0, 0, inputBuffer.getNumSamples());
        if (mixedLevel > 0.01f)
        {
            juce::Logger::writeToLog("Input buffer with oscillator, level: " + juce::String(mixedLevel));
        }
    }

    // Now it's safe to clear the output region so we don't double up signals
    bufferToFill.clearActiveBufferRegion();

    // Debug log input levels
    const float inputLevel = inputBuffer.getMagnitude(0, 0, bufferToFill.numSamples);
    if (enableDebugLogging && shouldLogDebug && inputLevel > 0.01f)
        juce::Logger::writeToLog("Input buffer after copy: " + juce::String(inputLevel));

    // Process input buffer through input effects
    if (inputEffects != nullptr)
        inputEffects->process(inputBuffer);

    // Debug log post-effect input level
    const float postEffectLevel = inputBuffer.getMagnitude(0, 0, bufferToFill.numSamples);
    if (enableDebugLogging && shouldLogDebug && postEffectLevel > 0.01f)
        juce::Logger::writeToLog("Input after effects: " + juce::String(postEffectLevel));

    // Create a buffer for mixed output
    juce::AudioBuffer<float> outputBuffer(2, bufferToFill.numSamples);
    outputBuffer.clear();

    // Add tracks to output
    for (int trackIndex = 0; trackIndex < NUM_TRACKS; ++trackIndex)
    {
        // Skip tracks that aren't playing or have no content
        if (!loopTracks[trackIndex] || !loopTracks[trackIndex]->isPlaying())
            continue;
            
        // Mix the processed track buffer into the output
        const float trackVolume = loopTracks[trackIndex]->getVolume();
        const float trackPan = loopTracks[trackIndex]->getPan();
        
        // Skip silent tracks
        if (trackVolume <= 0.0f)
            continue;
            
        // Calculate left/right gains based on pan
        float gainL = trackVolume * (1.0f - std::max(0.0f, trackPan));
        float gainR = trackVolume * (1.0f + std::min(0.0f, trackPan));
        
        // If we have a valid processed buffer for this track, mix it
        if (processedTrackBuffers[trackIndex].getNumSamples() > 0)
        {
            for (int channel = 0; channel < juce::jmin(2, processedTrackBuffers[trackIndex].getNumChannels()); ++channel)
            {
                float* outputData = outputBuffer.getWritePointer(channel);
                const float* trackData = processedTrackBuffers[trackIndex].getReadPointer(channel);
                float gain = (channel == 0) ? gainL : gainR;
                
                for (int i = 0; i < bufferToFill.numSamples; ++i)
                {
                    outputData[i] += trackData[i] * gain;
                }
            }
        }
    }

    // NEW: Direct monitoring - add input signal directly to output
    // This ensures the processed input is always audible through output
    if (directMonitoringEnabled)
    {
        // Create a copy of the processed input for direct monitoring
        juce::AudioBuffer<float> directInputBuffer(inputBuffer.getNumChannels(), inputBuffer.getNumSamples());
        
        for (int ch = 0; ch < directInputBuffer.getNumChannels(); ++ch)
        {
            directInputBuffer.copyFrom(ch, 0, inputBuffer, ch, 0, inputBuffer.getNumSamples());
        }
        
        // Apply the input route volume and then the main volume to the direct monitoring signal
        directInputBuffer.applyGain(inputRouteVolume * mainVolume);
        
        // Add this to our output buffer
        for (int ch = 0; ch < juce::jmin(outputBuffer.getNumChannels(), directInputBuffer.getNumChannels()); ++ch)
        {
            outputBuffer.addFrom(ch, 0, directInputBuffer, ch, 0, directInputBuffer.getNumSamples());
        }
        
        if (enableDebugLogging && shouldLogDebug)
            juce::Logger::writeToLog("Direct monitoring active - input level: " + juce::String(postEffectLevel) + 
                                 ", route volume: " + juce::String(inputRouteVolume));
    }
    
    // IMPORTANT: Process each track exactly ONCE per audio callback
    for (int trackIndex = 0; trackIndex < NUM_TRACKS; ++trackIndex)
    {
        // Verify track and effect pointers are valid before processing
        if (loopTracks[trackIndex] == nullptr) {
            juce::Logger::writeToLog("ERROR: Null track pointer for track " + juce::String(trackIndex));
            continue;
        }
        
        if (trackEffects[trackIndex] == nullptr) {
            juce::Logger::writeToLog("ERROR: Null track effect for track " + juce::String(trackIndex));
            // Create the missing effect processor
            trackEffects[trackIndex] = std::make_unique<EffectsProcessor>(effectsAPVTS);
            trackEffects[trackIndex]->prepareToPlay(currentBlockSize, currentSampleRate);
        }
        
        // *** FIX: Ensure track is processed exactly once per audio block ***
        // This prevents the play position from advancing too quickly
        
        // Record input to tracks that are in recording mode
        if (loopTracks[trackIndex]->isRecording())
        {
            loopTracks[trackIndex]->processRecording(inputBuffer, bufferToFill.numSamples);
            if (enableDebugLogging && shouldLogDebug)
                juce::Logger::writeToLog("Recording input to track " + juce::String(trackIndex + 1));
        }

        // Handle input monitoring
        if (loopTracks[trackIndex]->isInputMonitoringEnabled())
        {
            juce::AudioBuffer<float> monitorBuffer(2, bufferToFill.numSamples);
            monitorBuffer.makeCopyOf(inputBuffer);

            float vol = loopTracks[trackIndex]->getVolume();
            monitorBuffer.applyGain(vol);

            if (monitorBuffer.getNumChannels() == 2)
            {
                float pan = loopTracks[trackIndex]->getPan();
                float leftGain  = (pan <= 0.0f) ? 1.0f : (1.0f - pan);
                float rightGain = (pan >= 0.0f) ? 1.0f : (1.0f + pan);

                monitorBuffer.applyGain(0, 0, bufferToFill.numSamples, leftGain);
                monitorBuffer.applyGain(1, 0, bufferToFill.numSamples, rightGain);
            }

            for (int ch = 0; ch < outputBuffer.getNumChannels(); ++ch)
                outputBuffer.addFrom(ch, 0, monitorBuffer, ch, 0, bufferToFill.numSamples);
        }

        // Process playback for each track
        if (loopTracks[trackIndex]->isPlaying())
        {
            juce::AudioBuffer<float> trackBuffer(2, bufferToFill.numSamples);
            trackBuffer.clear();

            // *** FIX: Apply track effects BEFORE playback ***
            if (trackEffects[trackIndex] != nullptr)
                trackEffects[trackIndex]->process(trackBuffer);

            // *** FIX: This is the ONLY place where processPlayback should be called
            loopTracks[trackIndex]->processPlayback(trackBuffer, bufferToFill.numSamples);

            // // Mix track into output buffer
            // for (int ch = 0; ch < outputBuffer.getNumChannels(); ++ch)
            //     outputBuffer.addFrom(ch, 0, trackBuffer, ch, 0, bufferToFill.numSamples);
            // Add safety check before adding to output buffer
            if (trackBuffer.getNumSamples() > 0 && outputBuffer.getNumSamples() > 0)
            {
                // Verify buffer sizes match before adding
                int samplesToAdd = juce::jmin(trackBuffer.getNumSamples(), outputBuffer.getNumSamples());
                
                if (samplesToAdd > 0)
                {
                    juce::Logger::writeToLog("Adding track " + juce::String(trackIndex) + 
                                            " buffer to output, samples: " + juce::String(samplesToAdd));
                    
                    // Use safer version with explicit sample counts
                    for (int channel = 0; channel < juce::jmin(trackBuffer.getNumChannels(), 
                                                            outputBuffer.getNumChannels()); ++channel)
                    {
                        outputBuffer.addFrom(channel, 0, trackBuffer, channel, 0, samplesToAdd, 
                                            getTrackVolume(trackIndex));
                    }
                }
            }
        }
    }

    if (metronomeActive)
        processMetronome(outputBuffer, bufferToFill.numSamples);

    outputBuffer.applyGain(mainVolume);

    // Copy to output buffer
    for (int channel = 0; channel < juce::jmin(outputBuffer.getNumChannels(), bufferToFill.buffer->getNumChannels()); ++channel)
    {
        float* dest = bufferToFill.buffer->getWritePointer(channel, bufferToFill.startSample);
        const float* src = outputBuffer.getReadPointer(channel);
        
        for (int i = 0; i < bufferToFill.numSamples; ++i)
        {
            dest[i] = src[i];
        }
    }

    // Measure input level from the input buffer
    float rawInputLevel = inputBuffer.getMagnitude(0, 0, bufferToFill.numSamples);
    inputLevelSmoothing = 0.8f * inputLevelSmoothing + 0.2f * rawInputLevel;
    currentInputLevel = inputLevelSmoothing;
    
    // Measure output level from the final output buffer
    float rawOutputLevel = outputBuffer.getMagnitude(0, 0, bufferToFill.numSamples);
    outputLevelSmoothing = 0.8f * outputLevelSmoothing + 0.2f * rawOutputLevel;
    currentOutputLevel = outputLevelSmoothing;

    // if (enableDebugLogging && shouldLogDebug)
    // {
    //     float outLevel = outputBuffer.getMagnitude(0, 0, bufferToFill.numSamples);
    //     if (outLevel > 0.01f)
    //         juce::Logger::writeToLog("Final output level: " + juce::String(outLevel));
    // }

    samplePosition += bufferToFill.numSamples;
}

void AudioEngine::processMetronome(juce::AudioBuffer<float>& buffer, int numSamples)
{
    // Calculate beat positions
    juce::int64 startSample = samplePosition;
    juce::int64 endSample = startSample + numSamples;
    
    // Determine the range of beats that occur during this buffer
    juce::int64 firstBeatIndex = startSample / samplesPerBeat;
    juce::int64 lastBeatIndex = endSample / samplesPerBeat;
    
    // Add clicks for any beats that occur during this buffer
    for (juce::int64 beatIndex = firstBeatIndex; beatIndex <= lastBeatIndex; ++beatIndex)
    {
        juce::int64 beatSample = beatIndex * samplesPerBeat;
        
        // If this beat occurs during the current buffer
        if (beatSample >= startSample && beatSample < endSample)
        {
            // Calculate offset within the current buffer
            int offsetInBuffer = static_cast<int>(beatSample - startSample);
            
            // Calculate how many samples we can copy (don't go past buffer end)
            int samplesToAdd = juce::jmin(metronomeBuffer.getNumSamples(), numSamples - offsetInBuffer);
            
            // Add click samples to the output buffer
            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            {
                if (channel < metronomeBuffer.getNumChannels())
                {
                    // Add click audio, applying metronome volume
                    buffer.addFrom(channel, offsetInBuffer, metronomeBuffer, 
                                  channel, 0, samplesToAdd, metronomeVolume);
                }
            }
        }
    }
}

void AudioEngine::releaseResources()
{
    // Release resources for loop tracks
    for (int i = 0; i < NUM_TRACKS; ++i)
    {
        if (loopTracks[i] != nullptr)
            loopTracks[i]->releaseResources();
    }
    
    // Release resources for effects processors
    if (inputEffects != nullptr)
        inputEffects->releaseResources();
    
    for (int i = 0; i < NUM_TRACKS; ++i)
    {
        if (trackEffects[i] != nullptr)
            trackEffects[i]->releaseResources();
    }
}

//==============================================================================
bool AudioEngine::startRecording(int trackIndex)
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        // Log the operation for debugging
        logTrackOperation(trackIndex, "Starting recording");
        
        // If track is already playing, this is an overdub request
        bool isOverdub = loopTracks[trackIndex]->isPlaying();
        
        if (isOverdub) {
            // For overdubbing, we need special handling
            loopTracks[trackIndex]->startOverdubbing();
            return true;
        } else {
            // Normal recording start
            return loopTracks[trackIndex]->startRecording(bpm, currentSampleRate);
        }
    }
    juce::Logger::writeToLog("ERROR: startRecording called with invalid index: " + juce::String(trackIndex));
    return false;
}

void AudioEngine::stopRecording(int trackIndex)
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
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

void AudioEngine::earlyStopRecordingAndPlay(int trackIndex)
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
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

void AudioEngine::startOverdubbingAfterRecording(int trackIndex)
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        // Make sure the loop is properly finished
        loopTracks[trackIndex]->completeLoopCycle();
        
        // Stop recording
        loopTracks[trackIndex]->stopRecording();
        
        // Start playback from the beginning
        loopTracks[trackIndex]->startPlayback();
        
        // Remove the delay and start overdubbing immediately - this was causing state inconsistency
        loopTracks[trackIndex]->startOverdubbing();
        
        // Log for debugging
        juce::Logger::writeToLog("Auto-transitioned to overdub mode");
    }
}

bool AudioEngine::isTrackOverdubbing(int trackIndex) const
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        return loopTracks[trackIndex]->isOverdubbing();
    }
    return false;
}

void AudioEngine::startPlayback(int trackIndex)
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        loopTracks[trackIndex]->startPlayback();
    }
}

void AudioEngine::stopPlayback(int trackIndex)
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        loopTracks[trackIndex]->stopPlayback();
    }
}

void AudioEngine::clearTrack(int trackIndex)
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        loopTracks[trackIndex]->clear();
    }
}

bool AudioEngine::isTrackPlaying(int trackIndex) const
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        return loopTracks[trackIndex]->isPlaying();
    }
    return false;
}

bool AudioEngine::isTrackRecording(int trackIndex) const
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        return loopTracks[trackIndex]->isRecording();
    }
    return false;
}

float AudioEngine::getTrackProgress(int trackIndex) const
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        return loopTracks[trackIndex]->getPlaybackProgress();
    }
    return 0.0f;
}

int AudioEngine::getTrackLengthInSamples(int trackIndex) const
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        return loopTracks[trackIndex]->getLengthInSamples();
    }
    return 0;
}

void AudioEngine::setTrackVolume(int trackIndex, float volume)
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        loopTracks[trackIndex]->setVolume(volume);
    }
}

// Add the new getTrackVolume method after the existing setTrackVolume method
float AudioEngine::getTrackVolume(int trackIndex) const
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        return loopTracks[trackIndex]->getVolume();
    }
    return 0.8f; // Default volume if track index is invalid
}

//==============================================================================
void AudioEngine::setMetronomeActive(bool active)
{
    metronomeActive = active;
}

void AudioEngine::setMetronomeVolume(float volume)
{
    metronomeVolume = volume;
}

bool AudioEngine::isMetronomeActive() const
{
    return metronomeActive;
}

float AudioEngine::getMetronomeVolume() const
{
    return metronomeVolume;
}

//==============================================================================
void AudioEngine::setBPM(int newBpm)
{
    if (newBpm >= 40 && newBpm <= 300)
    {
        // DEBUGGING: Log BPM change
        juce::Logger::writeToLog("Changing BPM: " + juce::String(bpm) + " -> " + juce::String(newBpm) + 
                              " (sample rate: " + juce::String(currentSampleRate) + ")");
        
        bpm = newBpm;
        samplesPerBeat = static_cast<int>((60.0 / bpm) * currentSampleRate);
        
        // Update all tracks with new BPM
        for (int i = 0; i < NUM_TRACKS; ++i)
        {
            if (loopTracks[i] != nullptr) {
                loopTracks[i]->updateBPM(bpm, currentSampleRate);
            }
        }
        
        // Log the new samples per beat calculation
        juce::Logger::writeToLog("New BPM = " + juce::String(bpm) + ", samplesPerBeat = " + 
                             juce::String(samplesPerBeat) + " at sample rate " + 
                             juce::String(currentSampleRate));
    }
}

int AudioEngine::getBPM() const
{
    return bpm;
}

void AudioEngine::setMainVolume(float volume)
{
    mainVolume = juce::jlimit(0.0f, 1.0f, volume);
}

float AudioEngine::getMainVolume() const
{
    return mainVolume;
}

void AudioEngine::setInputGain(float gain)
{
    // Constrain the gain value between 0.0 and 1.0
    inputGain = juce::jlimit(0.0f, 1.0f, gain);
}

float AudioEngine::getInputGain() const
{
    return inputGain;
}

//==============================================================================

// Add methods to enable/disable the specific effects we're focusing on
void AudioEngine::enableInputEffect(const juce::String& effectName, bool enable)
{
    if (inputEffects != nullptr)
        inputEffects->enableNamedEffect(effectName, enable);
    
    // Debug log
    juce::Logger::writeToLog("Input effect " + effectName + (enable ? " enabled" : " disabled"));
}

void AudioEngine::enableTrackEffect(int trackIndex, const juce::String& effectName, bool enable)
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS && trackEffects[trackIndex] != nullptr)
    {
        trackEffects[trackIndex]->enableNamedEffect(effectName, enable);
        
        // Debug log
        juce::Logger::writeToLog("Track " + juce::String(trackIndex) + " effect " + 
                             effectName + (enable ? " enabled" : " disabled"));
        
        // Ensure track effect processor is properly setup
        if (enable && currentSampleRate > 0) {
            trackEffects[trackIndex]->prepareToPlay(currentBlockSize, currentSampleRate);
        }
    }
    else
    {
        juce::Logger::writeToLog("ERROR: Invalid track index or null processor: " + 
                             juce::String(trackIndex) + ", effect: " + effectName);
    }
}

//==============================================================================
void AudioEngine::saveProject(const juce::File& file)
{
    // Create XML and save state to it
    auto xmlProject = std::make_unique<juce::XmlElement>("JUCELoopStationProject");
    saveState(xmlProject.get());
    
    // Write XML to file
    if (auto outStream = file.createOutputStream())
        xmlProject->writeTo(*outStream);
}

void AudioEngine::loadProject(const juce::File& file)
{
    // Parse the XML file
    if (auto xmlProject = juce::XmlDocument::parse(file))
        loadState(xmlProject.get());
}

void AudioEngine::exportAudio(const juce::File& file, bool isMP3)
{
    // Create a temporary buffer to mix all tracks
    const int numChannels = 2;
    juce::int64 maxLength = 0;
    
    // Find the longest track
    for (const auto& track : loopTracks)
    {
        if (track->getLengthInSamples() > maxLength)
        {
            maxLength = track->getLengthInSamples();
        }
    }
    
    // If there's nothing to export, return
    if (maxLength == 0)
        return;
    
    // Create a writer for the output file
    std::unique_ptr<juce::AudioFormatWriter> writer;
    std::unique_ptr<juce::FileOutputStream> fileStream(new juce::FileOutputStream(file));
    
    if (fileStream->openedOk())
    {
        if (isMP3)
        {
            #if JUCE_USE_LAME_AUDIO_FORMAT
            juce::MP3AudioFormat mp3Format;
            writer.reset(mp3Format.createWriterFor(fileStream.get(), currentSampleRate, 
                                                  numChannels, 16, {}, 0));
            #else
            // MP3 export not available
            return;
            #endif
        }
        else
        {
            juce::WavAudioFormat wavFormat;
            writer.reset(wavFormat.createWriterFor(fileStream.get(), currentSampleRate, 
                                                  numChannels, 16, {}, 0));
        }
    }
    
    if (writer != nullptr)
    {
        // Create a buffer for the mixed output
        juce::AudioBuffer<float> mixBuffer(numChannels, static_cast<int>(maxLength));
        mixBuffer.clear();
        
        // Mix all tracks into the buffer
        for (auto& track : loopTracks)
        {
            track->mixToBuffer(mixBuffer, 0, static_cast<int>(maxLength));
        }
        
        // Apply track effects
        for (auto& fx : trackEffects)
            fx->process(mixBuffer);
        
        // Apply main volume
        mixBuffer.applyGain(mainVolume);
        
        // Write to the file
        writer->writeFromAudioSampleBuffer(mixBuffer, 0, mixBuffer.getNumSamples());
    }
}

//==============================================================================
// NEW: Implementation of isLoopFinished, delegates to the LoopTrack instance.
// Assumes LoopTrack class has a isLoopFinished() method.
bool AudioEngine::isLoopFinished(int trackIndex) const
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        return loopTracks[trackIndex]->isLoopFinished();
    }
    return false;
}

// NEW: Get recording progress for visualization during recording
float AudioEngine::getRecordingProgress(int trackIndex) const
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        // Get recording position progress from the track
        return loopTracks[trackIndex]->getRecordingProgress();
    }
    return 0.0f;
}

//==============================================================================
// NEW: Track settings methods
void AudioEngine::setTrackLoopLength(int trackIndex, int beats)
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        loopTracks[trackIndex]->setLoopLengthInBeats(beats);
        
        // If track is empty, we should immediately apply the new loop length calculation
        if (loopTracks[trackIndex]->getLengthInSamples() == 0)
        {
            loopTracks[trackIndex]->updateBPM(bpm, currentSampleRate);
        }
    }
}

int AudioEngine::getTrackLoopLength(int trackIndex) const
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        return loopTracks[trackIndex]->getLoopLengthInBeats();
    }
    return 16; // Default to 16 beats if invalid track index
}

void AudioEngine::setTrackSyncToTempo(int trackIndex, bool syncEnabled)
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        loopTracks[trackIndex]->setSynchronizedToTempo(syncEnabled);
    }
}

bool AudioEngine::getTrackSyncToTempo(int trackIndex) const
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        return loopTracks[trackIndex]->isSynchronizedToTempo();
    }
    return true; // Default to true if invalid track index
}

// NEW: Track pan control
void AudioEngine::setTrackPan(int trackIndex, float pan)
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        loopTracks[trackIndex]->setPan(pan);
    }
}

float AudioEngine::getTrackPan(int trackIndex) const
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        return loopTracks[trackIndex]->getPan();
    }
    return 0.0f; // Default to center if invalid track index
}

// NEW: Track input monitoring
void AudioEngine::setTrackInputMonitoring(int trackIndex, bool enabled)
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        loopTracks[trackIndex]->setInputMonitoring(enabled);
    }
}

bool AudioEngine::getTrackInputMonitoring(int trackIndex) const
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        return loopTracks[trackIndex]->isInputMonitoringEnabled();
    }
    return false; // Default to false if invalid track index
}

bool AudioEngine::hasContent(int trackIndex) const
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
        return loopTracks[trackIndex]->hasContent();
    return false;
}

//==============================================================================
void AudioEngine::processInputEffects(juce::AudioBuffer<float>& buffer)
{
    // Process input effects
    if (inputEffects != nullptr)
    {
        inputEffects->process(buffer);
    }
    
    // Now apply track effects if applicable
    int currentSelectedTrack = -1; // You need a way to determine which track is selected
    
    // If we have a selected track and it's playing, process its effects
    if (currentSelectedTrack >= 0 && currentSelectedTrack < NUM_TRACKS && 
        loopTracks[currentSelectedTrack] && loopTracks[currentSelectedTrack]->isPlaying())
    {
        if (trackEffects[currentSelectedTrack] != nullptr)
        {
            // Apply track effects to the buffer
            trackEffects[currentSelectedTrack]->process(buffer);
        }
    }
}

void AudioEngine::updateTracks()
{
    // Called after processing each block to update track states
    for (auto& track : loopTracks)
    {
        // Loop completion checks and state updates happen here
    }
}

//==============================================================================
void AudioEngine::saveState(juce::XmlElement* xml) const
{
    if (xml == nullptr)
        return;
        
    // Save global settings
    xml->setAttribute("mainVolume", mainVolume);
    xml->setAttribute("inputGain", inputGain);
    xml->setAttribute("bpm", bpm);
    xml->setAttribute("metronomeActive", metronomeActive);
    xml->setAttribute("metronomeVolume", metronomeVolume);
    
    // Save input effects
    auto* inputEffectsXml = xml->createNewChildElement("InputEffects");
    if (inputEffects != nullptr)
        inputEffects->saveToXml(inputEffectsXml);
    
    // Save tracks
    auto* tracksXml = xml->createNewChildElement("Tracks");
    for (int i = 0; i < NUM_TRACKS; ++i)
    {
        auto* trackXml = tracksXml->createNewChildElement("Track");
        trackXml->setAttribute("index", i);
        loopTracks[i]->saveToXml(trackXml);
    }
}

void AudioEngine::loadState(const juce::XmlElement* xml)
{
    if (xml == nullptr)
        return;
        
    // Load global settings
    mainVolume = static_cast<float>(xml->getDoubleAttribute("mainVolume", 0.75));
    inputGain = static_cast<float>(xml->getDoubleAttribute("inputGain", 0.75));
    setBPM(xml->getIntAttribute("bpm", 120)); // Use setBPM to ensure proper updates
    metronomeActive = xml->getBoolAttribute("metronomeActive", false);
    metronomeVolume = static_cast<float>(xml->getDoubleAttribute("metronomeVolume", 0.7));
    
    // Load input effects
    if (auto* inputEffectsXml = xml->getChildByName("InputEffects"))
    {
        if (inputEffects != nullptr)
            inputEffects->loadFromXml(inputEffectsXml);
    }
    
    // Load tracks - modern XML iteration
    if (auto* tracksXml = xml->getChildByName("Tracks"))
    {
        // Use C++11 range-based for loop with getChildIterator instead of deprecated macro
        for (auto* trackXml : tracksXml->getChildIterator())
        {
            if (trackXml->hasTagName("Track"))
            {
                int index = trackXml->getIntAttribute("index", -1);
                if (index >= 0 && index < NUM_TRACKS)
                {
                    loopTracks[index]->loadFromXml(trackXml);
                }
            }
        }
    }
}

//==============================================================================
// Undo functionality
bool AudioEngine::undoLastOverdub(int trackIndex)
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        bool success = loopTracks[trackIndex]->undoLastOverdub();
        if (success)
            juce::Logger::writeToLog("Undid last overdub on track " + juce::String(trackIndex + 1));
        return success;
    }
    return false;
}

bool AudioEngine::canUndoTrack(int trackIndex) const
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        return loopTracks[trackIndex]->canUndo();
    }
    return false;
}

// Add the missing processBlock implementation

void AudioEngine::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    // FIX: DO NOT process tracks here, as they are already processed in getNextAudioBlock
    // Just apply effects directly to the buffer
    juce::ignoreUnused(midiMessages);
    
    // Optional: Process input effects if needed
    if (inputEffects != nullptr)
        inputEffects->process(buffer);
    
    // DO NOT process each track here - would cause double processing!
    // Just apply track effects directly if needed
    
    // DEBUGGING: Log that processBlock is being called
    static int processBlockCounter = 0;
    if (++processBlockCounter % 200 == 0) {
        juce::Logger::writeToLog("WARNING: AudioEngine::processBlock called - tracks should NOT be processed here");
    }
}

// Add the missing getTrackRealAudioLevel implementation
float AudioEngine::getTrackRealAudioLevel(int trackIndex) const
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS && loopTracks[trackIndex] != nullptr)
    {
        // Get the current audio level from the LoopTrack itself
        float rawLevel = loopTracks[trackIndex]->getCurrentLevel();
        
        // Apply the track's volume setting
        float trackVolume = loopTracks[trackIndex]->getVolume();
        return rawLevel * trackVolume;
    }
    return 0.0f;
}

// Implement new methods for named effects
void AudioEngine::enableNamedEffect(const juce::String& effectName, bool enable)
{
    if (inputEffects != nullptr) {
        inputEffects->enableNamedEffect(effectName, enable);
        juce::Logger::writeToLog("AudioEngine: Input effect " + effectName + 
                            (enable ? " enabled" : " disabled"));
    } else {
        juce::Logger::writeToLog("ERROR: Null inputEffects in enableNamedEffect");
    }
}

bool AudioEngine::isNamedEffectEnabled(const juce::String& effectName) const
{
    if (inputEffects != nullptr)
        return inputEffects->isNamedEffectEnabled(effectName);
    
    juce::Logger::writeToLog("ERROR: Null inputEffects in isNamedEffectEnabled");
    return false;
}

void AudioEngine::setNamedEffectParameter(const juce::String& effectName, int paramIndex, float value)
{
    // Add more detailed logging
    juce::Logger::writeToLog("AudioEngine: Setting input effect " + effectName + 
                         " param " + juce::String(paramIndex) + 
                         " to value " + juce::String(value));
    
    if (inputEffects != nullptr) {
        inputEffects->setNamedEffectParameter(effectName, paramIndex, value);
    } else {
        juce::Logger::writeToLog("ERROR: Null inputEffects in setNamedEffectParameter");
    }
}

float AudioEngine::getNamedEffectParameter(const juce::String& effectName, int paramIndex) const
{
    if (inputEffects != nullptr)
        return inputEffects->getNamedEffectParameter(effectName, paramIndex);
    
    juce::Logger::writeToLog("ERROR: Null inputEffects in getNamedEffectParameter");
    return 0.0f;
}

// Track effect methods with named effects
bool AudioEngine::isNamedEffectEnabled(const juce::String& effectName, int trackIndex) const
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS && trackEffects[trackIndex] != nullptr)
        return trackEffects[trackIndex]->isNamedEffectEnabled(effectName);
    
    if (trackIndex < 0 || trackIndex >= NUM_TRACKS)
        juce::Logger::writeToLog("ERROR: Invalid track index " + juce::String(trackIndex) + " in isNamedEffectEnabled");
    else
        juce::Logger::writeToLog("ERROR: Null trackEffect for track " + juce::String(trackIndex) + " in isNamedEffectEnabled");
    
    return false;
}

void AudioEngine::setTrackNamedEffectParameter(int trackIndex, const juce::String& effectName, int paramIndex, float value)
{
    // Add more detailed logging
    juce::Logger::writeToLog("AudioEngine: Setting track " + juce::String(trackIndex) + 
                         " effect " + effectName + 
                         " param " + juce::String(paramIndex) + 
                         " to value " + juce::String(value));
    
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS && trackEffects[trackIndex] != nullptr) {
        trackEffects[trackIndex]->setNamedEffectParameter(effectName, paramIndex, value);
    } else {
        if (trackIndex < 0 || trackIndex >= NUM_TRACKS)
            juce::Logger::writeToLog("ERROR: Invalid track index " + juce::String(trackIndex) + " in setTrackNamedEffectParameter");
        else
            juce::Logger::writeToLog("ERROR: Null trackEffect for track " + juce::String(trackIndex) + " in setTrackNamedEffectParameter");
    }
}

float AudioEngine::getTrackNamedEffectParameter(int trackIndex, const juce::String& effectName, int paramIndex) const
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS && trackEffects[trackIndex] != nullptr)
        return trackEffects[trackIndex]->getNamedEffectParameter(effectName, paramIndex);
    
    if (trackIndex < 0 || trackIndex >= NUM_TRACKS)
        juce::Logger::writeToLog("ERROR: Invalid track index " + juce::String(trackIndex) + " in getTrackNamedEffectParameter");
    else
        juce::Logger::writeToLog("ERROR: Null trackEffect for track " + juce::String(trackIndex) + " in getTrackNamedEffectParameter");
    
    return 0.0f;
}

// Add new methods for direct monitoring control
void AudioEngine::setDirectMonitoringEnabled(bool enabled)
{
    directMonitoringEnabled = enabled;
    juce::Logger::writeToLog("Direct input monitoring " + juce::String(enabled ? "enabled" : "disabled"));
}

bool AudioEngine::isDirectMonitoringEnabled() const
{
    return directMonitoringEnabled;
}

void AudioEngine::validateTrackEffects() const
{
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

void AudioEngine::logTrackOperation(int trackIndex, const juce::String& operation) const
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS) {
        juce::Logger::writeToLog("TRACK " + juce::String(trackIndex) + ": " + operation);
    } else {
        juce::Logger::writeToLog("ERROR: Invalid track index " + juce::String(trackIndex) + 
                                " for operation: " + operation);
    }
}

// Add the new helper method for initializing effect parameters
void AudioEngine::initializeEffectParameters()
{
    if (menuStateManager == nullptr) {
        juce::Logger::writeToLog("ERROR: Cannot initialize effect parameters, MenuStateManager is null");
        return;
    }
    
    if (inputEffects == nullptr) {
        juce::Logger::writeToLog("ERROR: Cannot initialize effect parameters, inputEffects is null");
        return;
    }
    
    juce::Logger::writeToLog("Initializing effect parameters from MenuStateManager");
    
    // Now we can safely call the method
    inputEffects->initializeDefaultParameters(menuStateManager);

    // Initialize default parameters for track effects
    for (int i = 0; i < NUM_TRACKS; ++i)
    {
        if (trackEffects[i] != nullptr)
        {
            trackEffects[i]->initializeDefaultParameters(menuStateManager);
        }
        else
        {
            juce::Logger::writeToLog("ERROR: Track effect processor for track " + juce::String(i) + " is null");
        }
    }
}

// Playback control
void AudioEngine::setTrackPlaybackDirection(int trackIndex, bool isForward)
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        loopTracks[trackIndex]->setPlaybackDirection(isForward);
        juce::Logger::writeToLog("Track " + juce::String(trackIndex) + " playback direction set to " + 
                            (isForward ? "forward" : "reverse"));
    }
}

bool AudioEngine::isTrackPlayingForward(int trackIndex) const
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        return loopTracks[trackIndex]->isPlaybackForward();
    }
    return true; // Default to forward
}

void AudioEngine::setTrackPlayPosition(int trackIndex, int newPosition)
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        loopTracks[trackIndex]->setPlayPosition(newPosition);
    }
}

int AudioEngine::getTrackPlayPosition(int trackIndex) const
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        return loopTracks[trackIndex]->getCurrentPlayPosition();
    }
    return 0;
}

void AudioEngine::provideTrackBuffersToEffects()
{
    // Create an array of buffer pointers
    std::array<juce::AudioBuffer<float>*, NUM_TRACKS> trackBuffers;
    
    // Fill array with track buffers
    for (int i = 0; i < NUM_TRACKS; ++i)
    {
        if (loopTracks[i] != nullptr)
        {
            trackBuffers[i] = loopTracks[i]->getAudioBuffer();
        }
        else
        {
            trackBuffers[i] = nullptr;
        }
    }
    
    // Provide these buffers to input effects (for vocoder etc.)
    if (inputEffects != nullptr)
    {
        inputEffects->setTrackAudioBuffers(trackBuffers);
    }
    
    // Also provide track buffers to each track effect processor
    for (int i = 0; i < NUM_TRACKS; ++i)
    {
        if (trackEffects[i] != nullptr)
        {
            // Let each track effects processor know about all track buffers
            trackEffects[i]->setTrackAudioBuffers(trackBuffers);
        }
    }
}

// Add setter/getter implementations for the input route volume
void AudioEngine::setInputRouteVolume(float volume)
{
    // Constrain the volume value between 0.0 and 1.0
    DBG("TTest: AE Setting input route volume: " + juce::String(volume));
    inputRouteVolume = juce::jlimit(0.0f, 1.0f, volume);
}

float AudioEngine::getInputRouteVolume() const
{
    return inputRouteVolume;
}

void AudioEngine::setOscillatorBuffer(const juce::AudioBuffer<float>& buffer)
{
    // Make sure our buffer is the right size
    if (oscillatorBuffer.getNumSamples() < buffer.getNumSamples() || 
        oscillatorBuffer.getNumChannels() != buffer.getNumChannels())
    {
        oscillatorBuffer.setSize(buffer.getNumChannels(), buffer.getNumSamples());
    }
    
    // Copy the buffer data
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        oscillatorBuffer.copyFrom(ch, 0, buffer, ch, 0, buffer.getNumSamples());
    }
    
    // Log the actual peak level for debugging
    float peakLevel = 0.0f;
    for (int ch = 0; ch < buffer.getNumChannels(); ch++)
    {
        for (int i = 0; i < buffer.getNumSamples(); i++)
        {
            peakLevel = juce::jmax(peakLevel, std::abs(buffer.getSample(ch, i)));
        }
    }
    
    juce::Logger::writeToLog("AudioEngine received oscillator buffer with peak level: " + juce::String(peakLevel));
}

void AudioEngine::enableOscillator(bool shouldEnable)
{
    oscillatorEnabled = shouldEnable;
}

bool AudioEngine::isOscillatorEnabled() const
{
    return oscillatorEnabled;
}