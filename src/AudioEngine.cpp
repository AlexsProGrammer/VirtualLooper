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
    // CRITICAL: Ensure sample rate is valid before using it
    if (sampleRate <= 0) {
        juce::Logger::writeToLog("AudioEngine::prepareToPlay ERROR: Invalid sample rate received: " + juce::String(sampleRate) + ". Using 44100.");
        sampleRate = 44100.0;
    }
    if (samplesPerBlockExpected <= 0) {
         juce::Logger::writeToLog("AudioEngine::prepareToPlay ERROR: Invalid block size received: " + juce::String(samplesPerBlockExpected) + ". Using 512.");
        samplesPerBlockExpected = 512;
    }

    currentSampleRate = sampleRate;
    currentBlockSize = samplesPerBlockExpected;
    samplePosition = 0; // Reset sample position

    juce::Logger::writeToLog("AudioEngine::prepareToPlay - Sample Rate: " + juce::String(currentSampleRate) +
                             ", Block Size: " + juce::String(currentBlockSize));

    // Prepare input effects
    if (inputEffects)
        inputEffects->prepareToPlay(samplesPerBlockExpected, currentSampleRate);

    // Prepare metronome buffer
    generateMetronomeSamples(); // Generate based on initial BPM and new sample rate

    // Prepare loop tracks and their effects processors
    for (int i = 0; i < NUM_TRACKS; ++i)
    {
        if (loopTracks[i])
            loopTracks[i]->prepareToPlay(samplesPerBlockExpected, currentSampleRate);
        if (trackEffects[i])
            trackEffects[i]->prepareToPlay(samplesPerBlockExpected, currentSampleRate);
    }

    // Update BPM-dependent calculations for all components
    setBPM(bpm); // Re-calculate samplesPerBeat and update tracks/effects

    // Provide track buffers AFTER tracks are prepared
    provideTrackBuffersToEffects();

    // Initialize effect parameters if menu manager is set
    if (menuStateManager) {
        initializeEffectParameters();
    }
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
    // Clear the buffer initially. This is important as processBlock now assumes
    // the buffer contains raw input initially, but adds processed audio later.
    // If bufferToFill.buffer points to the same memory as the input device provides,
    // clearing it here might be wrong. However, typically bufferToFill is a separate
    // buffer the host wants filled. Let's clear it to be safe.
    bufferToFill.clearActiveBufferRegion();

    // Create a temporary MidiBuffer (usually empty for audio sources).
    juce::MidiBuffer emptyMidiBuffer;

    // Call the main processBlock method. processBlock will handle copying input
    // from bufferToFill.buffer if needed (though the current implementation
    // assumes buffer IS the input initially).
    // Let's adjust processBlock slightly to handle this delegation better.

    // --- Modification for getNextAudioBlock delegation ---
    // Instead of processBlock reading directly from 'buffer', let's assume
    // bufferToFill.buffer contains the input, and bufferToFill.buffer is also
    // the output buffer to fill.

    // Create a temporary buffer to hold the raw input from bufferToFill
    juce::AudioBuffer<float> rawInputSnapshot(bufferToFill.buffer->getNumChannels(), bufferToFill.numSamples);
    rawInputSnapshot.copyFrom(0, 0, *bufferToFill.buffer, 0, bufferToFill.startSample, bufferToFill.numSamples);
    if (rawInputSnapshot.getNumChannels() > 1) {
        rawInputSnapshot.copyFrom(1, 0, *bufferToFill.buffer, 1, bufferToFill.startSample, bufferToFill.numSamples);
        // Add more channels if needed...
    }


    // Now call processBlock, passing the buffer to be filled (which processBlock will clear and refill)
    // and potentially the rawInputSnapshot if processBlock needs it separately (it doesn't with the current logic).
    // The current processBlock copies from the buffer passed to it, so this should work.
    processBlock(*bufferToFill.buffer, emptyMidiBuffer);
    return;

    auto* buffer = bufferToFill.buffer;
    int numSamples = bufferToFill.numSamples;
    int startSample = bufferToFill.startSample;

    // --- 1. Prepare Input Buffer ---
    juce::AudioBuffer<float> inputBuffer(buffer->getNumChannels(), numSamples);
    // Copy raw input from bufferToFill *before* clearing it
    for (int ch = 0; ch < inputBuffer.getNumChannels(); ++ch) {
        // Ensure we don't read past the bufferToFill's valid region
        inputBuffer.copyFrom(ch, 0, *buffer, ch, startSample, numSamples);
    }
    inputBuffer.applyGain(inputGain); // Apply input gain

    // Add oscillator if enabled
    if (oscillatorEnabled && oscillatorBuffer.getNumSamples() > 0) {
        const float oscGain = 0.5f; // Adjust oscillator volume if needed
        for (int ch = 0; ch < juce::jmin(inputBuffer.getNumChannels(), oscillatorBuffer.getNumChannels()); ++ch) {
            // Ensure we don't read past the oscillator buffer's size
            inputBuffer.addFrom(ch, 0, oscillatorBuffer, ch, 0, juce::jmin(numSamples, oscillatorBuffer.getNumSamples()), oscGain);
        }
    }

    // --- 2. Process Input Effects ---
    // Apply input effects to the prepared inputBuffer
    if (inputEffects != nullptr) {
        inputEffects->process(inputBuffer);
    }

    // --- 3. Clear Output Buffer ---
    // Now it's safe to clear the main output buffer provided by the host
    buffer->clear(startSample, numSamples);

    // --- 4. Prepare Track Segments & Apply Track Effects ---
    std::array<juce::AudioBuffer<float>, NUM_TRACKS> trackSegments;
    juce::AudioPlayHead::CurrentPositionInfo posInfo; // For effects needing transport info
    posInfo.bpm = bpm;
    posInfo.timeSigNumerator = 4; // Assuming 4/4 time signature
    posInfo.timeSigDenominator = 4;
    posInfo.isPlaying = true; // Assume playing for effect context, adjust if needed
    posInfo.isRecording = false; // Assume not recording for effect context, adjust if needed
    posInfo.timeInSamples = samplePosition;
    posInfo.ppqPosition = samplesPerBeat > 0 ? (double)samplePosition / samplesPerBeat : 0.0; // Calculate PPQ

    for (int i = 0; i < NUM_TRACKS; ++i) {
        // Check if track exists, is playing, and has content
        if (loopTracks[i] != nullptr && loopTracks[i]->isPlaying() && loopTracks[i]->hasContent()) {
            trackSegments[i].setSize(buffer->getNumChannels(), numSamples);
            trackSegments[i].clear();

            // Get the raw audio segment for this block from the loop track
            loopTracks[i]->getPlaybackSegment(trackSegments[i], numSamples);

            // Apply track-specific effects *to this segment*
            if (trackEffects[i] != nullptr) {
                const auto& fullLoopBuffer = loopTracks[i]->getLoopBuffer(); // Get reference to the full loop
                int trackPlayPos = loopTracks[i]->getCurrentPlayPosition(); // Current position within the loop
                int loopLength = loopTracks[i]->getLengthInSamples();       // Total length of the loop
                // Calculate samples per beat specifically for this track's settings
                double samplesPerBeatForTrack = (loopTracks[i]->getCurrentBPM() > 0 && loopTracks[i]->getCurrentSampleRate() > 0)
                                                ? (60.0 / loopTracks[i]->getCurrentBPM()) * loopTracks[i]->getCurrentSampleRate()
                                                : 0.0;

                // Process the segment using the track effects processor
                trackEffects[i]->processTrackEffects(i,
                                                     fullLoopBuffer,      // Provide the full loop buffer for context
                                                     trackSegments[i],    // Process the segment buffer in place
                                                     numSamples,
                                                     trackPlayPos,
                                                     loopLength,
                                                     samplesPerBeatForTrack,
                                                     posInfo);
            }
        }
    }

    // --- 5. Process Recording & Advance Playheads ---
    for (int i = 0; i < NUM_TRACKS; ++i) {
        if (loopTracks[i] != nullptr) {
            // Handle recording/overdubbing: Pass the *processed* inputBuffer
            if (loopTracks[i]->isRecording() || loopTracks[i]->isOverdubbing()) {
                // Ensure the inputBuffer has the correct number of channels for the track
                // (This example assumes stereo, adjust if tracks can be mono)
                loopTracks[i]->processRecording(inputBuffer, numSamples);
            }

            // Advance the track's internal playhead *after* retrieving the segment for this block
            if (loopTracks[i]->isPlaying()) {
                 loopTracks[i]->advancePlayhead(numSamples);
            }
        }
    }

    // --- 6. Mix Processed Track Segments to Output ---
    for (int i = 0; i < NUM_TRACKS; ++i) {
        // Check if track exists, was playing, and has a processed segment
        if (loopTracks[i] != nullptr && trackSegments[i].getNumSamples() > 0) {
            // Apply volume and pan *to the processed segment*
            float vol = loopTracks[i]->getVolume();
            float pan = loopTracks[i]->getPan();
            trackSegments[i].applyGain(vol); // Apply volume gain

            // Apply panning if the segment is stereo
            if (trackSegments[i].getNumChannels() >= 2) {
                loopTracks[i]->applyPanToBuffer(trackSegments[i].getWritePointer(0),
                                                trackSegments[i].getWritePointer(1),
                                                numSamples);
            }

            // Mix the final track segment into the main output buffer
            for (int ch = 0; ch < juce::jmin(buffer->getNumChannels(), trackSegments[i].getNumChannels()); ++ch) {
                buffer->addFrom(ch, startSample, trackSegments[i], ch, 0, numSamples);
            }
        }
    }

    // --- 7. Add Metronome ---
    if (metronomeActive) {
        // Use a temporary buffer for metronome to avoid conflicts
        juce::AudioBuffer<float> metronomeBuffer(buffer->getNumChannels(), numSamples);
        metronomeBuffer.clear();
        processMetronome(metronomeBuffer, numSamples); // Generate metronome clicks

        // Mix metronome into the main output buffer
        for (int ch = 0; ch < buffer->getNumChannels(); ++ch) {
            buffer->addFrom(ch, startSample, metronomeBuffer, ch, 0, numSamples);
        }
    }

    // --- 8. Add Direct Monitoring ---
    if (directMonitoringEnabled) {
        // Create a temporary buffer for the direct monitoring signal
        juce::AudioBuffer<float> directMonitorBuffer(inputBuffer.getNumChannels(), numSamples);
        directMonitorBuffer.makeCopyOf(inputBuffer); // Copy the *processed* input
        directMonitorBuffer.applyGain(inputRouteVolume); // Apply the dedicated input route volume

        // Mix the direct monitoring signal into the main output buffer
        for (int ch = 0; ch < juce::jmin(buffer->getNumChannels(), directMonitorBuffer.getNumChannels()); ++ch) {
            buffer->addFrom(ch, startSample, directMonitorBuffer, ch, 0, numSamples);
        }
    }

    // --- 9. Apply Main Volume ---
    // Apply the final master volume to the entire output buffer region
    buffer->applyGain(startSample, numSamples, mainVolume);

    // --- 10. Update Levels and Sample Position ---
    // Calculate RMS level of the processed input buffer for input meter
    float rawInputLevel = inputBuffer.getMagnitude(0, 0, numSamples);
    inputLevelSmoothing = 0.8f * inputLevelSmoothing + 0.2f * rawInputLevel; // Apply smoothing
    currentInputLevel = inputLevelSmoothing;

    // Calculate RMS level of the final output buffer for output meter
    // Use getMagnitude with range for accuracy
    float rawOutputLevel = buffer->getMagnitude(startSample, numSamples);
    outputLevelSmoothing = 0.8f * outputLevelSmoothing + 0.2f * rawOutputLevel; // Apply smoothing
    currentOutputLevel = outputLevelSmoothing;

    // Advance the global sample position
    samplePosition += numSamples;

    // Call updateTracks to handle potential state changes like loop completion
    updateTracks();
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
    if (newBpm <= 0) {
        juce::Logger::writeToLog("AudioEngine::setBPM WARNING: Invalid BPM received: " + juce::String(newBpm) + ". Ignoring.");
        return;
    }

    bpm = newBpm;
    juce::Logger::writeToLog("AudioEngine::setBPM - BPM set to: " + juce::String(bpm));

    // Recalculate samples per beat based on the potentially updated sample rate
    if (currentSampleRate > 0) {
        samplesPerBeat = static_cast<int>(juce::roundToInt((60.0 / bpm) * currentSampleRate));
        juce::Logger::writeToLog("AudioEngine::setBPM - Calculated samplesPerBeat: " + juce::String(samplesPerBeat));
    } else {
        samplesPerBeat = 0; // Invalid state
        juce::Logger::writeToLog("AudioEngine::setBPM - Warning: Sample rate is zero, cannot calculate samplesPerBeat.");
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
     // Update input effects processor tempo (if any effects need it)
     if (inputEffects) {
         inputEffects->updateTrackTempo(-1, bpm, currentSampleRate, 0); // Use -1 for input chain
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
    // Check track index validity
    if (!isTrackIndexValid(trackIndex)) {
        juce::Logger::writeToLog("WARNING: Invalid track index " + juce::String(trackIndex) + 
                            " in enableTrackEffect");
        return;
    }
    
    // Check if track effect exists
    if (trackEffects[trackIndex] == nullptr) {
        juce::Logger::writeToLog("WARNING: Track effect processor is null for track " + 
                            juce::String(trackIndex));
        return;
    }
    
    // Enable/disable the track effect
    juce::Logger::writeToLog((enable ? "Enabling" : "Disabling") + 
                         juce::String(" track effect '") + effectName + 
                         "' for track " + juce::String(trackIndex));
                        
    trackEffects[trackIndex]->enableNamedEffect(effectName, enable);
    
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

// This is the main processing callback from the audio device
void AudioEngine::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& /*midiMessages*/)
{
    // Use a ScopedNoDenormals object to prevent denormalisation issues.
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels(); // Use the host buffer's channel count

    // --- Get Timing Information ---
    juce::AudioPlayHead* playHead = getPlayHead();
    juce::AudioPlayHead::CurrentPositionInfo posInfo;
    // (Keep existing timing info logic here...)
    if (playHead && playHead->getCurrentPosition(posInfo))
    {
        // Optional: Update BPM if host tempo changed (if applicable)
        // if (posInfo.bpm != bpm) { setBPM(static_cast<int>(posInfo.bpm + 0.5)); }
    }
    else
    {
        // Create placeholder timing info if playhead not available (e.g., standalone)
        posInfo.bpm = bpm;
        posInfo.timeSigNumerator = 4;
        posInfo.timeSigDenominator = 4;
        posInfo.isPlaying = true; // Assume playing for standalone calculation
        posInfo.isRecording = false;
        posInfo.timeInSamples = samplePosition;
        // Ensure samplesPerBeat is valid before division
        posInfo.ppqPosition = (samplesPerBeat > 0) ? (double)samplePosition / samplesPerBeat : 0.0;
        posInfo.ppqPositionOfLastBarStart = fmod(posInfo.ppqPosition, posInfo.timeSigNumerator);
        posInfo.frameRate = juce::AudioPlayHead::FrameRateType::fps25; // Placeholder
    }

    // Calculate samples per beat based on current BPM and sample rate
    // Ensure samplesPerBeat is updated if BPM or sampleRate changes (handled in setBPM)
    double currentSamplesPerBeat = (samplesPerBeat > 0) ? static_cast<double>(samplesPerBeat) : 0.0;


    // --- 1. Prepare Input Buffer (Capture Raw Input + Oscillator) ---
    juce::AudioBuffer<float> inputBuffer(numChannels, numSamples);
    // Copy raw input from the host buffer *before* clearing it
    inputBuffer.makeCopyOf(buffer); // Simple copy of the whole buffer content

    // Apply input gain to the separate input buffer
    inputBuffer.applyGain(inputGain);

    // Add oscillator if enabled (using the logic from your old function)
    // NOTE: Ensure oscillatorBuffer is generated/updated elsewhere (e.g., in a timer or separate thread)
    if (oscillatorEnabled && oscillatorBuffer.getNumSamples() > 0) {
        const float oscGain = 0.5f; // Adjust oscillator volume if needed
        int samplesToCopy = juce::jmin(numSamples, oscillatorBuffer.getNumSamples());
        for (int ch = 0; ch < juce::jmin(inputBuffer.getNumChannels(), oscillatorBuffer.getNumChannels()); ++ch) {
            // Add oscillator audio to the input buffer
            inputBuffer.addFrom(ch, 0, oscillatorBuffer, ch, 0, samplesToCopy, oscGain);
        }
    }

    // --- 2. Process Input Effects ---
    // Apply input effects to the prepared inputBuffer
    if (inputEffects != nullptr) {
        inputEffects->process(inputBuffer); // Process the separate input buffer
    }

    // --- 3. Clear the Main Output Buffer ---
    // Now it's safe to clear the host buffer, as raw input is captured in inputBuffer
    buffer.clear();

    // --- 4. Track Processing (Playback & Effects) ---
    // Create a temporary buffer to mix track outputs into
    juce::AudioBuffer<float> mixedTracksBuffer(numChannels, numSamples);
    mixedTracksBuffer.clear();

    for (int i = 0; i < NUM_TRACKS; ++i)
    {
        if (loopTracks[i] && loopTracks[i]->isPlaying() && loopTracks[i]->hasContent()) // Check hasContent
        {
            // Get track-specific data
            const int trackPlayPosition = loopTracks[i]->getCurrentPlayPosition();
            const juce::AudioBuffer<float>& fullLoopBuffer = loopTracks[i]->getLoopBuffer();
            const int loopLengthInSamples = loopTracks[i]->getLengthInSamples();

            if (loopLengthInSamples > 0 && fullLoopBuffer.getNumSamples() >= loopLengthInSamples) // Ensure buffer is valid
            {
                // Create a temporary buffer for this track's output for this block
                juce::AudioBuffer<float> trackOutputSegment(numChannels, numSamples);
                trackOutputSegment.clear();

                // 1. Get the raw audio segment for this block
                loopTracks[i]->getPlaybackSegment(trackOutputSegment, numSamples);

                // 2. Process Track Effects (Non-destructive on trackOutputSegment)
                if (trackEffects[i])
                {
                    // Pass the FULL loop buffer, the segment buffer (for output), and timing info
                    trackEffects[i]->processTrackEffects(i,
                                                         fullLoopBuffer,
                                                         trackOutputSegment, // Effect reads/writes here
                                                         numSamples,
                                                         trackPlayPosition,
                                                         loopLengthInSamples,
                                                         currentSamplesPerBeat, // Use engine's samplesPerBeat
                                                         posInfo);
                }

                // 3. Apply Track Volume and Pan to the processed segment
                trackOutputSegment.applyGain(loopTracks[i]->getVolume());
                if (numChannels >= 2)
                {
                    loopTracks[i]->applyPanToBuffer(trackOutputSegment.getWritePointer(0),
                                                    trackOutputSegment.getWritePointer(1),
                                                    numSamples);
                }

                // 4. Mix this track's processed segment into the combined track buffer
                for (int ch = 0; ch < numChannels; ++ch)
                {
                    // Ensure channel counts match or handle appropriately
                    int sourceChannel = juce::jmin(ch, trackOutputSegment.getNumChannels() - 1);
                    if (sourceChannel >= 0) {
                        mixedTracksBuffer.addFrom(ch, 0, trackOutputSegment, sourceChannel, 0, numSamples);
                    }
                }
            }
        }
    } // End of track playback/effects loop

    // --- 5. Process Recording & Advance Playheads ---
    for (int i = 0; i < NUM_TRACKS; ++i) {
        if (loopTracks[i] != nullptr) {
            // Handle recording/overdubbing: Pass the *processed* inputBuffer
            if (loopTracks[i]->isRecording() || loopTracks[i]->isOverdubbing()) {
                loopTracks[i]->processRecording(inputBuffer, numSamples); // Use the processed inputBuffer
            }

            // Advance the track's internal playhead *after* processing for this block
            if (loopTracks[i]->isPlaying()) {
                 loopTracks[i]->advancePlayhead(numSamples);
            }
        }
    }

    // --- 6. Mix Metronome ---
    // Mix metronome into the mixedTracksBuffer *before* direct monitoring
    if (metronomeActive)
    {
        processMetronome(mixedTracksBuffer, numSamples); // Mix metronome into the track mix
    }

    // --- 7. Final Output Stage (Mix Tracks, Direct Monitor, Main Volume) ---
    // 1. Add the mixed track audio (including metronome) to the main output buffer
    for (int ch = 0; ch < numChannels; ++ch)
    {
        int sourceChannel = juce::jmin(ch, mixedTracksBuffer.getNumChannels() - 1);
         if (sourceChannel >= 0) {
            buffer.addFrom(ch, 0, mixedTracksBuffer, sourceChannel, 0, numSamples);
         }
    }

    // 2. Add Direct Monitored Input (if enabled)
    if (directMonitoringEnabled)
    {
        // Apply the dedicated input route volume to a *copy* of the processed input buffer
        juce::AudioBuffer<float> directMonitorBuffer(inputBuffer.getNumChannels(), numSamples);
        directMonitorBuffer.makeCopyOf(inputBuffer); // Copy the *processed* input
        directMonitorBuffer.applyGain(inputRouteVolume);

        // Mix the direct monitoring signal into the main output buffer
        for (int ch = 0; ch < numChannels; ++ch)
        {
             int sourceChannel = juce::jmin(ch, directMonitorBuffer.getNumChannels() - 1);
             if (sourceChannel >= 0) {
                 buffer.addFrom(ch, 0, directMonitorBuffer, sourceChannel, 0, numSamples);
             }
        }
    }

    // 3. Apply Main Volume
    buffer.applyGain(mainVolume);

    // --- 8. Update State & Levels ---
    samplePosition += numSamples; // Update overall sample position

    // Update level meters (using the processed inputBuffer and final output buffer)
    float rawInputLevel = inputBuffer.getMagnitude(0, numSamples); // Level of processed input
    inputLevelSmoothing = 0.8f * inputLevelSmoothing + 0.2f * rawInputLevel;
    currentInputLevel = inputLevelSmoothing;

    float rawOutputLevel = buffer.getMagnitude(0, numSamples); // Level of final output
    outputLevelSmoothing = 0.8f * outputLevelSmoothing + 0.2f * rawOutputLevel;
    currentOutputLevel = outputLevelSmoothing;

    // Call updateTracks to handle potential state changes like loop completion
    updateTracks();
}

// Add the missing getTrackRealAudioLevel implementation
float AudioEngine::getTrackRealAudioLevel(int trackIndex) const
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS && loopTracks[trackIndex] != nullptr)
    {
        // Return the smoothed audio level calculated in processPlayback/processRecording
        return loopTracks[trackIndex]->getCurrentAudioLevel();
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
    // Create an array of buffer pointers (or const references if effects only read)
    std::array<const juce::AudioBuffer<float>*, NUM_TRACKS> trackBufferPtrs;

    // Fill array with pointers to the original loop buffers
    for (int i = 0; i < NUM_TRACKS; ++i)
    {
        if (loopTracks[i] != nullptr) {
            trackBufferPtrs[i] = loopTracks[i]->getAudioBufferPtr(); // Assuming getAudioBufferPtr() returns non-const ptr
        } else {
            trackBufferPtrs[i] = nullptr;
        }
    }

    // Provide these buffers to input effects (e.g., for vocoder carrier/modulator)
    if (inputEffects != nullptr)
    {
        // EffectsProcessor needs a method like setTrackBufferProvider or similar
        // inputEffects->setTrackBuffers(trackBufferPtrs); // Example method name
    }

    // Track effects generally operate on segments passed via processTrackEffects,
    // but if any *need* access to the full buffers of *other* tracks, provide them here.
    // for (int i = 0; i < NUM_TRACKS; ++i)
    // {
    //     if (trackEffects[i] != nullptr)
    //     {
    //         // trackEffects[i]->setTrackBuffers(trackBufferPtrs); // Example
    //     }
    // }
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