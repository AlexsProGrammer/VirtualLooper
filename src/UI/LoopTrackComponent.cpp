/*
  ==============================================================================

    LoopTrackComponent.cpp
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Implementation of the loop track component

  ==============================================================================
*/

#include "LoopTrackComponent.h"
#include "MenuStateManager.h"

// Initialize the static vector to store all track components
std::vector<LoopTrackComponent*> LoopTrackComponent::allTracks;

// Add custom look and feel for round buttons
class RoundButtonLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                             const juce::Colour& backgroundColour, 
                             bool /* isMouseOverButton */, 
                             bool /* isButtonDown */) override
    {
        // Use button's internal state instead of the parameters
        bool isOver = button.isOver();
        bool isDown = button.isDown();
        
        float brightnessOffset = isDown ? -0.1f : (isOver ? 0.1f : 0.0f);
        auto bounds = button.getLocalBounds().toFloat().reduced(1.0f);
        auto buttonColor = backgroundColour.brighter(brightnessOffset);
        
        g.setColour(buttonColor);
        g.fillRoundedRectangle(bounds, bounds.getHeight() * 0.5f);
        
        g.setColour(buttonColor.darker());
        g.drawRoundedRectangle(bounds, bounds.getHeight() * 0.5f, 1.0f);
    }
};
// Declare a static instance to be used by all LoopTrackComponents (lifetime managed by JUCE)
static RoundButtonLookAndFeel roundLookAndFeel; // returns a reference to a static local variable
// This ensures it's only initialized when first needed, after JUCE's Colours are initialized
juce::LookAndFeel_V4& getRoundLookAndFeel()
{
    static RoundButtonLookAndFeel instance;
    return instance;
}

//==============================================================================
LoopTrackComponent::LoopTrackComponent(int trackIdx, AudioEngine& audioEngineToUse, SettingsManager& settingsMgr)
    : trackIndex(trackIdx),
      audioEngine(audioEngineToUse),
      settingsManager(&settingsMgr),
      currentState(TrackState::Empty),
      currentProgress(0.0f),
      loopLengthInBeats(audioEngine.getTrackLoopLength(trackIdx)),  // Get value from AudioEngine
      syncToMasterTempo(audioEngine.getTrackSyncToTempo(trackIdx)), // Get sync value from AudioEngine
      lastUpdateTime(juce::Time::currentTimeMillis()),
      stopButtonMouseDownTime(0),
      isStopButtonBeingHeld(false),
      editButtonMouseDownTime(0),
      isEditButtonBeingHeld(false),
      isSelected(false),
      isCompatible(true),  // Start all tracks as compatible
      menuManager(nullptr),
      lastLoopButtonClickTime(0),
      isManualStateChange(false),
      stateChangeProtectionCount(0)
{
    // Register this track in the static list for multi-selection management
    allTracks.push_back(this);

    // Initialize track label
    trackLabel.setText("Track " + juce::String(trackIndex + 1), juce::dontSendNotification);
    trackLabel.setFont(juce::Font({}, 16.0f, juce::Font::bold));
    trackLabel.setJustificationType(juce::Justification::centredLeft);
    trackLabel.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(trackLabel);
    
    // Initialize edit button with mouse listeners for long-press detection
    editButton.setButtonText("Edit");
    editButton.addListener(this);
    editButton.setColour(juce::TextButton::buttonColourId, juce::Colour(70, 70, 70));
    editButton.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    editButton.addMouseListener(this, false); // Add this to monitor mouse events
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
    
    // Initialize undo button
    undoButton.setButtonText("U"); // Undo
    undoButton.addListener(this);
    undoButton.setColour(juce::TextButton::buttonColourId, juce::Colours::orangered);
    undoButton.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    undoButton.setEnabled(false); // Initially disabled until a track has an overdub to undo
    addAndMakeVisible(undoButton);
    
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
    loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::darkgrey); // Start with grey color
    loopButton.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    addAndMakeVisible(loopButton);
    
    // Initialize length label
    lengthLabel.setText("", juce::dontSendNotification);
    lengthLabel.setFont(juce::Font(12.0f));
    lengthLabel.setJustificationType(juce::Justification::centredRight);
    lengthLabel.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(lengthLabel);
    
    // Initialize track number label (new large number label)
    trackNumberLabel.setText(juce::String(trackIndex + 1), juce::dontSendNotification);
    trackNumberLabel.setFont(juce::Font({}, 36.0f, juce::Font::bold));
    trackNumberLabel.setJustificationType(juce::Justification::centredLeft);
    trackNumberLabel.setColour(juce::Label::textColourId, juce::Colours::white.withAlpha(0.6f));
    addAndMakeVisible(trackNumberLabel);
    
    // Force clear track on startup to ensure proper initial state
    audioEngine.clearTrack(trackIndex);
    
    // Apply round button look and feel
    loopButton.setLookAndFeel(&getRoundLookAndFeel());
    stopButton.setLookAndFeel(&getRoundLookAndFeel());
    undoButton.setLookAndFeel(&getRoundLookAndFeel());
    
    // Set the correct initial state
    currentState = TrackState::Empty;
    loopButton.setButtonText("REC");
    loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::darkgrey);
    
    // Update UI based on current state
    updateTrackState();
    updatePlaybackPosition();

    // Start a timer to check for loop completion for auto-transition
    startTimer(20); // Check every 20ms for smooth transitions

    // After clearing track, force empty tracks to not be compatible
    if (!audioEngine.hasContent(trackIndex))
        setCompatible(false);
    
    // Initialize audio visualizer
    audioVisualizer = std::make_unique<AdvancedAudioVisualizerComponent>();
    audioVisualizer->setNumBars(4); // Smaller bars for compact display
    audioVisualizer->setShowDbLabel(true); // Show dB label for track visualizers
    audioVisualizer->setThresholds(0.65f, 0.85f); // Blue up to 65%, yellow to 85%, then red
    addAndMakeVisible(*audioVisualizer);
}

LoopTrackComponent::LoopTrackComponent(int trackIdx, AudioEngine& audioEngineToUse)
    : trackIndex(trackIdx),
      audioEngine(audioEngineToUse),
      settingsManager(nullptr),
      currentState(TrackState::Empty),
      currentProgress(0.0f),
      loopLengthInBeats(audioEngine.getTrackLoopLength(trackIdx)),  // Get value from AudioEngine
      syncToMasterTempo(audioEngine.getTrackSyncToTempo(trackIdx)), // Get sync value from AudioEngine
      lastUpdateTime(juce::Time::currentTimeMillis()),
      stopButtonMouseDownTime(0),
      isStopButtonBeingHeld(false),
      editButtonMouseDownTime(0),
      isEditButtonBeingHeld(false),
      isSelected(false),
      isCompatible(true),  // Start all tracks as compatible
      menuManager(nullptr),
      lastLoopButtonClickTime(0),
      isManualStateChange(false),
      stateChangeProtectionCount(0)
{
    // Register this track in the static list for multi-selection management
    allTracks.push_back(this);

    // Initialize track label
    trackLabel.setText("Track " + juce::String(trackIndex + 1), juce::dontSendNotification);
    trackLabel.setFont(juce::Font({}, 16.0f, juce::Font::bold));
    trackLabel.setJustificationType(juce::Justification::centredLeft);
    trackLabel.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(trackLabel);
    
    // Initialize edit button with mouse listeners for long-press detection
    editButton.setButtonText("Edit");
    editButton.addListener(this);
    editButton.setColour(juce::TextButton::buttonColourId, juce::Colour(70, 70, 70));
    editButton.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    editButton.addMouseListener(this, false); // Add this to monitor mouse events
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
    
    // Initialize undo button
    undoButton.setButtonText("U"); // Undo
    undoButton.addListener(this);
    undoButton.setColour(juce::TextButton::buttonColourId, juce::Colours::orangered);
    undoButton.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    undoButton.setEnabled(false); // Initially disabled until a track has an overdub to undo
    addAndMakeVisible(undoButton);
    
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
    loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::darkgrey); // Start with grey color
    loopButton.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    addAndMakeVisible(loopButton);
    
    // Initialize length label
    lengthLabel.setText("", juce::dontSendNotification);
    lengthLabel.setFont(juce::Font(12.0f));
    lengthLabel.setJustificationType(juce::Justification::centredRight);
    lengthLabel.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(lengthLabel);
    
    // Initialize track number label (new large number label)
    trackNumberLabel.setText(juce::String(trackIndex + 1), juce::dontSendNotification);
    trackNumberLabel.setFont(juce::Font({}, 36.0f)); //, juce::Font::bold));
    trackNumberLabel.setJustificationType(juce::Justification::centredLeft);
    trackNumberLabel.setColour(juce::Label::textColourId, juce::Colours::white.withAlpha(0.6f));
    addAndMakeVisible(trackNumberLabel);
    
    // Force clear track on startup to ensure proper initial state
    audioEngine.clearTrack(trackIndex);
    
    // Apply round button look and feel
    loopButton.setLookAndFeel(&getRoundLookAndFeel());
    stopButton.setLookAndFeel(&getRoundLookAndFeel());
    undoButton.setLookAndFeel(&getRoundLookAndFeel());
    
    // Set the correct initial state
    currentState = TrackState::Empty;
    loopButton.setButtonText("REC");
    loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::darkgrey);
    
    // Update UI based on current state
    updateTrackState();
    updatePlaybackPosition();

    // Start a timer to check for loop completion for auto-transition
    startTimer(20); // Check every 20ms for smooth transitions

    // After clearing track, force empty tracks to not be compatible
    if (!audioEngine.hasContent(trackIndex))
        setCompatible(false);
    
    // Initialize audio visualizer
    audioVisualizer = std::make_unique<AdvancedAudioVisualizerComponent>();
    audioVisualizer->setNumBars(4); // Smaller bars for compact display
    audioVisualizer->setShowDbLabel(true); // Show dB label for track visualizers
    audioVisualizer->setThresholds(0.65f, 0.85f); // Blue up to 65%, yellow to 85%, then red
    addAndMakeVisible(*audioVisualizer);
}

LoopTrackComponent::~LoopTrackComponent()
{
    stopTimer(); // Ensure timer is stopped
    
    // Remove this track from the static list
    auto it = std::find(allTracks.begin(), allTracks.end(), this);
    if (it != allTracks.end())
        allTracks.erase(it);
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
        float holdMs = (float)(getHoldTime() * 1000.0f);
        float percentComplete = jmin(1.0f, static_cast<float>(elapsed) / holdMs); // 2 seconds
        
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
        
        // Draw a circular highlight effect around the stop button that matches the button shape
        g.setColour(flashColor);
        
        // Calculate the circle parameters (centered on button with a bit more radius)
        float centerX = bounds.getCentreX();
        float centerY = bounds.getCentreY();
        float radius = bounds.getWidth() * 0.5f + 3.0f; // Slightly larger than the button
        
        // Draw the circular highlight
        g.drawEllipse(centerX - radius, centerY - radius, radius * 2, radius * 2, 2.0f);
        
        // Optional: Draw a progress arc around the button
        if (percentComplete < 1.0f) {
            juce::Path arcPath;
            float startAngle = -juce::MathConstants<float>::halfPi; // Start at top
            float endAngle = startAngle + juce::MathConstants<float>::twoPi * percentComplete;
            
            arcPath.addArc(centerX - radius, centerY - radius, radius * 2, radius * 2, 
                          startAngle, endAngle, true);
            
            g.strokePath(arcPath, juce::PathStrokeType(2.5f));
        }
        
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
    
    // Draw the highlighting effect for edit button when being held
    if (isEditButtonBeingHeld)
    {
        auto elapsed = juce::Time::currentTimeMillis() - editButtonMouseDownTime;
        float holdMs = (float)(getHoldTime() * 1000.0f);
        float percentComplete = jmin(1.0f, static_cast<float>(elapsed) / holdMs); // 2 seconds
        
        auto bounds = editButton.getBounds();
        
        // Change color based on hold progress
        juce::Colour flashColor;
        if (percentComplete >= 1.0f) {
            // Use orange when fully held (after 2 seconds)
            flashColor = juce::Colours::orange.withAlpha(0.7f);
        } else {
            // Gradually turn orange during hold
            flashColor = juce::Colours::orange.withAlpha(percentComplete * 0.7f);
        }
        
        // Draw highlight effect around the edit button with rounded corners
        g.setColour(flashColor);
        g.drawRoundedRectangle(bounds.expanded(2).toFloat(), 8.0f, 2.0f);
        
        // Change button color gradually to orange
        if (percentComplete < 1.0f) {
            editButton.setColour(juce::TextButton::buttonColourId, 
                             juce::Colour(70, 70, 70).interpolatedWith(juce::Colours::orange.darker(), percentComplete));
        } else {
            // Use orange when fully held
            editButton.setColour(juce::TextButton::buttonColourId, juce::Colours::orange.darker());
        }
        
        // Force repaint to update the highlight effect
        if (percentComplete < 1.0f)
            repaint();
    }
    
    // Note: Removed colored border for selected tracks, only edit button color is used now

    // Remove the text overlays as they can block the buttons
    // if (isEditButtonBeingHeld)
    //    g.drawFittedText("Holding Edit", editButton.getBounds(), juce::Justification::centred, 1);

    // if (isStopButtonBeingHeld)
    //    g.drawFittedText("Holding Stop", stopButton.getBounds(), juce::Justification::centred, 1);
}

void LoopTrackComponent::drawLoopButton(juce::Graphics& g)
{
    // Get the button bounds for reference
    juce::Rectangle<int> buttonBounds = loopButton.getBounds();
    
    // Create a slightly larger area around the button for the progress ring
    int padding = 8; // Increased from 5 for a thicker ring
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
    
    // Track number is now positioned in resized() method, not here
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
    // Get the available area, with slight padding
    auto area = getLocalBounds().reduced(5);
    
    // Calculate dimensions based on the available space
    float mainWidth = area.getWidth();
    float mainHeight = area.getHeight();
    
    // Define sizes for different elements (flexible based on available space)
    int editButtonHeight = jmin(40, (int)(mainHeight * 0.12f));
    int labelHeight = jmin(25, (int)(mainHeight * 0.08f));
    int sliderWidth = jmin(40, (int)(mainWidth * 0.15f));
    int visualizerWidth = jmin(40, (int)(mainWidth * 0.15f));
    
    // Start with track label at top
    trackLabel.setBounds(area.removeFromTop(labelHeight));
    
    // Split the remaining area into top and bottom sections
    // Bottom section is for the main play/record/dub button - make it larger
    int mainButtonSize = jmin(140, (int)(mainWidth * 0.55f)); // Increased from 45% to 55%
    int bottomSectionHeight = mainButtonSize + labelHeight + 20; // Increased padding
    
    auto topSection = area.removeFromTop(area.getHeight() - bottomSectionHeight);
    auto bottomSection = area; // What remains is the bottom section
    
    // Create two columns in the top section with appropriate widths
    auto leftColumn = topSection.removeFromLeft(topSection.getWidth() * 0.5f);
    auto rightColumn = topSection;
    
    // Left column layout - compact vertical arrangement of buttons
    // Calculate the total height needed for buttons + spacing
    int totalButtonsHeight = editButtonHeight * 3 + 10; // 3 buttons + small spacing between them
    
    // Calculate available height and determine Y position to center the button group
    int leftColumnAvailableHeight = leftColumn.getHeight();
    // int startY = (leftColumnAvailableHeight - totalButtonsHeight) / 2;
    
    // If startY is negative, just start at 0 and reduce spacing
    int startY = 0; //  jmax(0, startY);
    
    // Position edit button at top
    editButton.setBounds(leftColumn.getX() + 3, 
                         leftColumn.getY() + startY, 
                         leftColumn.getWidth() - 6, 
                         editButtonHeight);
    
    // Position undo button below edit button with minimal spacing
    int undoButtonSize = jmin(40, (int)(leftColumn.getWidth() * 0.4f));
    int undoButtonX = leftColumn.getCentreX() - undoButtonSize/2;
    int undoButtonY = editButton.getBottom() + 15;
    undoButton.setBounds(undoButtonX, 
                         undoButtonY, 
                         undoButtonSize, 
                         undoButtonSize);
    
    // Position stop button below undo button with minimal spacing
    int stopButtonSize = jmin(leftColumn.getWidth() - 6, (int)(leftColumn.getWidth() * 0.6f));
    int stopButtonX = leftColumn.getCentreX() - stopButtonSize / 2;
    int stopButtonY = undoButtonY + undoButtonSize + 15;
    stopButton.setBounds(stopButtonX, 
                         stopButtonY, 
                         stopButtonSize, 
                         stopButtonSize);
    
    // Right column layout 
    // - Volume slider (vertical) with visualizer next to it
    auto sliderArea = rightColumn.removeFromTop(rightColumn.getHeight() * 0.8f);
    
    // First position the visualizer so that the slider can take remaining width
    int visualizerHeight = sliderArea.getHeight() - 20; // Leave space for dB label
    if (audioVisualizer != nullptr)
    {
        audioVisualizer->setBounds(
            sliderArea.getRight() - visualizerWidth - 5,
            sliderArea.getY() + 5,
            visualizerWidth,
            visualizerHeight
        );
    }
    
    // Position volume slider - vertical
    volumeSlider.setSliderStyle(juce::Slider::LinearVertical);
    volumeSlider.setBounds(
        sliderArea.getX() + 5,
        sliderArea.getY() + 5,
        sliderWidth,
        visualizerHeight
    );
    
    // Bottom section layout
    
    // Position track number label at the top left of bottom section
    int trackNumberWidth = 40;
    int trackNumberHeight = 40;
    trackNumberLabel.setBounds(
        bottomSection.getX() + 5,
        bottomSection.getY() - 15,
        trackNumberWidth,
        trackNumberHeight
    );
    
    // Position length label at bottom right
    int lengthLabelWidth = 120;
    lengthLabel.setBounds(
        bottomSection.getRight() - lengthLabelWidth,
        bottomSection.getBottom() - labelHeight,
        lengthLabelWidth,
        labelHeight
    );
    
    // Position the main loop button (centered, larger size)
    int loopButtonY = bottomSection.getY() + 5; // Less padding at top
    int loopButtonX = bottomSection.getCentreX() - mainButtonSize / 2;
    loopButton.setBounds(loopButtonX, loopButtonY, mainButtonSize, mainButtonSize);
}

//==============================================================================
// Mouse event handlers for button long-press detection
void LoopTrackComponent::mouseDown(const juce::MouseEvent& event)
{
    if (event.eventComponent == &stopButton)
    {
        stopButtonMouseDownTime = juce::Time::currentTimeMillis();
        isStopButtonBeingHeld = true;
        repaint(); // Start the visual feedback
    }
    else if (event.eventComponent == &editButton)
    {
        editButtonMouseDownTime = juce::Time::currentTimeMillis();
        isEditButtonBeingHeld = true;
        repaint(); // Start the visual feedback
    }
}

void LoopTrackComponent::mouseUp(const juce::MouseEvent& event)
{
    float holdMs = (float)(getHoldTime() * 1000.0f);
    // auto holdDurationButton = (settingsManager != nullptr) ? settingsManager.getButtonHoldDuration() : 2.0f;
    // juce::uint32 holdMs = (juce::uint32)(holdDurationButton * 1000.0f);

    if (event.eventComponent == &stopButton)
    {
        auto holdDuration = juce::Time::currentTimeMillis() - stopButtonMouseDownTime;
        isStopButtonBeingHeld = false;
        stopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::darkred);
        repaint();
        DBG("Stop button hold duration: " << holdDuration << "ms  " << getHoldTime() << "ms" << "  " << holdMs);
        
        if (holdDuration >= holdMs && currentState != TrackState::Empty)
        {
            // Show a brief flash confirmation that track was cleared
            stopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::red.brighter());
            startTimer(20); // Make sure timer is running for visual updates
            
            // Clear the track
            audioEngine.clearTrack(trackIndex);
            updateTrackState(); // <--- Added for instant feedback
            
            // Schedule a reset of the button color after a short delay
            juce::Timer::callAfterDelay(300, [this]() {
                stopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::darkred);
                repaint();
            });
        }
        else
        {
            // If held for less than 2 seconds, perform normal stop action
            if (currentState != TrackState::Empty)
            {
                audioEngine.stopPlayback(trackIndex);
                audioEngine.stopRecording(trackIndex);
                updateTrackState(); // <--- Added for instant feedback
            }
        }
    }
    else if (event.eventComponent == &editButton)
    {
        auto holdDuration = juce::Time::currentTimeMillis() - editButtonMouseDownTime;
        isEditButtonBeingHeld = false;
        
        // Reset edit button appearance based on selection state
        if (isSelected)
            editButton.setColour(juce::TextButton::buttonColourId, juce::Colours::red);
        else if (isCompatible)
            editButton.setColour(juce::TextButton::buttonColourId, juce::Colours::blue);
        else
            editButton.setColour(juce::TextButton::buttonColourId, juce::Colour(70, 70, 70));
        
        repaint();
        
        // If held for 2 seconds or longer, show track settings dialog
        if (holdDuration >= holdMs)
        {
            // Show track settings dialog
            handleEditButtonLongPress();
        }
        else
        {
            // For short click - handle track selection
            if (isSelected)
            {
                // Deselect already selected track
                setSelected(false);
                // Update multi-selection state for other tracks
                updateMultiSelection(this, false);
                // Update menu manager with selected tracks
                updateSelectionState();
                // Force immediate compatibility check
                refreshAllTrackCompatiblity();
            }
            else
            {
                // Check if any other track is currently selected
                bool anyOtherTrackSelected = false;
                for (auto* track : allTracks) {
                    if (track != this && track->isSelected) {
                        anyOtherTrackSelected = true;
                        break;
                    }
                }
                
                // MODIFIED: Allow selecting empty tracks - remove content check
                bool canBeSelected = true;
                
                // If other tracks are selected, check compatibility
                if (anyOtherTrackSelected && !isCompatible) {
                    canBeSelected = false;
                }
                
                if (canBeSelected) {
                    setSelected(true);
                    // Update multi-selection state for other tracks
                    updateMultiSelection(this, true);
                    // Update menu manager with selected tracks
                    updateSelectionState();
                    // Force immediate compatibility check
                    refreshAllTrackCompatiblity();
                }
            }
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
    else if (event.eventComponent == &editButton && isEditButtonBeingHeld)
    {
        // Cancel the long-press if mouse leaves the button
        isEditButtonBeingHeld = false;
        editButton.setColour(juce::TextButton::buttonColourId, juce::Colour(70, 70, 70));
        repaint();
    }
}

//==============================================================================
void LoopTrackComponent::buttonClicked(juce::Button* button)
{
    if (button == &editButton)
    {
        // Short clicks are now handled in mouseUp for the selection functionality
        // The settings dialog is only shown on long press
    }
    else if (button == &undoButton)
    {
        // Call the AudioEngine's undoLastOverdub method
        bool success = audioEngine.undoLastOverdub(trackIndex);
        
        if (success)
        {
            // Show a brief flash confirmation that overdub was removed
            undoButton.setColour(juce::TextButton::buttonColourId, juce::Colours::red.brighter());
            
            // Schedule a reset of the button color after a short delay
            juce::Timer::callAfterDelay(300, [this]() {
                undoButton.setColour(juce::TextButton::buttonColourId, juce::Colours::orangered);
                repaint();
            });
            
            // Log success
            juce::Logger::writeToLog("Undid last overdub on track " + juce::String(trackIndex + 1));
        }
        else
        {
            // Log failure
            juce::Logger::writeToLog("Failed to undo overdub on track " + juce::String(trackIndex + 1));
        }
        
        // Update the undo button state
        undoButton.setEnabled(audioEngine.canUndoTrack(trackIndex));
    }
    else if (button == &stopButton)
    {
        // Check if track is in a state where stop is applicable
        // Don't use getLengthInSamples() as it's pre-allocated based on beats
        if (currentState != TrackState::Empty)
        {
            // Only perform normal stop action if this is a short click (not a long hold)
            float holdMs = (float)(getHoldTime() * 1000.0f);
            if (!isStopButtonBeingHeld || (juce::Time::currentTimeMillis() - stopButtonMouseDownTime < holdMs))
            {
                audioEngine.stopPlayback(trackIndex);
                audioEngine.stopRecording(trackIndex);
                updateTrackState();
            }
        }
    }
    else if (button == &loopButton)
    {
        juce::Logger::writeToLog("Track " + juce::String(trackIndex) + ": loopButton clicked. Current state: " + 
                                getStateString(currentState));
        handleLoopButtonClick();
    }
}

// Helper method to convert state to string for logging
juce::String LoopTrackComponent::getStateString(TrackState state) const
{
    switch (state)
    {
        case TrackState::Empty: return "Empty";
        case TrackState::Recording: return "Recording";
        case TrackState::Playing: return "Playing";
        case TrackState::Overdubbing: return "Overdubbing";
        case TrackState::Stopped: return "Stopped";
        default: return "Unknown";
    }
}

void LoopTrackComponent::handleLoopButtonClick()
{
    // Remove or reduce these lines to allow immediate state switching:
    lastLoopButtonClickTime = juce::Time::getMillisecondCounter();
    isManualStateChange = false; // Changed from true to false to allow immediate update
    
    // Add debug logs to track what's happening
    juce::Logger::writeToLog("Track " + juce::String(trackIndex) + ": handleLoopButtonClick - State before: " + 
                           getStateString(currentState));

    switch (currentState)
    {
        case TrackState::Empty:
            // Start recording from empty state
            juce::Logger::writeToLog("Track " + juce::String(trackIndex) + ": Attempting to start recording from Empty state");
            if (audioEngine.startRecording(trackIndex))
            {
                currentState = TrackState::Recording;
                loopButton.setButtonText("REC");
                loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::red);
                juce::Logger::writeToLog("Track " + juce::String(trackIndex) + ": Started recording");
            }
            else
            {
                juce::Logger::writeToLog("Track " + juce::String(trackIndex) + ": FAILED to start recording");
            }
            break;
            
        case TrackState::Recording:
            // Early stop recording and switch to Play mode continuing from current position
            audioEngine.earlyStopRecordingAndPlay(trackIndex);
            currentState = TrackState::Playing;
            loopButton.setButtonText("PLAY");
            loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::green);
            juce::Logger::writeToLog("Track " + juce::String(trackIndex) + ": Early stopping recording");
            break;
            
        case TrackState::Playing:
            // Switch from Play to Overdub mode
            if (audioEngine.startRecording(trackIndex)) // This will start overdubbing since track is playing
            {
                currentState = TrackState::Overdubbing;
                loopButton.setButtonText("DUB");
                loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::yellow);
                juce::Logger::writeToLog("Track " + juce::String(trackIndex) + ": Started overdubbing");
            }
            break;
            
        case TrackState::Overdubbing:
            // Switch from Overdub back to Play mode
            audioEngine.stopRecording(trackIndex); // This will stop overdubbing
            currentState = TrackState::Playing;
            loopButton.setButtonText("PLAY");
            loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::green);
            juce::Logger::writeToLog("Track " + juce::String(trackIndex) + ": Stopped overdubbing");
            break;
            
        case TrackState::Stopped:
            // Resume playing from stopped state
            audioEngine.startPlayback(trackIndex);
            currentState = TrackState::Playing;
            loopButton.setButtonText("PLAY");
            loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::green);
            juce::Logger::writeToLog("Track " + juce::String(trackIndex) + ": Resumed playing from stopped state");
            break;
    }
    
    juce::Logger::writeToLog("Track " + juce::String(trackIndex) + ": handleLoopButtonClick - State after: " + 
                           getStateString(currentState));
    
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
    // Skip updating if we're in manual state change mode
    if (isManualStateChange) {
        juce::Logger::writeToLog("Track " + juce::String(trackIndex) + ": updateTrackState skipped (manual state change active)");
        return;
    }
    
    // Store current state for comparison
    TrackState previousState = currentState;
    
    // Get engine state - with error checking
    bool isRecording = false;
    bool isPlaying = false; 
    bool isOverdubbing = false;
    bool hasContent = false;
    
    // Protect against invalid track indices
    if (trackIndex < 0 || trackIndex >= 5) {  // Assuming 5 tracks total based on user description
        juce::Logger::writeToLog("ERROR: Invalid track index " + juce::String(trackIndex) + " in updateTrackState");
        return;
    }
    
    try {
        isRecording = audioEngine.isTrackRecording(trackIndex);
        isPlaying = audioEngine.isTrackPlaying(trackIndex);
        isOverdubbing = audioEngine.isTrackOverdubbing(trackIndex);
        hasContent = audioEngine.hasContent(trackIndex);
    }
    catch (const std::exception& e) {
        juce::Logger::writeToLog("ERROR in updateTrackState for track " + juce::String(trackIndex) + ": " + e.what());
        return;
    }
    
    // Determine new state based on engine state
    if (isRecording && !isPlaying)
    {
        currentState = TrackState::Recording;
        loopButton.setButtonText("REC");
        loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::red);
    }
    else if (isOverdubbing || (isRecording && isPlaying))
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
    else if (hasContent)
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
    
    // If state changed, trigger repaint and log the change
    if (previousState != currentState)
    {
        repaint();
    }
}

void LoopTrackComponent::updateFromAudioEngine()
{
    // Skip updating if we're in manual state change mode
    if (isManualStateChange) {
        return;
    }

    // Keep track of effect states before update
    std::vector<bool> oldEnabledStates;
    std::vector<float> oldParameterValues;
    
    // Store effect states for comparison
    for (int i = 0; i < static_cast<int>(6); ++i)  // Assuming 6 effect types as shown earlier
    {
        auto type = static_cast<VLEffectType>(i);
        oldEnabledStates.push_back(audioEngine.isTrackEffectEnabled(trackIndex, type));
        
        for (int p = 0; p < 4; p++) {
            oldParameterValues.push_back(audioEngine.getTrackEffectParameter(trackIndex, type, p));
        }
    }
    
    // Update track state if not in protected period
    if (!isManualStateChange) {
        updateTrackState();
    }
    
    // Always update visual position
    updatePlaybackPosition();
    
    // Update undo button enablement based on whether the track can be undone
    undoButton.setEnabled(audioEngine.canUndoTrack(trackIndex));
    
    // Check if effect states changed
    bool effectsChanged = false;
    
    for (int i = 0; i < static_cast<int>(6); ++i)  // Assuming 6 effect types as shown earlier
    {
        auto type = static_cast<VLEffectType>(i);
        bool newEnabled = audioEngine.isTrackEffectEnabled(trackIndex, type);
        
        if (newEnabled != oldEnabledStates[i]) {
            effectsChanged = true;
            break;
        }
        
        if (newEnabled) {
            int baseIdx = i * 4;
            
            float newValue = audioEngine.getTrackEffectParameter(trackIndex, type, 0);
            if (std::abs(newValue - oldParameterValues[baseIdx]) > 0.001f) {
                effectsChanged = true;
                break;
            }
            
            // Check additional parameters for certain effects
            if (type == static_cast<VLEffectType>(0)) { // Reverb
                for (int p = 1; p <= 3; p++) {
                    newValue = audioEngine.getTrackEffectParameter(trackIndex, type, p);
                    if (std::abs(newValue - oldParameterValues[baseIdx + p]) > 0.001f) {
                        effectsChanged = true;
                        break;
                    }
                }
            }
            else if (type == static_cast<VLEffectType>(1)) { // Delay
                newValue = audioEngine.getTrackEffectParameter(trackIndex, type, 1); // Feedback
                if (std::abs(newValue - oldParameterValues[baseIdx + 1]) > 0.001f) {
                    effectsChanged = true;
                    break;
                }
            }
        }
        
        if (effectsChanged) break;
    }
    
    // If effects changed and this track is selected, update compatibility
    if (effectsChanged && isSelected) {
        refreshAllTrackCompatiblity();
    }
}

// New method to update effects compatibility across all tracks
void LoopTrackComponent::updateEffectsCompatibility()
{
    // First, find all selected tracks
    std::vector<LoopTrackComponent*> selectedTracks;
    for (auto* track : allTracks) {
        if (track->isSelected) {
            selectedTracks.push_back(track);
        }
    }
    
    // If no tracks are selected, clear compatibility state for all tracks
    if (selectedTracks.empty()) {
        for (auto* track : allTracks) {
            track->setCompatible(false);
        }
        return;
    }
    
    // Update compatibility for all non-selected tracks
    for (auto* track : allTracks) {
        if (!track->isSelected) {
            // A track is compatible only if it's compatible with ALL selected tracks
            bool isCompatible = true;
            
            for (auto* selectedTrack : selectedTracks) {
                if (!track->areEffectsCompatibleWith(selectedTrack)) {
                    isCompatible = false;
                    break;
                }
            }
            
            track->setCompatible(isCompatible);
        }
    }
}

// Static method to refresh compatibility for all tracks
void LoopTrackComponent::refreshAllTrackCompatiblity()
{
    // First, find all selected tracks
    std::vector<LoopTrackComponent*> selectedTracks;
    for (auto* track : allTracks) {
        if (track->isSelected) {
            selectedTracks.push_back(track);
        }
    }

    // If no tracks are selected, set everything to incompatible (grey)
    if (selectedTracks.empty())
    {
        for (auto* track : allTracks)
            track->setCompatible(false); // Force grey if not selected

        return;
    }
    
    // // If no tracks are selected, all track edit buttons should be gray (not blue)
    // if (selectedTracks.empty()) {
    //     for (auto* track : allTracks) {
    //         // Only mark tracks with content as compatible when no tracks are selected
    //         bool hasContent = track->audioEngine.hasContent(track->trackIndex);
    //         // Set the compatibility flag but don't make buttons blue
    //         track->isCompatible = hasContent;
    //         // Always set edit button to gray when nothing is selected
    //         track->editButton.setColour(juce::TextButton::buttonColourId, juce::Colour(70, 70, 70));
    //     }
    //     return;
    // }
    
    // For each track that isn't selected, check content first, then effect compatibility
    for (auto* track : allTracks)
    {
        if (!track->isSelected)
        {
            // MODIFIED: Remove content check to allow empty tracks to be selectable
            // Compare to each selected track's effects
            bool compatibleWithAllSelected = true;
            for (auto* sel : selectedTracks)
            {
                if (!track->areEffectsCompatibleWith(sel))
                {
                    compatibleWithAllSelected = false;
                    break;
                }
            }
            track->setCompatible(compatibleWithAllSelected);
        }
    }
}

//==============================================================================
void LoopTrackComponent::handleEditButtonLongPress()
{
    // Show the track settings dialog - using the existing method
    showTrackSettingsDialog();
}

//==============================================================================
// Track selection methods
void LoopTrackComponent::setSelected(bool selected)
{
    isSelected = selected;
    
    // Update button appearance based on selection state
    if (isSelected)
    {
        editButton.setColour(juce::TextButton::buttonColourId, juce::Colours::red);
    }
    else if (isCompatible)
    {
        editButton.setColour(juce::TextButton::buttonColourId, juce::Colours::blue);
    }
    else
    {
        editButton.setColour(juce::TextButton::buttonColourId, juce::Colour(70, 70, 70));
    }
    
    repaint();
}

void LoopTrackComponent::setCompatible(bool compatible)
{
    isCompatible = compatible;
    
    // Update button appearance if not already selected
    if (!isSelected)
    {
        if (isCompatible)
        {
            editButton.setColour(juce::TextButton::buttonColourId, juce::Colours::blue);
        }
        else
        {
            editButton.setColour(juce::TextButton::buttonColourId, juce::Colour(70, 70, 70));
        }
    }
    
    repaint();
}

bool LoopTrackComponent::isTrackSelected() const
{
    return isSelected;
}

void LoopTrackComponent::setMenuStateManager(MenuStateManager* manager)
{
    menuManager = manager;
    
    // If now connected to menu manager, update states
    if (menuManager != nullptr)
    {
        // Update the state in the menu manager
        updateSelectionState();
    }
}

//==============================================================================
// Static method to update multi-selection state
void LoopTrackComponent::updateMultiSelection(LoopTrackComponent* primaryTrack, bool selected)
{
    if (primaryTrack == nullptr)
        return;

    // If deselecting, re-check compatibility of remaining selected tracks
    if (!selected)
    {
        std::vector<LoopTrackComponent*> stillSelected;
        for (auto* track : allTracks)
        {
            if (track->isSelected && track != primaryTrack)
                stillSelected.push_back(track);
        }

        // If no tracks remain selected, set all to incompatible
        if (stillSelected.empty())
        {
            for (auto* track : allTracks)
                track->setCompatible(false);

            // Clear selection in the menu manager
            if (primaryTrack->menuManager != nullptr)
                primaryTrack->menuManager->clearTrackSelection();
        }
        else
        {
            // Re-check compatibility among remaining selected
            refreshAllTrackCompatiblity();
        }
        return;
    }

    // For all tracks (including empty ones), check compatibility with the primary track
    for (auto* track : allTracks)
    {
        if (!track->isSelected && track != primaryTrack)
        {
            // Check effects compatibility with newly selected track
            track->setCompatible(track->areEffectsCompatibleWith(primaryTrack));
        }
    }
}

//==============================================================================
bool LoopTrackComponent::areEffectsCompatibleWith(const LoopTrackComponent* otherTrack) const
{
    if (!otherTrack || otherTrack == this)
        return true;
        
    // Rename the local variable to avoid hiding the class member
    bool tracksAreCompatible = true;
    
    // For all tracks (empty or with content), perform the exact same effect checks
    // This ensures consistent selection behavior regardless of track content state
    
    // Simply compare all effect states and parameters
    for (int i = 0; i < static_cast<int>(6); ++i)  // Assuming 6 effect types as shown earlier
    {
        auto type = static_cast<VLEffectType>(i);
        
        bool thisEnabled = audioEngine.isTrackEffectEnabled(trackIndex, type);
        bool otherEnabled = audioEngine.isTrackEffectEnabled(otherTrack->trackIndex, type);
        
        // If enabled states don't match, tracks are incompatible
        if (thisEnabled != otherEnabled)
            return false;
            
        // If effect is enabled, compare ALL parameters
        if (thisEnabled)
        {
            // Check primary parameter (index 0)
            float thisValue = audioEngine.getTrackEffectParameter(trackIndex, type, 0);
            float otherValue = audioEngine.getTrackEffectParameter(otherTrack->trackIndex, type, 0);
            
            // Use small epsilon for float comparison
            if (std::abs(thisValue - otherValue) > 0.001f)
                return false;
            
            // For effects with multiple parameters, check all of them
            // For Reverb, also check room size, damping, width
            if (type == static_cast<VLEffectType>(0)) { // Reverb
                for (int param = 1; param <= 3; param++) {
                    thisValue = audioEngine.getTrackEffectParameter(trackIndex, type, param);
                    otherValue = audioEngine.getTrackEffectParameter(otherTrack->trackIndex, type, param);
                    
                    if (std::abs(thisValue - otherValue) > 0.001f)
                        return false;
                }
            }
            // For Delay, also check feedback
            else if (type == static_cast<VLEffectType>(1)) { // Delay
                thisValue = audioEngine.getTrackEffectParameter(trackIndex, type, 1); // Feedback
                otherValue = audioEngine.getTrackEffectParameter(otherTrack->trackIndex, type, 1);
                
                if (std::abs(thisValue - otherValue) > 0.001f)
                    return false;
            }
        }
    }
    
    // If we get here, all effect settings match exactly - tracks are compatible
    return true;
}

void LoopTrackComponent::toggleSelected()
{
    isSelected = !isSelected;
    
    // Check effects compatibility with other selected tracks
    bool trackCompatible = false;  // Use a different variable name to avoid shadowing
    
    if (isSelected)
    {
        // Find already selected tracks
        std::vector<LoopTrackComponent*> selectedTracks;
        for (auto track : allTracks)
        {
            if (track != this && track->isSelected)
                selectedTracks.push_back(track);
        }
        
        // If there are other selected tracks, check compatibility
        if (!selectedTracks.empty())
        {
            trackCompatible = true;
            for (auto track : selectedTracks)
            {
                if (!areEffectsCompatibleWith(track))
                {
                    trackCompatible = false;
                    break;
                }
            }
        }
        else
        {
            // First selected track is always compatible
            trackCompatible = true;
        }
    }
    
    // Update compatibility status
    isCompatible = trackCompatible;
    
    // Update menu manager selection
    if (menuManager != nullptr)
    {
        std::vector<int> selectedIndices;
        for (auto track : allTracks)
        {
            if (track->isSelected)
                selectedIndices.push_back(track->trackIndex);
        }
        menuManager->setSelectedTracks(selectedIndices);
    }
    
    repaint();
}

//==============================================================================
void LoopTrackComponent::updateSelectionState()
{
    // Update menu manager with selection
    if (menuManager != nullptr)
    {
        // Gather all selected track indices
        std::vector<int> selectedIndices;
        
        for (auto track : allTracks)
        {
            if (track->isSelected)
            {
                selectedIndices.push_back(track->trackIndex);
            }
        }
        
        // Update the menu manager with selection
        menuManager->setSelectedTracks(selectedIndices);
        
        // Force a refresh of track compatibility after selection changes
        refreshAllTrackCompatiblity();
    }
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
        noteLabel->setFont(juce::Font({}, 12.0f, juce::Font::italic));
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

void LoopTrackComponent::timerCallback()
{
    // Use a flag to prevent reentrant calls
    static bool isProcessingTimer = false;
    
    // Avoid reentrant timer calls
    if (isProcessingTimer)
        return;
        
    isProcessingTimer = true;
    
    // Gradually decrease protection counter
    if (stateChangeProtectionCount > 0) {
        stateChangeProtectionCount--;
        if (stateChangeProtectionCount == 0) {
            isManualStateChange = false; // Release protection when counter reaches zero
        }
    }
    
    // Handle auto-transition from Recording to Overdubbing when loop completes
    if (currentState == TrackState::Recording && !isManualStateChange && audioEngine.isLoopFinished(trackIndex))
    {
        // This is the crucial part for auto-transition to overdub mode
        audioEngine.startOverdubbingAfterRecording(trackIndex);
        
        // Update the UI state directly to OVERDUBBING (not Playing)
        currentState = TrackState::Overdubbing;
        loopButton.setButtonText("DUB");
        loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::yellow);
        repaint();
        
        juce::Logger::writeToLog("Track " + juce::String(trackIndex + 1) + 
                             " auto-transitioned to overdub mode");
    }
    
    // Check for major state inconsistencies only when protection is off
    if (!isManualStateChange) {
        // Get current engine state
        bool engineRecording = audioEngine.isTrackRecording(trackIndex);
        bool enginePlaying = audioEngine.isTrackPlaying(trackIndex);
        bool engineOverdubbing = audioEngine.isTrackOverdubbing(trackIndex);
        bool engineHasContent = audioEngine.hasContent(trackIndex);
        
        // Detect inconsistencies that need immediate correction
        bool needsUpdate = false;
        
        switch (currentState) {
            case TrackState::Empty:
                if (engineHasContent || enginePlaying || engineRecording) {
                    needsUpdate = true;
                }
                break;
                
            case TrackState::Recording:
                if (!engineRecording) {
                    needsUpdate = true;
                }
                break;
                
            case TrackState::Overdubbing:
                if (!engineOverdubbing && !engineRecording) {
                    needsUpdate = true;
                }
                break;
                
            case TrackState::Playing:
                if (!enginePlaying) {
                    needsUpdate = true;
                }
                break;
                
            case TrackState::Stopped:
                if (enginePlaying || !engineHasContent) {
                    needsUpdate = true;
                }
                break;
        }
        
        if (needsUpdate) {
            updateTrackState();
        }
    }
    
    // Always update the playback position for visual feedback
    updatePlaybackPosition();
    
    // Update audio visualizer with actual track audio level
    if (audioVisualizer != nullptr) 
    {
        // Get the real-time audio level from the engine
        float realLevel = audioEngine.getTrackRealAudioLevel(trackIndex);
        
        // Create a small dummy buffer with this level for the visualizer
        const int numSamples = 512;
        float samples[numSamples];
        
        // Fill the buffer with the actual level (applying volume)
        for (int i = 0; i < numSamples; ++i) {
            // Use a small amount of variation to make visualization more natural
            float randomVariation = 1.0f + (static_cast<float>(rand()) / RAND_MAX - 0.5f) * 0.1f;
            samples[i] = realLevel * randomVariation;
        }
        
        // Create pointers array for the visualizer
        const float* channels[1] = { samples };
        
        // Push to the visualizer
        audioVisualizer->pushBuffer(channels, 1, numSamples);
        
        // Debug output for levels if they're significant
        if (realLevel > 0.05f && currentState != TrackState::Empty) {
            // We have audio but visualizer isn't showing it - log the level
            // Uncomment this for debugging:
            // juce::Logger::writeToLog("Track " + juce::String(trackIndex) + " level: " + juce::String(realLevel));
        }
    }
    
    // Update undo button enablement based on whether the track can be undone
    undoButton.setEnabled(audioEngine.canUndoTrack(trackIndex));
    
    isProcessingTimer = false;
}

// New helper method to update only effect states without changing track state
void LoopTrackComponent::updateEffectsState()
{
    // Just check if effect states changed
    bool effectsChanged = false;
    
    for (int i = 0; i < static_cast<int>(6); ++i)  // Assuming 6 effect types as shown earlier
    {
        auto type = static_cast<VLEffectType>(i);
        
        // Check if effect enabled state changed
        bool newEnabled = audioEngine.isTrackEffectEnabled(trackIndex, type);
        
        // Only continue checking parameters if the effect is enabled
        if (newEnabled) {
            // Check main effect parameter
            float newValue = audioEngine.getTrackEffectParameter(trackIndex, type, 0);
            // Prevent warning - actually use the newValue variable
            effectsChanged |= (std::abs(newValue - 0.5f) > 0.001f);
            
            // For multiple parameter effects, check other relevant parameters
            if (type == static_cast<VLEffectType>(0)) { // Reverb
                for (int p = 1; p <= 3; p++) {
                    float paramValue = audioEngine.getTrackEffectParameter(trackIndex, type, p);
                    // Use the parameter value to avoid unused variable warning
                    effectsChanged |= (std::abs(paramValue - 0.5f) > 0.001f);
                }
            }
            else if (type == static_cast<VLEffectType>(1)) { // Delay
                float feedbackValue = audioEngine.getTrackEffectParameter(trackIndex, type, 1);
                // Use the feedback value to avoid unused variable warning
                effectsChanged |= (std::abs(feedbackValue - 0.5f) > 0.001f);
            }
        }
    }
    
    // If effects changed and this track is selected, update compatibility
    if (effectsChanged && isSelected) {
        refreshAllTrackCompatiblity();
    }
}

bool LoopTrackComponent::anyTracksSelected() const
{
    for (auto track : allTracks)
    {
        if (track->isSelected)
            return true;
    }
    return false;
}

// Add method implementation for effect activation/deactivation
void LoopTrackComponent::onEffectStateChanged()
{
    // If this track is selected, refresh compatibility for all tracks
    if (isSelected) {
        refreshAllTrackCompatiblity();
    }
}
