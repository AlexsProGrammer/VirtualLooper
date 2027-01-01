#include "MidiTab.h"

#include "Theme.h"

namespace {
struct LearnActionOption {
  const char* label;
  VirtualLooper::ActionId id;
  int index;
};

const LearnActionOption kLearnActions[] = {
    {"Selected Track: Record/Play",
     VirtualLooper::ActionId::SelectedTrackRecordPlay, -1},
    {"Selected Track: Stop", VirtualLooper::ActionId::SelectedTrackStop, -1},
    {"Selected Track: Undo", VirtualLooper::ActionId::SelectedTrackUndo, -1},
    {"Selected Track: Redo", VirtualLooper::ActionId::SelectedTrackRedo, -1},
    {"Selected Track: Clear", VirtualLooper::ActionId::SelectedTrackClear, -1},
    {"Selected Track: Mute", VirtualLooper::ActionId::SelectedTrackMute, -1},
    {"Select Next Track", VirtualLooper::ActionId::SelectNextTrack, -1},
    {"Select Prev Track", VirtualLooper::ActionId::SelectPrevTrack, -1},
    {"Start / Stop All", VirtualLooper::ActionId::StartStopAll, -1},
    {"Tap Tempo", VirtualLooper::ActionId::TapTempo, -1},
    {"Metronome Toggle", VirtualLooper::ActionId::MetronomeToggle, -1},
    {"Undo Last", VirtualLooper::ActionId::UndoLast, -1},
    {"Redo Last", VirtualLooper::ActionId::RedoLast, -1},
    {"Panic (Stop All)", VirtualLooper::ActionId::Panic, -1},
    {"Track 1 Record/Play", VirtualLooper::ActionId::TrackRecordPlay, 0},
    {"Track 2 Record/Play", VirtualLooper::ActionId::TrackRecordPlay, 1},
    {"Track 3 Record/Play", VirtualLooper::ActionId::TrackRecordPlay, 2},
    {"Track 4 Record/Play", VirtualLooper::ActionId::TrackRecordPlay, 3},
    {"Track 5 Record/Play", VirtualLooper::ActionId::TrackRecordPlay, 4},
    {"Input FX Slot A", VirtualLooper::ActionId::InputFxSlot, 0},
    {"Input FX Slot B", VirtualLooper::ActionId::InputFxSlot, 1},
    {"Input FX Slot C", VirtualLooper::ActionId::InputFxSlot, 2},
    {"Input FX Slot D", VirtualLooper::ActionId::InputFxSlot, 3},
    {"Track FX Slot A", VirtualLooper::ActionId::TrackFxSlot, 0},
    {"Track FX Slot B", VirtualLooper::ActionId::TrackFxSlot, 1},
    {"Track FX Slot C", VirtualLooper::ActionId::TrackFxSlot, 2},
    {"Track FX Slot D", VirtualLooper::ActionId::TrackFxSlot, 3},
};
}  // namespace

MidiTab::MidiTab(VirtualLooper::MidiMapper& mapperToUse,
                 VirtualLooper::MidiInputManager& inputManagerToUse,
                 SettingsManager& settingsManagerToUse)
    : midiMapper(mapperToUse),
      midiInputManager(inputManagerToUse),
      settingsManager(settingsManagerToUse) {
  setWantsKeyboardFocus(true);

  addAndMakeVisible(deviceLabel);
  addAndMakeVisible(inputDeviceCombo);
  addAndMakeVisible(enableInputToggle);
  addAndMakeVisible(outputDeviceLabel);
  addAndMakeVisible(outputDeviceCombo);

  inputDeviceCombo.onChange = [this]() {
    const int idx = inputDeviceCombo.getSelectedItemIndex();
    const auto devs = midiInputManager.getAvailableInputDevices();
    if (idx >= 0 && idx < static_cast<int>(devs.size())) {
      enableInputToggle.setToggleState(
          midiInputManager.isInputDeviceEnabled(
              devs[static_cast<size_t>(idx)].identifier),
          juce::dontSendNotification);
    }
  };

  enableInputToggle.onClick = [this]() {
    const int idx = inputDeviceCombo.getSelectedItemIndex();
    const auto devs = midiInputManager.getAvailableInputDevices();
    if (idx >= 0 && idx < static_cast<int>(devs.size())) {
      const auto& d = devs[static_cast<size_t>(idx)];
      midiInputManager.setInputDeviceEnabled(d.identifier, d.name,
                                             enableInputToggle.getToggleState());
    }
  };

  outputDeviceCombo.onChange = [this]() {
    const int idx = outputDeviceCombo.getSelectedItemIndex();
    if (idx <= 0) {
      midiInputManager.setOutputDevice({});
      return;
    }
    const auto devs = midiInputManager.getAvailableOutputDevices();
    const int devIdx = idx - 1;
    if (devIdx >= 0 && devIdx < static_cast<int>(devs.size())) {
      midiInputManager.setOutputDevice(
          devs[static_cast<size_t>(devIdx)].identifier);
    }
  };

  const auto currentTable = midiMapper.getMappingTable();

  softTakeoverToggle.setToggleState(currentTable.softTakeoverEnabled,
                                    juce::dontSendNotification);
  softTakeoverToggle.onClick = [this]() {
    midiMapper.setSoftTakeoverEnabled(softTakeoverToggle.getToggleState());
    saveCurrentMappings();
  };
  addAndMakeVisible(softTakeoverToggle);

  clockInToggle.setToggleState(currentTable.clockInEnabled,
                               juce::dontSendNotification);
  clockInToggle.onClick = [this]() {
    midiMapper.setClockInEnabled(clockInToggle.getToggleState());
    saveCurrentMappings();
  };
  addAndMakeVisible(clockInToggle);

  clockOutToggle.setToggleState(currentTable.clockOutEnabled,
                                juce::dontSendNotification);
  clockOutToggle.onClick = [this]() {
    auto tbl = midiMapper.getMappingTable();
    tbl.clockOutEnabled = clockOutToggle.getToggleState();
    midiMapper.setMappingTable(tbl);
    midiInputManager.setClockOutEnabled(tbl.clockOutEnabled);
    saveCurrentMappings();
  };
  addAndMakeVisible(clockOutToggle);

  addAndMakeVisible(debounceLabel);
  debounceSlider.setRange(0.0, 200.0, 1.0);
  debounceSlider.setSliderStyle(juce::Slider::LinearHorizontal);
  debounceSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 22);
  debounceSlider.setValue(currentTable.debounceMs, juce::dontSendNotification);
  debounceSlider.onDragEnd = [this]() {
    midiMapper.setDebounceMs(static_cast<int>(debounceSlider.getValue()));
    saveCurrentMappings();
  };
  addAndMakeVisible(debounceSlider);

  // Table
  mappingsTable.setModel(this);
  mappingsTable.setColour(juce::ListBox::backgroundColourId,
                          Theme::Colors::bgPanelDown);
  auto& header = mappingsTable.getHeader();
  header.addColumn("Device", ColDevice, 140);
  header.addColumn("Trigger", ColTrigger, 120);
  header.addColumn("Mode", ColMode, 110);
  header.addColumn("Action / Target", ColTarget, 200);
  header.addColumn("Conflict", ColConflict, 80);
  addAndMakeVisible(mappingsTable);

  // Action selector + buttons
  int itemId = 1;
  for (const auto& opt : kLearnActions) {
    learnActionCombo.addItem(opt.label, itemId++);
  }
  learnActionCombo.setSelectedId(1, juce::dontSendNotification);
  addAndMakeVisible(learnActionCombo);

  learnButton.onClick = [this]() {
    if (midiMapper.isLearning()) {
      midiMapper.cancelLearn();
      learnButton.setButtonText("Learn MIDI");
    } else {
      startLearnForSelectedAction();
    }
  };
  addAndMakeVisible(learnButton);

  deleteButton.onClick = [this]() {
    const int row = mappingsTable.getSelectedRow();
    auto tbl = midiMapper.getMappingTable();
    if (row >= 0 && row < static_cast<int>(tbl.mappings.size())) {
      tbl.mappings.erase(tbl.mappings.begin() + row);
      midiMapper.setMappingTable(tbl);
      saveCurrentMappings();
      refreshMappingsTable();
    }
  };
  addAndMakeVisible(deleteButton);

  footTemplateButton.onClick = [this]() {
    auto tbl = VirtualLooper::createFootControllerTemplate();
    tbl.debounceMs = static_cast<int>(debounceSlider.getValue());
    tbl.softTakeoverEnabled = softTakeoverToggle.getToggleState();
    midiMapper.setMappingTable(tbl);
    saveCurrentMappings();
    refreshMappingsTable();
  };
  addAndMakeVisible(footTemplateButton);

  knobTemplateButton.onClick = [this]() {
    auto tbl = midiMapper.getMappingTable();
    const auto knobTbl = VirtualLooper::createKnobControllerTemplate();
    tbl.mappings.insert(tbl.mappings.end(), knobTbl.mappings.begin(),
                        knobTbl.mappings.end());
    midiMapper.setMappingTable(tbl);
    saveCurrentMappings();
    refreshMappingsTable();
  };
  addAndMakeVisible(knobTemplateButton);

  importButton.onClick = [this]() { importMappings(); };
  addAndMakeVisible(importButton);

  exportButton.onClick = [this]() { exportMappings(); };
  addAndMakeVisible(exportButton);

  resetButton.onClick = [this]() {
    midiMapper.resetToDefaults();
    saveCurrentMappings();
    refreshMappingsTable();
  };
  addAndMakeVisible(resetButton);

  // Monitor
  addAndMakeVisible(monitorLabel);
  monitorText.setMultiLine(true);
  monitorText.setReadOnly(true);
  monitorText.setScrollbarsShown(true);
  monitorText.setFont(juce::Font(juce::Font::getDefaultMonospacedFontName(),
                                 12.0f, juce::Font::plain));
  addAndMakeVisible(monitorText);

  refreshDeviceLists();
  refreshMappingsTable();
  refreshMonitorText();
  startTimer(150);
}

MidiTab::~MidiTab() {
  stopTimer();
  midiMapper.cancelLearn();
}

void MidiTab::paint(juce::Graphics& g) { g.fillAll(Theme::Colors::bgPanel); }

void MidiTab::resized() {
  auto area = getLocalBounds().reduced(10);

  // Row 1: MIDI Input / Output devices
  auto devRow = area.removeFromTop(26);
  deviceLabel.setBounds(devRow.removeFromLeft(78));
  inputDeviceCombo.setBounds(devRow.removeFromLeft(190));
  devRow.removeFromLeft(6);
  enableInputToggle.setBounds(devRow.removeFromLeft(80));
  devRow.removeFromLeft(12);
  outputDeviceLabel.setBounds(devRow.removeFromLeft(88));
  outputDeviceCombo.setBounds(devRow);

  area.removeFromTop(6);

  // Row 2: Options
  auto optRow = area.removeFromTop(26);
  softTakeoverToggle.setBounds(optRow.removeFromLeft(120));
  clockInToggle.setBounds(optRow.removeFromLeft(90));
  clockOutToggle.setBounds(optRow.removeFromLeft(95));
  debounceLabel.setBounds(optRow.removeFromLeft(105));
  debounceSlider.setBounds(optRow.removeFromLeft(180));

  area.removeFromTop(8);

  // Bottom: Monitor
  auto monitorArea = area.removeFromBottom(120);
  monitorLabel.setBounds(monitorArea.removeFromTop(20));
  monitorText.setBounds(monitorArea);

  area.removeFromTop(4);
  area.removeFromBottom(6);

  // Action bar above monitor
  auto actionRow = area.removeFromBottom(28);
  learnActionCombo.setBounds(actionRow.removeFromLeft(220));
  actionRow.removeFromLeft(6);
  learnButton.setBounds(actionRow.removeFromLeft(110));
  actionRow.removeFromLeft(6);
  deleteButton.setBounds(actionRow.removeFromLeft(70));
  actionRow.removeFromLeft(6);
  footTemplateButton.setBounds(actionRow.removeFromLeft(100));
  actionRow.removeFromLeft(6);
  knobTemplateButton.setBounds(actionRow.removeFromLeft(100));

  area.removeFromBottom(6);

  auto ioRow = area.removeFromBottom(26);
  importButton.setBounds(ioRow.removeFromLeft(90));
  ioRow.removeFromLeft(6);
  exportButton.setBounds(ioRow.removeFromLeft(90));
  ioRow.removeFromLeft(6);
  resetButton.setBounds(ioRow.removeFromLeft(80));

  area.removeFromBottom(6);
  mappingsTable.setBounds(area);
}

void MidiTab::timerCallback() {
  const double nowMs = juce::Time::getMillisecondCounterHiRes();
  midiMapper.pollLearn(nowMs);
  if (midiMapper.isLearning()) {
    const int secs = static_cast<int>(
        std::ceil(midiMapper.getLearnRemainingSeconds(nowMs)));
    learnButton.setButtonText("Cancel (" + juce::String(secs) + "s)");
  } else if (learnButton.getButtonText() != "Learn MIDI") {
    learnButton.setButtonText("Learn MIDI");
  }
  refreshMonitorText();
}

bool MidiTab::keyPressed(const juce::KeyPress& key) {
  if (key == juce::KeyPress::escapeKey && midiMapper.isLearning()) {
    midiMapper.cancelLearn();
    learnButton.setButtonText("Learn MIDI");
    return true;
  }
  return false;
}

int MidiTab::getNumRows() { return static_cast<int>(displayedMappings.size()); }

void MidiTab::paintRowBackground(juce::Graphics& g, int rowNumber,
                                 int /*width*/, int /*height*/,
                                 bool rowIsSelected) {
  if (rowIsSelected)
    g.fillAll(Theme::Colors::accent.withAlpha(0.25f));
  else if (rowNumber >= 0 &&
           static_cast<size_t>(rowNumber) < rowHasConflict.size() &&
           rowHasConflict[static_cast<size_t>(rowNumber)])
    g.fillAll(juce::Colours::orange.withAlpha(0.15f));
  else if (rowNumber % 2 == 1)
    g.fillAll(Theme::Colors::bgPanel.brighter(0.03f));
}

void MidiTab::paintCell(juce::Graphics& g, int rowNumber, int columnId,
                        int width, int height, bool /*rowIsSelected*/) {
  if (rowNumber < 0 ||
      static_cast<size_t>(rowNumber) >= displayedMappings.size())
    return;

  const auto& m = displayedMappings[static_cast<size_t>(rowNumber)];
  juce::String text;
  switch (columnId) {
    case ColDevice:
      text = m.deviceName.isNotEmpty() ? m.deviceName : "Any Device";
      break;
    case ColTrigger:
      text = m.describeTrigger();
      break;
    case ColMode:
      text = VirtualLooper::midiModeToString(m.mode);
      break;
    case ColTarget:
      text = m.describeTarget();
      break;
    case ColConflict:
      text = (static_cast<size_t>(rowNumber) < rowHasConflict.size() &&
              rowHasConflict[static_cast<size_t>(rowNumber)])
                 ? "CONFLICT"
                 : "";
      break;
    default:
      break;
  }

  g.setColour(columnId == ColConflict && text.isNotEmpty()
                  ? juce::Colours::orange
                  : Theme::Colors::textPrimary);
  g.setFont(13.0f);
  g.drawText(text, 6, 0, width - 12, height, juce::Justification::centredLeft,
             true);
}

void MidiTab::refreshMappingsTable() {
  const auto tbl = midiMapper.getMappingTable();
  displayedMappings = tbl.mappings;
  rowHasConflict.assign(displayedMappings.size(), false);
  const auto conflicts =
      VirtualLooper::findMidiMappingConflicts(displayedMappings);
  for (const auto& pair : conflicts) {
    if (pair.first >= 0 &&
        static_cast<size_t>(pair.first) < rowHasConflict.size())
      rowHasConflict[static_cast<size_t>(pair.first)] = true;
    if (pair.second >= 0 &&
        static_cast<size_t>(pair.second) < rowHasConflict.size())
      rowHasConflict[static_cast<size_t>(pair.second)] = true;
  }
  mappingsTable.updateContent();
  mappingsTable.repaint();
}

void MidiTab::refreshDeviceLists() {
  inputDeviceCombo.clear(juce::dontSendNotification);
  const auto inputs = midiInputManager.getAvailableInputDevices();
  int idx = 1;
  for (const auto& d : inputs) {
    inputDeviceCombo.addItem(d.name, idx++);
  }
  if (!inputs.empty()) {
    inputDeviceCombo.setSelectedItemIndex(0, juce::dontSendNotification);
    enableInputToggle.setToggleState(inputs[0].enabled,
                                     juce::dontSendNotification);
  }

  outputDeviceCombo.clear(juce::dontSendNotification);
  outputDeviceCombo.addItem("None", 1);
  const auto outputs = midiInputManager.getAvailableOutputDevices();
  int outIdx = 2;
  int selectedOut = 1;
  for (const auto& d : outputs) {
    outputDeviceCombo.addItem(d.name, outIdx);
    if (d.enabled) selectedOut = outIdx;
    outIdx++;
  }
  outputDeviceCombo.setSelectedId(selectedOut, juce::dontSendNotification);
}

void MidiTab::refreshMonitorText() {
  const auto entries = midiMapper.getMonitorEntries();
  juce::String text;
  for (auto it = entries.rbegin(); it != entries.rend(); ++it) {
    text << "Ch" << it->channel << " "
         << VirtualLooper::midiSourceToString(it->source).toUpperCase() << " "
         << it->data1 << "/" << it->data2 << " -> "
         << juce::String::fromUTF8(it->actionSummary) << "\n";
  }
  if (monitorText.getText() != text) monitorText.setText(text, false);
}

void MidiTab::saveCurrentMappings() {
  const auto file =
      settingsManager.getSettingsDirectory().getChildFile("MidiMappings.json");
  midiMapper.saveToFile(file);
}

void MidiTab::startLearnForSelectedAction() {
  const int selIdx = learnActionCombo.getSelectedItemIndex();
  if (selIdx < 0 ||
      selIdx >= static_cast<int>(sizeof(kLearnActions) /
                                 sizeof(kLearnActions[0])))
    return;

  const auto chosen = kLearnActions[selIdx];
  learnButton.setButtonText("Cancel (10s)");
  midiMapper.startLearn(
      [this, chosen](const VirtualLooper::MidiMapping& learned) {
        auto m = learned;
        m.action = chosen.id;
        m.actionIndex = chosen.index;
        auto tbl = midiMapper.getMappingTable();
        tbl.mappings.push_back(m);
        midiMapper.setMappingTable(tbl);
        saveCurrentMappings();
        refreshMappingsTable();
        learnButton.setButtonText("Learn MIDI");
      },
      [this]() { learnButton.setButtonText("Learn MIDI"); });
}

void MidiTab::importMappings() {
  fileChooser = std::make_unique<juce::FileChooser>(
      "Import MIDI Mappings", settingsManager.getSettingsDirectory(), "*.json");
  fileChooser->launchAsync(
      juce::FileBrowserComponent::openMode |
          juce::FileBrowserComponent::canSelectFiles,
      [this](const juce::FileChooser& chooser) {
        const auto file = chooser.getResult();
        if (file.existsAsFile() && midiMapper.loadFromFile(file)) {
          saveCurrentMappings();
          refreshMappingsTable();
        }
      });
}

void MidiTab::exportMappings() {
  fileChooser = std::make_unique<juce::FileChooser>(
      "Export MIDI Mappings",
      settingsManager.getSettingsDirectory().getChildFile("MidiMappings.json"),
      "*.json");
  fileChooser->launchAsync(
      juce::FileBrowserComponent::saveMode |
          juce::FileBrowserComponent::warnAboutOverwriting,
      [this](const juce::FileChooser& chooser) {
        const auto file = chooser.getResult();
        if (file != juce::File()) midiMapper.saveToFile(file);
      });
}
