/*
  ==============================================================================

    LoopTrackComponent.cpp
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Implementation of the loop track component

  ==============================================================================
*/

#include "LoopTrackComponent.h"

// Add custom look and feel for round buttons
class RoundButtonLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawButtonBackground (juce::Graphics& g, juce::Button& button,
                               const juce::Colour& backgroundColour, bool isMouseOverButton, bool isButtonDown) override
    {
        auto bounds = button.getLocalBounds().toFloat();
        float radius = bounds.getWidth() * 0.5f;
        // Draw a filled circle for the button background
        g.setColour(backgroundColour);
        g.fillEllipse(bounds);
        // Optionally draw an outline
        g.setColour(backgroundColour.darker());
        g.drawEllipse(bounds, 1.0f);
    }
};
// Declare a static instance to be used by all LoopTrackComponents (lifetime managed by JUCE)
static RoundButtonLookAndFeel roundLookAndFeel;

//==============================================================================
LoopTrackComponent::LoopTrackComponent(int trackIdx, AudioEngine& audioEngineToUse)
    : trackIndex(trackIdx),
      audioEngine(audioEngineToUse),
      currentState(TrackState::Empty),
      currentProgress(0.0f),
      loopLengthInBeats(audioEngine.getTrackLoopLength(trackIdx)),  // Get value from AudioEngine
      syncToMasterTempo(audioEngine.getTrackSyncToTempo(trackIdx)), // Get sync value from AudioEngine
      lastUpdateTime(juce::Time::currentTimeMillis()),
      stopButtonMouseDownTime(0),
      isStopButtonBeingHeld(false)
{
    // Initialize track label
    trackLabel.setText("Track " + juce::String(trackIndex + 1), juce::dontSendNotification);
    trackLabel.setFont(juce::Font(16.0f, juce::Font::bold));
    trackLabel.setJustificationType(juce::Justification::centredLeft);
    trackLabel.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(trackLabel);
    
    // Initialize edit button
    editButton.setButtonText("Edit");
    editButton.addListener(this);
    editButton.setColour(juce::TextButton::buttonColourId, juce::Colour(70, 70, 70));
    editButton.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    addAndMakeVisible(editButton);
    
    // Initialize volume slider
    volumeSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    volumeSlider.setRange(0.0, 1.0, 0.01);
    volumeSlider.setValue(audioEngine.getTrackLengthInSamples(trackIndex) > 0 ? 
                          0.8 : audioEngine.getTrackVolume(trackIndex));
    volumeSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    volumeSlider.setColour(juce::Slider::trackColourId, juce::Colour(100, 100, 100));
    volumeSlider.setColour(juce::Slider::thumbColourId, juce::Colours::white);
    volumeSlider.addListener(this);
    addAndMakeVisible(volumeSlider);
    
    // Initialize stop button with mouse listeners for long-press detection
    stopButton.setButtonText("Stop");
    stopButton.addListener(this);
    stopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::darkred);
    stopButton.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    stopButton.addMouseListener(this, false); // Add this to monitor mouse events
    addAndMakeVisible(stopButton);
    
    // Initialize loop button
    loopButton.setButtonText("REC");
    loopButton.addListener(this);
    loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::darkgrey);
    loopButton.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    addAndMakeVisible(loopButton);
    
    // Initialize length label
    lengthLabel.setText("", juce::dontSendNotification);
    lengthLabel.setFont(juce::Font(12.0f));
    lengthLabel.setJustificationType(juce::Justification::centredRight);
    lengthLabel.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(lengthLabel);
    
    // Force loopButton to start in REC state with darkgrey colour
    currentState = TrackState::Empty;
    loopButton.setButtonText("REC");
    loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::darkgrey);
    
    // Assign the round look and feel to the loop button
    loopButton.setLookAndFeel(&roundLookAndFeel);
    
    // Initialize ALL tracks to Empty state - this fixes the random states issue
    // The explicit force ensures all tracks including track 5 start correctly
    audioEngine.clearTrack(trackIndex); // Force clear to ensure Empty state
    
    // Force loopButton to use REC state with correct coloring
    currentState = TrackState::Empty;
    loopButton.setButtonText("REC");
    loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::darkgrey);
    
    // Apply round button look and feel
    loopButton.setLookAndFeel(&roundLookAndFeel);
    
    // Update UI based on current state
    updateTrackState();
    updatePlaybackPosition();

    // Start a timer to check for loop completion for auto-transition
    startTimer(20); // Check every 20ms for smooth transitions
}

LoopTrackComponent::~LoopTrackComponent()
{
    stopTimer(); // Ensure timer is stopped
}

//==============================================================================
void LoopTrackComponent::paint(juce::Graphics& g)
{
    // Fill the background
    g.fillAll(juce::Colour(50, 50, 50));
    
    // Draw a border
    g.setColour(juce::Colours::grey);
    g.drawRect(getLocalBounds(), 1);
    
    // Draw the loop button with its progress indicator
    drawLoopButton(g);
    
    // Draw the highlighting effect for stop button when being held
    if (isStopButtonBeingHeld)
    {
        auto elapsed = juce::Time::currentTimeMillis() - stopButtonMouseDownTime;
        float percentComplete = jmin(1.0f, static_cast<float>(elapsed) / 2000.0f); // 2 seconds
        
        auto bounds = stopButton.getBounds();
        
        // Change color based on hold progress
        juce::Colour flashColor;
        if (percentComplete >= 1.0f) {
            // Use orange when fully held (after 2 seconds)
            flashColor = juce::Colours::orange.withAlpha(0.7f);
        } else {
            // Gradually turn red during hold
            flashColor = juce::Colours::red.withAlpha(percentComplete * 0.7f);
        }
        
        // Draw highlight effect around the stop button with rounded corners
        g.setColour(flashColor);
        // Use rounded rectangle for the border that matches the button style
        g.drawRoundedRectangle(bounds.expanded(2).toFloat(), 8.0f, 2.0f);
        
        // Optional: Change button color gradually to red/orange
        if (percentComplete < 1.0f) {
            stopButton.setColour(juce::TextButton::buttonColourId, 
                             juce::Colours::darkred.interpolatedWith(juce::Colours::red, percentComplete));
        } else {
            // Use orange when fully held to indicate it's ready to clear
            stopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::orange.darker());
        }
        
        // Force repaint to update the highlight effect
        if (percentComplete < 1.0f)
            repaint();
    }
}

void LoopTrackComponent::drawLoopButton(juce::Graphics& g)
{
    // Get the button bounds for reference
    juce::Rectangle<int> buttonBounds = loopButton.getBounds();
    
    // Create a slightly larger area around the button for the progress ring
    int padding = 5;
    juce::Rectangle<int> ringBounds = buttonBounds.expanded(padding);
    
    // Draw progress arc
    if (currentState != TrackState::Empty)
    {
        g.setColour(getStateColour().withAlpha(0.5f));
        
        float startAngle = -juce::MathConstants<float>::halfPi; // Start from top
        float endAngle = startAngle + juce::MathConstants<float>::twoPi * currentProgress;
        
        juce::Path arcPath;
        arcPath.addArc(ringBounds.toFloat().getX(),
                       ringBounds.toFloat().getY(),
                       ringBounds.toFloat().getWidth(),
                       ringBounds.toFloat().getHeight(),
                       startAngle,
                       endAngle,
                       true);

        g.strokePath(arcPath, juce::PathStrokeType(static_cast<float>(padding)));
    }
}

juce::Colour LoopTrackComponent::getStateColour() const
{
    switch (currentState)
    {
        case TrackState::Recording:
            return juce::Colours::red;
            
        case TrackState::Overdubbing:
            return juce::Colours::yellow;
            
        case TrackState::Playing:
            return juce::Colours::green;
            
        case TrackState::Stopped:
            return juce::Colours::orange;
            
        case TrackState::Empty:
        default:
            return juce::Colours::darkgrey;
    }
}

void LoopTrackComponent::resized()
{
    auto area = getLocalBounds().reduced(5);
    
    // Position track label
    trackLabel.setBounds(area.removeFromLeft(80));
    
    // Position edit button
    editButton.setBounds(area.removeFromLeft(60).reduced(2));
    
    // Add spacing
    area.removeFromLeft(5);
    
    // Position volume slider
    volumeSlider.setBounds(area.removeFromLeft(120).reduced(0, 10));
    
    // Add spacing
    area.removeFromLeft(5);
    
    // Position stop button
    stopButton.setBounds(area.removeFromLeft(60).reduced(2));
    
    // Add spacing
    area.removeFromLeft(5);
    
    // Position length label
    lengthLabel.setBounds(area.removeFromRight(80));
    
    // Position loop button (make it square)
    int loopButtonSize = juce::jmin(area.getWidth(), area.getHeight());
    loopButton.setBounds(area.getX() + (area.getWidth() - loopButtonSize) / 2,
                         area.getY() + (area.getHeight() - loopButtonSize) / 2,
                         loopButtonSize, loopButtonSize);
}

//==============================================================================
// Mouse event handlers for stop button long-press detection
void LoopTrackComponent::mouseDown(const juce::MouseEvent& event)
{
    if (event.eventComponent == &stopButton)
    {
        stopButtonMouseDownTime = juce::Time::currentTimeMillis();
        isStopButtonBeingHeld = true;
        repaint(); // Start the visual feedback
    }
}

void LoopTrackComponent::mouseUp(const juce::MouseEvent& event)
{
    if (event.eventComponent == &stopButton)
    {
        auto holdDuration = juce::Time::currentTimeMillis() - stopButtonMouseDownTime;
        isStopButtonBeingHeld = false;
        
        // Reset stop button appearance
        stopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::darkred);
        repaint();
        
        // If held for 2 seconds or longer, clear the track
        if (holdDuration >= 2000 && currentState != TrackState::Empty)
        {
            // Show a brief flash confirmation that track was cleared
            stopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::red.brighter());
            startTimer(20); // Make sure timer is running for visual updates
            
            // Clear the track
            audioEngine.clearTrack(trackIndex);
            updateTrackState();
            
            // Schedule a reset of the button color after a short delay
            juce::Timer::callAfterDelay(300, [this]() {
                stopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::darkred);
                repaint();
            });
        }
    }
}

void LoopTrackComponent::mouseExit(const juce::MouseEvent& event)
{
    if (event.eventComponent == &stopButton && isStopButtonBeingHeld)
    {
        // Cancel the long-press if mouse leaves the button
        isStopButtonBeingHeld = false;
        stopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::darkred);
        repaint();
    }
}

//==============================================================================
void LoopTrackComponent::buttonClicked(juce::Button* button)
{
    if (button == &editButton)
    {
        showTrackSettingsDialog();
    }
    else if (button == &stopButton)
    {
        // Check if track is in a state where stop is applicable
        // Don't use getLengthInSamples() as it's pre-allocated based on beats
        if (currentState != TrackState::Empty)
        {
            // Only perform normal stop action if this is a short click (not a long hold)
            if (!isStopButtonBeingHeld || (juce::Time::currentTimeMillis() - stopButtonMouseDownTime < 2000))
            {
                audioEngine.stopPlayback(trackIndex);
                audioEngine.stopRecording(trackIndex);
                updateTrackState();
            }
        }
    }
    else if (button == &loopButton)
    {
        handleLoopButtonClick();
    }
}

void LoopTrackComponent::handleLoopButtonClick()
{
    int engineTrackIndex = trackIndex;

    switch (currentState)
    {
        case TrackState::Empty:
            // Start recording
            if (audioEngine.startRecording(engineTrackIndex))
            {
                currentState = TrackState::Recording;
                loopButton.setButtonText("REC");
                loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::red);
            }
            break;
            
        case TrackState::Recording:
            // Fill remaining with silence but continue from current position
            audioEngine.earlyStopRecordingAndPlay(engineTrackIndex); // New method to handle this cleanly
            
            // Update UI state
            currentState = TrackState::Playing;
            loopButton.setButtonText("PLAY");
            loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::green);
            break;
            
        case TrackState::Overdubbing:
            // End overdubbing to continue normal playback.
            audioEngine.stopRecording(engineTrackIndex);
            currentState = TrackState::Playing;
            loopButton.setButtonText("PLAY");
            loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::green);
            break;
            
        case TrackState::Playing:
            // When playing, allow starting overdubbing.
            if (audioEngine.startRecording(engineTrackIndex))
            {
                currentState = TrackState::Overdubbing;
                loopButton.setButtonText("DUB");
                loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::yellow);
            }
            break;
            
        case TrackState::Stopped:
            // Resume playback
            audioEngine.startPlayback(engineTrackIndex);
            currentState = TrackState::Playing;
            loopButton.setButtonText("PLAY");
            loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::green);
            break;
    }
    
    repaint();
}

void LoopTrackComponent::sliderValueChanged(juce::Slider* slider)
{
    if (slider == &volumeSlider)
    {
        audioEngine.setTrackVolume(trackIndex, static_cast<float>(volumeSlider.getValue()));
    }
}

//==============================================================================
void LoopTrackComponent::updatePlaybackPosition()
{
    int engineTrackIndex = trackIndex;
    
    // Update the progress indicator for recording and playback states
    if (currentState != TrackState::Empty)
    {
        if (currentState == TrackState::Recording) {
            // During recording, get recording progress instead of playback progress
            currentProgress = audioEngine.getRecordingProgress(engineTrackIndex);
        } else {
            // For playback/overdub states use normal playback progress
            currentProgress = audioEngine.getTrackProgress(engineTrackIndex);
        }
        
        // Trigger a repaint to update the progress ring
        repaint();
    }
    
    // Always update length label text, regardless of track state
    lengthLabel.setText(getTrackLengthText(), juce::dontSendNotification);
}

juce::String LoopTrackComponent::getTrackLengthText() const
{
    int engineTrackIndex = trackIndex;
    
    // Get the track properties
    int beatsLength = audioEngine.getTrackLoopLength(engineTrackIndex);
    double bpm = audioEngine.getBPM();
    
    // Format beats length which should always be visible
    juce::String lengthText = juce::String(beatsLength) + " beats";
    
    // Check if track has actual recorded content (not just pre-allocated space)
    // Use currentState as the source of truth rather than lengthInSamples
    if (currentState != TrackState::Empty)
    {
        // For tracks with actual content (recorded, playing, etc.)
        int lengthInSamples = audioEngine.getTrackLengthInSamples(engineTrackIndex);
        
        // Calculate time in seconds with milliseconds
        double seconds = lengthInSamples / static_cast<double>(audioEngine.getCurrentSampleRate());
        int wholeSeconds = static_cast<int>(seconds);
        int minutes = wholeSeconds / 60;
        int remainingSeconds = wholeSeconds % 60;
        
        // Calculate milliseconds (keep 3 digits)
        int milliseconds = static_cast<int>((seconds - wholeSeconds) * 1000);
        
        // Format the string with beats and time including milliseconds
        juce::String timeStr = juce::String(minutes) + ":" + 
                              juce::String(remainingSeconds).paddedLeft('0', 2) + "." + 
                              juce::String(milliseconds).paddedLeft('0', 3);
        
        return lengthText + "\n" + timeStr;
    }
    else
    {
        // For empty tracks, calculate based on beats and BPM
        // Calculate expected time in seconds based on bpm and beats
        double seconds = (60.0 / bpm) * beatsLength;
        int wholeSeconds = static_cast<int>(seconds);
        int minutes = wholeSeconds / 60;
        int remainingSeconds = wholeSeconds % 60;
        
        // Calculate milliseconds (keep 3 digits)
        int milliseconds = static_cast<int>((seconds - wholeSeconds) * 1000);
        
        // Format the string with beats and time including milliseconds
        juce::String timeStr = juce::String(minutes) + ":" + 
                              juce::String(remainingSeconds).paddedLeft('0', 2) + "." + 
                              juce::String(milliseconds).paddedLeft('0', 3);
        
        return lengthText + "\n" + timeStr;
    }
}

void LoopTrackComponent::updateTrackState()
{
    bool isRecording = audioEngine.isTrackRecording(trackIndex);
    bool isPlaying = audioEngine.isTrackPlaying(trackIndex);
    
    if (isRecording && !isPlaying)
    {
        currentState = TrackState::Recording;
        loopButton.setButtonText("REC");
        loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::red);
    }
    else if (isRecording && isPlaying)
    {
        currentState = TrackState::Overdubbing;
        loopButton.setButtonText("DUB");
        loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::yellow);
    }
    else if (!isRecording && isPlaying)
    {
        currentState = TrackState::Playing;
        loopButton.setButtonText("PLAY");
        loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::green);
    }
    else if (audioEngine.getTrackLengthInSamples(trackIndex) > 0)
    {
        currentState = TrackState::Stopped;
        loopButton.setButtonText("PLAY");
        loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::orange);
    }
    else
    {
        currentState = TrackState::Empty;
        loopButton.setButtonText("REC");
        loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::darkgrey);
    }
    
    repaint();
}

void LoopTrackComponent::updateFromAudioEngine()
{
    int engineTrackIndex = trackIndex;
    
    // Explicitly check if we need to handle auto-transition to overdub mode
    if (currentState == TrackState::Recording)
    {
        if (audioEngine.isLoopFinished(engineTrackIndex) && audioEngine.isTrackRecording(engineTrackIndex))
        {
            // Auto-transition to overdub mode
            audioEngine.startOverdubbingAfterRecording(engineTrackIndex);
            
            currentState = TrackState::Overdubbing;
            loopButton.setButtonText("DUB");
            loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::yellow);
        }
    }
    
    // Regular updates
    updateTrackState();
    updatePlaybackPosition();
}

//==============================================================================
void LoopTrackComponent::showTrackSettingsDialog()
{
    // Track if we're in empty state when opening dialog
    bool isEmptyState = (currentState == TrackState::Empty);
    
    // Create dialog window with options for this track
    juce::DialogWindow::LaunchOptions options;
    options.dialogTitle = "Track " + juce::String(trackIndex + 1) + " Settings";
    
    // Create content component for the dialog
    class SettingsPanel : public juce::Component
    {
    public:
        SettingsPanel()
        {
            // Set dark background color matching the app
            setColour(juce::ResizableWindow::backgroundColourId, juce::Colour(40, 40, 40));
        }
        
        void paint(juce::Graphics& g) override
        {
            // Fill with dark background matching other windows in the app
            g.fillAll(juce::Colour(40, 40, 40));
            
            // Add subtle gradient
            juce::ColourGradient gradient(
                juce::Colour(50, 50, 50), 0, 0,
                juce::Colour(35, 35, 35), 0, getHeight(),
                false);
            g.setGradientFill(gradient);
            g.fillRect(getLocalBounds());
            
            // Draw a border
            g.setColour(juce::Colours::grey.darker());
            g.drawRect(getLocalBounds(), 1);
        }
    };
    
    auto* content = new SettingsPanel();
    content->setSize(300, 280); // Increased height for new controls
    
    // Reference to the explanation label for enabling/disabling
    juce::Label* noteLabel = nullptr;
    
    // Add loop length slider
    auto* loopLengthSlider = new juce::Slider(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
    loopLengthSlider->setRange(1, 32, 1);
    loopLengthSlider->setValue(loopLengthInBeats);
    loopLengthSlider->setTextValueSuffix(" beats");
    loopLengthSlider->setColour(juce::Slider::textBoxTextColourId, juce::Colours::white);
    loopLengthSlider->setColour(juce::Slider::trackColourId, juce::Colour(100, 100, 100));
    loopLengthSlider->setColour(juce::Slider::thumbColourId, juce::Colours::white);
    content->addAndMakeVisible(loopLengthSlider);
    
    // Add loop length label
    auto* loopLengthLabel = new juce::Label("", "Loop Length:");
    loopLengthLabel->attachToComponent(loopLengthSlider, true);
    loopLengthLabel->setColour(juce::Label::textColourId, juce::Colours::white);
    content->addAndMakeVisible(loopLengthLabel);
    
    // Add sync to tempo toggle button
    auto* syncToggle = new juce::ToggleButton("Sync to Master Tempo");
    syncToggle->setToggleState(syncToMasterTempo, juce::dontSendNotification);
    syncToggle->setColour(juce::ToggleButton::textColourId, juce::Colours::white);
    content->addAndMakeVisible(syncToggle);
    
    // Add pan slider
    auto* panSlider = new juce::Slider(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
    panSlider->setRange(-1.0, 1.0, 0.01);
    panSlider->setValue(audioEngine.getTrackPan(trackIndex));
    panSlider->setTextValueSuffix("");
    panSlider->setColour(juce::Slider::textBoxTextColourId, juce::Colours::white);
    panSlider->setColour(juce::Slider::trackColourId, juce::Colour(100, 100, 100));
    panSlider->setColour(juce::Slider::thumbColourId, juce::Colours::white);
    content->addAndMakeVisible(panSlider);
    
    // Add pan label
    auto* panLabel = new juce::Label("", "Pan (L/R):");
    panLabel->attachToComponent(panSlider, true);
    panLabel->setColour(juce::Label::textColourId, juce::Colours::white);
    content->addAndMakeVisible(panLabel);
    
    // Add input monitoring toggle
    auto* monitorToggle = new juce::ToggleButton("Input Monitoring");
    monitorToggle->setToggleState(audioEngine.getTrackInputMonitoring(trackIndex), juce::dontSendNotification);
    monitorToggle->setColour(juce::ToggleButton::textColourId, juce::Colours::white);
    content->addAndMakeVisible(monitorToggle);
    
    // Add clear track button
    auto* clearButton = new juce::TextButton("Clear Track");
    clearButton->setColour(juce::TextButton::buttonColourId, juce::Colours::darkred);
    clearButton->setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    content->addAndMakeVisible(clearButton);

    // Add apply button for saving settings
    auto* applyButton = new juce::TextButton("Apply Settings");
    applyButton->setColour(juce::TextButton::buttonColourId, juce::Colours::green.darker());
    applyButton->setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    content->addAndMakeVisible(applyButton);
    
    // Add the listener for loop length changes to update time calculation immediately
    loopLengthSlider->onValueChange = [this, loopLengthSlider]() {
        // Temporarily update the local beats value for time calculation
        int newBeats = static_cast<int>(loopLengthSlider->getValue());
        
        // Update audio engine temporarily (without committing to settings yet)
        // This allows proper time calculation
        audioEngine.setTrackLoopLength(trackIndex, newBeats);
        
        // Update the display to show the new time calculation
        updatePlaybackPosition();
    };
    
    // If track has content and is not in Empty state, disable editing loop length
    if (!isEmptyState)
    {
        loopLengthSlider->setEnabled(false);
        loopLengthSlider->setAlpha(0.6f);
        
        // Add explanatory text
        noteLabel = new juce::Label("", "Note: Loop length can only be changed when track is empty");
        noteLabel->setFont(juce::Font(12.0f, juce::Font::italic));
        noteLabel->setJustificationType(juce::Justification::centred);
        noteLabel->setColour(juce::Label::textColourId, juce::Colours::lightgrey);
        content->addAndMakeVisible(noteLabel);
        noteLabel->setBounds(10, 90, 280, 20);
    }
    
    // Position components
    loopLengthSlider->setBounds(120, 20, 160, 24);
    syncToggle->setBounds(20, 60, 200, 24);
    panSlider->setBounds(120, 120, 160, 24);
    monitorToggle->setBounds(20, 160, 200, 24);
    clearButton->setBounds(40, 230, 100, 30);
    applyButton->setBounds(160, 230, 100, 30);
    
    // Set up callback for clear button
    clearButton->onClick = [this, loopLengthSlider, syncToggle, panSlider, monitorToggle, noteLabel, content]()
    {
        juce::NativeMessageBox::showOkCancelBox(
            juce::AlertWindow::WarningIcon,
            "Clear Track " + juce::String(trackIndex + 1),
            "Are you sure you want to clear this track? This action cannot be undone.",
            nullptr,
            juce::ModalCallbackFunction::create([this, loopLengthSlider, syncToggle, panSlider, monitorToggle, noteLabel, content](int result)
            {
                if (result == 1)
                {
                    // Update settings from the dialog first
                    loopLengthInBeats = static_cast<int>(loopLengthSlider->getValue());
                    syncToMasterTempo = syncToggle->getToggleState();
                    
                    // Apply settings to audio engine
                    audioEngine.setTrackLoopLength(trackIndex, loopLengthInBeats);
                    audioEngine.setTrackSyncToTempo(trackIndex, syncToMasterTempo);
                    audioEngine.setTrackPan(trackIndex, static_cast<float>(panSlider->getValue()));
                    audioEngine.setTrackInputMonitoring(trackIndex, monitorToggle->getToggleState());
                    
                    // Now clear the track
                    audioEngine.clearTrack(trackIndex);
                    updateTrackState();
                    
                    // Make sure the length label is updated after clearing
                    updatePlaybackPosition();
                    
                    // Enable the loop length slider immediately since the track is now empty
                    loopLengthSlider->setEnabled(true);
                    loopLengthSlider->setAlpha(1.0f);
                    
                    // Hide the note label if it exists
                    if (noteLabel != nullptr)
                    {
                        noteLabel->setVisible(false);
                    }
                }
            })
        );
    };
    
    // Setup callback for apply button
    applyButton->onClick = [this, loopLengthSlider, syncToggle, panSlider, monitorToggle, isEmptyState, content]()
    {
        // Always update sync setting
        syncToMasterTempo = syncToggle->getToggleState();
        audioEngine.setTrackSyncToTempo(trackIndex, syncToMasterTempo);
        
        // Always update pan and monitoring
        audioEngine.setTrackPan(trackIndex, static_cast<float>(panSlider->getValue()));
        audioEngine.setTrackInputMonitoring(trackIndex, monitorToggle->getToggleState());
        
        // Only update loop length if track is empty
        if (isEmptyState)
        {
            loopLengthInBeats = static_cast<int>(loopLengthSlider->getValue());
            audioEngine.setTrackLoopLength(trackIndex, loopLengthInBeats);
        }
        
        // Make sure the length label is updated with new settings
        updatePlaybackPosition();
        
        // Close dialog (find the DialogWindow parent and call closeButtonPressed)
        if (juce::DialogWindow* dw = dynamic_cast<juce::DialogWindow*>(content->getTopLevelComponent()))
            dw->closeButtonPressed();
    };
    
    // Assign content to dialog and set options
    options.content.setOwned(content);
    options.dialogBackgroundColour = juce::Colour(40, 40, 40); // Match app background
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = false;
    
    // Show the dialog
    options.launchAsync();
}

void LoopTrackComponent::timerCallback() // Add this method to handle auto-transition
{
    int engineTrackIndex = trackIndex;
    
    // Check if the loop is finished while recording to handle auto-transition
    if (currentState == TrackState::Recording && 
        audioEngine.isLoopFinished(engineTrackIndex) && 
        audioEngine.isTrackRecording(engineTrackIndex))
    {
        // Auto-transition to overdub mode when full loop cycle completes
        audioEngine.startOverdubbingAfterRecording(engineTrackIndex);
        
        // Update UI state
        currentState = TrackState::Overdubbing;
        loopButton.setButtonText("DUB");
        loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::yellow);
        
        // Trigger repaint to update progress ring
        repaint();
    }
    
    // Regular position update
    updatePlaybackPosition();
}
