#include "MidiMapper.h"

#include <cmath>
#include <cstring>

namespace VirtualLooper {

MidiMapper::MidiMapper() {
  for (size_t i = 0; i < kMaxMappings; ++i) {
    lastPressTimeMs[i].store(0.0, std::memory_order_relaxed);
    toggleStates[i].store(false, std::memory_order_relaxed);
    targetValues[i].store(0.0f, std::memory_order_relaxed);
    lastHardwareValues[i].store(-1.0f, std::memory_order_relaxed);
    takeoverLatched[i].store(false, std::memory_order_relaxed);
    takeoverDirections[i].store(0, std::memory_order_relaxed);
  }
  snapshotA = std::make_shared<Snapshot>();
  activeSnapshot.store(snapshotA.get(), std::memory_order_release);
}

void MidiMapper::copyStringToFixed(char* dest, size_t destSize,
                                   const juce::String& src) noexcept {
  if (destSize == 0) return;
  const char* raw = src.toRawUTF8();
  std::strncpy(dest, raw, destSize - 1);
  dest[destSize - 1] = '\0';
}

void MidiMapper::setMappingTable(const MidiMappingTable& newTable) {
  messageThreadTable = newTable;
  if (messageThreadTable.mappings.size() > kMaxMappings)
    messageThreadTable.mappings.resize(kMaxMappings);

  auto next = std::make_shared<Snapshot>();
  next->table = messageThreadTable;
  next->debounceMs = juce::jlimit(0, 200, messageThreadTable.debounceMs);
  next->softTakeoverEnabled = messageThreadTable.softTakeoverEnabled;
  next->clockInEnabled = messageThreadTable.clockInEnabled;

  // Alternate between snapshotA and snapshotB so the previously active
  // snapshot stays alive during any concurrent MIDI callback read.
  const Snapshot* current = activeSnapshot.load(std::memory_order_acquire);
  if (current == snapshotA.get()) {
    snapshotB = next;
    activeSnapshot.store(snapshotB.get(), std::memory_order_release);
  } else {
    snapshotA = next;
    activeSnapshot.store(snapshotA.get(), std::memory_order_release);
  }

  for (size_t i = 0; i < messageThreadTable.mappings.size(); ++i) {
    takeoverLatched[i].store(false, std::memory_order_relaxed);
    takeoverDirections[i].store(0, std::memory_order_relaxed);
    lastHardwareValues[i].store(-1.0f, std::memory_order_relaxed);
  }
}

MidiMappingTable MidiMapper::getMappingTable() const {
  return messageThreadTable;
}

bool MidiMapper::loadFromFile(const juce::File& file) {
  MidiMappingTable loaded;
  if (!loadMidiMappings(file, loaded)) return false;
  setMappingTable(loaded);
  return true;
}

bool MidiMapper::saveToFile(const juce::File& file) const {
  return saveMidiMappings(file, messageThreadTable);
}

void MidiMapper::resetToDefaults() {
  MidiMappingTable empty;
  setMappingTable(empty);
}

void MidiMapper::setKnownParameterValue(int mappingIndex,
                                        float normalisedValue) noexcept {
  if (mappingIndex < 0 || static_cast<size_t>(mappingIndex) >= kMaxMappings)
    return;
  targetValues[static_cast<size_t>(mappingIndex)].store(
      juce::jlimit(0.0f, 1.0f, normalisedValue), std::memory_order_relaxed);
}

int MidiMapper::getTakeoverDirection(int mappingIndex) const noexcept {
  if (mappingIndex < 0 || static_cast<size_t>(mappingIndex) >= kMaxMappings)
    return 0;
  return takeoverDirections[static_cast<size_t>(mappingIndex)].load(
      std::memory_order_relaxed);
}

void MidiMapper::setSoftTakeoverEnabled(bool enabled) {
  messageThreadTable.softTakeoverEnabled = enabled;
  setMappingTable(messageThreadTable);
}

void MidiMapper::setDebounceMs(int ms) {
  messageThreadTable.debounceMs = juce::jlimit(0, 200, ms);
  setMappingTable(messageThreadTable);
}

void MidiMapper::setClockInEnabled(bool enabled) {
  messageThreadTable.clockInEnabled = enabled;
  setMappingTable(messageThreadTable);
}

void MidiMapper::startLearn(std::function<void(const MidiMapping&)> onLearned,
                            std::function<void()> onCancelled) {
  learnCallback = std::move(onLearned);
  learnCancelCallback = std::move(onCancelled);
  learnCaptured.store(false, std::memory_order_release);
  learnCcCount = 0;
  learnCcNumber = -1;
  learnStartMs.store(juce::Time::getMillisecondCounterHiRes(),
                     std::memory_order_relaxed);
  learningActive.store(true, std::memory_order_release);
}

void MidiMapper::cancelLearn() {
  const bool wasActive = learningActive.exchange(false, std::memory_order_acq_rel);
  learnCaptured.store(false, std::memory_order_release);
  if (wasActive && learnCancelCallback) learnCancelCallback();
  learnCallback = nullptr;
  learnCancelCallback = nullptr;
}

double MidiMapper::getLearnRemainingSeconds(double nowMs) const noexcept {
  if (!learningActive.load(std::memory_order_relaxed)) return 0.0;
  const double elapsed = nowMs - learnStartMs.load(std::memory_order_relaxed);
  return juce::jmax(0.0, (kLearnTimeoutMs - elapsed) / 1000.0);
}

void MidiMapper::pollLearn(double nowMs) {
  if (!learningActive.load(std::memory_order_acquire)) return;

  if (learnCaptured.load(std::memory_order_acquire)) {
    MidiMapping learned;
    learned.deviceId = juce::String::fromUTF8(pendingLearn.deviceId);
    learned.deviceName = juce::String::fromUTF8(pendingLearn.deviceName);
    learned.channel = pendingLearn.channel;
    learned.source = pendingLearn.source;
    learned.number = pendingLearn.number;
    learned.supportsRelease = pendingLearn.supportsRelease;
    learned.mode = MidiMode::Momentary;

    if (learned.source == MidiSource::ControlChange && learnCcCount >= 2) {
      std::vector<int> samples(learnCcValues.begin(),
                               learnCcValues.begin() + learnCcCount);
      const MidiMode detected = detectRelativeEncoding(samples);
      if (detected != MidiMode::Absolute) learned.mode = detected;
    }

    learningActive.store(false, std::memory_order_release);
    learnCaptured.store(false, std::memory_order_release);
    auto cb = std::move(learnCallback);
    learnCallback = nullptr;
    learnCancelCallback = nullptr;
    if (cb) cb(learned);
    return;
  }

  const double elapsed = nowMs - learnStartMs.load(std::memory_order_relaxed);
  if (elapsed >= kLearnTimeoutMs) {
    cancelLearn();
  }
}

void MidiMapper::pushMonitorEntry(const MidiMonitorEntry& entry) noexcept {
  const uint32_t idx =
      monitorWriteIndex.fetch_add(1, std::memory_order_relaxed) %
      static_cast<uint32_t>(kMonitorCapacity);
  monitorBuffer[idx] = entry;
  const uint32_t count = monitorCount.load(std::memory_order_relaxed);
  if (count < static_cast<uint32_t>(kMonitorCapacity))
    monitorCount.store(count + 1, std::memory_order_release);
}

bool MidiMapper::pushActionEvent(const MidiActionEvent& ev) noexcept {
  int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
  actionFifo.prepareToWrite(1, start1, size1, start2, size2);
  if (size1 > 0) {
    actionBuffer[static_cast<size_t>(start1)] = ev;
    actionFifo.finishedWrite(1);
    return true;
  }
  return false;
}

bool MidiMapper::pushParamEvent(const MidiParamEvent& ev) noexcept {
  int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
  paramFifo.prepareToWrite(1, start1, size1, start2, size2);
  if (size1 > 0) {
    paramBuffer[static_cast<size_t>(start1)] = ev;
    paramFifo.finishedWrite(1);
    return true;
  }
  return false;
}

bool MidiMapper::popActionEvent(MidiActionEvent& outEvent) noexcept {
  int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
  actionFifo.prepareToRead(1, start1, size1, start2, size2);
  if (size1 > 0) {
    outEvent = actionBuffer[static_cast<size_t>(start1)];
    actionFifo.finishedRead(1);
    return true;
  }
  return false;
}

bool MidiMapper::popParamEvent(MidiParamEvent& outEvent) noexcept {
  int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
  paramFifo.prepareToRead(1, start1, size1, start2, size2);
  if (size1 > 0) {
    outEvent = paramBuffer[static_cast<size_t>(start1)];
    paramFifo.finishedRead(1);
    return true;
  }
  return false;
}

std::vector<MidiMonitorEntry> MidiMapper::getMonitorEntries() const {
  const uint32_t count = juce::jmin(
      static_cast<uint32_t>(kMonitorCapacity),
      monitorCount.load(std::memory_order_acquire));
  const uint32_t writePos = monitorWriteIndex.load(std::memory_order_acquire);

  std::vector<MidiMonitorEntry> result;
  result.reserve(count);
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t idx =
        (writePos + static_cast<uint32_t>(kMonitorCapacity) - count + i) %
        static_cast<uint32_t>(kMonitorCapacity);
    result.push_back(monitorBuffer[idx]);
  }
  return result;
}

void MidiMapper::clearMonitor() {
  monitorCount.store(0, std::memory_order_release);
  monitorWriteIndex.store(0, std::memory_order_release);
}

MidiDispatchResult MidiMapper::processMessage(const juce::String& deviceId,
                                              const juce::String& deviceName,
                                              const juce::MidiMessage& message,
                                              uint32_t sampleOffset,
                                              double nowMs) {
  MidiDispatchResult result;
  if (nowMs < 0.0) nowMs = juce::Time::getMillisecondCounterHiRes();

  const Snapshot* snap = activeSnapshot.load(std::memory_order_acquire);
  if (snap == nullptr) return result;

  // Record activity for main-window MIDI LED
  if (!message.isMidiClock() && !message.isActiveSense())
    lastActivityMs.store(nowMs, std::memory_order_relaxed);

  // Handle MIDI Clock In (Phase 4)
  if (message.isMidiClock()) {
    if (snap->clockInEnabled) {
      if (lastClockPulseMs > 0.0) {
        const double deltaMs = nowMs - lastClockPulseMs;
        if (deltaMs > 1.0 && deltaMs < 200.0) {
          clockIntervalsMs[static_cast<size_t>(clockIntervalIndex)] = deltaMs;
          clockIntervalIndex = (clockIntervalIndex + 1) % kClockAveragePulses;
          if (clockIntervalCount < kClockAveragePulses) clockIntervalCount++;

          if (clockIntervalCount >= kClockAveragePulses) {
            double sum = 0.0;
            for (double v : clockIntervalsMs) sum += v;
            const double avgMs = sum / kClockAveragePulses;
            // 24 pulses per quarter note
            const double bpm = 60000.0 / (avgMs * 24.0);
            if (bpm >= 40.0 && bpm <= 300.0 &&
                std::abs(bpm - lastPublishedClockBpm) >= 0.25) {
              lastPublishedClockBpm = bpm;
              result.isClockTempoUpdate = true;
              result.detectedBpm = bpm;
            }
          }
        }
      }
      lastClockPulseMs = nowMs;
    }
    return result;
  }

  // Handle MIDI Clock Start / Stop / Continue
  if (snap->clockInEnabled) {
    if (message.isMidiStart() || message.isMidiContinue()) {
      MidiActionEvent ev;
      ev.action = ActionId::StartStopAll;
      ev.isPress = true;
      ev.sampleOffset = sampleOffset;
      ev.timestampMs = nowMs;
      result.matched = true;
      result.actions.push_back(ev);
      pushActionEvent(ev);
      return result;
    }
    if (message.isMidiStop()) {
      MidiActionEvent ev;
      ev.action = ActionId::StartStopAll;
      ev.isPress = false;
      ev.sampleOffset = sampleOffset;
      ev.timestampMs = nowMs;
      result.matched = true;
      result.actions.push_back(ev);
      pushActionEvent(ev);
      return result;
    }
  }

  // Treat Note On with velocity 0 as Note Off (standard MIDI convention)
  const bool isNoteOn =
      message.isNoteOn() && message.getVelocity() > 0;
  const bool isNoteOff =
      message.isNoteOff() || (message.isNoteOn() && message.getVelocity() == 0);
  result.isNoteOff = isNoteOff;

  // MIDI Learn capture
  if (learningActive.load(std::memory_order_acquire) &&
      !learnCaptured.load(std::memory_order_relaxed)) {
    const bool learnable = isNoteOn || message.isController() ||
                           message.isProgramChange() || message.isPitchWheel();
    if (learnable) {
      pendingLearn.channel = message.getChannel();
      if (isNoteOn) {
        pendingLearn.source = MidiSource::Note;
        pendingLearn.number = message.getNoteNumber();
        pendingLearn.supportsRelease = true;
      } else if (message.isController()) {
        pendingLearn.source = MidiSource::ControlChange;
        pendingLearn.number = message.getControllerNumber();
        pendingLearn.supportsRelease = true;
        if (learnCcNumber < 0 || learnCcNumber == pendingLearn.number) {
          learnCcNumber = pendingLearn.number;
          if (learnCcCount < static_cast<int>(learnCcValues.size()))
            learnCcValues[static_cast<size_t>(learnCcCount++)] =
                message.getControllerValue();
        }
      } else if (message.isProgramChange()) {
        pendingLearn.source = MidiSource::ProgramChange;
        pendingLearn.number = message.getProgramChangeNumber();
        pendingLearn.supportsRelease = false;
      } else {
        pendingLearn.source = MidiSource::PitchBend;
        pendingLearn.number = 0;
        pendingLearn.supportsRelease = false;
      }
      copyStringToFixed(pendingLearn.deviceId, sizeof(pendingLearn.deviceId),
                        deviceId);
      copyStringToFixed(pendingLearn.deviceName, sizeof(pendingLearn.deviceName),
                        deviceName);
      learnCaptured.store(true, std::memory_order_release);
      return result;
    }
  }

  // Build monitor entry base
  MidiMonitorEntry mon;
  mon.timestampMs = nowMs;
  mon.channel = message.getChannel();
  copyStringToFixed(mon.deviceName, sizeof(mon.deviceName), deviceName);
  if (message.isNoteOn() || message.isNoteOff()) {
    mon.source = MidiSource::Note;
    mon.data1 = message.getNoteNumber();
    mon.data2 = isNoteOff ? 0 : message.getVelocity();
  } else if (message.isController()) {
    mon.source = MidiSource::ControlChange;
    mon.data1 = message.getControllerNumber();
    mon.data2 = message.getControllerValue();
  } else if (message.isProgramChange()) {
    mon.source = MidiSource::ProgramChange;
    mon.data1 = message.getProgramChangeNumber();
    mon.data2 = 0;
  } else if (message.isPitchWheel()) {
    mon.source = MidiSource::PitchBend;
    mon.data1 = message.getPitchWheelValue();
    mon.data2 = 0;
  } else {
    copyStringToFixed(mon.actionSummary, sizeof(mon.actionSummary), "Ignored");
    pushMonitorEntry(mon);
    return result;
  }

  const auto& mappings = snap->table.mappings;
  for (size_t i = 0; i < mappings.size(); ++i) {
    const auto& m = mappings[i];
    if (!m.matchesTrigger(deviceId, deviceName, message)) continue;

    result.matched = true;

    // Parameter mapping (Phase 2: absolute, relative, soft takeover)
    if (m.isParameterMapping()) {
      float norm = 0.0f;
      if (m.source == MidiSource::ControlChange) {
        norm = static_cast<float>(message.getControllerValue()) / 127.0f;
      } else if (m.source == MidiSource::PitchBend) {
        norm = static_cast<float>(message.getPitchWheelValue()) / 16383.0f;
      } else if (isNoteOn) {
        norm = static_cast<float>(message.getVelocity()) / 127.0f;
      } else {
        continue;
      }

      MidiParamEvent pev;
      pev.mappingIndex = static_cast<int>(i);
      pev.targetKind = m.target.kind;
      pev.trackIndex = m.target.trackIndex;
      pev.sampleOffset = sampleOffset;
      pev.timestampMs = nowMs;

      if (m.isRelative() && m.source == MidiSource::ControlChange) {
        const int delta =
            decodeRelativeCcDelta(m.mode, message.getControllerValue());
        if (delta == 0) continue;
        pev.isRelative = true;
        pev.relativeDelta = delta;
        pev.normalisedValue = norm;
        pev.takeoverDirection = 0;
        pev.blockedByTakeover = false;
      } else {
        pev.normalisedValue = juce::jlimit(0.0f, 1.0f, norm);

        // Soft takeover check
        if (snap->softTakeoverEnabled) {
          const float currentTarget =
              targetValues[i].load(std::memory_order_relaxed);
          const bool latched =
              takeoverLatched[i].load(std::memory_order_relaxed);
          const float prevHw =
              lastHardwareValues[i].load(std::memory_order_relaxed);

          if (!latched) {
            constexpr float kEpsilon = 0.02f;
            const bool closeEnough =
                std::abs(pev.normalisedValue - currentTarget) <= kEpsilon;
            const bool crossed =
                prevHw >= 0.0f &&
                ((prevHw < currentTarget && pev.normalisedValue >= currentTarget) ||
                 (prevHw > currentTarget && pev.normalisedValue <= currentTarget));

            lastHardwareValues[i].store(pev.normalisedValue,
                                        std::memory_order_relaxed);

            if (closeEnough || crossed) {
              takeoverLatched[i].store(true, std::memory_order_relaxed);
              takeoverDirections[i].store(0, std::memory_order_relaxed);
            } else {
              const int dir = pev.normalisedValue < currentTarget ? 1 : -1;
              takeoverDirections[i].store(dir, std::memory_order_relaxed);
              pev.blockedByTakeover = true;
              pev.takeoverDirection = dir;
              result.blockedByTakeover = true;
              result.takeoverDirection = dir;
              copyStringToFixed(mon.actionSummary, sizeof(mon.actionSummary),
                                dir > 0 ? "Takeover: move UP"
                                        : "Takeover: move DOWN");
              pushMonitorEntry(mon);
              result.params.push_back(pev);
              continue;
            }
          } else {
            lastHardwareValues[i].store(pev.normalisedValue,
                                        std::memory_order_relaxed);
            targetValues[i].store(pev.normalisedValue,
                                  std::memory_order_relaxed);
          }
        }
      }

      copyStringToFixed(mon.actionSummary, sizeof(mon.actionSummary), "Param");
      result.params.push_back(pev);
      pushParamEvent(pev);
      continue;
    }

    // Action mapping (Phase 1: Momentary / Toggle / ProgramChange)
    if (m.action == ActionId::None) continue;

    bool isPress = true;
    bool isRelease = false;
    if (m.source == MidiSource::Note) {
      isPress = isNoteOn;
      isRelease = isNoteOff;
    } else if (m.source == MidiSource::ControlChange) {
      const int ccVal = message.getControllerValue();
      if (m.supportsRelease) {
        isPress = ccVal >= 64;
        isRelease = ccVal < 64;
      } else {
        isPress = true;
        isRelease = false;
      }
    } else if (m.source == MidiSource::ProgramChange) {
      isPress = true;
      isRelease = false;
    }

    // Debounce pedal bounce / double triggers on press
    if (isPress && snap->debounceMs > 0) {
      const double lastPress =
          lastPressTimeMs[i].load(std::memory_order_relaxed);
      if (lastPress > 0.0 && (nowMs - lastPress) < snap->debounceMs) {
        result.debounced = true;
        copyStringToFixed(mon.actionSummary, sizeof(mon.actionSummary),
                          "Debounced");
        pushMonitorEntry(mon);
        continue;
      }
      lastPressTimeMs[i].store(nowMs, std::memory_order_relaxed);
    }

    // Toggle mode flips on press and ignores release
    if (m.mode == MidiMode::Toggle) {
      if (isRelease) continue;
      const bool nextState =
          !toggleStates[i].load(std::memory_order_relaxed);
      toggleStates[i].store(nextState, std::memory_order_relaxed);
      isPress = nextState;
      isRelease = !nextState;
    }

    MidiActionEvent ev;
    ev.action = m.action;
    ev.index = m.actionIndex;
    ev.isPress = isPress;
    ev.supportsRelease = m.supportsRelease && m.mode == MidiMode::Momentary;
    ev.sampleOffset = sampleOffset;
    ev.timestampMs = nowMs;

    copyStringToFixed(mon.actionSummary, sizeof(mon.actionSummary),
                      ev.isPress ? "Action Press" : "Action Release");
    result.actions.push_back(ev);
    pushActionEvent(ev);
  }

  if (!result.matched) {
    copyStringToFixed(mon.actionSummary, sizeof(mon.actionSummary), "Unmapped");
  }
  pushMonitorEntry(mon);
  return result;
}

}  // namespace VirtualLooper
