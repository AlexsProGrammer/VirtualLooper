#pragma once

#include <JuceHeader.h>

#include <memory>
#include <vector>

#include "../Midi/MidiInputManager.h"
#include "../Midi/MidiMapper.h"
#include "../SettingsManager.h"

/**
 * Settings tab for configuring MIDI devices, mappings, MIDI Learn, debounce,
 * soft takeover, clock sync, import/export, templates, and live MIDI monitor.
 */
class MidiTab : public juce::Component,
                public juce::Timer,
                private juce::TableListBoxModel {
 public:
  MidiTab(VirtualLooper::MidiMapper& mapperToUse,
          VirtualLooper::MidiInputManager& inputManagerToUse,
          SettingsManager& settingsManagerToUse);
  ~MidiTab() override;

  void paint(juce::Graphics& g) override;
  void resized() override;
  void timerCallback() override;
  bool keyPressed(const juce::KeyPress& key) override;

  // TableListBoxModel
  int getNumRows() override;
  void paintRowBackground(juce::Graphics& g, int rowNumber, int width,
                          int height, bool rowIsSelected) override;
  void paintCell(juce::Graphics& g, int rowNumber, int columnId, int width,
                 int height, bool rowIsSelected) override;

 private:
  enum ColumnIds {
    ColDevice = 1,
    ColTrigger = 2,
    ColMode = 3,
    ColTarget = 4,
    ColConflict = 5
  };

  void refreshMappingsTable();
  void refreshDeviceLists();
  void refreshMonitorText();
  void saveCurrentMappings();
  void startLearnForSelectedAction();
  void importMappings();
  void exportMappings();

  VirtualLooper::MidiMapper& midiMapper;
  VirtualLooper::MidiInputManager& midiInputManager;
  SettingsManager& settingsManager;

  // Cached table snapshot for display
  std::vector<VirtualLooper::MidiMapping> displayedMappings;
  std::vector<bool> rowHasConflict;

  // Controls
  juce::Label deviceLabel{"deviceLabel", "MIDI Input:"};
  juce::ComboBox inputDeviceCombo;
  juce::ToggleButton enableInputToggle{"Enabled"};
  juce::Label outputDeviceLabel{"outputDeviceLabel", "MIDI Output:"};
  juce::ComboBox outputDeviceCombo;

  juce::ToggleButton softTakeoverToggle{"Soft Takeover"};
  juce::ToggleButton clockInToggle{"Clock In"};
  juce::ToggleButton clockOutToggle{"Clock Out"};
  juce::Label debounceLabel{"debounceLabel", "Debounce (ms):"};
  juce::Slider debounceSlider;

  juce::TableListBox mappingsTable;
  juce::ComboBox learnActionCombo;
  juce::TextButton learnButton{"Learn MIDI"};
  juce::TextButton deleteButton{"Delete"};
  juce::TextButton footTemplateButton{"Foot Template"};
  juce::TextButton knobTemplateButton{"Knob Template"};
  juce::TextButton importButton{"Import..."};
  juce::TextButton exportButton{"Export..."};
  juce::TextButton resetButton{"Reset"};

  juce::Label monitorLabel{"monitorLabel", "MIDI Monitor (last 50 messages):"};
  juce::TextEditor monitorText;

  std::unique_ptr<juce::FileChooser> fileChooser;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MidiTab)
};
