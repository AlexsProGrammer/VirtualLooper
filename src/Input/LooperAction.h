#pragma once

#include <JuceHeader.h>

namespace VirtualLooper {

/**
 * Unified input action identifiers shared by mouse, keyboard, and MIDI inputs.
 */
enum class ActionId {
  TrackRecordPlay,
  TrackStop,
  TrackUndo,
  TrackRedo,
  TrackClear,
  TrackMute,
  TrackEdit,
  TrackFx,

  StartStopAll,
  UndoLast,
  RedoLast,
  TapTempo,
  MetronomeToggle,
  Panic,

  InputFxSlot,
  TrackFxSlot,

  MenuOpen,
  MenuEnter,
  MenuExit,
  ValueUp,
  ValueDown,

  SaveProject,
  SaveProjectAs,
  OpenProject,
  ShowShortcuts,

  // Plan 09: selected-track foot controller actions
  SelectNextTrack,
  SelectPrevTrack,
  SelectedTrackRecordPlay,
  SelectedTrackStop,
  SelectedTrackUndo,
  SelectedTrackRedo,
  SelectedTrackClear,
  SelectedTrackMute,
  None
};

/**
 * Transport-agnostic action dispatched from any input source.
 */
struct LooperAction {
  enum class Phase { Press, Release };

  ActionId id = ActionId::TrackRecordPlay;
  int index = -1;  // Track index (0..4) or FX slot index (0..3)
  Phase phase = Phase::Press;
};

/**
 * Interface implemented by objects that execute LooperAction events.
 */
class ActionDispatcher {
 public:
  virtual ~ActionDispatcher() = default;
  virtual void dispatch(const LooperAction& action) = 0;
};

}  // namespace VirtualLooper
