#pragma once
#include <JuceHeader.h>

class OLAPitchShifter
{
public:
    OLAPitchShifter();
    ~OLAPitchShifter();

    void prepareToPlay(double sampleRate, int samplesPerBlock, int numChannels);
    void processBlock(juce::AudioBuffer<float>& buffer, float pitchFactor);
    void reset();

private:
    // Helper function for calculating next power of 2
    int getNextPowerOf2(int number);
    
    int numChannelsInternal;
    int frameSize;
    int hopSize;
    int numFramesPerBuffer;
    int currentFrameIndex;

    std::unique_ptr<juce::dsp::WindowingFunction<float>> window;
    std::unique_ptr<juce::dsp::FFT> forwardFFT;
    std::unique_ptr<juce::dsp::FFT> inverseFFT;
    
    std::vector<std::vector<float>> fftInputBuffer;  // Real buffer for FFT input
    std::vector<std::vector<float>> fftOutputBuffer; // Real buffer for FFT output
    std::vector<std::vector<float>> windowBuffer;    // Buffer to hold windowed frames
    std::vector<std::vector<float>> outputFrameBuffer; // Buffer to hold processed output frames
    std::vector<std::vector<float>> overlapBuffer;   // Buffer for overlap-add

    // Helper function for frequency domain pitch shifting (conceptual)
    void frequencyDomainPitchShift(float* fftData, int fftSize, float pitchFactor);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OLAPitchShifter)
};