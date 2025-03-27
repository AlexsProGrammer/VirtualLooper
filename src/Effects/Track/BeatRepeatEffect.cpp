#include "BeatRepeatEffect.h"
#include <cmath>

namespace VirtualLoopStationTrackEffects
{

//==============================================================================
BeatRepeatEffect::BeatRepeatEffect(juce::AudioProcessorValueTreeState& apvts)
    : BaseEffect(apvts)
{
    // Get parameter pointers
    typeParam = processorState.getRawParameterValue("BeatRepeatType");
    lengthParam = processorState.getRawParameterValue("BeatRepeatLength");

    // Initialize values from parameters
    updateLocalValues();

    // Register listeners for parameter changes
    processorState.addParameterListener("BeatRepeatType", this);
    processorState.addParameterListener("BeatRepeatLength", this);

    // Log initialization
    juce::Logger::writeToLog("BeatRepeatEffect initialized");
}

BeatRepeatEffect::~BeatRepeatEffect()
{
    // Remove parameter listeners
    processorState.removeParameterListener("BeatRepeatType", this);
    processorState.removeParameterListener("BeatRepeatLength", this);

    // Clear pointers
    associatedTrack = nullptr;
}

//==============================================================================
void BeatRepeatEffect::prepareToPlay(double sampleRate, int samplesPerBlock, int numChannels)
{
    sampleRate_ = sampleRate;
    numChannels_ = numChannels;

    juce::Logger::writeToLog("BeatRepeatEffect::prepareToPlay - sampleRate: " + 
                        juce::String(sampleRate_) + ", channels: " + 
                        juce::String(numChannels_));

    // Calculate buffer size needed (max 4 seconds of audio)
    bufferSizeSamples_ = static_cast<int>(std::ceil(4.0 * sampleRate_));

    // Allocate audio buffer
    audioBuffer_.setSize(numChannels_, bufferSizeSamples_);
    audioBuffer_.clear();

    // Calculate tempo-dependent values
    calculateSamplesPerBeat();
    calculateRepeatLength();

    // Reset state
    reset();
}

void BeatRepeatEffect::reset()
{
    // Clear audio buffer
    audioBuffer_.clear();
    
    // Reset positions and counters
    currentBufferWritePosition_ = 0;
    currentRepeatReadPosition_ = 0;
    repeatCounter_ = 0;
    hostSampleCounter_ = 0;
    mixForward_ = true;
}

//==============================================================================
void BeatRepeatEffect::parameterChanged(const juce::String& parameterID, float newValue)
{
    juce::Logger::writeToLog("BeatRepeatEffect::parameterChanged - ID: " + parameterID + 
                        ", Value: " + juce::String(newValue));

    if (parameterID == "BeatRepeatType")
    {
        typeValue = static_cast<int>(newValue);
        juce::Logger::writeToLog("Beat Repeat Type changed to: " + typeValueStrings[typeValue]);
    }
    else if (parameterID == "BeatRepeatLength")
    {
        lengthValue = static_cast<int>(newValue);
        juce::Logger::writeToLog("Beat Repeat Length changed to: " + lengthValueStrings[lengthValue]);
        
        // Recalculate repeat length
        calculateRepeatLength();
        
        // Update the isRepeating_ flag based on length
        isRepeating_ = (lengthValue != 0); // 0 is "Thru"
    }
}

void BeatRepeatEffect::setParameterValue(int paramIndex, float normalizedValue)
{
    juce::Logger::writeToLog("BeatRepeatEffect::setParameterValue - Index: " +
                        juce::String(paramIndex) + ", Value: " + juce::String(normalizedValue));

    try {
        switch (paramIndex) {
            case 0: // Type parameter
                typeValue = static_cast<int>(normalizedValue * 3.0f); // 0-3 range for 4 modes
                juce::Logger::writeToLog("Type set to: " + typeValueStrings[typeValue]);
                break;
                
            case 1: // Length parameter
                lengthValue = static_cast<int>(normalizedValue * 5.0f); // 0-5 range for 6 options
                calculateRepeatLength();
                isRepeating_ = (lengthValue != 0); // 0 is "Thru"
                juce::Logger::writeToLog("Length set to: " + lengthValueStrings[lengthValue]);
                break;
                
            default:
                juce::Logger::writeToLog("WARNING: Unknown parameter index: " + juce::String(paramIndex));
                return;
        }
    } catch (std::exception& e) {
        juce::Logger::writeToLog("ERROR in setParameterValue: " + juce::String(e.what()));
    }
}

float BeatRepeatEffect::getParameterValue(int paramIndex) const
{
    switch (paramIndex) {
        case 0: // Type parameter
            return static_cast<float>(typeValue) / 3.0f; // Convert 0-3 to 0-1
            
        case 1: // Length parameter
            return static_cast<float>(lengthValue) / 5.0f; // Convert 0-5 to 0-1
            
        default:
            return 0.0f;
    }
}

//==============================================================================
int BeatRepeatEffect::wrapBufferIndex(int index) const
{
    // Handle wrap-around for circular buffer
    if (index < 0)
        index += bufferSizeSamples_;
    return index % bufferSizeSamples_;
}

void BeatRepeatEffect::updateLocalValues()
{
    // Update parameter values from APVTS atomics
    if (typeParam) {
        typeValue = static_cast<int>(*typeParam);
        juce::Logger::writeToLog("Initial Beat Repeat Type: " + typeValueStrings[typeValue]);
    }
    
    if (lengthParam) {
        lengthValue = static_cast<int>(*lengthParam);
        juce::Logger::writeToLog("Initial Beat Repeat Length: " + lengthValueStrings[lengthValue]);
    }
    
    // Update isRepeating_ flag based on length value
    isRepeating_ = (lengthValue != 0); // 0 is "Thru"
}

void BeatRepeatEffect::updateTempoAndRelated(juce::Optional<double> hostBpm)
{
    // Update tempo if provided
    if (hostBpm.hasValue() && *hostBpm > 0.0)
    {
        tempoBPM_ = *hostBpm;
    }
    
    // Recalculate derived values
    calculateSamplesPerBeat();
    calculateRepeatLength();
}

void BeatRepeatEffect::calculateSamplesPerBeat()
{
    // Calculate how many samples per beat at current tempo
    if (sampleRate_ > 0.0 && tempoBPM_ > 0.0)
    {
        samplesPerBeat_ = static_cast<int>((60.0 / tempoBPM_) * sampleRate_);
        juce::Logger::writeToLog("BeatRepeatEffect: Samples per beat = " + 
                            juce::String(samplesPerBeat_) + " at " + juce::String(tempoBPM_) + " BPM");
    }
    else
    {
        samplesPerBeat_ = static_cast<int>(sampleRate_ * 0.5); // Default to 0.5s if no tempo info
        juce::Logger::writeToLog("BeatRepeatEffect: No valid tempo, using default samples per beat = " + 
                            juce::String(samplesPerBeat_));
    }
}

void BeatRepeatEffect::calculateRepeatLength()
{
    // Skip calculation if we don't have valid tempo info
    if (samplesPerBeat_ <= 0)
    {
        repeatLengthInSamples_ = 0;
        isRepeating_ = false;
        return;
    }
    
    // Calculate repeat length based on note value
    double beatsPerRepeat = 0.0;
    
    switch (lengthValue)
    {
        case 0: // "Thru"
            beatsPerRepeat = 0.0; // No repeat
            break;
            
        case 1: // "1/2" - Half note
            beatsPerRepeat = 2.0; // Half note = 2 beats
            break;
            
        case 2: // "1/4" - Quarter note
            beatsPerRepeat = 1.0; // Quarter note = 1 beat
            break;
            
        case 3: // "1/8" - Eighth note
            beatsPerRepeat = 0.5; // Eighth note = 1/2 beat
            break;
            
        case 4: // "1/16" - Sixteenth note
            beatsPerRepeat = 0.25; // Sixteenth note = 1/4 beat
            break;
            
        case 5: // "1/32" - Thirty-second note
            beatsPerRepeat = 0.125; // 32nd note = 1/8 beat
            break;
    }
    
    // Calculate repeat length in samples
    repeatLengthInSamples_ = static_cast<int>(samplesPerBeat_ * beatsPerRepeat);
    
    // Determine if effect is active
    isRepeating_ = (lengthValue != 0 && repeatLengthInSamples_ > 0);
    
    // Reset the repeat counter to start fresh
    repeatCounter_ = 0;
    
    juce::Logger::writeToLog("BeatRepeatEffect: Repeat length = " + 
                        juce::String(repeatLengthInSamples_) + " samples, isRepeating = " + 
                        juce::String(isRepeating_ ? "true" : "false"));
}

juce::Optional<juce::AudioPlayHead::PositionInfo> BeatRepeatEffect::getPositionInfo() const
{
    // In a real implementation, this would get position info from the processor's playhead
    // For now, we rely on the setPlayheadPosition method being called externally
    return juce::Optional<juce::AudioPlayHead::PositionInfo>();
}

//==============================================================================
void BeatRepeatEffect::setAssociatedTrack(LoopTrack* track, int trackIndex)
{
    associatedTrack = track;
    currentTrackIndex = trackIndex;
    
    if (track != nullptr)
    {
        juce::Logger::writeToLog("BeatRepeatEffect associated with track " + juce::String(trackIndex));
    }
    else
    {
        juce::Logger::writeToLog("BeatRepeatEffect track association cleared");
    }
}

void BeatRepeatEffect::setPlayheadPosition(juce::int64 position)
{
    hostPlayheadPosition = position;
}

void BeatRepeatEffect::setTempo(double bpm)
{
    if (bpm > 0.0)
    {
        tempoBPM_ = bpm;
        updateTempoAndRelated();
    }
}

//==============================================================================
    // This effect operates directly on the track's play position rather than
    // processing audio buffers. See processTrack() method for the actual effect.

    // However, we still need to process any incoming audio buffer for monitoring
    // during recording, etc. This is a passthrough as the effect doesn't change
    // audio data directly.

void BeatRepeatEffect::processTrack()
{
    // Skip processing if the effect is disabled ("Thru") or no associated track
    if (lengthValue == 0 || !associatedTrack || !associatedTrack->isPlaying()) {
        return; // Pass through audio unchanged
    }

    juce::AudioBuffer<float>* loopBuffer = associatedTrack->getAudioBuffer();
    if (loopBuffer == nullptr)
        return;

    const int numSamples = loopBuffer->getNumSamples();
    const int loopLengthInSamples = associatedTrack->getLengthInSamples();

    // If we don't have a valid loop length, pass through
    if (loopLengthInSamples <= 0) {
        return;
    }

    // Calculate repeat length as a fraction of the total loop length
    double repeatFraction = 0.0;
    switch (lengthValue) {
        case 1: // "1/2" - half note or half the loop
            repeatFraction = 0.5;
            break;
        case 2: // "1/4" - quarter note or quarter of the loop
            repeatFraction = 0.25;
            break;
        case 3: // "1/8" - eighth note or eighth of the loop
            repeatFraction = 0.125;
            break;
        case 4: // "1/16" - sixteenth note or sixteenth of the loop
            repeatFraction = 0.0625;
            break;
        case 5: // "1/32" - thirty-second note or thirty-second of the loop
            repeatFraction = 0.03125;
            break;
        default: // "Thru" or invalid
            return; // No effect applied
    }

    // Calculate the repeat length in samples based on the whole loop
    int repeatSegmentLength = static_cast<int>(loopLengthInSamples * repeatFraction);

    // Get current playback position
    int currentPosition = associatedTrack->getCurrentPlayPosition();

    // Determine which segment of the loop we're currently in
    int segmentIndex = currentPosition / repeatSegmentLength;
    int segmentStartSample = segmentIndex * repeatSegmentLength;

    // Process based on repeat type
    switch (typeValue) {
        case 0: // "Forward" - normal playback of the segment
            for (int channel = 0; channel < loopBuffer->getNumChannels(); ++channel) {
                float* channelData = loopBuffer->getWritePointer(channel);

                for (int sample = 0; sample < repeatSegmentLength; ++sample) {
                    // Calculate read position within the segment, looping within segment bounds
                    int relativePos = (currentPosition + sample - segmentStartSample) % repeatSegmentLength;
                    int readPos = segmentStartSample + relativePos;

                    // Ensure read position is within loop bounds
                    readPos = readPos % loopLengthInSamples;

                    channelData[currentPosition + sample] = channelData[readPos];
                }
            }
            break;

        case 1: // "Reverse" - reverse playback of the segment
            for (int channel = 0; channel < loopBuffer->getNumChannels(); ++channel) {
                float* channelData = loopBuffer->getWritePointer(channel);

                for (int sample = 0; sample < repeatSegmentLength; ++sample) {
                    // Calculate read position within the segment, but in reverse
                    int relativePos = (currentPosition + sample - segmentStartSample) % repeatSegmentLength;
                    int readPos = segmentStartSample + (repeatSegmentLength - 1 - relativePos);

                    // Ensure read position is within loop bounds
                    readPos = readPos % loopLengthInSamples;

                    channelData[currentPosition + sample] = channelData[readPos];
                }
            }
            break;

        case 2: { // "Mix" - alternate between forward and reverse each repeat
            // Toggle forward/reverse for each segment
            bool forward = (segmentIndex % 2 == 0);

            for (int channel = 0; channel < loopBuffer->getNumChannels(); ++channel) {
                float* channelData = loopBuffer->getWritePointer(channel);

                for (int sample = 0; sample < repeatSegmentLength; ++sample) {
                    int relativePos = (currentPosition + sample - segmentStartSample) % repeatSegmentLength;
                    int readPos;

                    if (forward) {
                        readPos = segmentStartSample + relativePos;
                    } else {
                        readPos = segmentStartSample + (repeatSegmentLength - 1 - relativePos);
                    }

                    // Ensure read position is within loop bounds
                    readPos = readPos % loopLengthInSamples;

                    channelData[currentPosition + sample] = channelData[readPos];
                }
            }
            break;
        }
        case 3: // "Saw" - first 75% forward, last 25% reverse
            for (int channel = 0; channel < loopBuffer->getNumChannels(); ++channel) {
                float* channelData = loopBuffer->getWritePointer(channel);

                for (int sample = 0; sample < repeatSegmentLength; ++sample) {
                    int relativePos = (currentPosition + sample - segmentStartSample) % repeatSegmentLength;
                    int readPos;

                    // First 75% of segment plays forward
                    if (relativePos < (repeatSegmentLength * 0.75)) {
                        readPos = segmentStartSample + relativePos;
                    }
                    // Last 25% plays in reverse
                    else {
                        // Map from [75%..100%] to [100%..75%] for reverse section
                        float reverseProgress = (relativePos - repeatSegmentLength * 0.75f) / (repeatSegmentLength * 0.25f);
                        int reversePos = static_cast<int>((1.0f - reverseProgress) * repeatSegmentLength * 0.75f);
                        readPos = segmentStartSample + reversePos;
                    }

                    // Ensure read position is within loop bounds
                    readPos = readPos % loopLengthInSamples;

                    channelData[currentPosition + sample] = channelData[readPos];
                }
            }
            break;
    }

    // Log the beat repeat processing
    static int logCounter = 0;
    if (++logCounter % 100 == 0) {
        juce::Logger::writeToLog("BeatRepeat processing: type=" + typeValueStrings[typeValue] +
                               ", length=" + lengthValueStrings[lengthValue] +
                               ", segment=" + juce::String(segmentIndex) +
                               ", repeatLength=" + juce::String(repeatSegmentLength) +
                               ", loopLength=" + juce::String(loopLengthInSamples));
    }
}

//==============================================================================
void BeatRepeatEffect::processBlock(juce::AudioBuffer<float>& buffer)
{

    // Skip processing if the effect is disabled ("Thru") or no associated track
    if (lengthValue == 0 || !associatedTrack || !associatedTrack->isPlaying()) {
        return; // Pass through audio unchanged
    }
    
    const int numSamples = buffer.getNumSamples();
    const int loopLengthInSamples = associatedTrack->getLengthInSamples();
    
    // If we don't have a valid loop length, pass through
    if (loopLengthInSamples <= 0) {
        return;
    }
    
    // Calculate repeat length as a fraction of the total loop length
    double repeatFraction = 0.0;
    switch (lengthValue) {
        case 1: // "1/2" - half note or half the loop
            repeatFraction = 0.5;
            break;
        case 2: // "1/4" - quarter note or quarter of the loop
            repeatFraction = 0.25;
            break;
        case 3: // "1/8" - eighth note or eighth of the loop
            repeatFraction = 0.125;
            break;
        case 4: // "1/16" - sixteenth note or sixteenth of the loop
            repeatFraction = 0.0625;
            break;
        case 5: // "1/32" - thirty-second note or thirty-second of the loop
            repeatFraction = 0.03125;
            break;
        default: // "Thru" or invalid
            return; // No effect applied
    }
    
    // Calculate the repeat length in samples based on the whole loop
    int repeatSegmentLength = static_cast<int>(loopLengthInSamples * repeatFraction);
    
    // Get current playback position
    int currentPosition = associatedTrack->getCurrentPlayPosition();
    
    // Determine which segment of the loop we're currently in
    int segmentIndex = currentPosition / repeatSegmentLength;
    int segmentStartSample = segmentIndex * repeatSegmentLength;
    
    // Create a temporary buffer for repeated segment
    juce::AudioBuffer<float> repeatBuffer(buffer.getNumChannels(), numSamples);
    repeatBuffer.clear();
    
    // Get audio data from the track's buffer (if we had access to it)
    // For now, we'll use the associated track's getCurrentPlayPosition and getAudioData methods
    
    // Process based on repeat type
    switch (typeValue) {
        case 0: // "Forward" - normal playback of the segment
            for (int channel = 0; channel < buffer.getNumChannels(); ++channel) {
                float* outputData = buffer.getWritePointer(channel);
                
                for (int sample = 0; sample < numSamples; ++sample) {
                    // Calculate read position within the segment, looping within segment bounds
                    int relativePos = (currentPosition + sample - segmentStartSample) % repeatSegmentLength;
                    int readPos = segmentStartSample + relativePos;
                    
                    // Ensure read position is within loop bounds
                    readPos = readPos % loopLengthInSamples;
                    
                    // Here we would ideally read from the track's buffer
                    // But since we don't have direct access, leave the buffer unchanged
                    // outputData[sample] = trackBuffer[readPos];
                }
            }
            break;
            
        case 1: // "Reverse" - reverse playback of the segment
            for (int channel = 0; channel < buffer.getNumChannels(); ++channel) {
                float* outputData = buffer.getWritePointer(channel);
                
                for (int sample = 0; sample < numSamples; ++sample) {
                    // Calculate read position within the segment, but in reverse
                    int relativePos = (currentPosition + sample - segmentStartSample) % repeatSegmentLength;
                    int readPos = segmentStartSample + (repeatSegmentLength - 1 - relativePos);
                    
                    // Ensure read position is within loop bounds
                    readPos = readPos % loopLengthInSamples;
                    
                    // Here we would ideally read from the track's buffer
                    // But since we don't have direct access, leave the buffer unchanged
                    // outputData[sample] = trackBuffer[readPos];
                }
            }
            break;
            
        case 2: { // "Mix" - alternate between forward and reverse each repeat
            // Toggle forward/reverse for each segment
            bool forward = (segmentIndex % 2 == 0);
            
            for (int channel = 0; channel < buffer.getNumChannels(); ++channel) {
                float* outputData = buffer.getWritePointer(channel);
                
                for (int sample = 0; sample < numSamples; ++sample) {
                    int relativePos = (currentPosition + sample - segmentStartSample) % repeatSegmentLength;
                    int readPos;
                    
                    if (forward) {
                        readPos = segmentStartSample + relativePos;
                    } else {
                        readPos = segmentStartSample + (repeatSegmentLength - 1 - relativePos);
                    }
                    
                    // Ensure read position is within loop bounds
                    readPos = readPos % loopLengthInSamples;
                    
                    // Here we would ideally read from the track's buffer
                    // But since we don't have direct access, leave the buffer unchanged
                    // outputData[sample] = trackBuffer[readPos];
                }
            }
            break;
        }
        case 3: // "Saw" - first 75% forward, last 25% reverse
            for (int channel = 0; channel < buffer.getNumChannels(); ++channel) {
                float* outputData = buffer.getWritePointer(channel);
                
                for (int sample = 0; sample < numSamples; ++sample) {
                    int relativePos = (currentPosition + sample - segmentStartSample) % repeatSegmentLength;
                    int readPos;
                    
                    // First 75% of segment plays forward
                    if (relativePos < (repeatSegmentLength * 0.75)) {
                        readPos = segmentStartSample + relativePos;
                    } 
                    // Last 25% plays in reverse
                    else {
                        // Map from [75%..100%] to [100%..75%] for reverse section
                        float reverseProgress = (relativePos - repeatSegmentLength * 0.75f) / (repeatSegmentLength * 0.25f);
                        int reversePos = static_cast<int>((1.0f - reverseProgress) * repeatSegmentLength * 0.75f);
                        readPos = segmentStartSample + reversePos;
                    }
                    
                    // Ensure read position is within loop bounds
                    readPos = readPos % loopLengthInSamples;
                    
                    // Here we would ideally read from the track's buffer
                    // But since we don't have direct access, leave the buffer unchanged
                    // outputData[sample] = trackBuffer[readPos];
                }
            }
            break;
    }
    
    // Log the beat repeat processing
    static int logCounter = 0;
    if (++logCounter % 100 == 0) {
        juce::Logger::writeToLog("BeatRepeat processing: type=" + typeValueStrings[typeValue] + 
                               ", length=" + lengthValueStrings[lengthValue] + 
                               ", segment=" + juce::String(segmentIndex) + 
                               ", repeatLength=" + juce::String(repeatSegmentLength) +
                               ", loopLength=" + juce::String(loopLengthInSamples));
    }
}

} // namespace VirtualLoopStationTrackEffects