/*
  ==============================================================================

    EffectsPanel.cpp
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Implementation of the effects panel

  ==============================================================================
*/

#include "EffectsPanel.h"

//==============================================================================
EffectsPanel::EffectsPanel(const juce::String& title, bool isInputEffects)
    : panelTitle(title),
      isForInputEffects(isInputEffects),
      audioEngine(nullptr)
{
    // Create effect buttons
    auto addEffectButton = [this](const juce::String& name, EffectType type)
    {
        EffectButton effectButton;
        effectButton.button = std::make_unique<juce::TextButton>(name);
        effectButton.button->setClickingTogglesState(true);
        effectButton.button->setColour(juce::TextButton::buttonOnColourId, juce::Colours::orange);
        effectButton.button->addListener(this);
        effectButton.effectType = type;
        addAndMakeVisible(effectButton.button.get());
        effectButtons.push_back(std::move(effectButton));
    };
    
    // Add all effect buttons
    addEffectButton("REVERB", EffectType::Reverb);
    addEffectButton("DELAY", EffectType::Delay);
    addEffectButton("PITCH", EffectType::PitchShift);
    addEffectButton("FILTER", EffectType::Filter);
    addEffectButton("DIST", EffectType::Distortion);
    addEffectButton("CHORUS", EffectType::Chorus);
}

EffectsPanel::~EffectsPanel()
{
}

//==============================================================================
void EffectsPanel::paint(juce::Graphics& g)
{
    // Draw panel background
    g.fillAll(juce::Colour(60, 60, 60));
    g.setColour(juce::Colours::grey);
    g.drawRect(getLocalBounds(), 1);
    
    // Draw panel title
    g.setColour(juce::Colours::white);
    g.setFont(14.0f);
    g.drawText(panelTitle, getLocalBounds().reduced(5, 0),
               juce::Justification::centredTop, true);
}

void EffectsPanel::resized()
{
    // Calculate button width based on available space
    const int margin = 5;
    int totalWidth = getWidth() - 2 * margin;
    int numButtons = effectButtons.size();
    
    if (numButtons == 0)
        return;
        
    int buttonWidth = totalWidth / numButtons;
    
    // Position buttons in a row
    int x = margin;
    int y = 25; // Leave space for title
    int height = getHeight() - y - margin;
    
    for (auto& effectButton : effectButtons)
    {
        effectButton.button->setBounds(x, y, buttonWidth - 2, height);
        x += buttonWidth;
    }
}

//==============================================================================
void EffectsPanel::buttonClicked(juce::Button* button)
{
    if (audioEngine == nullptr)
        return;
        
    // Find which effect button was clicked
    for (auto& effectButton : effectButtons)
    {
        if (effectButton.button.get() == button)
        {
            EffectType effectType = effectButton.effectType;
            bool enabled = button->getToggleState();
            
            // Toggle the effect in the audio engine
            if (isForInputEffects)
                audioEngine->enableInputEffect(effectType, enabled);
            else
                audioEngine->enableTrackEffect(effectType, enabled);
                
            // If the button is enabled, show a dialog for effect parameters
            if (enabled)
                showEffectParametersDialog(effectType);
                
            break;
        }
    }
}

//==============================================================================
void EffectsPanel::connectToAudioEngine(AudioEngine* engine)
{
    audioEngine = engine;
    updateEffectStates();
}

void EffectsPanel::updateEffectStates()
{
    if (audioEngine == nullptr)
        return;
        
    // Update all button toggle states from the audio engine
    for (auto& effectButton : effectButtons)
    {
        bool isEnabled = false;
        
        if (isForInputEffects)
            isEnabled = audioEngine->isInputEffectEnabled(effectButton.effectType);
        else
            isEnabled = audioEngine->isTrackEffectEnabled(effectButton.effectType);
            
        effectButton.button->setToggleState(isEnabled, juce::dontSendNotification);
    }
}

//==============================================================================
void EffectsPanel::showEffectParametersDialog(EffectType effectType)
{
    // Create dialog window with options for this effect
    juce::DialogWindow::LaunchOptions options;
    juce::String effectName;
    
    // Get effect name
    switch (effectType)
    {
        case EffectType::Reverb:
            effectName = "Reverb";
            break;
        case EffectType::Delay:
            effectName = "Delay";
            break;
        case EffectType::PitchShift:
            effectName = "Pitch Shift";
            break;
        case EffectType::Filter:
            effectName = "Filter";
            break;
        case EffectType::Distortion:
            effectName = "Distortion";
            break;
        case EffectType::Chorus:
            effectName = "Chorus";
            break;
        default:
            effectName = "Effect";
            break;
    }
    
    options.dialogTitle = effectName + " Parameters";
    
    // Create content component for the dialog
    auto content = std::make_unique<juce::Component>();
    
    // Add appropriate controls based on effect type
    std::vector<std::unique_ptr<juce::Slider>> sliders;
    std::vector<std::unique_ptr<juce::Label>> labels;
    std::vector<std::unique_ptr<juce::ComboBox>> comboBoxes;
    
    int yPos = 20;
    const int sliderHeight = 24;
    const int controlSpacing = 40;
    
    auto addSlider = [&](const juce::String& name, int paramIndex, float minValue, float maxValue, float defaultValue, const juce::String& suffix = "")
    {
        auto slider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
        auto label = std::make_unique<juce::Label>("", name + ":");
        
        slider->setRange(minValue, maxValue);
        
        // Get current value from audio engine if available
        if (audioEngine != nullptr)
        {
            float value = isForInputEffects ? 
                audioEngine->getInputEffectParameter(effectType, paramIndex) :
                audioEngine->getTrackEffectParameter(effectType, paramIndex);
                
            slider->setValue(value, juce::dontSendNotification);
        }
        else
        {
            slider->setValue(defaultValue, juce::dontSendNotification);
        }
        
        if (suffix.isNotEmpty())
            slider->setTextValueSuffix(" " + suffix);
            
        slider->setBounds(120, yPos, 160, sliderHeight);
        label->attachToComponent(slider.get(), true);
        
        content->addAndMakeVisible(slider.get());
        content->addAndMakeVisible(label.get());
        
        // Set callback to update parameter when slider changes
        if (audioEngine != nullptr)
        {
            slider->onValueChange = [this, effectType, paramIndex, slider = slider.get()]
            {
                if (isForInputEffects)
                    audioEngine->setEffectParameter(effectType, true, paramIndex, static_cast<float>(slider->getValue()));
                else
                    audioEngine->setEffectParameter(effectType, false, paramIndex, static_cast<float>(slider->getValue()));
            };
        }
        
        sliders.push_back(std::move(slider));
        labels.push_back(std::move(label));
        
        yPos += controlSpacing;
    };
    
    auto addComboBox = [&](const juce::String& name, int paramIndex, const std::vector<juce::String>& options, int defaultOption)
    {
        auto comboBox = std::make_unique<juce::ComboBox>();
        auto label = std::make_unique<juce::Label>("", name + ":");
        
        // Add options
        for (int i = 0; i < options.size(); ++i)
            comboBox->addItem(options[i], i + 1);
            
        // Get current value from audio engine if available
        if (audioEngine != nullptr)
        {
            int value = static_cast<int>(isForInputEffects ?
                audioEngine->getInputEffectParameter(effectType, paramIndex) :
                audioEngine->getTrackEffectParameter(effectType, paramIndex));
                
            comboBox->setSelectedItemIndex(value, juce::dontSendNotification);
        }
        else
        {
            comboBox->setSelectedItemIndex(defaultOption, juce::dontSendNotification);
        }
        
        comboBox->setBounds(120, yPos, 160, sliderHeight);
        label->attachToComponent(comboBox.get(), true);
        
        content->addAndMakeVisible(comboBox.get());
        content->addAndMakeVisible(label.get());
        
        // Set callback to update parameter when comboBox changes
        if (audioEngine != nullptr)
        {
            comboBox->onChange = [this, effectType, paramIndex, comboBox = comboBox.get()]
            {
                if (isForInputEffects)
                    audioEngine->setEffectParameter(effectType, true, paramIndex, static_cast<float>(comboBox->getSelectedItemIndex()));
                else
                    audioEngine->setEffectParameter(effectType, false, paramIndex, static_cast<float>(comboBox->getSelectedItemIndex()));
            };
        }
        
        comboBoxes.push_back(std::move(comboBox));
        labels.push_back(std::move(label));
        
        yPos += controlSpacing;
    };
    
    // Add appropriate controls based on effect type
    switch (effectType)
    {
        case EffectType::Reverb:
            addSlider("Room Size", 0, 0.0f, 1.0f, 0.5f);
            addSlider("Damping", 1, 0.0f, 1.0f, 0.5f);
            addSlider("Wet Level", 2, 0.0f, 1.0f, 0.33f);
            addSlider("Dry Level", 3, 0.0f, 1.0f, 0.7f);
            addSlider("Width", 4, 0.0f, 1.0f, 1.0f);
            break;
            
        case EffectType::Delay:
            addSlider("Delay Time", 0, 0.01f, 2.0f, 0.5f, "s");
            addSlider("Feedback", 1, 0.0f, 0.95f, 0.4f);
            addSlider("Mix", 2, 0.0f, 1.0f, 0.5f);
            break;
            
        case EffectType::PitchShift:
            addSlider("Semitones", 0, -12.0f, 12.0f, 0.0f);
            break;
            
        case EffectType::Filter:
            addSlider("Frequency", 0, 20.0f, 20000.0f, 1000.0f, "Hz");
            addSlider("Resonance", 1, 0.1f, 8.0f, 0.7f);
            addComboBox("Type", 2, {"Low-pass", "High-pass", "Band-pass"}, 0);
            break;
            
        case EffectType::Distortion:
            addSlider("Drive", 0, 0.0f, 1.0f, 0.5f);
            addSlider("Mix", 1, 0.0f, 1.0f, 0.5f);
            break;
            
        case EffectType::Chorus:
            addSlider("Rate", 0, 0.1f, 10.0f, 1.0f, "Hz");
            addSlider("Depth", 1, 0.0f, 1.0f, 0.25f);
            addSlider("Centre Delay", 2, 1.0f, 100.0f, 7.0f, "ms");
            addSlider("Feedback", 3, 0.0f, 0.9f, 0.0f);
            addSlider("Mix", 4, 0.0f, 1.0f, 0.5f);
            break;
    }
    
    // Set content size based on number of parameters
    content->setSize(300, yPos + 20);

    // Configure the dialog options
    options.content.setOwned(content.release());
    // options.dialogTitle = "Your Dialog Title";
    // options.dialogBackgroundColour = juce::Colours::white;
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = false;

    // Launch the dialog asynchronously
    options.launchAsync();
}