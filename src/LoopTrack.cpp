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
    // Initialize effect parameters to default values
    effectsProcessor.setEffectParameter(EffectType::PitchShift, 0, 0.5f);
    effectsProcessor.setEffectParameter(EffectType::Reverb, 0, 0.0f);
    effectsProcessor.setEffectParameter(EffectType::Delay, 0, 0.0f);
    effectsProcessor.setEffectParameter(EffectType::Filter, 0, 1000.0f);
    effectsProcessor.setEffectParameter(EffectType::Distortion, 0, 0.0f); // Ensure Drive is set to 0
    effectsProcessor.setEffectParameter(EffectType::Chorus, 0, 0.0f);
    
    // Make sure all effects are disabled by default
    effectsProcessor.enableEffect(EffectType::PitchShift, false);
    effectsProcessor.enableEffect(EffectType::Reverb, false);
    effectsProcessor.enableEffect(EffectType::Delay, false);
    effectsProcessor.enableEffect(EffectType::Filter, false);
    effectsProcessor.enableEffect(EffectType::Distortion, false);
    effectsProcessor.enableEffect(EffectType::Chorus, false);
}

LoopTrack::~LoopTrack()
{
    releaseResources();
}

//==============================================================================
void LoopTrack::prepareToPlay(int samplesPerBlockExpected, double rate)
{
    currentSampleRate = rate;
    blockSize = samplesPerBlockExpected;
    
    // Prepare effects processor
    effectsProcessor.prepareToPlay(blockSize, currentSampleRate);
}

void LoopTrack::releaseResources()
{
    effectsProcessor.releaseResources();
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
    if (!hasRecordedContent)
        return;
        
    // Clear any remaining samples in the loop
    for (int channel = 0; channel < loopBuffer.getNumChannels(); ++channel)
    {
        float* data = loopBuffer.getWritePointer(channel);
        for (int i = recordPosition; i < loopLengthInSamples; ++i)
        {
            data[i] = 0.0f;
        }
    }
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
}

void LoopTrack::startPlaybackFromCurrentPosition()
{
    if (!hasRecordedContent)
        return;
        
    playing = true;
    // playPosition remains at current position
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
    }
}

void LoopTrack::stopOverdubbing()
{
    if (overdubbing) {
        overdubbing = false;
        recording = false; // Stop recording when overdub stops
    }
}

void LoopTrack::completeLoopCycle()
{
    // Mark the loop as complete for continuous playback
    if (hasRecordedContent)
    {
        loopFinished = true;
        
        // Ensure the loop boundaries are properly defined
        if (recordPosition < loopLengthInSamples)
        {
            // If we didn't record a full loop, update the loop length to what we actually recorded
            // This ensures that playback loops at the exact spot where recording ended
            loopLengthInSamples = recordPosition > 0 ? recordPosition : loopLengthInSamples;
        }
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
    
    // If there's an existing buffer, clear its content but keep its size
    if (loopBuffer.getNumSamples() > 0) {
        loopBuffer.clear();
    }
    
    // Reset effect parameters to default values
    effectsProcessor.setEffectParameter(EffectType::PitchShift, 0, 0.5f);
    effectsProcessor.setEffectParameter(EffectType::Reverb, 0, 0.0f);
    effectsProcessor.setEffectParameter(EffectType::Delay, 0, 0.0f);
    effectsProcessor.setEffectParameter(EffectType::Filter, 0, 1000.0f);
    effectsProcessor.setEffectParameter(EffectType::Distortion, 0, 0.0f);
    effectsProcessor.setEffectParameter(EffectType::Chorus, 0, 0.0f);
    
    // Disable all effects when clearing a track
    effectsProcessor.enableEffect(EffectType::PitchShift, false);
    effectsProcessor.enableEffect(EffectType::Reverb, false);
    effectsProcessor.enableEffect(EffectType::Delay, false);
    effectsProcessor.enableEffect(EffectType::Filter, false);
    effectsProcessor.enableEffect(EffectType::Distortion, false);
    effectsProcessor.enableEffect(EffectType::Chorus, false);
}

//==============================================================================
void LoopTrack::processRecording(const juce::AudioBuffer<float>& inputBuffer, int numSamples)
{
    const int numInputChannels = inputBuffer.getNumChannels();
    
    // Make sure loop buffer is big enough
    resizeLoopBufferIfNeeded(loopLengthInSamples);
    
    // Process the input through effects if recording (not overdubbing)
    juce::AudioBuffer<float> processedBuffer(numInputChannels, numSamples);
    processedBuffer.makeCopyOf(inputBuffer);
    
    // Apply effects to input if not overdubbing (overdub uses existing effects)
    if (!overdubbing)
        effectsProcessor.process(processedBuffer);
    
    // Copy input samples to loop buffer
    for (int channel = 0; channel < numInputChannels; ++channel)
    {
        float* loopData = loopBuffer.getWritePointer(channel);
        const float* inputData = processedBuffer.getReadPointer(channel);
        
        for (int i = 0; i < numSamples; ++i)
        {
            int writePos = (recordPosition + i) % loopLengthInSamples;
            
            if (overdubbing)
            {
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
    recordPosition = (recordPosition + numSamples) % loopLengthInSamples;
    
    // Check if we've completed a loop
    if (recordPosition == 0)
    {
        if (firstRecording)
        {
            firstRecording = false;
            loopFinished = true;
        }
    }
}

void LoopTrack::processPlayback(juce::AudioBuffer<float>& outputBuffer, int numSamples)
{
    if (!playing || !hasRecordedContent)
        return;
        
    const int numOutputChannels = outputBuffer.getNumChannels();
    
    // Create a temporary buffer for processing
    juce::AudioBuffer<float> tempBuffer(numOutputChannels, numSamples);
    
    // Copy samples from loop buffer to temp buffer
    for (int channel = 0; channel < numOutputChannels; ++channel)
    {
        float* tempData = tempBuffer.getWritePointer(channel);
        const float* loopData = loopBuffer.getReadPointer(channel);
        
        for (int i = 0; i < numSamples; ++i)
        {
            int readPos = (playPosition + i) % loopLengthInSamples;
            tempData[i] = loopData[readPos];
        }
    }
    
    // Apply effects
    effectsProcessor.process(tempBuffer);
    
    // Apply volume and pan
    for (int channel = 0; channel < numOutputChannels; ++channel)
    {
        float* outData = outputBuffer.getWritePointer(channel);
        const float* tempData = tempBuffer.getReadPointer(channel);
        
        // Apply volume
        for (int i = 0; i < numSamples; ++i)
        {
            outData[i] = tempData[i] * volume;
        }
    }
    
    // Apply panning if stereo
    if (numOutputChannels == 2)
    {
        applyPanToBuffer(outputBuffer.getWritePointer(0),
                        outputBuffer.getWritePointer(1),
                        numSamples);
    }
    
    // Update play position
    playPosition = (playPosition + numSamples) % loopLengthInSamples;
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
            effectsProcessor.process(monitorBuffer);
            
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
    
    // Create a temporary buffer for processing through effects
    juce::AudioBuffer<float> tempBuffer(numChannels, numSamples);
    tempBuffer.clear();
    
    // Mix from loop buffer to temp buffer (possibly wrapping around for long exports)
    for (int channel = 0; channel < numChannels; ++channel)
    {
        float* tempData = tempBuffer.getWritePointer(channel);
        const float* loopData = loopBuffer.getReadPointer(channel);
        
        for (int i = 0; i < numSamples; ++i)
        {
            int loopPosition = (playPosition + i) % loopLengthInSamples;
            tempData[i] = loopData[loopPosition];
        }
    }
    
    // Apply effects
    effectsProcessor.process(tempBuffer);
    
    // Apply volume and pan
    // Create local copies for thread safety
    float localVolume = volume;
    float localPan = pan;
    
    // Apply volume to all channels
    tempBuffer.applyGain(localVolume);
    
    // Apply pan if stereo
    if (numChannels == 2)
    {
        // Convert pan value (-1 to +1) to gain coefficients
        float leftGain = (localPan <= 0.0f) ? 1.0f : (1.0f - localPan);
        float rightGain = (localPan >= 0.0f) ? 1.0f : (1.0f + localPan);
        
        // Apply pan law (constant power)
        leftGain = std::sqrt(leftGain);
        rightGain = std::sqrt(rightGain);
        
        // Apply to channels
        tempBuffer.applyGain(0, 0, tempBuffer.getNumSamples(), leftGain);
        tempBuffer.applyGain(1, 0, tempBuffer.getNumSamples(), rightGain);
    }
    
    // Add the processed audio to the destination buffer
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
    // Calculate samples per beat
    double samplesPerBeat = (60.0 / bpm) * sampleRate;
    
    // Calculate total samples needed for the loop
    loopLengthInSamples = static_cast<int>(samplesPerBeat * initialLoopLengthInBeats);
    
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
    // Convert pan value (-1 to +1) to gain coefficients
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
// Effect methods
void LoopTrack::enableEffect(EffectType effect, bool enable)
{
    effectsProcessor.enableEffect(effect, enable);
}

bool LoopTrack::isEffectEnabled(EffectType effect) const
{
    return effectsProcessor.isEffectEnabled(effect);
}

void LoopTrack::setEffectParameter(EffectType effect, int paramIndex, float value)
{
    effectsProcessor.setEffectParameter(effect, paramIndex, value);
}

float LoopTrack::getEffectParameter(EffectType effect, int paramIndex) const
{
    return effectsProcessor.getEffectParameter(effect, paramIndex);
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
    effectsProcessor.saveToXml(effectsXml);
    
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
        effectsProcessor.loadFromXml(effectsXml);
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