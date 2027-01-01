#include "KeybindingManager.h"

#include "MainComponent.h"
#include "UI/LoopTrackComponent.h"

KeybindingManager::KeybindingManager(MainComponent& mainComp,
                                     const juce::File& customSettingsDir)
    : mainComponent(mainComp), settingsDirectoryOverride(customSettingsDir) {
  // Try-catch to handle any exceptions during command registration
  try {
    // Register this as the first command target
    commandManager.registerAllCommandsForTarget(this);

    // Load previously saved key mappings if available
    loadKeyMappings();
  } catch (const std::exception& e) {
    // Log the exception for debugging
    DBG("Exception during KeybindingManager initialization: " +
        juce::String(e.what()));

    // Fall back to safer initialization
    juce::Array<juce::CommandID> commands;
    getAllCommands(commands);
    for (auto cmd : commands) {
      // Manually register each command with minimal info
      juce::ApplicationCommandInfo info(cmd);
      info.setInfo(getCommandName((CommandIDs)cmd), "", "", 0);
      commandManager.registerCommand(info);
    }
  }
}

KeybindingManager::~KeybindingManager() {
  // Save key mappings when destroyed
  saveKeyMappings();
}

juce::ApplicationCommandTarget* KeybindingManager::getNextCommandTarget() {
  // Return main component as the next command target
  return &mainComponent;
}

void KeybindingManager::getAllCommands(juce::Array<juce::CommandID>& commands) {
  // Add global commands
  commands.add(inputEdit);
  commands.add(trackEdit);
  commands.add(menuButton);
  commands.add(loopMenuButton);
  commands.add(enterMenuButton);
  commands.add(exitMenuButton);

  // Add FX control commands
  commands.add(inputFXIncButton);
  commands.add(inputFXDecButton);
  commands.add(trackFXIncButton);
  commands.add(trackFXDecButton);
  commands.add(menuValueIncButton);
  commands.add(menuValueDecButton);

  // Add Volume control commands
  commands.add(inputVolumeIncButton);
  commands.add(inputVolumeDecButton);
  commands.add(routeVolumeIncButton);
  commands.add(routeVolumeDecButton);
  commands.add(outputVolumeIncButton);
  commands.add(outputVolumeDecButton);

  // Track edit commands
  commands.add(track1Edit);
  commands.add(track2Edit);
  commands.add(track3Edit);
  commands.add(track4Edit);
  commands.add(track5Edit);

  commands.add(track1FX);
  commands.add(track1Loop);
  commands.add(track1Stop);
  commands.add(track1Undo);

  commands.add(track2FX);
  commands.add(track2Loop);
  commands.add(track2Stop);
  commands.add(track2Undo);

  commands.add(track3FX);
  commands.add(track3Loop);
  commands.add(track3Stop);
  commands.add(track3Undo);

  commands.add(track4FX);
  commands.add(track4Loop);
  commands.add(track4Stop);
  commands.add(track4Undo);

  commands.add(track5FX);
  commands.add(track5Loop);
  commands.add(track5Stop);
  commands.add(track5Undo);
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

    // Add names for FX control commands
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

    // Add Volume control command names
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
      return "Track 1 Edit";
    case track1Loop:
      return "Track 1 Play";
    case track1Stop:
      return "Track 1 Stop";
    case track1Undo:
      return "Track 1 Undo";

    case track2FX:
      return "Track 2 Edit";
    case track2Loop:
      return "Track 2 Play";
    case track2Stop:
      return "Track 2 Stop";
    case track2Undo:
      return "Track 2 Undo";

    case track3FX:
      return "Track 3 Edit";
    case track3Loop:
      return "Track 3 Play";
    case track3Stop:
      return "Track 3 Stop";
    case track3Undo:
      return "Track 3 Undo";

    case track4FX:
      return "Track 4 Edit";
    case track4Loop:
      return "Track 4 Play";
    case track4Stop:
      return "Track 4 Stop";
    case track4Undo:
      return "Track 4 Undo";

    case track5FX:
      return "Track 5 Edit";
    case track5Loop:
      return "Track 5 Play";
    case track5Stop:
      return "Track 5 Stop";
    case track5Undo:
      return "Track 5 Undo";
    default:
      return "Unknown Command";
  }
}

juce::KeyPress KeybindingManager::getDefaultKeyPress(CommandIDs commandID) {
  // First, add safety check to catch any invalid or unhandled command IDs
  if (commandID < inputEdit || commandID > track5Undo) {
    // If the commandID is out of the expected range, log and return empty
    // KeyPress
    DBG("Warning: Attempt to get default key press for unknown command ID: " +
        juce::String(commandID));
    return juce::KeyPress();
  }

  switch (commandID) {
    // Global defaults
    case inputEdit:
      return juce::KeyPress('1');
    case inputFXIncButton:
      return juce::KeyPress(juce::KeyPress::F2Key);
    case inputFXDecButton:
      return juce::KeyPress(juce::KeyPress::F1Key);

    case trackEdit:
      return juce::KeyPress(223);  // ß = #df
    case trackFXIncButton:
      return juce::KeyPress(juce::KeyPress::F11Key);
    case trackFXDecButton:
      return juce::KeyPress(juce::KeyPress::F10Key);

    case menuButton:
      return juce::KeyPress(252);  // ü = #fc
    case loopMenuButton:
      return juce::KeyPress(228);  // ä = #e4
    case enterMenuButton:
      return juce::KeyPress(juce::KeyPress::returnKey);
    case exitMenuButton:
      return juce::KeyPress(juce::KeyPress::backspaceKey);
    case menuValueIncButton:
      return juce::KeyPress('+');
    case menuValueDecButton:
      return juce::KeyPress('#');

    case inputVolumeIncButton:
      return juce::KeyPress(juce::KeyPress::F5Key, ModifierKeys::shiftModifier,
                            0);
    case inputVolumeDecButton:
      return juce::KeyPress(juce::KeyPress::F4Key, ModifierKeys::shiftModifier,
                            0);
    case routeVolumeIncButton:
      return juce::KeyPress(juce::KeyPress::F5Key);
    case routeVolumeDecButton:
      return juce::KeyPress(juce::KeyPress::F4Key);
    case outputVolumeIncButton:
      return juce::KeyPress(juce::KeyPress::F8Key);
    case outputVolumeDecButton:
      return juce::KeyPress(juce::KeyPress::F7Key);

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

    // Track fx defaults (w, r, z, i, p)
    case track1FX:
      return juce::KeyPress('w');
    case track2FX:
      return juce::KeyPress('r');
    case track3FX:
      return juce::KeyPress('z');
    case track4FX:
      return juce::KeyPress('i');
    case track5FX:
      return juce::KeyPress('p');

    // Track loop defaults (y, c, b, m, .)
    case track1Loop:
      return juce::KeyPress('y');
    case track2Loop:
      return juce::KeyPress('c');
    case track3Loop:
      return juce::KeyPress('b');
    case track4Loop:
      return juce::KeyPress('m');
    case track5Loop:
      return juce::KeyPress('.');

    // Track stop defaults (s, f, h, k, ö)
    case track1Stop:
      return juce::KeyPress('s');
    case track2Stop:
      return juce::KeyPress('f');
    case track3Stop:
      return juce::KeyPress('h');
    case track4Stop:
      return juce::KeyPress('k');
    case track5Stop:
      return juce::KeyPress(246);  // ö = #f6

    // Track undo defaults (a, d, g, j, L)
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

    default:
      // Fall through protection - should never happen due to range check above
      DBG("Warning: Command ID " + juce::String(commandID) +
          " not handled in switch");
      return juce::KeyPress();
  }
}

void KeybindingManager::getCommandInfo(juce::CommandID commandID,
                                       juce::ApplicationCommandInfo& result) {
  // Set up info for each command
  switch (commandID) {
    case inputEdit:
      result.setInfo(getCommandName((CommandIDs)commandID),
                     "Toggle input edit mode", "Global", 0);
      result.addDefaultKeypress(
          getDefaultKeyPress((CommandIDs)commandID).getKeyCode(),
          getDefaultKeyPress((CommandIDs)commandID).getModifiers());
      break;

    case trackEdit:
      result.setInfo(getCommandName((CommandIDs)commandID),
                     "Toggle track edit mode", "Global", 0);
      result.addDefaultKeypress(
          getDefaultKeyPress((CommandIDs)commandID).getKeyCode(),
          getDefaultKeyPress((CommandIDs)commandID).getModifiers());
      break;

    case menuButton:
      result.setInfo(getCommandName((CommandIDs)commandID), "Open main menu",
                     "Global", 0);
      result.addDefaultKeypress(
          getDefaultKeyPress((CommandIDs)commandID).getKeyCode(),
          getDefaultKeyPress((CommandIDs)commandID).getModifiers());
      break;

    case loopMenuButton:
      result.setInfo(getCommandName((CommandIDs)commandID), "Open loop menu",
                     "Global", 0);
      result.addDefaultKeypress(
          getDefaultKeyPress((CommandIDs)commandID).getKeyCode(),
          getDefaultKeyPress((CommandIDs)commandID).getModifiers());
      break;

    case enterMenuButton:
      result.setInfo(getCommandName((CommandIDs)commandID), "Confirm selection",
                     "Global", 0);
      result.addDefaultKeypress(
          getDefaultKeyPress((CommandIDs)commandID).getKeyCode(),
          getDefaultKeyPress((CommandIDs)commandID).getModifiers());
      break;

    case exitMenuButton:
      result.setInfo(getCommandName((CommandIDs)commandID), "Exit current menu",
                     "Global", 0);
      result.addDefaultKeypress(
          getDefaultKeyPress((CommandIDs)commandID).getKeyCode(),
          getDefaultKeyPress((CommandIDs)commandID).getModifiers());
      break;

    // Add info for FX control commands
    case inputFXIncButton:
      result.setInfo(getCommandName((CommandIDs)commandID),
                     "Increase current input FX parameter", "FX Control", 0);
      result.addDefaultKeypress(
          getDefaultKeyPress((CommandIDs)commandID).getKeyCode(),
          getDefaultKeyPress((CommandIDs)commandID).getModifiers());
      break;

    case inputFXDecButton:
      result.setInfo(getCommandName((CommandIDs)commandID),
                     "Decrease current input FX parameter", "FX Control", 0);
      result.addDefaultKeypress(
          getDefaultKeyPress((CommandIDs)commandID).getKeyCode(),
          getDefaultKeyPress((CommandIDs)commandID).getModifiers());
      break;

    case trackFXIncButton:
      result.setInfo(getCommandName((CommandIDs)commandID),
                     "Increase current track FX parameter", "FX Control", 0);
      result.addDefaultKeypress(
          getDefaultKeyPress((CommandIDs)commandID).getKeyCode(),
          getDefaultKeyPress((CommandIDs)commandID).getModifiers());
      break;

    case trackFXDecButton:
      result.setInfo(getCommandName((CommandIDs)commandID),
                     "Decrease current track FX parameter", "FX Control", 0);
      result.addDefaultKeypress(
          getDefaultKeyPress((CommandIDs)commandID).getKeyCode(),
          getDefaultKeyPress((CommandIDs)commandID).getModifiers());
      break;

    // Add info for menu value adjustment commands
    case menuValueIncButton:
      result.setInfo(getCommandName((CommandIDs)commandID),
                     "Increase current menu parameter value", "FX Control", 0);
      result.addDefaultKeypress(
          getDefaultKeyPress((CommandIDs)commandID).getKeyCode(),
          getDefaultKeyPress((CommandIDs)commandID).getModifiers());
      break;

    case menuValueDecButton:
      result.setInfo(getCommandName((CommandIDs)commandID),
                     "Decrease current menu parameter value", "FX Control", 0);
      result.addDefaultKeypress(
          getDefaultKeyPress((CommandIDs)commandID).getKeyCode(),
          getDefaultKeyPress((CommandIDs)commandID).getModifiers());
      break;

    // Volume Control commands
    case inputVolumeIncButton:
      result.setInfo(getCommandName((CommandIDs)commandID),
                     "Increase input volume", "Volume Control", 0);
      result.addDefaultKeypress(
          getDefaultKeyPress((CommandIDs)commandID).getKeyCode(),
          getDefaultKeyPress((CommandIDs)commandID).getModifiers());
      break;

    case inputVolumeDecButton:
      result.setInfo(getCommandName((CommandIDs)commandID),
                     "Decrease input volume", "Volume Control", 0);
      result.addDefaultKeypress(
          getDefaultKeyPress((CommandIDs)commandID).getKeyCode(),
          getDefaultKeyPress((CommandIDs)commandID).getModifiers());
      break;

    case routeVolumeIncButton:
      result.setInfo(getCommandName((CommandIDs)commandID),
                     "Increase input route volume", "Volume Control", 0);
      result.addDefaultKeypress(
          getDefaultKeyPress((CommandIDs)commandID).getKeyCode(),
          getDefaultKeyPress((CommandIDs)commandID).getModifiers());
      break;

    case routeVolumeDecButton:
      result.setInfo(getCommandName((CommandIDs)commandID),
                     "Decrease input route volume", "Volume Control", 0);
      result.addDefaultKeypress(
          getDefaultKeyPress((CommandIDs)commandID).getKeyCode(),
          getDefaultKeyPress((CommandIDs)commandID).getModifiers());
      break;

    case outputVolumeIncButton:
      result.setInfo(getCommandName((CommandIDs)commandID),
                     "Increase output volume", "Volume Control", 0);
      result.addDefaultKeypress(
          getDefaultKeyPress((CommandIDs)commandID).getKeyCode(),
          getDefaultKeyPress((CommandIDs)commandID).getModifiers());
      break;

    case outputVolumeDecButton:
      result.setInfo(getCommandName((CommandIDs)commandID),
                     "Decrease output volume", "Volume Control", 0);
      result.addDefaultKeypress(
          getDefaultKeyPress((CommandIDs)commandID).getKeyCode(),
          getDefaultKeyPress((CommandIDs)commandID).getModifiers());
      break;

    // Track commands
    case track1Edit:
    case track2Edit:
    case track3Edit:
    case track4Edit:
    case track5Edit:
      result.setInfo(getCommandName((CommandIDs)commandID),
                     "Edit settings for this track", "Track", 0);
      result.addDefaultKeypress(
          getDefaultKeyPress((CommandIDs)commandID).getKeyCode(),
          getDefaultKeyPress((CommandIDs)commandID).getModifiers());
      break;

    case track1FX:
    case track2FX:
    case track3FX:
    case track4FX:
    case track5FX:
      result.setInfo(getCommandName((CommandIDs)commandID),
                     "Toggle edit mode for this track", "Track", 0);
      result.addDefaultKeypress(
          getDefaultKeyPress((CommandIDs)commandID).getKeyCode(),
          getDefaultKeyPress((CommandIDs)commandID).getModifiers());
      break;

    case track1Loop:
    case track2Loop:
    case track3Loop:
    case track4Loop:
    case track5Loop:
      result.setInfo(getCommandName((CommandIDs)commandID),
                     "Play/Record this track", "Track", 0);
      result.addDefaultKeypress(
          getDefaultKeyPress((CommandIDs)commandID).getKeyCode(),
          getDefaultKeyPress((CommandIDs)commandID).getModifiers());
      break;

    // Track stop commands (new)
    case track1Stop:
    case track2Stop:
    case track3Stop:
    case track4Stop:
    case track5Stop:
      result.setInfo(getCommandName((CommandIDs)commandID),
                     "Stop this track (hold to clear)", "Track", 0);
      result.addDefaultKeypress(
          getDefaultKeyPress((CommandIDs)commandID).getKeyCode(),
          getDefaultKeyPress((CommandIDs)commandID).getModifiers());
      break;

    // Track undo commands (new)
    case track1Undo:
    case track2Undo:
    case track3Undo:
    case track4Undo:
    case track5Undo:
      result.setInfo(getCommandName((CommandIDs)commandID),
                     "Undo last overdub (hold to reset params)", "Track", 0);
      result.addDefaultKeypress(
          getDefaultKeyPress((CommandIDs)commandID).getKeyCode(),
          getDefaultKeyPress((CommandIDs)commandID).getModifiers());
      break;

    default:
      break;
  }
}

bool KeybindingManager::perform(
    const juce::ApplicationCommandTarget::InvocationInfo& info) {
  // Get track index based on command ID (if applicable)
  int trackIndex = -1;

  if (info.commandID >= track1Edit && info.commandID <= track5Undo) {
    trackIndex = (info.commandID - track1Edit) /
                 16;  // Use math to determine track index (0-4)
  }
  DBG("KeybindingManager: Performing command " + juce::String(info.commandID) +
      " for track index " + juce::String(trackIndex) + " with key " +
      juce::String(track1Edit + 16 * trackIndex));

  // Handle commands
  switch (info.commandID) {
    case inputEdit:
      // Handle input edit button press
      mainComponent.getInputController()->handleInputEditAction(info.isKeyDown);
      return true;

    case trackEdit:
      // Handle track edit button press
      mainComponent.getInputController()->handleTrackEditAction(info.isKeyDown);
      return true;

    case menuButton:
      // Handle menu button press
      mainComponent.getInputController()->handleMenuAction(info.isKeyDown);
      return true;

    case loopMenuButton:
      // Handle loop menu button press
      mainComponent.getInputController()->handleLoopMenuAction(info.isKeyDown);
      return true;

    case enterMenuButton:
      // Handle enter button press
      mainComponent.getInputController()->handleEnterAction(info.isKeyDown);
      return true;

    case exitMenuButton:
      // Handle exit button press
      mainComponent.getInputController()->handleExitAction(info.isKeyDown);
      return true;

    // Add handling for FX control commands
    case inputFXIncButton:
      // Handle input FX parameter increment
      mainComponent.getInputController()->handleInputFXIncAction(
          info.isKeyDown);
      return true;

    case inputFXDecButton:
      // Handle input FX parameter decrement
      mainComponent.getInputController()->handleInputFXDecAction(
          info.isKeyDown);
      return true;

    case trackFXIncButton:
      // Handle track FX parameter increment
      mainComponent.getInputController()->handleTrackFXIncAction(
          info.isKeyDown);
      return true;

    case trackFXDecButton:
      // Handle track FX parameter decrement
      mainComponent.getInputController()->handleTrackFXDecAction(
          info.isKeyDown);
      return true;

    // Add handling for menu value adjustment commands
    case menuValueIncButton:
      // Handle menu value increment
      mainComponent.getInputController()->handleValueIncAction(info.isKeyDown);
      return true;

    case menuValueDecButton:
      // Handle menu value decrement
      mainComponent.getInputController()->handleValueDecAction(info.isKeyDown);
      return true;

    // Volume control commands
    case inputVolumeIncButton:
      // Handle input volume increment
      mainComponent.getInputController()->handleInputVolumeIncAction(
          info.isKeyDown);
      return true;

    case inputVolumeDecButton:
      // Handle input volume decrement
      mainComponent.getInputController()->handleInputVolumeDecAction(
          info.isKeyDown);
      return true;

    case routeVolumeIncButton:
      // Handle input route volume increment
      mainComponent.getInputController()->handleRouteVolumeIncAction(
          info.isKeyDown);
      return true;

    case routeVolumeDecButton:
      // Handle input route volume decrement
      mainComponent.getInputController()->handleRouteVolumeDecAction(
          info.isKeyDown);
      return true;

    case outputVolumeIncButton:
      // Handle output volume increment
      mainComponent.getInputController()->handleOutputVolumeIncAction(
          info.isKeyDown);
      return true;

    case outputVolumeDecButton:
      // Handle output volume decrement
      mainComponent.getInputController()->handleOutputVolumeDecAction(
          info.isKeyDown);
      return true;

    // Track edit commands
    case track1Edit:
    case track2Edit:
    case track3Edit:
    case track4Edit:
    case track5Edit:
      if (trackComponents.count(trackIndex) > 0 &&
          trackComponents[trackIndex] != nullptr)
        trackComponents[trackIndex]->handleEditAction(info.isKeyDown);
      return true;

    // Track fx commands
    case track1FX:
    case track2FX:
    case track3FX:
    case track4FX:
    case track5FX:
      if (trackComponents.count(trackIndex) > 0 &&
          trackComponents[trackIndex] != nullptr)
        trackComponents[trackIndex]->handleFXAction(info.isKeyDown);
      return true;

    // Track loop commands
    case track1Loop:
    case track2Loop:
    case track3Loop:
    case track4Loop:
    case track5Loop:
      if (trackComponents.count(trackIndex) > 0 &&
          trackComponents[trackIndex] != nullptr)
        trackComponents[trackIndex]->handleLoopAction(info.isKeyDown);
      return true;

    // Track stop commands (new)
    case track1Stop:
    case track2Stop:
    case track3Stop:
    case track4Stop:
    case track5Stop:
      if (trackComponents.count(trackIndex) > 0 &&
          trackComponents[trackIndex] != nullptr)
        trackComponents[trackIndex]->handleStopAction(info.isKeyDown);
      return true;

    // Track undo commands (new)
    case track1Undo:
    case track2Undo:
    case track3Undo:
    case track4Undo:
    case track5Undo:
      if (trackComponents.count(trackIndex) > 0 &&
          trackComponents[trackIndex] != nullptr)
        trackComponents[trackIndex]->handleUndoAction(info.isKeyDown);
      return true;
  }

  return false;
}

juce::CommandID KeybindingManager::getCommandForKeyPress(
    const juce::KeyPress& key) const {
  // Check if this key press is mapped to any of our commands
  return commandManager.getKeyMappings()->findCommandForKeyPress(key);
}

void KeybindingManager::registerLoopTrack(int trackIndex,
                                          LoopTrackComponent* component) {
  // Safety check for null component
  if (component == nullptr) {
    juce::Logger::writeToLog(
        "KeybindingManager: ERROR - Attempt to register nullptr for track " +
        juce::String(trackIndex));
    return;
  }

  // Safety check for valid track index
  if (trackIndex < 0 || trackIndex >= 5) {
    juce::Logger::writeToLog("KeybindingManager: ERROR - Invalid track index " +
                             juce::String(trackIndex));
    return;
  }

  // Check if the entry already exists
  if (trackComponents.count(trackIndex) > 0) {
    // Update existing entry safely
    juce::Logger::writeToLog(
        "KeybindingManager: Updating registration for track " +
        juce::String(trackIndex));
    trackComponents[trackIndex] = component;
  } else {
    // Insert new entry
    juce::Logger::writeToLog("KeybindingManager: Registering track " +
                             juce::String(trackIndex) + " with component " +
                             juce::String::toHexString((int64_t)component));
    trackComponents.insert(std::make_pair(trackIndex, component));
  }
}

void KeybindingManager::saveKeyMappings() {
  // Create settings directory if it doesn't exist
  juce::File settingsDir =
      settingsDirectoryOverride != juce::File()
          ? settingsDirectoryOverride
          : juce::File::getSpecialLocation(
                juce::File::userApplicationDataDirectory)
                .getChildFile("VirtualLooper");

  if (!settingsDir.exists()) settingsDir.createDirectory();

  // Save the key mappings to a file
  juce::File keyMappingsFile = settingsDir.getChildFile("KeyMappings.xml");

  std::unique_ptr<juce::XmlElement> xml(
      commandManager.getKeyMappings()->createXml(true));
  if (xml != nullptr) xml->writeTo(keyMappingsFile);
}

void KeybindingManager::loadKeyMappings() {
  // Try to load key mappings from file
  juce::File settingsDir =
      settingsDirectoryOverride != juce::File()
          ? settingsDirectoryOverride
          : juce::File::getSpecialLocation(
                juce::File::userApplicationDataDirectory)
                .getChildFile("VirtualLooper");
  juce::File keyMappingsFile = settingsDir.getChildFile("KeyMappings.xml");

  if (keyMappingsFile.exists()) {
    std::unique_ptr<juce::XmlElement> xml(
        juce::XmlDocument::parse(keyMappingsFile));
    if (xml != nullptr) commandManager.getKeyMappings()->restoreFromXml(*xml);
  }
}

void KeybindingManager::resetToDefaults() {
  // Clear existing key mappings
  commandManager.getKeyMappings()->resetToDefaultMappings();

  // Add our custom default mappings
  commandManager.getKeyMappings()->clearAllKeyPresses();

  // Set up default key mappings for global commands
  commandManager.getKeyMappings()->addKeyPress(inputEdit,
                                               getDefaultKeyPress(inputEdit));
  commandManager.getKeyMappings()->addKeyPress(trackEdit,
                                               getDefaultKeyPress(trackEdit));
  commandManager.getKeyMappings()->addKeyPress(menuButton,
                                               getDefaultKeyPress(menuButton));
  commandManager.getKeyMappings()->addKeyPress(
      loopMenuButton, getDefaultKeyPress(loopMenuButton));
  commandManager.getKeyMappings()->addKeyPress(
      enterMenuButton, getDefaultKeyPress(enterMenuButton));
  commandManager.getKeyMappings()->addKeyPress(
      exitMenuButton, getDefaultKeyPress(exitMenuButton));

  // Set up default key mappings for FX control commands
  commandManager.getKeyMappings()->addKeyPress(
      inputFXIncButton, getDefaultKeyPress(inputFXIncButton));
  commandManager.getKeyMappings()->addKeyPress(
      inputFXDecButton, getDefaultKeyPress(inputFXDecButton));
  commandManager.getKeyMappings()->addKeyPress(
      trackFXIncButton, getDefaultKeyPress(trackFXIncButton));
  commandManager.getKeyMappings()->addKeyPress(
      trackFXDecButton, getDefaultKeyPress(trackFXDecButton));
  commandManager.getKeyMappings()->addKeyPress(
      menuValueIncButton, getDefaultKeyPress(menuValueIncButton));
  commandManager.getKeyMappings()->addKeyPress(
      menuValueDecButton, getDefaultKeyPress(menuValueDecButton));

  // Set up default key mappings for Volume control commands
  commandManager.getKeyMappings()->addKeyPress(
      inputVolumeIncButton, getDefaultKeyPress(inputVolumeIncButton));
  commandManager.getKeyMappings()->addKeyPress(
      inputVolumeDecButton, getDefaultKeyPress(inputVolumeDecButton));
  commandManager.getKeyMappings()->addKeyPress(
      routeVolumeIncButton, getDefaultKeyPress(routeVolumeIncButton));
  commandManager.getKeyMappings()->addKeyPress(
      routeVolumeDecButton, getDefaultKeyPress(routeVolumeDecButton));
  commandManager.getKeyMappings()->addKeyPress(
      outputVolumeIncButton, getDefaultKeyPress(outputVolumeIncButton));
  commandManager.getKeyMappings()->addKeyPress(
      outputVolumeDecButton, getDefaultKeyPress(outputVolumeDecButton));

  // Set up default key mappings for track commands
  // Track Edit commands
  commandManager.getKeyMappings()->addKeyPress(track1Edit,
                                               getDefaultKeyPress(track1Edit));
  commandManager.getKeyMappings()->addKeyPress(track2Edit,
                                               getDefaultKeyPress(track2Edit));
  commandManager.getKeyMappings()->addKeyPress(track3Edit,
                                               getDefaultKeyPress(track3Edit));
  commandManager.getKeyMappings()->addKeyPress(track4Edit,
                                               getDefaultKeyPress(track4Edit));
  commandManager.getKeyMappings()->addKeyPress(track5Edit,
                                               getDefaultKeyPress(track5Edit));

  // Track FX commands
  commandManager.getKeyMappings()->addKeyPress(track1FX,
                                               getDefaultKeyPress(track1FX));
  commandManager.getKeyMappings()->addKeyPress(track2FX,
                                               getDefaultKeyPress(track2FX));
  commandManager.getKeyMappings()->addKeyPress(track3FX,
                                               getDefaultKeyPress(track3FX));
  commandManager.getKeyMappings()->addKeyPress(track4FX,
                                               getDefaultKeyPress(track4FX));
  commandManager.getKeyMappings()->addKeyPress(track5FX,
                                               getDefaultKeyPress(track5FX));

  // Track Loop commands
  commandManager.getKeyMappings()->addKeyPress(track1Loop,
                                               getDefaultKeyPress(track1Loop));
  commandManager.getKeyMappings()->addKeyPress(track2Loop,
                                               getDefaultKeyPress(track2Loop));
  commandManager.getKeyMappings()->addKeyPress(track3Loop,
                                               getDefaultKeyPress(track3Loop));
  commandManager.getKeyMappings()->addKeyPress(track4Loop,
                                               getDefaultKeyPress(track4Loop));
  commandManager.getKeyMappings()->addKeyPress(track5Loop,
                                               getDefaultKeyPress(track5Loop));

  // Track Stop commands (new)
  commandManager.getKeyMappings()->addKeyPress(track1Stop,
                                               getDefaultKeyPress(track1Stop));
  commandManager.getKeyMappings()->addKeyPress(track2Stop,
                                               getDefaultKeyPress(track2Stop));
  commandManager.getKeyMappings()->addKeyPress(track3Stop,
                                               getDefaultKeyPress(track3Stop));
  commandManager.getKeyMappings()->addKeyPress(track4Stop,
                                               getDefaultKeyPress(track4Stop));
  commandManager.getKeyMappings()->addKeyPress(track5Stop,
                                               getDefaultKeyPress(track5Stop));

  // Track Undo commands (new)
  commandManager.getKeyMappings()->addKeyPress(track1Undo,
                                               getDefaultKeyPress(track1Undo));
  commandManager.getKeyMappings()->addKeyPress(track2Undo,
                                               getDefaultKeyPress(track2Undo));
  commandManager.getKeyMappings()->addKeyPress(track3Undo,
                                               getDefaultKeyPress(track3Undo));
  commandManager.getKeyMappings()->addKeyPress(track4Undo,
                                               getDefaultKeyPress(track4Undo));
  commandManager.getKeyMappings()->addKeyPress(track5Undo,
                                               getDefaultKeyPress(track5Undo));

  // Reset hold time
  holdTimeSeconds = 1.0;

  // Save changes
  saveKeyMappings();
}