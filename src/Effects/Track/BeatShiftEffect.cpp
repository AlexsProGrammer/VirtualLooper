#include "BeatShiftEffect.h"
#include <cmath> // For std::round

namespace VirtualLoopStationTrackEffects {

// Static parameter IDs matching the JSON configuration
const juce::String paramTypeID = "BeatShiftType";
const juce::String paramShiftAmountID = "BeatShiftAmount";

BeatShiftEffect::BeatShiftEffect(juce::AudioProcessorValueTreeState& apvts)
    : BaseEffect(apvts)
{
    // Store parameter pointers - don't copy atomic values
    typeParam = processorState.getRawParameterValue("BeatShiftType");
    shiftParam = processorState.getRawParameterValue("BeatShiftAmount");
    
    // Initialize cached values with null checks
    updateLocalValues();
    
    // Register parameter listeners
    processorState.addParameterListener("BeatShiftType", this);
    processorState.addParameterListener("BeatShiftAmount", this);
    
    // Populate the map for converting index to beat division values
    beatDivisionValues["Thru"] = 0.0;
    beatDivisionValues["1/4"] = 0.25;     // Quarter note
    beatDivisionValues["1/8"] = 0.125;    // Eighth note
    beatDivisionValues["1/16"] = 0.0625;  // Sixteenth note
    beatDivisionValues["1/32"] = 0.03125; // Thirty-second note
    beatDivisionValues["1/8T"] = 0.1667;  // Eighth note triplet (1/3 of a beat)
    beatDivisionValues["1/16T"] = 0.0833; // Sixteenth note triplet (1/6 of a beat)
    beatDivisionValues["1/32T"] = 0.0417; // Thirty-second note triplet (1/12 of a beat)
    
    // Initialize shift amount string values in the correct order
    shiftAmountValues.push_back("Thru");
    shiftAmountValues.push_back("1/4");
    shiftAmountValues.push_back("1/8");
    shiftAmountValues.push_back("1/16");
    shiftAmountValues.push_back("1/32");
    shiftAmountValues.push_back("1/8T");
    shiftAmountValues.push_back("1/16T");
    shiftAmountValues.push_back("1/32T");
    
    juce::Logger::writeToLog("BeatShiftEffect initialized");
}

void BeatShiftEffect::prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn)
{
    sampleRate = sampleRateIn;
    numChannels = numChannelsIn;
    
    juce::Logger::writeToLog("BeatShiftEffect::prepareToPlay - sampleRate: " + 
                           juce::String(sampleRate) + ", channels: " + 
                           juce::String(numChannels));
    
    // Reset the effect state
    reset();
    
    // Calculate initial samples per beat (will be updated when tempo changes)
    updateSamplesPerBeat();
}

void BeatShiftEffect::processBlock(juce::AudioBuffer<float>& buffer)
{
    // This effect operates directly on the track's play position rather than
    // processing audio buffers. See processTrack() method for the actual effect.
    
    // However, we still need to process any incoming audio buffer for monitoring
    // during recording, etc. This is a passthrough as the effect doesn't change 
    // audio data directly.
}

void BeatShiftEffect::reset()
{
    needsToApplyShift = true;
    shiftInSamples = 0;
}

void BeatShiftEffect::parameterChanged(const juce::String& parameterID, float newValue)
{
    juce::Logger::writeToLog(
        "BeatShiftEffect::parameterChanged - ID: " + parameterID +
        ", Value: " + juce::String(newValue));

    if (parameterID == "BeatShiftType")
    {
        typeValue = newValue;
        needsToApplyShift = true; // Trigger shift on next block
    }
    else if (parameterID == "BeatShiftAmount")
    {
        int idx = static_cast<int>(newValue + 0.5f);
        idx = juce::jlimit(0, (int)shiftAmountValues.size() - 1, idx);
        shiftValue = (float)idx;
        currentDivision = shiftAmountValues[idx];
        needsToApplyShift = true;
    }
}

void BeatShiftEffect::setParameterValue(int paramIndex, float normalizedValue)
{
    juce::Logger::writeToLog(
        "BeatShiftEffect::setParameterValue - Index: " +
        juce::String(paramIndex) + ", Value: " + juce::String(normalizedValue));

    juce::String paramID = "";
    if (paramIndex == 0) paramID = "BeatShiftType";
    else if (paramIndex == 1) paramID = "BeatShiftAmount";

    if (!paramID.isEmpty())
    {
        parameterChanged(paramID, normalizedValue); // Call the parameterChanged method directly
    }
    // try {
    //     switch (paramIndex) {
    //         case 0: // Type parameter (Future/Past)
    //             typeValue = normalizedValue; // 0 = Future, 1 = Past
    //             juce::Logger::writeToLog("Type set to: " + (typeValue < 0.5f ? juce::String("Future") : juce::String("Past")));
    //             break;
                
    //         case 1: // Shift parameter (Beat Division)
    //             shiftValue = normalizedValue; // 0-1 range maps to different beat divisions
    //             updateBeatDivision();
    //             juce::Logger::writeToLog("Shift set to: " + currentDivision);
    //             break;
                
    //         default:
    //             juce::Logger::writeToLog("WARNING: Unknown parameter index: " + juce::String(paramIndex));
    //             return;
    //     }

    //     // Reset shift state when parameters change
    //     lastShiftApplied = false;
    //     lastBeatPosition = -1.0;

    //     juce::Logger::writeToLog(
    //         "BeatShiftEffect::setParameterValue - END - Successfully set parameter");
    // } catch (std::exception& e) {
    //     juce::Logger::writeToLog("ERROR in setParameterValue: " + juce::String(e.what()));
    // }
}

float BeatShiftEffect::getParameterValue(int paramIndex) const
{
    switch (paramIndex) {
        case 0: // Type parameter
            return typeValue; // Already normalized 0-1
            
        case 1: // Shift parameter
            return shiftValue; // Already normalized 0-1
            
        default:
            return 0.0f;
    }
}

void BeatShiftEffect::setTempo(double bpm)
{
    if (bpm > 0.0)
    {
        currentTempo = bpm;
        updateSamplesPerBeat();
    }
}

void BeatShiftEffect::updateLocalValues()
{
    // Safely update local values from atomic parameters with null checks
    if (typeParam) typeValue = *typeParam;
    if (shiftParam) shiftValue = *shiftParam;
    
    // Update derived values
    updateBeatDivision();
}

void BeatShiftEffect::updateBeatDivision()
{
    if (shiftAmountValues.size() <= 0)
        return;
    int index = static_cast<int>(std::round(shiftValue * (shiftAmountValues.size() - 1)));
    index = juce::jlimit(0, (int)shiftAmountValues.size() - 1, index);
    currentDivision = shiftAmountValues[index];
    needsToApplyShift = true; // Always trigger shift on division change
}

void BeatShiftEffect::updateSamplesPerBeat()
{
    if (sampleRate > 0.0 && currentTempo > 0.0)
    {
        double secondsPerBeat = 60.0 / currentTempo;
        samplesPerBeat = static_cast<int>(secondsPerBeat * sampleRate);
        
        juce::Logger::writeToLog("BeatShift samples per beat: " + 
                              juce::String(samplesPerBeat) + 
                              " (tempo: " + juce::String(currentTempo) + " BPM)");
    }
}

double BeatShiftEffect::getBeatPosition() const
{
    // For a real implementation, this should get the current beat position
    // from the transport or audio engine's master clock
    
    // Simplified calculation: determine beat position from play position
    if (!associatedTrack)
        return 0.0;
        
    int currentPosition = associatedTrack->getCurrentPlayPosition();
    int loopLengthInSamples = associatedTrack->getLengthInSamples();
    
    if (loopLengthInSamples <= 0 || samplesPerBeat <= 0)
        return 0.0;
        
    // Convert current position to beats
    double beatPosition = static_cast<double>(currentPosition) / samplesPerBeat;
    
    return beatPosition;
}

//==============================================================================
void BeatShiftEffect::processTrackBlock(const juce::AudioBuffer<float>& inputBuffer,
    juce::AudioBuffer<float>& outputBuffer,
    int numSamples,
    int trackPlayPosition,
    int loopLengthInSamples,
    double /*samplesPerBeat*/,
    const juce::AudioPlayHead::CurrentPositionInfo&)
{
    if (loopLengthInSamples <= 0)
        return;

    // Calculate shift amount in samples (if needed)
    if (needsToApplyShift)
    {
        double divisionValue = 0.0;
        auto it = beatDivisionValues.find(currentDivision);
        if (it != beatDivisionValues.end())
            divisionValue = it->second;
        shiftInSamples = static_cast<int>(divisionValue * loopLengthInSamples + 0.5);
        shiftInSamples = juce::jlimit(0, loopLengthInSamples, shiftInSamples);
        needsToApplyShift = false;
    }

    const int numOutputChannels = outputBuffer.getNumChannels();
    const int numInputChannels = inputBuffer.getNumChannels();

    for (int sample = 0; sample < numSamples; ++sample)
    {
        // Calculate the shifted position in the original loop buffer
        int srcPos = trackPlayPosition + sample;

        if (currentDivision != "Thru" && shiftInSamples > 0)
        {
            if (typeValue < 0.5f) // Future
                srcPos = (srcPos + shiftInSamples) % loopLengthInSamples;
            else // Past
            {
                srcPos = (srcPos - shiftInSamples) % loopLengthInSamples;
                if (srcPos < 0) srcPos += loopLengthInSamples;
            }
        }
        else
        {
            srcPos = srcPos % loopLengthInSamples;
        }

        // Bounds check (should always be valid, but just in case)
        if (srcPos < 0 || srcPos >= inputBuffer.getNumSamples())
            continue;

        for (int ch = 0; ch < numOutputChannels; ++ch)
        {
            int inputCh = juce::jmin(ch, numInputChannels - 1);
            outputBuffer.setSample(ch, sample, inputBuffer.getSample(inputCh, srcPos));
        }
    }
}

void BeatShiftEffect::updateTempo(double bpm, double sampleRate, int loopLength)
{
    // Empty not needed
}

} // namespace VirtualLoopStationTrackEffects