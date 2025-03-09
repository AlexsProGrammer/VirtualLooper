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
#include <array>

//==============================================================================
AudioEngine::AudioEngine()
    : currentSampleRate(44100.0),
      currentBlockSize(512),
      bpm(120),
      mainVolume(0.75f),
      samplePosition(0),
      metronomeActive(false),
      metronomeVolume(0.7f),
      samplesPerBeat(0),
      inputGain(0.75f)
{
    // Create a temporary settings manager to get default settings
    SettingsManager settingsManager;
    
    // Initialize with defaults from settings
    bpm = settingsManager.getDefaultBPM();
    mainVolume = settingsManager.getDefaultMainVolume();
    inputGain = settingsManager.getDefaultInputGain();
    metronomeActive = settingsManager.getDefaultMetronomeEnabled();
    metronomeVolume = settingsManager.getDefaultMetronomeVolume();
    
    // Initialize loop tracks with settings loaded from the settings manager
    for (int i = 0; i < NUM_TRACKS; ++i)
    {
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
    }

    // Initialize trackEffects
    for (int i = 0; i < NUM_TRACKS; ++i)
        trackEffects[i] = std::make_unique<EffectsProcessor>();
}

AudioEngine::~AudioEngine()
{
    releaseResources();
}

// Initialize debug logging flag
bool AudioEngine::enableDebugLogging = false;

//==============================================================================
void AudioEngine::prepareToPlay(int samplesPerBlockExpected, double sampleRate)
{
    currentSampleRate = sampleRate;
    currentBlockSize = samplesPerBlockExpected;
    
    // Calculate samples per beat based on BPM
    samplesPerBeat = static_cast<int>((60.0 / bpm) * currentSampleRate);
    
    // Generate metronome samples
    generateMetronomeSamples();
    
    // Prepare each loop track
    for (auto& track : loopTracks)
    {
        track->prepareToPlay(samplesPerBlockExpected, sampleRate);
    }
    
    // Prepare effects processors
    inputEffects.prepareToPlay(samplesPerBlockExpected, sampleRate);
    for (auto& fx : trackEffects)
        fx->prepareToPlay(samplesPerBlockExpected, sampleRate);
    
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
    // Enable debug logging for troubleshooting
    enableDebugLogging = true;

    auto* outL = bufferToFill.buffer->getWritePointer(0, bufferToFill.startSample);
    auto* outR = bufferToFill.buffer->getWritePointer(1, bufferToFill.startSample);
    
    // Clear output buffer
    bufferToFill.clearActiveBufferRegion();
    
    // Debug logging for input signal
    if (enableDebugLogging)
    {
        float inPeakL = 0.0f;
        float inPeakR = 0.0f;
        
        if (bufferToFill.buffer->getNumChannels() >= 2) {
            inPeakL = bufferToFill.buffer->getMagnitude(0, bufferToFill.startSample, bufferToFill.numSamples);
            inPeakR = bufferToFill.buffer->getMagnitude(1, bufferToFill.startSample, bufferToFill.numSamples);
            
            if (inPeakL > 0.01f || inPeakR > 0.01f) {
                juce::Logger::writeToLog("Input peaks: L=" + juce::String(inPeakL) + 
                                     ", R=" + juce::String(inPeakR));
            }
        }
    }
    
    // Get input if available
    float* inL = nullptr;
    float* inR = nullptr;
    if (bufferToFill.buffer->getNumChannels() >= 2)
    {
        inL = const_cast<float*>(bufferToFill.buffer->getReadPointer(0, bufferToFill.startSample));
        inR = const_cast<float*>(bufferToFill.buffer->getReadPointer(1, bufferToFill.startSample));
    }
    
    // CRITICAL FIX: Create a separate buffer for input processing - don't modify the original input
    juce::AudioBuffer<float> inputBuffer(2, bufferToFill.numSamples);
    
    // If we have input, copy it to our input buffer
    if (inL != nullptr && inR != nullptr)
    {
        // Copy input to temporary buffer with input gain applied
        for (int i = 0; i < bufferToFill.numSamples; ++i)
        {
            inputBuffer.setSample(0, i, inL[i] * inputGain);
            inputBuffer.setSample(1, i, inR[i] * inputGain);
        }
        
        // Add debug logging to check input levels after gain
        if (enableDebugLogging) {
            float gainedPeakL = inputBuffer.getMagnitude(0, 0, bufferToFill.numSamples);
            float gainedPeakR = inputBuffer.getMagnitude(1, 0, bufferToFill.numSamples);
            
            if (gainedPeakL > 0.01f || gainedPeakR > 0.01f) {
                juce::Logger::writeToLog("Input after gain: L=" + juce::String(gainedPeakL) + 
                                     ", R=" + juce::String(gainedPeakR));
            }
        }
        
        // Apply input effects (if enabled)
        inputEffects.process(inputBuffer);
        
        // Debug logging after effects
        if (enableDebugLogging) {
            float postEffectPeakL = inputBuffer.getMagnitude(0, 0, bufferToFill.numSamples);
            float postEffectPeakR = inputBuffer.getMagnitude(1, 0, bufferToFill.numSamples);
            
            if (postEffectPeakL > 0.01f || postEffectPeakR > 0.01f) {
                juce::Logger::writeToLog("Input after effects: L=" + juce::String(postEffectPeakL) + 
                                     ", R=" + juce::String(postEffectPeakR));
            }
        }
        
        // Process each track for recording
        for (int trackIndex = 0; trackIndex < NUM_TRACKS; ++trackIndex)
        {
            // CRITICAL FIX: Ensure recording works
            if (loopTracks[trackIndex]->isRecording())
            {
                // Create a copy of the input buffer for this track to avoid interference
                juce::AudioBuffer<float> trackInputBuffer(2, bufferToFill.numSamples);
                trackInputBuffer.makeCopyOf(inputBuffer);

                // Record the processed input
                loopTracks[trackIndex]->processRecording(trackInputBuffer, bufferToFill.numSamples);
                
                if (enableDebugLogging) {
                    juce::Logger::writeToLog("Recording to track " + juce::String(trackIndex + 1));
                }
            }
            
            // Handle input monitoring
            if (loopTracks[trackIndex]->isInputMonitoringEnabled())
            {
                float volume = loopTracks[trackIndex]->getVolume();
                float pan = loopTracks[trackIndex]->getPan();
                
                // Calculate pan gains
                float leftGain = volume * (1.0f - std::max(0.0f, pan));
                float rightGain = volume * (1.0f + std::min(0.0f, pan));
                
                // Mix input monitoring to output
                for (int i = 0; i < bufferToFill.numSamples; ++i)
                {
                    outL[i] += inputBuffer.getSample(0, i) * leftGain;
                    outR[i] += inputBuffer.getSample(1, i) * rightGain;
                }
                
                if (enableDebugLogging) {
                    juce::Logger::writeToLog("Monitoring input on track " + juce::String(trackIndex + 1));
                }
            }
        }
    }
    
    // CRITICAL FIX - Process each track for playback
    for (int trackIndex = 0; trackIndex < NUM_TRACKS; ++trackIndex)
    {
        if (loopTracks[trackIndex]->isPlaying())
        {
            // Create a track-specific buffer for output and clear it
            juce::AudioBuffer<float> trackBuffer(2, bufferToFill.numSamples);
            trackBuffer.clear();
            
            // Get playback from the track
            loopTracks[trackIndex]->processPlayback(trackBuffer, bufferToFill.numSamples);
            
            // Check if there's actually audio in the buffer
            if (enableDebugLogging)
            {
                float trackPeakL = trackBuffer.getMagnitude(0, 0, bufferToFill.numSamples);
                float trackPeakR = trackBuffer.getMagnitude(1, 0, bufferToFill.numSamples);
                
                juce::Logger::writeToLog("Track " + juce::String(trackIndex + 1) + 
                                   " playback peaks: L=" + juce::String(trackPeakL) + 
                                   ", R=" + juce::String(trackPeakR));
            }
            
            // Apply track effects using the track's own effects processor, not the shared one
            // This is a critical fix - we need to use the correct effects processor
            trackEffects[trackIndex]->process(trackBuffer);
            
            // Get track settings
            float volume = loopTracks[trackIndex]->getVolume();
            float pan = loopTracks[trackIndex]->getPan();
            
            // Apply volume and pan directly for debugging simplicity
            float leftGain = volume * (1.0f - std::max(0.0f, pan));
            float rightGain = volume * (1.0f + std::min(0.0f, pan));
            
            // Mix track into output
            for (int i = 0; i < bufferToFill.numSamples; ++i)
            {
                outL[i] += trackBuffer.getSample(0, i) * leftGain;
                outR[i] += trackBuffer.getSample(1, i) * rightGain;
            }
        }
    }
    
    // Process metronome if active
    if (metronomeActive)
        processMetronome(*bufferToFill.buffer, bufferToFill.numSamples);
    
    // Apply main volume last
    for (int i = 0; i < bufferToFill.numSamples; ++i)
    {
        outL[i] *= mainVolume;
        outR[i] *= mainVolume;
    }
    
    // Debug logging for final output
    if (enableDebugLogging)
    {
        float outPeakL = 0.0f;
        float outPeakR = 0.0f;
        
        for (int i = 0; i < bufferToFill.numSamples; ++i)
        {
            outPeakL = juce::jmax(outPeakL, std::abs(outL[i]));
            outPeakR = juce::jmax(outPeakR, std::abs(outR[i]));
        }
        
        juce::Logger::writeToLog("Final output peaks: L=" + juce::String(outPeakL) + 
                             ", R=" + juce::String(outPeakR));
    }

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
    for (auto& track : loopTracks)
    {
        track->releaseResources();
    }
    
    // Release resources for effects processors
    inputEffects.releaseResources();
    for (auto& fx : trackEffects)
        fx->releaseResources();
}

//==============================================================================
bool AudioEngine::startRecording(int trackIndex)
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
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
        bpm = newBpm;
        samplesPerBeat = static_cast<int>((60.0 / bpm) * currentSampleRate);
        
        // Update all tracks with new BPM
        for (auto& track : loopTracks)
        {
            track->updateBPM(bpm, currentSampleRate);
        }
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
void AudioEngine::enableInputEffect(EffectType effect, bool enable)
{
    inputEffects.enableEffect(effect, enable);
}

bool AudioEngine::isInputEffectEnabled(EffectType effect) const
{
    return inputEffects.isEffectEnabled(effect);
}

float AudioEngine::getInputEffectParameter(EffectType effect, int paramIndex) const
{
    return inputEffects.getEffectParameter(effect, paramIndex);
}

float AudioEngine::getTrackEffectParameter(int trackIndex, EffectType effect, int paramIndex) const
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        return loopTracks[trackIndex]->getEffectParameter(effect, paramIndex); // Corrected method call
    }
    return 0.0f;
}

// Fix setEffectParameter for the trackEffects array
void AudioEngine::setEffectParameter(EffectType effect, bool isInputEffect, int paramIndex, float value)
{
    if (isInputEffect)
        inputEffects.setEffectParameter(effect, paramIndex, value);
    else
        for (auto& fx : trackEffects) // Apply to each effect processor in the array
            fx->setEffectParameter(effect, paramIndex, value);
}

// Add these methods to implement per-track effect control

void AudioEngine::enableTrackEffect(int trackIndex, EffectType effect, bool enable)
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        loopTracks[trackIndex]->enableEffect(effect, enable);
    }
}

bool AudioEngine::isTrackEffectEnabled(int trackIndex, EffectType effect) const
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        return loopTracks[trackIndex]->isEffectEnabled(effect);
    }
    return false;
}

void AudioEngine::setTrackEffectParameter(int trackIndex, EffectType effect, int paramIndex, float value)
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        loopTracks[trackIndex]->setEffectParameter(effect, paramIndex, value); // Corrected method call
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
    inputEffects.process(buffer);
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
    inputEffects.saveToXml(inputEffectsXml);
    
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
        inputEffects.loadFromXml(inputEffectsXml);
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