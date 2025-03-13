#pragma once
#include <JuceHeader.h>

class MainComponent  : public juce::Component
{
public:
    MainComponent();
    ~MainComponent() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    // --- Top Section Components ---
    juce::Slider inputFxKnob;
    juce::Label inputFxLabel;
    juce::TextButton inputEditButton;
    juce::Label inputEditLabel;
    juce::Slider inputVolumeKnob;
    juce::Label inputVolumeLabel;

    juce::TextEditor displayBox;
    juce::TextButton menuButtonLeft1;
    juce::TextButton menuButtonLeft2;
    juce::TextButton enterButton;
    juce::TextButton exitButton;
    juce::Slider valueKnob;

    juce::Slider outputLevelKnob;
    juce::Label outputLevelLabel;
    juce::Slider trackFxKnob;
    juce::Label trackFxLabel;
    juce::TextButton trackEditButton;
    juce::Label trackEditLabel;

    // --- Middle Section Components ---
    juce::TextButton inputFxButtonA;
    juce::TextButton inputFxButtonB;
    juce::TextButton inputFxButtonC;
    juce::TextButton inputFxButtonD;

    juce::TextButton allStartStopButton;
    juce::TextButton undoRedoButton;

    juce::Slider menuKnob1;
    juce::Slider menuKnob2;
    juce::Slider menuKnob3;
    juce::Slider menuKnob4;

    juce::TextButton tapTempoButton;
    juce::TextButton startStopButton;

    juce::TextButton trackFxButtonA;
    juce::TextButton trackFxButtonB;
    juce::TextButton trackFxButtonC;
    juce::TextButton trackFxButtonD;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};

// (This function is called by the app startup code to create our main component)
juce::Component* createMainContentComponent();