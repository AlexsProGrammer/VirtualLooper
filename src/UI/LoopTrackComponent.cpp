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
#include "../MainComponent.h" // Add this include to fix MainComponent errors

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
        
        float brightnessOffset = isDown ? 0.1f : (isOver ? 0.1f : 0.0f);
        auto bounds = button.getLocalBounds().toFloat().reduced(1.0f);
        auto buttonColor = isDown ? backgroundColour.darker(brightnessOffset) : backgroundColour.brighter(brightnessOffset);
        
        g.setColour(buttonColor);
        g.fillRoundedRectangle(bounds, bounds.getHeight() * 0.5f);
        
        g.setColour(buttonColor.darker());
        g.drawRoundedRectangle(bounds, bounds.getHeight() * 0.5f, 1.0f);
    }
};

// This ensures it's only initialized when first needed, after JUCE's Colours are initialized
juce::LookAndFeel_V4& getRoundLookAndFeel()
{
    static RoundButtonLookAndFeel instance;
    return instance;
}

//==============================================================================
LoopTrackComponent::LoopTrackComponent(int trackIdx, AudioEngine& audioEngineToUse, SettingsManager& settingsMgr, MenuStateManager& menuMgr)
    : trackIndex(trackIdx),
      audioEngine(audioEngineToUse),
      settingsManager(&settingsMgr),
      menuManager(&menuMgr),
      currentState(TrackState::Empty),
      currentProgress(0.0f),
      loopLengthInBeats(audioEngine.getTrackLoopLength(trackIdx)),  // Get value from AudioEngine
      syncToMasterTempo(audioEngine.getTrackSyncToTempo(trackIdx)), // Get sync value from AudioEngine
      lastUpdateTime(juce::Time::currentTimeMillis()),
      stopButtonMouseDownTime(0),
      isStopButtonBeingHeld(false),
      editButtonMouseDownTime(0),
      isEditButtonBeingHeld(false),
      fxButtonMouseDownTime(0),
      isFXButtonBeingHeld(false),
      undoButtonMouseDownTime(0),
      isUndoButtonBeingHeld(false),
      isSelected(false),
      isCompatible(true),  // Start all tracks as compatible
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
    
    // Initialize edit button
    editButton.setButtonText("Edit");
    editButton.addListener(this);
    editButton.setColour(juce::TextButton::buttonColourId, juce::Colour(16, 16, 23));
    editButton.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    editButton.addMouseListener(this, false); 
    addAndMakeVisible(editButton);

    // Initialize FX button with mouse listeners for long-press detection
    fxButton.setButtonText("FX");
    fxButton.addListener(this);
    fxButton.setColour(juce::TextButton::buttonColourId, juce::Colour(16, 16, 23));
    fxButton.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    fxButton.addMouseListener(this, false); // Add this to monitor mouse events
    addAndMakeVisible(fxButton);
    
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
    undoButton.addMouseListener(this, false); // Add this to monitor mouse events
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

    // Initialize keybinding manager
    
    // Get the main component to check if we're in track selection mode
    // Component* parent = getParentComponent();
    // while (parent != nullptr && parent->getName() != "MainComponent")
    //     parent = parent->getParentComponent();
        
    // MainComponent* mainComponent = dynamic_cast<MainComponent*>(parent);
    // addKeyListener(mainComponent->getKeybindingManager->getCommandManager().getKeyMappings());

    // Allow the track component to receive keyboard focus/events
    setWantsKeyboardFocus(true);
    setMouseClickGrabsKeyboardFocus(false);

    // Set up proper handlers for ShortHoldKeyDetector
    shortHoldDetector.setHoldTimeSeconds(settingsManager->getButtonHoldDuration());

    shortHoldDetector.onShortPress = [this](const juce::KeyPress& key, double duration) {
        DBG("LoopTrackComponent " + juce::String(trackIndex) + ": Short press on " + 
            key.getTextDescription() + " (" + juce::String(duration, 2) + "s)");

        // Determine which key was pressed by checking its key code
        int keyCode = key.getKeyCode();
        DBG("MainComponent short: " + juce::String(keyCode));
        // Trigger appropriate action based on command
        int track1EditCode = KeybindingManager::track1Edit + 16 * trackIndex;
        int track1FXCode = KeybindingManager::track1FX + 16 * trackIndex;
        int track1LoopCode = KeybindingManager::track1Loop + 16 * trackIndex;
        int track1StopCode = KeybindingManager::track1Stop + 16 * trackIndex;
        int track1UndoCode = KeybindingManager::track1Undo + 16 * trackIndex;

        if (keyCode == track1EditCode)
        {
            DBG("Triggering TRACK Edit short press action");
            // Show visual feedback and trigger the regular click handler
            showVisualFeedbackForButton(&editButton, true);
            buttonClicked(&editButton);
            showVisualFeedbackForButton(&editButton, false);
        }
        else if (keyCode == track1FXCode)
        {
            DBG("Triggering TRACK FX short press action");
            // Show visual feedback and trigger the regular click handler
            showVisualFeedbackForButton(&fxButton, true);
            buttonClicked(&fxButton);
            showVisualFeedbackForButton(&fxButton, false);
        }
        else if (keyCode == track1LoopCode)
        {
            DBG("Triggering TRACK LOOP short press action");
            // Show visual feedback and trigger the regular click handler
            // showVisualFeedbackForButton(&loopButton, true);
            buttonClicked(&loopButton);
            // showVisualFeedbackForButton(&loopButton, false);
        }
        else if (keyCode == track1StopCode)
        {
            DBG("Triggering TRACK STOP short press action");
            // Show visual feedback and trigger the regular click handler
            showVisualFeedbackForButton(&stopButton, true);
            buttonClicked(&stopButton);
            showVisualFeedbackForButton(&stopButton, false);
        }
        else if (keyCode == track1UndoCode)
        {
            DBG("Triggering TRACK UNDO short press action");
            // Show visual feedback and trigger the regular click handler
            showVisualFeedbackForButton(&undoButton, true);
            buttonClicked(&undoButton);
            showVisualFeedbackForButton(&undoButton, false);
        }
    };
    
    shortHoldDetector.onHoldPress = [this](const juce::KeyPress& key, double duration) {
        DBG("LoopTrackComponent " + juce::String(trackIndex) + ": Hold press on " + 
            key.getTextDescription() + " (" + juce::String(duration, 2) + "s)");
            
        // Determine which key was pressed
        int keyCode = key.getKeyCode();
        DBG("MainComponent hold: " + juce::String(keyCode));
        
        // Trigger appropriate action based on command
        int track1EditCode = KeybindingManager::track1Edit + 16 * trackIndex;
        int track1FXCode = KeybindingManager::track1FX + 16 * trackIndex;
        int track1LoopCode = KeybindingManager::track1Loop + 16 * trackIndex;
        int track1StopCode = KeybindingManager::track1Stop + 16 * trackIndex;
        int track1UndoCode = KeybindingManager::track1Undo + 16 * trackIndex;
        
        if (keyCode == track1EditCode)
        {
            DBG("Triggering TRACK Edit long press action");
            handleEditButtonLongPress();
            showVisualFeedbackForButton(&editButton, false);
        } 
        else if (keyCode == track1FXCode)
        {
            DBG("Triggering TRACK FX long press action");
            handleFXButtonLongPress();
            showVisualFeedbackForButton(&fxButton, false);
        } 
        else if (keyCode == track1LoopCode)
        {
            DBG("Triggering TRACK LOOP long press action");
            buttonClicked(&loopButton);
        }
        else if (keyCode == track1StopCode)
        {
            DBG("Long press on Stop button for track " + juce::String(trackIndex));
            // Clear track behavior for long press
            if (currentState != TrackState::Empty)
            {
                // User confirmed, clear the track
                audioEngine.clearTrack(trackIndex);
                currentState = TrackState::Empty;
                loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::darkgrey);
                loopButton.setButtonText("REC");
                repaint();
                
                // Update compatibility now that track is empty
                setCompatible(false);
                updateEffectsCompatibility();
            }
            showVisualFeedbackForButton(&stopButton, false);
        }
        else if (keyCode == track1UndoCode)
        {
            DBG("Long press on Undo button for track " + juce::String(trackIndex));
            // Long press - reset effect parameters to master if possible
            if (canResetEffectParams())
            {
                resetCurrentEffectParamsToMaster();
            }
        }
    };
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
        float percentComplete = jmin(1.0f, static_cast<float>(elapsed) / holdMs);
        
        auto bounds = editButton.getBounds();
        
        // Change color based on hold progress
        juce::Colour flashColor;
        if (percentComplete >= 1.0f) {
            // Use light blue when fully held
            flashColor = juce::Colours::lightblue.withAlpha(0.7f);
        } else {
            // Gradually turn blue during hold
            flashColor = juce::Colours::blue.withAlpha(percentComplete * 0.7f);
        }
        
        // First draw the background fill that gradually changes opacity
        juce::Colour fillColor;
        if (percentComplete >= 1.0f) {
            // Solid background when fully held
            fillColor = juce::Colours::lightblue.darker(0.2f).withAlpha(0.8f);
        } else {
            // Background with increasing opacity during hold
            fillColor = juce::Colours::blue.withAlpha(percentComplete * 0.4f);
        }
        
        // Fill background with progress color
        g.setColour(fillColor);
        g.fillRoundedRectangle(bounds.toFloat(), 6.0f);
        
        // Draw highlight border effect around the button with rounded corners
        g.setColour(flashColor);
        g.drawRoundedRectangle(bounds.expanded(2).toFloat(), 6.0f, 2.0f);
        
        // Change button text color for better contrast when background changes
        editButton.setColour(juce::TextButton::textColourOffId, 
                        percentComplete > 0.7f ? juce::Colours::white : juce::Colours::white);
        
        // Change button color to match the highlight effect
        if (percentComplete < 1.0f) {
            // Gradually change color from base color to blue darker
            juce::Colour baseColor = juce::Colour(16, 16, 23); // Match MainComponent's dark color
            juce::Colour targetColor = juce::Colours::blue.darker(0.2f);
            editButton.setColour(juce::TextButton::buttonColourId, 
                            baseColor.interpolatedWith(targetColor, percentComplete));
        } else {
            // Use blue when fully held
            editButton.setColour(juce::TextButton::buttonColourId, juce::Colours::blue.darker());
        }
        
        // Force repaint to update the animation
        if (percentComplete < 1.0f)
            repaint();
    }

    // Draw the highlighting effect for fx button when being held
    if (isFXButtonBeingHeld)
    {
        auto elapsed = juce::Time::currentTimeMillis() - fxButtonMouseDownTime;
        float holdMs = (float)(getHoldTime() * 1000.0f);
        float percentComplete = jmin(1.0f, static_cast<float>(elapsed) / holdMs);
        
        auto bounds = fxButton.getBounds();
        
        // Change color based on hold progress
        juce::Colour flashColor;
        if (percentComplete >= 1.0f) {
            // Use orange when fully held
            flashColor = juce::Colours::orange.withAlpha(0.7f);
        } else {
            // Gradually turn orange during hold
            flashColor = juce::Colours::orange.withAlpha(percentComplete * 0.7f);
        }
        
        // First draw the background fill that gradually changes opacity
        juce::Colour fillColor;
        if (percentComplete >= 1.0f) {
            // Solid background when fully held
            fillColor = juce::Colours::orange.darker(0.2f).withAlpha(0.8f);
        } else {
            // Background with increasing opacity during hold
            fillColor = juce::Colours::orange.withAlpha(percentComplete * 0.4f);
        }
        
        // Fill background with progress color
        g.setColour(fillColor);
        g.fillRoundedRectangle(bounds.toFloat(), 6.0f);
        
        // Draw highlight border effect around the button with rounded corners
        g.setColour(flashColor);
        g.drawRoundedRectangle(bounds.expanded(2).toFloat(), 6.0f, 2.0f);
        
        // Change button text color for better contrast when background changes
        fxButton.setColour(juce::TextButton::textColourOffId, 
                        percentComplete > 0.7f ? juce::Colours::white : juce::Colours::white);
        
        // Change button color to match the highlight effect
        if (percentComplete < 1.0f) {
            // Gradually change color from base color to orange darker
            juce::Colour baseColor = juce::Colour(16, 16, 23); // Match MainComponent's dark color
            juce::Colour targetColor = juce::Colours::orange.darker(0.2f);
            fxButton.setColour(juce::TextButton::buttonColourId, 
                            baseColor.interpolatedWith(targetColor, percentComplete));
        } else {
            // Use orange when fully held
            fxButton.setColour(juce::TextButton::buttonColourId, juce::Colours::orange.darker());
        }
        
        // Force repaint to update the animation
        if (percentComplete < 1.0f)
            repaint();
    }

    // Draw the highlighting effect for undo button when being held
    if (isUndoButtonBeingHeld)
    {
        auto elapsed = juce::Time::currentTimeMillis() - undoButtonMouseDownTime;
        float holdMs = (float)(getHoldTime() * 1000.0f);
        float percentComplete = jmin(1.0f, static_cast<float>(elapsed) / holdMs);        
        auto bounds = undoButton.getBounds();
        
        // Use brighter colors for better visibility
        juce::Colour flashColor;
        if (percentComplete >= 1.0f) {
            // Use bright white when fully held for more visibility
            flashColor = juce::Colours::white;
            
            // Also draw text "RESET" when fully held
            g.setColour(juce::Colours::black);
            g.setFont(juce::Font(10.0f, juce::Font::bold));
            g.drawText("R", bounds, juce::Justification::centred, true);
        } else {
            // Gradually turn brighter during hold - start with yellow for visibility
            flashColor = juce::Colours::purple.darker(0.3f).withAlpha(0.3f + percentComplete * 0.7f);
        }
        
        // Draw a more prominent effect
        g.setColour(flashColor);
        
        // Calculate the circle parameters (centered on button with a bit more radius)
        float centerX = bounds.getCentreX();
        float centerY = bounds.getCentreY();
        float radius = bounds.getWidth() * 0.5f + 5.0f;  // Larger radius
        
        // Fill with glow for more visibility
        g.setColour(flashColor.withAlpha(0.3f));
        g.fillEllipse(centerX - radius, centerY - radius, radius * 2, radius * 2);
        
        // Draw the circular highlight with thicker stroke
        g.setColour(flashColor);
        g.drawEllipse(centerX - radius, centerY - radius, radius * 2, radius * 2, 3.0f);
    
        // Draw a progress arc around the button
        if (percentComplete < 1.0f) 
        {
            g.setColour(juce::Colours::white.withAlpha(0.5f));
            
            // Create a path for the arc
            juce::Path arcPath;
            float startAngle = -juce::MathConstants<float>::halfPi;  // Start at 12 o'clock
            float endAngle = startAngle + percentComplete * juce::MathConstants<float>::twoPi;
            
            arcPath.addArc(centerX - radius, centerY - radius, 
                          radius * 2, radius * 2, 
                          startAngle, endAngle, true);
            
            g.strokePath(arcPath, juce::PathStrokeType(2.0f));
        }
        
        // Force repaint to update the hold effect animation
        if (percentComplete < 1.0f)
            repaint();
    }

    juce::String currentEffect = "";
    bool effectEnabled = false;
    // Add safety checks for any string operations
    // Before setting colors based on effect states:
    try {
        // Your existing paint code
        
        // When checking for effect status, add null checks
        if (&audioEngine != nullptr && trackIndex >= 0) {
            // Get current effect name to check if it's enabled on this track
            currentEffect = menuManager != nullptr ? menuManager->getCurrentEffectName() : "";
            effectEnabled = !currentEffect.isEmpty() && audioEngine.isNamedEffectEnabled(currentEffect, trackIndex);
        }
        
        // // If you're accessing effect names from elsewhere:
        // juce::String effectName = getEffectName();
        // if (effectName.isNotEmpty()) {
        //     // Use the effect name
        // }
    }
    catch (std::exception& e) {
        // Log the exception but don't crash
        juce::Logger::writeToLog("Exception in LoopTrackComponent::paint: " + juce::String(e.what()));
    }


    // Get the main component to check if we're in track selection mode
    Component* parent = getParentComponent();
    while (parent != nullptr && parent->getName() != "MainComponent")
        parent = parent->getParentComponent();
        
    MainComponent* mainComponent = dynamic_cast<MainComponent*>(parent);
    bool isSelectionMode = mainComponent && mainComponent->isTrackSelectionActive();
    bool isEditMode = mainComponent && mainComponent->isCurrentTrackEffectInEditMode();

    // IMPORTANT NEW CHECK: Verify track params actually differ from master
    bool trulyHasCustomParams = false;
    if (hasCustomParams && menuManager != nullptr && !currentEffect.isEmpty()) {
        trulyHasCustomParams = menuManager->paramsActuallyDifferFromMaster(trackIndex, currentEffect);
    }

    // Draw the fx button with appropriate colors
    if (isSelected)
    {
        // If track is selected for parameter editing
        if (trulyHasCustomParams) {
            // Red for selected with custom parameters
            fxButton.setColour(juce::TextButton::buttonColourId, juce::Colours::red);
        } else {
            // Green for selected with standard parameters
            fxButton.setColour(juce::TextButton::buttonColourId, juce::Colours::lime);
        }
    }
    else if (isBlinkingFX)
    {
        // If track is in blinking edit mode, alternate between colors
        blinkCounter = (blinkCounter + 1) % 20; // Adjust speed
        bool isLightPhase = (blinkCounter < 10);
        
        if (trulyHasCustomParams) {
            // Red blinking for custom parameters
            juce::Colour blinkColor = isLightPhase ? juce::Colours::red : juce::Colours::red.darker(0.3f);
            fxButton.setColour(juce::TextButton::buttonColourId, blinkColor);
        } else {
            // Green blinking for standard parameters
            juce::Colour baseColor = isEffectActive ? juce::Colours::lime : juce::Colours::lime.withBrightness(0.6f);
            juce::Colour blinkColor = isLightPhase ? baseColor : baseColor.darker(0.3f);
            fxButton.setColour(juce::TextButton::buttonColourId, blinkColor);
        }
    }
    else if (isCompatible)
    {
        if (isSelectionMode)
        {
            // In selection mode:
            if (effectEnabled) {
                if (trulyHasCustomParams) {
                    // Red for enabled with custom parameters
                    fxButton.setColour(juce::TextButton::buttonColourId, juce::Colours::red);
                } else {
                    // Green for enabled with standard parameters
                    fxButton.setColour(juce::TextButton::buttonColourId, juce::Colours::lime);
                }
            } else {
                if (trulyHasCustomParams) {
                    // Purple for custom parameters but not enabled
                    fxButton.setColour(juce::TextButton::buttonColourId, juce::Colours::purple);
                } else {
                    // Dark blue for standard parameters and not enabled
                    fxButton.setColour(juce::TextButton::buttonColourId, juce::Colours::darkblue);
                }
            }
        }
        else
        {
            // Outside selection mode
            if (trulyHasCustomParams && effectEnabled) {
                // Pink for tracks with custom parameters and effect enabled
                fxButton.setColour(juce::TextButton::buttonColourId, juce::Colours::red);
            } else if (effectEnabled) {
                // Green for effect enabled but using standard parameters
                fxButton.setColour(juce::TextButton::buttonColourId, juce::Colours::lime);
            } else {
                // Dark blue for compatible but not enabled
                fxButton.setColour(juce::TextButton::buttonColourId, juce::Colours::darkblue);
            }
        }
    }
    else
    {
        // Not compatible track (dark grey)
        fxButton.setColour(juce::TextButton::buttonColourId, juce::Colour(16, 16, 23));
    }

    // Add to the paint method, after the button color setting:
    if (isBlinkingFX || isSelected) 
    {
        // Draw a small indicator to show whether the effect is active
        float centerX = fxButton.getX() + fxButton.getWidth() - 8;
        float centerY = fxButton.getY() + 8;
        float radius = 4.0f;
        
        g.setColour(isEffectActive ? juce::Colours::blue : juce::Colours::darkslategrey);
        g.fillEllipse(centerX - radius, centerY - radius, radius * 2, radius * 2);
        g.setColour(juce::Colours::white);
        g.drawEllipse(centerX - radius, centerY - radius, radius * 2, radius * 2, 1.0f);
    }
    
    // Flash reset effect with rounded corners
    if (flashResetEffect)
    {
        flashResetCounter = (flashResetCounter + 1) % 30;
        
        if (flashResetCounter < 15)
        {
            // Calculate alpha value that fades out
            float alpha = 0.6f - (flashResetCounter / 30.0f);
            
            // Draw flash effect with rounded corners
            g.setColour(juce::Colours::white.withAlpha(alpha));
            
            // Use the fx button bounds plus some padding
            auto flashBounds = fxButton.getBounds().expanded(3).toFloat();
            g.fillRoundedRectangle(flashBounds, 10.0f);
            
            // Add a border for more emphasis
            g.setColour(juce::Colours::white.withAlpha(alpha * 0.7f));
            g.drawRoundedRectangle(flashBounds, 10.0f, 2.0f);
        }
        else if (flashResetCounter == 29)
        {
            // End of animation
            flashResetEffect = false;
        }
        
        // Force repaint to update the animation
        repaint();
    }

    
    juce::String currentSetting = "";
    // Add safety checks for any string operations
    // Before setting colors based on effect states:
    try {
        currentSetting = menuManager != nullptr ? menuManager->getCurrentSettingName() : "";
    }
    catch (std::exception& e) {
        // Log the exception but don't crash
        juce::Logger::writeToLog("Exception in LoopTrackComponent::paint: " + juce::String(e.what()));
    }
    
    // Edit button color logic for track settings menu
    bool customSetting = hasCustomSettings; // false;
    // if (hasCustomSettings && menuManager != nullptr && !currentSetting.isEmpty()) {
    //     customSetting = menuManager->settingActuallyDiffersFromMaster(trackIndex, currentSetting);
    // }

    if (blinkingEdit)
    {
        if (editButtonSelected)
        {
            // Selected: solid lime green or custom red
            if (!customSetting)
                editButton.setColour(juce::TextButton::buttonColourId, juce::Colours::limegreen);
            else
                editButton.setColour(juce::TextButton::buttonColourId, juce::Colours::red);
        }
        else if (customSetting)
        {
            // Custom setting: blink red
            if ((juce::Time::getMillisecondCounter() / 300) % 2 == 0)
                editButton.setColour(juce::TextButton::buttonColourId, juce::Colours::red.darker(0.3f));
            else
                editButton.setColour(juce::TextButton::buttonColourId, juce::Colours::red.darker(0.7f));
        }
        else
        {
            // Not selected: blink lime green
            if ((juce::Time::getMillisecondCounter() / 300) % 2 == 0)
                editButton.setColour(juce::TextButton::buttonColourId, juce::Colours::limegreen.darker(0.3f));
            else
                editButton.setColour(juce::TextButton::buttonColourId, juce::Colours::limegreen.darker(0.7f));
        }
    }
    else
    {
        if (customSetting)
            editButton.setColour(juce::TextButton::buttonColourId, juce::Colours::red.darker(0.7f));
        else
            editButton.setColour(juce::TextButton::buttonColourId, juce::Colour(16, 16, 23));
    }
    
    // Flash reset effect for edit button
    if (flashEditEffect)
    {
        flashEditCounter = (flashEditCounter + 1) % 30;
        if (flashEditCounter < 15)
        {
            float alpha = 0.6f - (flashEditCounter / 30.0f);
            auto bounds = editButton.getBounds().expanded(3).toFloat();
            g.setColour(juce::Colours::white.withAlpha(alpha));
            g.fillRoundedRectangle(bounds, 10.0f);
            g.setColour(juce::Colours::white.withAlpha(alpha * 0.7f));
            g.drawRoundedRectangle(bounds, 10.0f, 2.0f);
        }
        else if (flashEditCounter == 29)
        {
            flashEditEffect = false;
        }
        repaint();
    }
}

void LoopTrackComponent::drawLoopButton(juce::Graphics& g)
{
    // Get the button bounds for reference
    juce::Rectangle<int> buttonBounds = loopButton.getBounds();
    
    // Create a slightly larger area around the button for the progress ring
    int padding = 8; // Increased from 5 for a thicker ring
    juce::Rectangle<int> ringBounds = buttonBounds.expanded(padding);
    
    // Calculate angles for the 270-degree arc
    // Start at 45 degrees left from bottom (225 degrees in standard coordinates)
    // End at 45 degrees right from bottom (135 degrees in standard coordinates)
    // Note: JUCE uses radians and 0 = right, going clockwise
    
    // Convert to JUCE angle convention (in radians):
    // - 0 radians is at 3 o'clock
    // - Positive is clockwise
    float startAngle = juce::MathConstants<float>::pi * 1.25f;     // 135 degrees (45 deg left from bottom)
    float totalArcAngle = juce::MathConstants<float>::pi * 1.5f;   // 270 degrees
    float endAngle = startAngle + (totalArcAngle * currentProgress);
    float endAngleBg = startAngle + totalArcAngle;

    // Grey arch background
    g.setColour(juce::Colours::darkgrey.withAlpha(0.5f));
    
    juce::Path arcbgPath;
    arcbgPath.addArc(ringBounds.toFloat().getX(),
                    ringBounds.toFloat().getY(),
                    ringBounds.toFloat().getWidth(),
                    ringBounds.toFloat().getHeight(),
                    startAngle,
                    endAngleBg,
                    true);

    g.strokePath(arcbgPath, juce::PathStrokeType(static_cast<float>(padding)));
        
    // Draw progress arc
    if (currentState != TrackState::Empty)
    {
        // Draw the progress arc
        g.setColour(getStateColour().withAlpha(0.5f));
        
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

    // Responsive scaling
    int windowWidth = getParentWidth();
    int windowHeight = getParentHeight();

    // Responsive tweaks
    if (windowHeight < 600 || windowWidth < 900)
    {
        resizedMobile();
        return;
    }

    // Get the available area, with slight padding
    auto area = getLocalBounds().reduced(5);
    
    // Calculate dimensions based on the available space
    float mainWidth = area.getWidth();
    float mainHeight = area.getHeight();
    
    // Define sizes for different elements (flexible based on available space)
    int fxButtonHeight = jmin(40, (int)(mainHeight * 0.12f));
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
    int totalButtonsHeight = fxButtonHeight * 3 + 10; // 3 buttons + small spacing between them
    
    // Calculate available height and determine Y position to center the button group
    int leftColumnAvailableHeight = leftColumn.getHeight();
    // int startY = (leftColumnAvailableHeight - totalButtonsHeight) / 2;
    
    // If startY is negative, just start at 0 and reduce spacing
    int startY = 0; //  jmax(0, startY);

    // Position edit button and fx button side by side at top
    int buttonWidth = (leftColumn.getWidth() - 6) / 2 - 2;  // Half width for each button
        
    // Position edit button on the left
    editButton.setBounds(leftColumn.getX() + 3, 
                        leftColumn.getY() + startY, 
                        buttonWidth, 
                        fxButtonHeight);
        
    // Position fx button on the right
    fxButton.setBounds(leftColumn.getX() + 3 + buttonWidth + 4, 
                        leftColumn.getY() + startY, 
                        buttonWidth, 
                        fxButtonHeight);
    
    // Position undo button below fx button with minimal spacing
    int undoButtonSize = jmin(40, (int)(leftColumn.getWidth() * 0.4f));
    int undoButtonX = leftColumn.getCentreX() - undoButtonSize/2;
    int undoButtonY = fxButton.getBottom() + 15;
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
        bottomSection.getY() - 25,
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

void LoopTrackComponent::resizedMobile()
{
    int w = getWidth();
    int h = getHeight();

    // Responsive scaling
    int windowWidth = getParentWidth();
    int windowHeight = getParentHeight();

    // Default sizes
    int margin = 8;
    int buttonHeight = 32;
    int buttonWidth = 54;
    int stopButtonSize = 48;
    int undoButtonSize = 32;
    int sliderWidth = 18;
    int visualizerWidth = 38;
    int loopButtonSize = 80;
    int trackNumberSize = 24;
    int labelHeight = 18;
    int lengthLabelWidth = 70;

    // Responsive tweaks
    if (windowHeight < 600 || windowWidth < 900)
    {
        margin = 3;
        buttonHeight = 20;
        buttonWidth = 36;
        stopButtonSize = 28;
        undoButtonSize = 18;
        sliderWidth = 10;
        visualizerWidth = 28;
        loopButtonSize = 44;
        trackNumberSize = 12;
        labelHeight = 12;
        lengthLabelWidth = 38;
    }
    else if (windowHeight > 1000 || windowWidth > 1600)
    {
        margin = 14;
        buttonHeight = 48;
        buttonWidth = 80;
        stopButtonSize = 70;
        undoButtonSize = 48;
        sliderWidth = 28;
        visualizerWidth = 60;
        loopButtonSize = 120;
        trackNumberSize = 36;
        labelHeight = 28;
        lengthLabelWidth = 110;
    }

    // --- Layout ---
    // Top area height
    int topAreaHeight = buttonHeight * 4 + margin * 5;
    int rightColWidth = sliderWidth + visualizerWidth + margin * 3;
    int leftColWidth = w - rightColWidth - margin * 2;

    // --- Top Left Column ---
    int x = margin;
    int y = margin;
    trackLabel.setBounds(x, y, leftColWidth - margin, labelHeight);
    y += labelHeight + margin;

    editButton.setBounds(x, y, buttonWidth, buttonHeight);
    fxButton.setBounds(x + buttonWidth + margin, y, buttonWidth, buttonHeight);
    y += buttonHeight + margin;

    undoButton.setBounds(x, y, undoButtonSize, buttonHeight);
    stopButton.setBounds(x + undoButtonSize + margin, y, stopButtonSize, buttonHeight);
    y += buttonHeight + margin;

    // --- Top Right Column: vertical slider + visualizer side by side, full height ---
    int rightX = w - rightColWidth + margin;
    int rightY = margin;
    int rightColHeight = topAreaHeight - margin * 2;

    // Volume slider (vertical, full height of right column)
    volumeSlider.setBounds(rightX, rightY, sliderWidth, rightColHeight);
    volumeSlider.setSliderStyle(juce::Slider::LinearVertical);

    // Audio visualizer (beside slider, full height)
    if (audioVisualizer)
        audioVisualizer->setBounds(rightX + sliderWidth + margin, rightY, visualizerWidth, rightColHeight);

    // --- Loop Button (centered below top area) ---
    int loopY = topAreaHeight + margin;
    int loopX = (w - loopButtonSize) / 2;
    loopButton.setBounds(loopX, loopY, loopButtonSize, loopButtonSize);

    // --- Bottom Row ---
    int bottomY = h - margin - labelHeight;
    trackNumberLabel.setBounds(margin, bottomY, trackNumberSize, labelHeight);
    lengthLabel.setBounds(w - lengthLabelWidth - margin, bottomY, lengthLabelWidth, labelHeight);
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
        juce::Logger::writeToLog("mouseDown editbutton");

        editButtonMouseDownTime = juce::Time::currentTimeMillis();
        isEditButtonBeingHeld = true;
        repaint(); // Start the visual feedback
    }
    else if (event.eventComponent == &fxButton)
    {
        juce::Logger::writeToLog("mouseDown fxbutton");

        fxButtonMouseDownTime = juce::Time::currentTimeMillis();
        isFXButtonBeingHeld = true;
        repaint(); // Start the visual feedback
    }
    else if (event.eventComponent == &undoButton)
    {
        juce::Logger::writeToLog("mouseDown undobutton" + juce::String(canResetEffectParams() ? "True" : "False"));
        // Only enable hold functionality if we're in TrackFx menu and have custom params
        if (canResetEffectParams())
        {
            undoButtonMouseDownTime = juce::Time::currentTimeMillis();
            isUndoButtonBeingHeld = true;
            repaint();
        }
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
        
        if (holdDuration >= holdMs && currentState != TrackState::Empty)
        {
            // Show a brief flash confirmation that track was cleared
            stopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::red.brighter(0.3f));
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
            // if (currentState != TrackState::Empty)
            // {
            //     audioEngine.stopPlayback(trackIndex);
            //     audioEngine.stopRecording(trackIndex);
            //     updateTrackState(); // <--- Added for instant feedback
            // }
        }
    }
    else if (event.eventComponent == &editButton)
    {
        auto holdDuration = juce::Time::currentTimeMillis() - editButtonMouseDownTime;
        isEditButtonBeingHeld = false;
        
        // Reset edit button appearance
        editButton.setColour(juce::TextButton::buttonColourId, juce::Colour(16, 16, 23));
        repaint();
        
        // If held for hold duration or longer, show track settings dialog
        if (holdDuration >= holdMs)
        {
            // Call the long-press handler
            handleEditButtonLongPress();
        }
    }
    else if (event.eventComponent == &fxButton)
    {
        auto holdDuration = juce::Time::currentTimeMillis() - fxButtonMouseDownTime;
        isFXButtonBeingHeld = false;
        
        // Reset fx button appearance based on selection state
        if (isSelected)
            fxButton.setColour(juce::TextButton::buttonColourId, juce::Colours::purple);
        else if (isCompatible)
            fxButton.setColour(juce::TextButton::buttonColourId, juce::Colours::darkblue);
        else
            fxButton.setColour(juce::TextButton::buttonColourId, juce::Colour(16, 16, 23));
        
        repaint();
        
        // If held for 2 seconds or longer, show track settings dialog
        if (holdDuration >= holdMs)
        {
            // Show track settings dialog
            handleFXButtonLongPress();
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
                    // Force immediate compatibility check
                    refreshAllTrackCompatiblity();
                }
            }
        }
    }
    else if (event.eventComponent == &undoButton)
    {
        auto holdDuration = juce::Time::currentTimeMillis() - undoButtonMouseDownTime;
        isUndoButtonBeingHeld = false;
        
        // Reset the color if needed - make sure this doesn't crash if appearance update fails
        try {
            updateUndoButtonAppearance();
        }
        catch (...) {
            // Fallback to a safe color if appearance update fails
            undoButton.setColour(juce::TextButton::buttonColourId, juce::Colours::orangered);
        }
        
        repaint();

        // Check if we can reset parameters and if hold duration is long enough
        // Add extra safety checks
        bool canReset = false;
        try {
            canReset = canResetEffectParams() && menuManager != nullptr;
        }
        catch (...) {
            canReset = false;
        }
        
        if (canReset && holdDuration >= holdMs)
        {
            try {
                // Call the reset function to set track params back to master
                resetCurrentEffectParamsToMaster();
                
                // Log action - use safe string construction
                // juce::String trackStr = juce::String(trackIndex + 1);
                // juce::Logger::writeToLog("Undo button held: Reset track " + trackStr + " effect parameters to master values");
            }
            catch (const std::exception& e) {
                // Log the exception but don't crash
                juce::Logger::writeToLog("Error in undo button hold handler: " + juce::String(e.what()));
            }
            catch (...) {
                // Catch any other exceptions
                juce::Logger::writeToLog("Unknown error in undo button hold handler");
            }
        }
        // Short click is already handled by buttonClicked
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
        editButton.setColour(juce::TextButton::buttonColourId, juce::Colour(16, 16, 23));
        repaint();
    }
    else if (event.eventComponent == &fxButton && isFXButtonBeingHeld)
    {
        // Cancel the long-press if mouse leaves the button
        isFXButtonBeingHeld = false;
        fxButton.setColour(juce::TextButton::buttonColourId, juce::Colour(16, 16, 23));
        repaint();
    }
    else if (event.eventComponent == &undoButton && isUndoButtonBeingHeld)
    {
        // Cancel the long-press if mouse leaves the button
        isUndoButtonBeingHeld = false;
        updateUndoButtonAppearance();
        repaint();
    }
}

//==============================================================================
void LoopTrackComponent::buttonClicked(juce::Button* button)
{
    if (button == &editButton)
    {
        // Only perform normal stop action if this is a short click (not a long hold)
        float holdMs = (float)(getHoldTime() * 1000.0f);
        if (!isEditButtonBeingHeld || (juce::Time::currentTimeMillis() - editButtonMouseDownTime < holdMs))
        {
            // Handle edit button click
            DBG("LoopTrackComponent " + juce::String(trackIndex) + ": Edit button clicked");
            
            // Get main component
            Component* parent = getParentComponent();
            while (parent != nullptr && parent->getName() != "MainComponent")
            {
                parent = parent->getParentComponent();
            }

            MainComponent* mainComponent = dynamic_cast<MainComponent*>(parent);
            if (mainComponent != nullptr)
            {
                mainComponent->handleTrackEditButtonClick(trackIndex);
            }
        }
    }
    else if (button == &fxButton)
    {
        // Only handle quick clicks here - long presses are handled in mouseUp
        DBG("LoopTrackComponent " + juce::String(trackIndex) + ": FX button clicked directly");

        // Only perform normal fx action if this is a short click (not a long hold)
        float holdMs = (float)(getHoldTime() * 1000.0f);
        if (!isFXButtonBeingHeld || (juce::Time::currentTimeMillis() - fxButtonMouseDownTime < holdMs))
        {
            // Get main component
            Component* parent = getParentComponent();
            while (parent != nullptr && parent->getName() != "MainComponent")
            {
                parent = parent->getParentComponent();
            }

            MainComponent* mainComponent = dynamic_cast<MainComponent*>(parent);
            
            // Check if we're in track effect selection mode with a menuManager
            if (menuManager != nullptr && 
            (menuManager->currentMode == MenuStateManager::MenuMode::TrackFxList ||
                menuManager->currentMode == MenuStateManager::MenuMode::TrackFxEdit ||
                menuManager->currentMode == MenuStateManager::MenuMode::TrackFxParamValue) &&
                isCompatible) // Only respond if this track is compatible
            {
                juce::String currentEffect = menuManager->getCurrentEffectName();
                if (currentEffect.isEmpty())
                    return;
                
                // Check if we're in edit mode (LIME GREEN state - for parameter editing)
                if (mainComponent->isCurrentTrackEffectInEditMode())
                {
                    // EDIT MODE HANDLING
                    if (isBlinkingFX || isCompatible)
                    {
                        // In edit mode, ANY click selects the track for parameter editing
                        // regardless of whether the effect is enabled
                        mainComponent->handleTrackSelection(trackIndex);
                    }
                    else if (isSelected)
                    {
                        // If already selected for editing, deselect it
                        mainComponent->handleTrackSelection(-1);
                    }
                }
                // Check if we're in selection mode (DARK GREEN state - for effect enabling/disabling)
                else if (mainComponent->isTrackSelectionActive())
                {
                    // IMPORTANT FIX: In selection mode, directly toggle the effect
                    bool isEffectCurrentlyActive = audioEngine.isNamedEffectEnabled(currentEffect, trackIndex);
                    
                    // Log the current state before toggling
                    // juce::Logger::writeToLog("Track " + juce::String(trackIndex + 1) + 
                    //                     ": Effect '" + currentEffect + "' current state: " + 
                    //                     (isEffectCurrentlyActive ? "enabled" : "disabled"));
                    
                    // Toggle the effect state
                    audioEngine.enableTrackEffect(trackIndex, currentEffect, !isEffectCurrentlyActive);
                    
                    // Update selection state to match new effect state
                    setSelected(!isEffectCurrentlyActive);
                    setEffectActive(!isEffectCurrentlyActive);
                    
                    // Log the new state after toggling
                    // juce::Logger::writeToLog("Track " + juce::String(trackIndex + 1) + 
                    //                     ": Effect '" + currentEffect + "' new state: " + 
                    //                     (!isEffectCurrentlyActive ? "enabled" : "disabled"));
                }
            }
        }
        // No need for else here - long press handling is in mouseUp
    }
    else if (button == &undoButton)
    {
        // Add the same check for undo button to prevent both hold and click actions
        float holdMs = (float)(getHoldTime() * 1000.0f);
        if (!isUndoButtonBeingHeld || (juce::Time::currentTimeMillis() - undoButtonMouseDownTime < holdMs))
        {
            // juce::Logger::writeToLog("undo clickbutton " + juce::String(juce::Time::currentTimeMillis() - undoButtonMouseDownTime));
            // Only handle undo click if this wasn't a hold action
            if (audioEngine.canUndoTrack(trackIndex))
            {
                audioEngine.undoLastOverdub(trackIndex);
                // juce::Logger::writeToLog("Track " + juce::String(trackIndex) + ": Undid last overdub");
            }

            // Update the undo button state
            undoButton.setEnabled(audioEngine.canUndoTrack(trackIndex) || canResetEffectParams());
        }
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
                audioEngine.stopRecording(trackIndex);
                audioEngine.stopPlayback(trackIndex);
                updateTrackState();
            }
        }
    }
    else if (button == &loopButton)
    {
        // juce::Logger::writeToLog("Track " + juce::String(trackIndex) + ": loopButton clicked. Current state: " + 
        //                         getStateString(currentState));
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
    // juce::Logger::writeToLog("Track " + juce::String(trackIndex) + ": handleLoopButtonClick - State before: " + 
    //                        getStateString(currentState));

    switch (currentState)
    {
        case TrackState::Empty:
            // Start recording from empty state
            // juce::Logger::writeToLog("Track " + juce::String(trackIndex) + ": Attempting to start recording from Empty state");
            if (audioEngine.startRecording(trackIndex))
            {
                currentState = TrackState::Recording;
                loopButton.setButtonText("REC");
                loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::red);
                // juce::Logger::writeToLog("Track " + juce::String(trackIndex) + ": Started recording");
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
            // juce::Logger::writeToLog("Track " + juce::String(trackIndex) + ": Early stopping recording");
            break;
            
        case TrackState::Playing:
            // Switch from Play to Overdub mode
            if (audioEngine.startRecording(trackIndex)) // This will start overdubbing since track is playing
            {
                currentState = TrackState::Overdubbing;
                loopButton.setButtonText("DUB");
                loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::yellow);
                // juce::Logger::writeToLog("Track " + juce::String(trackIndex) + ": Started overdubbing");
            }
            break;
            
        case TrackState::Overdubbing:
            // Switch from Overdub back to Play mode
            audioEngine.stopRecording(trackIndex); // This will stop overdubbing
            currentState = TrackState::Playing;
            loopButton.setButtonText("PLAY");
            loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::green);
            // juce::Logger::writeToLog("Track " + juce::String(trackIndex) + ": Stopped overdubbing");
            break;
            
        case TrackState::Stopped:
            // Resume playing from stopped state
            audioEngine.startPlayback(trackIndex);
            currentState = TrackState::Playing;
            loopButton.setButtonText("PLAY");
            loopButton.setColour(juce::TextButton::buttonColourId, juce::Colours::green);
            // juce::Logger::writeToLog("Track " + juce::String(trackIndex) + ": Resumed playing from stopped state");
            break;
    }
    
    // juce::Logger::writeToLog("Track " + juce::String(trackIndex) + ": handleLoopButtonClick - State after: " + 
    //                        getStateString(currentState));
    
    repaint();
}

void LoopTrackComponent::sliderValueChanged(juce::Slider* slider)
{
    if (slider == &volumeSlider)
    {
        float newVolume = static_cast<float>(volumeSlider.getValue());
        audioEngine.setTrackVolume(trackIndex, newVolume);
        DBG("LoopTrackComponent " + juce::String(trackIndex) + ": Volume changed to " + juce::String(newVolume));
        // Update MenuStateManager if available
        if (menuManager != nullptr)
        {
            DBG("LoopTrackComponent " + juce::String(trackIndex) + ": Updating track volume in menu manager to " + juce::String(newVolume));
            menuManager->setTrackSettingValue(trackIndex, "track_volume", newVolume);
        }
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
    int beatsLength = audioEngine.getTrackLoopLength(engineTrackIndex);
    double bpm = audioEngine.getBPM();

    // --- NEW: Get stretch and reverse state ---
    auto stretch = static_cast<LoopTrack::PlaybackStretch>(audioEngine.getTrackPlaybackStretch(engineTrackIndex));
    bool isReversed = !audioEngine.isTrackPlayingForward(engineTrackIndex);
    bool isMute = audioEngine.isTrackMute(engineTrackIndex);

    static const char* stretchLabels[] = { "x1/8", "x1/4", "x1/2", "", "x2", "x4", "x8" };
    juce::String stretchText;
    if (stretch != LoopTrack::PlaybackStretch::Normal)
        stretchText = juce::String(" (") + stretchLabels[static_cast<int>(stretch)] + ")";

    juce::String reverseText = isReversed ? "(R)" : "";
    juce::String muteText = isMute ? "(M)" : "";

    juce::String lengthText = juce::String(beatsLength) + stretchText + reverseText + muteText + " beats";

    // Check if track has actual recorded content (not just pre-allocated space)
    // Use currentState as the source of truth rather than lengthInSamples
    if (currentState != TrackState::Empty)
    {
        int lengthInSamples = audioEngine.getTrackLengthInSamples(engineTrackIndex);
        double seconds = lengthInSamples / static_cast<double>(audioEngine.getCurrentSampleRate());
        int wholeSeconds = static_cast<int>(seconds);
        int minutes = wholeSeconds / 60;
        int remainingSeconds = wholeSeconds % 60;
        int milliseconds = static_cast<int>((seconds - wholeSeconds) * 1000);

        juce::String timeStr = juce::String(minutes) + ":" +
                              juce::String(remainingSeconds).paddedLeft('0', 2) + "." +
                              juce::String(milliseconds).paddedLeft('0', 3);

        return lengthText + "\n" + timeStr;
    }
    else
    {
        double seconds = (60.0 / bpm) * beatsLength;
        int wholeSeconds = static_cast<int>(seconds);
        int minutes = wholeSeconds / 60;
        int remainingSeconds = wholeSeconds % 60;
        int milliseconds = static_cast<int>((seconds - wholeSeconds) * 1000);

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
        // juce::Logger::writeToLog("Track " + juce::String(trackIndex) + ": updateTrackState skipped (manual state change active)");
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
    
    // Update track state if not in protected period
    if (!isManualStateChange) {
        updateTrackState();
    }
    
    // Always update visual position
    updatePlaybackPosition();
    
    // Update undo button enablement based on whether the track can be undone
    undoButton.setEnabled(audioEngine.canUndoTrack(trackIndex) || canResetEffectParams());
}

// New method to update effects compatibility across all tracks
void LoopTrackComponent::updateEffectsCompatibility()
{
    // First check if we're in track effects menu mode
    bool isTrackEffectMode = (menuManager != nullptr &&
                            (menuManager->currentMode == MenuStateManager::MenuMode::TrackFxList ||
                             menuManager->currentMode == MenuStateManager::MenuMode::TrackFxEdit ||
                             menuManager->currentMode == MenuStateManager::MenuMode::TrackFxParamValue));
    
    if (!isTrackEffectMode) {
        // If not in track effect mode, reset compatibility and selection
        setCompatible(false);
        setSelected(false);
        return;
    }
    
    // Get the current effect from the menu state manager
    juce::String currentEffect = menuManager->getCurrentEffectName();
    if (currentEffect.isEmpty()) {
        setCompatible(false);
        setSelected(false);
        return;
    }
    
    // Get the main component to check if we're in track selection mode
    Component* parent = getParentComponent();
    while (parent != nullptr && parent->getName() != "MainComponent") {
        parent = parent->getParentComponent();
    }
    
    bool isSelectionModeActive = false;
    if (parent != nullptr)
    {
        auto* mainComponent = dynamic_cast<MainComponent*>(parent);
        if (mainComponent != nullptr) {
            isSelectionModeActive = mainComponent->isTrackSelectionActive();
        }
    }
    
    // Update compatibility - we need the following states:
    // 1. Compatible & Selected: Track has this effect active (RED)
    // 2. Compatible but not Selected: Track can have this effect but doesn't yet (BLUE)
    // 3. Not Compatible: Track can't have this effect (GRAY)
    
    // bool hasContent = audioEngine.hasContent(trackIndex); // REMOVED: also empty tracks can have effects preselected
    
    // Update compatibility based on selection mode and track content
    if (isSelectionModeActive) {
        setCompatible(true);
        
        // Also update if this track has the effect active
        bool effectActive = isEffectActiveOnTrack(currentEffect);
        setSelected(effectActive);
    } else {
        // Not in selection mode or no content
        setCompatible(false);
        setSelected(false);
    }
    
    repaint();
}

bool LoopTrackComponent::isEffectActiveOnTrack(const juce::String& effectName) const
{
    return audioEngine.isNamedEffectEnabled(effectName, trackIndex);
}

void LoopTrackComponent::toggleEffectOnTrack()
{
    if (menuManager == nullptr) {
        return;
    }
    
    juce::String currentEffect = menuManager->getCurrentEffectName();
    if (currentEffect.isEmpty()) {
        return;
    }
    
    // Toggle the effect state
    bool currentState = audioEngine.isNamedEffectEnabled(currentEffect, trackIndex);
    // Log the current state before toggling
    // juce::Logger::writeToLog("Track " + juce::String(trackIndex + 1) + 
    //                       ": Effect '" + currentEffect + "' current state: " + 
    //                       (currentState ? "enabled" : "disabled"));
    
    audioEngine.enableTrackEffect(trackIndex, currentEffect, !currentState);
    
    // Update UI
    setSelected(!currentState);
    
    // Log the change
    // juce::Logger::writeToLog("Track " + juce::String(trackIndex + 1) + 
    //                        ": Effect '" + currentEffect + "' " + 
    //                        (!currentState ? "enabled" : "disabled"));
}

void LoopTrackComponent::setEffectState(const juce::String& effectName, bool enabled)
{
    // Enable or disable the named effect on this track
    audioEngine.enableTrackEffect(trackIndex, effectName, enabled);
    
    // If enabled, also apply the current parameter values from the menu
    if (enabled && menuManager != nullptr) {
        const auto& effectInfo = menuManager->getEffectInfo(effectName);
        const auto& effectParams = menuManager->getEffectParams(effectName);
        
        for (size_t i = 0; i < effectInfo.parameters.size(); ++i) {
            if (i < 10) { // Max 10 parameters
                float value = effectParams.params[i];
                audioEngine.setTrackNamedEffectParameter(trackIndex, effectName, i, value);
            }
        }
    }
    
    // Update the track's selected state
    setSelected(enabled);
    
    // Log the change
    // juce::Logger::writeToLog("Track " + juce::String(trackIndex + 1) + 
    //                        ": Effect '" + effectName + "' " + 
    //                        (enabled ? "enabled" : "disabled"));
}

void LoopTrackComponent::updateEffectButtonState()
{
    if (menuManager == nullptr) {
        return;
    }
    
    juce::String currentEffect = menuManager->getCurrentEffectName();
    if (currentEffect.isEmpty()) {
        return;
    }
    
    bool isActive = isEffectActiveOnTrack(currentEffect);
    setSelected(isActive);
    repaint();
}

// void LoopTrackComponent::setSelected(bool selected)
// {
//     isSelected = selected;
//     repaint();
// }

// void LoopTrackComponent::setCompatible(bool compatible)
// {
//     isCompatible = compatible;
//     repaint();
// }

// bool LoopTrackComponent::isTrackSelected() const
// {
//     return isSelected;
// }

// void LoopTrackComponent::setMenuStateManager(MenuStateManager* manager)
// {
//     menuManager = manager;
// }

// Static method to refresh compatibility for all tracks
void LoopTrackComponent::refreshAllTrackCompatiblity()
{
    // First, find all selected tracks
    std::vector<LoopTrackComponent*> selectedTracks;
    for (auto* track : allTracks) {
        if (track->isTrackSelected()) {
            selectedTracks.push_back(track);
        }
    }
    
    // If no tracks are selected, all track fx buttons should be gray (not blue)
    if (selectedTracks.empty()) {
        for (auto* track : allTracks) {
            // Only mark tracks with content as compatible when no tracks are selected
            bool hasContent = track->audioEngine.hasContent(track->trackIndex);
            // Set the compatibility flag but don't make buttons blue
            track->setCompatible(false);
            track->setSelected(false);
        }
    } else {
        // Some tracks are selected, update compatibility for all
        for (auto* track : allTracks) {
            track->updateEffectsCompatibility();
        }
    }
}

//==============================================================================
void LoopTrackComponent::handleFXButtonLongPress()
{
    // Show the track settings dialog - using the existing method
    // showTrackSettingsDialog();
}

// Add this method implementation anywhere in the implementation file, perhaps near handleFXButtonLongPress
void LoopTrackComponent::handleEditButtonLongPress()
{
    // Only reset if differs from master
    bool differs = false;
    if (menuManager)
    {
        for (const auto& setting : menuManager->trackSettings)
        {
            if (menuManager->settingActuallyDiffersFromMaster(trackIndex, setting.parameterID))
            {
                differs = true;
                break;
            }
        }
    }
    if (differs)
        resetTrackSettingsToMaster();

    // Show the track settings dialog - using the existing method
    // showTrackSettingsDialog();

    // Log the action
    // juce::Logger::writeToLog("Track " + juce::String(trackIndex + 1) + ": Edit button long-press detected");
}

//==============================================================================
// Track selection methods
void LoopTrackComponent::setSelected(bool selected)
{
    isSelected = selected;
    
    // Update button appearance based on selection state
    if (isSelected)
    {
        fxButton.setColour(juce::TextButton::buttonColourId, juce::Colours::lime);
    }
    else if (isCompatible)
    {
        fxButton.setColour(juce::TextButton::buttonColourId, juce::Colours::darkblue);
    }
    else
    {
        fxButton.setColour(juce::TextButton::buttonColourId, juce::Colour(16, 16, 23));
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
            fxButton.setColour(juce::TextButton::buttonColourId, juce::Colours::darkblue);
        }
        else
        {
            fxButton.setColour(juce::TextButton::buttonColourId, juce::Colour(16, 16, 23));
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
            track->setCompatible(true);
        }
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
        
        // juce::Logger::writeToLog("Track " + juce::String(trackIndex + 1) + 
        //                      " auto-transitioned to overdub mode");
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
    undoButton.setEnabled(audioEngine.canUndoTrack(trackIndex) || canResetEffectParams());

    // Always update undo button appearance based on effect parameters
    // Call this with every timer tick to ensure it's always up-to-date
    updateUndoButtonAppearance();
    
    // Force repaint if undo button is being held (for animation)
    if (isUndoButtonBeingHeld)
    {
        repaint();
    }

    // Force repaint for blinking fx button
    if (isBlinkingFX)
    {
        repaint();
    }
    
    isProcessingTimer = false;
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

// Blinking fx state
void LoopTrackComponent::setBlinkingFX(bool shouldBlink)
{
    if (isBlinkingFX != shouldBlink) {
        isBlinkingFX = shouldBlink;
        
        // Reset the blink counter when turning blinking on/off
        if (shouldBlink) {
            blinkCounter = 0;
        }
        
        // Force immediate repaint to show the state change
        repaint();
    }
}

void LoopTrackComponent::setHasCustomParams(bool hasCustom)
{
    // Store the raw flag value from MenuStateManager
    hasCustomParams = hasCustom;
    
    // We'll do the actual comparison in paint() for more flexibility
    repaint();
}

void LoopTrackComponent::flashReset()
{
    flashResetEffect = true;
    flashResetCounter = 0;
    repaint();
}

void LoopTrackComponent::setEffectActive(bool active)
{
    isEffectActive = active;
    repaint();
}

// Add these new methods to LoopTrackComponent
bool LoopTrackComponent::canResetEffectParams() const
{
    // Only allow resetting effect parameters if we're in a TrackFx menu
    // and this track has custom parameters for the current effect
    if (menuManager == nullptr)
        return false;
        
    if (menuManager->currentMode != MenuStateManager::MenuMode::TrackFxList &&
        menuManager->currentMode != MenuStateManager::MenuMode::TrackFxEdit &&
        menuManager->currentMode != MenuStateManager::MenuMode::TrackFxParamValue)
        return false;
        
    // Get current effect
    juce::String currentEffect = menuManager->getCurrentEffectName();
    if (currentEffect.isEmpty())
        return false;
        
    // Check if this track has custom parameters for this effect
    return menuManager->paramsActuallyDifferFromMaster(trackIndex, currentEffect);
}

void LoopTrackComponent::resetCurrentEffectParamsToMaster()
{
    juce::Logger::writeToLog("Track " + juce::String(trackIndex) + 
                          ": resetCurrentEffectParamsToMaster called");
    
    if (!canResetEffectParams() || menuManager == nullptr)
        return;
        
    juce::String currentEffect = menuManager->getCurrentEffectName();
    juce::Logger::writeToLog("Track " + juce::String(trackIndex) + 
                          ": Resetting params for effect: " + currentEffect);
    
    // Reset this track's parameters to master
    menuManager->resetTrackToMaster(trackIndex, currentEffect);
    
    // Update the parameters in the audio engine
    auto& masterParams = menuManager->getEffectParams(currentEffect, false);
    auto effectInfo = menuManager->getEffectInfo(currentEffect);
    int paramCount = effectInfo.parameters.size();
    
    // Update all parameters in the audio engine to match master
    for (int i = 0; i < paramCount && i < 10; ++i)
    {
        float value = masterParams.params[i];
        audioEngine.setTrackNamedEffectParameter(trackIndex, currentEffect, i, value);
        juce::Logger::writeToLog("  - Param " + juce::String(i) + " reset to " + juce::String(value));
    }
    
    // Display a flash effect to confirm the reset
    flashResetEffect = true;
    flashResetCounter = 0;
    
    // Also briefly flash the fx button itself for additional feedback
    fxButton.setColour(juce::TextButton::buttonColourId, juce::Colours::white);
    juce::Timer::callAfterDelay(200, [this]() {
        updateUndoButtonAppearance();
        repaint();
    });
    
    // If this was the track being edited, update the knob value
    Component* parent = getParentComponent();
    while (parent != nullptr && parent->getName() != "MainComponent")
        parent = parent->getParentComponent();
        
    if (MainComponent* mainComponent = dynamic_cast<MainComponent*>(parent))
    {
        // Update UI to reflect parameter changes
        mainComponent->updateEffectControls();
    }
    
    // Log the action
    juce::Logger::writeToLog("Reset track " + juce::String(trackIndex) + 
                           " effect " + currentEffect + " parameters to master values");
    
    repaint();
}

void LoopTrackComponent::updateUndoButtonAppearance()
{
    bool hasCustomEffectParams = canResetEffectParams();

    if (hasCustomEffectParams)
    {
        juce::Colour baseColor = audioEngine.canUndoTrack(trackIndex)
                                 ? juce::Colours::orange
                                 : juce::Colours::purple;
    
        undoButton.setColour(juce::TextButton::buttonColourId, baseColor);
    }
    else
    {
        juce::Colour baseColor = audioEngine.canUndoTrack(trackIndex)
                                 ? juce::Colours::orangered
                                 : juce::Colour(16, 16, 23);
    
        undoButton.setColour(juce::TextButton::buttonColourId, baseColor);
    }
}

//==============================================================================
void LoopTrackComponent::handleFXAction(bool isKeyDown)
{
    // Create a KeyPress for the appropriate fx key for this track
    juce::KeyPress key(KeybindingManager::track1FX + 16 * trackIndex);

    if (isKeyDown)
    {
        // Start hold detection
        isFXButtonBeingHeld = true;
        fxButtonMouseDownTime = juce::Time::getMillisecondCounterHiRes();

        // Key is being pressed down
        DBG("LoopTrackComponent " + juce::String(trackIndex) + ": FX key pressed");
        // Handle key down in the detector
        shortHoldDetector.handleKeyDown(key);
        repaint();
    }
    else
    {
        // Key is being released
        DBG("LoopTrackComponent " + juce::String(trackIndex) + ": FX key released");
        isFXButtonBeingHeld = false;
        shortHoldDetector.handleKeyUp(key);
        repaint();
    }
}

void LoopTrackComponent::handleStopAction(bool isKeyDown)
{
    // Create a KeyPress for the appropriate stop key for this track
    juce::KeyPress key(KeybindingManager::track1Stop + 16 * trackIndex);

    if (isKeyDown)
    {
        // Start hold detection
        isStopButtonBeingHeld = true;
        stopButtonMouseDownTime = juce::Time::getMillisecondCounterHiRes();

        // Key is being pressed down
        DBG("LoopTrackComponent " + juce::String(trackIndex) + ": Stop key pressed");
        // Handle key down in the detector
        shortHoldDetector.handleKeyDown(key);
        repaint();
    }
    else
    {
        // Key is being released
        DBG("LoopTrackComponent " + juce::String(trackIndex) + ": Stop key released");
        isStopButtonBeingHeld = false;
        shortHoldDetector.handleKeyUp(key);
        repaint();
    }
}

void LoopTrackComponent::handleUndoAction(bool isKeyDown)
{
    // Create a KeyPress for the appropriate undo key for this track
    juce::KeyPress key(KeybindingManager::track1Undo + 16 * trackIndex);

    if (isKeyDown)
    {
        // Start hold detection
        isUndoButtonBeingHeld = true;
        undoButtonMouseDownTime = juce::Time::getMillisecondCounterHiRes();

        // Key is being pressed down
        DBG("LoopTrackComponent " + juce::String(trackIndex) + ": Undo key pressed");
        // Handle key down in the detector
        shortHoldDetector.handleKeyDown(key);
        repaint();
    }
    else
    {
        // Key is being released
        DBG("LoopTrackComponent " + juce::String(trackIndex) + ": Undo key released");
        isUndoButtonBeingHeld = false;
        shortHoldDetector.handleKeyUp(key);
        repaint();
    }
}

void LoopTrackComponent::handleLoopAction(bool isKeyDown)
{
    // Create a KeyPress for the appropriate loop key for this track
    juce::KeyPress key(KeybindingManager::track1Loop + 16 * trackIndex);
    
    if (isKeyDown)
    {
        // Start hold detection
        // isLoopButtonBeingHeld = true;
        // loopButtonMouseDownTime = juce::Time::getMillisecondCounterHiRes();

        // Key is being pressed down
        DBG("LoopTrackComponent " + juce::String(trackIndex) + ": Loop key pressed");
        // Handle key down in the detector
        shortHoldDetector.handleKeyDown(key);
        repaint();
    }
    else
    {
        // Key is being released
        DBG("LoopTrackComponent " + juce::String(trackIndex) + ": Loop key released");
        shortHoldDetector.handleKeyUp(key);
        // isLoopButtonBeingHeld = false;
        repaint();
    }
}

// Update the showVisualFeedbackForButton to be more sophisticated
void LoopTrackComponent::showVisualFeedbackForButton(juce::Button* button, bool pressed)
{
    if (button == &editButton) {
        if (pressed) {
            button->setColour(juce::TextButton::buttonColourId, juce::Colours::blue.darker());
        } else {
            button->setColour(juce::TextButton::buttonColourId, juce::Colour(16, 16, 23));
        }
    }
    else if (button == &fxButton) {
        if (pressed) {
            button->setColour(juce::TextButton::buttonColourId, juce::Colours::orange.darker());
        } else {
            button->setColour(juce::TextButton::buttonColourId, juce::Colour(16, 16, 23));
        }
    }
    else if (button == &loopButton) {
        if (pressed) {
            button->setColour(juce::TextButton::buttonColourId, getStateColour().darker());
        } else {
            button->setColour(juce::TextButton::buttonColourId, getStateColour());
        }
    }
    else if (button == &stopButton) {
        if (pressed) {
            button->setColour(juce::TextButton::buttonColourId, juce::Colours::darkred.darker());
        } else {
            button->setColour(juce::TextButton::buttonColourId, juce::Colours::darkred);
        }
    }
    else if (button == &undoButton) {
        if (pressed) {
            button->setColour(juce::TextButton::buttonColourId, juce::Colours::orangered.darker());
        } else {
            button->setColour(juce::TextButton::buttonColourId, juce::Colours::orangered);
        }
    }
    repaint();
}

// bool LoopTrackComponent::keyPressed(const juce::KeyPress& key, juce::Component* originatingComponent)  // <-- changed code
bool LoopTrackComponent::keyPressed(const juce::KeyPress& key)
{
    // Forward key-down to ShortHoldKeyDetector
    shortHoldDetector.handleKeyDown(key);
    DBG("LoopTrackComponent " + juce::String(trackIndex) + ": keyPressed " + key.getTextDescription());
    return true; // consumed
}

void LoopTrackComponent::handleEditAction(bool isKeyDown)
{
    // Create a KeyPress for the appropriate edit key for this track
    juce::KeyPress key(KeybindingManager::track1Edit + 16 * trackIndex);
    
    if (isKeyDown)
    {
        // Key down - start tracking for potential hold
        editButtonMouseDownTime = juce::Time::currentTimeMillis();
        isEditButtonBeingHeld = true;
        
        // Show visual feedback for the button press
        showVisualFeedbackForButton(&editButton, true);
        
        // Start the short hold detector
        shortHoldDetector.handleKeyDown(key);
        
        repaint(); // To show the button being held
    }
    else
    {
        // Key up - check if it was a short or long press
        isEditButtonBeingHeld = false;
        
        // Show visual feedback for the button release
        showVisualFeedbackForButton(&editButton, false);
        
        // Tell the short hold detector about the key up
        shortHoldDetector.handleKeyUp(key);
        
        // Reset the edit button appearance
        // editButton.setColour(juce::TextButton::buttonColourId, juce::Colour(16, 16, 23));
        
        repaint(); // To update the button appearance
    }
}

void LoopTrackComponent::setBlinkingEdit(bool shouldBlink)
{
    blinkingEdit = shouldBlink;
    repaint();
}

void LoopTrackComponent::setEditButtonSelected(bool selected)
{
    editButtonSelected = selected;
    repaint();
}

void LoopTrackComponent::setHasCustomSettings(bool hasCustom)
{
    // Store the raw flag value from MenuStateManager
    hasCustomSettings = hasCustom;
    
    // We'll do the actual comparison in paint() for more flexibility
    repaint();
}

void LoopTrackComponent::setVolumeSliderValue(float value, bool sendNotification)
{
    volumeSlider.setValue(value, sendNotification ? juce::sendNotification : juce::dontSendNotification);
}

void LoopTrackComponent::setBeatsLength(int beats)
{
    // Only allow changing if track is empty
    if (currentState == TrackState::Empty)
    {
        audioEngine.setTrackLoopLength(trackIndex, beats);
        loopLengthInBeats = beats;
        updatePlaybackPosition();
    }
}

void LoopTrackComponent::resetTrackSettingsToMaster()
{
    if (!menuManager) return;

    // Only reset if this track differs from master for any setting
    bool differs = false;
    for (const auto& setting : menuManager->trackSettings)
    {
        if (menuManager->settingActuallyDiffersFromMaster(trackIndex, setting.parameterID))
        {
            differs = true;
            menuManager->resetTrackSettingToMaster(trackIndex, setting.parameterID);
        }
    }

    if (differs)
    {
        // Flash effect for edit button
        flashEditEffect = true;
        flashEditCounter = 0;
        hasCustomSettings = false; // Reset the custom settings flag
        editButton.setColour(juce::TextButton::buttonColourId, juce::Colours::white);
        repaint();
        juce::Timer::callAfterDelay(200, [this]() {
            editButton.setColour(juce::TextButton::buttonColourId, juce::Colour(16, 16, 23));
            flashEditEffect = false;
            repaint();
        });
    }
}