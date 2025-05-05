#include "VoCoderEffect.h"
#include <cmath>

namespace VirtualLoopStationEffects
{

VoCoderEffect::VoCoderEffect(juce::AudioProcessorValueTreeState& apvts)
    : BaseEffect(apvts)
{
    // Store parameter pointers - don't copy atomic values
    carrierSourceParam = processorState.getRawParameterValue("VoCoderCarrierSource");
    toneParam = processorState.getRawParameterValue("VoCoderTone");
    attackParam = processorState.getRawParameterValue("VoCoderAttack");
    modSensitivityParam = processorState.getRawParameterValue("VoCoderModSensitivity");
    balanceParam = processorState.getRawParameterValue("VoCoderBalance");
    carrierThruParam = processorState.getRawParameterValue("VoCoderCarrierThru");
    
    // Initialize cached values with null checks
    updateLocalValues();
    
    // Initialize filter arrays
    bandpassFiltersModulator.resize(numBands);
    bandpassFiltersCarrier.resize(numBands);
    envelopeFollowers.resize(numBands, 0.0f);
    envelopeSmoothing.resize(numBands, 0.0f);
    
    for (int i = 0; i < numBands; ++i)
    {
        bandpassFiltersModulator[i] = std::make_unique<juce::IIRFilter>();
        bandpassFiltersCarrier[i] = std::make_unique<juce::IIRFilter>();
    }
    
    // Initialize tone filter
    toneFilter = std::make_unique<juce::IIRFilter>();
    
    // Initialize track buffers
    for (int i = 0; i < 5; ++i)
    {
        trackBufferReady[i] = false;
    }
    
    // Register parameter listeners
    processorState.addParameterListener("VoCoderCarrierSource", this);
    processorState.addParameterListener("VoCoderTone", this);
    processorState.addParameterListener("VoCoderAttack", this);
    processorState.addParameterListener("VoCoderModSensitivity", this);
    processorState.addParameterListener("VoCoderBalance", this);
    processorState.addParameterListener("VoCoderCarrierThru", this);
    
    juce::Logger::writeToLog("VoCoderEffect initialized");
}

VoCoderEffect::~VoCoderEffect()
{
    processorState.removeParameterListener("VoCoderCarrierSource", this);
    processorState.removeParameterListener("VoCoderTone", this);
    processorState.removeParameterListener("VoCoderAttack", this);
    processorState.removeParameterListener("VoCoderModSensitivity", this);
    processorState.removeParameterListener("VoCoderBalance", this);
    processorState.removeParameterListener("VoCoderCarrierThru", this);
}

void VoCoderEffect::prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn)
{
    sampleRate = sampleRateIn;
    numChannels = numChannelsIn;
    
    juce::Logger::writeToLog("VoCoderEffect::prepareToPlay - sampleRate: " + 
                           juce::String(sampleRate) + ", channels: " + 
                           juce::String(numChannels));
    
    // Initialize audio buffers
    carrierBuffer.setSize(numChannels, samplesPerBlock);
    modulatorBuffer.setSize(numChannels, samplesPerBlock);
    
    // Initialize track buffers
    for (auto& buffer : trackBuffers)
    {
        buffer.setSize(numChannels, samplesPerBlock);
        buffer.clear();
    }
    
    // Update filter coefficients
    updateFilters();
    
    // Reset the effect
    reset();
}

void VoCoderEffect::processBlock(juce::AudioBuffer<float>& buffer)
{
    // Make a copy of the input for dry/wet mixing
    juce::AudioBuffer<float> dryBuffer(buffer.getNumChannels(), buffer.getNumSamples());
    dryBuffer.makeCopyOf(buffer);
    
    // Set up modulator (input signal)
    modulatorBuffer.makeCopyOf(buffer);
    
    // Determine carrier source and prepare carrier buffer
    carrierBuffer.clear();
    
    bool hasCarrier = false;
    
    // Handle different carrier sources
    if (carrierSourceValue >= TRACK1 && carrierSourceValue <= TRACK5)
    {
        // Use track as carrier
        int trackIndex = carrierSourceValue - TRACK1;
        if (trackIndex >= 0 && trackIndex < 5 && trackBufferReady[trackIndex])
        {
            // Copy the track audio to carrier buffer
            carrierBuffer.makeCopyOf(trackBuffers[trackIndex]);
            hasCarrier = true;
        }
    }
    else
    {
        // For direct input carriers, use the input buffer
        carrierBuffer.makeCopyOf(buffer);
        hasCarrier = true;
    }
    
    // If no carrier available, just apply dry/wet mix and return
    if (!hasCarrier)
    {
        // Apply balance (dry/wet mix)
        float wetMix = balanceValue / 100.0f;
        float dryMix = 1.0f - wetMix;
        
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            buffer.applyGain(channel, 0, buffer.getNumSamples(), dryMix);
        }
        
        return;
    }
    
    // Apply bandpass filters to both modulator and carrier
    applyBandpassFilters(modulatorBuffer, bandpassFiltersModulator);
    applyBandpassFilters(carrierBuffer, bandpassFiltersCarrier);
    
    // Calculate envelope followers from modulator
    calculateEnvelopeFollowers(modulatorBuffer);
    
    // Apply gain modulation based on envelopes
    applyGainStages(carrierBuffer);
    
    // Apply tone filter
    applyToneFilter(carrierBuffer);
    
    // Apply balance (dry/wet mix)
    float wetMix = balanceValue / 100.0f;
    float dryMix = 1.0f - wetMix;
    
    // Mix the vocoded (carrier) signal with dry signal
    buffer.clear();
    
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        // Add dry signal
        buffer.addFrom(channel, 0, dryBuffer, channel, 0, buffer.getNumSamples(), dryMix);
        
        // Add vocoded (carrier) signal
        buffer.addFrom(channel, 0, carrierBuffer, channel, 0, buffer.getNumSamples(), wetMix);
    }
    
    // Handle carrier thru if enabled (and applicable)
    if (carrierThruEnabled && carrierSourceValue < TRACK1)
    {
        // For direct input carriers (not tracks), mix in some of the original carrier
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            buffer.addFrom(channel, 0, dryBuffer, channel, 0, buffer.getNumSamples(), 0.3f); // Add 30% of original input
        }
    }
}

void VoCoderEffect::reset()
{
    // Reset all filters
    for (auto& filter : bandpassFiltersModulator)
    {
        if (filter != nullptr)
            filter->reset();
    }
    
    for (auto& filter : bandpassFiltersCarrier)
    {
        if (filter != nullptr)
            filter->reset();
    }
    
    if (toneFilter != nullptr)
        toneFilter->reset();
    
    // Reset envelope followers
    std::fill(envelopeFollowers.begin(), envelopeFollowers.end(), 0.0f);
    std::fill(envelopeSmoothing.begin(), envelopeSmoothing.end(), 0.0f);
    
    // Clear buffers
    carrierBuffer.clear();
    modulatorBuffer.clear();
}

void VoCoderEffect::parameterChanged(const juce::String& parameterID, float newValue)
{
    juce::Logger::writeToLog(
        "VoCoderEffect::parameterChanged - ID: " + parameterID +
        ", Value: " + juce::String(newValue));

    if (parameterID == "VoCoderCarrierSource")
    {
        carrierSourceValue = static_cast<int>(newValue);
    }
    else if (parameterID == "VoCoderTone")
    {
        toneValue = static_cast<int>(newValue);
        updateFilters();
    }
    else if (parameterID == "VoCoderAttack")
    {
        attackValue = static_cast<int>(newValue);
    }
    else if (parameterID == "VoCoderModSensitivity")
    {
        modSensitivityValue = static_cast<int>(newValue);
    }
    else if (parameterID == "VoCoderBalance")
    {
        balanceValue = static_cast<int>(newValue);
    }
    else if (parameterID == "VoCoderCarrierThru")
    {
        carrierThruEnabled = newValue > 0.5f;
    }
}

void VoCoderEffect::updateLocalValues()
{
    // Safely update local values from atomic parameters with null checks
    if (carrierSourceParam) carrierSourceValue = static_cast<int>(*carrierSourceParam);
    if (toneParam) toneValue = static_cast<int>(*toneParam);
    if (attackParam) attackValue = static_cast<int>(*attackParam);
    if (modSensitivityParam) modSensitivityValue = static_cast<int>(*modSensitivityParam);
    if (balanceParam) balanceValue = static_cast<int>(*balanceParam);
    if (carrierThruParam) carrierThruEnabled = *carrierThruParam > 0.5f;
}

void VoCoderEffect::updateFilters()
{
    if (sampleRate <= 0.0)
        return;
    
    // Create logarithmically spaced filter bands
    float minFreq = 200.0f;
    float maxFreq = 8000.0f;
    float q = 1.0f;
    
    for (int i = 0; i < numBands; ++i)
    {
        float ratio = static_cast<float>(i) / (numBands - 1);
        float freq = minFreq * std::pow(maxFreq / minFreq, ratio);
        
        // Bandpass filter coefficients
        if (bandpassFiltersModulator[i] != nullptr)
            bandpassFiltersModulator[i]->setCoefficients(juce::IIRCoefficients::makeBandPass(sampleRate, freq, q));
        
        if (bandpassFiltersCarrier[i] != nullptr)
            bandpassFiltersCarrier[i]->setCoefficients(juce::IIRCoefficients::makeBandPass(sampleRate, freq, q));
    }
    
    // Configure tone filter based on toneValue
    if (toneFilter != nullptr)
    {
        float toneNormalized = toneValue / 50.0f; // Range: -1.0 to 1.0
        
        if (toneNormalized > 0.0f)
        {
            // Boost high frequencies
            toneFilter->setCoefficients(juce::IIRCoefficients::makeHighShelf(sampleRate, 2000.0f, 0.7f, 1.0f + toneNormalized * 3.0f));
        }
        else if (toneNormalized < 0.0f)
        {
            // Boost low frequencies
            toneFilter->setCoefficients(juce::IIRCoefficients::makeLowShelf(sampleRate, 800.0f, 0.7f, 1.0f - toneNormalized * 3.0f));
        }
        else
        {
            // Flat response (passthrough)
            toneFilter->setCoefficients(juce::IIRCoefficients::makeAllPass(sampleRate, 1000.0f));
        }
    }
}

void VoCoderEffect::applyBandpassFilters(juce::AudioBuffer<float>& buffer, std::vector<std::unique_ptr<juce::IIRFilter>>& filters)
{
    // Ensure we have enough filters for the number of bands
    if (filters.size() < static_cast<size_t>(numBands))
        return;
    
    // Create a temporary buffer for summing the filtered bands
    juce::AudioBuffer<float> tempBuffer(buffer.getNumChannels(), buffer.getNumSamples());
    tempBuffer.clear();
    
    // Process each band
    for (int band = 0; band < numBands; ++band)
    {
        // Create another temporary buffer for this band
        juce::AudioBuffer<float> bandBuffer(buffer.getNumChannels(), buffer.getNumSamples());
        bandBuffer.makeCopyOf(buffer);
        
        // Apply bandpass filter to this band
        for (int channel = 0; channel < bandBuffer.getNumChannels(); ++channel)
        {
            float* channelData = bandBuffer.getWritePointer(channel);
            
            if (filters[band] != nullptr)
            {
                for (int i = 0; i < bandBuffer.getNumSamples(); ++i)
                {
                    channelData[i] = filters[band]->processSingleSampleRaw(channelData[i]);
                }
            }
        }
        
        // Add filtered band to the output
        for (int channel = 0; channel < tempBuffer.getNumChannels(); ++channel)
        {
            tempBuffer.addFrom(channel, 0, bandBuffer, channel, 0, bandBuffer.getNumSamples());
        }
    }
    
    // Copy the summed bands back to the original buffer
    buffer.makeCopyOf(tempBuffer);
}

void VoCoderEffect::calculateEnvelopeFollowers(const juce::AudioBuffer<float>& modulatorBuffer)
{
    // For each band, calculate the envelope of the modulator
    for (int band = 0; band < numBands; ++band)
    {
        // Create a temporary buffer for this band
        juce::AudioBuffer<float> bandBuffer(modulatorBuffer.getNumChannels(), modulatorBuffer.getNumSamples());
        bandBuffer.makeCopyOf(modulatorBuffer);
        
        // Apply bandpass filter to isolate this frequency band
        for (int channel = 0; channel < bandBuffer.getNumChannels(); ++channel)
        {
            float* channelData = bandBuffer.getWritePointer(channel);
            
            if (bandpassFiltersModulator[band] != nullptr)
            {
                for (int i = 0; i < bandBuffer.getNumSamples(); ++i)
                {
                    channelData[i] = bandpassFiltersModulator[band]->processSingleSampleRaw(channelData[i]);
                }
            }
        }
        
        // Calculate the RMS level for this band
        float rmsLevel = 0.0f;
        for (int channel = 0; channel < bandBuffer.getNumChannels(); ++channel)
        {
            rmsLevel += bandBuffer.getRMSLevel(channel, 0, bandBuffer.getNumSamples());
        }
        rmsLevel /= bandBuffer.getNumChannels();
        
        // Apply attack smoothing based on attackValue
        float attackFactor = juce::jmap(static_cast<float>(attackValue), 0.0f, 100.0f, 0.9f, 0.995f);
        envelopeSmoothing[band] = attackFactor * envelopeSmoothing[band] + (1.0f - attackFactor) * rmsLevel;
        
        // Apply modulation sensitivity
        float modSensitivityFactor = juce::jmap(static_cast<float>(modSensitivityValue), -50.0f, 50.0f, 0.5f, 2.0f);
        envelopeFollowers[band] = std::pow(envelopeSmoothing[band], modSensitivityFactor);
    }
}

void VoCoderEffect::applyGainStages(juce::AudioBuffer<float>& carrierBuffer)
{
    // Create a temporary buffer for the output
    juce::AudioBuffer<float> outputBuffer(carrierBuffer.getNumChannels(), carrierBuffer.getNumSamples());
    outputBuffer.clear();
    
    // Process each band
    for (int band = 0; band < numBands; ++band)
    {
        // Create a temporary buffer for this band
        juce::AudioBuffer<float> bandBuffer(carrierBuffer.getNumChannels(), carrierBuffer.getNumSamples());
        bandBuffer.makeCopyOf(carrierBuffer);
        
        // Apply bandpass filter to isolate this frequency band
        for (int channel = 0; channel < bandBuffer.getNumChannels(); ++channel)
        {
            float* channelData = bandBuffer.getWritePointer(channel);
            
            if (bandpassFiltersCarrier[band] != nullptr)
            {
                for (int i = 0; i < bandBuffer.getNumSamples(); ++i)
                {
                    channelData[i] = bandpassFiltersCarrier[band]->processSingleSampleRaw(channelData[i]);
                }
            }
        }
        
        // Apply envelope modulation
        float envelopeGain = envelopeFollowers[band] * 4.0f; // Amplify for more pronounced effect
        bandBuffer.applyGain(envelopeGain);
        
        // Add to the output buffer
        for (int channel = 0; channel < outputBuffer.getNumChannels(); ++channel)
        {
            outputBuffer.addFrom(channel, 0, bandBuffer, channel, 0, bandBuffer.getNumSamples());
        }
    }
    
    // Copy the processed output back to the carrier buffer
    carrierBuffer.makeCopyOf(outputBuffer);
}

void VoCoderEffect::applyToneFilter(juce::AudioBuffer<float>& buffer)
{
    if (toneFilter == nullptr)
        return;
    
    // Apply tone filter to the whole buffer
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        float* channelData = buffer.getWritePointer(channel);
        
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            channelData[i] = toneFilter->processSingleSampleRaw(channelData[i]);
        }
    }
}

bool VoCoderEffect::isCarrierSourceTracks() const
{
    return (carrierSourceValue >= TRACK1 && carrierSourceValue <= TRACK5);
}

void VoCoderEffect::setTrackAudioBuffer(int trackIndex, const juce::AudioBuffer<float>& trackBuffer)
{
    // Check for valid track index
    if (trackIndex < 0 || trackIndex >= 5)
        return;
    
    // Store the track audio in our buffer
    if (trackBuffer.getNumSamples() > 0 && trackBuffer.getNumChannels() > 0)
    {
        trackBuffers[trackIndex].makeCopyOf(trackBuffer);
        trackBufferReady[trackIndex] = true;
    }
    else
    {
        trackBufferReady[trackIndex] = false;
    }
}

void VoCoderEffect::setParameterValue(int paramIndex, float normalizedValue)
{
    juce::Logger::writeToLog(
        "VoCoderEffect::setParameterValue - Index: " +
        juce::String(paramIndex) + ", Value: " + juce::String(normalizedValue));

    try {
        switch (paramIndex)
        {
            case 0: // Carrier Source (enum)
                {
                    int sourceValue = static_cast<int>(normalizedValue * 10.0f + 0.5f); // 0-10 for 11 possible sources
                    carrierSourceValue = juce::jlimit(0, 10, sourceValue);
                    juce::Logger::writeToLog("Carrier Source set to: " + juce::String(carrierSourceValue));
                }
                break;
                
            case 1: // Tone
                {
                    toneValue = juce::jmap(normalizedValue, 0.0f, 1.0f, -50.0f, 50.0f);
                    updateFilters();
                    juce::Logger::writeToLog("Tone set to: " + juce::String(toneValue));
                }
                break;
                
            case 2: // Attack
                {
                    attackValue = juce::jmap(normalizedValue, 0.0f, 1.0f, 0.0f, 100.0f);
                    juce::Logger::writeToLog("Attack set to: " + juce::String(attackValue));
                }
                break;
                
            case 3: // Modulation Sensitivity
                {
                    modSensitivityValue = juce::jmap(normalizedValue, 0.0f, 1.0f, -50.0f, 50.0f);
                    juce::Logger::writeToLog("Mod Sensitivity set to: " + juce::String(modSensitivityValue));
                }
                break;
                
            case 4: // Balance
                {
                    balanceValue = juce::jmap(normalizedValue, 0.0f, 1.0f, 0.0f, 100.0f);
                    juce::Logger::writeToLog("Balance set to: " + juce::String(balanceValue));
                }
                break;
                
            case 5: // Carrier Thru
                {
                    carrierThruEnabled = normalizedValue > 0.5f;
                    juce::Logger::writeToLog("Carrier Thru set to: " + juce::String(carrierThruEnabled ? "ON" : "OFF"));
                }
                break;
                
            default:
                juce::Logger::writeToLog("WARNING: Unknown parameter index: " + juce::String(paramIndex));
                return;
        }
    }
    catch (std::exception& e)
    {
        juce::Logger::writeToLog("ERROR in setParameterValue: " + juce::String(e.what()));
    }
}

float VoCoderEffect::getParameterValue(int paramIndex) const
{
    switch (paramIndex)
    {
        case 0: // Carrier Source
            return static_cast<float>(carrierSourceValue) / 10.0f; // Convert from 0-10 to 0-1
            
        case 1: // Tone
            return juce::jmap(static_cast<float>(toneValue), -50.0f, 50.0f, 0.0f, 1.0f);
            
        case 2: // Attack
            return static_cast<float>(attackValue) / 100.0f; // Convert from 0-100 to 0-1
            
        case 3: // Modulation Sensitivity
            return juce::jmap(static_cast<float>(modSensitivityValue), -50.0f, 50.0f, 0.0f, 1.0f);
            
        case 4: // Balance
            return static_cast<float>(balanceValue) / 100.0f; // Convert from 0-100 to 0-1
            
        case 5: // Carrier Thru
            return carrierThruEnabled ? 1.0f : 0.0f;
            
        default:
            return 0.0f;
    }
}

} // namespace VirtualLoopStationEffects
