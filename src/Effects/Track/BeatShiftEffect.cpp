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

void BeatShiftEffect::processTrack()
{
   // If effect is disabled (Thru) or no track is associated, do nothing
   if (currentDivision == "Thru" || !associatedTrack || !associatedTrack->isPlaying())
       return;

   // Get track details
   juce::AudioBuffer<float>* loopBuffer = nullptr; // associatedTrack->getAudioBuffer();
   int loopLengthInSamples = associatedTrack->getLengthInSamples();
   if (loopBuffer == nullptr || loopLengthInSamples <= 0)
       return;

   // Only apply the shift when crossing a beat boundary to prevent continuous shifts
   // We'll use a fraction of the entire loop length for better synchronization
   int currentPosition = associatedTrack->getCurrentPlayPosition();
   double loopProgress = static_cast<double>(currentPosition) / loopLengthInSamples;

   // Convert to a 0-16 range (assuming a typical 4/4 with 4 bars as a reasonable default)
   double beatValue = loopProgress * 16.0;
   double currentBeat = std::floor(beatValue);

   // If we're on the same beat as last time, don't reapply
   if (currentBeat == lastBeatPosition)
       return;

   // Reset the application flag when we hit a new beat
   lastBeatPosition = currentBeat;

   // Don't apply multiple times on the same beat
   if (lastShiftApplied) {
       lastShiftApplied = false; // Reset for next time
       return;
   }

   lastShiftApplied = true;

   // Get the division value as a fraction of the loop (not tempo-dependent)
   double divisionValue = beatDivisionValues[currentDivision];
   if (divisionValue <= 0.0)
       return;

   // Calculate shift amount in samples as a fraction of the TOTAL loop length
   int shiftInSamples = static_cast<int>(divisionValue * loopLengthInSamples);
   if (shiftInSamples <= 0)
       return;

   // Get current playback position from the track

   // Calculate new play position based on direction
   int newPosition;
   if (typeValue < 0.5f) // Future (forward)
   {
       newPosition = (currentPosition + shiftInSamples) % loopLengthInSamples;
       juce::Logger::writeToLog("BeatShift FUTURE: Moving position forward by " +
           juce::String(shiftInSamples) + " samples (" + currentDivision + " of loop)");
   }
   else // Past (backward)
   {
       newPosition = (currentPosition - shiftInSamples);
       // Handle wrap-around for negative positions
       if (newPosition < 0)
           newPosition += loopLengthInSamples;

       juce::Logger::writeToLog("BeatShift PAST: Moving position backward by " +
           juce::String(shiftInSamples) + " samples (" + currentDivision + " of loop)");
   }

   // Set the new position on the track
   associatedTrack->setPlayPosition(newPosition);

   juce::Logger::writeToLog("BeatShift applied: " +
                         (typeValue < 0.5f ? juce::String("Future") : juce::String("Past")) +
                         " by " + currentDivision +
                         " of loop at beat " + juce::String(currentBeat) +
                         " - Position: " + juce::String(currentPosition) +
                         " -> " + juce::String(newPosition) +
                         " (Loop length: " + juce::String(loopLengthInSamples) + ")");
}

void BeatShiftEffect::reset()
{
    lastShiftApplied = false;
    lastBeatPosition = -1.0;
}

void BeatShiftEffect::parameterChanged(const juce::String& parameterID, float newValue)
{
    juce::Logger::writeToLog(
        "BeatShiftEffect::parameterChanged - ID: " + parameterID +
        ", Value: " + juce::String(newValue));

    if (parameterID == "BeatShiftType")
    {
        typeValue = newValue;
        // Reset shift application state when direction changes
        lastShiftApplied = false;
        lastBeatPosition = -1.0;
    }
    else if (parameterID == "BeatShiftAmount")
    {
        shiftValue = newValue;
        updateBeatDivision();
        // Reset shift application state when amount changes
        lastShiftApplied = false;
        lastBeatPosition = -1.0;
    }
}

void BeatShiftEffect::setParameterValue(int paramIndex, float normalizedValue)
{
    juce::Logger::writeToLog(
        "BeatShiftEffect::setParameterValue - Index: " +
        juce::String(paramIndex) + ", Value: " + juce::String(normalizedValue));

    try {
        switch (paramIndex) {
            case 0: // Type parameter (Future/Past)
                typeValue = normalizedValue; // 0 = Future, 1 = Past
                juce::Logger::writeToLog("Type set to: " + (typeValue < 0.5f ? juce::String("Future") : juce::String("Past")));
                break;
                
            case 1: // Shift parameter (Beat Division)
                shiftValue = normalizedValue; // 0-1 range maps to different beat divisions
                updateBeatDivision();
                juce::Logger::writeToLog("Shift set to: " + currentDivision);
                break;
                
            default:
                juce::Logger::writeToLog("WARNING: Unknown parameter index: " + juce::String(paramIndex));
                return;
        }

        // Reset shift state when parameters change
        lastShiftApplied = false;
        lastBeatPosition = -1.0;

        juce::Logger::writeToLog(
            "BeatShiftEffect::setParameterValue - END - Successfully set parameter");
    } catch (std::exception& e) {
        juce::Logger::writeToLog("ERROR in setParameterValue: " + juce::String(e.what()));
    }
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
    DBG("updateBeatDiv shiftamountvalues size: " + juce::String(shiftAmountValues.size() ));
    // Convert normalized shiftValue to beat division string
    // Map shiftValue (0.0-1.0) to an index in the shiftAmountValues array
    int index = static_cast<int>(std::round(shiftValue * (shiftAmountValues.size() - 1)));
    
    // Ensure the index is within valid range
    index = juce::jlimit(0, (int)shiftAmountValues.size() - 1, index);
    
    // Set the current division string
    currentDivision = shiftAmountValues[index];
    

    DBG("Current division set to: " + currentDivision);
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
    int trackPlayPosition, // Base playhead in inputBuffer for this block
    int loopLengthInSamples, // Total length of the inputBuffer loop
    double /*samplesPerBeat*/, // samplesPerBeat is now a member variable (samplesPerBeat_)
    const juce::AudioPlayHead::CurrentPositionInfo& posInfo) // Real-time timing info
{

}

void BeatShiftEffect::updateTempo(double bpm, double sampleRate, int loopLength)
{
    // Empty not needed
}

} // namespace VirtualLoopStationTrackEffects