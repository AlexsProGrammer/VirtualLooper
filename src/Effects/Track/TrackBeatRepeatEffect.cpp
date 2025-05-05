#include "TrackBeatRepeatEffect.h"

namespace VirtualLoopStationTrackEffects
{

//==============================================================================
TrackBeatRepeatEffect::TrackBeatRepeatEffect(juce::AudioProcessorValueTreeState& apvts)
    : BaseEffect(apvts)
{
    // Get parameter pointers
    typeParam = processorState.getRawParameterValue("TrackBeatRepeatType");
    lengthParam = processorState.getRawParameterValue("TrackBeatRepeatLength");

    // Initialize values from parameters
    updateLocalValues();

    // Register listeners for parameter changes
    processorState.addParameterListener("TrackBeatRepeatType", this);
    processorState.addParameterListener("TrackBeatRepeatLength", this);

    // Log initialization
    juce::Logger::writeToLog("TrackBeatRepeatEffect initialized");
}

TrackBeatRepeatEffect::~TrackBeatRepeatEffect()
{
    // Remove parameter listeners
    processorState.removeParameterListener("TrackBeatRepeatType", this);
    processorState.removeParameterListener("TrackBeatRepeatLength", this);

    // Clear pointers
    associatedTrack = nullptr;
}

//==============================================================================
void TrackBeatRepeatEffect::prepareToPlay(double sampleRate, int samplesPerBlock, int numChannels)
{
    sampleRate_ = sampleRate;
    numChannels_ = numChannels;

    juce::Logger::writeToLog("TrackBeatRepeatEffect::prepareToPlay - sampleRate: " + 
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

void TrackBeatRepeatEffect::reset()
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
void TrackBeatRepeatEffect::parameterChanged(const juce::String& parameterID, float newValue)
{
    juce::Logger::writeToLog("TrackBeatRepeatEffect::parameterChanged - ID: " + parameterID + 
                        ", Value: " + juce::String(newValue));

    if (parameterID == "TrackBeatRepeatType")
    {
        typeValue = static_cast<int>(newValue);
        currentType_ = static_cast<BeatRepeatType>(typeValue);
    }
    else if (parameterID == "TrackBeatRepeatLength")
    {
        lengthValue = static_cast<int>(newValue);
        currentLength_ = static_cast<BeatRepeatLength>(lengthValue);
        
        // Recalculate repeat length
        calculateRepeatLength();
        
        // Update the isRepeating_ flag based on length
        isRepeating_ = (currentLength_ != Thru);
    }
}

void TrackBeatRepeatEffect::setParameterValue(int paramIndex, float normalizedValue)
{
    juce::Logger::writeToLog("TrackBeatRepeatEffect::setParameterValue - Index: " +
                        juce::String(paramIndex) + ", Value: " + juce::String(normalizedValue));

    try {
        switch (paramIndex) {
            case 0: // Type parameter
                typeValue = static_cast<int>(normalizedValue * 3.0f); // 0-3 range for 4 modes
                currentType_ = static_cast<BeatRepeatType>(typeValue);
                juce::Logger::writeToLog("Type set to: " + juce::String(typeValue));
                break;
                
            case 1: // Length parameter
                lengthValue = static_cast<int>(normalizedValue * 5.0f); // 0-5 range for 6 options
                currentLength_ = static_cast<BeatRepeatLength>(lengthValue);
                calculateRepeatLength();
                isRepeating_ = (currentLength_ != Thru);
                juce::Logger::writeToLog("Length set to: " + juce::String(lengthValue));
                break;
                
            default:
                juce::Logger::writeToLog("WARNING: Unknown parameter index: " + juce::String(paramIndex));
                return;
        }
    } catch (std::exception& e) {
        juce::Logger::writeToLog("ERROR in setParameterValue: " + juce::String(e.what()));
    }
}

float TrackBeatRepeatEffect::getParameterValue(int paramIndex) const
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
int TrackBeatRepeatEffect::wrapBufferIndex(int index) const
{
    // Handle wrap-around for circular buffer
    if (index < 0)
        index += bufferSizeSamples_;
    return index % bufferSizeSamples_;
}

void TrackBeatRepeatEffect::updateLocalValues()
{
    // Update parameter values from APVTS atomics
    if (typeParam) {
        typeValue = static_cast<int>(*typeParam);
        currentType_ = static_cast<BeatRepeatType>(typeValue);
    }
    
    if (lengthParam) {
        lengthValue = static_cast<int>(*lengthParam);
        currentLength_ = static_cast<BeatRepeatLength>(lengthValue);
    }
    
    // Update isRepeating_ flag based on currentLength_
    isRepeating_ = (currentLength_ != Thru);
}

void TrackBeatRepeatEffect::updateTempoAndRelated(juce::Optional<double> hostBpm)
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

void TrackBeatRepeatEffect::calculateSamplesPerBeat()
{
    // Calculate how many samples per beat at current tempo
    if (sampleRate_ > 0.0 && tempoBPM_ > 0.0)
    {
        samplesPerBeat_ = static_cast<int>((60.0 / tempoBPM_) * sampleRate_);
        juce::Logger::writeToLog("TrackBeatRepeatEffect: Samples per beat = " + 
                            juce::String(samplesPerBeat_) + " at " + juce::String(tempoBPM_) + " BPM");
    }
    else
    {
        samplesPerBeat_ = static_cast<int>(sampleRate_ * 0.5); // Default to 0.5s if no tempo info
        juce::Logger::writeToLog("TrackBeatRepeatEffect: No valid tempo, using default samples per beat = " + 
                            juce::String(samplesPerBeat_));
    }
}

void TrackBeatRepeatEffect::calculateRepeatLength()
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
    
    juce::Logger::writeToLog("TrackBeatRepeatEffect: Repeat length = " + 
                        juce::String(repeatLengthInSamples_) + " samples, isRepeating = " + 
                        juce::String(isRepeating_ ? "true" : "false"));
}

juce::Optional<juce::AudioPlayHead::PositionInfo> TrackBeatRepeatEffect::getPositionInfo() const
{
    // In a real implementation, this would get position info from the processor's playhead
    // For now, we rely on the setPlayheadPosition method being called externally
    return juce::Optional<juce::AudioPlayHead::PositionInfo>();
}

//==============================================================================
void TrackBeatRepeatEffect::setAssociatedTrack(LoopTrack* track, int trackIndex)
{
    associatedTrack = track;
    currentTrackIndex = trackIndex;
    
    if (track != nullptr)
    {
        juce::Logger::writeToLog("TrackBeatRepeatEffect associated with track " + juce::String(trackIndex));
    }
    else
    {
        juce::Logger::writeToLog("TrackBeatRepeatEffect track association cleared");
    }
}

void TrackBeatRepeatEffect::setPlayheadPosition(juce::int64 position)
{
    hostPlayheadPosition = position;
}

void TrackBeatRepeatEffect::setTempo(double bpm)
{
    if (bpm > 0.0)
    {
        tempoBPM_ = bpm;
        updateTempoAndRelated();
    }
}

//==============================================================================
void TrackBeatRepeatEffect::processBlock(juce::AudioBuffer<float>& buffer)
{
    const int numSamples = buffer.getNumSamples();
    
    // If not repeating or invalid settings, just pass through
    if (!isRepeating_ || repeatLengthInSamples_ <= 0 || currentLength_ == Thru)
    {
        // Store incoming audio in buffer for future repeats
        for (int sampleIndex = 0; sampleIndex < numSamples; ++sampleIndex)
        {
            for (int channel = 0; channel < buffer.getNumChannels() && channel < numChannels_; ++channel)
            {
                float inputSample = buffer.getSample(channel, sampleIndex);
                audioBuffer_.setSample(channel, currentBufferWritePosition_, inputSample);
            }
            currentBufferWritePosition_ = wrapBufferIndex(currentBufferWritePosition_ + 1);
        }
        
        // Audio passes through unchanged
        return;
    }

    // Check for channel count mismatch
    if (buffer.getNumChannels() > audioBuffer_.getNumChannels())
    {
        // Safety check - resize buffer if needed
        numChannels_ = buffer.getNumChannels();
        audioBuffer_.setSize(numChannels_, bufferSizeSamples_, true);
        juce::Logger::writeToLog("TrackBeatRepeatEffect: resized buffer to match channel count");
    }

    // Process each sample
    for (int sampleIndex = 0; sampleIndex < numSamples; ++sampleIndex)
    {
        // Store incoming audio in buffer (always needed for future repeats)
        for (int channel = 0; channel < buffer.getNumChannels() && channel < numChannels_; ++channel)
        {
            float inputSample = buffer.getSample(channel, sampleIndex);
            audioBuffer_.setSample(channel, currentBufferWritePosition_, inputSample);
        }

        // Apply effect since it's active
        // Check if we need to start a new repeat cycle
        if (repeatCounter_ == 0)
        {
            // Set read position to start of most recent segment
            currentRepeatReadPosition_ = wrapBufferIndex(currentBufferWritePosition_ - repeatLengthInSamples_);

            // Toggle direction for Mix mode
            if (currentType_ == BeatRepeatType::Mix)
            {
                mixForward_ = !mixForward_;
            }
        }

        // Get read position
        int actualReadPos = currentRepeatReadPosition_;

        // Read from buffer based on repeat type
        for (int channel = 0; channel < buffer.getNumChannels() && channel < numChannels_; ++channel)
        {
            // Read sample from buffer
            float repeatSample = audioBuffer_.getSample(channel, actualReadPos);
            
            // Write to output buffer
            buffer.setSample(channel, sampleIndex, repeatSample);
        }

        // Update read position based on current mode
        bool forward = true;
        switch (currentType_)
        {
            case BeatRepeatType::Forward:
                forward = true;
                break;
                
            case BeatRepeatType::Reverse:
                forward = false;
                break;
                
            case BeatRepeatType::Mix:
                forward = mixForward_;
                break;
                
            case BeatRepeatType::Saw:
                // First 75% forward, last 25% reverse
                forward = (repeatCounter_ < (repeatLengthInSamples_ * 3 / 4));
                break;
        }

        // Move read position in appropriate direction
        if (forward)
            currentRepeatReadPosition_ = wrapBufferIndex(currentRepeatReadPosition_ + 1);
        else
            currentRepeatReadPosition_ = wrapBufferIndex(currentRepeatReadPosition_ - 1);

        // Update repeat counter
        repeatCounter_ = (repeatCounter_ + 1) % repeatLengthInSamples_;
        
        // Always advance the write position
        currentBufferWritePosition_ = wrapBufferIndex(currentBufferWritePosition_ + 1);
        hostSampleCounter_++;
    }
}

//==============================================================================
void TrackBeatRepeatEffect::processTrackBlock(const juce::AudioBuffer<float>& inputBuffer,
    juce::AudioBuffer<float>& outputBuffer,
    int numSamples,
    int trackPlayPosition, // Base playhead in inputBuffer for this block
    int loopLengthInSamples, // Total length of the inputBuffer loop
    double /*samplesPerBeat*/, // samplesPerBeat is now a member variable (samplesPerBeat_)
    const juce::AudioPlayHead::CurrentPositionInfo& posInfo) // Real-time timing info
{
    // Process the track block with the effect applied
    // Empty not needed
}

void TrackBeatRepeatEffect::updateTempo(double bpm, double sampleRate, int loopLength)
{
    // Empty not needed
}

} // namespace VirtualLoopStationTrackEffects