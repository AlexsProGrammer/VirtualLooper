/*
  ==============================================================================

    LoopTrack.cpp
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Implementation of the loop track

  ==============================================================================
*/

#include "LoopTrack.h"
#include "EffectTypes.h" // Include here as well if using VLEffectType in this .cpp

//==============================================================================
LoopTrack::LoopTrack()
{
    // Initialize effect parameters to default values in our compatibility maps
    effectEnabled[VLEffectType::PitchShift] = false;
    effectEnabled[VLEffectType::Reverb] = false;
    effectEnabled[VLEffectType::Delay] = false;
    effectEnabled[VLEffectType::Filter] = false;
    effectEnabled[VLEffectType::Distortion] = false;
    effectEnabled[VLEffectType::Chorus] = false;
    
    // Initialize parameter storage vectors for each effect
    for (auto& effect : effectEnabled) {
        effectParameters[effect.first] = std::vector<float>(5, 0.5f); // 5 params, default 0.5
    }
    
    // Set specific default values
    effectParameters[VLEffectType::PitchShift][0] = 0.5f;
    effectParameters[VLEffectType::Reverb][0] = 0.0f;
    effectParameters[VLEffectType::Delay][0] = 0.0f;
    effectParameters[VLEffectType::Filter][0] = 0.5f; // 0.5 maps to ~1000.0Hz
    effectParameters[VLEffectType::Distortion][0] = 0.0f;
    effectParameters[VLEffectType::Chorus][0] = 0.0f;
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
    
    // Reset effect parameters to default values
    effectEnabled[VLEffectType::PitchShift] = false;
    effectEnabled[VLEffectType::Reverb] = false;
    effectEnabled[VLEffectType::Delay] = false;
    effectEnabled[VLEffectType::Filter] = false;
    effectEnabled[VLEffectType::Distortion] = false;
    effectEnabled[VLEffectType::Chorus] = false;
    
    // Initialize parameter storage vectors for each effect
    for (auto& effect : effectEnabled) {
        effectParameters[effect.first] = std::vector<float>(5, 0.5f); // 5 params, default 0.5
    }
    
    // Set specific default values
    effectParameters[VLEffectType::PitchShift][0] = 0.5f;
    effectParameters[VLEffectType::Reverb][0] = 0.0f;
    effectParameters[VLEffectType::Delay][0] = 0.0f;
    effectParameters[VLEffectType::Filter][0] = 0.5f; // 0.5 maps to ~1000.0Hz
    effectParameters[VLEffectType::Distortion][0] = 0.0f;
    effectParameters[VLEffectType::Chorus][0] = 0.0f;
}

//==============================================================================
void LoopTrack::processRecording(const juce::AudioBuffer<float>& inputBuffer, int numSamples)
{
    const int numInputChannels = inputBuffer.getNumChannels();
    
    // Make sure loop buffer is big enough
    resizeLoopBufferIfNeeded(loopLengthInSamples);
    
    // We no longer process effects here - that's AudioEngine's job
    // Just copy the input directly
    
    // Copy input samples to loop buffer
    for (int channel = 0; channel < numInputChannels && channel < loopBuffer.getNumChannels(); ++channel)
    {
        float* loopData = loopBuffer.getWritePointer(channel);
        const float* inputData = inputBuffer.getReadPointer(channel);
        
        for (int i = 0; i < numSamples; ++i)
        {
            int writePos = (recordPosition + i) % loopLengthInSamples;
            
            if (overdubbing)
            {
                // When overdubbing, also store in the lastOverdubBuffer for undo functionality
                if (channel < lastOverdubBuffer.getNumChannels())
                {
                    float* overdubData = lastOverdubBuffer.getWritePointer(channel);
                    overdubData[writePos] += inputData[i];
                }
                
                // Mix with existing content for overdubbing
                loopData[writePos] += inputData[i];
            }
            else
            {
                // Direct write for initial recording
                loopData[writePos] = inputData[i];
            }
        }
    }
    
    // Update record position
    int prevPosition = recordPosition;
    recordPosition = (recordPosition + numSamples) % loopLengthInSamples;
    
    // Check if we've completed a loop (when recordPosition wraps around to beginning)
    if (recordPosition < prevPosition) 
    {
        loopFinished = true;
        hasRecordedContent = true; // Ensure this is set
        juce::Logger::writeToLog("Loop cycle completed during recording");
    }

    // Calculate RMS level of the input being recorded
    float sumSquared = 0.0f;
    
    // Sum the squares of all samples across all channels
    for (int channel = 0; channel < inputBuffer.getNumChannels(); ++channel)
    {
        const float* channelData = inputBuffer.getReadPointer(channel);
        
        for (int sample = 0; sample < numSamples; ++sample)
        {
            sumSquared += channelData[sample] * channelData[sample];
        }
    }
    
    // Calculate RMS level
    float rmsLevel = 0.0f;
    if (numSamples > 0 && inputBuffer.getNumChannels() > 0)
    {
        rmsLevel = std::sqrt(sumSquared / (numSamples * inputBuffer.getNumChannels()));
    }
    
    // Apply smoothing to the level for more natural visualization during recording
    currentAudioLevel = levelSmoothingFactor * currentAudioLevel + 
                      (1.0f - levelSmoothingFactor) * rmsLevel;
}

void LoopTrack::processPlayback(juce::AudioBuffer<float>& outputBuffer, int numSamples)
{
    // Safety checks
    if (!playing || !hasRecordedContent || loopBuffer.getNumSamples() == 0)
    {
        if (playing) {
            juce::Logger::writeToLog("Warning: Track is playing but has no content");
        }
        
        // Set level to 0 when not playing
        currentPlaybackLevel = 0.0f;
        return;
    }
    
    // DEBUGGING: Log loop length and playback info
    static int debugLogCounter = 0;
    if (++debugLogCounter % 50 == 0) { // Only log every 50 calls to avoid spam
        juce::Logger::writeToLog("LoopTrack Playback - loopLengthInSamples: " + juce::String(loopLengthInSamples) + 
                               ", playPosition: " + juce::String(playPosition) + 
                               ", BPM: " + juce::String(currentBpm) + 
                               ", initialBeats: " + juce::String(initialLoopLengthInBeats));
    }
    
    // Direct copy method without temp buffer
    for (int channel = 0; channel < juce::jmin(loopBuffer.getNumChannels(), outputBuffer.getNumChannels()); ++channel)
    {
        float* outData = outputBuffer.getWritePointer(channel);
        const float* loopData = loopBuffer.getReadPointer(channel);
        
        for (int i = 0; i < numSamples; ++i)
        {
            int readPos = (playPosition + i) % loopLengthInSamples;
            
            // Safety check for buffer access
            if (readPos >= 0 && readPos < loopBuffer.getNumSamples())
            {
                outData[i] = loopData[readPos] * volume; // Apply volume directly
            }
        }
    }
    
    // Apply panning if stereo
    if (outputBuffer.getNumChannels() >= 2)
    {
        applyPanToBuffer(outputBuffer.getWritePointer(0),
                         outputBuffer.getWritePointer(1),
                         numSamples);
    }
    
    // Calculate the current audio level (RMS value) from the output buffer
    float sumOfSquares = 0.0f;
    for (int channel = 0; channel < outputBuffer.getNumChannels(); ++channel)
    {
        const float* channelData = outputBuffer.getReadPointer(channel);
        for (int i = 0; i < numSamples; ++i)
        {
            float sample = channelData[i];
            sumOfSquares += sample * sample;
        }
    }
    
    // Calculate RMS and apply smoothing
    if (numSamples > 0 && outputBuffer.getNumChannels() > 0)
    {
        float newLevel = std::sqrt(sumOfSquares / (numSamples * outputBuffer.getNumChannels()));
        // Apply smoothing - 70% old value, 30% new value
        currentPlaybackLevel = 0.7f * currentPlaybackLevel + 0.3f * newLevel;
    }
    else
    {
        // No samples or channels, reset level
        currentPlaybackLevel = 0.0f;
    }
    
    // Debug logging
    float outputLevel = outputBuffer.getMagnitude(0, 0, numSamples);
    if (outputLevel > 0.01f && debugLogCounter % 50 == 0)
    {
        juce::Logger::writeToLog("Track playback level: " + juce::String(outputLevel) + 
                              ", RMS level: " + juce::String(currentPlaybackLevel));
    }
    
    // Update play position
    playPosition = (playPosition + numSamples) % loopLengthInSamples;

    // Process playback from the loop buffer to the output buffer
    if (playing && loopBuffer.getNumSamples() > 0)
    {
        // Calculate and update the current audio level after all processing
        float sumSquared = 0.0f;
        
        // Sum the squares of all samples across all channels
        for (int channel = 0; channel < outputBuffer.getNumChannels(); ++channel)
        {
            const float* channelData = outputBuffer.getReadPointer(channel);
            
            for (int sample = 0; sample < numSamples; ++sample)
            {
                sumSquared += channelData[sample] * channelData[sample];
            }
        }
        
        // Calculate RMS level
        float rmsLevel = 0.0f;
        if (numSamples > 0 && outputBuffer.getNumChannels() > 0)
        {
            rmsLevel = std::sqrt(sumSquared / (numSamples * outputBuffer.getNumChannels()));
        }
        
        // Apply smoothing to the level for more natural visualization
        currentAudioLevel = levelSmoothingFactor * currentAudioLevel + 
                          (1.0f - levelSmoothingFactor) * rmsLevel;
    }
    else
    {
        // If not playing, gradually reduce the audio level toward zero
        currentAudioLevel *= 0.8f;
    }
}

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

void LoopTrack::updateBPM(int newBpm, double sampleRate)
{
    // Only update the loop length if we're synchronized to tempo
    if (synchronizedToTempo)
    {
        // Calculate the new loop length in samples
        calculateLoopLengthInSamples(newBpm, sampleRate);
        
        // If we have recorded content, we need to resize the loop buffer
        if (hasRecordedContent)
        {
            // Create a new buffer with the new length
            juce::AudioBuffer<float> newBuffer(loopBuffer.getNumChannels(), loopLengthInSamples);
            newBuffer.clear();
            
            // We need to time-stretch or time-compress the existing content
            // For now, we'll just copy as much as we can (simple approach)
            int samplesToCopy = juce::jmin(loopBuffer.getNumSamples(), loopLengthInSamples);
            
            for (int channel = 0; channel < loopBuffer.getNumChannels(); ++channel)
            {
                newBuffer.copyFrom(channel, 0, loopBuffer, channel, 0, samplesToCopy);
            }
            
            // Replace the old buffer
            loopBuffer = std::move(newBuffer);
            
            // Reset playback position to stay in sync
            playPosition = 0;
            recordPosition = 0;
        }
    }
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
    float leftGain = (pan <= 0.0f) ? 1.0f : (1.0f - pan);
    float rightGain = (pan >= 0.0f) ? 1.0f : (1.0f + pan);
    
    // Apply pan law (constant power)
    leftGain = std::sqrt(leftGain);
    rightGain = std::sqrt(rightGain);
    
    // Apply to channels
    for (int i = 0; i < numSamples; ++i)
    {
        leftChannel[i] *= leftGain;
        rightChannel[i] *= rightGain;
    }
}

//==============================================================================
// Effect methods - simplified for compatibility
void LoopTrack::enableEffect(VLEffectType effect, bool enable)
{
    effectEnabled[effect] = enable;
    // The actual enabling happens in AudioEngine
}

bool LoopTrack::isEffectEnabled(VLEffectType effect) const
{
    auto it = effectEnabled.find(effect);
    if (it != effectEnabled.end())
        return it->second;
    return false;
}

void LoopTrack::setEffectParameter(VLEffectType effect, int paramIndex, float value)
{
    if (paramIndex >= 0 && paramIndex < 5) { // Limit to 5 params per effect
        effectParameters[effect][paramIndex] = value;
        
        // Log for debugging parameter changes
        juce::Logger::writeToLog("LoopTrack: Setting effect parameter - Effect: " + 
                            juce::String(static_cast<int>(effect)) + 
                            ", Param: " + juce::String(paramIndex) + 
                            ", Value: " + juce::String(value));
    }
    // The actual parameter setting happens in AudioEngine
}

float LoopTrack::getEffectParameter(VLEffectType effect, int paramIndex) const
{
    auto it = effectParameters.find(effect);
    if (it != effectParameters.end() && paramIndex >= 0 && paramIndex < static_cast<int>(it->second.size()))
        return it->second[paramIndex];
    return 0.0f;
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
    
    // Save effects state
    auto* effectsXml = xml->createNewChildElement("Effects");
    for (const auto& effect : effectEnabled)
    {
        auto* effectXml = effectsXml->createNewChildElement("Effect");
        effectXml->setAttribute("type", static_cast<int>(effect.first));
        effectXml->setAttribute("enabled", effect.second);
        
        // Make sure the effectParameters map contains this effect before accessing it
        auto paramIt = effectParameters.find(effect.first);
        if (paramIt != effectParameters.end()) {
            for (size_t i = 0; i < paramIt->second.size(); ++i)
            {
                effectXml->setAttribute("param" + juce::String(i), paramIt->second[i]);
            }
        } else {
            // If effect doesn't have parameters yet, use default values
            for (size_t i = 0; i < 5; ++i) {
                effectXml->setAttribute("param" + juce::String(i), 0.5f);  // Default mid-point value
            }
        }
    }
    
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
    
    // Load effects state
    if (auto* effectsXml = xml->getChildByName("Effects"))
    {
        for (auto* effectXml : effectsXml->getChildIterator())
        {
            VLEffectType effect = static_cast<VLEffectType>(effectXml->getIntAttribute("type"));
            effectEnabled[effect] = effectXml->getBoolAttribute("enabled");
            
            // Ensure the effect has a parameter array
            if (effectParameters.find(effect) == effectParameters.end()) {
                // effectParameters[effect] = std::array<float, 5>(); // Initialize with default values // TODO: FIX
            }
            
            for (int i = 0; i < 5; ++i)
            {
                effectParameters[effect][i] = static_cast<float>(effectXml->getDoubleAttribute("param" + juce::String(i), 0.5));
            }
        }
    }
    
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