#pragma once

#include <JuceHeader.h>
#include <map>

// Forward declarations
class MainComponent;
class LoopTrackComponent;

/**
 * Manages keyboard shortcuts and commands for the VirtualLooper application
 */
class KeybindingManager : public juce::ApplicationCommandTarget {
 public:
  explicit KeybindingManager(MainComponent& mainComp,
                             const juce::File& customSettingsDir = {});
  ~KeybindingManager() override;

  // Command categories
  enum CommandCategory {
    GlobalCategory = 0,
    InputCategory,
    TrackCategory,
    TransportCategory,
    FileCategory
  };

  // Keyboard layout presets (C2)
  enum class LayoutPreset { QWERTZ, QWERTY };

  // Command IDs — keep existing numeric values unchanged so saved mappings
  // remain valid!
  enum CommandIDs {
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

    // New transport / project / utility commands (C1)
    startStopAll = 0x1030,
    tapTempo = 0x1031,
    metronomeToggle = 0x1032,
    saveProject = 0x1033,
    saveProjectAs = 0x1034,
    openProject = 0x1035,
    undoLast = 0x1036,
    redoLast = 0x1037,
    panic = 0x1038,
    showShortcuts = 0x1039,
    moveFocusNext = 0x103A,

    // Direct FX slot shortcuts (C1)
    inputFxSlotA = 0x1040,
    inputFxSlotB = 0x1041,
    inputFxSlotC = 0x1042,
    inputFxSlotD = 0x1043,
    trackFxSlotA = 0x1044,
    trackFxSlotB = 0x1045,
    trackFxSlotC = 0x1046,
    trackFxSlotD = 0x1047,

    // Track-specific commands (for 5 tracks)
    // Track 1
    track1Edit = 0x2000,
    track1FX = 0x2001,
    track1Loop = 0x2002,
    track1Stop = 0x2003,
    track1Undo = 0x2004,
    track1Mute = 0x2005,
    // Track 2
    track2Edit = 0x2010,
    track2FX = 0x2011,
    track2Loop = 0x2012,
    track2Stop = 0x2013,
    track2Undo = 0x2014,
    track2Mute = 0x2015,
    // Track 3
    track3Edit = 0x2020,
    track3FX = 0x2021,
    track3Loop = 0x2022,
    track3Stop = 0x2023,
    track3Undo = 0x2024,
    track3Mute = 0x2025,
    // Track 4
    track4Edit = 0x2030,
    track4FX = 0x2031,
    track4Loop = 0x2032,
    track4Stop = 0x2033,
    track4Undo = 0x2034,
    track4Mute = 0x2035,
    // Track 5
    track5Edit = 0x2040,
    track5FX = 0x2041,
    track5Loop = 0x2042,
    track5Stop = 0x2043,
    track5Undo = 0x2044,
    track5Mute = 0x2045,
  };

  // Get string description of command
  static juce::String getCommandName(CommandIDs commandID);

  // Get default KeyPress for a command (QWERTZ default or QWERTY preset)
  static juce::KeyPress getDefaultKeyPress(
      CommandIDs commandID, LayoutPreset preset = LayoutPreset::QWERTZ);

  // Suggest preset from system display language
  static LayoutPreset suggestPresetForSystemLanguage();

  // Check whether a command allows automatic key repeat (value/volume keys)
  static bool isRepeatableCommand(juce::CommandID commandID);

  // Check for duplicate keys in a preset (useful for validation/tests)
  static juce::StringArray findDuplicateBindings(LayoutPreset preset);

  // Populate command IDs without needing a live MainComponent instance
  static void collectAllCommandIDs(juce::Array<juce::CommandID>& commands);

  // ApplicationCommandTarget implementation
  juce::ApplicationCommandTarget* getNextCommandTarget() override;
  void getAllCommands(juce::Array<juce::CommandID>& commands) override;
  void getCommandInfo(juce::CommandID commandID,
                      juce::ApplicationCommandInfo& result) override;
  bool perform(
      const juce::ApplicationCommandTarget::InvocationInfo& info) override;

  // Get the command manager
  juce::ApplicationCommandManager& getCommandManager() {
    return commandManager;
  }

  // Find command ID for a key press
  juce::CommandID getCommandForKeyPress(const juce::KeyPress& key) const;

  // Get human-readable description of the currently assigned key for a command
  juce::String getShortcutDescription(CommandIDs commandID) const;

  // Find conflicting command ID for a candidate key press (0 if none)
  juce::CommandID findConflict(const juce::KeyPress& key,
                               juce::CommandID excludingCommand = 0) const;

  // Hold time settings (unified range M7)
  double getHoldTimeSeconds() const { return holdTimeSeconds; }
  void setHoldTimeSeconds(double newTime) {
    holdTimeSeconds = juce::jlimit(0.3, 2.0, newTime);
  }

  // Save and load key mappings
  void saveKeyMappings();
  void loadKeyMappings();
  bool exportKeyMappings(const juce::File& file) const;
  bool importKeyMappings(const juce::File& file);

  // Reset key mappings to default or apply a layout preset
  void resetToDefaults();
  void applyPreset(LayoutPreset preset);
  LayoutPreset getActivePreset() const { return activePreset; }

  // Register a LoopTrackComponent to handle track-specific commands
  void registerLoopTrack(int trackIndex, LoopTrackComponent* component);

 private:
  juce::ApplicationCommandManager commandManager;
  MainComponent& mainComponent;
  juce::File settingsDirectoryOverride;
  LayoutPreset activePreset = LayoutPreset::QWERTZ;

  double holdTimeSeconds = 0.5;  // Default hold threshold (M7)

  // Store references to track components
  std::map<int, LoopTrackComponent*> trackComponents;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KeybindingManager)
};
