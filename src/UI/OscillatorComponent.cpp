#include "OscillatorComponent.h"

//==============================================================================
// OscillatorComponent Implementation
//==============================================================================

OscillatorComponent::OscillatorComponent()
    : currentWaveform(Sine),
      currentFrequency(440.0), // A4 note
      currentAmplitude(0.5),
      currentPhase(0.0),
      phaseIncrement(0.0),
      playing(false),
      shortBurstActive(false),
      shortBurstStartTime(0),
      sampleRate(44100.0),
      newBufferAvailable(false),
      oscilloscopeDisplay(1) // Initialize with 1 channel
{
    // Initialize oscilloscope
    oscilloscopeDisplay.setBufferSize(1024);  // Larger buffer for better visualization
    oscilloscopeDisplay.setSamplesPerBlock(256);
    oscilloscopeDisplay.setColours(juce::Colours::black, juce::Colours::lightgreen);
    addAndMakeVisible(oscilloscopeDisplay);
    
    // Initialize UI components
    addAndMakeVisible(waveformSelector);
    waveformSelector.addItem("Sine", 1);
    waveformSelector.addItem("Square", 2);
    waveformSelector.addItem("Triangle", 3);
    waveformSelector.addItem("Saw", 4);
    waveformSelector.setSelectedId(1, juce::dontSendNotification);
    waveformSelector.onChange = [this] { comboBoxChanged(&waveformSelector); };
    
    addAndMakeVisible(waveformLabel);
    waveformLabel.setText("Waveform Type:", juce::dontSendNotification);
    waveformLabel.attachToComponent(&waveformSelector, true);
    
    addAndMakeVisible(frequencySlider);
    frequencySlider.setRange(20.0, 5000.0, 1.0);
    frequencySlider.setValue(currentFrequency, juce::dontSendNotification);
    frequencySlider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    frequencySlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 80, 20);
    frequencySlider.onValueChange = [this] { sliderValueChanged(&frequencySlider); };
    
    addAndMakeVisible(frequencyLabel);
    frequencyLabel.setText("Frequency (Hz):", juce::dontSendNotification);
    frequencyLabel.attachToComponent(&frequencySlider, true);
    
    addAndMakeVisible(amplitudeSlider);
    amplitudeSlider.setRange(0.0, 1.0, 0.01);
    amplitudeSlider.setValue(currentAmplitude, juce::dontSendNotification);
    amplitudeSlider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    amplitudeSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 80, 20);
    amplitudeSlider.onValueChange = [this] { sliderValueChanged(&amplitudeSlider); };
    
    addAndMakeVisible(amplitudeLabel);
    amplitudeLabel.setText("Amplitude:", juce::dontSendNotification);
    amplitudeLabel.attachToComponent(&amplitudeSlider, true);
    
    addAndMakeVisible(shortTriggerButton);
    shortTriggerButton.setButtonText("Short Trigger (0.3s)");
    shortTriggerButton.onClick = [this] { buttonClicked(&shortTriggerButton); };
    
    addAndMakeVisible(playButton);
    playButton.setButtonText("Play");
    playButton.onClick = [this] { buttonClicked(&playButton); };
    
    addAndMakeVisible(stopButton);
    stopButton.setButtonText("Stop");
    stopButton.onClick = [this] { buttonClicked(&stopButton); };
    stopButton.setEnabled(false);
    
    // Initialize buffer
    outputBuffer.setSize(2, 1024);
    outputBuffer.clear();
    
    // Start timer for visualization
    startTimer(50); // 20 fps refresh rate
    
    // Set component size
    setSize(500, 350);
}

OscillatorComponent::~OscillatorComponent()
{
    stopTimer();
    stopPlayback();
}

void OscillatorComponent::paint(juce::Graphics& g)
{
    g.fillAll(getLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId));

    g.setColour(juce::Colours::white);
    g.setFont(15.0f);
    g.drawText("Debug Oscillator", getLocalBounds().removeFromTop(30),
               juce::Justification::centred, true);

    // Draw a border around the oscilloscope
    g.setColour(juce::Colours::grey);
    g.drawRect(oscilloscopeDisplay.getBounds().toFloat(), 1.0f);
}

void OscillatorComponent::resized()
{
    auto area = getLocalBounds().reduced(10);
    
    // Title area
    area.removeFromTop(30);
    
    // Controls area at top
    auto controlsArea = area.removeFromTop(100);
    
    // Waveform selector
    auto waveformArea = controlsArea.removeFromLeft(200);
    waveformSelector.setBounds(waveformArea.removeFromRight(120).withHeight(24).translated(0, 12));
    
    // Frequency and amplitude sliders
    auto freqArea = controlsArea.removeFromLeft(150);
    frequencySlider.setBounds(freqArea.translated(40, 0).reduced(5));
    
    amplitudeSlider.setBounds(controlsArea.translated(40, 0).reduced(5));
    
    // Add padding
    area.removeFromTop(10);
    
    // Oscilloscope
    oscilloscopeDisplay.setBounds(area.removeFromTop(120).reduced(5, 0));
    
    // Add padding
    area.removeFromTop(10);
    
    // Buttons at bottom
    auto buttonArea = area.removeFromBottom(40);
    int buttonWidth = (buttonArea.getWidth() - 20) / 3;
    
    shortTriggerButton.setBounds(buttonArea.removeFromLeft(buttonWidth).reduced(5, 0));
    buttonArea.removeFromLeft(10);
    playButton.setBounds(buttonArea.removeFromLeft(buttonWidth).reduced(5, 0));
    buttonArea.removeFromLeft(10);
    stopButton.setBounds(buttonArea.reduced(5, 0));
}

void OscillatorComponent::prepareToPlay(int samplesPerBlockExpected, double newSampleRate)
{
    sampleRate = newSampleRate;
    phaseIncrement = 2.0 * juce::MathConstants<double>::pi * currentFrequency / sampleRate;
    
    juce::Logger::writeToLog("Oscillator prepared: sample rate=" + juce::String(sampleRate) + 
                           ", block size=" + juce::String(samplesPerBlockExpected));
    
    // Resize output buffer to have enough room for the required samples
    if (outputBuffer.getNumSamples() < samplesPerBlockExpected)
        outputBuffer.setSize(2, samplesPerBlockExpected * 2);
        
    outputBuffer.clear();
    
    // Reset phase to ensure clean waveform generation
    currentPhase = 0.0;
}

void OscillatorComponent::releaseResources()
{
    // Nothing to release
}

void OscillatorComponent::getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill)
{
    // Clear the buffer first
    bufferToFill.clearActiveBufferRegion();
    
    // If not playing and not in short burst mode, just return the cleared buffer
    if (!playing && !shortBurstActive)
        return;
    
    // Check if short burst should end
    if (shortBurstActive)
    {
        juce::int64 currentTime = juce::Time::currentTimeMillis();
        if (currentTime > shortBurstStartTime + shortBurstDurationMs)
        {
            shortBurstActive = false;
            // Add logging to debug when short burst ends
            juce::Logger::writeToLog("Short burst ended automatically after " + 
                                   juce::String(shortBurstDurationMs) + "ms");
            
            // Cleared flag so UI updates correctly
            playButton.setEnabled(true);
            stopButton.setEnabled(false);
            
            // Return the cleared buffer as we're now stopped
            return;
        }
    }
    
    // Update phase increment to ensure correct frequency
    phaseIncrement = 2.0 * juce::MathConstants<double>::pi * currentFrequency / sampleRate;
    
    // Generate audio for each channel
    for (int channel = 0; channel < bufferToFill.buffer->getNumChannels(); ++channel)
    {
        float* outputData = bufferToFill.buffer->getWritePointer(channel, bufferToFill.startSample);
        
        for (int sample = 0; sample < bufferToFill.numSamples; ++sample)
        {
            // Generate the sample based on current waveform
            outputData[sample] = generateSample();
            
            // Update phase for next sample
            currentPhase += phaseIncrement;
            if (currentPhase >= 2.0 * juce::MathConstants<double>::pi)
                currentPhase -= 2.0 * juce::MathConstants<double>::pi;
        }
    }
    
    // Store a copy for visualization and output
    if (outputBuffer.getNumSamples() < bufferToFill.numSamples || 
        outputBuffer.getNumChannels() != bufferToFill.buffer->getNumChannels())
    {
        outputBuffer.setSize(bufferToFill.buffer->getNumChannels(), bufferToFill.numSamples);
    }
    
    // IMPORTANT: Don't clear the buffer before copying (that was the bug)
    for (int ch = 0; ch < bufferToFill.buffer->getNumChannels() && ch < outputBuffer.getNumChannels(); ++ch)
    {
        // Direct copy without clearing first
        outputBuffer.copyFrom(ch, 0, 
                             *bufferToFill.buffer, 
                             ch, 
                             bufferToFill.startSample, 
                             bufferToFill.numSamples);
    }
    
    newBufferAvailable = true;
}

// Update timerCallback to use this method
void OscillatorComponent::timerCallback()
{
    // Check if short burst should be stopped
    if (shortBurstActive)
    {
        juce::int64 currentTime = juce::Time::currentTimeMillis();
        if (currentTime > shortBurstStartTime + shortBurstDurationMs)
        {
            // End the short burst
            shortBurstActive = false;
            
            // Log the end
            juce::Logger::writeToLog("Short burst ended on timer check");
            
            // Make sure UI reflects this change
            stopButton.setEnabled(false);
            playButton.setEnabled(true);
        }
    }

    // Update visualization
    if (playing || shortBurstActive)
    {
        // Use our dedicated visualization method
        generateVisualizationData();
    }
    
    // Update UI state
    stopButton.setEnabled(playing || shortBurstActive);
    playButton.setEnabled(!(playing || shortBurstActive));
}

void OscillatorComponent::startPlayback()
{
    if (!playing)
    {
        playing = true;
        playButton.setEnabled(false);
        stopButton.setEnabled(true);
        
        // Reset phase to avoid clicks
        currentPhase = 0.0;
        
        // Recalculate phase increment in case frequency changed
        phaseIncrement = 2.0 * juce::MathConstants<double>::pi * currentFrequency / sampleRate;
        
        // Generate some initial audio immediately
        juce::AudioBuffer<float> initialBuffer(2, 512);
        juce::AudioSourceChannelInfo info(&initialBuffer, 0, initialBuffer.getNumSamples());
        getNextAudioBlock(info);
        
        juce::Logger::writeToLog("Oscillator playback started: freq=" + 
                               juce::String(currentFrequency) + "Hz, amp=" + 
                               juce::String(currentAmplitude) + 
                               ", phase increment=" + juce::String(phaseIncrement));
    }
}

void OscillatorComponent::stopPlayback()
{
    playing = false;
    shortBurstActive = false;
    playButton.setEnabled(true);
    stopButton.setEnabled(false);
}

void OscillatorComponent::triggerShortBurst()
{
    // Disable normal playback when triggering a burst
    playing = false;
    
    // Set short burst active
    shortBurstActive = true;
    shortBurstStartTime = juce::Time::currentTimeMillis();
    
    // Update UI
    stopButton.setEnabled(true);
    playButton.setEnabled(false);
    
    // Reset phase to avoid clicks
    currentPhase = 0.0;
    
    // Recalculate phase increment in case frequency changed
    phaseIncrement = 2.0 * juce::MathConstants<double>::pi * currentFrequency / sampleRate;
    
    // Start a one-shot timer to ensure we stop after the burst duration
    juce::Timer::callAfterDelay(shortBurstDurationMs, [this]() {
        if (shortBurstActive) {
            shortBurstActive = false;
            stopButton.setEnabled(false);
            playButton.setEnabled(true);
            juce::Logger::writeToLog("Short burst ended via timer callback");
        }
    });
    
    juce::Logger::writeToLog("Short burst triggered: Will stop in " + juce::String(shortBurstDurationMs) + "ms");
}

float OscillatorComponent::generateSample()
{
    float sample = 0.0f;
    
    switch (currentWaveform)
    {
        case Sine:
            sample = generateSineWave(currentPhase);
            break;
        case Square:
            sample = generateSquareWave(currentPhase);
            break;
        case Triangle:
            sample = generateTriangleWave(currentPhase);
            break;
        case Saw:
            sample = generateSawWave(currentPhase);
            break;
    }
    
    // Apply amplitude scaling (0.5f is a reasonable default to avoid clipping)
    return sample * static_cast<float>(currentAmplitude);
}

float OscillatorComponent::generateSineWave(double phase)
{
    return std::sin(phase);
}

float OscillatorComponent::generateSquareWave(double phase)
{
    // True square wave (hard transition)
    return (std::fmod(phase, 2.0 * juce::MathConstants<double>::pi) < juce::MathConstants<double>::pi) ? 1.0f : -1.0f;
}

float OscillatorComponent::generateTriangleWave(double phase)
{
    // Normalize phase to [0, 2π]
    double normalizedPhase = std::fmod(phase, 2.0 * juce::MathConstants<double>::pi);
    
    // Convert to range [0, 1]
    double normalized = normalizedPhase / (2.0 * juce::MathConstants<double>::pi);
    
    // Triangle wave goes from -1 to 1 and back
    if (normalized < 0.25)
        return static_cast<float>(normalized * 4.0);
    else if (normalized < 0.75)
        return static_cast<float>(1.0 - (normalized - 0.25) * 4.0);
    else
        return static_cast<float>(-1.0 + (normalized - 0.75) * 4.0);
}

float OscillatorComponent::generateSawWave(double phase)
{
    // Normalize phase to [0, 2π]
    double normalizedPhase = std::fmod(phase, 2.0 * juce::MathConstants<double>::pi);
    
    // Convert to range [0, 1]
    double normalized = normalizedPhase / (2.0 * juce::MathConstants<double>::pi);
    
    // Sawtooth from -1 to 1
    return static_cast<float>(2.0 * normalized - 1.0);
}

void OscillatorComponent::buttonClicked(juce::Button* button)
{
    if (button == &shortTriggerButton)
    {
        triggerShortBurst();
        juce::Logger::writeToLog("Oscillator: Short trigger activated");
    }
    else if (button == &playButton)
    {
        startPlayback();
        juce::Logger::writeToLog("Oscillator: Continuous play started");
    }
    else if (button == &stopButton)
    {
        stopPlayback();
        juce::Logger::writeToLog("Oscillator: Playback stopped");
    }
}

// Improve the sliderValueChanged method to immediately update phase increment
void OscillatorComponent::sliderValueChanged(juce::Slider* slider)
{
    if (slider == &frequencySlider)
    {
        currentFrequency = slider->getValue();
        // Immediately update phase increment when frequency changes
        phaseIncrement = 2.0 * juce::MathConstants<double>::pi * currentFrequency / sampleRate;
        
        // Log the update for debugging
        juce::Logger::writeToLog("Oscillator frequency changed: " + juce::String(currentFrequency) + 
                                "Hz, phase increment: " + juce::String(phaseIncrement));
                                
        // Force visualization update when playing
        if (playing || shortBurstActive)
        {
            generateVisualizationData();
        }
    }
    else if (slider == &amplitudeSlider)
    {
        currentAmplitude = slider->getValue();
        juce::Logger::writeToLog("Oscillator amplitude changed: " + juce::String(currentAmplitude));
        
        // Force visualization update when playing
        if (playing || shortBurstActive)
        {
            generateVisualizationData();
        }
    }
}

// Improve comboBoxChanged to log waveform changes
void OscillatorComponent::comboBoxChanged(juce::ComboBox* comboBox)
{
    if (comboBox == &waveformSelector)
    {
        int selectedId = comboBox->getSelectedId();
        
        // Store previous waveform for logging
        WaveformType prevWaveform = currentWaveform;
        
        switch (selectedId)
        {
            case 1:
                currentWaveform = Sine;
                break;
            case 2:
                currentWaveform = Square;
                break;
            case 3:
                currentWaveform = Triangle;
                break;
            case 4:
                currentWaveform = Saw;
                break;
        }
        
        // Log the change
        juce::String waveformNames[] = {"Sine", "Square", "Triangle", "Saw"};
        juce::Logger::writeToLog("Oscillator waveform changed: " + 
                               waveformNames[prevWaveform] + " -> " + 
                               waveformNames[currentWaveform]);
                               
        // Force visualization update when playing
        if (playing || shortBurstActive)
        {
            generateVisualizationData();
        }
    }
}

// Add this method implementation in OscillatorComponent.cpp:
void OscillatorComponent::generateVisualizationData()
{
    // Create a buffer specifically for visualization that shows exactly one cycle
    // This gives a cleaner visualization than using the audio buffer
    
    // Calculate how many samples we need for one complete cycle
    int samplesPerCycle = juce::jmax(16, (int)(sampleRate / currentFrequency));
    
    // Create a temporary buffer for a few cycles
    juce::AudioBuffer<float> visBuffer(1, samplesPerCycle * 2);
    visBuffer.clear();
    
    // Reset phase for clean visualization
    double visPhase = 0.0;
    double visPhaseInc = 2.0 * juce::MathConstants<double>::pi / samplesPerCycle;
    
    // Fill with the current waveform type
    float* data = visBuffer.getWritePointer(0);
    for (int i = 0; i < visBuffer.getNumSamples(); ++i)
    {
        // Generate sample based on current waveform
        float sample = 0.0f;
        
        switch (currentWaveform)
        {
            case Sine:
                sample = std::sin(visPhase);
                break;
            case Square:
                sample = (visPhase < juce::MathConstants<double>::pi) ? 1.0f : -1.0f;
                break;
            case Triangle:
                {
                    // Normalized phase between 0 and 1
                    double norm = visPhase / (2.0 * juce::MathConstants<double>::pi);
                    if (norm < 0.25)
                        sample = static_cast<float>(norm * 4.0);
                    else if (norm < 0.75)
                        sample = static_cast<float>(1.0 - (norm - 0.25) * 4.0);
                    else
                        sample = static_cast<float>(-1.0 + (norm - 0.75) * 4.0);
                }
                break;
            case Saw:
                sample = static_cast<float>(1.0 - 2.0 * (visPhase / (2.0 * juce::MathConstants<double>::pi)));
                break;
        }
        
        // Apply amplitude
        data[i] = sample * static_cast<float>(currentAmplitude);
        
        // Update phase
        visPhase += visPhaseInc;
        if (visPhase >= 2.0 * juce::MathConstants<double>::pi)
            visPhase -= 2.0 * juce::MathConstants<double>::pi;
    }
    
    // Send to visualizer
    const float* channelData = visBuffer.getReadPointer(0);
    oscilloscopeDisplay.pushBuffer(&channelData, 1, visBuffer.getNumSamples());
}

//==============================================================================
// OscillatorWindow Implementation
//==============================================================================

OscillatorWindow::OscillatorWindow(const juce::String& name)
    : DocumentWindow(name,
                     juce::Desktop::getInstance().getDefaultLookAndFeel()
                         .findColour(juce::ResizableWindow::backgroundColourId),
                     DocumentWindow::allButtons)
{
    oscillatorComponent = std::make_unique<OscillatorComponent>();
    
    setUsingNativeTitleBar(true);
    setContentOwned(oscillatorComponent.get(), true);
    setResizable(true, true);
    centreWithSize(550, 400); // Slightly larger size for better visibility
    setVisible(true);
    
    // Set a minimum size to ensure controls remain usable
    setResizeLimits(400, 300, 800, 600);
    
    juce::Logger::writeToLog("Oscillator window created");
}

OscillatorWindow::~OscillatorWindow()
{
    oscillatorComponent = nullptr;
}

void OscillatorWindow::closeButtonPressed()
{
    // Hide the window when close button is pressed instead of deleting
    setVisible(false);
}