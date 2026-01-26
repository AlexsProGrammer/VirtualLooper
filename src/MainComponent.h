#pragma once

#include <JuceHeader.h>
#include "AudioEngine.h"
#include "SettingsManager.h"
#include "UI/LoopTrackComponent.h"
#include "UI/AdvancedAudioVisualizerComponent.h"
#include "UI/MenuStateManager.h"
#include "UI/SettingsWindow.h"
#include "UI/HeaderComponent.h"
#include "KeybindingManager.h"
#include "utils/ShortHoldKeyDetector.h"

// Custom LookAndFeel class to support theme changes
class LoopStationLookAndFeel : public juce::LookAndFeel_V4
{
public:
    LoopStationLookAndFeel(const SettingsManager& settingsManagerToUse) 
        : settingsManager(settingsManagerToUse)
    {
        updateTheme();
    }
    
    void updateTheme()
    {
        // Choose light or dark color scheme
        setColourScheme(settingsManager.isDarkModeEnabled() ? getDarkColourScheme() : getLightColourScheme());
        
        // Apply custom colors from settings
        auto primaryColor = settingsManager.getPrimaryColour();
        auto secondaryColor = settingsManager.getSecondaryColour();
        
        // Set custom colors for various components
        setColour(juce::Slider::thumbColourId, primaryColor);
        setColour(juce::Slider::rotarySliderFillColourId, primaryColor);
        setColour(juce::TextButton::buttonColourId, primaryColor);
        setColour(juce::ToggleButton::tickColourId, primaryColor);
        setColour(juce::ToggleButton::tickDisabledColourId, primaryColor.withAlpha(0.5f));
        
        // Set accent colors
        setColour(juce::TextEditor::focusedOutlineColourId, secondaryColor);
        setColour(juce::ComboBox::outlineColourId, secondaryColor);
    }
    
private:
    const SettingsManager& settingsManager;
};

// Forward declaration for the DisplayManager
class DisplayManager;

class MainComponent  : public juce::AudioAppComponent,
                      public juce::Button::Listener,
                      public juce::Slider::Listener,
                      public juce::MenuBarModel,
                      public juce::ApplicationCommandTarget,
                      public HeaderComponent::Listener,
                      private juce::Timer
{
public:
    //==============================================================================
    MainComponent();
    ~MainComponent() override;

    //==============================================================================
    void prepareToPlay (int samplesPerBlockExpected, double sampleRate) override;
    void getNextAudioBlock (const juce::AudioSourceChannelInfo& bufferToFill) override;
    void releaseResources() override;

    //==============================================================================
    void paint (juce::Graphics& g) override;
    void resized() override;
    void timerCallback() override;
    
    //==============================================================================
    // Button and Slider event handlers
    void buttonClicked (juce::Button* button) override;
    void sliderValueChanged (juce::Slider* slider) override;
    
    //==============================================================================
    // Mouse handlers
    void mouseDown (const juce::MouseEvent& event) override;

    //==============================================================================
    // Public getters/setters
    float getHoldTime() const;
    
    // Public getter for track selection mode state
    bool isTrackSelectionActive() const;
    // Public setter for track selection mode valueknob and params
    void handleTrackSelection(int trackIndex);

    //==============================================================================
    // MenuBarModel implementation - remove override specifier since they're not overrides
    juce::StringArray getMenuBarNames();
    juce::PopupMenu getMenuForIndex(int topLevelMenuIndex, const juce::String& menuName);
    void menuItemSelected(int menuItemID, int topLevelMenuIndex);

    // Apply settings after settings window closes
    void applySettings();

    // Add a method to connect the menu state manager to loop tracks
    void connectMenuStateManagerToTracks()
    {
        // Connect MenuStateManager to all loop tracks
        for (int i = 0; i < NUM_LOOP_TRACKS; ++i)
        {
            if (loopTracks[i] != nullptr)
            {
                loopTracks[i]->setMenuStateManager(&menuState);
            }
        }
    }

    // Add mouse event handlers for button hold detection
    void mouseUp(const juce::MouseEvent& event) override;
    void mouseExit(const juce::MouseEvent& event) override;

    // Add the new method declaration
    void updateEffectControls();
    void updateTrackCompatibilityForCurrentEffect();
    
    // Helper to check if we're in edit mode for the current effect
    bool isCurrentTrackEffectInEditMode() const;

    // ===================================================================
    // ApplicationCommandTarget implementation
    juce::ApplicationCommandTarget* getNextCommandTarget() override;
    void getAllCommands(juce::Array<juce::CommandID>& commands) override;
    void getCommandInfo(juce::CommandID commandID, juce::ApplicationCommandInfo& result) override;
    bool perform(const juce::ApplicationCommandTarget::InvocationInfo& info) override;

    // Add methods to handle key commands with short/hold detection
    void handleInputEditAction(bool isKeyDown);
    void handleTrackEditAction(bool isKeyDown);
    void handleMenuAction(bool isKeyDown);
    void handleLoopMenuAction(bool isKeyDown);
    void handleEnterAction(bool isKeyDown);
    void handleExitAction(bool isKeyDown);
    // Add new methods to handle FX parameter adjustments with keyboard
    void handleInputFXIncAction(bool isKeyDown);
    void handleInputFXDecAction(bool isKeyDown);
    void handleTrackFXIncAction(bool isKeyDown);
    void handleTrackFXDecAction(bool isKeyDown);
    // Helper method to adjust parameter value based on current effect and parameter
    void adjustEffectParameterValue(bool isInputFX, bool increment);
    
    // Add methods to handle volume adjustments with keyboard
    void handleInputVolumeIncAction(bool isKeyDown);
    void handleInputVolumeDecAction(bool isKeyDown);
    void handleRouteVolumeIncAction(bool isKeyDown);
    void handleRouteVolumeDecAction(bool isKeyDown);
    void handleOutputVolumeIncAction(bool isKeyDown);
    void handleOutputVolumeDecAction(bool isKeyDown);

    void handleValueIncAction(bool isKeyDown);
    void handleValueDecAction(bool isKeyDown);
    // Helper method to adjust menu effect parameter values (used by + and # keys)
    void adjustMenuEffectParameterValue(bool isInputFX, bool increment);

    bool keyPressed(const juce::KeyPress& key) override;
    // bool keyReleased(const juce::KeyPress& key);
    bool keyStateChanged(bool isKeyDown);
    void focusLost(FocusChangeType cause) override;

    // Accessor for the keybinding manager
    KeybindingManager* getKeybindingManager() { return keybindingManager.get(); }

    //=====================================================================
    // Add methods to handle Menu and Track Settings
    void handleSettingsMenuAction(bool isKeyDown);
    void handleTrackSettingsAction(bool isKeyDown);

    // Update audioengine settings based on the current settings in menu
    void handleSettingValueChanged(const juce::String& settingID, float normalizedValue);

    // Helper to specify which looptrack button clicked
    void handleTrackEditButtonClick(int trackIndex);

    //==============================================================================
    // HeaderComponent::Listener implementation
    void headerButtonClicked(juce::Button* button) override;
    void headerSliderValueChanged(juce::Slider* slider) override;
    void headerMouseDown(const juce::MouseEvent& event) override;
    void headerMouseUp(const juce::MouseEvent& event) override;
    void headerMouseExit(const juce::MouseEvent& event) override;

private:
    // Custom LookAndFeel for diagonal split buttons with rounded corners
    class DiagonalSplitButtonLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        DiagonalSplitButtonLookAndFeel(juce::Colour leftColor, juce::Colour rightColor)
            : leftColour(leftColor), rightColour(rightColor) {}
            
        void drawButtonBackground(juce::Graphics& g, juce::Button& button, 
                                const juce::Colour& backgroundColour,
                                bool shouldDrawButtonAsHighlighted, 
                                bool shouldDrawButtonAsDown) override
        {
            auto bounds = button.getLocalBounds().toFloat().reduced(0.5f, 0.5f);
            float cornerRadius = 5.0f;
            
            // Create the rounded rectangle path that will be used for clipping
            juce::Path clipPath;
            clipPath.addRoundedRectangle(bounds, cornerRadius);
            
            // Save the current graphics state so we can restore it later
            juce::Graphics::ScopedSaveState saveState(g);
            
            // Apply the clipping path to ensure our triangles are constrained to the rounded rectangle
            g.reduceClipRegion(clipPath);
            
            // Create a path for the left triangle (bottom-left to top-right diagonal)
            juce::Path leftTriangle;
            leftTriangle.startNewSubPath(bounds.getBottomLeft());
            leftTriangle.lineTo(bounds.getTopLeft());
            leftTriangle.lineTo(bounds.getTopRight());
            leftTriangle.lineTo(bounds.getBottomLeft());
            leftTriangle.closeSubPath();
            
            // Create a path for the right triangle
            juce::Path rightTriangle;
            rightTriangle.startNewSubPath(bounds.getBottomLeft());
            rightTriangle.lineTo(bounds.getTopRight());
            rightTriangle.lineTo(bounds.getBottomRight());
            rightTriangle.lineTo(bounds.getBottomLeft());
            rightTriangle.closeSubPath();
            
            // Fill the triangles with different colors
            g.setColour(leftColour);
            g.fillPath(leftTriangle);
            
            g.setColour(rightColour);
            g.fillPath(rightTriangle);
            
            // Draw the outline - this will automatically be clipped to the rounded rectangle
            g.setColour(juce::Colour(16, 16, 23));
            g.drawRoundedRectangle(bounds, cornerRadius, 1.0f);
        }
        
    private:
        juce::Colour leftColour;
        juce::Colour rightColour;
    };

    //==============================================================================
    // Method to create the menu bar
    void createMenuBar();
    
    // Method to handle menu actions
    void handleMenuAction(int menuItemID);

    // Init
    void setupUIComponents();
    void initializeAudio();
    void initializeLoopTracks();
    
    // Methods for file operations
    void saveProject();
    void loadProject();
    void exportAudio(bool isMP3);
    
    // Method to show settings window
    void showSettingsWindow();

    // Method to handle the allstartstop playback on looptracks
    void handleAllStartStopButton();
    void updateAllStartStopButtonColor();
    
    // Method to update the display based on the current selection
    void updateDisplay();
    
    // Method to handle effect selection and parameter changes
    void updateEffectParameters();

    // UI Components
    juce::MenuBarComponent menuBar;
    
    //==============================================================================
    // --- Top Section Components (now in HeaderComponent) ---
    std::unique_ptr<HeaderComponent> headerComponent;
    // NOTE: Access to header UI components is redirected via macros in MainComponent.cpp
    // This maintains backward compatibility with existing code
    
    //==============================================================================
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
    juce::TextButton metronomeStartStopButton;
    juce::Label bpmLabel;
    juce::ToggleButton metronomeButton;

    juce::TextButton trackFxButtonA;
    juce::TextButton trackFxButtonB;
    juce::TextButton trackFxButtonC;
    juce::TextButton trackFxButtonD;

    //==============================================================================
    // Add KeybindingManager instance
    std::unique_ptr<KeybindingManager> keybindingManager;
    ShortHoldKeyDetector shortHoldDetector;
    
    // Add key detectors for hold/short detection 
    // ShortHoldKeyDetector inputEditKeyDetector;
    // ShortHoldKeyDetector trackEditKeyDetector;
    // ShortHoldKeyDetector menuKeyDetector;

    //==============================================================================
    // --- Bottom Section - Loop Tracks ---
    static const int NUM_LOOP_TRACKS = 5;
    std::array<std::unique_ptr<LoopTrackComponent>, NUM_LOOP_TRACKS> loopTracks;
    
    //==============================================================================
    // Audio engine and settings
    AudioEngine audioEngine;
    SettingsManager settingsManager;
    
    // Custom look and feel for the application
    LoopStationLookAndFeel lookAndFeel;
    
    // Application state variables
    int currentBPM;
    bool metronomeActive;
    float metronomeVolume;
    
    // Effect selection and menu state
    bool isInputFxMode;
    int currentTrackIndex;
    int currentFxBankIndex;
    int currentFxIndex;
    bool isEditingParameters;
    int currentParameterIndex;
    
    // Menu navigation
    enum MenuState {
        MainMenu,
        LoopMenu,
        InputFxMenu,
        TrackFxMenu,
        SettingsMenu,
        ParameterEditMenu
    };
    
    MenuState currentMenuState;
    
    // Selected effect information
    MenuStateManager menuState;
    bool statusChanged = false;

    // Retrieves the text to display, based on the MenuStateManager
    juce::String getDisplayText();

    // Button hold tracking variables
    // NOTE: inputEditButton, trackEditButton, and exitButton hold tracking
    // now managed by HeaderComponent
    // juce::int64 inputEditButtonMouseDownTime = 0;
    // bool isInputEditButtonBeingHeld = false;
    // juce::int64 trackEditButtonMouseDownTime = 0;
    // bool isTrackEditButtonBeingHeld = false;
    bool isAllStartStopButtonBeingHeld = false;
    juce::int64 allStartStopButtonMouseDownTime = 0;

    // Private methods for button holds
    void handleInputEditButtonHold();
    void handleTrackEditButtonHold();
    void handleAllStartStopButtonHold();

    // Track whether the undo button is being held for resetting params
    bool isUndoButtonBeingHeld = false;
    juce::uint32 undoButtonMouseDownTime = 0;
    
    // Method to toggle edit mode for track effects
    void toggleTrackEffectEditMode(const juce::String& effectName);
    
    // Method to update the blinking state for track edit buttons
    void updateTrackEditButtonBlinking(bool enable);
    
    // Method to handle the reset parameters to master
    void resetTrackParamsToMaster(int trackIndex);

    // Helper method to update knob position when a main parameter changes
    void updateMainParameterKnob(const juce::String& effectName, bool isInputFX, float normalizedValue);
    
    // Maps to track which effects are in selection mode (dark green) and edit mode (lime green)
    std::map<juce::String, bool> trackEffectSelectionMode;
    std::map<juce::String, bool> trackEffectEditMode;

    // Track effects handling methods
    void valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property);

    
    // Add these variables for tap tempo functionality
    std::vector<juce::int64> tapTimes;
    juce::int64 lastTapTime;
    const juce::int64 tapTempoTimeoutMs = 2000; // 2 seconds timeout
    const int minTapsRequired = 3;
    
    // Method to handle tap tempo calculations
    void handleTapTempo();
    
    // Method to round BPM to standard values
    int roundToStandardBPM(int calculatedBPM);
    
    // Standard BPM values
    const std::vector<int> standardBPMs = {
        60, 70, 72, 75, 80, 84, 88, 90, 92, 96, 
        100, 104, 108, 112, 116, 120, 124, 126, 128, 
        132, 136, 138, 140, 144, 148, 152, 156, 160, 
        164, 168, 172, 174, 176, 180, 184, 188, 192
    };

    // Effect indices for Input FX buttons (A, B, C, D)
    static const int inputFxButtonAIndex = 0;  // Effect index for Input FX button A (click)
    static const int inputFxButtonBIndex = 1;  // Effect index for Input FX button B (click)
    static const int inputFxButtonCIndex = 2;  // Effect index for Input FX button C (click)
    static const int inputFxButtonDIndex = 3;  // Effect index for Input FX button D (click)

    // Effect indices for Input FX buttons when held
    static const int inputFxButtonAHoldIndex = 4;  // Effect index for Input FX button A (hold)
    static const int inputFxButtonBHoldIndex = 5;  // Effect index for Input FX button B (hold)
    static const int inputFxButtonCHoldIndex = 6;  // Effect index for Input FX button C (hold)
    static const int inputFxButtonDHoldIndex = 7;  // Effect index for Input FX button D (hold)

    // Effect indices for Track FX buttons (A, B, C, D)
    static const int trackFxButtonAIndex = 0;   // Effect index for Track FX button A (click)
    static const int trackFxButtonBIndex = 1;   // Effect index for Track FX button B (click)
    static const int trackFxButtonCIndex = 2;   // Effect index for Track FX button C (click) 
    static const int trackFxButtonDIndex = 3;   // Effect index for Track FX button D (click)

    // Effect indices for Track FX buttons when held
    static const int trackFxButtonAHoldIndex = 4;  // Effect index for Track FX button A (hold)
    static const int trackFxButtonBHoldIndex = 5;  // Effect index for Track FX button B (hold)
    static const int trackFxButtonCHoldIndex = 6;  // Effect index for Track FX button C (hold)
    static const int trackFxButtonDHoldIndex = 7;  // Effect index for Track FX button D (hold)

    // Variables to track button hold states for Input FX buttons
    bool isInputFxButtonABeingHeld = false;
    bool isInputFxButtonBBeingHeld = false;
    bool isInputFxButtonCBeingHeld = false;
    bool isInputFxButtonDBeingHeld = false;
    juce::int64 inputFxButtonAMouseDownTime = 0;
    juce::int64 inputFxButtonBMouseDownTime = 0;
    juce::int64 inputFxButtonCMouseDownTime = 0;
    juce::int64 inputFxButtonDMouseDownTime = 0;

    // Variables to track button hold states for Track FX buttons
    bool isTrackFxButtonABeingHeld = false;
    bool isTrackFxButtonBBeingHeld = false;
    bool isTrackFxButtonCBeingHeld = false;
    bool isTrackFxButtonDBeingHeld = false;
    juce::int64 trackFxButtonAMouseDownTime = 0;
    juce::int64 trackFxButtonBMouseDownTime = 0;
    juce::int64 trackFxButtonCMouseDownTime = 0;
    juce::int64 trackFxButtonDMouseDownTime = 0;

    // Helper methods for handling button holds and clicks
    void handleInputFxButtonHold(juce::Button* button, int effectIndex);
    void handleTrackFxButtonHold(juce::Button* button, int effectIndex);
    void handleInputFxButtonClick(juce::Button* button, int effectIndex);
    void handleTrackFxButtonClick(juce::Button* button, int effectIndex);

    // Button hold vars for taptempo and metronomestartstop
    bool isTapTempoButtonBeingHeld = false;
    juce::int64 tapTempoButtonMouseDownTime = 0;
    void handleTapTempoButtonHold();
    bool isMetronomeButtonBeingHeld = false;
    juce::int64 metronomeButtonMouseDownTime = 0;
    void handleMetronomeButtonHold();
    void updateMetronomeButtonColor();
    
    // Add these variables for exitButton hold tracking (put near other button hold vars)
    // NOTE: exitButton hold tracking now managed by HeaderComponent
    // bool isExitButtonBeingHeld = false;
    // juce::int64 exitButtonMouseDownTime = 0;
    void handleExitButtonHold();

    // Static storage for diagonal split button look and feels
    std::map<juce::Button*, std::unique_ptr<DiagonalSplitButtonLookAndFeel>> splitLookAndFeels;
    // Helper to maintain button colors
    void updateButtonAppearanceFromState();
    // Helper methods for effect status visualization
    juce::String getInputEffectNameForIndex(int index) const;
    juce::String getTrackEffectNameForIndex(int index) const;
    bool isEffectActive(const juce::String& effectName, bool isInputEffect) const;
    void syncAudioEngineSettingsToMenu();

    // Oscillator window
    std::unique_ptr<OscillatorWindow> oscillatorWindow;
    void createOscillatorWindow();
    void updateOscillatorAudio();

    // Helper check if in track settings
    bool isTrackSettingsMenuActive() const;
    void handleSettingKnobStepping(float currentValue, bool isTrackSetting);

    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};

// (This function is called by the app startup code to create our main component)
juce::Component* createMainContentComponent();