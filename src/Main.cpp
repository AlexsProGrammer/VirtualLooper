/*
  ==============================================================================

    Main.cpp
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Application entry point for the JUCE Loop Station application

  ==============================================================================
*/

#include <JuceHeader.h>
#include "MainComponent.h"

//==============================================================================
class JUCELoopStationApplication  : public juce::JUCEApplication
{
public:
    //==============================================================================
    JUCELoopStationApplication() {}

    const juce::String getApplicationName() override       { return "JUCE_LoopStation"; }
    const juce::String getApplicationVersion() override    { return "0.0.1"; }
    bool moreThanOneInstanceAllowed() override             { return false; }

    //==============================================================================
    void initialise (const juce::String& commandLine) override
    {
        (void)commandLine; // Silence unreferenced parameter warning
        // Initialize the main window with our content component
        mainWindow.reset (new MainWindow (getApplicationName()));
    }

    void shutdown() override
    {
        // Clean up resources
        mainWindow = nullptr;
    }

    //==============================================================================
    void systemRequestedQuit() override
    {
        quit();
    }

    void anotherInstanceStarted (const juce::String& commandLine) override
    {
        (void)commandLine; // Silence unreferenced parameter warning
        // When another instance of the app is launched while this one is running,
        // bring this instance to the front
        mainWindow->toFront(true);
    }

    //==============================================================================
    class MainWindow    : public juce::DocumentWindow
    {
    public:
        MainWindow (juce::String name)
            : DocumentWindow (name,
                              juce::Colours::darkgrey,
                              DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new MainComponent(), true);
            
            // Set the window to be resizable with this method instead
            setResizable(true, true);  // First param: resizable, Second param: useBottomRightCornerResizer
    
            // Set minimum size constraints to prevent UI elements from overlapping
            setResizeLimits(870, 620, 10000, 10000);  // min width, min height, max width, max height
    
            // Position and size the window appropriately
            centreWithSize (900, 700);

            setVisible (true);
        }

        void closeButtonPressed() override
        {
            // Triggered when the user presses the close button
            JUCEApplication::getInstance()->systemRequestedQuit();
        }

    private:
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
    };

private:
    std::unique_ptr<MainWindow> mainWindow;
};

//==============================================================================
// This macro generates the main() function for the application
START_JUCE_APPLICATION (JUCELoopStationApplication)