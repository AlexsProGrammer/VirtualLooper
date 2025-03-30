#pragma once

#include <JuceHeader.h>
#include "../KeybindingManager.h"

/**
 * Settings tab for customizing keyboard shortcuts
 */
class KeybindingsTab : public juce::Component
{
public:
    KeybindingsTab(KeybindingManager& manager);
    ~KeybindingsTab() override;
    
    void paint(juce::Graphics& g) override;
    void resized() override;

    void triggerResetButtonClick() { resetButton.triggerClick(); }
    
private:
    KeybindingManager& keybindingManager;
    
    // JUCE's built-in component for editing key mappings
    std::unique_ptr<juce::KeyMappingEditorComponent> keyMappingEditor;
    
    // Hold time settings
    juce::Label holdTimeLabel;
    juce::Slider holdTimeSlider;
    
    // Reset button
    juce::TextButton resetButton;
    
    // Helper method to show reset confirmation dialog
    void showResetConfirmation();
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KeybindingsTab)
};