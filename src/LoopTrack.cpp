/*
  ==============================================================================

    LoopTrack.cpp
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Implementation of the loop track

  ==============================================================================
*/

#include "LoopTrack.h"

//==============================================================================
LoopTrack::LoopTrack()
    : recording(false),
      playing(false),
      recordPosition(0),
      playPosition(0),
      loopLengthInSamples(0),
      initialLoopLengthInBeats(16),
      volume(0.8f),
      currentSampleRate(44100.0),
      blockSize(512),
      firstRecording(true),
      synchronizedToTempo(true),
      loopFinished(false) // NEW
{
    // Initialize empty buffer
    loopBuffer.setSize(2, 0);  // Start with no samples
}

LoopTrack::~LoopTrack()
{
}

//==============================================================================
void LoopTrack::prepareToPlay(int samplesPerBlockExpected, double sampleRate)
{
    // Store audio settings
    blockSize = samplesPerBlockExpected;
    currentSampleRate = sampleRate;
}

void LoopTrack::releaseResources()
{
    // Stop any ongoing activity
    stopRecording();
    stopPlayback();
}

//==============================================================================
bool LoopTrack::startRecording(int bpm, double sampleRate)
{
    // Reset loop finished flag when starting a fresh recording
    if (!recording && !playing)
    {
        loopFinished = false;
    }
    
    // Rest of the implementation remains the same
    if (recording)
        return false;
    
    if (firstRecording && synchronizedToTempo)
    {
        calculateLoopLengthInSamples(bpm, sampleRate);
        resizeLoopBufferIfNeeded(loopLengthInSamples);
        firstRecording = false;
    }
    
    recording = true;
    
    if (!playing)
    {
        recordPosition = 0;
        loopBuffer.clear();
    }
    
    return true;
}

void LoopTrack::stopRecording()
{
    recording = false;
}

// IMPROVED: Ensure playback position matches record position exactly when stopping early
void LoopTrack::stopRecordingButMaintainPosition()
{
    recording = false;
    
    // Critical fix: Set playback position exactly to current record position
    // This ensures playback continues from exact stopping point
    playPosition = recordPosition;
    
    // Debug output to verify position
    juce::Logger::writeToLog("Recording stopped at position: " + juce::String(recordPosition) + 
                           " / " + juce::String(loopLengthInSamples));
}

// IMPROVED: Ensure position is respected when starting playback
void LoopTrack::startPlaybackFromCurrentPosition()
{
    // If we have content to play
    if (loopLengthInSamples > 0)
    {
        // Force loop to be considered "finished" so it can loop properly
        loopFinished = true;
        
        // Start playback WITHOUT changing the playPosition
        playing = true;
        
        // Don't modify playPosition - it was already set in stopRecordingButMaintainPosition
        
        // Debug output to verify position
        juce::Logger::writeToLog("Playback started at position: " + juce::String(playPosition) + 
                               " / " + juce::String(loopLengthInSamples));
    }
}

// IMPROVED: Enhanced playback handling to prevent position resetting
void LoopTrack::startPlayback()
{
    // Don't start playback if there's nothing to play
    if (loopBuffer.getNumSamples() == 0)
        return;
    
    // Set playback flag
    playing = true;
    
    // Only reset position if explicitly requested
    // (Not for early recording stop)
    if (!loopFinished && playPosition != recordPosition)
        playPosition = 0;
}

void LoopTrack::stopPlayback()
{
    playing = false;
    playPosition = 0;
}

void LoopTrack::clear()
{
    // Stop any active recording or playback
    stopRecording();
    stopPlayback();
    
    // Clear the buffer
    loopBuffer.clear();
    loopLengthInSamples = 0;
    firstRecording = true;
    loopFinished = false;  // Reset loop finished state
}

//==============================================================================
// Modify processRecording to better handle finished loops and auto-transition
void LoopTrack::processRecording(const juce::AudioBuffer<float>& inputBuffer)
{
    if (!recording)
        return;
    
    const int inputChannels = inputBuffer.getNumChannels();
    const int inputSamples = inputBuffer.getNumSamples();
    
    for (int i = 0; i < inputSamples; ++i)
    {
        // For first recording cycle, do not wrap around
        if (!loopFinished)
        {
            if (recordPosition < loopLengthInSamples)
            {
                for (int channel = 0; channel < loopBuffer.getNumChannels(); ++channel)
                {
                    float inputSample = inputBuffer.getSample(channel % inputChannels, i);
                    loopBuffer.setSample(channel, recordPosition, inputSample);
                }
                recordPosition++;
                
                // Auto-detect completion of first cycle
                if (recordPosition >= loopLengthInSamples)
                {
                    loopFinished = true;
                    // Loop completion detected - UI handles state transition
                }
            }
        }
        else  // Overdubbing mode - loop is already finished
        {
            int pos = recordPosition % loopLengthInSamples;
            for (int channel = 0; channel < loopBuffer.getNumChannels(); ++channel)
            {
                float inputSample = inputBuffer.getSample(channel % inputChannels, i);
                float existingSample = loopBuffer.getSample(channel, pos);
                loopBuffer.setSample(channel, pos, existingSample + inputSample);
            }
            recordPosition++;
        }
    }
}

// IMPROVED: Process playback with strict position maintenance
void LoopTrack::processPlayback(juce::AudioBuffer<float>& outputBuffer)
{
    if (!playing || loopLengthInSamples == 0)
        return;
    
    const int outputChannels = outputBuffer.getNumChannels();
    const int outputSamples = outputBuffer.getNumSamples();
    
    // Process each output sample
    for (int i = 0; i < outputSamples; ++i)
    {
        // Loop back to the beginning if we've reached the end
        if (playPosition >= loopLengthInSamples)
        {
            playPosition = 0;
            // For debugging
            juce::Logger::writeToLog("Playback looped back to beginning");
        }
        
        // Copy samples to the output buffer with volume applied
        for (int channel = 0; channel < outputChannels; ++channel)
        {
            // Get loop sample (wrap around if fewer loop channels than output channels)
            float loopSample = 0.0f;
            if (playPosition < loopBuffer.getNumSamples())
            {
                loopSample = loopBuffer.getSample(channel % loopBuffer.getNumChannels(), playPosition);
            }
            
            // Apply volume
            loopSample *= volume;
            
            // Add to the output buffer
            outputBuffer.addSample(channel, i, loopSample);
        }
        
        // Move to next sample position
        playPosition++;
    }
}

void LoopTrack::mixToBuffer(juce::AudioBuffer<float>& targetBuffer, int startSample, int numSamples)
{
    // Don't mix if there's nothing to mix or if loopBuffer is empty
    if (numSamples <= 0 || loopLengthInSamples == 0)
        return;
    
    const int targetChannels = targetBuffer.getNumChannels();
    const int loopChannels = loopBuffer.getNumChannels();
    
    // Calculate how many times we need to loop through the buffer
    int position = 0;
    
    // Mix the loop buffer into the target buffer (possibly multiple times)
    while (position < numSamples)
    {
        // Calculate how many samples to copy in this iteration
        int remainingSamples = numSamples - position;
        int samplesToCopy = juce::jmin(remainingSamples, loopLengthInSamples - playPosition);
        
        // Mix samples with volume applied
        for (int channel = 0; channel < targetChannels; ++channel)
        {
            // Calculate source and destination pointers
            const float* sourceData = loopBuffer.getReadPointer(channel % loopChannels, playPosition);
            float* destData = targetBuffer.getWritePointer(channel, startSample + position);
            
            // Mix samples
            for (int i = 0; i < samplesToCopy; ++i)
            {
                destData[i] += sourceData[i] * volume;
            }
        }
        
        // Update position
        position += samplesToCopy;
        playPosition += samplesToCopy;
        
        // Loop back to the beginning if we've reached the end
        if (playPosition >= loopLengthInSamples)
        {
            playPosition = 0;
        }
    }
}

//==============================================================================
bool LoopTrack::isRecording() const
{
    return recording;
}

bool LoopTrack::isPlaying() const
{
    return playing;
}

float LoopTrack::getPlaybackProgress() const
{
    if (loopLengthInSamples <= 0)
        return 0.0f;
        
    return static_cast<float>(playPosition) / static_cast<float>(loopLengthInSamples);
}

float LoopTrack::getRecordingProgress() const
{
    if (loopLengthInSamples <= 0)
        return 0.0f;
        
    return static_cast<float>(recordPosition) / static_cast<float>(loopLengthInSamples);
}

int LoopTrack::getLengthInSamples() const
{
    return loopLengthInSamples;
}

//==============================================================================
void LoopTrack::setVolume(float newVolume)
{
    volume = juce::jlimit(0.0f, 1.0f, newVolume);
}

float LoopTrack::getVolume() const
{
    return volume;
}

void LoopTrack::updateBPM(int newBpm, double sampleRate)
{
    // Only apply if we're using synchronized recording
    if (!synchronizedToTempo)
        return;
    
    // Store the current progress position
    float progress = getPlaybackProgress();
    
    // Calculate the new loop length
    calculateLoopLengthInSamples(newBpm, sampleRate);
    
    // Resize the buffer if needed
    if (loopBuffer.getNumSamples() > 0)
    {
        // Create a temporary buffer with the original audio
        juce::AudioBuffer<float> tempBuffer;
        tempBuffer.makeCopyOf(loopBuffer);
        
        // Resize the loop buffer to the new tempo
        resizeLoopBufferIfNeeded(loopLengthInSamples);
        
        // Resampling would be necessary here for proper tempo adjustment
        // This is a simple implementation that just copies the data (might result in pitch changes)
        int minSamples = juce::jmin(tempBuffer.getNumSamples(), loopBuffer.getNumSamples());
        for (int channel = 0; channel < loopBuffer.getNumChannels(); ++channel)
        {
            loopBuffer.copyFrom(channel, 0, tempBuffer, channel, 0, minSamples);
        }
    }
    
    // Update playback and record positions based on progress
    playPosition = static_cast<int>(progress * loopLengthInSamples);
    recordPosition = playPosition;
}

//==============================================================================
void LoopTrack::saveToXml(juce::XmlElement* xml) const
{
    // Save track settings
    xml->setAttribute("loopLengthInSamples", loopLengthInSamples);
    xml->setAttribute("initialLoopLengthInBeats", initialLoopLengthInBeats);
    xml->setAttribute("volume", volume);
    xml->setAttribute("synchronizedToTempo", synchronizedToTempo);
    xml->setAttribute("sampleRate", currentSampleRate);
    
    // If we have audio content, save it
    if (loopLengthInSamples > 0)
    {
        // Create a memory block to hold the audio data
        juce::MemoryBlock audioData;
        
        // Create a memory output stream
        juce::MemoryOutputStream out(audioData, false);
        
        // Write the buffer data to the stream
        out.writeInt(loopBuffer.getNumChannels());
        out.writeInt(loopBuffer.getNumSamples());
        
        for (int channel = 0; channel < loopBuffer.getNumChannels(); ++channel)
        {
            out.write(loopBuffer.getReadPointer(channel), 
                     loopBuffer.getNumSamples() * sizeof(float));
        }
        
        // Convert the binary data to Base64 for XML storage
        juce::String audioBase64 = audioData.toBase64Encoding();
        xml->setAttribute("audioData", audioBase64);
    }
}

void LoopTrack::loadFromXml(const juce::XmlElement* xml)
{
    if (xml == nullptr)
        return;
    
    // Stop any ongoing processes
    stopRecording();
    stopPlayback();
    
    // Load track settings
    loopLengthInSamples = xml->getIntAttribute("loopLengthInSamples", 0);
    initialLoopLengthInBeats = xml->getIntAttribute("initialLoopLengthInBeats", 16);
    volume = static_cast<float>(xml->getDoubleAttribute("volume", 0.8));
    synchronizedToTempo = xml->getBoolAttribute("synchronizedToTempo", true);
    currentSampleRate = xml->getDoubleAttribute("sampleRate", 44100.0);
    
    // Reset positions
    playPosition = 0;
    recordPosition = 0;
    
    // Clear first recording flag if we have content
    firstRecording = (loopLengthInSamples == 0);
    
    // If there's audio data, load it
    juce::String audioBase64 = xml->getStringAttribute("audioData", "");
    if (audioBase64.isNotEmpty())
    {
        // Create memory block from Base64 data
        juce::MemoryBlock audioData;
        audioData.fromBase64Encoding(audioBase64);
        
        // Create memory input stream
        juce::MemoryInputStream in(audioData, false);
        
        // Read channel and sample count
        const int numChannels = in.readInt();
        const int numSamples = in.readInt();
        
        // Resize the buffer
        loopBuffer.setSize(numChannels, numSamples, false, true, true);
        
        // Read the samples for each channel
        for (int channel = 0; channel < numChannels; ++channel)
        {
            in.read(loopBuffer.getWritePointer(channel), numSamples * sizeof(float));
        }
    }
    else
    {
        // If there's no audio data, create an empty buffer
        loopBuffer.setSize(2, juce::jmax(1, loopLengthInSamples), false, true, true);
        loopBuffer.clear();
    }
}

//==============================================================================
void LoopTrack::calculateLoopLengthInSamples(int bpm, double sampleRate)
{
    // Calculate how many samples in one beat
    double samplesPerBeat = (60.0 / bpm) * sampleRate;
    
    // Calculate total samples for the loop (beats * samples per beat)
    loopLengthInSamples = static_cast<int>(initialLoopLengthInBeats * samplesPerBeat);
}

void LoopTrack::resizeLoopBufferIfNeeded(int requiredLength)
{
    // Only resize if needed
    if (loopBuffer.getNumSamples() < requiredLength)
    {
        // Create a buffer with the required length, preserving any existing content
        loopBuffer.setSize(2, requiredLength, true, true, true);
    }
}

// NEW: Return whether the full loop cycle has been recorded.
bool LoopTrack::isLoopFinished() const
{
    return loopFinished;
}

// NEW: Fill from the current record position until the end of the loop with silence,
// then mark the loop as complete.
void LoopTrack::fillRemainingWithSilence()
{
    if (!loopFinished && loopLengthInSamples > recordPosition)
    {
        for (int channel = 0; channel < loopBuffer.getNumChannels(); ++channel)
        {
            loopBuffer.clear(channel, recordPosition, loopLengthInSamples - recordPosition);
        }
        recordPosition = loopLengthInSamples;
        loopFinished = true;
    }
}

// NEW: Ensure the loop cycle is complete
void LoopTrack::completeLoopCycle()
{
    if (!loopFinished && loopLengthInSamples > 0)
    {
        // If we need to fill with silence first
        if (recordPosition < loopLengthInSamples)
            fillRemainingWithSilence();
            
        loopFinished = true;
    }
}

// FIXED: Modified startOverdubbing to ensure it works correctly after auto-transition
void LoopTrack::startOverdubbing()
{
    if (loopLengthInSamples > 0)
    {
        recording = true;
        playing = true; // Ensure playback is on
        
        // For proper overdubbing, reset record position to match playback position
        recordPosition = playPosition;
        
        loopFinished = true; // Mark loop as finished for proper cycling
    }
}