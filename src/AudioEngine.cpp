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
        loopTracks[i].reset(new LoopTrack());
        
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
    }
}

AudioEngine::~AudioEngine()
{
}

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
    trackEffects.prepareToPlay(samplesPerBlockExpected, sampleRate);
    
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
    auto& buffer = *bufferToFill.buffer;
    
    // Create a copy of the input buffer BEFORE clearing
    juce::AudioBuffer<float> inputBuffer;
    inputBuffer.makeCopyOf(buffer);
    
    // Clear the output buffer
    buffer.clear();
    
    // Apply input gain
    for (int channel = 0; channel < inputBuffer.getNumChannels(); ++channel)
    {
        inputBuffer.applyGain(channel, 0, inputBuffer.getNumSamples(), inputGain);
    }
    
    // Process input effects
    inputEffects.process(inputBuffer);
    
    // Process each loop track
    juce::AudioBuffer<float> trackMixBuffer;
    trackMixBuffer.setSize(buffer.getNumChannels(), buffer.getNumSamples(), false, true, true);
    trackMixBuffer.clear();
    
    for (auto& track : loopTracks)
    {
        // Process recording if active
        track->processRecording(inputBuffer);
        
        // Mix track playback into the track mix buffer
        track->processPlayback(trackMixBuffer);
    }
    
    // Apply track effects to the mixed track buffer
    trackEffects.process(trackMixBuffer);
    
    // Mix track buffer into the main output buffer
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        // Add processed tracks to output
        buffer.addFrom(channel, 0, trackMixBuffer, channel, 0, buffer.getNumSamples());
    }
    
    // Add metronome clicks if active
    if (metronomeActive)
    {
        processMetronome(buffer, buffer.getNumSamples());
    }
    
    // Apply main volume
    buffer.applyGain(mainVolume);
    
    // Update sample position
    samplePosition += buffer.getNumSamples();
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
    trackEffects.releaseResources();
}

//==============================================================================
bool AudioEngine::startRecording(int trackIndex)
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        return loopTracks[trackIndex]->startRecording(bpm, currentSampleRate);
    }
    return false;
}

void AudioEngine::stopRecording(int trackIndex)
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        // If the loop is not finished, fill remaining region with silence.
        if (!loopTracks[trackIndex]->isLoopFinished())
        {
            loopTracks[trackIndex]->fillRemainingWithSilence(); // NEW: Ensure silence is appended
        }
        loopTracks[trackIndex]->stopRecording();
    }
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

void AudioEngine::enableTrackEffect(EffectType effect, bool enable)
{
    trackEffects.enableEffect(effect, enable);
}

bool AudioEngine::isInputEffectEnabled(EffectType effect) const
{
    return inputEffects.isEffectEnabled(effect);
}

bool AudioEngine::isTrackEffectEnabled(EffectType effect) const
{
    return trackEffects.isEffectEnabled(effect);
}

float AudioEngine::getInputEffectParameter(EffectType effect, int paramIndex) const
{
    return inputEffects.getEffectParameter(effect, paramIndex);
}

float AudioEngine::getTrackEffectParameter(EffectType effect, int paramIndex) const
{
    return trackEffects.getEffectParameter(effect, paramIndex);
}

void AudioEngine::setEffectParameter(EffectType effect, bool isInputEffect, int paramIndex, float value)
{
    if (isInputEffect)
        inputEffects.setEffectParameter(effect, paramIndex, value);
    else
        trackEffects.setEffectParameter(effect, paramIndex, value);
}

//==============================================================================
void AudioEngine::saveProject(const juce::File& file)
{
    // Create an XML document to save all project data
    auto xmlProject = std::make_unique<juce::XmlElement>("JUCELoopStationProject");
    
    // Save global settings
    auto xmlSettings = xmlProject->createNewChildElement("Settings");
    xmlSettings->setAttribute("bpm", bpm);
    xmlSettings->setAttribute("mainVolume", mainVolume);
    xmlSettings->setAttribute("inputGain", inputGain); // Save input gain
    xmlSettings->setAttribute("metronomeActive", metronomeActive);
    xmlSettings->setAttribute("metronomeVolume", metronomeVolume);
    
    // Save input effects
    auto xmlInputEffects = xmlProject->createNewChildElement("InputEffects");
    inputEffects.saveToXml(xmlInputEffects);
    
    // Save track effects
    auto xmlTrackEffects = xmlProject->createNewChildElement("TrackEffects");
    trackEffects.saveToXml(xmlTrackEffects);
    
    // Save loop tracks
    auto xmlTracks = xmlProject->createNewChildElement("Tracks");
    for (int i = 0; i < NUM_TRACKS; ++i)
    {
        auto xmlTrack = xmlTracks->createNewChildElement("Track");
        xmlTrack->setAttribute("index", i);
        loopTracks[i]->saveToXml(xmlTrack);
    }
    
    // Write the XML to file
    xmlProject->writeToFile(file, "");
}

void AudioEngine::loadProject(const juce::File& file)
{
    // Parse the XML file
    std::unique_ptr<juce::XmlElement> xmlProject = juce::XmlDocument::parse(file);
    
    if (xmlProject != nullptr && xmlProject->hasTagName("JUCELoopStationProject"))
    {
        // Load global settings
        if (auto* xmlSettings = xmlProject->getChildByName("Settings"))
        {
            setBPM(xmlSettings->getIntAttribute("bpm", 120));
            setMainVolume(xmlSettings->getDoubleAttribute("mainVolume", 0.75));
            setInputGain(xmlSettings->getDoubleAttribute("inputGain", 0.75)); // Load input gain
            setMetronomeActive(xmlSettings->getBoolAttribute("metronomeActive", false));
            setMetronomeVolume(xmlSettings->getDoubleAttribute("metronomeVolume", 0.7));
        }
        
        // Load input effects
        if (auto* xmlInputEffects = xmlProject->getChildByName("InputEffects"))
        {
            inputEffects.loadFromXml(xmlInputEffects);
        }
        
        // Load track effects
        if (auto* xmlTrackEffects = xmlProject->getChildByName("TrackEffects"))
        {
            trackEffects.loadFromXml(xmlTrackEffects);
        }
        
        // Load loop tracks
        if (auto* xmlTracks = xmlProject->getChildByName("Tracks"))
        {
            forEachXmlChildElementWithTagName(*xmlTracks, xmlTrack, "Track")
            {
                int index = xmlTrack->getIntAttribute("index", -1);
                if (index >= 0 && index < NUM_TRACKS)
                {
                    loopTracks[index]->loadFromXml(xmlTrack);
                }
            }
        }
    }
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
        trackEffects.process(mixBuffer);
        
        // Apply main volume
        mixBuffer.applyGain(mainVolume);
        
        // Write to the file
        writer->writeFromAudioSampleBuffer(mixBuffer, 0, mixBuffer.getNumSamples());
        
        // Clean up
        writer.reset();
        fileStream.reset();
    }
}

//==============================================================================
void AudioEngine::sliderValueChanged(juce::Slider* slider)
{
    // Handle slider value changes (for input level)
    if (slider != nullptr)
    {
        // This assumes the slider is used for input gain
        setInputGain(static_cast<float>(slider->getValue()));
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

// IMPROVED: Better sequence for early stopping without position jump
void AudioEngine::earlyStopRecordingAndPlay(int trackIndex)
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        // 1. First stop recording but maintain exact position
        loopTracks[trackIndex]->stopRecordingButMaintainPosition();
        
        // 2. Fill remainder with silence but don't reset position
        loopTracks[trackIndex]->fillRemainingWithSilence();
        
        // 3. Mark the loop as finished to enable looping
        loopTracks[trackIndex]->completeLoopCycle();
        
        // 4. Start playback from the exact position where recording stopped
        loopTracks[trackIndex]->startPlaybackFromCurrentPosition();
        
        // Log for debugging
        juce::Logger::writeToLog("Early stopped recording and started playback");
    }
}

// FIXED: Improved overdub transition for more reliable switching
void AudioEngine::startOverdubbingAfterRecording(int trackIndex)
{
    if (trackIndex >= 0 && trackIndex < NUM_TRACKS)
    {
        // Ensure the loop is properly finalized
        loopTracks[trackIndex]->completeLoopCycle();
        
        // First stop recording to reset states
        loopTracks[trackIndex]->stopRecording();
        
        // Then start playback
        loopTracks[trackIndex]->startPlayback();
        
        // Finally, start overdubbing on top of playback
        loopTracks[trackIndex]->startOverdubbing();
    }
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