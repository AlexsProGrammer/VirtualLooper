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
      pan(0.0f),
      inputMonitoring(false),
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
// Modify processRecording to better handle position synchronization during overdubbing
void LoopTrack::processRecording(const juce::AudioBuffer<float>& inputBuffer)
{
    if (!recording)
        return;
    
    const int inputChannels = inputBuffer.getNumChannels();
    const int inputSamples = inputBuffer.getNumSamples();
    
    // Debug input signal to check if we're receiving audio
    float maxInputLevel = 0.0f;
    for (int ch = 0; ch < inputBuffer.getNumChannels(); ++ch) {
        maxInputLevel = juce::jmax(maxInputLevel, 
                                   inputBuffer.getMagnitude(ch, 0, inputBuffer.getNumSamples()));
    }
    
    // Log if we're getting significant input levels (reduce logging frequency)
    static int logCounter = 0;
    if (maxInputLevel > 0.01f && ++logCounter % 50 == 0) {
        juce::Logger::writeToLog("LoopTrack: Detected input level: " + 
                               juce::String(maxInputLevel));
    }
    
    // Make sure the buffer is properly sized
    if (loopBuffer.getNumSamples() < loopLengthInSamples || loopBuffer.getNumChannels() < 2) {
        resizeLoopBufferIfNeeded(loopLengthInSamples);
        juce::Logger::writeToLog("LoopTrack: Resized loop buffer to " + 
                               juce::String(loopLengthInSamples) + " samples");
    }
    
    // For overdubbing mode, sync record position with playback position
    // This ensures overdubs happen at the correct time in the loop
    if (playing && loopFinished) {
        recordPosition = playPosition;
    }
    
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
                    // Log when loop finishes
                    juce::Logger::writeToLog("LoopTrack: First recording cycle completed");
                }
            }
        }
        else  // Overdubbing mode - loop is already finished
        {
            // Get the current position in the loop and wrap around if needed
            int pos = recordPosition % loopLengthInSamples;
            
            for (int channel = 0; channel < loopBuffer.getNumChannels(); ++channel)
            {
                float inputSample = inputBuffer.getSample(channel % inputChannels, i);
                float existingSample = loopBuffer.getSample(channel, pos);
                loopBuffer.setSample(channel, pos, existingSample + inputSample);
            }
            
            recordPosition++;
            
            // If playback is also active, keep record position in sync with playback
            // to prevent phase drift between recording and playback
            if (playing && (i == inputSamples - 1)) {
                recordPosition = playPosition;
            }
        }
    }
}

// IMPROVED: Process playback with strict position maintenance and panning
void LoopTrack::processPlayback(juce::AudioBuffer<float>& outputBuffer)
{
    if (!playing || loopLengthInSamples == 0)
        return;
    
    const int outputChannels = outputBuffer.getNumChannels();
    if (outputChannels < 2)
        return; // Need at least stereo for pan
        
    const int outputSamples = outputBuffer.getNumSamples();
    
    // Get direct pointers to output channels for efficiency
    float* leftChannel = outputBuffer.getWritePointer(0);
    float* rightChannel = outputBuffer.getWritePointer(1);
    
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
        
        // If loop buffer has stereo data
        if (loopBuffer.getNumChannels() >= 2 && playPosition < loopBuffer.getNumSamples())
        {
            // Get the samples
            float leftSample = loopBuffer.getSample(0, playPosition) * volume;
            float rightSample = loopBuffer.getSample(1, playPosition) * volume;
            
            // Apply panning
            if (pan != 0.0f)
            {
                float leftGain, rightGain;
                
                // Equal power panning law
                if (pan <= 0.0f) // pan to the left
                {
                    leftGain = 1.0f;
                    rightGain = 1.0f + pan; // pan is negative, so this reduces right gain
                }
                else // pan to the right
                {
                    leftGain = 1.0f - pan;
                    rightGain = 1.0f;
                }
                
                leftSample *= leftGain;
                rightSample *= rightGain;
            }
            
            // Add to the output buffer
            leftChannel[i] += leftSample;
            rightChannel[i] += rightSample;
        }
        else if (playPosition < loopBuffer.getNumSamples())
        {
            // Mono handling - same sample to both channels with panning
            float sample = loopBuffer.getSample(0, playPosition) * volume;
            
            // Apply panning
            if (pan != 0.0f)
            {
                float leftGain, rightGain;
                
                // Equal power panning law
                if (pan <= 0.0f) // pan to the left
                {
                    leftGain = 1.0f;
                    rightGain = 1.0f + pan; // pan is negative, so this reduces right gain
                }
                else // pan to the right
                {
                    leftGain = 1.0f - pan;
                    rightGain = 1.0f;
                }
                
                leftChannel[i] += sample * leftGain;
                rightChannel[i] += sample * rightGain;
            }
            else
            {
                // Center pan - equal to both channels
                leftChannel[i] += sample;
                rightChannel[i] += sample;
            }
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
    if (targetChannels < 2)
        return; // Need at least stereo for pan
    
    // Calculate how many times we need to loop through the buffer
    int tempPlayPosition = playPosition;
    int position = 0;
    
    // Get direct pointers to target channels for efficiency
    float* leftOut = targetBuffer.getWritePointer(0, startSample);
    float* rightOut = targetBuffer.getWritePointer(1, startSample);
    
    // Mix the loop buffer into the target buffer (possibly multiple times)
    while (position < numSamples)
    {
        // Calculate how many samples to copy in this iteration
        int remainingSamples = numSamples - position;
        int samplesToCopy = juce::jmin(remainingSamples, loopLengthInSamples - tempPlayPosition);
        
        // Mix samples with volume and panning applied
        if (loopBuffer.getNumChannels() >= 2)
        {
            // Stereo loop - get pointers to loop data
            const float* leftLoopData = loopBuffer.getReadPointer(0, tempPlayPosition);
            const float* rightLoopData = loopBuffer.getReadPointer(1, tempPlayPosition);
            
            // Apply volume and panning
            for (int i = 0; i < samplesToCopy; ++i)
            {
                float leftSample = leftLoopData[i] * volume;
                float rightSample = rightLoopData[i] * volume;
                
                // Apply panning
                if (pan != 0.0f)
                {
                    float leftGain, rightGain;
                    
                    // Equal power panning law
                    if (pan <= 0.0f) // pan to the left
                    {
                        leftGain = 1.0f;
                        rightGain = 1.0f + pan; // pan is negative, so this reduces right gain
                    }
                    else // pan to the right
                    {
                        leftGain = 1.0f - pan;
                        rightGain = 1.0f;
                    }
                    
                    leftSample *= leftGain;
                    rightSample *= rightGain;
                }
                
                // Mix into target
                leftOut[position + i] += leftSample;
                rightOut[position + i] += rightSample;
            }
        }
        else
        {
            // Mono loop - get pointer to loop data
            const float* loopData = loopBuffer.getReadPointer(0, tempPlayPosition);
            
            // Apply volume and panning
            for (int i = 0; i < samplesToCopy; ++i)
            {
                float sample = loopData[i] * volume;
                
                // Apply panning
                if (pan != 0.0f)
                {
                    float leftGain, rightGain;
                    
                    // Equal power panning law
                    if (pan <= 0.0f) // pan to the left
                    {
                        leftGain = 1.0f;
                        rightGain = 1.0f + pan; // pan is negative, so this reduces right gain
                    }
                    else // pan to the right
                    {
                        leftGain = 1.0f - pan;
                        rightGain = 1.0f;
                    }
                    
                    leftOut[position + i] += sample * leftGain;
                    rightOut[position + i] += sample * rightGain;
                }
                else
                {
                    // Center pan - equal to both channels
                    leftOut[position + i] += sample;
                    rightOut[position + i] += sample;
                }
            }
        }
        
        // Update position
        position += samplesToCopy;
        tempPlayPosition += samplesToCopy;
        
        // Loop back to the beginning if we've reached the end
        if (tempPlayPosition >= loopLengthInSamples)
        {
            tempPlayPosition = 0;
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

// NEW: Pan control implementations
void LoopTrack::setPan(float newPan)
{
    // Limit pan value between -1.0 (left) and 1.0 (right)
    pan = juce::jlimit(-1.0f, 1.0f, newPan);
}

float LoopTrack::getPan() const
{
    return pan;
}

// NEW: Input monitoring implementations
void LoopTrack::setInputMonitoring(bool enabled)
{
    inputMonitoring = enabled;
}

bool LoopTrack::isInputMonitoringEnabled() const
{
    return inputMonitoring;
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
    xml->setAttribute("pan", pan);
    xml->setAttribute("inputMonitoring", inputMonitoring);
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
    pan = static_cast<float>(xml->getDoubleAttribute("pan", 0.0));
    inputMonitoring = xml->getBoolAttribute("inputMonitoring", false);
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

// NEW: Helper method to apply panning to a buffer
void LoopTrack::applyPanToBuffer(float* leftChannel, float* rightChannel, int numSamples)
{
    if (pan == 0.0f) 
        return; // No panning needed
        
    float leftGain, rightGain;
    
    // Equal power panning law
    if (pan <= 0.0f) // pan to the left
    {
        leftGain = 1.0f;
        rightGain = 1.0f + pan; // pan is negative, so this reduces right gain
    }
    else // pan to the right
    {
        leftGain = 1.0f - pan;
        rightGain = 1.0f;
    }
    
    // Apply gains
    for (int i = 0; i < numSamples; ++i)
    {
        leftChannel[i] *= leftGain;
        rightChannel[i] *= rightGain;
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
        
        // For proper overdubbing, set record position to match playback position
        // This ensures that newly recorded content will align with playback timing
        recordPosition = playPosition;
        
        // Log the position where overdubbing started
        juce::Logger::writeToLog("Starting overdub at position: " + juce::String(recordPosition) + 
                              " / " + juce::String(loopLengthInSamples));
        
        loopFinished = true; // Mark loop as finished for proper cycling
    }
}

//==============================================================================
// NEW: Track settings methods
void LoopTrack::setLoopLengthInBeats(int beats)
{
    // Only allow valid range (1 to 64 beats)
    if (beats >= 1 && beats <= 64)
    {
        initialLoopLengthInBeats = beats;
        // Note: actual recalculation happens in updateBPM or when recording starts
    }
}

int LoopTrack::getLoopLengthInBeats() const
{
    return initialLoopLengthInBeats;
}

void LoopTrack::setSynchronizedToTempo(bool syncEnabled)
{
    synchronizedToTempo = syncEnabled;
}

bool LoopTrack::isSynchronizedToTempo() const
{
    return synchronizedToTempo;
}