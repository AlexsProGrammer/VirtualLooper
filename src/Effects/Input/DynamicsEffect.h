#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"

namespace VirtualLoopStationEffects
{

/**
 * @brief Dynamics Effect.
 * Makes the volume more consistent and produces a more evenly balanced low-frequency range.
 * Offers various dynamic processing types to shape the sound, inspired by the BOSS RC-505's Dynamics effect.
 *
 * @parameters
 * - Type: Selects the type of dynamics effect (NATURALCOMP, MIXERCOMP, etc.).
 * - Amount: Adjusts the intensity of the effect (-20 to +20).
 *
 * @usage
 * Use to control dynamic range and add punch to audio with various compression and EQ types.
 */
class DynamicsEffect : public BaseEffect
{
public:
    DynamicsEffect(juce::AudioProcessorValueTreeState& apvts)
        : BaseEffect(apvts)
    {
        // Store POINTERS to parameters, not the atomic values themselves
        typeParam = processorState.getRawParameterValue("DynamicsType");
        amountParam = processorState.getRawParameterValue("DynamicsAmount");
        
        // Initialize DSP components
        compressor = std::make_unique<juce::dsp::Compressor<float>>();
        limiter = std::make_unique<juce::dsp::Limiter<float>>();
        gain = std::make_unique<juce::dsp::Gain<float>>();
        bandpassFilter = std::make_unique<juce::dsp::IIR::Filter<float>>();
        highshelfFilter = std::make_unique<juce::dsp::IIR::Filter<float>>();
        lowshelfFilter = std::make_unique<juce::dsp::IIR::Filter<float>>();
        
        // Initialize local values from parameters (with null checks)
        updateLocalValues();
        
        // Register parameter listeners
        processorState.addParameterListener("DynamicsType", this);
        processorState.addParameterListener("DynamicsAmount", this);
    }
    
    ~DynamicsEffect() override
    {
        processorState.removeParameterListener("DynamicsType", this);
        processorState.removeParameterListener("DynamicsAmount", this);
    }

    void prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn) override
    {
        sampleRate = sampleRateIn;
        numChannels = numChannelsIn;
        
        juce::dsp::ProcessSpec spec;
        spec.sampleRate = sampleRate;
        spec.maximumBlockSize = static_cast<juce::uint32>(samplesPerBlock);
        spec.numChannels = static_cast<juce::uint32>(numChannels);
        
        compressor->prepare(spec);
        limiter->prepare(spec);
        gain->prepare(spec);
        bandpassFilter->prepare(spec);
        highshelfFilter->prepare(spec);
        lowshelfFilter->prepare(spec);
        
        reset();
        updateParameters(); // Initial parameters setup
    }
    
    void processBlock(juce::AudioBuffer<float>& buffer) override
    {        
        // Make a copy of the input for dry/wet mixing if needed
        juce::AudioBuffer<float> dryBuffer;
        
        // Process based on current dynamics type
        switch (currentType)
        {
            case NATURALCOMP:
            case MIXERCOMP:
            case LIVECOMP:
            case JINGLCOMP:
            case HARDCOMP:
            case SOFTCOMP:
            case CLEANCOMP:
            case DANCECOMP:
            case ORCHCOMP:
            case VOCALCOMP:
            case ACOUSTIC:
            case ROCK:
            case BAND:
            case ORCHESTRA:
            case DJSVOICE:
                processCompressor(buffer);
                break;
                
            case NATURALLIM:
            case HARDLIM:
                processLimiter(buffer);
                break;
                
            case LOWBOOST:
                processLowBoost(buffer);
                break;
                
            case BRIGHTEN:
                processBrighten(buffer);
                break;
                
            case PHONEVOX:
                processPhoneVox(buffer);
                break;
                
            default:
                break;
        }
    }
    
    void reset() override
    {
        compressor->reset();
        limiter->reset();
        gain->reset();
        bandpassFilter->reset();
        highshelfFilter->reset();
        lowshelfFilter->reset();
    }

    // Implement the parameter value methods
    void setParameterValue(int paramIndex, float normalizedValue) override
    {
        switch (paramIndex)
        {
            case 0: // Type
                // Convert normalized value (0-1) to type index
                currentType = static_cast<DynamicsType>(normalizedValue * (PHONEVOX));
                updateParameters();
                break;
                
            case 1: // Amount
                // Convert normalized value (0-1) to amount range (-20 to 20)
                currentAmount = static_cast<int>(normalizedValue * 40.0f - 20.0f);
                updateParameters();
                break;
                
            default:
                return;
        }
    }
    
    float getParameterValue(int paramIndex) const override
    {
        switch (paramIndex)
        {
            case 0: // Type
                // Convert type index to normalized value (0-1)
                return static_cast<float>(currentType) / static_cast<float>(PHONEVOX);
                
            case 1: // Amount
                // Convert amount (-20 to 20) to normalized value (0-1)
                return (currentAmount + 20.0f) / 40.0f;
                
            default:
                return 0.0f;
        }
    }

    void processTrackBlock(const juce::AudioBuffer<float>& inputBuffer,
        juce::AudioBuffer<float>& outputBuffer,
        int numSamples,
        int trackPlayPosition,
        int loopLengthInSamples,
        double samplesPerBeat,
        const juce::AudioPlayHead::CurrentPositionInfo& posInfo) override {};
    void updateTempo(double bpm, double sampleRate, int loopLength) override {};

private:
    enum DynamicsType
    {
        NATURALCOMP = 0,
        MIXERCOMP,
        LIVECOMP,
        NATURALLIM,
        HARDLIM,
        JINGLCOMP,
        HARDCOMP,
        SOFTCOMP,
        CLEANCOMP,
        DANCECOMP,
        ORCHCOMP,
        VOCALCOMP,
        ACOUSTIC,
        ROCK,
        BAND,
        ORCHESTRA,
        LOWBOOST,
        BRIGHTEN,
        DJSVOICE,
        PHONEVOX
    };

    void parameterChanged(const juce::String& parameterID, float newValue) override
    {
        if (parameterID == "DynamicsType")
        {
            currentType = static_cast<DynamicsType>(static_cast<int>(newValue));
        }
        else if (parameterID == "DynamicsAmount")
        {
            currentAmount = static_cast<int>(newValue);
        }
        
        updateParameters();
    }
    
    void updateLocalValues()
    {
        // Safely update local values from atomic parameters with null checks
        if (typeParam != nullptr)
            currentType = static_cast<DynamicsType>(static_cast<int>(*typeParam));
        
        if (amountParam != nullptr)
            currentAmount = static_cast<int>(*amountParam);
    }
    
    void updateParameters()
    {
        float amount = static_cast<float>(currentAmount); // -20 to 20
        
        // Skip processing if amount is 0 (neutral)
        bool bypass = (amount == 0.0f);
        
        switch (currentType)
        {
            case NATURALCOMP:
                setupCompressor(amount, -40.0f, 0.0f, 2.0f, 6.0f, 5.0f, 100.0f, 0.0f);
                break;
                
            case MIXERCOMP:
                setupCompressor(amount, -30.0f, 0.0f, 1.5f, 4.0f, 10.0f, 150.0f, 0.0f);
                break;
                
            case LIVECOMP:
                setupCompressor(amount, -25.0f, 0.0f, 3.0f, 8.0f, 2.0f, 50.0f, 0.0f);
                break;
                
            case NATURALLIM:
                setupLimiter(amount, -12.0f, -3.0f, 30.0f);
                break;
                
            case HARDLIM:
                setupLimiter(amount, -6.0f, -0.1f, 10.0f);
                break;
                
            case JINGLCOMP:
                setupCompressor(amount, -40.0f, 0.0f, 4.0f, 10.0f, 1.0f, 100.0f, 3.0f);
                break;
                
            case HARDCOMP:
                setupCompressor(amount, -35.0f, 0.0f, 5.0f, 12.0f, 0.5f, 50.0f, 1.0f);
                break;
                
            case SOFTCOMP:
                setupCompressor(amount, -30.0f, 0.0f, 1.2f, 3.0f, 15.0f, 250.0f, 0.0f);
                break;
                
            case CLEANCOMP:
                setupCompressor(amount, -25.0f, 0.0f, 1.5f, 3.5f, 10.0f, 200.0f, 2.0f);
                break;
                
            case DANCECOMP:
                setupCompressor(amount, -35.0f, 0.0f, 3.0f, 8.0f, 5.0f, 100.0f, 1.5f);
                break;
                
            case ORCHCOMP:
                setupCompressor(amount, -30.0f, 0.0f, 1.8f, 4.0f, 20.0f, 500.0f, 1.0f);
                break;
                
            case VOCALCOMP:
                setupCompressor(amount, -25.0f, 0.0f, 2.5f, 6.0f, 3.0f, 150.0f, 2.0f);
                break;
                
            case ACOUSTIC:
                setupCompressor(amount, -30.0f, 0.0f, 2.0f, 5.0f, 10.0f, 200.0f, 1.0f);
                break;
                
            case ROCK:
                setupCompressor(amount, -25.0f, 0.0f, 3.0f, 7.0f, 5.0f, 150.0f, 1.5f);
                break;
                
            case BAND:
                setupCompressor(amount, -28.0f, 0.0f, 2.5f, 6.0f, 8.0f, 180.0f, 1.0f);
                break;
                
            case ORCHESTRA:
                setupCompressor(amount, -35.0f, 0.0f, 1.5f, 3.5f, 25.0f, 400.0f, 0.5f);
                break;
                
            case LOWBOOST:
                setupLowShelf(amount, 150.0f, 0.7f, -12.0f, 12.0f);
                break;
                
            case BRIGHTEN:
                setupHighShelf(amount, 4000.0f, 0.7f, -12.0f, 12.0f);
                break;
                
            case DJSVOICE:
                setupCompressor(amount, -30.0f, 0.0f, 3.0f, 8.0f, 5.0f, 100.0f, 2.0f);
                // Could add mid-boost EQ here
                break;
                
            case PHONEVOX:
                setupBandpass(amount, 1500.0f, 0.5f, 4.0f);
                break;
                
            default:
                break;
        }
    }
    
    // Helper methods for setting up the different processors
    void setupCompressor(float amount, float minThresh, float maxThresh, 
                         float minRatio, float maxRatio, 
                         float attack, float release, float makeupGain)
    {
        // Scale parameters based on amount (-20 to 20)
        float normalizedAmount = (amount + 20.0f) / 40.0f; // Convert to 0-1 range
        float threshold = juce::jmap(normalizedAmount, maxThresh, minThresh);
        float ratio = juce::jmap(normalizedAmount, minRatio, maxRatio);
        
        compressor->setThreshold(threshold);
        compressor->setRatio(ratio);
        compressor->setAttack(attack);
        compressor->setRelease(release);
        
        // JUCE's Compressor doesn't have setGain, so we'll use our gain processor after compression
        gain->setGainDecibels(makeupGain);
    }
    
    void setupLimiter(float amount, float minThresh, float maxThresh, float release)
    {
        // Scale threshold based on amount (-20 to 20)
        float normalizedAmount = (amount + 20.0f) / 40.0f; // Convert to 0-1 range
        float threshold = juce::jmap(normalizedAmount, maxThresh, minThresh);
        
        limiter->setThreshold(threshold);
        limiter->setRelease(release);
    }
    
    void setupLowShelf(float amount, float frequency, float q, float minGain, float maxGain)
    {
        // Scale gain based on amount (-20 to 20)
        float normalizedAmount = (amount + 20.0f) / 40.0f; // Convert to 0-1 range
        float gainDb = juce::jmap(normalizedAmount, minGain, maxGain);
        
        // Fix the coefficient assignment - don't use auto*
        lowshelfFilter->coefficients = juce::dsp::IIR::Coefficients<float>::makeLowShelf(
            sampleRate, frequency, q, juce::Decibels::decibelsToGain(gainDb));
    }
    
    void setupHighShelf(float amount, float frequency, float q, float minGain, float maxGain)
    {
        // Scale gain based on amount (-20 to 20)
        float normalizedAmount = (amount + 20.0f) / 40.0f; // Convert to 0-1 range
        float gainDb = juce::jmap(normalizedAmount, minGain, maxGain);
        
        // Fix the coefficient assignment - don't use auto*
        highshelfFilter->coefficients = juce::dsp::IIR::Coefficients<float>::makeHighShelf(
            sampleRate, frequency, q, juce::Decibels::decibelsToGain(gainDb));
    }
    
    void setupBandpass(float amount, float frequency, float minQ, float maxQ)
    {
        // Scale Q based on amount (-20 to 20)
        float normalizedAmount = (amount + 20.0f) / 40.0f; // Convert to 0-1 range
        float q = juce::jmap(normalizedAmount, minQ, maxQ);
        
        // Fix the coefficient assignment - don't use auto*
        bandpassFilter->coefficients = juce::dsp::IIR::Coefficients<float>::makeBandPass(
            sampleRate, frequency, q);
    }
    
    // Process methods for different effect types
    void processCompressor(juce::AudioBuffer<float>& buffer)
    {
        juce::dsp::AudioBlock<float> block(buffer);
        juce::dsp::ProcessContextReplacing<float> context(block);
        
        // Apply compression
        compressor->process(context);
        
        // Apply makeup gain after compression
        gain->process(context);
    }
    
    void processLimiter(juce::AudioBuffer<float>& buffer)
    {
        juce::dsp::AudioBlock<float> block(buffer);
        juce::dsp::ProcessContextReplacing<float> context(block);
        limiter->process(context);
    }
    
    void processLowBoost(juce::AudioBuffer<float>& buffer)
    {
        juce::dsp::AudioBlock<float> block(buffer);
        juce::dsp::ProcessContextReplacing<float> context(block);
        lowshelfFilter->process(context);
    }
    
    void processBrighten(juce::AudioBuffer<float>& buffer)
    {
        juce::dsp::AudioBlock<float> block(buffer);
        juce::dsp::ProcessContextReplacing<float> context(block);
        highshelfFilter->process(context);
    }
    
    void processPhoneVox(juce::AudioBuffer<float>& buffer)
    {
        juce::dsp::AudioBlock<float> block(buffer);
        juce::dsp::ProcessContextReplacing<float> context(block);
        bandpassFilter->process(context);
    }

    // Pointers to APVTS parameters (not copying atomics)
    std::atomic<float>* typeParam = nullptr;
    std::atomic<float>* amountParam = nullptr;

    // DSP processors
    std::unique_ptr<juce::dsp::Compressor<float>> compressor;
    std::unique_ptr<juce::dsp::Limiter<float>> limiter;
    std::unique_ptr<juce::dsp::Gain<float>> gain;
    std::unique_ptr<juce::dsp::IIR::Filter<float>> bandpassFilter;
    std::unique_ptr<juce::dsp::IIR::Filter<float>> highshelfFilter;
    std::unique_ptr<juce::dsp::IIR::Filter<float>> lowshelfFilter;
    
    // Local cached copies of parameter values (non-atomic)
    double sampleRate = 44100.0;
    int numChannels = 2;
    DynamicsType currentType = NATURALCOMP;
    int currentAmount = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DynamicsEffect)
};

} // namespace VirtualLoopStationEffects