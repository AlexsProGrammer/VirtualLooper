/*
  ==============================================================================

    EffectsPanel.cpp
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Implementation of the effects panel

  ==============================================================================
*/

#include "EffectsPanel.h"
#include "LoopTrackComponent.h"

//==============================================================================
EffectsPanel::EffectsPanel(const juce::String& name, bool forInputEffects)
    : Component(),
      Timer(),
      juce::Button::Listener(),
      juce::Slider::Listener(),
      trackSelectionLabel("trackSelectionLabel", juce::String()),
      panelTitle(name),
      isForInputEffects(forInputEffects),
      audioEngine(nullptr)
{
    trackSelectionLabel.setFont(juce::Font({}, 15.0f, juce::Font::plain));
    trackSelectionLabel.setText("No tracks selected", juce::dontSendNotification);
    addAndMakeVisible(trackSelectionLabel);
    
    resetButton.setButtonText("Reset");
    resetButton.addListener(this);
    resetButton.setColour(juce::TextButton::buttonColourId, juce::Colours::darkgrey);
    resetButton.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    addAndMakeVisible(resetButton);
    
    setupEffectControls();
    startTimerHz(20); // 50ms update rate
    
    // Create the overlay component for when no tracks are selected
    overlayComponent = std::make_unique<DisabledOverlay>();
    addChildComponent(overlayComponent.get()); // Add as child but initially invisible
    
    // Initialize the overlay visibility
    updateOverlayVisibility();
}

EffectsPanel::~EffectsPanel()
{
    stopTimer();
}

void EffectsPanel::setupEffectControls()
{
    effectControls.clear();
    effectControls.reserve(6);

    struct EffectConfig
    {
        EffectType type;
        const char* name;
        float minValue;
        float maxValue;
        float defaultValue;
        int paramIndex;
    };

    const EffectConfig configs[] = {
        { EffectType::Reverb, "Reverb", 0.0f, 1.0f, 0.0f, 0 },
        { EffectType::Delay, "Delay", 0.0f, 1.0f, 0.0f, 0 },
        { EffectType::PitchShift, "Pitch", -12.0f, 12.0f, 0.5f, 0 },
        { EffectType::Filter, "Filter", 20.0f, 20000.0f, 1000.0f, 0 },
        { EffectType::Distortion, "Drive", 0.0f, 1.0f, 0.0f, 0 },
        { EffectType::Chorus, "Chorus", 0.0f, 1.0f, 0.0f, 0 }
    };
    
    for (const auto& config : configs)
    {
        auto control = std::make_unique<EffectControl>();
        control->type = config.type;
        control->parameterIndex = config.paramIndex;
        control->defaultValue = config.defaultValue;

        // Setup knob with range
        control->knob.setRange(config.minValue, config.maxValue);
        control->knob.setValue(config.defaultValue, juce::dontSendNotification);
        control->knob.setTextValueSuffix("");
        control->knob.setActive(false); // Initialize as inactive
        addAndMakeVisible(control->knob);
        control->knob.addListener(this);
        
        // Configure the onActiveChange callback
        control->knob.onActiveChange = [this, type=control->type, paramIdx=control->parameterIndex](bool active) {
            if (audioEngine) {
                if (isForInputEffects) {
                    audioEngine->enableInputEffect(type, active);
                } else {
                    for (int trackIndex : selectedTrackIndices) {
                        audioEngine->enableTrackEffect(trackIndex, type, active);
                    }
                    
                    // MODIFIED: Always refresh compatibility when effect state changes
                    // This ensures double-clicking the knob for activation triggers compatibility check
                    requestTrackCompatibilityRefresh();
                }
            }
        };

        // Set up label
        control->label.setText(config.name, juce::dontSendNotification);
        control->label.setJustificationType(juce::Justification::centred);
        control->label.setFont(juce::Font({}, 12.0f, juce::Font::plain));
        control->label.setColour(juce::Label::textColourId, juce::Colours::white);
        addAndMakeVisible(control->label);

        effectControls.push_back(std::move(control));
    }

    // Set default values for input effects panel and apply them to the audio engine
    if (isForInputEffects && audioEngine)
    {
        // Initialize all effect parameters in the audio engine
        for (auto& controlPtr : effectControls)
        {
            auto& control = *controlPtr;
            float value = (control.type == EffectType::PitchShift) ? 0.5f : 0.0f;
            
            // Set the value in the UI
            control.knob.setValue(value, juce::dontSendNotification);
            
            // Apply to the audio engine
            if (audioEngine) {
                audioEngine->setEffectParameter(control.type, true, control.parameterIndex, value);
                audioEngine->enableInputEffect(control.type, false); // Start with all effects disabled
            }
        }
    }
}

//==============================================================================
void EffectsPanel::paint(juce::Graphics& g)
{
    // Draw a dark panel background with gradient
    juce::ColourGradient gradient(
        juce::Colour(40, 40, 45), 0.0f, 0.0f,
        juce::Colour(30, 30, 35), 0.0f, static_cast<float>(getHeight()),
        false);
    g.setGradientFill(gradient);
    g.fillAll();
    
    // Draw panel border
    g.setColour(juce::Colours::grey.darker());
    g.drawRect(getLocalBounds(), 1);
    
    // Draw panel title
    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(16.0f, juce::Font::bold));
    g.drawText(panelTitle, getLocalBounds().reduced(10, 5),
               juce::Justification::topLeft, true);
}

void EffectsPanel::resized()
{
    auto area = getLocalBounds().reduced(10);
    
    // Title area at the top with room for selection label and reset button
    auto titleArea = area.removeFromTop(20);
    
    // Position track selection label in the middle of the title area
    auto selectionLabelWidth = 160;
    trackSelectionLabel.setBounds(titleArea.getRight() - titleArea.getWidth()/2 - 45, titleArea.getY() - 6,
                                selectionLabelWidth, titleArea.getHeight());
    
    // Position reset button in the top right corner
    auto resetButtonWidth = 60;
    resetButton.setBounds(titleArea.getRight() - resetButtonWidth - 5, titleArea.getY() - 6,
                         resetButtonWidth, titleArea.getHeight());
    
    // Add spacing after the title
    // area.removeFromTop(5);
    
    // Calculate the size for each knob based on available space
    int numEffects = static_cast<int>(effectControls.size());
    int knobWidth = (area.getWidth() - (5 * (numEffects - 1))) / numEffects;
    
    // Calculate knob height - leave enough space for labels above and text boxes below
    int knobHeight = 85; // Main knob height
    int labelHeight = 20; // Label height
    int totalItemHeight = labelHeight + knobHeight;
    
    // Move whole control area higher to prevent clipping at bottom
    auto controlArea = area.removeFromTop(totalItemHeight + 10); // Add extra space at bottom
    
    for (int i = 0; i < numEffects; ++i)
    {
        auto& control = *effectControls[i];
        
        // Position for this control set
        int x = i * (knobWidth + 5);
        
        // Position label ABOVE the knob
        control.label.setBounds(controlArea.getX() + x, 
                             controlArea.getY(),
                             knobWidth, labelHeight);
                             
        // Position knob BELOW the label with some margin
        control.knob.setBounds(controlArea.getX() + x,
                            controlArea.getY() + labelHeight - 5, // Small gap after label
                            knobWidth, knobHeight);
    }
    
    // Make sure the overlay covers the entire panel
    if (overlayComponent)
        overlayComponent->setBounds(getLocalBounds());
}

//==============================================================================
void EffectsPanel::sliderValueChanged(juce::Slider* slider)
{
    if (!audioEngine)
        return;

    // Set a flag to prevent the timer from updating this control right away
    for (auto& controlPtr : effectControls)
    {
        auto& control = *controlPtr;
        if (slider == &control.knob)
        {
            float value = static_cast<float>(control.knob.getValue());
            
            // Prevent rapid updates by temporarily stopping the timer
            stopTimer();
            
            if (isForInputEffects)
            {
                audioEngine->setEffectParameter(control.type, true, control.parameterIndex, value);
            }
            else
            {
                // Apply to all selected tracks
                for (int trackIndex : selectedTrackIndices)
                {
                    audioEngine->setTrackEffectParameter(trackIndex, control.type, control.parameterIndex, value);
                }
                
                // IMPORTANT: Always request compatibility refresh after parameter change
                requestTrackCompatibilityRefresh();
            }
            
            // Restart timer after a short delay
            startTimerHz(20);
            break;
        }
    }
    
    // Request compatibility refresh after parameter change
    requestTrackCompatibilityRefresh();
}

void EffectsPanel::buttonClicked(juce::Button* button)
{
    if (button == &resetButton)
    {
        resetEffectsToDefault();
    }
}

void EffectsPanel::resetEffectsToDefault()
{
    if (!audioEngine)
        return;
        
    // Reset each effect to default value and disabled state
    for (auto& controlPtr : effectControls)
    {
        auto& control = *controlPtr;
        
        // Reset to default value
        control.knob.setValue(control.defaultValue, juce::dontSendNotification);
        
        // Disable the effect
        control.knob.setActive(false);
        
        // Apply changes to audio engine
        if (isForInputEffects)
        {
            audioEngine->enableInputEffect(control.type, false);
            audioEngine->setEffectParameter(control.type, true, control.parameterIndex, control.defaultValue);
        }
        else
        {
            for (int trackIndex : selectedTrackIndices)
            {
                audioEngine->enableTrackEffect(trackIndex, control.type, false);
                audioEngine->setTrackEffectParameter(trackIndex, control.type, 
                                                  control.parameterIndex, control.defaultValue);
            }
            
            // Update compatibility after resetting
            updateSelectedTracksCompatiblity();
        }
    }
}

//==============================================================================
void EffectsPanel::connectToAudioEngine(AudioEngine* engine)
{
    audioEngine = engine;
    
    // Apply initial values to audio engine when connected
    if (isForInputEffects && audioEngine)
    {
        for (auto& controlPtr : effectControls)
        {
            auto& control = *controlPtr;
            float value = (control.type == EffectType::PitchShift) ? 0.5f : 0.0f;
            
            // Apply to the audio engine
            audioEngine->setEffectParameter(control.type, true, control.parameterIndex, value);
            audioEngine->enableInputEffect(control.type, false);
        }
    }
    
    updateEffectStates();
}

//==============================================================================
void EffectsPanel::timerCallback()
{
    if (!audioEngine)
        return;

    if (isForInputEffects || !selectedTrackIndices.empty())
    {
        updateEffectStates();
    }
}

//==============================================================================
void EffectsPanel::setSelectedTracks(const std::vector<int>& trackIndices)
{
    selectedTrackIndices = trackIndices;
    updateTrackSelectionLabel();
    loadSelectedTrackEffects();
    updateOverlayVisibility();
}

void EffectsPanel::clearTrackSelection()
{
    selectedTrackIndices.clear();
    updateTrackSelectionLabel();
    updateEffectStates();
    updateOverlayVisibility();
}

void EffectsPanel::updateTrackSelectionLabel()
{
    if (isForInputEffects)
    {
        trackSelectionLabel.setText("Input Effects", juce::dontSendNotification);
    }
    else if (selectedTrackIndices.empty())
    {
        trackSelectionLabel.setText("No tracks selected", juce::dontSendNotification);
    }
    else if (selectedTrackIndices.size() == 1)
    {
        trackSelectionLabel.setText("Track " + juce::String(selectedTrackIndices[0] + 1), 
                                  juce::dontSendNotification);
    }
    else
    {
        trackSelectionLabel.setText(juce::String(selectedTrackIndices.size()) + " tracks selected",
                                  juce::dontSendNotification);
    }
}

bool EffectsPanel::hasSelectedTracks() const
{
    return !selectedTrackIndices.empty();
}

std::vector<int> EffectsPanel::getSelectedTracks() const
{
    return selectedTrackIndices;
}

//==============================================================================
bool EffectsPanel::hasActiveEffects() const
{
    if (!audioEngine)
        return false;
        
    for (const auto& controlPtr : effectControls)
    {
        auto& control = *controlPtr;
        if (isForInputEffects)
        {
            if (audioEngine->isInputEffectEnabled(control.type))
                return true;
        }
        else
        {
            for (int trackIndex : selectedTrackIndices)
            {
                if (audioEngine->isTrackEffectEnabled(trackIndex, control.type))
                    return true;
            }
        }
    }
    
    return false;
}

//==============================================================================
void EffectsPanel::updateEffectStates()
{
    if (!audioEngine)
        return;

    for (auto& controlPtr : effectControls)
    {
        auto& control = *controlPtr;
        updateEffectControl(control);
    }
}

void EffectsPanel::updateEffectControl(EffectControl& control)
{
    if (!audioEngine)
        return;

    if (isForInputEffects)
    {
        bool enabled = audioEngine->isInputEffectEnabled(control.type);
        float value = audioEngine->getInputEffectParameter(control.type, control.parameterIndex);
        
        control.knob.setActive(enabled);
        control.knob.setValue(double(value), juce::dontSendNotification);
    }
    else if (!selectedTrackIndices.empty())
    {
        int trackIndex = selectedTrackIndices[0];
        bool enabled = audioEngine->isTrackEffectEnabled(trackIndex, control.type);
        float value = audioEngine->getTrackEffectParameter(trackIndex, control.type, control.parameterIndex);
        
        control.knob.setActive(enabled);
        control.knob.setValue(double(value), juce::dontSendNotification);
        
        // Check if all selected tracks have the same settings
        bool consistent = true;
        for (size_t i = 1; i < selectedTrackIndices.size(); ++i) {
            int currentTrack = selectedTrackIndices[i];
            bool currentEnabled = audioEngine->isTrackEffectEnabled(currentTrack, control.type);
            float currentValue = audioEngine->getTrackEffectParameter(currentTrack, control.type, control.parameterIndex);
            
            if (currentEnabled != enabled || (enabled && std::abs(currentValue - value) > 0.001f)) {
                consistent = false;
                break;
            }
        }
        
        // If not consistent among selected tracks, show intermediate state
        if (!consistent && selectedTrackIndices.size() > 1) {
            // Could set a different appearance for the knob to indicate mixed state
            // For now, we'll just use the first track's settings
        }
    }
    else {
        // No tracks selected, disable all controls
        control.knob.setActive(false);
    }
}

//==============================================================================
void EffectsPanel::loadSelectedTrackEffects()
{
    if (!audioEngine || selectedTrackIndices.empty())
        return;
        
    // Use the first selected track as reference
    int trackIndex = selectedTrackIndices[0];
    
    for (auto& controlPtr : effectControls)
    {
        auto& control = *controlPtr;
        bool enabled = audioEngine->isTrackEffectEnabled(trackIndex, control.type);
        float value = audioEngine->getTrackEffectParameter(trackIndex, control.type, control.parameterIndex);
        
        control.knob.setActive(enabled);
        control.knob.setValue(double(value), juce::dontSendNotification);
    }
}

//==============================================================================
void EffectsPanel::updateTrackEffectsFromPanel()
{
    if (!audioEngine || selectedTrackIndices.empty())
        return;
        
    for (int trackIndex : selectedTrackIndices)
    {
        for (auto& controlPtr : effectControls)
        {
            auto& control = *controlPtr;
            // Update effect enable state
            bool enabled = control.knob.isActive();
            audioEngine->enableTrackEffect(trackIndex, control.type, enabled);
            
            // Update effect parameters
            float value = static_cast<float>(control.knob.getValue());
            audioEngine->setTrackEffectParameter(trackIndex, control.type,
                                              control.parameterIndex, value);
        }
    }
}

//==============================================================================
bool EffectsPanel::areTracksCompatible() const
{
    if (selectedTrackIndices.empty() || !audioEngine || selectedTrackIndices.size() < 2)
        return true; // Single track is always compatible with itself
        
    // Get settings from first track as reference
    int firstTrack = selectedTrackIndices[0];
    
    for (size_t i = 1; i < selectedTrackIndices.size(); ++i)
    {
        int currentTrack = selectedTrackIndices[i];
        
        // Compare effect states
        for (const auto& controlPtr : effectControls)
        {
            auto& control = *controlPtr;
            bool firstEnabled = audioEngine->isTrackEffectEnabled(firstTrack, control.type);
            bool currentEnabled = audioEngine->isTrackEffectEnabled(currentTrack, control.type);
            
            if (firstEnabled != currentEnabled)
                return false;
                
            // Only compare parameters if both have the effect enabled
            if (firstEnabled) {
                float firstValue = audioEngine->getTrackEffectParameter(firstTrack, control.type, control.parameterIndex);
                float currentValue = audioEngine->getTrackEffectParameter(currentTrack, control.type, control.parameterIndex);
                
                // Allow small tolerance for floating point comparison
                const float epsilon = 0.001f;
                if (std::abs(firstValue - currentValue) > epsilon)
                    return false;
            }
        }
    }
    
    return true;
}

void EffectsPanel::updateSelectedTracksCompatiblity()
{
    // For now we'll call an external function to trigger compatibility updates
    // The LoopTrackComponent will poll this in updateFromAudioEngine
    
    // Broadcast event to all tracks to re-check compatibility
    for (auto* parent = getParentComponent(); parent != nullptr; parent = parent->getParentComponent()) {
        for (int i = 0; i < parent->getNumChildComponents(); ++i) {
            auto* child = parent->getChildComponent(i);
            if (child->getName().contains("LoopTrack")) {
                // This is a workaround until we implement a proper event system
                // Will actually be handled by the timer in LoopTrackComponent
                child->repaint();
            }
        }
    }
}

//==============================================================================
void EffectsPanel::requestTrackCompatibilityRefresh()
{
    // Simplified implementation that doesn't need direct access to all tracks
    // Just notify listeners that compatibility should be refreshed
    
    if (!selectedTrackIndices.empty() && !isForInputEffects) 
    {
        // Call the static method to refresh compatibility of all tracks
        // This handles the multi-track selection case
        LoopTrackComponent::refreshAllTrackCompatiblity();
        
        // Also notify all selected tracks that effect state changed
        for (auto* parent = getParentComponent(); parent != nullptr; parent = parent->getParentComponent()) {
            for (int i = 0; i < parent->getNumChildComponents(); ++i) {
                auto* child = parent->getChildComponent(i);
                if (auto* trackComp = dynamic_cast<LoopTrackComponent*>(child)) {
                    if (std::find(selectedTrackIndices.begin(), selectedTrackIndices.end(), 
                              trackComp->getTrackIndex()) != selectedTrackIndices.end()) {
                        trackComp->onEffectStateChanged();
                    }
                }
            }
        }
    }
}

// Method to update the overlay visibility based on selection state
void EffectsPanel::updateOverlayVisibility()
{
    // Only show the overlay for track effects panel (not input effects)
    // and only when no tracks are selected
    if (!isForInputEffects && selectedTrackIndices.empty()) {
        overlayComponent->setVisible(true);
        overlayComponent->toFront(false);
    } else {
        overlayComponent->setVisible(false);
    }
}