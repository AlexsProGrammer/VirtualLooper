#include "MidiFeedback.h"

namespace VirtualLooper {

void MidiFeedback::updateTrackState(juce::MidiOutput* output, int trackIndex,
                                    TrackState state) {
  if (trackIndex < 0 || trackIndex >= kNumTracks) return;
  const auto idx = static_cast<size_t>(trackIndex);
  if (hasSent[idx] && lastSentStates[idx] == state) return;

  lastSentStates[idx] = state;
  hasSent[idx] = true;
  sendRuleForTrack(output, trackIndex, state);
}

void MidiFeedback::resendAll(juce::MidiOutput* output,
                             const std::array<TrackState, kNumTracks>& states) {
  for (int i = 0; i < kNumTracks; ++i) {
    lastSentStates[static_cast<size_t>(i)] = states[static_cast<size_t>(i)];
    hasSent[static_cast<size_t>(i)] = true;
    sendRuleForTrack(output, i, states[static_cast<size_t>(i)]);
  }
}

void MidiFeedback::sendRuleForTrack(juce::MidiOutput* output, int trackIndex,
                                    TrackState state) {
  if (output == nullptr) return;
  for (const auto& rule : rules) {
    if (rule.state != state) continue;
    const int noteOrCc = juce::jlimit(0, 127, rule.number + trackIndex);
    const int val = juce::jlimit(0, 127, rule.value);
    const int ch = juce::jlimit(1, 16, rule.channel);
    if (rule.isNote) {
      output->sendMessageNow(juce::MidiMessage::noteOn(
          ch, noteOrCc, static_cast<juce::uint8>(val)));
    } else {
      output->sendMessageNow(
          juce::MidiMessage::controllerEvent(ch, noteOrCc, val));
    }
  }
}

}  // namespace VirtualLooper
