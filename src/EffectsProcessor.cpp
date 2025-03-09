/*
  ==============================================================================

    EffectsProcessor.cpp
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Implementation of the effects processor

  ==============================================================================
*/

#include "EffectsProcessor.h"

// Initialize the static member for distortion
float EffectsProcessor::currentDriveAmount = 2.0f;

// Static distortion function that can be used as a function pointer
float EffectsProcessor::staticDistortionFunction(float input)
{
    return std::tanh(input * currentDriveAmount) / std::tanh(currentDriveAmount);
}

// Instance method for distortion
float EffectsProcessor::distortionFunction(float input, float driveAmount)
{
    return std::tanh(input * driveAmount) / std::tanh(driveAmount);
}

//==============================================================================
EffectsProcessor::EffectsProcessor()
    : effectEnabled()
{
    // Initialize effect states
    effectEnabled.fill(false);
    
    // Initialize effects
    chorus = std::make_unique<juce::dsp::Chorus<float>>();
    
    // Initialize filter coefficients to a safe default value directly
    // This avoids the assertion failure during initialization
    filter.coefficients = juce::dsp::IIR::Coefficients<float>::makeFirstOrderLowPass(44100.0, 1000.0f);
    
    // Set default parameters for other effects
    updateReverbSettings();
    updateDelaySettings();
    updatePitchSettings();
    updateChorusSettings();
    
    // Store default parameter values for filters
    filterCutoffValue = 0.5f; // normalized 0-1 value (will be mapped to 20Hz-20kHz)
    distortionDriveValue = 0.0f;
    distortionDriveAmount = 2.0f;
}

EffectsProcessor::~EffectsProcessor()
{
    releaseResources();
}

//==============================================================================
void EffectsProcessor::prepareToPlay(int samplesPerBlockExpected, double sampleRate)
{
    currentSampleRate = sampleRate;
    currentBlockSize = samplesPerBlockExpected;
    
    // Prepare the work buffer
    workBuffer.setSize(2, samplesPerBlockExpected);
    
    // Prepare all DSP processors
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = samplesPerBlockExpected;
    spec.numChannels = 2;
    
    delay.prepare(spec);
    delayFeedback.prepare(spec);
    filter.prepare(spec);
    distortion.prepare(spec);
    chorus->prepare(spec);
    
    // Reset all processors
    delay.reset();
    delayFeedback.reset();
    filter.reset();
    distortion.reset();
    chorus->reset();
    
    // Now it's safe to update all settings with the correct sample rate
    updateFilterSettings();
    updateDelaySettings();
    updateDistortionSettings();
}

void EffectsProcessor::process(juce::AudioBuffer<float>& buffer)
{
    const int numChannels = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();
    
    // Process each enabled effect in sequence
    if (effectEnabled[static_cast<size_t>(EffectType::Reverb)])
    {
        reverb.processStereo(buffer.getWritePointer(0), 
                            buffer.getWritePointer(1), 
                            numSamples);
    }
    
    if (effectEnabled[static_cast<size_t>(EffectType::Delay)])
    {
        juce::dsp::AudioBlock<float> block(buffer);
        juce::dsp::ProcessContextReplacing<float> context(block);
        delay.process(context);
        
        // Apply feedback
        for (int channel = 0; channel < numChannels; ++channel)
        {
            float* channelData = buffer.getWritePointer(channel);
            for (int i = 0; i < numSamples; ++i)
            {
                channelData[i] = channelData[i] + (delayFeedbackGain * channelData[i]);
            }
        }
    }
    
    if (effectEnabled[static_cast<size_t>(EffectType::PitchShift)])
    {
        pitchShiftAudio(buffer);
    }
    
    if (effectEnabled[static_cast<size_t>(EffectType::Filter)])
    {
        juce::dsp::AudioBlock<float> block(buffer);
        juce::dsp::ProcessContextReplacing<float> context(block);
        filter.process(context);
    }
    
    if (effectEnabled[static_cast<size_t>(EffectType::Distortion)])
    {
        juce::dsp::AudioBlock<float> block(buffer);
        juce::dsp::ProcessContextReplacing<float> context(block);
        distortion.process(context);
    }
    
    if (effectEnabled[static_cast<size_t>(EffectType::Chorus)])
    {
        juce::dsp::AudioBlock<float> block(buffer);
        juce::dsp::ProcessContextReplacing<float> context(block);
        chorus->process(context);
    }
}

void EffectsProcessor::releaseResources()
{
    delay.reset();
    delayFeedback.reset();
    filter.reset();
    distortion.reset();
    chorus->reset();
}

//==============================================================================
void EffectsProcessor::enableEffect(EffectType effect, bool enable)
{
    auto index = static_cast<size_t>(effect);
    if (index < effectEnabled.size())
    {
        effectEnabled[index] = enable;
    }
}

bool EffectsProcessor::isEffectEnabled(EffectType effect) const
{
    auto index = static_cast<size_t>(effect);
    if (index < effectEnabled.size())
    {
        return effectEnabled[index];
    }
    return false;
}

void EffectsProcessor::setEffectParameter(EffectType effect, int paramIndex, float value)
{
    switch (effect)
    {
        case EffectType::Reverb:
            if (paramIndex == 0) // Room size
            {
                juce::Reverb::Parameters params = reverb.getParameters();
                params.roomSize = value;
                reverb.setParameters(params);
            }
            break;
            
        case EffectType::Delay:
            if (paramIndex == 0) // Delay time
            {
                delayTime = juce::jmap(value, 0.0f, 1.0f, 0.1f, 2.0f);
                updateDelaySettings();
            }
            else if (paramIndex == 1) // Feedback
            {
                delayFeedbackGain = value;
            }
            break;
            
        case EffectType::PitchShift:
            if (paramIndex == 0) // Pitch shift amount
            {
                setShiftSemitones(juce::jmap(value, 0.0f, 1.0f, -12.0f, 12.0f));
            }
            break;
            
        case EffectType::Filter:
            if (paramIndex == 0) // Cutoff frequency
            {
                // Store the normalized value (0-1)
                filterCutoffValue = value;
                
                if (currentSampleRate > 0.0)
                {
                    // Map to actual frequency (20Hz-20kHz)
                    float frequency = juce::jmap(value, 0.0f, 1.0f, 20.0f, 20000.0f);
                    
                    try {
                        // Create new coefficients safely
                        auto coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass(
                            currentSampleRate, juce::jlimit(20.0f, 20000.0f, frequency));
                        
                        // Assign to filter only if valid
                        if (coefficients != nullptr) {
                            *filter.coefficients = *coefficients;
                        }
                    }
                    catch (const std::exception& e) {
                        juce::Logger::writeToLog("Filter error: " + juce::String(e.what()));
                    }
                }
                // If sample rate is not ready yet, we'll update during prepareToPlay
            }
            break;
            
        case EffectType::Distortion:
            if (paramIndex == 0) // Drive amount
            {
                // Store the normalized value (0-1)
                distortionDriveValue = value;
                
                // Map to actual drive amount (1-25)
                distortionDriveAmount = juce::jmap(value, 0.0f, 1.0f, 1.0f, 25.0f);
                
                // Update the static drive amount
                currentDriveAmount = distortionDriveAmount;
                
                // Use the static function (no capture)
                distortion.functionToUse = &staticDistortionFunction;
            }
            break;
            
        case EffectType::Chorus:
            if (paramIndex == 0) // Mix
            {
                // Store the value in our member variable and set in chorus
                chorusMixValue = value;
                chorus->setMix(value);
            }
            break;
    }
}

float EffectsProcessor::getEffectParameter(EffectType effect, int paramIndex) const
{
    switch (effect)
    {
        case EffectType::Reverb:
            if (paramIndex == 0)
                return reverb.getParameters().roomSize;
            break;
            
        case EffectType::Delay:
            if (paramIndex == 0)
                return juce::jmap(delayTime, 0.1f, 2.0f, 0.0f, 1.0f);
            else if (paramIndex == 1)
                return delayFeedbackGain;
            break;
            
        case EffectType::PitchShift:
            if (paramIndex == 0)
                return juce::jmap(pitchShiftSemitones, -12.0f, 12.0f, 0.0f, 1.0f);
            break;
            
        case EffectType::Filter:
            if (paramIndex == 0)
                return filterCutoffValue; // Return stored normalized value
            break;
            
        case EffectType::Distortion:
            if (paramIndex == 0)
                return distortionDriveValue; // Return stored normalized value
            break;
            
        case EffectType::Chorus:
            if (paramIndex == 0)
                return chorusMixValue; // Return our stored value instead of calling non-existent getMix()
            break;
    }
    
    return 0.0f;
}

//==============================================================================
void EffectsProcessor::saveToXml(juce::XmlElement* xml) const
{
    if (xml == nullptr)
        return;
        
    // Save effect states
    for (size_t i = 0; i < effectEnabled.size(); ++i)
    {
        xml->setAttribute("effect" + juce::String(i) + "Enabled", effectEnabled[i]);
        // Save parameters
        xml->setAttribute("effect" + juce::String(i) + "Param0", 
                        getEffectParameter(static_cast<EffectType>(i), 0));
        xml->setAttribute("effect" + juce::String(i) + "Param1",
                        getEffectParameter(static_cast<EffectType>(i), 1));
    }
}

void EffectsProcessor::loadFromXml(const juce::XmlElement* xml)
{
    if (xml == nullptr)
        return;
        
    // Load effect states
    for (size_t i = 0; i < effectEnabled.size(); ++i)
    {
        enableEffect(static_cast<EffectType>(i), 
                    xml->getBoolAttribute("effect" + juce::String(i) + "Enabled", false));
        
        // Load parameters
        setEffectParameter(static_cast<EffectType>(i), 0,
                          static_cast<float>(xml->getDoubleAttribute("effect" + juce::String(i) + "Param0", 0.0)));
        setEffectParameter(static_cast<EffectType>(i), 1,
                          static_cast<float>(xml->getDoubleAttribute("effect" + juce::String(i) + "Param1", 0.0)));
    }
}

//==============================================================================
void EffectsProcessor::updateReverbSettings()
{
    juce::Reverb::Parameters params;
    params.roomSize = 0.5f;
    params.damping = 0.5f;
    params.wetLevel = 0.33f;
    params.dryLevel = 0.4f;
    params.width = 1.0f;
    params.freezeMode = 0.0f;
    reverb.setParameters(params);
}

void EffectsProcessor::updateDelaySettings()
{
    if (currentSampleRate > 0.0)
    {
        int delaySamples = static_cast<int>(delayTime * currentSampleRate);
        delay.setDelay(delaySamples);
        delayFeedback.setGainDecibels(-6.0f); // -6dB default feedback
    }
}

void EffectsProcessor::updatePitchSettings()
{
    // Basic pitch shift setup - we'll implement this later
    pitchBuffer.setSize(2, currentBlockSize * 4);
}

void EffectsProcessor::updateFilterSettings()
{
    if (currentSampleRate <= 0.0)
        currentSampleRate = 44100.0; // Use a safe default if not initialized
        
    try {
        // Map normalized value to frequency range
        float frequency = juce::jmap(filterCutoffValue, 0.0f, 1.0f, 20.0f, 20000.0f);
        
        // Ensure value is in valid range
        frequency = juce::jlimit(20.0f, 20000.0f, frequency);
        
        // Create new filter coefficients
        filter.coefficients = juce::dsp::IIR::Coefficients<float>::makeFirstOrderLowPass(
            currentSampleRate, frequency);
            
        juce::Logger::writeToLog("Filter updated: " + juce::String(frequency) + " Hz");
    }
    catch (const std::exception& e) {
        // If creation fails, use a safe default
        juce::Logger::writeToLog("Error creating filter: " + juce::String(e.what()));
        
        filter.coefficients = juce::dsp::IIR::Coefficients<float>::makeFirstOrderLowPass(
            currentSampleRate, 1000.0f);
    }
}

void EffectsProcessor::updateDistortionSettings()
{
    // Use the stored normalized value
    distortionDriveAmount = juce::jmap(distortionDriveValue, 0.0f, 1.0f, 1.0f, 25.0f);
    
    // Update the static drive amount
    currentDriveAmount = distortionDriveAmount;
    
    // Use the static function (no capture)
    distortion.functionToUse = &staticDistortionFunction;
}

void EffectsProcessor::updateChorusSettings()
{
    if (chorus)
    {
        chorus->setRate(1.0f);     // 1 Hz rate
        chorus->setDepth(0.25f);   // 25% depth
        chorus->setCentreDelay(7.0f); // 7ms centre delay
        chorus->setFeedback(0.2f); // 20% feedback
        chorus->setMix(0.5f);      // 50/50 dry/wet mix
        chorusMixValue = 0.5f;     // Also update our tracking variable
    }
}

void EffectsProcessor::pitchShiftAudio(juce::AudioBuffer<float>& buffer)
{
    // Implement a basic pitch shifter using overlap-add granular synthesis
    // This is a placeholder - we'll implement proper pitch shifting later
    buffer.applyGain(0.8f);
}