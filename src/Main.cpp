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
            
            #if JUCE_IOS || JUCE_ANDROID
                // For mobile devices, use full screen in landscape orientation
                setFullScreen(true);
                
                // Enable landscape orientations
                juce::Desktop& desktop = juce::Desktop::getInstance();
                desktop.setOrientationsEnabled(juce::Desktop::DisplayOrientation::rotatedClockwise | 
                                              juce::Desktop::DisplayOrientation::rotatedAntiClockwise);
                
                // Create content first
                auto* mainComp = new MainComponent();
                setContentOwned(mainComp, true);
                
                // Apply initial size - IMPORTANT: delay to let system adjust to landscape
                juce::MessageManager::callAsync([this]() {
                    // Ensure we size properly after orientation has been applied
                    const auto& displays = juce::Desktop::getInstance().getDisplays();
                    const auto& display = displays.getMainDisplay();
                    auto bounds = display.userArea;
                    
                    // For iOS/Android in landscape, ensure width > height
                    int newWidth = bounds.getWidth();
                    int newHeight = bounds.getHeight();
                    
                    // Force landscape dimensions (width should be larger than height)
                    if (newWidth < newHeight) {
                        std::swap(newWidth, newHeight);
                    }
                    
                    setSize(newWidth, newHeight);
                    
                    // Ensure content component fills the window
                    if (auto* content = getContentComponent()) {
                        content->setBounds(getLocalBounds());
                        content->repaint();
                    }
                });
                
                // Remove title bar and borders on mobile for full-screen appearance
                setTitleBarHeight(0);
                setResizable(false, false);
            #else
                // Desktop behavior remains the same
                setContentOwned (new MainComponent(), true);
                setResizable(true, true);
                setResizeLimits(870, 620, 10000, 10000);
                centreWithSize (900, 700);
            #endif

            setVisible (true);
        }

        void closeButtonPressed() override
        {
            // Triggered when the user presses the close button
            JUCEApplication::getInstance()->systemRequestedQuit();
        }

        #if JUCE_IOS || JUCE_ANDROID
        // Handle orientation changes for mobile devices
        void parentSizeChanged() override
        {
            // Handle orientation changes - make sure we fill the screen
            const auto& displays = juce::Desktop::getInstance().getDisplays();
            const auto& display = displays.getMainDisplay();
            
            // Get the proper screen bounds and ensure landscape orientation
            auto screenBounds = display.userArea;
            int screenWidth = screenBounds.getWidth();
            int screenHeight = screenBounds.getHeight();
            
            // Force landscape mode - width should be greater than height
            if (screenWidth < screenHeight) {
                std::swap(screenWidth, screenHeight);
            }
            
            // Update our size to match the screen size in landscape
            setSize(screenWidth, screenHeight);
            
            // Ensure content fills our bounds exactly
            if (auto* content = getContentComponent()) {
                content->setBounds(0, 0, getWidth(), getHeight());
                content->repaint(); // Force a repaint to update the display
            }
        }
        
        void resized() override
        {
            // Ensure content always fills our entire area
            if (auto* content = getContentComponent()) {
                content->setBounds(getLocalBounds());
            }
                
            // Call the parent's resized method
            DocumentWindow::resized();
        }
        #endif

    private:
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
    };

private:
    std::unique_ptr<MainWindow> mainWindow;
};

//==============================================================================
// This macro generates the main() function for the application
START_JUCE_APPLICATION (JUCELoopStationApplication)