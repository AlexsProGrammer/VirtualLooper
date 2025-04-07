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
    // Make changes to effect state atomically
    if (parameterID == "BeatRepeatType")
    {
        // Thread-safe update of currentType_
        int newTypeValue = static_cast<int>(newValue);
        typeValue = juce::jlimit(0, 3, newTypeValue);
        currentType_ = static_cast<BeatRepeatType>(typeValue);
    }
    else if (parameterID == "BeatRepeatLength")
    {
        // Thread-safe update of currentLength_
        int newLengthValue = static_cast<int>(newValue);
        lengthValue = juce::jlimit(0, 5, newLengthValue);
        currentLength_ = static_cast<BeatRepeatLength>(lengthValue);
        
        // Calculate repeat length
        calculateRepeatLength();
        
        // Update flag
        isRepeating_ = (currentLength_ != Thru);
    }

    // Add this call to update the callback with new parameters
    processTrack();
}

void BeatRepeatEffect::setParameterValue(int paramIndex, float normalizedValue)
{
    juce::Logger::writeToLog("BeatRepeatEffect::setParameterValue - Index: " +
                        juce::String(paramIndex) + ", Value: " + juce::String(normalizedValue));

    try {
        switch (paramIndex) {
            case 0: // Type parameter
                typeValue = static_cast<int>(normalizedValue);
                currentType_ = static_cast<BeatRepeatType>(typeValue);
                juce::Logger::writeToLog("Type set to: " + typeValueStrings[typeValue]);
                break;
                
            case 1: // Length parameter
                lengthValue = static_cast<int>(normalizedValue);
                currentLength_ = static_cast<BeatRepeatLength>(lengthValue);
                calculateRepeatLength();
                isRepeating_ = (currentLength_ != Thru);
                juce::Logger::writeToLog("Length set to: " + lengthValueStrings[lengthValue]);
                juce::Logger::writeToLog("BeatRepeat: Repeat length = " + juce::String(repeatLengthInSamples_) + 
                                     " samples, isRepeating = " + juce::String(isRepeating_ ? "true" : "false"));
                break;
                
            default:
                juce::Logger::writeToLog("WARNING: Unknown parameter index: " + juce::String(paramIndex));
                return;
        }

        // Add this call to update the callback
        processTrack();
    } catch (std::exception& e) {
        juce::Logger::writeToLog("ERROR in setParameterValue: " + juce::String(e.what()));
    }
}

float BeatRepeatEffect::getParameterValue(int paramIndex) const
{
    switch (paramIndex) {
        case 0: // Type parameter
            return static_cast<float>(typeValue);
            
        case 1: // Length parameter
            return static_cast<float>(lengthValue);
            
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
        currentType_ = static_cast<BeatRepeatType>(typeValue);
        juce::Logger::writeToLog("Initial Beat Repeat Type: " + typeValueStrings[typeValue]);
    }
    
    if (lengthParam) {
        lengthValue = static_cast<int>(*lengthParam);
        currentLength_ = static_cast<BeatRepeatLength>(lengthValue);
        juce::Logger::writeToLog("Initial Beat Repeat Length: " + lengthValueStrings[lengthValue]);
    }
    
    // Update isRepeating_ flag based on length value
    isRepeating_ = (currentLength_ != Thru);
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
    
    switch (currentLength_)
    {
        case BeatRepeatLength::Thru:
            beatsPerRepeat = 0.0; // No repeat
            break;
            
        case BeatRepeatLength::Half:
            beatsPerRepeat = 2.0; // Half note = 2 beats
            break;
            
        case BeatRepeatLength::Quarter:
            beatsPerRepeat = 1.0; // Quarter note = 1 beat
            break;
            
        case BeatRepeatLength::Eighth:
            beatsPerRepeat = 0.5; // Eighth note = 1/2 beat
            break;
            
        case BeatRepeatLength::Sixteenth:
            beatsPerRepeat = 0.25; // Sixteenth note = 1/4 beat
            break;
            
        case BeatRepeatLength::ThirtySecond:
            beatsPerRepeat = 0.125; // 32nd note = 1/8 beat
            break;
    }
    
    // Calculate repeat length in samples
    repeatLengthInSamples_ = static_cast<int>(samplesPerBeat_ * beatsPerRepeat);
    
    // Determine if effect is active
    isRepeating_ = (currentLength_ != Thru && repeatLengthInSamples_ > 0);
    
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
void BeatRepeatEffect::processTrack()
{
    if (!associatedTrack || !associatedTrack->isPlaying())
    {
        juce::Logger::writeToLog("BeatRepeatEffect: No track associated or track not playing");
        return;
    }

    // Always clear any existing callback first to avoid double processing
    associatedTrack->clearProcessingCallback();

    // Don't set callback if disabled
    if (currentLength_ == Thru)
    {
        juce::Logger::writeToLog("BeatRepeatEffect: Effect is set to Thru, not applying");
        return;
    }

    // Log the current settings for debugging
    juce::Logger::writeToLog("BeatRepeatEffect: Setting up callback with type=" + 
                         typeValueStrings[typeValue] + ", length=" + lengthValueStrings[lengthValue]);

    // Capture local copies of parameters to avoid thread issues
    const BeatRepeatType localType = currentType_;
    const BeatRepeatLength localLength = currentLength_;
    
    // Set the callback with extra safety checks
    associatedTrack->setProcessingCallback(
        [localType, localLength](juce::AudioBuffer<float>& buffer, int playPosition, int loopLength) {
            // Validate inputs
            if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() <= 0 || loopLength <= 0)
            {
                juce::Logger::writeToLog("BeatRepeatEffect: Invalid buffer or loop length");
                return;
            }

            // Calculate segment size with safety limits
            float fraction = 1.0f;
            switch (localLength) {
                case BeatRepeatLength::Half:        fraction = 0.5f;   break;
                case BeatRepeatLength::Quarter:     fraction = 0.25f;  break;
                case BeatRepeatLength::Eighth:      fraction = 0.125f; break;
                case BeatRepeatLength::Sixteenth:   fraction = 0.0625f; break;
                case BeatRepeatLength::ThirtySecond: fraction = 0.03125f; break;
                default: return; // Thru - do nothing
            }
            
            // IMPORTANT: Calculate repeat length with STRICT bounds checking
            int segmentLength = static_cast<int>(loopLength * fraction);
            
            // Ensure we have a valid segment length
            if (segmentLength <= 0) {
                juce::Logger::writeToLog("BeatRepeatEffect: Invalid segment length calculated");
                return;
            }
            
            // Calculate which segment we're in
            int segmentIndex = 0;
            if (segmentLength > 0) { // Avoid division by zero
                segmentIndex = playPosition / segmentLength;
            }
            
            // Ensure segment index is valid
            if (segmentIndex < 0) {
                segmentIndex = 0;
            }
            
            // Get the source segment to repeat
            int segmentStart = segmentIndex * segmentLength;
            
            // CRITICAL FIX: Ensure segment doesn't go beyond the loop
            if (segmentStart >= loopLength) {
                // We've gone beyond the loop length - this should never happen
                juce::Logger::writeToLog("BeatRepeatEffect: Segment start beyond loop length: " +
                                     juce::String(segmentStart) + " vs " + juce::String(loopLength));
                return;
            }
            
            // Calculate how much of the segment we can actually use
            int validSegmentLength = juce::jmin(segmentLength, loopLength - segmentStart);
            
            // Don't proceed if we can't get a valid segment
            if (validSegmentLength <= 0) {
                juce::Logger::writeToLog("BeatRepeatEffect: Invalid segment length: " + 
                                     juce::String(validSegmentLength));
                return;
            }
            
            // Copy the selected segment to a temporary buffer with strict size control
            juce::AudioBuffer<float> segmentBuffer(buffer.getNumChannels(), validSegmentLength);
            segmentBuffer.clear();
            
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch) {
                const float* src = buffer.getReadPointer(ch);
                float* dst = segmentBuffer.getWritePointer(ch);
                
                // Safely copy only the valid segment data
                for (int i = 0; i < validSegmentLength; ++i) {
                    int readPos = segmentStart + i;
                    if (readPos >= 0 && readPos < loopLength) { // Extra safety check
                        dst[i] = src[readPos];
                    }
                }
            }
            
            // Now we apply the segment to all OTHER segments in the loop
            // Calculate how many complete segments fit in the loop
            int numSegments = loopLength / segmentLength;
            if (numSegments * segmentLength < loopLength) numSegments++; // Include partial segment at end
            
            for (int seg = 0; seg < numSegments; ++seg) {
                // Skip the current segment - we want to keep it intact
                if (seg == segmentIndex) continue;
                
                int targetSegmentStart = seg * segmentLength;
                
                // Check if we've gone beyond the buffer
                if (targetSegmentStart >= loopLength) continue;
                
                // Determine how much we can write to this segment
                int samplesToWrite = juce::jmin(segmentLength, loopLength - targetSegmentStart);
                
                // Apply the effect to each channel
                for (int ch = 0; ch < buffer.getNumChannels(); ++ch) {
                    float* writeData = buffer.getWritePointer(ch);
                    const float* sourceData = segmentBuffer.getReadPointer(ch);
                    
                    // Apply the effect based on type
                    switch (localType) {
                        case BeatRepeatType::Forward:
                            // Write forward direction
                            for (int i = 0; i < samplesToWrite; ++i) {
                                int writePos = targetSegmentStart + i;
                                // Ensure we're not writing beyond buffer
                                if (writePos >= 0 && writePos < loopLength) {
                                    // Use modulo to handle the case where validSegmentLength < samplesToWrite
                                    int readPos = i % validSegmentLength;
                                    writeData[writePos] = sourceData[readPos];
                                }
                            }
                            break;
                            
                        case BeatRepeatType::Reverse:
                            // Write reverse direction
                            for (int i = 0; i < samplesToWrite; ++i) {
                                int writePos = targetSegmentStart + i;
                                // Ensure we're not writing beyond buffer
                                if (writePos >= 0 && writePos < loopLength) {
                                    // Calculate reverse read position with safety
                                    int readPos = validSegmentLength - 1 - (i % validSegmentLength);
                                    // Extra safety check to ensure readPos is valid
                                    if (readPos >= 0 && readPos < validSegmentLength) {
                                        writeData[writePos] = sourceData[readPos];
                                    }
                                }
                            }
                            break;
                            
                        case BeatRepeatType::Mix:
                            // Alternate between forward and reverse
                            {
                                bool forward = (seg % 2 == 0);
                                for (int i = 0; i < samplesToWrite; ++i) {
                                    int writePos = targetSegmentStart + i;
                                    if (writePos >= 0 && writePos < loopLength) {
                                        int readPos;
                                        if (forward) {
                                            readPos = i % validSegmentLength;
                                        } else {
                                            readPos = validSegmentLength - 1 - (i % validSegmentLength);
                                        }
                                        
                                        // Safety check on readPos
                                        if (readPos >= 0 && readPos < validSegmentLength) {
                                            writeData[writePos] = sourceData[readPos];
                                        }
                                    }
                                }
                            }
                            break;
                            
                        case BeatRepeatType::Saw:
                            // First 75% forward, last 25% backward
                            {
                                int forwardPart = static_cast<int>(samplesToWrite * 0.75f);
                                for (int i = 0; i < samplesToWrite; ++i) {
                                    int writePos = targetSegmentStart + i;
                                    if (writePos >= 0 && writePos < loopLength) {
                                        int readPos;
                                        if (i < forwardPart) {
                                            // Forward part (first 75%)
                                            readPos = (i * validSegmentLength) / forwardPart;
                                        } else {
                                            // Reverse part (last 25%)
                                            float reversePhase = static_cast<float>(i - forwardPart) / 
                                                                (samplesToWrite - forwardPart);
                                            readPos = validSegmentLength - 1 - 
                                                     static_cast<int>(reversePhase * validSegmentLength);
                                        }
                                        
                                        // Safety check on readPos
                                        readPos = juce::jlimit(0, validSegmentLength - 1, readPos);
                                        writeData[writePos] = sourceData[readPos];
                                    }
                                }
                            }
                            break;
                    }
                }
            }
        }
    );
    
    juce::Logger::writeToLog("BeatRepeatEffect: Callback set successfully");
}

// Make each repeat mode function safer:
// void BeatRepeatEffect::applyForwardRepeat(juce::AudioBuffer<float>& buffer, int segmentIndex, 
//                                         int segmentStartSample, int repeatSegmentLength, int loopLengthInSamples)
// {
//     // Add stricter validation
//     if (buffer.getNumChannels() == 0 || buffer.getNumSamples() == 0 || 
//         repeatSegmentLength <= 0 || loopLengthInSamples <= 0) {
//         juce::Logger::writeToLog("BeatRepeatEffect: Invalid parameters in applyForwardRepeat");
//         return;
//     }

//     // Additional safety check for reasonable values
//     if (repeatSegmentLength > 1000000 || loopLengthInSamples > 10000000) {
//         juce::Logger::writeToLog("BeatRepeatEffect: Segment or loop length too large: " + 
//                               juce::String(repeatSegmentLength) + ", " + juce::String(loopLengthInSamples));
//         return;
//     }

//     // Log parameters for debugging
//     juce::Logger::writeToLog("BeatRepeat Forward: segmentIndex=" + juce::String(segmentIndex) + 
//                           ", segmentStart=" + juce::String(segmentStartSample) + 
//                           ", repeatLen=" + juce::String(repeatSegmentLength) + 
//                           ", loopLen=" + juce::String(loopLengthInSamples));

//     // Apply forward repeat effect for all channels
//     for (int channel = 0; channel < buffer.getNumChannels(); ++channel) {
//         float* channelData = buffer.getWritePointer(channel);
        
//         // First, create a temporary copy of the segment data with additional safety checks
//         int safeLengthToUse = juce::jmin(repeatSegmentLength, loopLengthInSamples - segmentStartSample);
        
//         // Extra safety measure - cap to a reasonable maximum size
//         safeLengthToUse = juce::jmin(safeLengthToUse, 1000000);
        
//         if (safeLengthToUse <= 0) {
//             juce::Logger::writeToLog("BeatRepeatEffect: Invalid safe length: " + juce::String(safeLengthToUse));
//             continue; // Skip this channel
//         }

//         // Use stack array for small segments, heap for larger ones
//         const int STACK_BUFFER_SIZE = 1024; // Use stack for segments up to 1024 samples
//         float stackBuffer[STACK_BUFFER_SIZE];
//         std::unique_ptr<float[]> heapBuffer;
//         float* segmentData;
        
//         if (safeLengthToUse <= STACK_BUFFER_SIZE) {
//             // Use stack memory for small segments (more efficient)
//             segmentData = stackBuffer;
//             std::memset(segmentData, 0, safeLengthToUse * sizeof(float));
//         } else {
//             // Use heap for larger segments
//             try {
//                 heapBuffer = std::make_unique<float[]>(safeLengthToUse);
//                 segmentData = heapBuffer.get();
//                 std::memset(segmentData, 0, safeLengthToUse * sizeof(float));
//             }
//             catch (std::bad_alloc&) {
//                 juce::Logger::writeToLog("BeatRepeatEffect: Memory allocation failed for segment data");
//                 continue; // Skip this channel
//             }
//         }
        
//         // Safely copy segment data with range checking
//         for (int i = 0; i < safeLengthToUse; ++i) {
//             int pos = segmentStartSample + i;
//             if (pos >= 0 && pos < loopLengthInSamples) {
//                 segmentData[i] = channelData[pos];
//             }
//         }
        
//         // Now repeat this segment throughout the rest of the loop buffer - safely
//         for (int nextSegmentIdx = 0; nextSegmentIdx * safeLengthToUse < loopLengthInSamples; ++nextSegmentIdx) {
//             // Skip the original segment to avoid copying it over itself
//             if (nextSegmentIdx == segmentIndex) continue;
            
//             int nextSegmentStart = nextSegmentIdx * safeLengthToUse;
//             if (nextSegmentStart >= loopLengthInSamples) break; // Safety check
            
//             int samplesToWrite = juce::jmin(safeLengthToUse, loopLengthInSamples - nextSegmentStart);
//             if (samplesToWrite <= 0) break; // Another safety check
            
//             for (int i = 0; i < samplesToWrite; ++i) {
//                 int writePos = nextSegmentStart + i;
//                 if (writePos >= 0 && writePos < loopLengthInSamples) { // Enhanced range check
//                     channelData[writePos] = segmentData[i % safeLengthToUse];
//                 }
//             }
//         }
        
//         // The unique_ptr or stack buffer will be automatically cleaned up when we exit this scope
//     }
// }

// void BeatRepeatEffect::applyReverseRepeat(juce::AudioBuffer<float>& buffer, int segmentIndex, 
//                                         int segmentStartSample, int repeatSegmentLength, int loopLengthInSamples)
// {
//     // Add stricter validation
//     if (buffer.getNumChannels() == 0 || buffer.getNumSamples() == 0 || 
//         repeatSegmentLength <= 0 || loopLengthInSamples <= 0) {
//         juce::Logger::writeToLog("BeatRepeatEffect: Invalid parameters in applyReverseRepeat");
//         return;
//     }

//     // Additional safety check for reasonable values
//     if (repeatSegmentLength > 1000000 || loopLengthInSamples > 10000000) {
//         juce::Logger::writeToLog("BeatRepeatEffect: Segment or loop length too large: " + 
//                               juce::String(repeatSegmentLength) + ", " + juce::String(loopLengthInSamples));
//         return;
//     }

//     // Log parameters for debugging
//     juce::Logger::writeToLog("BeatRepeat Reverse: segmentIndex=" + juce::String(segmentIndex) + 
//                           ", segmentStart=" + juce::String(segmentStartSample) + 
//                           ", repeatLen=" + juce::String(repeatSegmentLength) + 
//                           ", loopLen=" + juce::String(loopLengthInSamples));

//     // Apply reverse repeat effect for all channels
//     for (int channel = 0; channel < buffer.getNumChannels(); ++channel) {
//         float* channelData = buffer.getWritePointer(channel);
        
//         // First, create a temporary copy of the segment data with safety checks
//         int safeLengthToUse = juce::jmin(repeatSegmentLength, loopLengthInSamples - segmentStartSample);
        
//         // Extra safety measure - cap to a reasonable maximum size
//         safeLengthToUse = juce::jmin(safeLengthToUse, 1000000);
        
//         if (safeLengthToUse <= 0) {
//             juce::Logger::writeToLog("BeatRepeatEffect: Invalid safe length: " + juce::String(safeLengthToUse));
//             continue; // Skip this channel
//         }

//         // Use stack array for small segments, heap for larger ones
//         const int STACK_BUFFER_SIZE = 1024; // Use stack for segments up to 1024 samples
//         float stackBuffer[STACK_BUFFER_SIZE];
//         std::unique_ptr<float[]> heapBuffer;
//         float* segmentData;
        
//         if (safeLengthToUse <= STACK_BUFFER_SIZE) {
//             // Use stack memory for small segments (more efficient)
//             segmentData = stackBuffer;
//             std::memset(segmentData, 0, safeLengthToUse * sizeof(float));
//         } else {
//             // Use heap for larger segments
//             try {
//                 heapBuffer = std::make_unique<float[]>(safeLengthToUse);
//                 segmentData = heapBuffer.get();
//                 std::memset(segmentData, 0, safeLengthToUse * sizeof(float));
//             }
//             catch (std::bad_alloc&) {
//                 juce::Logger::writeToLog("BeatRepeatEffect: Memory allocation failed for segment data");
//                 continue; // Skip this channel
//             }
//         }
        
//         // Safely copy segment data with range checking
//         for (int i = 0; i < safeLengthToUse; ++i) {
//             int pos = segmentStartSample + i;
//             if (pos >= 0 && pos < loopLengthInSamples) {
//                 segmentData[i] = channelData[pos];
//             }
//         }
        
//         // Apply the reversed segment throughout the buffer
//         for (int nextSegmentIdx = 0; nextSegmentIdx * safeLengthToUse < loopLengthInSamples; ++nextSegmentIdx) {
//             int nextSegmentStart = nextSegmentIdx * safeLengthToUse;
//             if (nextSegmentStart >= loopLengthInSamples) break;
            
//             int samplesToWrite = juce::jmin(safeLengthToUse, loopLengthInSamples - nextSegmentStart);
//             if (samplesToWrite <= 0) break;
            
//             for (int i = 0; i < samplesToWrite; ++i) {
//                 int writePos = nextSegmentStart + i;
//                 if (writePos >= 0 && writePos < loopLengthInSamples) {
//                     // Reverse playback logic
//                     int readPos = safeLengthToUse - 1 - (i % safeLengthToUse);
//                     channelData[writePos] = segmentData[readPos];
//                 }
//             }
//         }
        
//         // The unique_ptr or stack buffer will be automatically cleaned up when we exit this scope
//     }
// }

// void BeatRepeatEffect::applyMixRepeat(juce::AudioBuffer<float>& buffer, int segmentIndex, 
//                                     int segmentStartSample, int repeatSegmentLength, int loopLengthInSamples)
// {
//     // Add stricter validation
//     if (buffer.getNumChannels() == 0 || buffer.getNumSamples() == 0 || 
//         repeatSegmentLength <= 0 || loopLengthInSamples <= 0) {
//         juce::Logger::writeToLog("BeatRepeatEffect: Invalid parameters in applyMixRepeat");
//         return;
//     }

//     // Additional safety check for reasonable values
//     if (repeatSegmentLength > 1000000 || loopLengthInSamples > 10000000) {
//         juce::Logger::writeToLog("BeatRepeatEffect: Segment or loop length too large: " + 
//                               juce::String(repeatSegmentLength) + ", " + juce::String(loopLengthInSamples));
//         return;
//     }

//     // Log parameters for debugging
//     juce::Logger::writeToLog("BeatRepeat Mix: segmentIndex=" + juce::String(segmentIndex) + 
//                           ", segmentStart=" + juce::String(segmentStartSample) + 
//                           ", repeatLen=" + juce::String(repeatSegmentLength) + 
//                           ", loopLen=" + juce::String(loopLengthInSamples));

//     // Apply mix repeat effect for all channels
//     for (int channel = 0; channel < buffer.getNumChannels(); ++channel) {
//         float* channelData = buffer.getWritePointer(channel);
        
//         // First, create a temporary copy of the segment data with safety checks
//         int safeLengthToUse = juce::jmin(repeatSegmentLength, loopLengthInSamples - segmentStartSample);
        
//         // Extra safety measure - cap to a reasonable maximum size
//         safeLengthToUse = juce::jmin(safeLengthToUse, 1000000);
        
//         if (safeLengthToUse <= 0) {
//             juce::Logger::writeToLog("BeatRepeatEffect: Invalid safe length: " + juce::String(safeLengthToUse));
//             continue; // Skip this channel
//         }

//         // Use stack array for small segments, heap for larger ones
//         const int STACK_BUFFER_SIZE = 1024; // Use stack for segments up to 1024 samples
//         float stackBuffer[STACK_BUFFER_SIZE];
//         std::unique_ptr<float[]> heapBuffer;
//         float* segmentData;
        
//         if (safeLengthToUse <= STACK_BUFFER_SIZE) {
//             // Use stack memory for small segments (more efficient)
//             segmentData = stackBuffer;
//             std::memset(segmentData, 0, safeLengthToUse * sizeof(float));
//         } else {
//             // Use heap for larger segments
//             try {
//                 heapBuffer = std::make_unique<float[]>(safeLengthToUse);
//                 segmentData = heapBuffer.get();
//                 std::memset(segmentData, 0, safeLengthToUse * sizeof(float));
//             }
//             catch (std::bad_alloc&) {
//                 juce::Logger::writeToLog("BeatRepeatEffect: Memory allocation failed for segment data");
//                 continue; // Skip this channel
//             }
//         }
        
//         // Safely copy segment data with range checking
//         for (int i = 0; i < safeLengthToUse; ++i) {
//             int pos = segmentStartSample + i;
//             if (pos >= 0 && pos < loopLengthInSamples) {
//                 segmentData[i] = channelData[pos];
//             }
//         }
        
//         // Apply alternating forward/reverse segments
//         for (int nextSegmentIdx = 0; nextSegmentIdx * safeLengthToUse < loopLengthInSamples; ++nextSegmentIdx) {
//             int nextSegmentStart = nextSegmentIdx * safeLengthToUse;
//             if (nextSegmentStart >= loopLengthInSamples) break;
            
//             int samplesToWrite = juce::jmin(safeLengthToUse, loopLengthInSamples - nextSegmentStart);
//             if (samplesToWrite <= 0) break;
            
//             bool forward = (nextSegmentIdx % 2 == 0);
            
//             for (int i = 0; i < samplesToWrite; ++i) {
//                 int writePos = nextSegmentStart + i;
//                 if (writePos >= 0 && writePos < loopLengthInSamples) {
//                     int readPos = forward ? (i % safeLengthToUse) : 
//                                          (safeLengthToUse - 1 - (i % safeLengthToUse));
//                     readPos = juce::jlimit(0, safeLengthToUse - 1, readPos); // Ensure read position is within bounds
//                     channelData[writePos] = segmentData[readPos];
//                 }
//             }
//         }
        
//         // The unique_ptr or stack buffer will be automatically cleaned up when we exit this scope
//     }
// }

// void BeatRepeatEffect::applySawRepeat(juce::AudioBuffer<float>& buffer, int segmentIndex, 
//                                     int segmentStartSample, int repeatSegmentLength, int loopLengthInSamples)
// {
//     // Add stricter validation
//     if (buffer.getNumChannels() == 0 || buffer.getNumSamples() == 0 || 
//         repeatSegmentLength <= 0 || loopLengthInSamples <= 0) {
//         juce::Logger::writeToLog("BeatRepeatEffect: Invalid parameters in applySawRepeat");
//         return;
//     }

//     // Additional safety check for reasonable values
//     if (repeatSegmentLength > 1000000 || loopLengthInSamples > 10000000) {
//         juce::Logger::writeToLog("BeatRepeatEffect: Segment or loop length too large: " + 
//                               juce::String(repeatSegmentLength) + ", " + juce::String(loopLengthInSamples));
//         return;
//     }

//     // Log parameters for debugging
//     juce::Logger::writeToLog("BeatRepeat Saw: segmentIndex=" + juce::String(segmentIndex) + 
//                           ", segmentStart=" + juce::String(segmentStartSample) + 
//                           ", repeatLen=" + juce::String(repeatSegmentLength) + 
//                           ", loopLen=" + juce::String(loopLengthInSamples));

//     // Apply saw repeat effect for all channels
//     for (int channel = 0; channel < buffer.getNumChannels(); ++channel) {
//         float* channelData = buffer.getWritePointer(channel);
        
//         // First, create a temporary copy of the segment data with safety checks
//         int safeLengthToUse = juce::jmin(repeatSegmentLength, loopLengthInSamples - segmentStartSample);
        
//         // Extra safety measure - cap to a reasonable maximum size
//         safeLengthToUse = juce::jmin(safeLengthToUse, 1000000);
        
//         if (safeLengthToUse <= 0) {
//             juce::Logger::writeToLog("BeatRepeatEffect: Invalid safe length: " + juce::String(safeLengthToUse));
//             continue; // Skip this channel
//         }

//         // Use stack array for small segments, heap for larger ones
//         const int STACK_BUFFER_SIZE = 1024; // Use stack for segments up to 1024 samples
//         float stackBuffer[STACK_BUFFER_SIZE];
//         std::unique_ptr<float[]> heapBuffer;
//         float* segmentData;
        
//         if (safeLengthToUse <= STACK_BUFFER_SIZE) {
//             // Use stack memory for small segments (more efficient)
//             segmentData = stackBuffer;
//             std::memset(segmentData, 0, safeLengthToUse * sizeof(float));
//         } else {
//             // Use heap for larger segments
//             try {
//                 heapBuffer = std::make_unique<float[]>(safeLengthToUse);
//                 segmentData = heapBuffer.get();
//                 std::memset(segmentData, 0, safeLengthToUse * sizeof(float));
//             }
//             catch (std::bad_alloc&) {
//                 juce::Logger::writeToLog("BeatRepeatEffect: Memory allocation failed for segment data");
//                 continue; // Skip this channel
//             }
//         }
        
//         // Safely copy segment data with range checking
//         for (int i = 0; i < safeLengthToUse; ++i) {
//             int pos = segmentStartSample + i;
//             if (pos >= 0 && pos < loopLengthInSamples) {
//                 segmentData[i] = channelData[pos];
//             }
//         }
        
//         // Calculate the 75% point for saw pattern
//         const int forward75Point = static_cast<int>(safeLengthToUse * 0.75);
        
//         // Apply the saw pattern safely
//         for (int nextSegmentIdx = 0; nextSegmentIdx * safeLengthToUse < loopLengthInSamples; ++nextSegmentIdx) {
//             int nextSegmentStart = nextSegmentIdx * safeLengthToUse;
//             if (nextSegmentStart >= loopLengthInSamples) break;
            
//             int samplesToWrite = juce::jmin(safeLengthToUse, loopLengthInSamples - nextSegmentStart);
//             if (samplesToWrite <= 0) break;
            
//             for (int i = 0; i < samplesToWrite; ++i) {
//                 int writePos = nextSegmentStart + i;
//                 if (writePos >= 0 && writePos < loopLengthInSamples) {
//                     int readPos;
//                     if (i < forward75Point) {
//                         readPos = i % safeLengthToUse;
//                     } else {
//                         float reverseProgress = static_cast<float>(i - forward75Point) / 
//                                              juce::jmax(1.0f, static_cast<float>(safeLengthToUse - forward75Point));
//                         readPos = forward75Point - static_cast<int>(reverseProgress * forward75Point);
//                         readPos = juce::jlimit(0, safeLengthToUse - 1, readPos);
//                     }
//                     channelData[writePos] = segmentData[readPos];
//                 }
//             }
//         }
        
//         // The unique_ptr or stack buffer will be automatically cleaned up when we exit this scope
//     }
// }

//==============================================================================
void BeatRepeatEffect::processBlock(juce::AudioBuffer<float>& buffer)
{
    // This is a track-specific effect that primarily works through processTrack(),
    // which directly manipulates the track's buffer. The processBlock method
    // is mainly used for monitoring or preview purposes.
    
    if (!isRepeating_ || currentLength_ == Thru || !associatedTrack || !associatedTrack->isPlaying()) {
        return;  // Pass through audio unchanged
    }
    
    // For real-time monitoring/preview, we could implement a version of the effect here,
    // but for now we'll just pass the audio through since the actual effect happens in processTrack.
}

} // namespace VirtualLoopStationTrackEffects