#include "PhaseVocoderPitchShifter.h"
#include <iostream> // For debug output
#include <cmath>    // For log2, pow, sin, cos

PhaseVocoderPitchShifter::PhaseVocoderPitchShifter()
    : numChannelsInternal(0),
      sampleRateInternal(44100.0),
      frameSize(1024), // Example frame size - adjust as needed
      hopSize(256),    // Example hop size - adjust as needed
      numFramesPerBuffer(0)
{
    // Initialize FFT and windowing objects with proper construction
    int fftOrder = static_cast<int>(std::log2(frameSize));
    forwardFFT = std::make_unique<juce::dsp::FFT>(fftOrder);
    inverseFFT = std::make_unique<juce::dsp::FFT>(fftOrder);
    
    // Initialize window with proper parameters
    window = std::make_unique<juce::dsp::WindowingFunction<float>>(
        frameSize, juce::dsp::WindowingFunction<float>::hann);
}

PhaseVocoderPitchShifter::~PhaseVocoderPitchShifter()
{
    // Destructor (unique_ptr members will auto-clean)
}

// Helper function to get next power of 2
int PhaseVocoderPitchShifter::getNextPowerOf2(int number)
{
    return static_cast<int>(std::pow(2, std::ceil(std::log2(number))));
}

void PhaseVocoderPitchShifter::prepareToPlay(double sampleRate, int samplesPerBlock, int numChannels)
{
    numChannelsInternal = numChannels;
    sampleRateInternal = sampleRate;
    numFramesPerBuffer = (samplesPerBlock + frameSize - hopSize - 1) / hopSize;

    // Resize FFT buffers
    fftInputBuffer.resize(numChannels, std::vector<float>(frameSize * 2, 0.0f)); // * 2 for complex FFT
    fftOutputBuffer.resize(numChannels, std::vector<float>(frameSize * 2, 0.0f)); // * 2 for complex FFT
    windowBuffer.resize(numChannels, std::vector<float>(frameSize, 0.0f));
    outputFrameBuffer.resize(numChannels, std::vector<float>(frameSize, 0.0f));
    overlapBuffer.resize(numChannels, std::vector<float>(frameSize, 0.0f));

    // Initialize phase tracking
    previousPhaseReal.resize(numChannels, std::vector<float>(frameSize / 2 + 1, 0.0f));
    previousPhaseImag.resize(numChannels, std::vector<float>(frameSize / 2 + 1, 0.0f));
    phaseAccumulator.resize(numChannels, std::vector<float>(frameSize / 2 + 1, 0.0f));

    reset();
}

void PhaseVocoderPitchShifter::reset()
{
    for (auto& channelBuffer : fftInputBuffer) std::fill(channelBuffer.begin(), channelBuffer.end(), 0.0f);
    for (auto& channelBuffer : fftOutputBuffer) std::fill(channelBuffer.begin(), channelBuffer.end(), 0.0f);
    for (auto& channelBuffer : windowBuffer) std::fill(channelBuffer.begin(), channelBuffer.end(), 0.0f);
    for (auto& channelBuffer : outputFrameBuffer) std::fill(channelBuffer.begin(), channelBuffer.end(), 0.0f);
    for (auto& channelBuffer : overlapBuffer) std::fill(channelBuffer.begin(), channelBuffer.end(), 0.0f);
    
    // Reset phase tracking
    for (auto& channelPhase : previousPhaseReal) std::fill(channelPhase.begin(), channelPhase.end(), 0.0f);
    for (auto& channelPhase : previousPhaseImag) std::fill(channelPhase.begin(), channelPhase.end(), 0.0f);
    for (auto& channelPhase : phaseAccumulator) std::fill(channelPhase.begin(), channelPhase.end(), 0.0f);
}

void PhaseVocoderPitchShifter::processBlock(juce::AudioBuffer<float>& buffer, float pitchFactor)
{
    const int numChannels = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();

    for (int channel = 0; channel < numChannels && channel < numChannelsInternal; ++channel)
    {
        auto* channelData = buffer.getWritePointer(channel);

        for (int frameIdx = 0; frameIdx < numFramesPerBuffer; ++frameIdx)
        {
            // 1. Frame Segmentation and Windowing
            for (int i = 0; i < frameSize; ++i)
            {
                int sampleIndex = frameIdx * hopSize + i;
                if (sampleIndex < numSamples)
                {
                    // Get the sample
                    float sample = buffer.getSample(channel, sampleIndex);
                    windowBuffer[channel][i] = sample;
                }
                else
                {
                    windowBuffer[channel][i] = 0.0f; // Pad with zeros if frame extends beyond buffer
                }
            }
            
            // Apply windowing function
            window->multiplyWithWindowingTable(windowBuffer[channel].data(), frameSize);

            // 2. Prepare for FFT - copy to real part of FFT input
            for (int i = 0; i < frameSize; ++i)
            {
                fftInputBuffer[channel][i * 2] = windowBuffer[channel][i];       // Real part
                fftInputBuffer[channel][i * 2 + 1] = 0.0f;                       // Imaginary part (zero)
            }

            // 3. FFT
            forwardFFT->performRealOnlyForwardTransform(fftInputBuffer[channel].data(), true);

            // 4. Phase Vocoder Frequency Domain Processing
            phaseVocoderFrequencyDomainProcess(fftInputBuffer[channel].data(), channel, pitchFactor);

            // 5. IFFT - using the properly formatted approach
            inverseFFT->performRealOnlyInverseTransform(fftInputBuffer[channel].data());

            // 6. Copy the real part back to the output frame
            for (int i = 0; i < frameSize; ++i)
            {
                outputFrameBuffer[channel][i] = fftInputBuffer[channel][i * 2] / frameSize; // Scale by frameSize to normalize
            }

            // 7. Overlap-Add
            for (int i = 0; i < frameSize; ++i)
            {
                int sampleIndex = frameIdx * hopSize + i;
                if (sampleIndex < numSamples)
                {
                    // Add the processed frame to the output with overlap
                    float outputSample = outputFrameBuffer[channel][i];
                    
                    // Add overlap from previous frame
                    if (i < overlapBuffer[channel].size())
                        outputSample += overlapBuffer[channel][i];
                    
                    channelData[sampleIndex] = outputSample;
                    
                    // Store for next overlap if needed
                    if (i + hopSize < frameSize)
                        overlapBuffer[channel][i] = outputFrameBuffer[channel][i + hopSize];
                    else
                        overlapBuffer[channel][i] = 0.0f;
                }
            }
        }
    }
}

void PhaseVocoderPitchShifter::phaseVocoderFrequencyDomainProcess(float* fftData, int channel, float pitchFactor)
{
    // Basic implementation - for visualization purposes
    // In a full phase vocoder, we need to:
    // 1. Calculate phase difference between consecutive frames
    // 2. Estimate instantaneous frequency from phase difference
    // 3. Scale the frequency by the pitch factor
    // 4. Integrate the new frequency to get the new phase
    // 5. Generate new complex spectrum using new phase and original magnitude
    
    // Calculate the frequency resolution
    const float freqResolution = static_cast<float>(sampleRateInternal) / frameSize;
    
    // Process frequency domain data (simplified approach)
    for (int k = 0; k <= frameSize / 2; ++k)
    {
        // Get the bin index in the interleaved complex array
        int binIndex = k * 2;
        
        // Extract real and imaginary parts
        float real = fftData[binIndex];
        float imag = fftData[binIndex + 1];
        
        // Calculate magnitude and phase
        float magnitude = std::sqrt(real * real + imag * imag);
        float phase = std::atan2(imag, real);
        
        // Simple phase vocoder approach: scale the magnitude
        // (A real implementation would estimate and adjust phase more carefully)
        magnitude *= pitchFactor;
        
        // Calculate frequency shift for pitch factor
        float omega = 2.0f * juce::MathConstants<float>::pi * k * freqResolution;
        float shiftedOmega = omega * pitchFactor;
        
        // Update phase accumulator with simplified approach
        phaseAccumulator[channel][k] += shiftedOmega * hopSize / sampleRateInternal;
        
        // Calculate the new phase
        float newPhase = phaseAccumulator[channel][k];
        
        // Convert back to real and imaginary
        fftData[binIndex] = magnitude * std::cos(newPhase);
        fftData[binIndex + 1] = magnitude * std::sin(newPhase);
    }
    
    // A full implementation would include more sophisticated phase unwrapping,
    // proper frequency estimation, and bin mapping for high-quality pitch shifting
}