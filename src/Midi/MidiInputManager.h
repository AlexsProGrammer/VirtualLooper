#pragma once

#include <JuceHeader.h>

#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <vector>

#include "../AudioEngine.h"
#include "MidiMapper.h"

namespace VirtualLooper {

/**
 * High-priority thread that transmits 24 PPQN MIDI clock messages to enabled
 * MIDI outputs when Clock Out is active.
 */
class MidiClockOutThread : public juce::Thread {
 public:
  MidiClockOutThread();
  ~MidiClockOutThread() override;

  void setBpm(double newBpm) noexcept;
  void setRunning(bool shouldRun) noexcept;
  void setOutput(juce::MidiOutput* output);
  void startClock();
  void stopClock();

 private:
  void run() override;

  std::atomic<double> bpm{120.0};
  std::atomic<bool> running{false};
  std::atomic<juce::MidiOutput*> midiOutput{nullptr};
};

/**
 * Manages MIDI input/output devices through AudioDeviceManager, handles
 * hot-plug connect/disconnect reconnection (ID first, then name fallback),
 * forwards incoming MIDI to MidiMapper, and enqueues sample-offset transport
 * commands directly into AudioEngine's lock-free MIDI command queue.
 */
class MidiInputManager : public juce::MidiInputCallback {
 public:
  struct DeviceRecord {
    juce::String identifier;
    juce::String name;
    bool enabled = false;
  };

  MidiInputManager(juce::AudioDeviceManager& deviceManager,
                   AudioEngine& audioEngine,
                   MidiMapper& midiMapper);
  ~MidiInputManager() override;

  /** Scans available MIDI input devices and reconnects previously enabled ones. */
  void refreshAndReconnectDevices();

  /** Returns all currently available MIDI input devices. */
  std::vector<DeviceRecord> getAvailableInputDevices() const;

  /** Enables or disables a MIDI input device via AudioDeviceManager. */
  void setInputDeviceEnabled(const juce::String& identifier,
                             const juce::String& name,
                             bool enabled);

  bool isInputDeviceEnabled(const juce::String& identifier) const;

  /** Opens/selects an optional MIDI output device for LED feedback / clock out. */
  bool setOutputDevice(const juce::String& identifier);
  juce::String getActiveOutputDeviceId() const { return activeOutputId; }
  juce::MidiOutput* getActiveOutput() const { return activeOutput.get(); }
  std::vector<DeviceRecord> getAvailableOutputDevices() const;

  /** Enables/disables MIDI Clock Out transmission. */
  void setClockOutEnabled(bool enabled);
  bool isClockOutEnabled() const noexcept { return clockOutEnabled; }
  void updateClockOutBpm(double bpm) noexcept;

  /** Callback invoked on reconnect (e.g., to resend LED feedback states). */
  std::function<void()> onDeviceReconnected;

  /** Callback invoked when Clock In detects a stable tempo change. */
  std::function<void(double)> onClockTempoDetected;

  // juce::MidiInputCallback
  void handleIncomingMidiMessage(juce::MidiInput* source,
                                 const juce::MidiMessage& message) override;

 private:
  void enqueueTransportCommandIfDirect(const MidiDispatchResult& result) noexcept;

  juce::AudioDeviceManager& deviceManager;
  AudioEngine& audioEngine;
  MidiMapper& midiMapper;

  juce::MidiDeviceListConnection deviceListConnection;

  // Tracked enabled inputs (identifier -> name) for hot-plug reconnection
  std::map<juce::String, juce::String> wantedInputs;
  std::map<juce::String, juce::String> activeInputs;

  // Optional output device for LED feedback & Clock Out
  std::unique_ptr<juce::MidiOutput> activeOutput;
  juce::String activeOutputId;
  bool clockOutEnabled = false;
  MidiClockOutThread clockOutThread;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MidiInputManager)
};

}  // namespace VirtualLooper
