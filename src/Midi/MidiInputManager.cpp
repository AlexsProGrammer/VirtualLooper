#include "MidiInputManager.h"

namespace VirtualLooper {

// =============================================================================
// MidiClockOutThread
// =============================================================================

MidiClockOutThread::MidiClockOutThread()
    : juce::Thread("VirtualLooperMidiClockOut") {}

MidiClockOutThread::~MidiClockOutThread() { stopClock(); }

void MidiClockOutThread::setBpm(double newBpm) noexcept {
  bpm.store(juce::jlimit(40.0, 300.0, newBpm), std::memory_order_relaxed);
}

void MidiClockOutThread::setRunning(bool shouldRun) noexcept {
  running.store(shouldRun, std::memory_order_relaxed);
}

void MidiClockOutThread::setOutput(juce::MidiOutput* output) {
  midiOutput.store(output, std::memory_order_release);
}

void MidiClockOutThread::startClock() {
  if (!isThreadRunning()) {
    running.store(true, std::memory_order_relaxed);
    startThread(juce::Thread::Priority::highest);
  } else {
    running.store(true, std::memory_order_relaxed);
  }
}

void MidiClockOutThread::stopClock() {
  running.store(false, std::memory_order_relaxed);
  signalThreadShouldExit();
  stopThread(500);
}

void MidiClockOutThread::run() {
  double nextTickMs = juce::Time::getMillisecondCounterHiRes();

  while (!threadShouldExit()) {
    if (!running.load(std::memory_order_relaxed)) {
      wait(10);
      nextTickMs = juce::Time::getMillisecondCounterHiRes();
      continue;
    }

    const double currentBpm = bpm.load(std::memory_order_relaxed);
    const double intervalMs = 60000.0 / (currentBpm * 24.0);  // 24 PPQN
    const double nowMs = juce::Time::getMillisecondCounterHiRes();

    if (nowMs >= nextTickMs) {
      if (auto* out = midiOutput.load(std::memory_order_acquire)) {
        out->sendMessageNow(juce::MidiMessage::midiClock());
      }
      nextTickMs += intervalMs;
      if (nowMs - nextTickMs > intervalMs * 4.0) nextTickMs = nowMs + intervalMs;
    } else {
      const int sleepMs = static_cast<int>(juce::jmax(1.0, nextTickMs - nowMs));
      wait(juce::jmin(sleepMs, 5));
    }
  }
}

// =============================================================================
// MidiInputManager
// =============================================================================

MidiInputManager::MidiInputManager(juce::AudioDeviceManager& dm,
                                   AudioEngine& engine,
                                   MidiMapper& mapper)
    : deviceManager(dm),
      audioEngine(engine),
      midiMapper(mapper),
      deviceListConnection(juce::MidiDeviceListConnection::make([this]() {
        juce::MessageManager::callAsync(
            [this]() { refreshAndReconnectDevices(); });
      })) {
  refreshAndReconnectDevices();
}

MidiInputManager::~MidiInputManager() {
  clockOutThread.stopClock();
  for (const auto& [id, name] : activeInputs) {
    juce::ignoreUnused(name);
    deviceManager.removeMidiInputDeviceCallback(id, this);
  }
  activeInputs.clear();
  activeOutput.reset();
}

std::vector<MidiInputManager::DeviceRecord>
MidiInputManager::getAvailableInputDevices() const {
  std::vector<DeviceRecord> result;
  const auto devices = juce::MidiInput::getAvailableDevices();
  result.reserve(static_cast<size_t>(devices.size()));
  for (const auto& d : devices) {
    DeviceRecord rec;
    rec.identifier = d.identifier;
    rec.name = d.name;
    rec.enabled = isInputDeviceEnabled(d.identifier);
    result.push_back(std::move(rec));
  }
  return result;
}

std::vector<MidiInputManager::DeviceRecord>
MidiInputManager::getAvailableOutputDevices() const {
  std::vector<DeviceRecord> result;
  const auto devices = juce::MidiOutput::getAvailableDevices();
  result.reserve(static_cast<size_t>(devices.size()));
  for (const auto& d : devices) {
    DeviceRecord rec;
    rec.identifier = d.identifier;
    rec.name = d.name;
    rec.enabled = (d.identifier == activeOutputId);
    result.push_back(std::move(rec));
  }
  return result;
}

void MidiInputManager::setInputDeviceEnabled(const juce::String& identifier,
                                             const juce::String& name,
                                             bool enabled) {
  if (enabled) {
    wantedInputs[identifier] = name;
    deviceManager.setMidiInputDeviceEnabled(identifier, true);
    if (activeInputs.find(identifier) == activeInputs.end()) {
      deviceManager.addMidiInputDeviceCallback(identifier, this);
      activeInputs[identifier] = name;
    }
  } else {
    wantedInputs.erase(identifier);
    if (activeInputs.find(identifier) != activeInputs.end()) {
      deviceManager.removeMidiInputDeviceCallback(identifier, this);
      activeInputs.erase(identifier);
    }
    deviceManager.setMidiInputDeviceEnabled(identifier, false);
  }
}

bool MidiInputManager::isInputDeviceEnabled(
    const juce::String& identifier) const {
  return activeInputs.find(identifier) != activeInputs.end();
}

void MidiInputManager::refreshAndReconnectDevices() {
  const auto available = juce::MidiInput::getAvailableDevices();
  bool anyReconnected = false;

  // Remove disconnected active inputs (keep them in wantedInputs for reconnect)
  for (auto it = activeInputs.begin(); it != activeInputs.end();) {
    bool stillPresent = false;
    for (const auto& d : available) {
      if (d.identifier == it->first) {
        stillPresent = true;
        break;
      }
    }
    if (!stillPresent) {
      deviceManager.removeMidiInputDeviceCallback(it->first, this);
      it = activeInputs.erase(it);
    } else {
      ++it;
    }
  }

  // Reconnect wanted devices: match by ID first, then by name fallback
  for (const auto& [wantedId, wantedName] : wantedInputs) {
    if (activeInputs.find(wantedId) != activeInputs.end()) continue;

    juce::String matchId;
    juce::String matchName;

    // 1) Exact identifier match
    for (const auto& d : available) {
      if (d.identifier == wantedId) {
        matchId = d.identifier;
        matchName = d.name;
        break;
      }
    }
    // 2) Fallback by name if ID changed and not already claimed
    if (matchId.isEmpty() && wantedName.isNotEmpty()) {
      for (const auto& d : available) {
        if (d.name == wantedName &&
            activeInputs.find(d.identifier) == activeInputs.end()) {
          matchId = d.identifier;
          matchName = d.name;
          break;
        }
      }
    }

    if (matchId.isNotEmpty()) {
      deviceManager.setMidiInputDeviceEnabled(matchId, true);
      deviceManager.addMidiInputDeviceCallback(matchId, this);
      activeInputs[matchId] = matchName;
      anyReconnected = true;
    }
  }

  if (anyReconnected && onDeviceReconnected) onDeviceReconnected();
}

bool MidiInputManager::setOutputDevice(const juce::String& identifier) {
  clockOutThread.setOutput(nullptr);
  activeOutput.reset();
  activeOutputId.clear();

  if (identifier.isEmpty()) return true;

  activeOutput = juce::MidiOutput::openDevice(identifier);
  if (activeOutput != nullptr) {
    activeOutputId = identifier;
    clockOutThread.setOutput(activeOutput.get());
    return true;
  }
  return false;
}

void MidiInputManager::setClockOutEnabled(bool enabled) {
  clockOutEnabled = enabled;
  if (enabled)
    clockOutThread.startClock();
  else
    clockOutThread.stopClock();
}

void MidiInputManager::updateClockOutBpm(double bpm) noexcept {
  clockOutThread.setBpm(bpm);
}

void MidiInputManager::handleIncomingMidiMessage(
    juce::MidiInput* source, const juce::MidiMessage& message) {
  const juce::String devId =
      source != nullptr ? source->getIdentifier() : juce::String();
  const juce::String devName =
      source != nullptr ? source->getName() : juce::String();

  // Compute approximate block-relative sample offset from timestamp if available
  const uint32_t sampleOffset = 0;
  const auto result = midiMapper.processMessage(devId, devName, message,
                                                sampleOffset);
  enqueueTransportCommandIfDirect(result);

  if (result.isClockTempoUpdate) {
    EngineCommand cmd;
    cmd.type = CommandType::SetBpm;
    cmd.track = -1;
    cmd.value = static_cast<float>(result.detectedBpm);
    cmd.sampleOffset = sampleOffset;
    audioEngine.enqueueMidiCommand(cmd);

    if (onClockTempoDetected) {
      const double detected = result.detectedBpm;
      juce::MessageManager::callAsync(
          [this, detected]() { onClockTempoDetected(detected); });
    }
  }
}

void MidiInputManager::enqueueTransportCommandIfDirect(
    const MidiDispatchResult& result) noexcept {
  for (const auto& p : result.params) {
    if (p.blockedByTakeover || p.isRelative) continue;
    EngineCommand cmd;
    cmd.sampleOffset = p.sampleOffset;
    if (p.targetKind == ParamTargetKind::TrackVolume && p.trackIndex >= 0) {
      cmd.type = CommandType::SetTrackVolume;
      cmd.track = static_cast<int8_t>(p.trackIndex);
      cmd.value = p.normalisedValue;
      audioEngine.enqueueMidiCommand(cmd);
    } else if (p.targetKind == ParamTargetKind::TrackPan && p.trackIndex >= 0) {
      cmd.type = CommandType::SetTrackPan;
      cmd.track = static_cast<int8_t>(p.trackIndex);
      cmd.value = p.normalisedValue * 2.0f - 1.0f;
      audioEngine.enqueueMidiCommand(cmd);
    }
  }
}

}  // namespace VirtualLooper
