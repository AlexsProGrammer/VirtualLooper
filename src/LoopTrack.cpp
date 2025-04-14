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
{
}

LoopTrack::~LoopTrack()
{
    releaseResources();
}

//==============================================================================

void LoopTrack::prepareToPlay(int samplesPerBlockExpected, double rate)
{
    // CRITICAL FIX: Validate sample rate
    if (rate <= 1000.0) { // If suspiciously low
        juce::Logger::writeToLog("WARNING: LoopTrack::prepareToPlay received abnormally low sample rate: " + 
                             juce::String(rate) + " - forcing to 44100Hz");
        rate = 44100.0; // Force standard rate
    }

    // Store the sample rate
    currentSampleRate = rate;
    blockSize = samplesPerBlockExpected;
    
    // Log for debugging
    juce::Logger::writeToLog("LoopTrack::prepareToPlay - Sample rate: " + 
                         juce::String(currentSampleRate) + 
                         ", Block size: " + juce::String(blockSize));
    
    // No longer need to prepare effectsProcessor - AudioEngine handles this
}

void LoopTrack::releaseResources()
{
    // No longer need to release effectsProcessor resources
}

//==============================================================================

bool LoopTrack::startRecording(int bpm, double sampleRate)
{
    if (recording)
        return false;
        
    // Calculate loop length based on BPM and beats
    calculateLoopLengthInSamples(bpm, sampleRate);
    
    // If this is the first recording, clear any existing content
    if (firstRecording)
    {
        loopBuffer.setSize(2, loopLengthInSamples);
        loopBuffer.clear();
        recordPosition = 0;
        hasRecordedContent = false;
        loopFinished = false;
    }
    
    recording = true;
    firstRecording = false;
    return true;
}

void LoopTrack::stopRecording()
{
    // Handle both recording and overdubbing
    recording = false;
    
    // Only update the hasRecordedContent flag if this was a full recording
    // (not just stopping overdubbing)
    if (!overdubbing) {
        hasRecordedContent = true;
    }
    
    // Handle overdub state separately
    if (overdubbing) {
        overdubbing = false;
    }
    
    // When reaching the end of the loop during recording, mark as finished
    if (recordPosition >= loopLengthInSamples) {
        loopFinished = true;
    }
}

void LoopTrack::fillRemainingWithSilence()
{
    // Don't check hasRecordedContent here, we want to fill with silence
    // even during initial recording
    
    // Clear any remaining samples in the loop
    for (int channel = 0; channel < loopBuffer.getNumChannels(); ++channel)
    {
        float* data = loopBuffer.getWritePointer(channel);
        for (int i = recordPosition; i < loopLengthInSamples; ++i)
        {
            data[i] = 0.0f;
        }
    }
    
    // Ensure we mark as having content even with partial recording
    hasRecordedContent = true;
}

void LoopTrack::stopRecordingButMaintainPosition()
{
    if (!recording)
        return;
        
    recording = false;
    hasRecordedContent = true;
}

void LoopTrack::startPlayback()
{
    if (!hasRecordedContent)
        return;
        
    playing = true;
    playPosition = 0;
    
    // Ensure we consider the track having content once we start playback
    hasRecordedContent = true;
}

void LoopTrack::startPlaybackFromCurrentPosition()
{
    if (!hasRecordedContent)
    {
        juce::Logger::writeToLog("Cannot start playback - no content");
        return;
    }
    
    // CRITICAL FIX: Start playback from current position
    playing = true;
    
    // Ensure the position is within valid bounds
    if (recordPosition >= loopLengthInSamples)
    {
        recordPosition = 0;
    }
    
    // Use the record position as the play position
    playPosition = recordPosition;
    
    juce::Logger::writeToLog("Starting playback from position: " + 
                       juce::String(playPosition) + "/" +
                       juce::String(loopLengthInSamples));
    
    hasRecordedContent = true; // Ensure this is set
}

void LoopTrack::stopPlayback()
{
    playing = false;
    overdubbing = false;
    playPosition = 0;
}

void LoopTrack::startOverdubbing()
{
    // Only allow overdubbing if we have content and are playing
    if (!playing || !hasRecordedContent)
        return;
        
    // If we're not already overdubbing, start now
    if (!overdubbing) {
        overdubbing = true;
        recording = true;  // We need recording true for processRecording to work
        
        // Ensure that playPosition is properly synced
        if (playPosition == 0) {
            // If we're at the start, make sure we properly setup for overdubbing
            loopFinished = true;
        }
        
        // Prepare last overdub buffer for undo functionality
        lastOverdubBuffer.setSize(loopBuffer.getNumChannels(), loopLengthInSamples);
        lastOverdubBuffer.clear();
        hasLastOverdub = false;
    }
}

void LoopTrack::stopOverdubbing()
{
    if (overdubbing) {
        overdubbing = false;
        recording = false; // Stop recording when overdub stops
        
        // Mark that we have an overdub that can be undone
        hasLastOverdub = true;
    }
}

void LoopTrack::completeLoopCycle()
{
    // Mark the loop as complete for continuous playback
    if (hasRecordedContent)
    {
        loopFinished = true;
        
        // IMPORTANT: Do NOT modify loopLengthInSamples here
        // We want to preserve the full loop length as set by the beats
        // This removed code was causing early-stopped recordings to create shorter loops:
        //if (recordPosition < loopLengthInSamples)
        //{
        //    loopLengthInSamples = recordPosition > 0 ? recordPosition : loopLengthInSamples;
        //}
    }
}

void LoopTrack::clear()
{
    // Stop all activity
    playing = false;
    recording = false;
    overdubbing = false;
    
    // Reset all position tracking
    recordPosition = 0;
    playPosition = 0;
    
    // Reset content flags explicitly
    hasRecordedContent = false;
    firstRecording = true;
    loopFinished = false;
    
    // Clear last overdub data for undo functionality
    lastOverdubBuffer.clear();
    hasLastOverdub = false;
    
    // If there's an existing buffer, clear its content but keep its size
    if (loopBuffer.getNumSamples() > 0) {
        loopBuffer.clear();
    }
}

//==============================================================================
void LoopTrack::processRecording(const juce::AudioBuffer<float>& inputBuffer, int numSamples)
{
    const int numInputChannels = inputBuffer.getNumChannels();
    const int numLoopChannels = loopBuffer.getNumChannels();

    // Ensure loop buffer is large enough for the current loop length
    resizeLoopBufferIfNeeded(loopLengthInSamples);

    // Ensure we have channels to write to
    if (numLoopChannels == 0) return;

    // Copy/mix input samples into the loop buffer
    for (int channel = 0; channel < numLoopChannels; ++channel)
    {
        // Determine the input channel to read from (handle mono input -> stereo loop)
        const int inputChannel = (channel < numInputChannels) ? channel : 0;
        if (inputChannel >= inputBuffer.getNumChannels()) continue; // Safety check

        float* loopData = loopBuffer.getWritePointer(channel);
        const float* inputData = inputBuffer.getReadPointer(inputChannel);

        for (int i = 0; i < numSamples; ++i)
        {
            // Calculate the write position, wrapping around the loop length
            int writePos = (recordPosition + i) % loopLengthInSamples;
            if (writePos < 0) writePos += loopLengthInSamples; // Ensure positive index

            // Check bounds just in case
            if (writePos >= 0 && writePos < loopLengthInSamples)
            {
                if (overdubbing)
                {
                    // Store the original sample before overwriting for undo
                    if (hasLastOverdub && channel < lastOverdubBuffer.getNumChannels()) {
                         // Only store if not already stored for this cycle
                         // This simple check might need refinement for perfect undo across blocks
                         if (lastOverdubBuffer.getSample(channel, writePos) == 0.0f) {
                             lastOverdubBuffer.setSample(channel, writePos, loopData[writePos]);
                         }
                    }
                    // Add input to existing data (mix)
                    loopData[writePos] += inputData[i];
                }
                else
                {
                    // Overwrite existing data
                    loopData[writePos] = inputData[i];
                }
            }
        }
    }

    // Update record position, wrapping around the loop length
    int prevPosition = recordPosition;
    recordPosition = (recordPosition + numSamples) % loopLengthInSamples;
    if (recordPosition < 0) recordPosition += loopLengthInSamples; // Ensure positive index

    // Check if the loop cycle completed during this recording block
    if (recordPosition < prevPosition && loopLengthInSamples > 0)
    {
        loopFinished = true;
        hasRecordedContent = true; // Mark content as available
        // Optionally notify listeners or update state via AudioEngine::updateTracks()
        juce::Logger::writeToLog("Loop cycle completed during recording for track.");
    }

    // Calculate RMS level of the input being recorded for metering
    float sumSquared = 0.0f;
    int totalSamplesProcessed = numSamples * numInputChannels;

    if (totalSamplesProcessed > 0)
    {
        for (int channel = 0; channel < numInputChannels; ++channel)
        {
            const float* channelData = inputBuffer.getReadPointer(channel);
            for (int sample = 0; sample < numSamples; ++sample)
            {
                sumSquared += channelData[sample] * channelData[sample];
            }
        }
        float rmsLevel = std::sqrt(sumSquared / totalSamplesProcessed);
        // Apply smoothing for the level meter
        currentAudioLevel = levelSmoothingFactor * currentAudioLevel + (1.0f - levelSmoothingFactor) * rmsLevel;
    }
    else {
        // Decay level if no input
         currentAudioLevel = levelSmoothingFactor * currentAudioLevel;
    }
}

// Now only mixes the raw loop segment into the provided output buffer, applying volume/pan.
// Effects are handled externally.
void LoopTrack::processPlayback(juce::AudioBuffer<float>& outputBuffer, int numSamples)
{
    // Safety checks
    if (!playing || !hasRecordedContent || loopBuffer.getNumSamples() == 0 || loopLengthInSamples <= 0)
    {
        // Set level to 0 when not playing or no content
        currentAudioLevel = levelSmoothingFactor * currentAudioLevel; // Decay level
        return;
    }

    // Create a temporary buffer to hold the raw segment for this block
    juce::AudioBuffer<float> rawSegment(outputBuffer.getNumChannels(), numSamples);
    rawSegment.clear();

    // Fill the rawSegment buffer with data from the loop buffer
    getPlaybackSegment(rawSegment, numSamples); // Use the new helper method

    // --- Apply Volume and Pan ---
    // Apply volume directly to the raw segment before mixing
    rawSegment.applyGain(volume);

    // Apply panning if stereo
    if (rawSegment.getNumChannels() >= 2)
    {
        applyPanToBuffer(rawSegment.getWritePointer(0),
                         rawSegment.getWritePointer(1),
                         numSamples);
    }

    // --- Mix into Output Buffer ---
    // Add the volume/pan adjusted segment to the output buffer
    for (int channel = 0; channel < juce::jmin(rawSegment.getNumChannels(), outputBuffer.getNumChannels()); ++channel)
    {
        outputBuffer.addFrom(channel, 0, rawSegment, channel, 0, numSamples);
    }

    // --- Update Level Meter ---
    // Calculate RMS level *after* volume/pan for accurate metering
    float sumSquared = 0.0f;
    for (int channel = 0; channel < rawSegment.getNumChannels(); ++channel)
    {
        const float* channelData = rawSegment.getReadPointer(channel);
        for (int sample = 0; sample < numSamples; ++sample)
        {
            sumSquared += channelData[sample] * channelData[sample];
        }
    }
    float rmsLevel = 0.0f;
    if (numSamples > 0 && rawSegment.getNumChannels() > 0)
    {
        rmsLevel = std::sqrt(sumSquared / (numSamples * rawSegment.getNumChannels()));
    }
    currentAudioLevel = levelSmoothingFactor * currentAudioLevel + (1.0f - levelSmoothingFactor) * rmsLevel;

    // --- Advance Playhead ---
    // Advance the play position *after* getting the segment for this block
    advancePlayhead(numSamples);
}

void LoopTrack::getPlaybackSegment(juce::AudioBuffer<float>& destBuffer, int numSamplesToFill)
{
    // Safety checks
    if (!hasRecordedContent || loopBuffer.getNumSamples() == 0 || loopLengthInSamples <= 0)
    {
        destBuffer.clear();
        return;
    }

    const int numDestChannels = destBuffer.getNumChannels();
    const int numLoopChannels = loopBuffer.getNumChannels();

    // Ensure playPosition is valid before reading
    int currentPlayPos = getCurrentPlayPosition(); // Gets wrapped position

    for (int channel = 0; channel < numDestChannels; ++channel)
    {
        // Handle mono loop -> stereo dest if necessary
        const int loopChannel = (channel < numLoopChannels) ? channel : 0;
        float* destData = destBuffer.getWritePointer(channel);
        const float* loopData = loopBuffer.getReadPointer(loopChannel);

        // Handle playback direction
        if (playForward)
        {
            for (int i = 0; i < numSamplesToFill; ++i)
            {
                int readPosition = (currentPlayPos + i) % loopLengthInSamples;
                // Basic safety check (should be redundant due to modulo)
                if (readPosition >= 0 && readPosition < loopLengthInSamples)
                    destData[i] = loopData[readPosition];
                else
                    destData[i] = 0.0f; // Should not happen
            }
        }
        else // Backwards playback
        {
            for (int i = 0; i < numSamplesToFill; ++i)
            {
                // Calculate reverse read position
                int reverseReadPos = (currentPlayPos - i);
                // Wrap negative indices correctly
                reverseReadPos = (reverseReadPos % loopLengthInSamples + loopLengthInSamples) % loopLengthInSamples;

                if (reverseReadPos >= 0 && reverseReadPos < loopLengthInSamples)
                    destData[i] = loopData[reverseReadPos];
                else
                    destData[i] = 0.0f; // Should not happen
            }
        }
    }
}

// void LoopTrack::processPlayback(juce::AudioBuffer<float>& outputBuffer, int numSamples)
// {
//     // Safety checks
//     if (!playing || !hasRecordedContent || loopBuffer.getNumSamples() == 0)
//     {
//         if (playing) {
//             juce::Logger::writeToLog("WARNING: Track is playing but has no content");
//         }
        
//         // Set level to 0 when not playing
//         currentPlaybackLevel = 0.0f;
//         return;
//     }

//     // Create a temporary buffer for processing
//     juce::AudioBuffer<float> tempBuffer(loopBuffer.getNumChannels(), numSamples);
//     tempBuffer.clear();
    
//     // Get the current playback position (store for processing callback)
//     int currentPlayPosition = playPosition;
    
//     // Fill the temporary buffer with data from the loop buffer
//     for (int channel = 0; channel < juce::jmin(loopBuffer.getNumChannels(), tempBuffer.getNumChannels()); ++channel)
//     {
//         float* outData = tempBuffer.getWritePointer(channel);
//         const float* loopData = loopBuffer.getReadPointer(channel);
        
//         // Handle playback direction
//         if (playForward)
//         {
//             for (int i = 0; i < numSamples; ++i)
//             {
//                 // Safety check to avoid out of bounds
//                 int readPosition = (playPosition + i) % loopLengthInSamples;
//                 if (readPosition >= 0 && readPosition < loopLengthInSamples)
//                     outData[i] = loopData[readPosition];
//                 else
//                     outData[i] = 0.0f;
//             }
//         }
//         else
//         {
//             // Backwards playback
//             for (int i = 0; i < numSamples; ++i)
//             {
//                 // Safety check to avoid out of bounds
//                 int readPosition = loopLengthInSamples - 1 - ((playPosition + i) % loopLengthInSamples);
//                 if (readPosition >= 0 && readPosition < loopLengthInSamples)
//                     outData[i] = loopData[readPosition];
//                 else
//                     outData[i] = 0.0f;
//             }
//         }
//     }
    
//     // Update play position based on direction
//     playPosition = (playPosition + numSamples) % loopLengthInSamples;
    
//     // Create a full-sized buffer for processing if an effect is active
//     juce::AudioBuffer<float> fullLoopBuffer;
    
//     // If we have an active processing callback, create a full loop buffer
//     if (processingCallback)
//     {
//         // We need to work on the entire loop buffer for beat effects
//         fullLoopBuffer.setSize(loopBuffer.getNumChannels(), loopLengthInSamples);
//         fullLoopBuffer.clear();
        
//         // Copy the full original loop buffer into our processing buffer
//         for (int channel = 0; channel < fullLoopBuffer.getNumChannels(); ++channel)
//         {
//             float* processBuf = fullLoopBuffer.getWritePointer(channel);
//             const float* origBuf = loopBuffer.getReadPointer(channel);
            
//             // Direct memory copy is faster than sample-by-sample
//             std::memcpy(processBuf, origBuf, sizeof(float) * loopLengthInSamples);
//         }
        
//         // Call the processing callback, giving it the full buffer to work with
//         juce::Logger::writeToLog("Applying track effect at position: " + juce::String(currentPlayPosition));
//         processingCallback(fullLoopBuffer, currentPlayPosition, loopLengthInSamples);
        
//         // Now extract the portion we need for this audio block from the processed buffer
//         for (int channel = 0; channel < juce::jmin(fullLoopBuffer.getNumChannels(), outputBuffer.getNumChannels()); ++channel)
//         {
//             const float* processedData = fullLoopBuffer.getReadPointer(channel);
//             for (int i = 0; i < numSamples; ++i)
//             {
//                 int readPosition = (currentPlayPosition + i) % loopLengthInSamples;
//                 if (readPosition >= 0 && readPosition < loopLengthInSamples)
//                     outputBuffer.addSample(channel, i, processedData[readPosition] * volume);
//             }
//         }
//     }
//     else
//     {
//         // No effect - just copy temp buffer to output and apply volume
//         for (int channel = 0; channel < juce::jmin(tempBuffer.getNumChannels(), outputBuffer.getNumChannels()); ++channel)
//         {
//             outputBuffer.addFrom(channel, 0, tempBuffer, channel, 0, numSamples, volume);
//         }
//     }
    
//     // Apply panning if stereo
//     if (outputBuffer.getNumChannels() >= 2)
//     {
//         applyPanToBuffer(outputBuffer.getWritePointer(0),
//                          outputBuffer.getWritePointer(1),
//                          numSamples);
//     }
    
//     // Calculate and update the current audio level after all processing
//     float sumSquared = 0.0f;
    
//     // Sum the squares of all samples across all channels
//     for (int channel = 0; channel < outputBuffer.getNumChannels(); ++channel)
//     {
//         const float* channelData = outputBuffer.getReadPointer(channel);
        
//         for (int sample = 0; sample < numSamples; ++sample)
//         {
//             sumSquared += channelData[sample] * channelData[sample];
//         }
//     }
    
//     // Calculate RMS level
//     float rmsLevel = 0.0f;
//     if (numSamples > 0 && outputBuffer.getNumChannels() > 0)
//     {
//         rmsLevel = std::sqrt(sumSquared / (numSamples * outputBuffer.getNumChannels()));
//     }
    
//     // Apply smoothing to the level for more natural visualization
//     currentAudioLevel = levelSmoothingFactor * currentAudioLevel + 
//                       (1.0f - levelSmoothingFactor) * rmsLevel;
// }

void LoopTrack::processBlock(const juce::AudioBuffer<float>& inputBuffer,
                           juce::AudioBuffer<float>& outputBuffer,
                           int numSamples)
{
    // Clear output buffer first
    outputBuffer.clear();
    
    // Handle recording if active
    if (recording || overdubbing)
    {
        processRecording(inputBuffer, numSamples);
        
        // Monitor input if enabled
        if (inputMonitoring)
        {
            // Create temporary buffer for monitored input
            juce::AudioBuffer<float> monitorBuffer(outputBuffer.getNumChannels(), numSamples);
            monitorBuffer.makeCopyOf(inputBuffer);
            
            // Apply effects to monitored input
            // effectsProcessor.process(monitorBuffer); // No longer needed
            
            // Add to output buffer with volume and pan
            for (int channel = 0; channel < outputBuffer.getNumChannels(); ++channel)
            {
                float* outData = outputBuffer.getWritePointer(channel);
                const float* monitorData = monitorBuffer.getReadPointer(channel);
                
                for (int i = 0; i < numSamples; ++i)
                {
                    outData[i] += monitorData[i] * volume;
                }
            }
            
            // Apply panning to monitored input if stereo
            if (outputBuffer.getNumChannels() == 2)
            {
                applyPanToBuffer(outputBuffer.getWritePointer(0),
                               outputBuffer.getWritePointer(1),
                               numSamples);
            }
        }
    }
    
    // Handle playback if active
    if (playing)
    {
        processPlayback(outputBuffer, numSamples);
    }
}

void LoopTrack::mixToBuffer(juce::AudioBuffer<float>& destBuffer, int startSample, int numSamples)
{
    if (!hasRecordedContent || loopLengthInSamples == 0)
        return;
    
    const int numChannels = juce::jmin(destBuffer.getNumChannels(), loopBuffer.getNumChannels());
    
    // Log for debugging
    juce::Logger::writeToLog("Mixing: length=" + juce::String(loopLengthInSamples) + 
                          ", channels=" + juce::String(numChannels));
    
    // Create a temporary buffer with enough channels
    juce::AudioBuffer<float> tempBuffer(numChannels, numSamples);
    tempBuffer.clear();
    
    // Mix from loop buffer to temp buffer
    int currentPos = 0; // Start at 0 for export
    for (int channel = 0; channel < numChannels; ++channel)
    {
        float* tempData = tempBuffer.getWritePointer(channel);
        const float* loopData = loopBuffer.getReadPointer(channel);
        
        for (int i = 0; i < numSamples; ++i)
        {
            int readPos = (currentPos + i) % loopLengthInSamples;
            tempData[i] = loopData[readPos];
        }
    }
    
    // We no longer process effects here - AudioEngine will do that
    
    // Apply volume
    tempBuffer.applyGain(volume);
    
    // Apply pan if stereo
    if (numChannels >= 2)
    {
        applyPanToBuffer(tempBuffer.getWritePointer(0),
                        tempBuffer.getWritePointer(1),
                        numSamples);
    }
    
    // Add to destination buffer
    for (int channel = 0; channel < numChannels; ++channel)
    {
        destBuffer.addFrom(channel, startSample, tempBuffer, channel, 0, numSamples);
    }
}

//==============================================================================
// Track settings methods

void LoopTrack::setVolume(float newVolume)
{
    volume = juce::jlimit(0.0f, 1.0f, newVolume);
}

float LoopTrack::getVolume() const
{
    return volume;
}

void LoopTrack::setPan(float newPan)
{
    pan = juce::jlimit(-1.0f, 1.0f, newPan);
}

float LoopTrack::getPan() const
{
    return pan;
}

void LoopTrack::setInputMonitoring(bool enabled)
{
    inputMonitoring = enabled;
}

bool LoopTrack::isInputMonitoringEnabled() const
{
    return inputMonitoring;
}

void LoopTrack::setLoopLengthInBeats(int numBeats)
{
    initialLoopLengthInBeats = numBeats;
}

int LoopTrack::getLoopLengthInBeats() const
{
    return initialLoopLengthInBeats;
}

void LoopTrack::setSynchronizedToTempo(bool shouldSync)
{
    synchronizedToTempo = shouldSync;
}

bool LoopTrack::isSynchronizedToTempo() const
{
    return synchronizedToTempo;
}

// Make sure updateBPM also updates the member variable
void LoopTrack::updateBPM(int newBpm, double sampleRate)
{
    currentBpm = newBpm; // Store the BPM
    currentSampleRate = sampleRate; // Store sample rate
    calculateLoopLengthInSamples(currentBpm, currentSampleRate);
    // Optional: Reset play position if BPM changes drastically? Or adjust?
    // playPosition = 0;
    juce::Logger::writeToLog("LoopTrack::updateBPM - New BPM: " + juce::String(currentBpm) +
                             ", New Length (samples): " + juce::String(loopLengthInSamples));
}

//==============================================================================
// State query methods

bool LoopTrack::isRecording() const
{
    return recording;
}

bool LoopTrack::isPlaying() const
{
    return playing;
}

bool LoopTrack::isOverdubbing() const
{
    return overdubbing;
}

float LoopTrack::getPlaybackProgress() const
{
    if (!hasRecordedContent || loopLengthInSamples == 0)
        return 0.0f;
        
    return static_cast<float>(playPosition) / loopLengthInSamples;
}

float LoopTrack::getRecordingProgress() const
{
    if (loopLengthInSamples == 0)
        return 0.0f;
        
    return static_cast<float>(recordPosition) / loopLengthInSamples;
}

int LoopTrack::getLengthInSamples() const
{
    return loopLengthInSamples;
}

bool LoopTrack::isLoopFinished() const
{
    return loopFinished;
}

bool LoopTrack::hasContent() const
{
    return hasRecordedContent;
}

//==============================================================================

void LoopTrack::calculateLoopLengthInSamples(int bpm, double sampleRate)
{
    // Store the current BPM for debugging
    currentBpm = bpm;
    
    // CRITICAL FIX: Ensure we have a valid sample rate
    if (sampleRate <= 1000.0) { // If sample rate is suspiciously low
        juce::Logger::writeToLog("WARNING: calculateLoopLengthInSamples received abnormally low sample rate: " + 
                             juce::String(sampleRate) + " - forcing to 44100Hz");
        sampleRate = 44100.0; // Force a standard sample rate as fallback
    }
    
    // Safety check for BPM
    if (bpm <= 0) {
        juce::Logger::writeToLog("WARNING: Invalid BPM " + juce::String(bpm) + " - forcing to 120");
        bpm = 120;
    }
    
    // Calculate samples per beat
    double samplesPerBeat = (60.0 / bpm) * sampleRate;
    
    // Calculate total samples needed for the loop
    int newLoopLength = static_cast<int>(samplesPerBeat * initialLoopLengthInBeats);
    
    // Log the calculation to debug the issue
    juce::Logger::writeToLog("Loop length calculation: BPM=" + juce::String(bpm) + 
                          ", SampleRate=" + juce::String(sampleRate) + 
                          ", BeatsPerLoop=" + juce::String(initialLoopLengthInBeats) + 
                          ", SamplesPerBeat=" + juce::String(samplesPerBeat) +
                          ", NewLoopLength=" + juce::String(newLoopLength));
    
    // If the new loop length is significantly different, it might indicate a problem
    if (loopLengthInSamples > 0 && std::abs(newLoopLength - loopLengthInSamples) > (loopLengthInSamples / 2)) {
        juce::Logger::writeToLog("WARNING: Large change in loop length: " + 
                              juce::String(loopLengthInSamples) + " -> " + juce::String(newLoopLength));
    }
    
    // Update the loop length
    loopLengthInSamples = newLoopLength;
    
    // Resize the buffer if needed
    resizeLoopBufferIfNeeded(loopLengthInSamples);
}

void LoopTrack::resizeLoopBufferIfNeeded(int requiredLength)
{
    if (loopBuffer.getNumSamples() < requiredLength)
    {
        // Create new buffer with the required size
        juce::AudioBuffer<float> newBuffer(2, requiredLength);
        newBuffer.clear();
        
        // Copy existing content if any
        if (loopBuffer.getNumSamples() > 0)
        {
            for (int channel = 0; channel < 2; ++channel)
            {
                newBuffer.copyFrom(channel, 0, loopBuffer,
                                 channel, 0, loopBuffer.getNumSamples());
            }
        }
        
        // Replace the old buffer with the new one
        loopBuffer = std::move(newBuffer);
    }
}

void LoopTrack::applyPanToBuffer(float* leftChannel, float* rightChannel, int numSamples)
{
    // Convert pan value (-1.0 to +1.0) to gain coefficients
    // Using a simple linear pan law for now, constant power might be better
    float leftGain = juce::jlimit(0.0f, 1.0f, 1.0f - std::max(0.0f, pan));
    float rightGain = juce::jlimit(0.0f, 1.0f, 1.0f - std::max(0.0f, -pan));

    // Apply gain to channels
    juce::FloatVectorOperations::multiply(leftChannel, leftGain, numSamples);
    juce::FloatVectorOperations::multiply(rightChannel, rightGain, numSamples);
}

//==============================================================================

void LoopTrack::saveToXml(juce::XmlElement* xml) const
{
    if (xml == nullptr)
        return;
        
    xml->setAttribute("volume", volume);
    xml->setAttribute("pan", pan);
    xml->setAttribute("inputMonitoring", inputMonitoring);
    xml->setAttribute("synchronizedToTempo", synchronizedToTempo);
    xml->setAttribute("loopLengthInBeats", initialLoopLengthInBeats);
    
    // Save audio data if we have content
    if (hasRecordedContent)
    {
        auto* audioXml = xml->createNewChildElement("AudioData");
        audioXml->setAttribute("lengthInSamples", loopLengthInSamples);
        
        // Convert audio data to Base64
        juce::MemoryBlock audioData;
        int numSamples = loopBuffer.getNumSamples();
        
        audioData.setSize(sizeof(float) * 2 * numSamples);
        float* ptr = static_cast<float*>(audioData.getData());
        
        for (int channel = 0; channel < 2; ++channel)
        {
            const float* channelData = loopBuffer.getReadPointer(channel);
            std::memcpy(ptr + (channel * numSamples), channelData, sizeof(float) * numSamples);
        }
        
        audioXml->setAttribute("audioData", audioData.toBase64Encoding());
    }
}

void LoopTrack::loadFromXml(const juce::XmlElement* xml)
{
    if (xml == nullptr)
        return;
        
    volume = static_cast<float>(xml->getDoubleAttribute("volume", 0.8));
    pan = static_cast<float>(xml->getDoubleAttribute("pan", 0.0));
    inputMonitoring = xml->getBoolAttribute("inputMonitoring", false);
    synchronizedToTempo = xml->getBoolAttribute("synchronizedToTempo", true);
    initialLoopLengthInBeats = xml->getIntAttribute("loopLengthInBeats", 16);
    
    // Load audio data if present
    if (auto* audioXml = xml->getChildByName("AudioData"))
    {
        loopLengthInSamples = audioXml->getIntAttribute("lengthInSamples", 0);
        juce::String audioBase64 = audioXml->getStringAttribute("audioData", "");
        
        if (loopLengthInSamples > 0 && audioBase64.isNotEmpty())
        {
            juce::MemoryBlock audioData;
            audioData.fromBase64Encoding(audioBase64);
            
            // Resize buffer and copy data
            loopBuffer.setSize(2, loopLengthInSamples);
            float* ptr = static_cast<float*>(audioData.getData());
            
            for (int channel = 0; channel < 2; ++channel)
            {
                float* channelData = loopBuffer.getWritePointer(channel);
                std::memcpy(channelData, ptr + (channel * loopLengthInSamples), 
                           sizeof(float) * loopLengthInSamples);
            }
            
            hasRecordedContent = true;
            firstRecording = false;
            loopFinished = true;
        }
    }
}

// Add undo functionality methods

bool LoopTrack::undoLastOverdub()
{
    // Check if we have an overdub to undo
    if (!hasLastOverdub)
    {
        juce::Logger::writeToLog("No overdub to undo");
        return false;
    }
    
    // Subtract the last overdub from the main buffer
    for (int channel = 0; channel < loopBuffer.getNumChannels(); ++channel)
    {
        if (channel < lastOverdubBuffer.getNumChannels())
        {
            float* loopData = loopBuffer.getWritePointer(channel);
            const float* overdubData = lastOverdubBuffer.getReadPointer(channel);
            
            for (int i = 0; i < loopLengthInSamples; ++i)
            {
                loopData[i] -= overdubData[i];
            }
        }
    }
    
    // Clear the overdub buffer and reset the flag
    lastOverdubBuffer.clear();
    hasLastOverdub = false;
    
    juce::Logger::writeToLog("Undid last overdub successfully");
    return true;
}

bool LoopTrack::canUndo() const
{
    return hasLastOverdub;
}

// Playback control
void LoopTrack::setPlaybackDirection(bool isForward)
{
    playForward = isForward;
}

bool LoopTrack::isPlaybackForward() const
{
    return playForward;
}

// Method to set playhead
void LoopTrack::setPlayPosition(int newPosition)
{
    if (loopLengthInSamples > 0)
    {
        playPosition = juce::jmax(0, newPosition % loopLengthInSamples);
    }
    else
    {
        playPosition = 0;
    }
}

// Read-only access to the loop buffer
const juce::AudioBuffer<float>& LoopTrack::getLoopBuffer() const
{
    return loopBuffer;
}

// Get current playback position (intended position before effects)
int LoopTrack::getCurrentPlayPosition() const
{
    // Ensure position wraps correctly if somehow set outside bounds externally
    if (loopLengthInSamples > 0)
        return playPosition % loopLengthInSamples;
    return 0;
}

// Get BPM
int LoopTrack::getCurrentBPM() const
{
    return currentBpm; // Assuming you update this when BPM changes
}

// Get sample rate
double LoopTrack::getCurrentSampleRate() const
{
    return currentSampleRate;
}

void LoopTrack::advancePlayhead(int samplesToAdvance)
{
    if (loopLengthInSamples > 0)
    {
        if (playForward)
        {
            playPosition = (playPosition + samplesToAdvance) % loopLengthInSamples;
        }
        else // Backwards playback
        {
            playPosition = (playPosition - samplesToAdvance);
            // Wrap around correctly for negative values
            while (playPosition < 0)
                playPosition += loopLengthInSamples;
            playPosition %= loopLengthInSamples;
        }
         if (playPosition < 0) playPosition += loopLengthInSamples; // Ensure positive index
    }
    else
    {
        playPosition = 0;
    }
}