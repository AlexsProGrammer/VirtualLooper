#include "KeybindingsTab.h"

KeybindingsTab::KeybindingsTab(KeybindingManager& manager)
    : keybindingManager(manager)
{
    // Use the correct KeyMappingEditorComponent constructor for JUCE 8.0
    // It now takes a KeyPressMappingSet pointer (not reference) and a boolean
    keyMappingEditor.reset(new juce::KeyMappingEditorComponent(
        *keybindingManager.getCommandManager().getKeyMappings(),
        true));
    addAndMakeVisible(keyMappingEditor.get());
    
    // Use the correct Font constructor with FontOptions
    juce::Font font;
    holdTimeLabel.setFont(font.withHeight(16.0f));
    holdTimeLabel.setText("Hold Time (seconds):", juce::dontSendNotification);
    addAndMakeVisible(holdTimeLabel);
    
    holdTimeSlider.setRange(0.1, 2.0, 0.1);
    holdTimeSlider.setValue(keybindingManager.getHoldTimeSeconds());
    holdTimeSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 20);
    holdTimeSlider.onValueChange = [this] {
        keybindingManager.setHoldTimeSeconds(holdTimeSlider.getValue());
    };
    addAndMakeVisible(holdTimeSlider);

    // Add reset button
    resetButton.setButtonText("Reset to Default");
    resetButton.setColour(juce::TextButton::buttonColourId, juce::Colours::darkred);
    resetButton.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    resetButton.onClick = [this] {
        showResetConfirmation();
    };
    addAndMakeVisible(resetButton);
}

KeybindingsTab::~KeybindingsTab()
{
}

void KeybindingsTab::paint(juce::Graphics& g)
{
    g.fillAll(getLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId));
}

void KeybindingsTab::resized()
{
    auto bounds = getLocalBounds().reduced(10);
    
    // Position reset button at top right
    int buttonWidth = 120;
    int buttonHeight = 30;
    resetButton.setBounds(bounds.getRight() - buttonWidth, bounds.getY(), buttonWidth, buttonHeight);
    
    // Position hold time controls at the top left
    auto holdTimeArea = bounds.removeFromTop(30);
    holdTimeLabel.setBounds(holdTimeArea.removeFromLeft(150));
    holdTimeSlider.setBounds(holdTimeArea.withWidth(150));
    
    bounds.removeFromTop(10); // Add spacing
    
    // Position key mapping editor to fill the rest
    keyMappingEditor->setBounds(bounds);
}

void KeybindingsTab::showResetConfirmation()
{
    juce::AlertWindow::showOkCancelBox(
        juce::AlertWindow::QuestionIcon,
        "Reset Keybindings",
        "Are you sure you want to reset all keybindings to their default values?",
        "Reset",
        "Cancel",
        this,
        juce::ModalCallbackFunction::create([this](int result) {
            if (result == 1) { // User clicked "Reset"
                keybindingManager.resetToDefaults();
                // Use the correct constructor here too
                keyMappingEditor.reset(new juce::KeyMappingEditorComponent(
                    *keybindingManager.getCommandManager().getKeyMappings(),
                    true));
                addAndMakeVisible(keyMappingEditor.get());
                resized();
            }
        })
    );
}