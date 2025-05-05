#include "BeatRepeatEffect.h"
#include <cmath>
#include <limits>

namespace VirtualLoopStationTrackEffects
{

//==============================================================================
BeatRepeatEffect::BeatRepeatEffect(juce::AudioProcessorValueTreeState& apvts)
    : BaseEffect(apvts)
{
    typeParam = processorState.getRawParameterValue("TrackBeatRepeatType");
    lengthParam = processorState.getRawParameterValue("TrackBeatRepeatLength");

    processorState.addParameterListener("TrackBeatRepeatType", this);
    processorState.addParameterListener("TrackBeatRepeatLength", this);

    updateLocalValues();
    previousLength_ = currentLength_; // Initialize previous length
    activeRepeatLengthInSamples_ = 0; // Initialize active length
}

BeatRepeatEffect::~BeatRepeatEffect()
{
    processorState.removeParameterListener("TrackBeatRepeatType", this);
    processorState.removeParameterListener("TrackBeatRepeatLength", this);
}

//==============================================================================
void BeatRepeatEffect::prepareToPlay(double sampleRate, int /*samplesPerBlock*/, int numChannels)
{
    sampleRate_ = sampleRate;
    numChannels_ = numChannels;

    // Initial buffer size - will be resized in updateTempo if needed
    int initialBufferSize = static_cast<int>(sampleRate_ * 10.0); // Default 10 seconds
    if (initialBufferSize <= 0) initialBufferSize = 44100 * 10; // Fallback size
    effectBufferSize_ = initialBufferSize;

    effectBuffer_.setSize(numChannels_, effectBufferSize_, false, true, true);
    effectBuffer_.clear();

    juce::Logger::writeToLog("BeatRepeatEffect::prepareToPlay - Rate: " + juce::String(sampleRate_) +
                             ", Channels: " + juce::String(numChannels_) +
                             ", Initial BufferSize: " + juce::String(effectBufferSize_));

    reset();
    // Tempo/length related things will be set by updateTempo
}

void BeatRepeatEffect::reset()
{
    writePos_ = 0;
    readPos_ = 0;
    repeatStartPos_ = 0;
    needsToSnap_ = false;
    blockCount_ = 0;
    activeRepeatLengthInSamples_ = 0; // Reset active length on full reset
    if (effectBuffer_.getNumSamples() > 0) {
        effectBuffer_.clear();
    }
}

//==============================================================================
void BeatRepeatEffect::updateTempo(double bpm, double sampleRate, int loopLength)
{
    // Basic validation
    if (bpm <= 0 || sampleRate <= 0) {
         juce::Logger::writeToLog("BeatRepeatEffect::updateTempo WARNING: Invalid BPM/Rate. Ignoring.");
         return;
    }

    juce::Logger::writeToLog("BeatRepeatEffect::updateTempo - Received: BPM=" + juce::String(bpm) +
                             ", Rate=" + juce::String(sampleRate) +
                             ", LoopLen=" + juce::String(loopLength));

    bool tempoChanged = false;
    if (std::abs(sampleRate - sampleRate_) > 0.01) {
        sampleRate_ = sampleRate;
        tempoChanged = true;
    }
    if (std::abs(bpm - tempoBPM_) > 0.01) {
        tempoBPM_ = bpm;
        tempoChanged = true;
    }

    // Store loop length
    loopLengthInSamples_ = loopLength;

    // Resize effect buffer if loop length is known and larger than current buffer
    // Add some headroom (e.g., 1.1x)
    int requiredBufferSize = static_cast<int>(loopLengthInSamples_ * 1.1);
    if (loopLengthInSamples_ > 0 && requiredBufferSize > effectBufferSize_) {
        juce::Logger::writeToLog("BeatRepeatEffect::updateTempo - Resizing effect buffer from " +
                                 juce::String(effectBufferSize_) + " to " + juce::String(requiredBufferSize));
        effectBufferSize_ = requiredBufferSize;
        effectBuffer_.setSize(numChannels_, effectBufferSize_, true, true, true); // Keep existing content if possible
        // Reset pointers after resize might be safer, although resizing should handle it
        // writePos_ = wrapBufferIndex(writePos_, effectBufferSize_);
        // readPos_ = wrapBufferIndex(readPos_, effectBufferSize_);
        // repeatStartPos_ = wrapBufferIndex(repeatStartPos_, effectBufferSize_);
    } else if (loopLengthInSamples_ <= 0 && effectBufferSize_ < static_cast<int>(sampleRate_ * 10.0)) {
        // If loop length becomes unknown, ensure buffer is at least default size
        effectBufferSize_ = static_cast<int>(sampleRate_ * 10.0);
        effectBuffer_.setSize(numChannels_, effectBufferSize_, true, true, true);
    }


    if (tempoChanged) {
        // Recalculate samples per beat
        samplesPerBeat_ = static_cast<int>(juce::roundToInt((60.0 / tempoBPM_) * sampleRate_));
        juce::Logger::writeToLog("BeatRepeatEffect::updateTempo - Calculated samplesPerBeat_ = " + juce::String(samplesPerBeat_));
    }

    // Recalculate repeat length based on potentially new loopLength/samplesPerBeat
    calculateRepeatLength();

    // If length was active, trigger a re-snap on the next block due to tempo/length change
    if (currentLength_ != BeatRepeatLength::Thru) {
         // Store current length as active before recalculating for snap
         activeRepeatLengthInSamples_ = repeatLengthInSamples_;
         needsToSnap_ = true;
         juce::Logger::writeToLog("BeatRepeatEffect::updateTempo - Tempo/LoopLen changed, triggering re-snap.");
    }
}

//==============================================================================
void BeatRepeatEffect::parameterChanged(const juce::String& parameterID, float newValue)
{
    juce::Logger::writeToLog("BeatRepeatEffect::parameterChanged: " + parameterID + " = " + juce::String(newValue));

    if (parameterID == "TrackBeatRepeatType")
    {
        currentType_ = static_cast<BeatRepeatType>(static_cast<int>(newValue));
        // Type change doesn't usually require immediate snap, but might affect playback mode
    }
    else if (parameterID == "TrackBeatRepeatLength")
    {
        auto newLengthEnum = static_cast<BeatRepeatLength>(static_cast<int>(newValue));

        // Trigger snapping if the length changed to/from Thru, or between non-Thru values
        if (newLengthEnum != currentLength_) // Use currentLength_ (member) for comparison
        {
            // Store the currently active repeat length *before* updating currentLength_ and recalculating
            activeRepeatLengthInSamples_ = repeatLengthInSamples_;

            // Update the member variable
            currentLength_ = newLengthEnum;

            // Recalculate the target repeat length based on the NEW enum value
            calculateRepeatLength(); // Updates repeatLengthInSamples_

            if (currentLength_ != BeatRepeatLength::Thru) {
                needsToSnap_ = true; // Trigger snap on the next process block
                juce::Logger::writeToLog("BeatRepeatEffect::parameterChanged - Length changed to " + lengthValueStrings[currentLength_] + ", triggering snap. ActiveLenBefore: " + juce::String(activeRepeatLengthInSamples_) + ", NewTargetLen: " + juce::String(repeatLengthInSamples_) + ", snapbool: " + (needsToSnap_ ? "true" : "false"));
            } else {
                needsToSnap_ = false; // Turned off
                activeRepeatLengthInSamples_ = 0; // No longer repeating
                juce::Logger::writeToLog("BeatRepeatEffect::parameterChanged - Length set to Thru, disabling snap.");
            }
            // previousLength_ = currentLength_; // Update previous length (already handled by comparing newLengthEnum != currentLength_)
        }
    }
}

void BeatRepeatEffect::updateLocalValues()
{
    if (typeParam)
        currentType_ = static_cast<BeatRepeatType>(static_cast<int>(typeParam->load()));
    if (lengthParam)
        currentLength_ = static_cast<BeatRepeatLength>(static_cast<int>(lengthParam->load()));

    // Initial calculation requires valid tempo info. Defer to updateTempo.
    // calculateRepeatLength();
}

void BeatRepeatEffect::setParameterValue(int paramIndex, float normalizedValue)
{
    juce::Logger::writeToLog("BeatRepeatEffect::setParameterValue - Index: " + 
                         juce::String(paramIndex) + ", Value: " + 
                         juce::String(normalizedValue));
    
    // switch (paramIndex) {
    //     case 0: // Type
    //         if (typeParam) *typeParam = normalizedValue;
    //         typeValue = static_cast<int>(normalizedValue);
    //         currentType_ = static_cast<BeatRepeatType>(typeValue);
    //         juce::Logger::writeToLog("BeatRepeatEffect: Type set to " + typeValueStrings[typeValue]);
    //         break;
            
    //     case 1: // Length
    //         if (lengthParam) *lengthParam = normalizedValue;
    //         lengthValue = static_cast<int>(normalizedValue);
    //         currentLength_ = static_cast<BeatRepeatLength>(lengthValue);
    //         juce::Logger::writeToLog("BeatRepeatEffect: Length set to " + lengthValueStrings[lengthValue]);
    //         calculateRepeatLength();
    //         break;
            
    //     default:
    //         juce::Logger::writeToLog("BeatRepeatEffect: Unknown parameter index " + 
    //                              juce::String(paramIndex));
    //         break;
    // }

    
    // It's generally better to modify the APVTS parameter directly externally,
    // which will then trigger parameterChanged. - doenst work
    juce::String paramID = "";
    if (paramIndex == 0) paramID = "TrackBeatRepeatType";
    else if (paramIndex == 1) paramID = "TrackBeatRepeatLength";

    if (!paramID.isEmpty())
    {
        parameterChanged(paramID, normalizedValue); // Call the parameterChanged method directly
        // Alternatively, you can set the value directly on the APVTS parameter - doesnt work
        // if (auto* parameter = processorState.getParameter(paramID))
        // {
        //     // Convert normalized 0..1 value to the parameter's actual range/index
        //     float actualValue = parameter->convertFrom0to1(normalizedValue);
        //     // For choice parameters, ensure it's rounded to a valid index
        //     if (dynamic_cast<juce::AudioParameterChoice*>(parameter)) {
        //         actualValue = static_cast<float>(juce::roundToInt(actualValue));
        //     }
        //     // Set value via APVTS, which triggers listener (parameterChanged)
        //     parameter->setValueNotifyingHost(parameter->convertTo0to1(actualValue));
        // }
    }
}

// float BeatRepeatEffect::getParameterValue(int paramIndex) const
// {
//     // ... (Implementation remains the same)
//     std::atomic<float>* paramPtr = nullptr;
//     if (paramIndex == 0) paramPtr = typeParam;
//     else if (paramIndex == 1) paramPtr = lengthParam;

//     if (paramPtr != nullptr) {
//         juce::String paramID = (paramIndex == 0) ? "TrackBeatRepeatType" : "TrackBeatRepeatLength";
//         auto* parameter = processorState.getParameter(paramID);
//          if (auto* rangedParam = dynamic_cast<juce::RangedAudioParameter*>(parameter)) {
//              return rangedParam->convertTo0to1(paramPtr->load());
//          }
//     }
//     return 0.0f;
// }

float BeatRepeatEffect::getParameterValue(int paramIndex) const
{
    switch (paramIndex) {
        case 0: // Type
            return static_cast<float>(typeValue);
            
        case 1: // Length
            return static_cast<float>(lengthValue);
            
        default:
            return 0.0f;
    }
}

//==============================================================================
// Renamed and signature updated to match BaseEffect (with added posInfo)
void BeatRepeatEffect::processTrackBlock(const juce::AudioBuffer<float>& fullLoopBuffer,
                                       juce::AudioBuffer<float>& outputBuffer,       // Segment to process (read/write)
                                       int numSamples,
                                       int trackPlayPosition,                        // Base playhead in fullLoopBuffer for this block
                                       int loopLengthInSamplesFromEngine,
                                       double /*samplesPerBeatFromEngine*/,
                                       const juce::AudioPlayHead::CurrentPositionInfo& /*posInfo*/)
{
    blockCount_++;
    const int numOutputChannels = outputBuffer.getNumChannels();
    const int numInputChannels = fullLoopBuffer.getNumChannels();

    // Update internal loop length if it changed
    if (loopLengthInSamplesFromEngine != loopLengthInSamples_) {
        updateTempo(tempoBPM_, sampleRate_, loopLengthInSamplesFromEngine);
    }

    // --- Basic Sanity Checks ---
    if (effectBufferSize_ <= 0 || effectBuffer_.getNumSamples() != effectBufferSize_ || loopLengthInSamples_ <= 0 || repeatLengthInSamples_ < 0)
    {
        // ... (keep existing skip logic) ...
        return;
    }

    // --- Pointers ---
    auto* effectWritePtrs = effectBuffer_.getArrayOfWritePointers();
    auto* outputWritePtrs = outputBuffer.getArrayOfWritePointers();

    // --- Handle Snapping Trigger ---
    if (needsToSnap_ && currentLength_ != BeatRepeatLength::Thru && repeatLengthInSamples_ > 0)
    {
        int snapReferencePos = 0;

        // If we are enabling the effect (Thru -> repeat), use playhead as reference
        if (activeRepeatLengthInSamples_ == 0)
        {
            snapReferencePos = trackPlayPosition;
        }
        // If we are already repeating and changing length, use current position in previous segment
        else if (activeRepeatLengthInSamples_ != repeatLengthInSamples_)
        {
            int prevSegmentStart = originalLoopPosForRepeatStart_;
            int prevOffset = currentOffsetInRepeatSegment_;
            snapReferencePos = wrapBufferIndex(prevSegmentStart + prevOffset, loopLengthInSamples_);
        }
        else
        {
            snapReferencePos = trackPlayPosition;
        }

        // Snap to the segment containing snapReferencePos
        int segmentStartInLoop = (repeatLengthInSamples_ > 0)
            ? ((snapReferencePos / repeatLengthInSamples_) * repeatLengthInSamples_)
            : 0;

        int segmentOffset = wrapBufferIndex(segmentStartInLoop, loopLengthInSamples_);
        originalLoopPosForRepeatStart_ = segmentOffset;

        // Offset within the segment
        currentOffsetInRepeatSegment_ = wrapBufferIndex(snapReferencePos - segmentStartInLoop, repeatLengthInSamples_);

        // For the history buffer, align repeatStartPos_ and readPos_ to the current writePos_
        repeatStartPos_ = wrapBufferIndex(writePos_ - currentOffsetInRepeatSegment_, effectBufferSize_);
        readPos_ = wrapBufferIndex(repeatStartPos_ + currentOffsetInRepeatSegment_, effectBufferSize_);

        needsToSnap_ = false;
        activeRepeatLengthInSamples_ = repeatLengthInSamples_;

        DBG("BeatRepeat Snap: SnapRef=" + juce::String(snapReferencePos) +
            ", SegmentStart=" + juce::String(segmentStartInLoop) +
            ", OriginalStart=" + juce::String(originalLoopPosForRepeatStart_) +
            ", OffsetInSegment=" + juce::String(currentOffsetInRepeatSegment_));
    }

    // --- Sample-by-sample processing loop ---
    for (int sample = 0; sample < numSamples; ++sample)
    {
        // Calculate current position within the FULL original loop buffer for reading input history
        int currentOriginalPos = wrapBufferIndex(trackPlayPosition + sample, loopLengthInSamples_);

        // 1. Write incoming audio (from fullLoopBuffer) to the circular effect buffer (HISTORY)
        // ... (Keep existing history buffer write logic) ...
        if (currentOriginalPos >= 0 && currentOriginalPos < fullLoopBuffer.getNumSamples()) {
            for (int channel = 0; channel < numOutputChannels; ++channel) {
                int inputChannel = juce::jmin(channel, numInputChannels - 1);
                if (inputChannel >= 0) effectWritePtrs[channel][writePos_] = fullLoopBuffer.getSample(inputChannel, currentOriginalPos);
                else effectWritePtrs[channel][writePos_] = 0.0f;
            }
        } else {
             for (int channel = 0; channel < numOutputChannels; ++channel) effectWritePtrs[channel][writePos_] = 0.0f;
        }


        // 2. Read output based on effect state
        if (currentLength_ != BeatRepeatLength::Thru && repeatLengthInSamples_ > 0)
        {
            // --- Repeat Active: Read DIRECTLY from ORIGINAL buffer using FIXED start + offset ---

            // Calculate the specific sample position in the ORIGINAL loop buffer to read
            int originalLoopPosToRead = wrapBufferIndex(originalLoopPosForRepeatStart_ + currentOffsetInRepeatSegment_, loopLengthInSamples_);

            // --- Read directly from fullLoopBuffer ---
            if (originalLoopPosToRead >= 0 && originalLoopPosToRead < fullLoopBuffer.getNumSamples()) // Bounds check
            {
                for (int channel = 0; channel < numOutputChannels; ++channel)
                {
                    int inputChannel = juce::jmin(channel, numInputChannels - 1);
                    if (inputChannel >= 0) {
                        outputWritePtrs[channel][sample] = fullLoopBuffer.getSample(inputChannel, originalLoopPosToRead);
                    } else {
                         outputWritePtrs[channel][sample] = 0.0f;
                    }
                }
            } else {
                 // Handle read out of bounds
                 for (int channel = 0; channel < numOutputChannels; ++channel) outputWritePtrs[channel][sample] = 0.0f;
                 // if (blockCount_ % 100 == 0) { DBG("BeatRepeat WARNING: Read out of bounds: " + juce::String(originalLoopPosToRead)); }
            }

            // --- Advance the OFFSET within the repeat segment for the next sample ---
            switch (currentType_) {
                case Forward:
                case Mix: // TODO: Implement Mix
                case Saw: // TODO: Implement Saw
                    currentOffsetInRepeatSegment_ = wrapBufferIndex(currentOffsetInRepeatSegment_ + 1, repeatLengthInSamples_);
                    break;
                case Reverse:
                     currentOffsetInRepeatSegment_ = wrapBufferIndex(currentOffsetInRepeatSegment_ - 1, repeatLengthInSamples_);
                    break;
                default:
                    currentOffsetInRepeatSegment_ = wrapBufferIndex(currentOffsetInRepeatSegment_ + 1, repeatLengthInSamples_);
                    break;
            }

            // --- Also advance internal readPos_ in history buffer for future snaps ---
            // (This logic remains the same as before)
            switch (currentType_) {
                case Forward: case Mix: case Saw:
                    readPos_ = repeatStartPos_ + wrapBufferIndex(readPos_ - repeatStartPos_ + 1, repeatLengthInSamples_); break;
                case Reverse:
                     readPos_ = repeatStartPos_ + wrapBufferIndex(readPos_ - repeatStartPos_ - 1, repeatLengthInSamples_); break;
                default:
                    readPos_ = repeatStartPos_ + wrapBufferIndex(readPos_ - repeatStartPos_ + 1, repeatLengthInSamples_); break;
            }
            readPos_ = wrapBufferIndex(readPos_, effectBufferSize_);

        }
        else // --- Effect is Thru ---
        {
            // Pass through the audio that was just written to the effect buffer (current input)
            for (int channel = 0; channel < numOutputChannels; ++channel) {
                 outputWritePtrs[channel][sample] = effectBuffer_.getSample(channel % effectBuffer_.getNumChannels(), writePos_);
            }
            if (!needsToSnap_) {
                activeRepeatLengthInSamples_ = 0;
                originalLoopPosForRepeatStart_ = 0; // Reset original start pos when inactive
                currentOffsetInRepeatSegment_ = 0; // Reset offset
            }
        }

        // 3. Advance write position for the *next* sample in the history buffer
        writePos_ = wrapBufferIndex(writePos_ + 1, effectBufferSize_);

    } // End of sample loop
}

// Empty ProcessBlock
void BeatRepeatEffect::processBlock(juce::AudioBuffer<float>& buffer)
{
    // No processing in this method, handled in processTrackBlock
    // This is a placeholder to match the BaseEffect interface
}

//==============================================================================
int BeatRepeatEffect::wrapBufferIndex(int index, int bufferSize) const
{
    if (bufferSize <= 0) return 0;
    // Efficient modulo for positive and negative indices
    return (index % bufferSize + bufferSize) % bufferSize;
}

void BeatRepeatEffect::calculateRepeatLength()
{
    // Calculate based on loop length and selected fraction
    if (loopLengthInSamples_ <= 0 /*|| samplesPerBeat_ <= 0*/) { // samplesPerBeat not strictly needed for this calc
        repeatLengthInSamples_ = 0;
        // DBG("BeatRepeatEffect::calculateRepeatLength - loopLengthInSamples_ invalid (<=0)");
        return;
    }

    double fraction = 0.0;
    switch (currentLength_)
    {
        // Fractions now represent portion of the *entire loop*
        case BeatRepeatLength::Thru:         fraction = 0.0; break; // No repeat
        case BeatRepeatLength::Half:         fraction = 0.5; break; // Half the loop length
        case BeatRepeatLength::Quarter:      fraction = 0.25; break;// Quarter of the loop length
        case BeatRepeatLength::Eighth:       fraction = 0.125; break;// Eighth of the loop length
        case BeatRepeatLength::Sixteenth:    fraction = 0.0625; break;// etc.
        case BeatRepeatLength::ThirtySecond: fraction = 0.03125; break;
        default:                             fraction = 0.0; break;
    }

    // Calculate repeat length in samples based on the loop length
    repeatLengthInSamples_ = juce::roundToInt(static_cast<double>(loopLengthInSamples_) * fraction);

     // Ensure minimum length of 1 if active, and clamp to buffer size/loop length
     if (currentLength_ != BeatRepeatLength::Thru && repeatLengthInSamples_ == 0) {
         repeatLengthInSamples_ = 1; // Minimum length 1 sample if effect is active
     }

     // Clamp to loop length and buffer size
     repeatLengthInSamples_ = juce::jmin(repeatLengthInSamples_, loopLengthInSamples_);
     if (repeatLengthInSamples_ >= effectBufferSize_ && effectBufferSize_ > 0) {
         repeatLengthInSamples_ = effectBufferSize_ - 1; // Clamp to buffer size minus 1
         DBG("BeatRepeatEffect::calculateRepeatLength - WARNING: Repeat length clamped to buffer size: " + juce::String(repeatLengthInSamples_));
     } else if (effectBufferSize_ <= 0) {
         repeatLengthInSamples_ = 0; // Cannot repeat if buffer is invalid
     }

     DBG("BeatRepeatEffect::calculateRepeatLength - LengthEnum: " + lengthValueStrings[currentLength_] +
         ", LoopLenSamples: " + juce::String(loopLengthInSamples_) +
         ", Fraction: " + juce::String(fraction, 4) +
         ", Calculated RepeatLengthSamples: " + juce::String(repeatLengthInSamples_));
}

void BeatRepeatEffect::onEffectEnabled()
{
    // Force snap on next process block, using playhead as reference
    needsToSnap_ = true;
    activeRepeatLengthInSamples_ = 0; // So snap logic uses playhead
}

} // namespace VirtualLoopStationTrackEffects