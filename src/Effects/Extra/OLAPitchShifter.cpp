#include "OLAPitchShifter.h"
#include <iostream> // For debug output
#include <cmath>    // For log2, pow

OLAPitchShifter::OLAPitchShifter()
    : numChannelsInternal(0),
      frameSize(1024), // Example frame size - adjust as needed
      hopSize(256),    // Example hop size - adjust as needed
      numFramesPerBuffer(0),
      currentFrameIndex(0)
{
    // Initialize FFT and windowing objects with proper construction
    int fftOrder = static_cast<int>(std::log2(frameSize));
    forwardFFT = std::make_unique<juce::dsp::FFT>(fftOrder);
    inverseFFT = std::make_unique<juce::dsp::FFT>(fftOrder);
    
    // Initialize window with proper parameters
    window = std::make_unique<juce::dsp::WindowingFunction<float>>(
        frameSize, juce::dsp::WindowingFunction<float>::hann);
}

OLAPitchShifter::~OLAPitchShifter()
{
    // Destructor (unique_ptr members will auto-clean)
}

// Helper function to get next power of 2
int OLAPitchShifter::getNextPowerOf2(int number)
{
    return static_cast<int>(std::pow(2, std::ceil(std::log2(number))));
}

void OLAPitchShifter::prepareToPlay(double sampleRate, int samplesPerBlock, int numChannels)
{
    numChannelsInternal = numChannels;
    numFramesPerBuffer = (samplesPerBlock + frameSize - hopSize - 1) / hopSize; // Calculate frames needed per buffer

    // Resize FFT buffers
    fftInputBuffer.resize(numChannels, std::vector<float>(frameSize * 2, 0.0f)); // * 2 for complex FFT
    fftOutputBuffer.resize(numChannels, std::vector<float>(frameSize * 2, 0.0f)); // * 2 for complex FFT
    windowBuffer.resize(numChannels, std::vector<float>(frameSize, 0.0f));
    outputFrameBuffer.resize(numChannels, std::vector<float>(frameSize, 0.0f));
    overlapBuffer.resize(numChannels, std::vector<float>(frameSize, 0.0f));

    reset();
}

void OLAPitchShifter::reset()
{
    for (auto& channelBuffer : fftInputBuffer) std::fill(channelBuffer.begin(), channelBuffer.end(), 0.0f);
    for (auto& channelBuffer : fftOutputBuffer) std::fill(channelBuffer.begin(), channelBuffer.end(), 0.0f);
    for (auto& channelBuffer : windowBuffer) std::fill(channelBuffer.begin(), channelBuffer.end(), 0.0f);
    for (auto& channelBuffer : outputFrameBuffer) std::fill(channelBuffer.begin(), channelBuffer.end(), 0.0f);
    for (auto& channelBuffer : overlapBuffer) std::fill(channelBuffer.begin(), channelBuffer.end(), 0.0f);
    currentFrameIndex = 0;
}

void OLAPitchShifter::processBlock(juce::AudioBuffer<float>& buffer, float pitchFactor)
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
                    // Apply window function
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

            // 4. Frequency Domain Pitch Shifting (conceptual)
            frequencyDomainPitchShift(fftInputBuffer[channel].data(), frameSize, pitchFactor);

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

void OLAPitchShifter::frequencyDomainPitchShift(float* fftData, int fftSize, float pitchFactor)
{
    // Basic implementation - for visualization purposes
    // A real implementation would require more complex phase handling
    
    // We have interleaved real/imaginary data in fftData
    // Perform a simple scaling on the magnitudes - NOT true pitch shifting
    for (int i = 0; i < fftSize; i += 2)  // Skip by 2 for complex data
    {
        float real = fftData[i];
        float imag = fftData[i + 1];
        
        // Simple magnitude scaling (just for effect visualization - not accurate pitch shifting)
        fftData[i] = real * pitchFactor;     // Scale real part
        fftData[i + 1] = imag * pitchFactor; // Scale imaginary part
    }
    
    // A true implementation would:
    // 1. Extract magnitude and phase from real/imag data
    // 2. Map frequency bins based on pitchFactor
    // 3. Reconstruct real/imag data preserving phase relationships
}