#pragma once

#include <JuceHeader.h>

// Forward declarations
class MainComponent;
class LoopTrackComponent;

/**
 * Manages keyboard shortcuts and commands for the VirtualLooper application
 */
class KeybindingManager : public juce::ApplicationCommandTarget
{
public:
    explicit KeybindingManager(MainComponent& mainComp,
                               const juce::File& customSettingsDir = {});
    ~KeybindingManager() override;

    // Command categories
    enum CommandCategory
    {
        GlobalCategory = 0,
        InputCategory,
        TrackCategory
    };

    // Command IDs
    enum CommandIDs
    {
        // Global commands
        inputEdit = 0x1000,
        trackEdit = 0x1001,
        menuButton = 0x1002,
        loopMenuButton = 0x1003,
        enterMenuButton = 0x1004,
        exitMenuButton = 0x1005,

        // FX Control commands
        inputFXIncButton = 0x1010,
        inputFXDecButton = 0x1011,
        trackFXIncButton = 0x1012,
        trackFXDecButton = 0x1013,
        menuValueIncButton = 0x1014,
        menuValueDecButton = 0x1015,
        
        // Volume Control commands
        inputVolumeIncButton = 0x1020,
        inputVolumeDecButton = 0x1021,
        routeVolumeIncButton = 0x1022,
        routeVolumeDecButton = 0x1023,
        outputVolumeIncButton = 0x1024,
        outputVolumeDecButton = 0x1025,

        // Track-specific commands (for 5 tracks)
        // Track 1
        track1Edit = 0x2000,
        track1FX = 0x2001,
        track1Loop = 0x2002,
        track1Stop = 0x2003,
        track1Undo = 0x2004, 
        // Track 2
        track2Edit = 0x2010,
        track2FX = 0x2011,
        track2Loop = 0x2012,
        track2Stop = 0x2013,
        track2Undo = 0x2014,
        // Track 3
        track3Edit = 0x2020,
        track3FX = 0x2021,
        track3Loop = 0x2022,
        track3Stop = 0x2023,
        track3Undo = 0x2024,
        // Track 4
        track4Edit = 0x2030,
        track4FX = 0x2031,
        track4Loop = 0x2032,
        track4Stop = 0x2033,
        track4Undo = 0x2034,
        // Track 5
        track5Edit = 0x2040,
        track5FX = 0x2041,
        track5Loop = 0x2042,
        track5Stop = 0x2043,
        track5Undo = 0x2044,

        // For more commands, add them here...
    };

    // Get string description of command
    static juce::String getCommandName(CommandIDs commandID);
    
    // Get default KeyPress for a command
    static juce::KeyPress getDefaultKeyPress(CommandIDs commandID);

    // ApplicationCommandTarget implementation
    juce::ApplicationCommandTarget* getNextCommandTarget() override;
    void getAllCommands(juce::Array<juce::CommandID>& commands) override;
    void getCommandInfo(juce::CommandID commandID, juce::ApplicationCommandInfo& result) override;
    bool perform(const juce::ApplicationCommandTarget::InvocationInfo& info) override;

    // Get the command manager
    juce::ApplicationCommandManager& getCommandManager() { return commandManager; }
        
    // Find command ID for a key press
    juce::CommandID getCommandForKeyPress(const juce::KeyPress& key) const;

    // Hold time settings
    double getHoldTimeSeconds() const { return holdTimeSeconds; }
    void setHoldTimeSeconds(double newTime) { holdTimeSeconds = juce::jlimit(0.5, 3.0, newTime); }

    // Save and load key mappings
    void saveKeyMappings();
    void loadKeyMappings();

    // Reset key mappings to default
    void resetToDefaults();

    // Register a LoopTrackComponent to handle track-specific commands
    void registerLoopTrack(int trackIndex, LoopTrackComponent* component);

private:
    juce::ApplicationCommandManager commandManager;
    MainComponent& mainComponent;
    juce::File settingsDirectoryOverride;
    
    double holdTimeSeconds = 1.0; // Default hold threshold
    
    // Store references to track components
    std::map<int, LoopTrackComponent*> trackComponents;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KeybindingManager)
};