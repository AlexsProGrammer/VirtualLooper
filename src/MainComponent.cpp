#include "MainComponent.h"

MainComponent::MainComponent()
{
    setSize (1200, 500); // Adjust size as needed

    // --- Top Section ---
    inputFxKnob.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    inputFxKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    inputFxKnob.setRange(0.0, 1.0, 0.01);
    inputFxKnob.setValue(0.5);
    addAndMakeVisible (inputFxKnob);
    inputFxLabel.setText ("INPUT FX", juce::dontSendNotification);
    inputFxLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (inputFxLabel);

    inputEditButton.setButtonText ("EDIT");
    addAndMakeVisible (inputEditButton);
    inputEditLabel.setText ("(FX BANK: HOLD)", juce::dontSendNotification);
    inputEditLabel.setJustificationType (juce::Justification::centred);
    inputEditLabel.setFont (juce::Font(juce::Font::getDefaultSansSerifFontName(), 10.0f, juce::Font::plain));
    addAndMakeVisible (inputEditLabel);

    inputVolumeKnob.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    inputVolumeKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    inputVolumeKnob.setRange(0.0, 1.0, 0.01);
    inputVolumeKnob.setValue(0.7);
    addAndMakeVisible (inputVolumeKnob);
    inputVolumeLabel.setText ("INPUT VOLUME", juce::dontSendNotification);
    inputVolumeLabel.setJustificationType (juce::Justification::centred);
    inputVolumeLabel.setFont (juce::Font(juce::Font::getDefaultSansSerifFontName(), 10.0f, juce::Font::plain));
    addAndMakeVisible (inputVolumeLabel);

    displayBox.setMultiLine (true);
    displayBox.setReadOnly (true);
    displayBox.setColour (juce::TextEditor::backgroundColourId, juce::Colour::fromFloatRGBA(0.1f, 0.1f, 0.3f, 1.0f));
    displayBox.setColour (juce::TextEditor::textColourId, juce::Colours::white);
    displayBox.setText ("Memory01\nEffect Settings");
    displayBox.setFont (juce::Font(juce::Font::getDefaultSansSerifFontName(), 14.0f, juce::Font::plain));
    displayBox.setJustification (juce::Justification::centred);
    addAndMakeVisible (displayBox);

    menuButtonLeft1.setButtonText ("MENU");
    addAndMakeVisible (menuButtonLeft1);
    menuButtonLeft2.setButtonText ("LOOP");
    addAndMakeVisible (menuButtonLeft2);

    enterButton.setButtonText ("ENTER");
    addAndMakeVisible (enterButton);
    exitButton.setButtonText ("EXIT");
    addAndMakeVisible (exitButton);

    valueKnob.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    valueKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    valueKnob.setRange(0.0, 1.0, 0.01);
    valueKnob.setValue(0.5);
    addAndMakeVisible (valueKnob);

    outputLevelKnob.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    outputLevelKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    outputLevelKnob.setRange(0.0, 1.0, 0.01);
    outputLevelKnob.setValue(0.8);
    addAndMakeVisible (outputLevelKnob);
    outputLevelLabel.setText ("OUTPUT\nLEVEL", juce::dontSendNotification);
    outputLevelLabel.setJustificationType (juce::Justification::centred);
    outputLevelLabel.setFont (juce::Font(juce::Font::getDefaultSansSerifFontName(), 10.0f, juce::Font::plain));
    addAndMakeVisible (outputLevelLabel);

    trackFxKnob.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    trackFxKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    trackFxKnob.setRange(0.0, 1.0, 0.01);
    trackFxKnob.setValue(0.5);
    addAndMakeVisible (trackFxKnob);
    trackFxLabel.setText ("TRACK FX", juce::dontSendNotification);
    trackFxLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (trackFxLabel);

    trackEditButton.setButtonText ("EDIT");
    addAndMakeVisible (trackEditButton);
    trackEditLabel.setText ("(FX BANK: HOLD)", juce::dontSendNotification);
    trackEditLabel.setJustificationType (juce::Justification::centred);
    trackEditLabel.setFont (juce::Font(juce::Font::getDefaultSansSerifFontName(), 10.0f, juce::Font::plain));
    addAndMakeVisible (trackEditLabel);

    // --- Middle Section ---
    inputFxButtonA.setButtonText ("A");
    addAndMakeVisible (inputFxButtonA);
    inputFxButtonB.setButtonText ("B");
    addAndMakeVisible (inputFxButtonB);
    inputFxButtonC.setButtonText ("C");
    addAndMakeVisible (inputFxButtonC);
    inputFxButtonD.setButtonText ("D");
    addAndMakeVisible (inputFxButtonD);

    allStartStopButton.setButtonText ("ALL\nSTART/STOP");
    addAndMakeVisible (allStartStopButton);
    undoRedoButton.setButtonText ("UNDO/\nREDO");
    addAndMakeVisible (undoRedoButton);

    menuKnob1.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    menuKnob1.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    menuKnob1.setRange(0.0, 1.0, 0.01);
    menuKnob1.setValue(0.5);
    addAndMakeVisible (menuKnob1);
    menuKnob2.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    menuKnob2.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    menuKnob2.setRange(0.0, 1.0, 0.01);
    menuKnob2.setValue(0.5);
    addAndMakeVisible (menuKnob2);
    menuKnob3.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    menuKnob3.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    menuKnob3.setRange(0.0, 1.0, 0.01);
    menuKnob3.setValue(0.5);
    addAndMakeVisible (menuKnob3);
    menuKnob4.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    menuKnob4.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    menuKnob4.setRange(0.0, 1.0, 0.01);
    menuKnob4.setValue(0.5);
    addAndMakeVisible (menuKnob4);

    tapTempoButton.setButtonText ("TAP\nTEMPO");
    addAndMakeVisible (tapTempoButton);
    startStopButton.setButtonText ("START/\nSTOP");
    addAndMakeVisible (startStopButton);

    trackFxButtonA.setButtonText ("A");
    addAndMakeVisible (trackFxButtonA);
    trackFxButtonB.setButtonText ("B");
    addAndMakeVisible (trackFxButtonB);
    trackFxButtonC.setButtonText ("C");
    addAndMakeVisible (trackFxButtonC);
    trackFxButtonD.setButtonText ("D");
    addAndMakeVisible (trackFxButtonD);
}

MainComponent::~MainComponent()
{
}

void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));
    g.setColour (juce::Colours::white);
    //g.setFont (15.0f);
    //g.drawFittedText ("Hello MainComponent!", getLocalBounds(), juce::Justification::centred, 1);
}

void MainComponent::resized()
{
    int topSectionHeight = 150;
    int middleSectionHeight = 150;
    int margin = 10;
    int knobSizeLarge = 100;
    int knobSizeSmall = 50;
    int buttonSizeSmall = 40;
    int buttonSizeMediumWidth = 80;
    int buttonSizeMediumHeight = 40;
    int displayWidth = 200;
    int displayHeight = 80;

    // --- Top Section Layout ---
    juce::Rectangle<int> totalArea = getLocalBounds();
    juce::Rectangle<int> topSectionBounds = totalArea.removeFromTop(topSectionHeight).reduced(margin);
    
    // Left side components
    inputFxKnob.setBounds(topSectionBounds.removeFromLeft(knobSizeLarge));
    // Move label closer to the knob
    inputFxLabel.setBounds(inputFxKnob.getX(), inputFxKnob.getBottom() - 20, inputFxKnob.getWidth(), 20);

    juce::Rectangle<int> inputAreaRight = topSectionBounds.removeFromLeft(buttonSizeSmall + knobSizeSmall + margin);
    inputEditButton.setBounds(inputAreaRight.removeFromTop(buttonSizeSmall).reduced(0, 5));
    inputEditLabel.setBounds(inputEditButton.getX(), inputEditButton.getBottom(), inputEditButton.getWidth(), 15);
    inputVolumeKnob.setBounds(inputAreaRight.reduced(0, 20));
    inputVolumeLabel.setBounds(inputVolumeKnob.getX(), inputVolumeKnob.getBottom(), inputVolumeKnob.getWidth(), 15);

    // Right side components
    juce::Rectangle<int> rightArea = topSectionBounds.removeFromRight(knobSizeLarge + buttonSizeSmall + knobSizeSmall + margin * 2);
    
    // Swap output and track FX positions to match the input side layout
    trackFxKnob.setBounds(rightArea.removeFromRight(knobSizeLarge));
    // Move label closer to the knob
    trackFxLabel.setBounds(trackFxKnob.getX(), trackFxKnob.getBottom() - 20, trackFxKnob.getWidth(), 20);

    juce::Rectangle<int> trackAreaLeft = rightArea.removeFromRight(buttonSizeSmall + knobSizeSmall + margin);
    trackEditButton.setBounds(trackAreaLeft.removeFromTop(buttonSizeSmall).reduced(0, 5));
    trackEditLabel.setBounds(trackEditButton.getX(), trackEditButton.getBottom(), trackEditButton.getWidth(), 15);
    outputLevelKnob.setBounds(trackAreaLeft.reduced(0, 20));
    outputLevelLabel.setBounds(outputLevelKnob.getX(), outputLevelKnob.getBottom(), outputLevelKnob.getWidth(), 15);

    // Center components
    int centerX = getWidth() / 2;
    
    // Display area in the center
    displayBox.setBounds(centerX - displayWidth / 2, 
                         topSectionBounds.getCentreY() - displayHeight / 2 - 20,
                         displayWidth, displayHeight);
    
    // Buttons around the display
    int button_spacing = 10;
    menuButtonLeft1.setBounds(displayBox.getX() - buttonSizeSmall - margin, 
                             displayBox.getY() + button_spacing + 4, buttonSizeSmall, buttonSizeSmall / 2);
    menuButtonLeft2.setBounds(displayBox.getX() - buttonSizeSmall - margin, 
                             menuButtonLeft1.getBottom() + button_spacing, buttonSizeSmall, buttonSizeSmall / 2);

    enterButton.setBounds(displayBox.getRight() + margin, 
                         displayBox.getY() + button_spacing + 4, buttonSizeSmall, buttonSizeSmall / 2);
    exitButton.setBounds(displayBox.getRight() + margin, 
                        enterButton.getBottom() + button_spacing, buttonSizeSmall, buttonSizeSmall / 2);
    valueKnob.setBounds(enterButton.getRight() + margin, 
                       displayBox.getY() + button_spacing, knobSizeSmall, displayHeight);

    // --- Middle Section Layout ---
    juce::Rectangle<int> middleSectionBounds = totalArea.removeFromTop(middleSectionHeight).reduced(margin);

    int buttonRowY = middleSectionBounds.getY();
    int knobRowY = buttonRowY + margin - 60;

    // Left side buttons - A B C D
    inputFxButtonA.setBounds(middleSectionBounds.getX(), buttonRowY, buttonSizeSmall, buttonSizeSmall);
    inputFxButtonB.setBounds(inputFxButtonA.getRight() + margin, buttonRowY, buttonSizeSmall, buttonSizeSmall);
    inputFxButtonC.setBounds(inputFxButtonB.getRight() + margin, buttonRowY, buttonSizeSmall, buttonSizeSmall);
    inputFxButtonD.setBounds(inputFxButtonC.getRight() + margin, buttonRowY, buttonSizeSmall, buttonSizeSmall);

    // Position buttons after input A B C D buttons with increased spacing
    allStartStopButton.setBounds(inputFxButtonD.getRight() + margin * 3, 
                               buttonRowY, buttonSizeMediumWidth, buttonSizeMediumHeight);
    undoRedoButton.setBounds(allStartStopButton.getRight() + margin, 
                           buttonRowY, buttonSizeMediumWidth, buttonSizeMediumHeight);

    // Calculate a fixed area for track buttons on the right
    int totalTrackWidth = (buttonSizeSmall * 4) + (margin * 3); // A/B/C/D
    int trackButtonsStartX = middleSectionBounds.getRight() - totalTrackWidth;

    // Calculate a block for the two tempo buttons to the left of the track buttons
    int tempoBlockWidth = (buttonSizeMediumWidth * 2) + margin;
    int tempoBlockStartX = trackButtonsStartX - margin * 3 - tempoBlockWidth;

    startStopButton.setBounds(
        tempoBlockStartX, 
        buttonRowY, 
        buttonSizeMediumWidth, 
        buttonSizeMediumHeight);

    tapTempoButton.setBounds(
        startStopButton.getRight() + margin, 
        buttonRowY, 
        buttonSizeMediumWidth, 
        buttonSizeMediumHeight);

    // Now place track A/B/C/D to the right
    trackFxButtonA.setBounds(trackButtonsStartX, buttonRowY, buttonSizeSmall, buttonSizeSmall);
    trackFxButtonB.setBounds(trackFxButtonA.getRight() + margin, buttonRowY, buttonSizeSmall, buttonSizeSmall);
    trackFxButtonC.setBounds(trackFxButtonB.getRight() + margin, buttonRowY, buttonSizeSmall, buttonSizeSmall);
    trackFxButtonD.setBounds(trackFxButtonC.getRight() + margin, buttonRowY, buttonSizeSmall, buttonSizeSmall);
    
    // Position knobs with proper spacing in the middle
    int knobSpacing = 60;  // adjust as needed
    
    // Calculate positions based on knob centers rather than left edges
    menuKnob1.setBounds(centerX - knobSpacing * 1.5 - knobSizeSmall/2, knobRowY, knobSizeSmall, knobSizeSmall);
    menuKnob2.setBounds(centerX - knobSpacing * 0.5 - knobSizeSmall/2, knobRowY, knobSizeSmall, knobSizeSmall);
    menuKnob3.setBounds(centerX + knobSpacing * 0.5 - knobSizeSmall/2, knobRowY, knobSizeSmall, knobSizeSmall);
    menuKnob4.setBounds(centerX + knobSpacing * 1.5 - knobSizeSmall/2, knobRowY, knobSizeSmall, knobSizeSmall);
}

juce::Component* createMainContentComponent()
{
    return new MainComponent();
}