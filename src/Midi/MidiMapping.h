#pragma once

#include <JuceHeader.h>

#include <array>
#include <cstdint>
#include <vector>

#include "../Effects/ParamSpec.h"
#include "../Engine/EngineCommand.h"
#include "../Input/LooperAction.h"

namespace VirtualLooper {

enum class MidiSource : uint8_t {
  Note = 0,
  ControlChange,
  ProgramChange,
  PitchBend
};

enum class MidiMode : uint8_t {
  Momentary = 0,
  Toggle,
  Absolute,
  RelativeTwosComplement,
  RelativeSignBit,
  RelativeOffset64
};

enum class ParamTargetKind : uint8_t {
  None = 0,
  TrackVolume,
  TrackPan,
  MainVolume,
  InputGain,
  InputEffectParam,
  TrackEffectParam,
  SelectedTrackEffectParam
};

struct ParamTarget {
  ParamTargetKind kind = ParamTargetKind::None;
  int trackIndex = -1;  // 0..4 for TrackVolume/TrackPan/TrackEffectParam
  juce::String effectName;
  juce::String paramId;

  bool isValid() const noexcept { return kind != ParamTargetKind::None; }

  bool operator==(const ParamTarget& other) const noexcept {
    return kind == other.kind && trackIndex == other.trackIndex &&
           effectName == other.effectName && paramId == other.paramId;
  }

  juce::String describe() const {
    switch (kind) {
      case ParamTargetKind::TrackVolume:
        return "Track " + juce::String(trackIndex + 1) + " Volume";
      case ParamTargetKind::TrackPan:
        return "Track " + juce::String(trackIndex + 1) + " Pan";
      case ParamTargetKind::MainVolume:
        return "Main Volume";
      case ParamTargetKind::InputGain:
        return "Input Gain";
      case ParamTargetKind::InputEffectParam:
        return "Input FX: " + effectName + " / " + paramId;
      case ParamTargetKind::TrackEffectParam:
        return "Track " + juce::String(trackIndex + 1) + " FX: " + effectName +
               " / " + paramId;
      case ParamTargetKind::SelectedTrackEffectParam:
        return "Selected Track FX: " + effectName + " / " + paramId;
      case ParamTargetKind::None:
      default:
        return "None";
    }
  }
};

struct MidiMapping {
  juce::String deviceId;    // empty = any device
  juce::String deviceName;  // fallback when deviceId changes on reconnect
  int channel = 0;          // 0 = all channels, 1..16 = specific channel
  MidiSource source = MidiSource::ControlChange;
  int number = 0;  // note number, CC number, or program number
  MidiMode mode = MidiMode::Momentary;
  ActionId action = ActionId::None;
  int actionIndex = -1;  // track index (0..4) or FX slot index (0..3)
  ParamTarget target;
  float minValue = 0.0f;
  float maxValue = 1.0f;
  bool supportsRelease = true;  // false for single-message pedals / PC

  bool isParameterMapping() const noexcept { return target.isValid(); }
  bool isRelative() const noexcept {
    return mode == MidiMode::RelativeTwosComplement ||
           mode == MidiMode::RelativeSignBit ||
           mode == MidiMode::RelativeOffset64;
  }

  bool matchesDevice(const juce::String& incomingId,
                     const juce::String& incomingName) const noexcept {
    if (deviceId.isEmpty() && deviceName.isEmpty()) return true;
    if (deviceId.isNotEmpty() && incomingId == deviceId) return true;
    // Fallback by name only if mapping has no deviceId or incoming device
    // changed ID across reconnects (two devices with distinct IDs stay apart).
    if (deviceId.isEmpty() && deviceName.isNotEmpty() &&
        incomingName == deviceName)
      return true;
    return false;
  }

  bool matchesTrigger(const juce::String& incomingId,
                      const juce::String& incomingName,
                      const juce::MidiMessage& msg) const noexcept {
    if (!matchesDevice(incomingId, incomingName)) return false;
    if (channel != 0 && msg.getChannel() != channel) return false;

    switch (source) {
      case MidiSource::Note:
        return (msg.isNoteOn() || msg.isNoteOff()) &&
               msg.getNoteNumber() == number;
      case MidiSource::ControlChange:
        return msg.isController() && msg.getControllerNumber() == number;
      case MidiSource::ProgramChange:
        return msg.isProgramChange() &&
               msg.getProgramChangeNumber() == number;
      case MidiSource::PitchBend:
        return msg.isPitchWheel();
    }
    return false;
  }

  bool hasSameTriggerAs(const MidiMapping& other) const noexcept {
    const bool deviceOverlap = deviceId.isEmpty() || other.deviceId.isEmpty() ||
                               deviceId == other.deviceId;
    const bool channelOverlap =
        channel == 0 || other.channel == 0 || channel == other.channel;
    return deviceOverlap && channelOverlap && source == other.source &&
           number == other.number;
  }

  juce::String describeTrigger() const {
    const juce::String ch =
        channel == 0 ? "All Ch" : ("Ch " + juce::String(channel));
    switch (source) {
      case MidiSource::Note:
        return ch + " Note " + juce::String(number);
      case MidiSource::ControlChange:
        return ch + " CC " + juce::String(number);
      case MidiSource::ProgramChange:
        return ch + " PC " + juce::String(number);
      case MidiSource::PitchBend:
        return ch + " PitchBend";
    }
    return ch;
  }

  juce::String describeTarget() const {
    if (isParameterMapping()) return target.describe();
    if (action == ActionId::None) return "Unassigned";

    juce::String name;
    switch (action) {
      case ActionId::TrackRecordPlay: name = "Record/Play"; break;
      case ActionId::TrackStop: name = "Stop"; break;
      case ActionId::TrackUndo: name = "Undo"; break;
      case ActionId::TrackRedo: name = "Redo"; break;
      case ActionId::TrackClear: name = "Clear"; break;
      case ActionId::TrackMute: name = "Mute"; break;
      case ActionId::TrackEdit: name = "Edit"; break;
      case ActionId::TrackFx: name = "Track FX"; break;
      case ActionId::StartStopAll: name = "Start/Stop All"; break;
      case ActionId::UndoLast: name = "Undo Last"; break;
      case ActionId::RedoLast: name = "Redo Last"; break;
      case ActionId::TapTempo: name = "Tap Tempo"; break;
      case ActionId::MetronomeToggle: name = "Metronome"; break;
      case ActionId::Panic: name = "Panic"; break;
      case ActionId::InputFxSlot: name = "Input FX Slot"; break;
      case ActionId::TrackFxSlot: name = "Track FX Slot"; break;
      case ActionId::SelectNextTrack: name = "Next Track"; break;
      case ActionId::SelectPrevTrack: name = "Prev Track"; break;
      case ActionId::SelectedTrackRecordPlay: name = "Selected Rec/Play"; break;
      case ActionId::SelectedTrackStop: name = "Selected Stop"; break;
      case ActionId::SelectedTrackUndo: name = "Selected Undo"; break;
      case ActionId::SelectedTrackRedo: name = "Selected Redo"; break;
      case ActionId::SelectedTrackClear: name = "Selected Clear"; break;
      case ActionId::SelectedTrackMute: name = "Selected Mute"; break;
      default: name = "Action"; break;
    }
    if (actionIndex >= 0) name += " " + juce::String(actionIndex + 1);
    return name;
  }
};

struct MidiLedRule {
  TrackState state = TrackState::Empty;
  juce::String deviceId;
  int channel = 1;
  bool isNote = true;
  int number = 0;  // base note/CC; trackIndex can be added by feedback sender
  int value = 127;
};

struct MidiMappingTable {
  static constexpr int kCurrentFormatVersion = 1;

  int formatVersion = kCurrentFormatVersion;
  int debounceMs = 30;
  bool softTakeoverEnabled = true;
  bool clockInEnabled = false;
  bool clockOutEnabled = false;
  std::vector<MidiMapping> mappings;
  std::vector<MidiLedRule> ledRules;
};

// =============================================================================
// Relative encoder helpers
// =============================================================================

inline int decodeRelativeCcDelta(MidiMode mode, int ccValue) noexcept {
  const int v = juce::jlimit(0, 127, ccValue);
  switch (mode) {
    case MidiMode::RelativeTwosComplement:
      // 1..63 = +1..+63, 127..65 = -1..-63
      if (v >= 1 && v <= 63) return v;
      if (v >= 65 && v <= 127) return v - 128;
      return 0;
    case MidiMode::RelativeSignBit:
      // bit 6 = sign (0 = +, 1 = -), bits 0..5 = magnitude
      if (v == 0 || v == 64) return 0;
      return (v & 64) != 0 ? -(v & 63) : (v & 63);
    case MidiMode::RelativeOffset64:
      // 64 = 0, >64 = +, <64 = -
      return v - 64;
    default:
      return 0;
  }
}

/**
 * Attempts to detect relative encoder encoding from a short sequence of CC
 * values (at least 2 values). Returns MidiMode::Absolute if inconclusive.
 */
inline MidiMode detectRelativeEncoding(const std::vector<int>& values) {
  if (values.size() < 2) return MidiMode::Absolute;

  bool allNearZeroOrMax = true;
  bool allNear64 = true;
  bool hasSignBitValues = false;
  for (int v : values) {
    if (!(v <= 5 || v >= 123)) allNearZeroOrMax = false;
    if (!(v >= 59 && v <= 69)) allNear64 = false;
    if (v >= 65 && v <= 69) hasSignBitValues = true;
  }

  if (allNearZeroOrMax) return MidiMode::RelativeTwosComplement;
  if (allNear64) {
    // Values like 65, 66 with 1, 2 could be SignBit; pure cluster around 64 is Offset64.
    return MidiMode::RelativeOffset64;
  }
  if (hasSignBitValues) {
    bool matchesSignBit = true;
    for (int v : values) {
      const int mag = v & 63;
      if (mag == 0 || mag > 5) matchesSignBit = false;
    }
    if (matchesSignBit) return MidiMode::RelativeSignBit;
  }
  return MidiMode::Absolute;
}

/**
 * Converts a normalized 0..1 MIDI CC value into a real parameter value using
 * ParamSpec::fromNormalised. For option lists (enums), divides 0..1 evenly.
 */
inline float mapNormalisedToParam(const ParamSpec& spec, float normalised01) {
  const float n = juce::jlimit(0.0f, 1.0f, normalised01);
  if (spec.type == ParamType::Enum && !spec.options.isEmpty()) {
    const int count = spec.options.size();
    const int idx = juce::jmin(count - 1, static_cast<int>(n * count));
    return static_cast<float>(idx);
  }
  return spec.fromNormalised(n);
}

// =============================================================================
// Conflict detection & controller templates
// =============================================================================

inline std::vector<std::pair<int, int>> findMidiMappingConflicts(
    const std::vector<MidiMapping>& mappings) {
  std::vector<std::pair<int, int>> conflicts;
  for (size_t i = 0; i < mappings.size(); ++i) {
    for (size_t j = i + 1; j < mappings.size(); ++j) {
      if (mappings[i].hasSameTriggerAs(mappings[j])) {
        conflicts.emplace_back(static_cast<int>(i), static_cast<int>(j));
      }
    }
  }
  return conflicts;
}

inline MidiMappingTable createFootControllerTemplate() {
  MidiMappingTable table;
  auto addBtn = [&](int cc, ActionId action, int idx = -1) {
    MidiMapping m;
    m.channel = 0;
    m.source = MidiSource::ControlChange;
    m.number = cc;
    m.mode = MidiMode::Momentary;
    m.action = action;
    m.actionIndex = idx;
    m.supportsRelease = true;
    table.mappings.push_back(m);
  };
  addBtn(20, ActionId::SelectedTrackRecordPlay);
  addBtn(21, ActionId::SelectedTrackStop);
  addBtn(22, ActionId::SelectPrevTrack);
  addBtn(23, ActionId::SelectNextTrack);
  addBtn(24, ActionId::UndoLast);
  addBtn(25, ActionId::StartStopAll);
  addBtn(26, ActionId::TapTempo);
  addBtn(27, ActionId::MetronomeToggle);
  return table;
}

inline MidiMappingTable createKnobControllerTemplate() {
  MidiMappingTable table;
  for (int t = 0; t < 5; ++t) {
    MidiMapping m;
    m.channel = 0;
    m.source = MidiSource::ControlChange;
    m.number = 70 + t;
    m.mode = MidiMode::Absolute;
    m.target.kind = ParamTargetKind::TrackVolume;
    m.target.trackIndex = t;
    m.minValue = 0.0f;
    m.maxValue = 1.0f;
    table.mappings.push_back(m);
  }
  MidiMapping mainVol;
  mainVol.channel = 0;
  mainVol.source = MidiSource::ControlChange;
  mainVol.number = 75;
  mainVol.mode = MidiMode::Absolute;
  mainVol.target.kind = ParamTargetKind::MainVolume;
  table.mappings.push_back(mainVol);

  MidiMapping inGain;
  inGain.channel = 0;
  inGain.source = MidiSource::ControlChange;
  inGain.number = 76;
  inGain.mode = MidiMode::Absolute;
  inGain.target.kind = ParamTargetKind::InputGain;
  table.mappings.push_back(inGain);
  return table;
}

// =============================================================================
// JSON persistence (MidiMappings.json)
// =============================================================================

inline juce::String midiSourceToString(MidiSource s) {
  switch (s) {
    case MidiSource::Note: return "note";
    case MidiSource::ControlChange: return "cc";
    case MidiSource::ProgramChange: return "pc";
    case MidiSource::PitchBend: return "pitchbend";
  }
  return "cc";
}

inline MidiSource midiSourceFromString(const juce::String& s) {
  if (s.equalsIgnoreCase("note")) return MidiSource::Note;
  if (s.equalsIgnoreCase("pc")) return MidiSource::ProgramChange;
  if (s.equalsIgnoreCase("pitchbend")) return MidiSource::PitchBend;
  return MidiSource::ControlChange;
}

inline juce::String midiModeToString(MidiMode m) {
  switch (m) {
    case MidiMode::Momentary: return "momentary";
    case MidiMode::Toggle: return "toggle";
    case MidiMode::Absolute: return "absolute";
    case MidiMode::RelativeTwosComplement: return "rel_twos_complement";
    case MidiMode::RelativeSignBit: return "rel_sign_bit";
    case MidiMode::RelativeOffset64: return "rel_offset64";
  }
  return "momentary";
}

inline MidiMode midiModeFromString(const juce::String& s) {
  if (s.equalsIgnoreCase("toggle")) return MidiMode::Toggle;
  if (s.equalsIgnoreCase("absolute")) return MidiMode::Absolute;
  if (s.equalsIgnoreCase("rel_twos_complement"))
    return MidiMode::RelativeTwosComplement;
  if (s.equalsIgnoreCase("rel_sign_bit")) return MidiMode::RelativeSignBit;
  if (s.equalsIgnoreCase("rel_offset64")) return MidiMode::RelativeOffset64;
  return MidiMode::Momentary;
}

inline bool saveMidiMappings(const juce::File& file,
                             const MidiMappingTable& table) {
  auto* root = new juce::DynamicObject();
  root->setProperty("formatVersion", table.formatVersion);
  root->setProperty("debounceMs", juce::jlimit(0, 200, table.debounceMs));
  root->setProperty("softTakeoverEnabled", table.softTakeoverEnabled);
  root->setProperty("clockInEnabled", table.clockInEnabled);
  root->setProperty("clockOutEnabled", table.clockOutEnabled);

  juce::Array<juce::var> mappingsArr;
  for (const auto& m : table.mappings) {
    auto* obj = new juce::DynamicObject();
    obj->setProperty("deviceId", m.deviceId);
    obj->setProperty("deviceName", m.deviceName);
    obj->setProperty("channel", m.channel);
    obj->setProperty("source", midiSourceToString(m.source));
    obj->setProperty("number", m.number);
    obj->setProperty("mode", midiModeToString(m.mode));
    obj->setProperty("action", static_cast<int>(m.action));
    obj->setProperty("actionIndex", m.actionIndex);
    obj->setProperty("minValue", m.minValue);
    obj->setProperty("maxValue", m.maxValue);
    obj->setProperty("supportsRelease", m.supportsRelease);

    auto* tgt = new juce::DynamicObject();
    tgt->setProperty("kind", static_cast<int>(m.target.kind));
    tgt->setProperty("trackIndex", m.target.trackIndex);
    tgt->setProperty("effectName", m.target.effectName);
    tgt->setProperty("paramId", m.target.paramId);
    obj->setProperty("target", juce::var(tgt));

    mappingsArr.add(juce::var(obj));
  }
  root->setProperty("mappings", mappingsArr);

  juce::Array<juce::var> ledsArr;
  for (const auto& r : table.ledRules) {
    auto* obj = new juce::DynamicObject();
    obj->setProperty("state", static_cast<int>(r.state));
    obj->setProperty("deviceId", r.deviceId);
    obj->setProperty("channel", r.channel);
    obj->setProperty("isNote", r.isNote);
    obj->setProperty("number", r.number);
    obj->setProperty("value", r.value);
    ledsArr.add(juce::var(obj));
  }
  root->setProperty("ledRules", ledsArr);

  if (!file.getParentDirectory().exists())
    file.getParentDirectory().createDirectory();

  const juce::String jsonText = juce::JSON::toString(juce::var(root));
  return file.replaceWithText(jsonText);
}

inline bool loadMidiMappings(const juce::File& file,
                             MidiMappingTable& outTable) {
  if (!file.existsAsFile()) return false;
  const juce::var parsed = juce::JSON::parse(file.loadFileAsString());
  if (!parsed.isObject()) return false;

  auto* root = parsed.getDynamicObject();
  if (root == nullptr) return false;

  MidiMappingTable table;
  table.formatVersion = static_cast<int>(
      root->getProperty("formatVersion"));
  if (table.formatVersion <= 0)
    table.formatVersion = MidiMappingTable::kCurrentFormatVersion;
  if (root->hasProperty("debounceMs"))
    table.debounceMs =
        juce::jlimit(0, 200, static_cast<int>(root->getProperty("debounceMs")));
  if (root->hasProperty("softTakeoverEnabled"))
    table.softTakeoverEnabled =
        static_cast<bool>(root->getProperty("softTakeoverEnabled"));
  if (root->hasProperty("clockInEnabled"))
    table.clockInEnabled =
        static_cast<bool>(root->getProperty("clockInEnabled"));
  if (root->hasProperty("clockOutEnabled"))
    table.clockOutEnabled =
        static_cast<bool>(root->getProperty("clockOutEnabled"));

  if (auto* arr = root->getProperty("mappings").getArray()) {
    for (const auto& item : *arr) {
      auto* obj = item.getDynamicObject();
      if (obj == nullptr) continue;

      MidiMapping m;
      m.deviceId = obj->getProperty("deviceId").toString();
      m.deviceName = obj->getProperty("deviceName").toString();
      m.channel = juce::jlimit(0, 16, static_cast<int>(obj->getProperty("channel")));
      m.source = midiSourceFromString(obj->getProperty("source").toString());
      m.number = juce::jlimit(0, 127, static_cast<int>(obj->getProperty("number")));
      m.mode = midiModeFromString(obj->getProperty("mode").toString());
      m.action = static_cast<ActionId>(static_cast<int>(obj->getProperty("action")));
      m.actionIndex = static_cast<int>(obj->getProperty("actionIndex"));
      if (obj->hasProperty("minValue"))
        m.minValue = static_cast<float>(obj->getProperty("minValue"));
      if (obj->hasProperty("maxValue"))
        m.maxValue = static_cast<float>(obj->getProperty("maxValue"));
      if (obj->hasProperty("supportsRelease"))
        m.supportsRelease = static_cast<bool>(obj->getProperty("supportsRelease"));

      if (auto* tgt = obj->getProperty("target").getDynamicObject()) {
        m.target.kind = static_cast<ParamTargetKind>(
            static_cast<int>(tgt->getProperty("kind")));
        m.target.trackIndex = static_cast<int>(tgt->getProperty("trackIndex"));
        m.target.effectName = tgt->getProperty("effectName").toString();
        m.target.paramId = tgt->getProperty("paramId").toString();
      }
      table.mappings.push_back(std::move(m));
    }
  }

  if (auto* leds = root->getProperty("ledRules").getArray()) {
    for (const auto& item : *leds) {
      auto* obj = item.getDynamicObject();
      if (obj == nullptr) continue;
      MidiLedRule r;
      r.state = static_cast<TrackState>(static_cast<int>(obj->getProperty("state")));
      r.deviceId = obj->getProperty("deviceId").toString();
      r.channel = juce::jlimit(1, 16, static_cast<int>(obj->getProperty("channel")));
      r.isNote = static_cast<bool>(obj->getProperty("isNote"));
      r.number = juce::jlimit(0, 127, static_cast<int>(obj->getProperty("number")));
      r.value = juce::jlimit(0, 127, static_cast<int>(obj->getProperty("value")));
      table.ledRules.push_back(std::move(r));
    }
  }

  outTable = std::move(table);
  return true;
}

}  // namespace VirtualLooper
