/*
  ==============================================================================

    EngineCommand.h
    Lock-free SPSC command queue and published state for AudioEngine.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <cstdint>
#include <type_traits>

enum class TrackState : uint8_t {
  Empty = 0,
  Armed,
  Recording,
  Overdubbing,
  Playing,
  Stopped
};

enum class AfterRecordMode : uint8_t {
  Overdub = 0,
  Play
};

enum class QuantizeMode : uint8_t {
  Off = 0,
  Beat,
  Bar,
  MasterLoop
};

enum class CommandType : uint8_t {
  Record = 0,
  Play,
  Overdub,
  Stop,
  Clear,
  Undo,
  Redo,
  StartAll,
  StopAll,
  SetTrackVolume,
  SetTrackPan,
  SetMute,
  SetBpm,
  SwapBuffer
};

struct EngineCommand {
  CommandType type = CommandType::Stop;
  int8_t track = -1;  // -1 = global
  float value = 0.0f;
  void* payload = nullptr;  // ownership transfers with the command
  uint32_t sampleOffset = 0;  // position inside the block (used by MIDI)
};

static_assert(std::is_trivially_copyable_v<EngineCommand>,
              "EngineCommand must be trivially copyable for lock-free transfer");

/**
 * Single-producer, single-consumer lock-free command queue backed by
 * juce::AbstractFifo. Separate instances are used for the message thread
 * and the MIDI thread.
 */
template <size_t Capacity = 256>
class EngineCommandQueue {
 public:
  EngineCommandQueue() : fifo(static_cast<int>(Capacity)) {}

  bool push(const EngineCommand& cmd) noexcept {
    int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
    fifo.prepareToWrite(1, start1, size1, start2, size2);
    if (size1 > 0) {
      buffer[static_cast<size_t>(start1)] = cmd;
      fifo.finishedWrite(1);
      return true;
    }
    droppedCount.fetch_add(1, std::memory_order_relaxed);
    return false;
  }

  bool pop(EngineCommand& outCmd) noexcept {
    int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
    fifo.prepareToRead(1, start1, size1, start2, size2);
    if (size1 > 0) {
      outCmd = buffer[static_cast<size_t>(start1)];
      fifo.finishedRead(1);
      return true;
    }
    return false;
  }

  uint64_t getDroppedCount() const noexcept {
    return droppedCount.load(std::memory_order_relaxed);
  }

  void resetDroppedCount() noexcept {
    droppedCount.store(0, std::memory_order_relaxed);
  }

  int getNumReady() const noexcept { return fifo.getNumReady(); }

 private:
  juce::AbstractFifo fifo;
  std::array<EngineCommand, Capacity> buffer{};
  std::atomic<uint64_t> droppedCount{0};
};

/**
 * Lock-free SPSC queue for returning old AudioBuffers from the audio thread
 * back to the message thread for deallocation.
 */
template <size_t Capacity = 64>
class RetiredBufferQueue {
 public:
  RetiredBufferQueue() : fifo(static_cast<int>(Capacity)) {}

  bool push(juce::AudioBuffer<float>* ptr) noexcept {
    if (ptr == nullptr) return true;
    int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
    fifo.prepareToWrite(1, start1, size1, start2, size2);
    if (size1 > 0) {
      buffer[static_cast<size_t>(start1)] = ptr;
      fifo.finishedWrite(1);
      return true;
    }
    return false;
  }

  juce::AudioBuffer<float>* pop() noexcept {
    int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
    fifo.prepareToRead(1, start1, size1, start2, size2);
    if (size1 > 0) {
      auto* ptr = buffer[static_cast<size_t>(start1)];
      buffer[static_cast<size_t>(start1)] = nullptr;
      fifo.finishedRead(1);
      return ptr;
    }
    return nullptr;
  }

 private:
  juce::AbstractFifo fifo;
  std::array<juce::AudioBuffer<float>*, Capacity> buffer{};
};

/**
 * Per-track state published by the audio thread for lock-free UI reads.
 */
struct PublishedTrackState {
  std::atomic<TrackState> state{TrackState::Empty};
  std::atomic<double> playPosition{0.0};
  std::atomic<int> recordPosition{0};
  std::atomic<int> loopLengthSamples{0};
  std::atomic<float> level{0.0f};
};

/**
 * Global transport/engine state published by the audio thread.
 */
struct PublishedEngineState {
  std::atomic<double> bpm{120.0};
  std::atomic<double> samplePosition{0.0};
  std::atomic<int> currentBeat{1};
  std::atomic<int> currentBar{1};
  std::atomic<uint64_t> droppedCommands{0};
  std::atomic<bool> limiterActive{false};
};
