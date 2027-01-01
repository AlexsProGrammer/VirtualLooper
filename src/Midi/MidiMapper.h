#pragma once

#include <JuceHeader.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

#include "../Engine/EngineCommand.h"
#include "MidiMapping.h"

namespace VirtualLooper {

struct MidiActionEvent {
  ActionId action = ActionId::None;
  int index = -1;
  bool isPress = true;
  bool supportsRelease = true;
  uint32_t sampleOffset = 0;
  double timestampMs = 0.0;
};

struct MidiParamEvent {
  int mappingIndex = -1;
  ParamTargetKind targetKind = ParamTargetKind::None;
  int trackIndex = -1;
  float normalisedValue = 0.0f;
  bool isRelative = false;
  int relativeDelta = 0;
  int takeoverDirection = 0;  // -1 = hardware below target, +1 = above, 0 = latched
  bool blockedByTakeover = false;
  uint32_t sampleOffset = 0;
  double timestampMs = 0.0;
};

struct MidiMonitorEntry {
  double timestampMs = 0.0;
  int channel = 0;
  MidiSource source = MidiSource::ControlChange;
  int data1 = 0;
  int data2 = 0;
  char deviceName[48]{};
  char actionSummary[64]{};
  bool isClock = false;
};

struct MidiDispatchResult {
  bool matched = false;
  bool debounced = false;
  bool blockedByTakeover = false;
  int takeoverDirection = 0;
  bool isNoteOff = false;
  bool isClockTempoUpdate = false;
  double detectedBpm = 0.0;
  std::vector<MidiActionEvent> actions;
  std::vector<MidiParamEvent> params;
};

/**
 * Lock-free MIDI message -> action / parameter mapper.
 *
 * The message thread prepares immutable snapshots and swaps them atomically.
 * The MIDI thread only reads the current snapshot and writes to fixed-size
 * SPSC ring buffers (no allocations, no locks, no UI calls).
 */
class MidiMapper {
 public:
  static constexpr size_t kMaxMappings = 256;
  static constexpr size_t kMonitorCapacity = 50;
  static constexpr size_t kEventQueueCapacity = 128;
  static constexpr int kClockAveragePulses = 24;
  static constexpr double kLearnTimeoutMs = 10000.0;

  MidiMapper();
  ~MidiMapper() = default;

  /** Message thread: atomically publishes a new mapping table snapshot. */
  void setMappingTable(const MidiMappingTable& newTable);

  /** Message thread: returns a copy of the currently published table. */
  MidiMappingTable getMappingTable() const;

  /** Message thread: loads MidiMappings.json from disk and publishes it. */
  bool loadFromFile(const juce::File& file);

  /** Message thread: saves the current mapping table to MidiMappings.json. */
  bool saveToFile(const juce::File& file) const;

  /** Message thread: resets mappings to empty defaults. */
  void resetToDefaults();

  /** Message thread: updates current known normalized value for soft takeover. */
  void setKnownParameterValue(int mappingIndex, float normalisedValue) noexcept;

  /** Message thread: returns takeover direction (-1, 0, +1) for a mapping. */
  int getTakeoverDirection(int mappingIndex) const noexcept;

  /** Message thread: enables/disables soft takeover immediately. */
  void setSoftTakeoverEnabled(bool enabled);

  /** Message thread: updates debounce window (0..200 ms). */
  void setDebounceMs(int ms);

  /** Message thread: enables/disables MIDI clock input sync. */
  void setClockInEnabled(bool enabled);

  // ===========================================================================
  // MIDI Learn (message thread starts/cancels; MIDI thread captures)
  // ===========================================================================
  void startLearn(std::function<void(const MidiMapping&)> onLearned,
                  std::function<void()> onCancelled = nullptr);
  void cancelLearn();
  bool isLearning() const noexcept {
    return learningActive.load(std::memory_order_acquire);
  }
  double getLearnRemainingSeconds(double nowMs) const noexcept;
  /** Call periodically from the UI timer to time out Learn after 10 seconds
      and deliver captured learn messages on the message thread. */
  void pollLearn(double nowMs);

  // ===========================================================================
  // MIDI thread entry point (no locks, no allocations)
  // ===========================================================================
  MidiDispatchResult processMessage(const juce::String& deviceId,
                                    const juce::String& deviceName,
                                    const juce::MidiMessage& message,
                                    uint32_t sampleOffset = 0,
                                    double nowMs = -1.0);

  // ===========================================================================
  // Message thread consumption (drain ring buffers)
  // ===========================================================================
  bool popActionEvent(MidiActionEvent& outEvent) noexcept;
  bool popParamEvent(MidiParamEvent& outEvent) noexcept;
  std::vector<MidiMonitorEntry> getMonitorEntries() const;
  void clearMonitor();

  double getLastActivityMs() const noexcept {
    return lastActivityMs.load(std::memory_order_relaxed);
  }
  bool wasRecentlyActive(double nowMs, double windowMs = 150.0) const noexcept {
    const double last = lastActivityMs.load(std::memory_order_relaxed);
    return last > 0.0 && (nowMs - last) <= windowMs;
  }

 private:
  struct Snapshot {
    MidiMappingTable table;
    int debounceMs = 30;
    bool softTakeoverEnabled = true;
    bool clockInEnabled = false;
  };

  struct DebounceState {
    uint64_t lastTriggerMs = 0;
  };

  struct TakeoverState {
    bool latched = false;
    float currentTargetValue = 0.0f;
    float lastHardwareValue = -1.0f;
    int direction = 0;  // -1 = need lower, +1 = need higher, 0 = latched
  };

  struct PendingLearnCapture {
    bool ready = false;
    int channel = 0;
    MidiSource source = MidiSource::ControlChange;
    int number = 0;
    bool supportsRelease = true;
    char deviceId[128]{};
    char deviceName[64]{};
  };

  static void copyStringToFixed(char* dest, size_t destSize,
                                const juce::String& src) noexcept;
  void pushMonitorEntry(const MidiMonitorEntry& entry) noexcept;
  bool pushActionEvent(const MidiActionEvent& ev) noexcept;
  bool pushParamEvent(const MidiParamEvent& ev) noexcept;

  // Double-buffered snapshots: message thread builds into inactive slot and
  // swaps activeSnapshot pointer atomically. Previous snapshot stays alive
  // because we hold both in owned snapshots + retire queue.
  std::shared_ptr<const Snapshot> snapshotA;
  std::shared_ptr<const Snapshot> snapshotB;
  std::atomic<const Snapshot*> activeSnapshot{nullptr};
  MidiMappingTable messageThreadTable;

  std::array<std::atomic<double>, kMaxMappings> lastPressTimeMs{};
  std::array<std::atomic<bool>, kMaxMappings> toggleStates{};
  std::array<std::atomic<float>, kMaxMappings> targetValues{};
  std::array<std::atomic<float>, kMaxMappings> lastHardwareValues{};
  std::array<std::atomic<bool>, kMaxMappings> takeoverLatched{};
  std::array<std::atomic<int>, kMaxMappings> takeoverDirections{};

  // Clock In averaging state (MIDI thread only)
  std::array<double, kClockAveragePulses> clockIntervalsMs{};
  int clockIntervalIndex = 0;
  int clockIntervalCount = 0;
  double lastClockPulseMs = 0.0;
  double lastPublishedClockBpm = 0.0;

  // Activity indicator
  std::atomic<double> lastActivityMs{0.0};

  // Lock-free monitor ring buffer (fixed-size, last 50 entries)
  std::array<MidiMonitorEntry, kMonitorCapacity> monitorBuffer{};
  std::atomic<uint32_t> monitorWriteIndex{0};
  std::atomic<uint32_t> monitorCount{0};

  // Lock-free SPSC queues for message thread
  juce::AbstractFifo actionFifo{static_cast<int>(kEventQueueCapacity)};
  std::array<MidiActionEvent, kEventQueueCapacity> actionBuffer{};

  juce::AbstractFifo paramFifo{static_cast<int>(kEventQueueCapacity)};
  std::array<MidiParamEvent, kEventQueueCapacity> paramBuffer{};

  // MIDI Learn state
  std::atomic<bool> learningActive{false};
  std::atomic<double> learnStartMs{0.0};
  std::atomic<bool> learnCaptured{false};
  PendingLearnCapture pendingLearn;
  std::function<void(const MidiMapping&)> learnCallback;
  std::function<void()> learnCancelCallback;

  // Relative encoder detection buffer during Learn (up to 4 samples)
  std::array<int, 4> learnCcValues{};
  int learnCcCount = 0;
  int learnCcNumber = -1;
};

}  // namespace VirtualLooper
