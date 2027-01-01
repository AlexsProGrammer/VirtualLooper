#pragma once

#include <JuceHeader.h>

#include <array>
#include <vector>

#include "../Engine/EngineCommand.h"
#include "MidiMapping.h"

namespace VirtualLooper {

/**
 * Sends track state LED feedback messages (Note or CC) to a MIDI output.
 * Only transmits when a track's state changes, or on resendAll() after
 * device reconnection.
 */
class MidiFeedback {
 public:
  static constexpr int kNumTracks = 5;

  MidiFeedback() = default;

  void setRules(const std::vector<MidiLedRule>& newRules) { rules = newRules; }
  const std::vector<MidiLedRule>& getRules() const noexcept { return rules; }

  void updateTrackState(juce::MidiOutput* output, int trackIndex,
                        TrackState state);

  void resendAll(juce::MidiOutput* output,
                 const std::array<TrackState, kNumTracks>& states);

 private:
  void sendRuleForTrack(juce::MidiOutput* output, int trackIndex,
                        TrackState state);

  std::vector<MidiLedRule> rules;
  std::array<TrackState, kNumTracks> lastSentStates{
      TrackState::Empty, TrackState::Empty, TrackState::Empty,
      TrackState::Empty, TrackState::Empty};
  std::array<bool, kNumTracks> hasSent{false, false, false, false, false};
};

}  // namespace VirtualLooper
