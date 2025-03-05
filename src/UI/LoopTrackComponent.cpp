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
      loopLengthInBeats(16),
      syncToMasterTempo(true),
      lastUpdateTime(juce::Time::currentTimeMillis())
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
    volumeSlider.setValue(0.8);
    volumeSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    volumeSlider.setColour(juce::Slider::trackColourId, juce::Colour(100, 100, 100));
    volumeSlider.setColour(juce::Slider::thumbColourId, juce::Colours::white);
    volumeSlider.addListener(this);
    addAndMakeVisible(volumeSlider);
    
    // Initialize stop button
    stopButton.setButtonText("Stop");
    stopButton.addListener(this);
    stopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::darkred);
    stopButton.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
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

    // Start a timer to check for loop completion for auto-transition to overdub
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
void LoopTrackComponent::buttonClicked(juce::Button* button)
{
    if (button == &editButton)
    {
        showTrackSettingsDialog();
    }
    else if (button == &stopButton)
    {
        audioEngine.stopPlayback(trackIndex);
        audioEngine.stopRecording(trackIndex);
        updateTrackState();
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
            // FIXED: When stopping recording early, preserve playback position
            // Fill remaining with silence but continue from current position
            audioEngine.earlyStopRecordingAndPlay(engineTrackIndex); // New method to handle this cleanly
            
            // Update UI state
            currentState = TrackState::Playing;
            loopButton.setButtonText("PLAY");
            loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::green);
            break;
            
        case TrackState::Overdubbing:
            // End overdubbing to continue normal playback.
            // FIXED: Use engineTrackIndex here
            audioEngine.stopRecording(engineTrackIndex);
            currentState = TrackState::Playing;
            loopButton.setButtonText("PLAY");
            loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::green);
            break;
            
        case TrackState::Playing:
            // When playing, allow starting overdubbing.
            // FIXED: Use engineTrackIndex here
            if (audioEngine.startRecording(engineTrackIndex))
            {
                currentState = TrackState::Overdubbing;
                loopButton.setButtonText("DUB");
                loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::yellow);
            }
            break;
            
        case TrackState::Stopped:
            // Resume playback
            // FIXED: Use engineTrackIndex here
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
    
    // Update the progress indicator for both recording AND playback states
    if (currentState != TrackState::Empty)
    {
        if (currentState == TrackState::Recording) {
            // During recording, get recording progress instead of playback progress
            currentProgress = audioEngine.getRecordingProgress(engineTrackIndex);
        } else {
            // For playback/overdub states use normal playback progress
            currentProgress = audioEngine.getTrackProgress(engineTrackIndex);
        }
        
        // Update length label text
        lengthLabel.setText(getTrackLengthText(), juce::dontSendNotification);
        
        // Trigger a repaint to update the progress ring
        repaint();
    }
}

juce::String LoopTrackComponent::getTrackLengthText() const
{
    int engineTrackIndex = trackIndex;
    
    int lengthInSamples = audioEngine.getTrackLengthInSamples(engineTrackIndex);
    
    if (lengthInSamples > 0)
    {
        // Assuming 44100 samples per second
        double seconds = lengthInSamples / 44100.0;
        int wholeSeconds = static_cast<int>(seconds);
        int minutes = wholeSeconds / 60;
        int remainingSeconds = wholeSeconds % 60;
        
        return juce::String(minutes) + ":" + juce::String(remainingSeconds).paddedLeft('0', 2);
    }
    
    return "";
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
    // Create dialog window with options for this track
    juce::DialogWindow::LaunchOptions options;
    options.dialogTitle = "Track " + juce::String(trackIndex) + " Settings";
    
    // Create content component for the dialog
    auto* content = new juce::Component();
    content->setSize(300, 200);
    
    // Add loop length slider
    auto* loopLengthSlider = new juce::Slider(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
    loopLengthSlider->setRange(1, 32, 1);
    loopLengthSlider->setValue(loopLengthInBeats);
    loopLengthSlider->setTextValueSuffix(" beats");
    content->addAndMakeVisible(loopLengthSlider);
    
    // Add loop length label
    auto* loopLengthLabel = new juce::Label("", "Loop Length:");
    loopLengthLabel->attachToComponent(loopLengthSlider, true);
    content->addAndMakeVisible(loopLengthLabel);
    
    // Add sync to tempo toggle button
    auto* syncToggle = new juce::ToggleButton("Sync to Master Tempo");
    syncToggle->setToggleState(syncToMasterTempo, juce::dontSendNotification);
    content->addAndMakeVisible(syncToggle);
    
    // Add clear track button
    auto* clearButton = new juce::TextButton("Clear Track");
    clearButton->setColour(juce::TextButton::buttonColourId, juce::Colours::red);
    content->addAndMakeVisible(clearButton);
    
    // Position components
    loopLengthSlider->setBounds(120, 20, 160, 24);
    syncToggle->setBounds(20, 60, 200, 24);
    clearButton->setBounds(100, 150, 100, 30);
    
    // Set up callback for clear button
    clearButton->onClick = [this, loopLengthSlider, syncToggle]()
    {
        juce::NativeMessageBox::showOkCancelBox(
            juce::AlertWindow::WarningIcon,
            "Clear Track " + juce::String(trackIndex),
            "Are you sure you want to clear this track? This action cannot be undone.",
            nullptr,
            juce::ModalCallbackFunction::create([this, loopLengthSlider, syncToggle](int result)
            {
                if (result == 1) // 'OK' button pressed
                {
                    audioEngine.clearTrack(trackIndex);
                    updateTrackState();
                    
                    // Update settings from the dialog
                    loopLengthInBeats = static_cast<int>(loopLengthSlider->getValue());
                    syncToMasterTempo = syncToggle->getToggleState();
                    
                    // Apply settings to audio engine if needed
                    // (This would depend on additional methods in AudioEngine that would need to be implemented)
                }
            })
        );
    };
    
    // Assign content to dialog and set options
    options.content.setOwned(content);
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
