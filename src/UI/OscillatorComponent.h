#pragma once

#include <JuceHeader.h>

/**
 * A debug oscillator component that generates various waveforms
 * to test effects processing without requiring external input.
 */
class OscillatorComponent : public juce::AudioSource,
                            public juce::Component,
                            public juce::Timer
{
public:
    OscillatorComponent();
    ~OscillatorComponent() override;

    // Component methods
    void paint(juce::Graphics& g) override;
    void resized() override;
    
    // AudioSource methods
    void prepareToPlay(int samplesPerBlockExpected, double sampleRate) override;
    void releaseResources() override;
    void getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill) override;
    
    // Timer callback for visualization
    void timerCallback() override;

    // Oscillator control methods
    void startPlayback();
    void stopPlayback();
    void triggerShortBurst();

    // Returns true if the oscillator is currently playing
    bool isPlaying() const { return playing || shortBurstActive; }
    
    // Get the current audio buffer for integration with AudioEngine
    const juce::AudioBuffer<float>& getCurrentBuffer() const { return outputBuffer; }
    
    // Reset buffer flag after reading
    void clearNewBufferFlag() { newBufferAvailable = false; }
    
    // Check if a new buffer is available
    bool isNewBufferAvailable() const { return newBufferAvailable; }

private:
    // Oscillator parameters
    enum WaveformType
    {
        Sine,
        Square,
        Triangle,
        Saw
    };
    
    // UI components
    juce::ComboBox waveformSelector;
    juce::Slider frequencySlider;
    juce::Slider amplitudeSlider;
    juce::Label waveformLabel;
    juce::Label frequencyLabel;
    juce::Label amplitudeLabel;
    juce::TextButton shortTriggerButton;
    juce::TextButton playButton;
    juce::TextButton stopButton;
    juce::AudioVisualiserComponent oscilloscopeDisplay;

    // Oscillator state
    WaveformType currentWaveform;
    double currentFrequency;
    double currentAmplitude;
    double currentPhase;
    double phaseIncrement;
    bool playing;
    bool shortBurstActive;
    juce::int64 shortBurstStartTime;
    const juce::int64 shortBurstDurationMs = 300; // 0.3 seconds

    // Audio state
    double sampleRate;
    juce::AudioBuffer<float> outputBuffer;
    bool newBufferAvailable;

    // Waveform generation methods
    float generateSample();
    float generateSineWave(double phase);
    float generateSquareWave(double phase);
    float generateTriangleWave(double phase);
    float generateSawWave(double phase);
    
    // Button callbacks
    void buttonClicked(juce::Button* button);
    void sliderValueChanged(juce::Slider* slider);
    void comboBoxChanged(juce::ComboBox* comboBox);

    void generateVisualizationData();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OscillatorComponent)
};

/**
 * A window that contains the oscillator component
 */
class OscillatorWindow : public juce::DocumentWindow
{
public:
    OscillatorWindow(const juce::String& name);
    ~OscillatorWindow() override;
    
    void closeButtonPressed() override;
    OscillatorComponent* getOscillatorComponent() { return oscillatorComponent.get(); }

private:
    std::unique_ptr<OscillatorComponent> oscillatorComponent;
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OscillatorWindow)
};