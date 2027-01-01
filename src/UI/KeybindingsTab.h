#pragma once

#include <JuceHeader.h>
#include "../KeybindingManager.h"
#include "../SettingsManager.h"

/**
 * Settings tab for customizing keyboard shortcuts
 */
class KeybindingsTab : public juce::Component,
                       public juce::Slider::Listener
{
public:
    KeybindingsTab(KeybindingManager& manager, SettingsManager& settings);
    ~KeybindingsTab() override;
    
    void paint(juce::Graphics& g) override;
    void resized() override;

    void triggerResetButtonClick() { resetButton.triggerClick(); }
    
    // Implement Slider::Listener
    void sliderValueChanged(juce::Slider* slider) override;
    void sliderDragEnded(juce::Slider* slider) override;
    
private:
    KeybindingManager& keybindingManager;
    SettingsManager& settingsManager;
    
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