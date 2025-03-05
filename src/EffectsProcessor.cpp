/*
  ==============================================================================

    EffectsProcessor.cpp
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Implementation of the effects processor

  ==============================================================================
*/

#include "EffectsProcessor.h"

//==============================================================================
EffectsProcessor::EffectsProcessor()
{
    // Initialize reverb parameters
    reverb.params.roomSize = 0.5f;
    reverb.params.damping = 0.5f;
    reverb.params.wetLevel = 0.33f;
    reverb.params.dryLevel = 0.7f;
    reverb.params.width = 1.0f;
    reverb.processor.setParameters(reverb.params);
    
    // Initialize filter
    filter.filter.setType(juce::dsp::StateVariableTPTFilterType::lowpass);
    filter.filter.setResonance(filter.resonance);
    filter.filter.setCutoffFrequency(filter.frequency);
    
    // Initialize pitch shifter
    // pitchShifter.processor.get<0>().setFrequency(440.0f);
    
    // Initialize chorus
    chorus.processor.setCentreDelay(chorus.centreDelay);
    chorus.processor.setRate(chorus.rate);
    chorus.processor.setDepth(chorus.depth);
    chorus.processor.setFeedback(chorus.feedback);
    chorus.processor.setMix(chorus.mix);
}

EffectsProcessor::~EffectsProcessor()
{
}

//==============================================================================
void EffectsProcessor::prepareToPlay(int samplesPerBlockExpected, double sampleRate)
{
    // Set up DSP process spec
    processSpec.maximumBlockSize = samplesPerBlockExpected;
    processSpec.numChannels = 2;  // Stereo processing
    processSpec.sampleRate = sampleRate;
    
    // Prepare DSP modules
    filter.filter.prepare(processSpec);
    // pitchShifter.processor.prepare(processSpec);
    chorus.processor.prepare(processSpec);
    
    // Update sample rate for effects that need it
    pitchShifter.sampleRate = sampleRate;
    delay.sampleRate = sampleRate;
    
    // Prepare delay buffer
    delay.delayBufferLength = static_cast<int>(2.0 * sampleRate); // 2 seconds max delay
    delay.delayBuffer.setSize(2, delay.delayBufferLength);
    delay.delayBuffer.clear();
    delay.delayWritePosition = 0;
}

void EffectsProcessor::process(juce::AudioBuffer<float>& buffer)
{
    // Apply active effects in the chain
    if (reverb.enabled)
        applyReverb(buffer);
    
    if (delay.enabled)
        applyDelay(buffer);
    
    if (pitchShifter.enabled)
        applyPitchShift(buffer);
    
    if (filter.enabled)
        applyFilter(buffer);
    
    if (distortion.enabled)
        applyDistortion(buffer);
    
    if (chorus.enabled)
        applyChorus(buffer);
}

void EffectsProcessor::releaseResources()
{
    // Clean up resources
    delay.delayBuffer.setSize(0, 0);
}

//==============================================================================
// Effect application methods

void EffectsProcessor::applyReverb(juce::AudioBuffer<float>& buffer)
{
    // Apply reverb to each channel
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        reverb.processor.processMono(buffer.getWritePointer(channel), buffer.getNumSamples());
    }
}

void EffectsProcessor::applyDelay(juce::AudioBuffer<float>& buffer)
{
    const int bufferLength = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    const int delayInSamples = static_cast<int>(delay.delayTime * delay.sampleRate);
    
    // Process each channel
    for (int channel = 0; channel < numChannels; ++channel)
    {
        float* channelData = buffer.getWritePointer(channel);
        float* delayData = delay.delayBuffer.getWritePointer(channel);
        
        for (int i = 0; i < bufferLength; ++i)
        {
            // Calculate read position for delay
            const int readPosition = (delay.delayWritePosition + delay.delayBufferLength - delayInSamples) % delay.delayBufferLength;
            
            // Read the delayed sample
            const float delaySample = delayData[readPosition];
            
            // Mix dry and wet signal
            const float drySample = channelData[i];
            channelData[i] = drySample * (1.0f - delay.mix) + delaySample * delay.mix;
            
            // Write to delay buffer with feedback
            delayData[delay.delayWritePosition] = drySample + delaySample * delay.feedback;
            
            // Update delay write position
            delay.delayWritePosition = (delay.delayWritePosition + 1) % delay.delayBufferLength;
        }
    }
}

void EffectsProcessor::applyPitchShift(juce::AudioBuffer<float>& buffer)
{
    // This is a simplified pitch shift implementation
    // A real-world implementation would use more sophisticated algorithms like PSOLA or phase vocoder
    
    // Convert buffer to AudioBlock for DSP processing
    juce::dsp::AudioBlock<float> block(buffer);
    juce::dsp::ProcessContextReplacing<float> context(block);
    
    // Update pitch shifter frequency based on semitones
    float pitchRatio = std::pow(2.0f, pitchShifter.semitones / 12.0f);
    // pitchShifter.processor.get<0>().setFrequency(pitchRatio); // TODO: fix not working pritchShifter doestn have .processor
    
    // Configure resampler ratio (this example assumes you have set up your resampler appropriately)
    // resampler.setResamplingRatio(pitchRatio);
    

    // Process the audio block
    // pitchShifter.processor.process(context);
}

void EffectsProcessor::applyFilter(juce::AudioBuffer<float>& buffer)
{
    // Update filter parameters
    switch (filter.type)
    {
        case 0:
            filter.filter.setType(juce::dsp::StateVariableTPTFilterType::lowpass);
            break;
        case 1:
            filter.filter.setType(juce::dsp::StateVariableTPTFilterType::highpass);
            break;
        case 2:
            filter.filter.setType(juce::dsp::StateVariableTPTFilterType::bandpass);
            break;
    }
    
    filter.filter.setCutoffFrequency(filter.frequency);
    filter.filter.setResonance(filter.resonance);
    
    // Convert buffer to AudioBlock for DSP processing
    juce::dsp::AudioBlock<float> block(buffer);
    juce::dsp::ProcessContextReplacing<float> context(block);
    
    // Process the audio block
    filter.filter.process(context);
}

void EffectsProcessor::applyDistortion(juce::AudioBuffer<float>& buffer)
{
    // Apply distortion to each sample
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        float* channelData = buffer.getWritePointer(channel);
        
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            channelData[i] = distortion.processSample(channelData[i]);
        }
    }
}

void EffectsProcessor::applyChorus(juce::AudioBuffer<float>& buffer)
{
    // Update chorus parameters
    chorus.processor.setCentreDelay(chorus.centreDelay);
    chorus.processor.setRate(chorus.rate);
    chorus.processor.setDepth(chorus.depth);
    chorus.processor.setFeedback(chorus.feedback);
    chorus.processor.setMix(chorus.mix);
    
    // Convert buffer to AudioBlock for DSP processing
    juce::dsp::AudioBlock<float> block(buffer);
    juce::dsp::ProcessContextReplacing<float> context(block);
    
    // Process the audio block
    chorus.processor.process(context);
}

//==============================================================================
// Effects management

void EffectsProcessor::enableEffect(EffectType effect, bool enable)
{
    switch (effect)
    {
        case EffectType::Reverb:
            reverb.enabled = enable;
            break;
            
        case EffectType::Delay:
            delay.enabled = enable;
            break;
            
        case EffectType::PitchShift:
            pitchShifter.enabled = enable;
            break;
            
        case EffectType::Filter:
            filter.enabled = enable;
            break;
            
        case EffectType::Distortion:
            distortion.enabled = enable;
            break;
            
        case EffectType::Chorus:
            chorus.enabled = enable;
            break;
    }
}

bool EffectsProcessor::isEffectEnabled(EffectType effect) const
{
    switch (effect)
    {
        case EffectType::Reverb:
            return reverb.enabled;
            
        case EffectType::Delay:
            return delay.enabled;
            
        case EffectType::PitchShift:
            return pitchShifter.enabled;
            
        case EffectType::Filter:
            return filter.enabled;
            
        case EffectType::Distortion:
            return distortion.enabled;
            
        case EffectType::Chorus:
            return chorus.enabled;
    }
    
    return false;
}

void EffectsProcessor::setEffectParameter(EffectType effect, int paramIndex, float value)
{
    switch (effect)
    {
        case EffectType::Reverb:
            switch (paramIndex)
            {
                case 0: // Room Size
                    reverb.params.roomSize = juce::jlimit(0.0f, 1.0f, value);
                    break;
                case 1: // Damping
                    reverb.params.damping = juce::jlimit(0.0f, 1.0f, value);
                    break;
                case 2: // Wet Level
                    reverb.params.wetLevel = juce::jlimit(0.0f, 1.0f, value);
                    break;
                case 3: // Dry Level
                    reverb.params.dryLevel = juce::jlimit(0.0f, 1.0f, value);
                    break;
                case 4: // Width
                    reverb.params.width = juce::jlimit(0.0f, 1.0f, value);
                    break;
            }
            reverb.processor.setParameters(reverb.params);
            break;
            
        case EffectType::Delay:
            switch (paramIndex)
            {
                case 0: // Delay Time
                    delay.delayTime = juce::jlimit(0.01f, 2.0f, value);
                    break;
                case 1: // Feedback
                    delay.feedback = juce::jlimit(0.0f, 0.95f, value);
                    break;
                case 2: // Mix
                    delay.mix = juce::jlimit(0.0f, 1.0f, value);
                    break;
            }
            break;
            
        case EffectType::PitchShift:
            switch (paramIndex)
            {
                case 0: // Semitones
                    pitchShifter.semitones = juce::jlimit(-12.0f, 12.0f, value);
                    break;
            }
            break;
            
        case EffectType::Filter:
            switch (paramIndex)
            {
                case 0: // Frequency
                    filter.frequency = juce::jlimit(20.0f, 20000.0f, value);
                    break;
                case 1: // Resonance
                    filter.resonance = juce::jlimit(0.1f, 8.0f, value);
                    break;
                case 2: // Type (0=lowpass, 1=highpass, 2=bandpass)
                    filter.type = juce::jlimit(0, 2, static_cast<int>(value));
                    break;
            }
            break;
            
        case EffectType::Distortion:
            switch (paramIndex)
            {
                case 0: // Drive
                    distortion.drive = juce::jlimit(0.0f, 1.0f, value);
                    break;
                case 1: // Mix
                    distortion.mix = juce::jlimit(0.0f, 1.0f, value);
                    break;
            }
            break;
            
        case EffectType::Chorus:
            switch (paramIndex)
            {
                case 0: // Rate
                    chorus.rate = juce::jlimit(0.1f, 10.0f, value);
                    break;
                case 1: // Depth
                    chorus.depth = juce::jlimit(0.0f, 1.0f, value);
                    break;
                case 2: // Centre Delay
                    chorus.centreDelay = juce::jlimit(1.0f, 100.0f, value);
                    break;
                case 3: // Feedback
                    chorus.feedback = juce::jlimit(0.0f, 0.9f, value);
                    break;
                case 4: // Mix
                    chorus.mix = juce::jlimit(0.0f, 1.0f, value);
                    break;
            }
            break;
    }
}

float EffectsProcessor::getEffectParameter(EffectType effect, int paramIndex) const
{
    switch (effect)
    {
        case EffectType::Reverb:
            switch (paramIndex)
            {
                case 0: return reverb.params.roomSize;
                case 1: return reverb.params.damping;
                case 2: return reverb.params.wetLevel;
                case 3: return reverb.params.dryLevel;
                case 4: return reverb.params.width;
            }
            break;
            
        case EffectType::Delay:
            switch (paramIndex)
            {
                case 0: return delay.delayTime;
                case 1: return delay.feedback;
                case 2: return delay.mix;
            }
            break;
            
        case EffectType::PitchShift:
            switch (paramIndex)
            {
                case 0: return pitchShifter.semitones;
            }
            break;
            
        case EffectType::Filter:
            switch (paramIndex)
            {
                case 0: return filter.frequency;
                case 1: return filter.resonance;
                case 2: return static_cast<float>(filter.type);
            }
            break;
            
        case EffectType::Distortion:
            switch (paramIndex)
            {
                case 0: return distortion.drive;
                case 1: return distortion.mix;
            }
            break;
            
        case EffectType::Chorus:
            switch (paramIndex)
            {
                case 0: return chorus.rate;
                case 1: return chorus.depth;
                case 2: return chorus.centreDelay;
                case 3: return chorus.feedback;
                case 4: return chorus.mix;
            }
            break;
    }
    
    return 0.0f;
}

//==============================================================================
// XML serialization

void EffectsProcessor::saveToXml(juce::XmlElement* xml) const
{
    // Save reverb settings
    auto* reverbXml = xml->createNewChildElement("Effect");
    reverbXml->setAttribute("type", "Reverb");
    reverbXml->setAttribute("enabled", reverb.enabled);
    reverbXml->setAttribute("roomSize", reverb.params.roomSize);
    reverbXml->setAttribute("damping", reverb.params.damping);
    reverbXml->setAttribute("wetLevel", reverb.params.wetLevel);
    reverbXml->setAttribute("dryLevel", reverb.params.dryLevel);
    reverbXml->setAttribute("width", reverb.params.width);
    
    // Save delay settings
    auto* delayXml = xml->createNewChildElement("Effect");
    delayXml->setAttribute("type", "Delay");
    delayXml->setAttribute("enabled", delay.enabled);
    delayXml->setAttribute("delayTime", delay.delayTime);
    delayXml->setAttribute("feedback", delay.feedback);
    delayXml->setAttribute("mix", delay.mix);
    
    // Save pitch shift settings
    auto* pitchXml = xml->createNewChildElement("Effect");
    pitchXml->setAttribute("type", "PitchShift");
    pitchXml->setAttribute("enabled", pitchShifter.enabled);
    pitchXml->setAttribute("semitones", pitchShifter.semitones);
    
    // Save filter settings
    auto* filterXml = xml->createNewChildElement("Effect");
    filterXml->setAttribute("type", "Filter");
    filterXml->setAttribute("enabled", filter.enabled);
    filterXml->setAttribute("frequency", filter.frequency);
    filterXml->setAttribute("resonance", filter.resonance);
    filterXml->setAttribute("filterType", filter.type);
    
    // Save distortion settings
    auto* distortionXml = xml->createNewChildElement("Effect");
    distortionXml->setAttribute("type", "Distortion");
    distortionXml->setAttribute("enabled", distortion.enabled);
    distortionXml->setAttribute("drive", distortion.drive);
    distortionXml->setAttribute("mix", distortion.mix);
    
    // Save chorus settings
    auto* chorusXml = xml->createNewChildElement("Effect");
    chorusXml->setAttribute("type", "Chorus");
    chorusXml->setAttribute("enabled", chorus.enabled);
    chorusXml->setAttribute("rate", chorus.rate);
    chorusXml->setAttribute("depth", chorus.depth);
    chorusXml->setAttribute("centreDelay", chorus.centreDelay);
    chorusXml->setAttribute("feedback", chorus.feedback);
    chorusXml->setAttribute("mix", chorus.mix);
}

void EffectsProcessor::loadFromXml(const juce::XmlElement* xml)
{
    // Load each effect's settings from XML
    for (auto* effectXml : xml->getChildWithTagNameIterator("Effect"))
    {
        juce::String type = effectXml->getStringAttribute("type");
        
        if (type == "Reverb")
        {
            reverb.enabled = effectXml->getBoolAttribute("enabled", false);
            reverb.params.roomSize = effectXml->getDoubleAttribute("roomSize", 0.5);
            reverb.params.damping = effectXml->getDoubleAttribute("damping", 0.5);
            reverb.params.wetLevel = effectXml->getDoubleAttribute("wetLevel", 0.33);
            reverb.params.dryLevel = effectXml->getDoubleAttribute("dryLevel", 0.7);
            reverb.params.width = effectXml->getDoubleAttribute("width", 1.0);
            reverb.processor.setParameters(reverb.params);
        }
        else if (type == "Delay")
        {
            delay.enabled = effectXml->getBoolAttribute("enabled", false);
            delay.delayTime = effectXml->getDoubleAttribute("delayTime", 0.5);
            delay.feedback = effectXml->getDoubleAttribute("feedback", 0.4);
            delay.mix = effectXml->getDoubleAttribute("mix", 0.5);
        }
        else if (type == "PitchShift")
        {
            pitchShifter.enabled = effectXml->getBoolAttribute("enabled", false);
            pitchShifter.semitones = effectXml->getDoubleAttribute("semitones", 0.0);
        }
        else if (type == "Filter")
        {
            filter.enabled = effectXml->getBoolAttribute("enabled", false);
            filter.frequency = effectXml->getDoubleAttribute("frequency", 1000.0);
            filter.resonance = effectXml->getDoubleAttribute("resonance", 0.7);
            filter.type = effectXml->getIntAttribute("filterType", 0);
        }
        else if (type == "Distortion")
        {
            distortion.enabled = effectXml->getBoolAttribute("enabled", false);
            distortion.drive = effectXml->getDoubleAttribute("drive", 0.5);
            distortion.mix = effectXml->getDoubleAttribute("mix", 0.5);
        }
        else if (type == "Chorus")
        {
            chorus.enabled = effectXml->getBoolAttribute("enabled", false);
            chorus.rate = effectXml->getDoubleAttribute("rate", 1.0);
            chorus.depth = effectXml->getDoubleAttribute("depth", 0.25);
            chorus.centreDelay = effectXml->getDoubleAttribute("centreDelay", 7.0);
            chorus.feedback = effectXml->getDoubleAttribute("feedback", 0.0);
            chorus.mix = effectXml->getDoubleAttribute("mix", 0.5);
        }
    }
}

//==============================================================================
// Helper methods

juce::String EffectsProcessor::getEffectName(EffectType effect) const
{
    switch (effect)
    {
        case EffectType::Reverb:      return "Reverb";
        case EffectType::Delay:       return "Delay";
        case EffectType::PitchShift:  return "PitchShift";
        case EffectType::Filter:      return "Filter";
        case EffectType::Distortion:  return "Distortion";
        case EffectType::Chorus:      return "Chorus";
        default:                      return "Unknown";
    }
}

EffectType EffectsProcessor::getEffectTypeFromName(const juce::String& name) const
{
    if (name == "Reverb")         return EffectType::Reverb;
    if (name == "Delay")          return EffectType::Delay;
    if (name == "PitchShift")     return EffectType::PitchShift;
    if (name == "Filter")         return EffectType::Filter;
    if (name == "Distortion")     return EffectType::Distortion;
    if (name == "Chorus")         return EffectType::Chorus;
    
    return EffectType::Reverb; // Default
}