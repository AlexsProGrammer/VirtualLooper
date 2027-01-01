#include "KeybindingManager.h"

#include "MainComponent.h"
#include "SettingsManager.h"
#include "UI/LoopTrackComponent.h"

KeybindingManager::KeybindingManager(MainComponent& mainComp,
                                     const juce::File& customSettingsDir)
    : mainComponent(mainComp), settingsDirectoryOverride(customSettingsDir) {
  try {
    commandManager.registerAllCommandsForTarget(this);
    loadKeyMappings();
  } catch (const std::exception& e) {
    DBG("Exception during KeybindingManager initialization: " +
        juce::String(e.what()));

    juce::Array<juce::CommandID> commands;
    getAllCommands(commands);
    for (auto cmd : commands) {
      juce::ApplicationCommandInfo info(cmd);
      info.setInfo(getCommandName(static_cast<CommandIDs>(cmd)), "", "", 0);
      commandManager.registerCommand(info);
    }
  }
}

KeybindingManager::~KeybindingManager() { saveKeyMappings(); }

juce::ApplicationCommandTarget* KeybindingManager::getNextCommandTarget() {
  return &mainComponent;
}

void KeybindingManager::collectAllCommandIDs(
    juce::Array<juce::CommandID>& commands) {
  // Global commands
  commands.add(inputEdit);
  commands.add(trackEdit);
  commands.add(menuButton);
  commands.add(loopMenuButton);
  commands.add(enterMenuButton);
  commands.add(exitMenuButton);

  // FX control commands
  commands.add(inputFXIncButton);
  commands.add(inputFXDecButton);
  commands.add(trackFXIncButton);
  commands.add(trackFXDecButton);
  commands.add(menuValueIncButton);
  commands.add(menuValueDecButton);

  // Volume control commands
  commands.add(inputVolumeIncButton);
  commands.add(inputVolumeDecButton);
  commands.add(routeVolumeIncButton);
  commands.add(routeVolumeDecButton);
  commands.add(outputVolumeIncButton);
  commands.add(outputVolumeDecButton);

  // Transport / project / utility commands (C1)
  commands.add(startStopAll);
  commands.add(tapTempo);
  commands.add(metronomeToggle);
  commands.add(saveProject);
  commands.add(saveProjectAs);
  commands.add(openProject);
  commands.add(undoLast);
  commands.add(redoLast);
  commands.add(panic);
  commands.add(showShortcuts);
  commands.add(moveFocusNext);

  // Direct FX slot shortcuts (C1)
  commands.add(inputFxSlotA);
  commands.add(inputFxSlotB);
  commands.add(inputFxSlotC);
  commands.add(inputFxSlotD);
  commands.add(trackFxSlotA);
  commands.add(trackFxSlotB);
  commands.add(trackFxSlotC);
  commands.add(trackFxSlotD);

  // Track-specific commands
  for (int i = 0; i < 5; ++i) {
    const int base = track1Edit + i * 16;
    commands.add(base + 0);  // Edit
    commands.add(base + 1);  // FX
    commands.add(base + 2);  // Loop
    commands.add(base + 3);  // Stop
    commands.add(base + 4);  // Undo
    commands.add(base + 5);  // Mute
  }
}

void KeybindingManager::getAllCommands(juce::Array<juce::CommandID>& commands) {
  collectAllCommandIDs(commands);
}

juce::String KeybindingManager::getCommandName(CommandIDs commandID) {
  switch (commandID) {
    case inputEdit:
      return "Input Edit";
    case trackEdit:
      return "Track Edit";
    case menuButton:
      return "Menu Button";
    case loopMenuButton:
      return "Loop Menu";
    case enterMenuButton:
      return "Enter";
    case exitMenuButton:
      return "Exit";

    case inputFXIncButton:
      return "Increase Input FX Parameter";
    case inputFXDecButton:
      return "Decrease Input FX Parameter";
    case trackFXIncButton:
      return "Increase Track FX Parameter";
    case trackFXDecButton:
      return "Decrease Track FX Parameter";
    case menuValueIncButton:
      return "Increase Menu Value";
    case menuValueDecButton:
      return "Decrease Menu Value";

    case inputVolumeIncButton:
      return "Increase Input Volume";
    case inputVolumeDecButton:
      return "Decrease Input Volume";
    case routeVolumeIncButton:
      return "Increase Input Route Volume";
    case routeVolumeDecButton:
      return "Decrease Input Route Volume";
    case outputVolumeIncButton:
      return "Increase Output Volume";
    case outputVolumeDecButton:
      return "Decrease Output Volume";

    case startStopAll:
      return "Start/Stop All";
    case tapTempo:
      return "Tap Tempo";
    case metronomeToggle:
      return "Toggle Metronome";
    case saveProject:
      return "Save Project";
    case saveProjectAs:
      return "Save Project As";
    case openProject:
      return "Open Project";
    case undoLast:
      return "Undo Last Action";
    case redoLast:
      return "Redo Last Action";
    case panic:
      return "Panic (Stop All & Reset FX)";
    case showShortcuts:
      return "Show Shortcuts Overview";
    case moveFocusNext:
      return "Move Focus Next";

    case inputFxSlotA:
      return "Input FX Slot A";
    case inputFxSlotB:
      return "Input FX Slot B";
    case inputFxSlotC:
      return "Input FX Slot C";
    case inputFxSlotD:
      return "Input FX Slot D";
    case trackFxSlotA:
      return "Track FX Slot A";
    case trackFxSlotB:
      return "Track FX Slot B";
    case trackFxSlotC:
      return "Track FX Slot C";
    case trackFxSlotD:
      return "Track FX Slot D";

    case track1Edit:
      return "Track 1 Edit Settings";
    case track2Edit:
      return "Track 2 Edit Settings";
    case track3Edit:
      return "Track 3 Edit Settings";
    case track4Edit:
      return "Track 4 Edit Settings";
    case track5Edit:
      return "Track 5 Edit Settings";

    case track1FX:
      return "Track 1 FX";
    case track2FX:
      return "Track 2 FX";
    case track3FX:
      return "Track 3 FX";
    case track4FX:
      return "Track 4 FX";
    case track5FX:
      return "Track 5 FX";

    case track1Loop:
      return "Track 1 Record/Play";
    case track2Loop:
      return "Track 2 Record/Play";
    case track3Loop:
      return "Track 3 Record/Play";
    case track4Loop:
      return "Track 4 Record/Play";
    case track5Loop:
      return "Track 5 Record/Play";

    case track1Stop:
      return "Track 1 Stop";
    case track2Stop:
      return "Track 2 Stop";
    case track3Stop:
      return "Track 3 Stop";
    case track4Stop:
      return "Track 4 Stop";
    case track5Stop:
      return "Track 5 Stop";

    case track1Undo:
      return "Track 1 Undo";
    case track2Undo:
      return "Track 2 Undo";
    case track3Undo:
      return "Track 3 Undo";
    case track4Undo:
      return "Track 4 Undo";
    case track5Undo:
      return "Track 5 Undo";

    case track1Mute:
      return "Track 1 Mute";
    case track2Mute:
      return "Track 2 Mute";
    case track3Mute:
      return "Track 3 Mute";
    case track4Mute:
      return "Track 4 Mute";
    case track5Mute:
      return "Track 5 Mute";

    default:
      return "Unknown Command";
  }
}

KeybindingManager::LayoutPreset
KeybindingManager::suggestPresetForSystemLanguage() {
  const juce::String lang =
      juce::SystemStats::getDisplayLanguage().toLowerCase();
  if (lang.startsWith("de")) return LayoutPreset::QWERTZ;
  return LayoutPreset::QWERTY;
}

bool KeybindingManager::isRepeatableCommand(juce::CommandID commandID) {
  switch (commandID) {
    case inputFXIncButton:
    case inputFXDecButton:
    case trackFXIncButton:
    case trackFXDecButton:
    case menuValueIncButton:
    case menuValueDecButton:
    case inputVolumeIncButton:
    case inputVolumeDecButton:
    case routeVolumeIncButton:
    case routeVolumeDecButton:
    case outputVolumeIncButton:
    case outputVolumeDecButton:
      return true;
    default:
      return false;
  }
}

juce::KeyPress KeybindingManager::getDefaultKeyPress(CommandIDs commandID,
                                                     LayoutPreset preset) {
  // Extended range check covers all current commands including track5Mute
  if (commandID < inputEdit || commandID > track5Mute) {
    DBG("Warning: Attempt to get default key press for unknown command ID: " +
        juce::String(commandID));
    return juce::KeyPress();
  }

  const auto cmdMod = juce::ModifierKeys::commandModifier;
  const auto cmdShiftMod =
      juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier;
  const bool isQwerty = (preset == LayoutPreset::QWERTY);

  switch (commandID) {
    // Global defaults
    case inputEdit:
      return juce::KeyPress('1');
    case inputFXIncButton:
      return juce::KeyPress(juce::KeyPress::F2Key);
    case inputFXDecButton:
      return juce::KeyPress(juce::KeyPress::F1Key);

    case trackEdit:
      return isQwerty ? juce::KeyPress('-') : juce::KeyPress(223);  // ß
    case trackFXIncButton:
      return juce::KeyPress(juce::KeyPress::F11Key);
    case trackFXDecButton:
      return juce::KeyPress(juce::KeyPress::F10Key);

    case menuButton:
      return isQwerty ? juce::KeyPress('[') : juce::KeyPress(252);  // ü
    case loopMenuButton:
      return isQwerty ? juce::KeyPress('\'') : juce::KeyPress(228);  // ä
    case enterMenuButton:
      return juce::KeyPress(juce::KeyPress::returnKey);
    case exitMenuButton:
      return juce::KeyPress(juce::KeyPress::backspaceKey);
    case menuValueIncButton:
      return isQwerty ? juce::KeyPress('=') : juce::KeyPress('+');
    case menuValueDecButton:
      return isQwerty ? juce::KeyPress('\\') : juce::KeyPress('#');

    case inputVolumeIncButton:
      return juce::KeyPress(juce::KeyPress::F5Key,
                            juce::ModifierKeys::shiftModifier, 0);
    case inputVolumeDecButton:
      return juce::KeyPress(juce::KeyPress::F4Key,
                            juce::ModifierKeys::shiftModifier, 0);
    case routeVolumeIncButton:
      return juce::KeyPress(juce::KeyPress::F5Key);
    case routeVolumeDecButton:
      return juce::KeyPress(juce::KeyPress::F4Key);
    case outputVolumeIncButton:
      return juce::KeyPress(juce::KeyPress::F8Key);
    case outputVolumeDecButton:
      return juce::KeyPress(juce::KeyPress::F7Key);

    // New transport / project / utility shortcuts (C1)
    case startStopAll:
      return juce::KeyPress(juce::KeyPress::spaceKey);
    case tapTempo:
      return juce::KeyPress(juce::KeyPress::tabKey);
    case metronomeToggle:
      return juce::KeyPress('n');
    case saveProject:
      return juce::KeyPress('s', cmdMod, 0);
    case saveProjectAs:
      return juce::KeyPress('s', cmdShiftMod, 0);
    case openProject:
      return juce::KeyPress('o', cmdMod, 0);
    case undoLast:
      return juce::KeyPress('z', cmdMod, 0);
    case redoLast:
      return juce::KeyPress('z', cmdShiftMod, 0);
    case panic:
      return juce::KeyPress(juce::KeyPress::escapeKey);
    case showShortcuts:
      return juce::KeyPress(juce::KeyPress::F12Key);
    case moveFocusNext:
      return juce::KeyPress(juce::KeyPress::F6Key);

    // Direct FX slot shortcuts (C1)
    case inputFxSlotA:
      return juce::KeyPress('5');
    case inputFxSlotB:
      return juce::KeyPress('6');
    case inputFxSlotC:
      return juce::KeyPress('7');
    case inputFxSlotD:
      return juce::KeyPress('8');
    case trackFxSlotA:
      return juce::KeyPress('5', juce::ModifierKeys::shiftModifier, 0);
    case trackFxSlotB:
      return juce::KeyPress('6', juce::ModifierKeys::shiftModifier, 0);
    case trackFxSlotC:
      return juce::KeyPress('7', juce::ModifierKeys::shiftModifier, 0);
    case trackFxSlotD:
      return juce::KeyPress('8', juce::ModifierKeys::shiftModifier, 0);

    // Track edit defaults (q, e, t, u, o)
    case track1Edit:
      return juce::KeyPress('q');
    case track2Edit:
      return juce::KeyPress('e');
    case track3Edit:
      return juce::KeyPress('t');
    case track4Edit:
      return juce::KeyPress('u');
    case track5Edit:
      return juce::KeyPress('o');

    // Track fx defaults (w, r, z/y, i, p)
    case track1FX:
      return juce::KeyPress('w');
    case track2FX:
      return juce::KeyPress('r');
    case track3FX:
      return isQwerty ? juce::KeyPress('y') : juce::KeyPress('z');
    case track4FX:
      return juce::KeyPress('i');
    case track5FX:
      return juce::KeyPress('p');

    // Track loop defaults (y/z, c, b, m, .)
    case track1Loop:
      return isQwerty ? juce::KeyPress('z') : juce::KeyPress('y');
    case track2Loop:
      return juce::KeyPress('c');
    case track3Loop:
      return juce::KeyPress('b');
    case track4Loop:
      return juce::KeyPress('m');
    case track5Loop:
      return juce::KeyPress('.');

    // Track stop defaults (s, f, h, k, ö/;)
    case track1Stop:
      return juce::KeyPress('s');
    case track2Stop:
      return juce::KeyPress('f');
    case track3Stop:
      return juce::KeyPress('h');
    case track4Stop:
      return juce::KeyPress('k');
    case track5Stop:
      return isQwerty ? juce::KeyPress(';') : juce::KeyPress(246);  // ö

    // Track undo defaults (a, d, g, j, l)
    case track1Undo:
      return juce::KeyPress('a');
    case track2Undo:
      return juce::KeyPress('d');
    case track3Undo:
      return juce::KeyPress('g');
    case track4Undo:
      return juce::KeyPress('j');
    case track5Undo:
      return juce::KeyPress('l');

    // Track mute defaults (Cmd/Ctrl+1..5)
    case track1Mute:
      return juce::KeyPress('1', cmdMod, 0);
    case track2Mute:
      return juce::KeyPress('2', cmdMod, 0);
    case track3Mute:
      return juce::KeyPress('3', cmdMod, 0);
    case track4Mute:
      return juce::KeyPress('4', cmdMod, 0);
    case track5Mute:
      return juce::KeyPress('5', cmdMod, 0);

    default:
      DBG("Warning: Command ID " + juce::String(commandID) +
          " not handled in switch");
      return juce::KeyPress();
  }
}

juce::StringArray KeybindingManager::findDuplicateBindings(
    LayoutPreset preset) {
  juce::StringArray duplicates;
  juce::Array<juce::CommandID> commands;
  collectAllCommandIDs(commands);

  std::map<juce::String, CommandIDs> seen;
  for (auto cmd : commands) {
    const auto cmdId = static_cast<CommandIDs>(cmd);
    const auto kp = getDefaultKeyPress(cmdId, preset);
    if (!kp.isValid()) continue;

    const juce::String keySig =
        juce::String(kp.getKeyCode()) + ":" +
        juce::String(kp.getModifiers().getRawFlags());
    auto it = seen.find(keySig);
    if (it != seen.end()) {
      duplicates.add(getCommandName(it->second) + " <-> " +
                     getCommandName(cmdId) + " (" + kp.getTextDescription() +
                     ")");
    } else {
      seen[keySig] = cmdId;
    }
  }
  return duplicates;
}

void KeybindingManager::getCommandInfo(juce::CommandID commandID,
                                       juce::ApplicationCommandInfo& result) {
  const auto cmdId = static_cast<CommandIDs>(commandID);
  const auto defaultKey = getDefaultKeyPress(cmdId, activePreset);

  juce::String description;
  juce::String category = "Global";

  switch (commandID) {
    case inputEdit:
      description = "Toggle input edit mode";
      break;
    case trackEdit:
      description = "Toggle track edit mode";
      break;
    case menuButton:
      description = "Open main menu";
      break;
    case loopMenuButton:
      description = "Open loop menu";
      break;
    case enterMenuButton:
      description = "Confirm selection";
      break;
    case exitMenuButton:
      description = "Exit current menu";
      break;

    case inputFXIncButton:
      description = "Increase current input FX parameter";
      category = "FX Control";
      break;
    case inputFXDecButton:
      description = "Decrease current input FX parameter";
      category = "FX Control";
      break;
    case trackFXIncButton:
      description = "Increase current track FX parameter";
      category = "FX Control";
      break;
    case trackFXDecButton:
      description = "Decrease current track FX parameter";
      category = "FX Control";
      break;
    case menuValueIncButton:
      description = "Increase current menu parameter value";
      category = "FX Control";
      break;
    case menuValueDecButton:
      description = "Decrease current menu parameter value";
      category = "FX Control";
      break;

    case inputVolumeIncButton:
      description = "Increase input volume";
      category = "Volume Control";
      break;
    case inputVolumeDecButton:
      description = "Decrease input volume";
      category = "Volume Control";
      break;
    case routeVolumeIncButton:
      description = "Increase input route volume";
      category = "Volume Control";
      break;
    case routeVolumeDecButton:
      description = "Decrease input route volume";
      category = "Volume Control";
      break;
    case outputVolumeIncButton:
      description = "Increase output volume";
      category = "Volume Control";
      break;
    case outputVolumeDecButton:
      description = "Decrease output volume";
      category = "Volume Control";
      break;

    case startStopAll:
      description = "Start or stop all tracks";
      category = "Transport";
      break;
    case tapTempo:
      description = "Tap to set tempo";
      category = "Transport";
      break;
    case metronomeToggle:
      description = "Toggle metronome on/off";
      category = "Transport";
      break;
    case panic:
      description = "Stop everything and reset effects";
      category = "Transport";
      break;
    case saveProject:
      description = "Save current project";
      category = "File";
      break;
    case saveProjectAs:
      description = "Save current project to a new file";
      category = "File";
      break;
    case openProject:
      description = "Open a project file";
      category = "File";
      break;
    case undoLast:
      description = "Undo last action";
      category = "Global";
      break;
    case redoLast:
      description = "Redo last undone action";
      category = "Global";
      break;
    case showShortcuts:
      description = "Show keyboard shortcuts overview";
      category = "Global";
      break;
    case moveFocusNext:
      description = "Move keyboard focus to the next control";
      category = "Global";
      break;

    case inputFxSlotA:
    case inputFxSlotB:
    case inputFxSlotC:
    case inputFxSlotD:
      description = "Toggle input FX slot (hold to edit)";
      category = "FX Control";
      break;
    case trackFxSlotA:
    case trackFxSlotB:
    case trackFxSlotC:
    case trackFxSlotD:
      description = "Toggle track FX slot (hold to edit)";
      category = "FX Control";
      break;

    case track1Edit:
    case track2Edit:
    case track3Edit:
    case track4Edit:
    case track5Edit:
      description = "Edit settings for this track";
      category = "Track";
      break;
    case track1FX:
    case track2FX:
    case track3FX:
    case track4FX:
    case track5FX:
      description = "Toggle FX for this track";
      category = "Track";
      break;
    case track1Loop:
    case track2Loop:
    case track3Loop:
    case track4Loop:
    case track5Loop:
      description = "Record/Play/Overdub this track on press";
      category = "Track";
      break;
    case track1Stop:
    case track2Stop:
    case track3Stop:
    case track4Stop:
    case track5Stop:
      description = "Stop this track immediately (hold to clear)";
      category = "Track";
      break;
    case track1Undo:
    case track2Undo:
    case track3Undo:
    case track4Undo:
    case track5Undo:
      description = "Undo last overdub (hold to redo)";
      category = "Track";
      break;
    case track1Mute:
    case track2Mute:
    case track3Mute:
    case track4Mute:
    case track5Mute:
      description = "Mute/unmute this track";
      category = "Track";
      break;

    default:
      return;
  }

  result.setInfo(getCommandName(cmdId), description, category, 0);
  if (defaultKey.isValid()) {
    result.addDefaultKeypress(defaultKey.getKeyCode(),
                              defaultKey.getModifiers());
  }
}

bool KeybindingManager::perform(
    const juce::ApplicationCommandTarget::InvocationInfo& info) {
  int trackIndex = -1;
  if (info.commandID >= track1Edit && info.commandID <= track5Mute) {
    trackIndex = (info.commandID - track1Edit) / 16;
  }

  auto* inputCtrl = mainComponent.getInputController();
  if (!inputCtrl) return false;

  switch (info.commandID) {
    case inputEdit:
      inputCtrl->handleInputEditAction(info.isKeyDown);
      return true;
    case trackEdit:
      inputCtrl->handleTrackEditAction(info.isKeyDown);
      return true;
    case menuButton:
      inputCtrl->handleMenuAction(info.isKeyDown);
      return true;
    case loopMenuButton:
      inputCtrl->handleLoopMenuAction(info.isKeyDown);
      return true;
    case enterMenuButton:
      inputCtrl->handleEnterAction(info.isKeyDown);
      return true;
    case exitMenuButton:
      inputCtrl->handleExitAction(info.isKeyDown);
      return true;

    case inputFXIncButton:
      inputCtrl->handleInputFXIncAction(info.isKeyDown);
      return true;
    case inputFXDecButton:
      inputCtrl->handleInputFXDecAction(info.isKeyDown);
      return true;
    case trackFXIncButton:
      inputCtrl->handleTrackFXIncAction(info.isKeyDown);
      return true;
    case trackFXDecButton:
      inputCtrl->handleTrackFXDecAction(info.isKeyDown);
      return true;
    case menuValueIncButton:
      inputCtrl->handleValueIncAction(info.isKeyDown);
      return true;
    case menuValueDecButton:
      inputCtrl->handleValueDecAction(info.isKeyDown);
      return true;

    case inputVolumeIncButton:
      inputCtrl->handleInputVolumeIncAction(info.isKeyDown);
      return true;
    case inputVolumeDecButton:
      inputCtrl->handleInputVolumeDecAction(info.isKeyDown);
      return true;
    case routeVolumeIncButton:
      inputCtrl->handleRouteVolumeIncAction(info.isKeyDown);
      return true;
    case routeVolumeDecButton:
      inputCtrl->handleRouteVolumeDecAction(info.isKeyDown);
      return true;
    case outputVolumeIncButton:
      inputCtrl->handleOutputVolumeIncAction(info.isKeyDown);
      return true;
    case outputVolumeDecButton:
      inputCtrl->handleOutputVolumeDecAction(info.isKeyDown);
      return true;

    case startStopAll:
      if (info.isKeyDown)
        inputCtrl->dispatch({VirtualLooper::ActionId::StartStopAll, -1,
                             VirtualLooper::LooperAction::Phase::Press});
      return true;
    case tapTempo:
      if (info.isKeyDown)
        inputCtrl->dispatch({VirtualLooper::ActionId::TapTempo, -1,
                             VirtualLooper::LooperAction::Phase::Press});
      return true;
    case metronomeToggle:
      if (info.isKeyDown)
        inputCtrl->dispatch({VirtualLooper::ActionId::MetronomeToggle, -1,
                             VirtualLooper::LooperAction::Phase::Press});
      return true;
    case saveProject:
      if (info.isKeyDown)
        inputCtrl->dispatch({VirtualLooper::ActionId::SaveProject, -1,
                             VirtualLooper::LooperAction::Phase::Press});
      return true;
    case saveProjectAs:
      if (info.isKeyDown)
        inputCtrl->dispatch({VirtualLooper::ActionId::SaveProjectAs, -1,
                             VirtualLooper::LooperAction::Phase::Press});
      return true;
    case openProject:
      if (info.isKeyDown)
        inputCtrl->dispatch({VirtualLooper::ActionId::OpenProject, -1,
                             VirtualLooper::LooperAction::Phase::Press});
      return true;
    case undoLast:
      if (info.isKeyDown)
        inputCtrl->dispatch({VirtualLooper::ActionId::UndoLast, -1,
                             VirtualLooper::LooperAction::Phase::Press});
      return true;
    case redoLast:
      if (info.isKeyDown)
        inputCtrl->dispatch({VirtualLooper::ActionId::RedoLast, -1,
                             VirtualLooper::LooperAction::Phase::Press});
      return true;
    case panic:
      if (info.isKeyDown)
        inputCtrl->dispatch({VirtualLooper::ActionId::Panic, -1,
                             VirtualLooper::LooperAction::Phase::Press});
      return true;
    case showShortcuts:
      if (info.isKeyDown)
        inputCtrl->dispatch({VirtualLooper::ActionId::ShowShortcuts, -1,
                             VirtualLooper::LooperAction::Phase::Press});
      return true;
    case moveFocusNext:
      if (info.isKeyDown) {
        if (auto* focused = juce::Component::getCurrentlyFocusedComponent())
          focused->moveKeyboardFocusToSibling(true);
      }
      return true;

    case inputFxSlotA:
    case inputFxSlotB:
    case inputFxSlotC:
    case inputFxSlotD:
      inputCtrl->dispatch(
          {VirtualLooper::ActionId::InputFxSlot,
           static_cast<int>(info.commandID - inputFxSlotA),
           info.isKeyDown ? VirtualLooper::LooperAction::Phase::Press
                          : VirtualLooper::LooperAction::Phase::Release});
      return true;
    case trackFxSlotA:
    case trackFxSlotB:
    case trackFxSlotC:
    case trackFxSlotD:
      inputCtrl->dispatch(
          {VirtualLooper::ActionId::TrackFxSlot,
           static_cast<int>(info.commandID - trackFxSlotA),
           info.isKeyDown ? VirtualLooper::LooperAction::Phase::Press
                          : VirtualLooper::LooperAction::Phase::Release});
      return true;

    case track1Edit:
    case track2Edit:
    case track3Edit:
    case track4Edit:
    case track5Edit:
      if (trackComponents.count(trackIndex) > 0 &&
          trackComponents[trackIndex] != nullptr)
        trackComponents[trackIndex]->handleEditAction(info.isKeyDown);
      return true;

    case track1FX:
    case track2FX:
    case track3FX:
    case track4FX:
    case track5FX:
      if (trackComponents.count(trackIndex) > 0 &&
          trackComponents[trackIndex] != nullptr)
        trackComponents[trackIndex]->handleFXAction(info.isKeyDown);
      return true;

    case track1Loop:
    case track2Loop:
    case track3Loop:
    case track4Loop:
    case track5Loop:
      if (trackComponents.count(trackIndex) > 0 &&
          trackComponents[trackIndex] != nullptr)
        trackComponents[trackIndex]->handleLoopAction(info.isKeyDown);
      return true;

    case track1Stop:
    case track2Stop:
    case track3Stop:
    case track4Stop:
    case track5Stop:
      if (trackComponents.count(trackIndex) > 0 &&
          trackComponents[trackIndex] != nullptr)
        trackComponents[trackIndex]->handleStopAction(info.isKeyDown);
      return true;

    case track1Undo:
    case track2Undo:
    case track3Undo:
    case track4Undo:
    case track5Undo:
      if (trackComponents.count(trackIndex) > 0 &&
          trackComponents[trackIndex] != nullptr)
        trackComponents[trackIndex]->handleUndoAction(info.isKeyDown);
      return true;

    case track1Mute:
    case track2Mute:
    case track3Mute:
    case track4Mute:
    case track5Mute:
      if (info.isKeyDown)
        inputCtrl->dispatch({VirtualLooper::ActionId::TrackMute, trackIndex,
                             VirtualLooper::LooperAction::Phase::Press});
      return true;

    default:
      return false;
  }
}

juce::CommandID KeybindingManager::getCommandForKeyPress(
    const juce::KeyPress& key) const {
  return commandManager.getKeyMappings()->findCommandForKeyPress(key);
}

juce::String KeybindingManager::getShortcutDescription(
    CommandIDs commandID) const {
  const auto presses =
      commandManager.getKeyMappings()->getKeyPressesAssignedToCommand(
          commandID);
  if (presses.size() > 0) return presses.getFirst().getTextDescription();
  const auto def = getDefaultKeyPress(commandID, activePreset);
  return def.isValid() ? def.getTextDescription() : juce::String();
}

juce::CommandID KeybindingManager::findConflict(
    const juce::KeyPress& key, juce::CommandID excludingCommand) const {
  if (!key.isValid()) return 0;
  const auto existing =
      commandManager.getKeyMappings()->findCommandForKeyPress(key);
  if (existing != 0 && existing != excludingCommand) return existing;
  return 0;
}

void KeybindingManager::registerLoopTrack(int trackIndex,
                                          LoopTrackComponent* component) {
  if (component == nullptr || trackIndex < 0 || trackIndex >= 5) return;
  trackComponents[trackIndex] = component;
}

void KeybindingManager::saveKeyMappings() {
  juce::File settingsDir =
      settingsDirectoryOverride != juce::File()
          ? settingsDirectoryOverride
          : SettingsManager::getDefaultSettingsDirectory();

  if (!settingsDir.exists()) settingsDir.createDirectory();
  exportKeyMappings(settingsDir.getChildFile("KeyMappings.xml"));
}

void KeybindingManager::loadKeyMappings() {
  juce::File settingsDir =
      settingsDirectoryOverride != juce::File()
          ? settingsDirectoryOverride
          : SettingsManager::getDefaultSettingsDirectory();
  juce::File keyMappingsFile = settingsDir.getChildFile("KeyMappings.xml");

  if (keyMappingsFile.exists()) {
    importKeyMappings(keyMappingsFile);
  }
}

bool KeybindingManager::exportKeyMappings(const juce::File& file) const {
  std::unique_ptr<juce::XmlElement> xml(
      commandManager.getKeyMappings()->createXml(true));
  if (xml == nullptr) return false;
  xml->setAttribute("preset",
                    activePreset == LayoutPreset::QWERTY ? "QWERTY" : "QWERTZ");
  return xml->writeTo(file);
}

bool KeybindingManager::importKeyMappings(const juce::File& file) {
  if (!file.existsAsFile()) return false;
  std::unique_ptr<juce::XmlElement> xml(juce::XmlDocument::parse(file));
  if (xml == nullptr) return false;
  const auto presetAttr = xml->getStringAttribute("preset");
  if (presetAttr.equalsIgnoreCase("QWERTY"))
    activePreset = LayoutPreset::QWERTY;
  else if (presetAttr.equalsIgnoreCase("QWERTZ"))
    activePreset = LayoutPreset::QWERTZ;
  commandManager.getKeyMappings()->restoreFromXml(*xml);
  return true;
}

void KeybindingManager::applyPreset(LayoutPreset preset) {
  activePreset = preset;
  auto* mappings = commandManager.getKeyMappings();
  mappings->resetToDefaultMappings();
  mappings->clearAllKeyPresses();

  juce::Array<juce::CommandID> commands;
  collectAllCommandIDs(commands);
  for (auto cmd : commands) {
    const auto kp = getDefaultKeyPress(static_cast<CommandIDs>(cmd), preset);
    if (kp.isValid()) mappings->addKeyPress(cmd, kp);
  }

  holdTimeSeconds = SettingsManager::Defaults::buttonHoldDuration;
  saveKeyMappings();
}

void KeybindingManager::resetToDefaults() { applyPreset(activePreset); }
