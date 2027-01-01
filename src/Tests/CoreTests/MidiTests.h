#pragma once

#include "../../Midi/MidiFeedback.h"
#include "../../Midi/MidiMapper.h"
#include "../../Midi/MidiMapping.h"
#include "../TestSuite.h"

class MidiTests : public TestSuite {
 public:
  MidiTests() : TestSuite("MidiTests") {
    registerTest("NoteOnVelocityZeroIsNoteOff",
                 [this]() { testNoteOnVelocityZeroIsNoteOff(); });
    registerTest("ControlChangeAndProgramChange",
                 [this]() { testControlChangeAndProgramChange(); });
    registerTest("ChannelAndDeviceMatching",
                 [this]() { testChannelAndDeviceMatching(); });
    registerTest("DebounceDoubleTrigger",
                 [this]() { testDebounceDoubleTrigger(); });
    registerTest("SoftTakeoverBlocksUntilCross",
                 [this]() { testSoftTakeoverBlocksUntilCross(); });
    registerTest("RelativeEncodersAndDetection",
                 [this]() { testRelativeEncodersAndDetection(); });
    registerTest("ParamSpecOptionListDivision",
                 [this]() { testParamSpecOptionListDivision(); });
    registerTest("JsonPersistenceRoundTrip",
                 [this]() { testJsonPersistenceRoundTrip(); });
    registerTest("ConflictDetectionAndTemplates",
                 [this]() { testConflictDetectionAndTemplates(); });
    registerTest("MonitorCapsAt50Entries",
                 [this]() { testMonitorCapsAt50Entries(); });
    registerTest("LearnCaptureAndTimeout",
                 [this]() { testLearnCaptureAndTimeout(); });
    registerTest("ClockInAveraging", [this]() { testClockInAveraging(); });
  }

 private:
  void testNoteOnVelocityZeroIsNoteOff() {
    VirtualLooper::MidiMapper mapper;
    VirtualLooper::MidiMappingTable table;
    VirtualLooper::MidiMapping m;
    m.source = VirtualLooper::MidiSource::Note;
    m.number = 60;
    m.channel = 1;
    m.action = VirtualLooper::ActionId::TrackRecordPlay;
    m.actionIndex = 0;
    m.mode = VirtualLooper::MidiMode::Momentary;
    table.mappings.push_back(m);
    mapper.setMappingTable(table);

    auto resOn = mapper.processMessage(
        "dev1", "Pedal",
        juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 12,
        100.0);
    expectTrue(resOn.matched, "Note On should match");
    expectTrue(!resOn.isNoteOff, "Note On vel>0 must not be Note Off");
    expectTrue(resOn.actions.size() == 1 && resOn.actions[0].isPress,
               "Note On produces Press action");
    expectTrue(resOn.actions[0].sampleOffset == 12,
               "Sample offset must be preserved");

    auto resVel0 = mapper.processMessage(
        "dev1", "Pedal",
        juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(0)), 24,
        150.0);
    expectTrue(resVel0.isNoteOff, "Note On vel=0 must be treated as Note Off");
    expectTrue(resVel0.actions.size() == 1 && !resVel0.actions[0].isPress,
               "Note On vel=0 produces Release action");
  }

  void testControlChangeAndProgramChange() {
    VirtualLooper::MidiMapper mapper;
    VirtualLooper::MidiMappingTable table;

    VirtualLooper::MidiMapping cc;
    cc.source = VirtualLooper::MidiSource::ControlChange;
    cc.number = 64;
    cc.action = VirtualLooper::ActionId::StartStopAll;
    cc.mode = VirtualLooper::MidiMode::Momentary;
    table.mappings.push_back(cc);

    VirtualLooper::MidiMapping pc;
    pc.source = VirtualLooper::MidiSource::ProgramChange;
    pc.number = 3;
    pc.action = VirtualLooper::ActionId::SelectNextTrack;
    pc.supportsRelease = false;
    table.mappings.push_back(pc);

    mapper.setMappingTable(table);

    auto ccPress = mapper.processMessage(
        "d", "D", juce::MidiMessage::controllerEvent(1, 64, 127), 0, 100.0);
    expectTrue(ccPress.matched && ccPress.actions.size() == 1 &&
                   ccPress.actions[0].isPress,
               "CC 127 triggers Press");

    auto ccRel = mapper.processMessage(
        "d", "D", juce::MidiMessage::controllerEvent(1, 64, 0), 0, 160.0);
    expectTrue(ccRel.matched && ccRel.actions.size() == 1 &&
                   !ccRel.actions[0].isPress,
               "CC 0 triggers Release");

    auto pcRes = mapper.processMessage(
        "d", "D", juce::MidiMessage::programChange(1, 3), 0, 200.0);
    expectTrue(pcRes.matched && pcRes.actions.size() == 1 &&
                   pcRes.actions[0].isPress &&
                   !pcRes.actions[0].supportsRelease,
               "Program Change triggers press-only with supportsRelease=false");

    auto unknown = mapper.processMessage(
        "d", "D", juce::MidiMessage::controllerEvent(1, 99, 127), 0, 250.0);
    expectTrue(!unknown.matched, "Unmapped CC must not match");
  }

  void testChannelAndDeviceMatching() {
    VirtualLooper::MidiMapper mapper;
    VirtualLooper::MidiMappingTable table;

    VirtualLooper::MidiMapping allCh;
    allCh.deviceId = "id-A";
    allCh.deviceName = "Pedal";
    allCh.channel = 0;  // all channels
    allCh.source = VirtualLooper::MidiSource::Note;
    allCh.number = 48;
    allCh.action = VirtualLooper::ActionId::TapTempo;
    table.mappings.push_back(allCh);

    mapper.setMappingTable(table);

    auto fromA = mapper.processMessage(
        "id-A", "Pedal",
        juce::MidiMessage::noteOn(5, 48, static_cast<juce::uint8>(100)), 0,
        100.0);
    expectTrue(fromA.matched, "Channel 0 matches channel 5 on matching ID");

    // Two devices with same name but distinct IDs must stay separate
    auto fromB = mapper.processMessage(
        "id-B", "Pedal",
        juce::MidiMessage::noteOn(5, 48, static_cast<juce::uint8>(100)), 0,
        200.0);
    expectTrue(!fromB.matched,
               "Distinct device ID with same name must not match");
  }

  void testDebounceDoubleTrigger() {
    VirtualLooper::MidiMapper mapper;
    VirtualLooper::MidiMappingTable table;
    table.debounceMs = 30;

    VirtualLooper::MidiMapping m;
    m.source = VirtualLooper::MidiSource::Note;
    m.number = 36;
    m.action = VirtualLooper::ActionId::TapTempo;
    table.mappings.push_back(m);
    mapper.setMappingTable(table);

    auto first = mapper.processMessage(
        "d", "D",
        juce::MidiMessage::noteOn(1, 36, static_cast<juce::uint8>(100)), 0,
        1000.0);
    expectTrue(first.matched && !first.debounced && first.actions.size() == 1,
               "First press passes debounce");

    auto bounce = mapper.processMessage(
        "d", "D",
        juce::MidiMessage::noteOn(1, 36, static_cast<juce::uint8>(100)), 0,
        1015.0);
    expectTrue(bounce.debounced && bounce.actions.empty(),
               "Double trigger within 30 ms is debounced");

    auto after = mapper.processMessage(
        "d", "D",
        juce::MidiMessage::noteOn(1, 36, static_cast<juce::uint8>(100)), 0,
        1040.0);
    expectTrue(!after.debounced && after.actions.size() == 1,
               "Press after 30 ms debounce window passes");
  }

  void testSoftTakeoverBlocksUntilCross() {
    VirtualLooper::MidiMapper mapper;
    VirtualLooper::MidiMappingTable table;
    table.softTakeoverEnabled = true;

    VirtualLooper::MidiMapping m;
    m.source = VirtualLooper::MidiSource::ControlChange;
    m.number = 7;
    m.mode = VirtualLooper::MidiMode::Absolute;
    m.target.kind = VirtualLooper::ParamTargetKind::TrackVolume;
    m.target.trackIndex = 0;
    table.mappings.push_back(m);
    mapper.setMappingTable(table);
    mapper.setKnownParameterValue(0, 0.8f);

    // Hardware starts at 0.0 -> blocked, direction UP (+1)
    auto r1 = mapper.processMessage(
        "d", "D", juce::MidiMessage::controllerEvent(1, 7, 0), 0, 100.0);
    expectTrue(r1.blockedByTakeover, "Fader at 0 must not jump 0.8 target");
    expectTrue(r1.takeoverDirection == 1, "Direction must indicate UP (+1)");

    // Still below target (0.5) -> still blocked
    auto r2 = mapper.processMessage(
        "d", "D", juce::MidiMessage::controllerEvent(1, 7, 64), 0, 110.0);
    expectTrue(r2.blockedByTakeover, "Fader at 0.5 still blocked below 0.8");

    // Crosses target (0.85) -> latches and passes through
    auto r3 = mapper.processMessage(
        "d", "D", juce::MidiMessage::controllerEvent(1, 7, 108), 0, 120.0);
    expectTrue(!r3.blockedByTakeover && r3.takeoverDirection == 0,
               "Crossing 0.8 latches soft takeover");
    expectTrue(r3.params.size() == 1 && !r3.params[0].blockedByTakeover,
               "Latched param event is forwarded");
  }

  void testRelativeEncodersAndDetection() {
    expectTrue(VirtualLooper::decodeRelativeCcDelta(
                   VirtualLooper::MidiMode::RelativeTwosComplement, 1) == 1,
               "Two's complement +1");
    expectTrue(VirtualLooper::decodeRelativeCcDelta(
                   VirtualLooper::MidiMode::RelativeTwosComplement, 127) == -1,
               "Two's complement -1");
    expectTrue(VirtualLooper::decodeRelativeCcDelta(
                   VirtualLooper::MidiMode::RelativeSignBit, 2) == 2,
               "Sign bit +2");
    expectTrue(VirtualLooper::decodeRelativeCcDelta(
                   VirtualLooper::MidiMode::RelativeSignBit, 66) == -2,
               "Sign bit -2");
    expectTrue(VirtualLooper::decodeRelativeCcDelta(
                   VirtualLooper::MidiMode::RelativeOffset64, 65) == 1,
               "Offset 64 +1");
    expectTrue(VirtualLooper::decodeRelativeCcDelta(
                   VirtualLooper::MidiMode::RelativeOffset64, 63) == -1,
               "Offset 64 -1");

    expectTrue(VirtualLooper::detectRelativeEncoding({1, 1, 127}) ==
                   VirtualLooper::MidiMode::RelativeTwosComplement,
               "Detects two's complement encoder");
    expectTrue(VirtualLooper::detectRelativeEncoding({65, 65, 63}) ==
                   VirtualLooper::MidiMode::RelativeOffset64,
               "Detects offset 64 encoder");
  }

  void testParamSpecOptionListDivision() {
    VirtualLooper::ParamSpec spec;
    spec.type = VirtualLooper::ParamType::Enum;
    spec.options = {"Low", "Mid", "High", "Notch"};
    expectNear(VirtualLooper::mapNormalisedToParam(spec, 0.0f), 0.0f, 0.001f,
               "0.0 maps to first choice");
    expectNear(VirtualLooper::mapNormalisedToParam(spec, 0.4f), 1.0f, 0.001f,
               "0.4 maps to second choice");
    expectNear(VirtualLooper::mapNormalisedToParam(spec, 1.0f), 3.0f, 0.001f,
               "1.0 maps to last choice");
  }

  void testJsonPersistenceRoundTrip() {
    auto tempDir = juce::File::createTempFile("vl_midi_test_");
    tempDir.deleteFile();
    tempDir.createDirectory();
    auto file = tempDir.getChildFile("MidiMappings.json");

    auto table = VirtualLooper::createFootControllerTemplate();
    table.debounceMs = 42;
    table.softTakeoverEnabled = false;
    expectTrue(VirtualLooper::saveMidiMappings(file, table),
               "Saving MidiMappings.json succeeds");

    VirtualLooper::MidiMappingTable loaded;
    expectTrue(VirtualLooper::loadMidiMappings(file, loaded),
               "Loading MidiMappings.json succeeds");
    expectTrue(loaded.formatVersion ==
                   VirtualLooper::MidiMappingTable::kCurrentFormatVersion,
               "Format version preserved");
    expectTrue(loaded.debounceMs == 42, "Debounce preserved");
    expectTrue(!loaded.softTakeoverEnabled, "Soft takeover flag preserved");
    expectTrue(loaded.mappings.size() == table.mappings.size(),
               "Mapping count preserved");

    tempDir.deleteRecursively();
  }

  void testConflictDetectionAndTemplates() {
    auto foot = VirtualLooper::createFootControllerTemplate();
    expectTrue(!foot.mappings.empty(), "Foot template is non-empty");
    expectTrue(VirtualLooper::findMidiMappingConflicts(foot.mappings).empty(),
               "Foot template has no conflicts");

    // Duplicate first trigger to force a conflict
    foot.mappings.push_back(foot.mappings[0]);
    expectTrue(VirtualLooper::findMidiMappingConflicts(foot.mappings).size() == 1,
               "Duplicate trigger detected as conflict");
  }

  void testMonitorCapsAt50Entries() {
    VirtualLooper::MidiMapper mapper;
    for (int i = 0; i < 65; ++i) {
      mapper.processMessage(
          "d", "D", juce::MidiMessage::controllerEvent(1, i % 120, 64), 0,
          static_cast<double>(i));
    }
    const auto entries = mapper.getMonitorEntries();
    expectTrue(entries.size() == VirtualLooper::MidiMapper::kMonitorCapacity,
               "Monitor retains strictly the last 50 messages");
  }

  void testLearnCaptureAndTimeout() {
    VirtualLooper::MidiMapper mapper;
    bool learned = false;
    bool cancelled = false;
    VirtualLooper::MidiMapping captured;

    mapper.startLearn(
        [&](const VirtualLooper::MidiMapping& m) {
          learned = true;
          captured = m;
        },
        [&]() { cancelled = true; });

    mapper.processMessage("dev-x", "MyPedal",
                          juce::MidiMessage::controllerEvent(2, 22, 127), 0,
                          100.0);
    mapper.pollLearn(120.0);
    expectTrue(learned && !cancelled, "Learn captures incoming CC");
    expectTrue(captured.deviceId == "dev-x" && captured.channel == 2 &&
                   captured.number == 22,
               "Captured mapping stores device, channel, and CC");

    // Timeout check (10 seconds)
    cancelled = false;
    mapper.startLearn([&](const VirtualLooper::MidiMapping&) {},
                      [&]() { cancelled = true; });
    mapper.pollLearn(juce::Time::getMillisecondCounterHiRes() + 11000.0);
    expectTrue(cancelled && !mapper.isLearning(),
               "Learn cancels after 10s timeout");
  }

  void testClockInAveraging() {
    VirtualLooper::MidiMapper mapper;
    mapper.setClockInEnabled(true);

    // 120 BPM = 20.8333 ms per MIDI clock pulse (24 PPQN)
    const double pulseMs = 60000.0 / (120.0 * 24.0);
    bool updated = false;
    double detected = 0.0;
    for (int i = 0; i <= 25; ++i) {
      auto res = mapper.processMessage(
          "clk", "Clock", juce::MidiMessage::midiClock(), 0,
          1000.0 + i * pulseMs);
      if (res.isClockTempoUpdate) {
        updated = true;
        detected = res.detectedBpm;
      }
    }
    expectTrue(updated, "Clock In publishes tempo after 24 pulses");
    expectNear(detected, 120.0, 0.5, "Clock In accurately measures 120 BPM");
  }
};
