# Changelog

All notable changes to VirtualLooper are documented in this file.

## [0.5.13] - 2027-01-01

### Added
- `Help → About VirtualLooper...` dialog showing the application version (`JUCE_APPLICATION_VERSION_STRING`) and Git commit hash (`VL_GIT_COMMIT`) (Plan 11 A1).
- CMake backend options `VL_ENABLE_ASIO` (default `OFF`, requires `ASIO_SDK_DIR`) and `VL_ENABLE_JACK` (auto-detected on Linux when `jack/jack.h` is present), plus a clear error message if `lib/JUCE` submodule is missing (Plan 11 A2).
- Release security hardening flags in `src/CMakeLists.txt`: `-fstack-protector-strong`, `-D_FORTIFY_SOURCE=2` (Release), and `-Wl,-z,relro,-z,now` on GCC/Clang; `/guard:cf`, `/DYNAMICBASE`, and `/NXCOMPAT` on MSVC (Plan 11 Part B).
- `SECURITY.md` describing supported versions and vulnerability reporting (Plan 11 Part B).

### Changed
- **M29**: Unified project name and version to `project(VirtualLooper LANGUAGES C CXX VERSION 0.5.13)` in `CMakeLists.txt`, reused `${PROJECT_VERSION}` across `CPACK_PACKAGE_VERSION`, `juce_add_gui_app`, and `juce_add_console_app`, and returned `JUCE_APPLICATION_VERSION_STRING` in `src/Main.cpp`.
- Bumped `cmake_minimum_required` to `3.22` to match JUCE `8.0.6`.
- Updated `.github/workflows/build.yml` Windows job to use `-DVL_ENABLE_ASIO=OFF`.
- Initialized remaining uninitialized member variables in `src/AudioEngine.h`.
- Updated `README.md` with an accurate VirtualLooper description, fixed license badge URL (`AlexsdeG/VirtualLooper`), version `0.5.13` and CMake `3.22+` badges, and honest available/planned feature statuses.
- Archived `core_update.md` to `docs/core_update.md`.

### Removed
- **M29**: Removed hard-coded JACK/ASIO include directories from `CMakeLists.txt`.
- **M30**: Deleted unused legacy `src/old_maincomponent.cpp` (5,623 lines), `juce_cmake_vscode_example.code-workspace`, duplicate `platforms/linux/JUCELoopStation.desktop` (keeping root `virtuallooper.desktop`), stale root `launch.json` and `tasks.json` (keeping `.vscode/`), and `.DS_Store` / `lib/.DS_Store` (added `.DS_Store` to `.gitignore`).
- Removed unused empty stubs `AudioEngine::processInputEffects()` and `AudioEngine::updateTracks()` and its call site.
- Removed template changelog entries from `juce_cmake_vscode_example` in `CHANGELOG.md`.

## [0.5.12] - 2027-01-01

### Added
- `Theme::TrackVisualState`, `Theme::TrackVisual`, and `Theme::getTrackVisual()` in `src/UI/Theme.h` providing canonical colour, distinct symbol, state label, and next-action button text for all 7 track states (`Empty`, `Armed`, `Recording`, `Overdubbing`, `Playing`, `Stopped`, `Muted`) so colour is never used alone (Plan 10 Part B1).
- `AdvancedAudioVisualizerComponent::pushLevelAndPeakFromAudioThread()`, sticky clip indicator (latched at peak >= 0.999, click meter or `clearClip()` to reset), and screen-reader `setTitle()`/`setDescription()` metadata (Plan 10 A1, E).
- `MenuStateManager::effectParamRestoredCallback`, `hasActiveEditSnapshot()`, and `getEditStartValue()` wired in `MainComponent` so cancelling an edit restores both engine state and UI knobs (M2).
- App-wide `juce::TooltipWindow` in `MainComponent` (Plan 10 Part C) plus tooltips and accessibility title/description on `LoopTrackComponent`'s main loop button.
- `UiUxTests` unit test suite (`src/Tests/CoreTests/UiUxTests.h`) verifying Cancel restore across general settings, track settings, input FX, and track FX; Confirm retention; `assets/menu.json` handler coverage; distinct symbols for all track states; and meter peak-hold / sticky clip behavior.

### Fixed
- **M1**: Removed the second `outputVolume` multiplication from `MainComponent::getNextAudioBlock()`'s output level meter (since `AudioEngine` already applies main volume) and published true sample peaks alongside RMS for both input and output meters.
- **M2**: `MenuStateManager::enterParameterValueEdit()` now snapshots the active parameter/setting value across all four modes (`InputFxEdit`, `TrackFxEdit`, `SettingsList`, `TrackSettings`), and `cancelParameterValue()` restores it to the model, audio engine, and knob.
- **M11**: Removed the unimplemented Phrase Memory (`saving`) and Rhythm (`rythm`) entries from `assets/menu.json`; all remaining menu entries have verified handlers.
- **M9**: Updated `LoopTrackComponent`'s main button text to display the **next action** (`● Rec`, `●+ Dub`, `▶ Play`) sourced from `Theme::getTrackVisual()`.
- **M23**: Guarded `AdvancedAudioVisualizerComponent::timerCallback()` and `SettingsWindow::timerCallback()` to only repaint / toggle visibility when displayed state actually changes.

### Changed
- Bumped version to `0.5.12` across `CMakeLists.txt`, `src/CMakeLists.txt`, `src/Main.cpp`, and `CPACK_PACKAGE_VERSION`.

## [0.5.11] - 2027-01-01

### Added
- `src/Midi/MidiMapping.h` defining `MidiSource`, `MidiMode`, `ParamTarget`, `MidiMapping`, `MidiLedRule`, `MidiMappingTable`, relative encoder decoders (two's complement, sign bit, offset 64), `ParamSpec`-based option-list mapping, conflict detection, built-in foot/knob controller templates, and versioned `MidiMappings.json` load/save helpers (Plan 09).
- `src/Midi/MidiMapper.h` / `.cpp`: lock-free, double-buffered snapshot MIDI mapper with Note On velocity-0-as-Off handling, CC & Program Change support, device ID matching with name fallback, adjustable debounce (default 30 ms), soft takeover with direction reporting, relative encoder auto-detection in Learn mode, MIDI Learn with 10 s timeout / `Esc` cancel, Clock In averaging over 24 PPQN pulses, a 50-entry lock-free MIDI monitor ring buffer, and MIDI activity timestamp tracking.
- `src/Midi/MidiInputManager.h` / `.cpp`: `AudioDeviceManager`-integrated MIDI input/output management with hot-plug reconnection via `juce::MidiDeviceListConnection`, direct enqueueing of sample-offset transport commands to `AudioEngine::enqueueMidiCommand()`, and `MidiClockOutThread` (high-priority 24 PPQN clock output).
- `src/Midi/MidiFeedback.h` / `.cpp`: track state LED feedback sender (Note or CC) that transmits on state changes and resends all states on reconnect.
- `src/UI/MidiTab.h` / `.cpp`: Settings `"MIDI"` tab with input/output device selection, conflict-highlighting mapping table, MIDI Learn button with countdown, Delete/Foot Template/Knob Template/Import/Export/Reset buttons, soft takeover & Clock In/Out toggles, debounce slider, and live 50-message MIDI monitor.
- Selected-track actions in `src/Input/LooperAction.h` (`SelectNextTrack`, `SelectPrevTrack`, `SelectedTrackRecordPlay`, `SelectedTrackStop`, `SelectedTrackUndo`, `SelectedTrackRedo`, `SelectedTrackClear`, `SelectedTrackMute`, `None`) plus `MainComponent::selectNextTrack()`, `selectPrevTrack()`, `processMidiEvents()`, and a top-right MIDI activity LED indicator.
- `LoopTrackComponent::triggerRecordPlay()` helper for external triggers.
- `MidiTests` unit test suite (`src/Tests/CoreTests/MidiTests.h`) covering Note On vel=0, CC/PC, channel/device matching, debounce, soft takeover, relative encoders & Learn detection, enum division, JSON round-trip, conflicts & templates, 50-entry monitor cap, Learn capture/timeout, and 24 PPQN Clock In averaging.

### Changed
- Enabled `AudioEngine::acceptsMidi()` and `AudioEngine::producesMidi()` (`true`).
- Extended `SettingsWindow` constructor with optional `MidiMapper*` and `MidiInputManager*` pointers to attach the `"MIDI"` tab without breaking existing callers.
- Bumped version to `0.5.11` across `CMakeLists.txt`, `src/CMakeLists.txt`, `src/Main.cpp`, and `CPACK_PACKAGE_VERSION`.

## [0.5.10] - 2027-01-01

### Added
- `src/Input/LooperAction.h` introducing the unified `VirtualLooper::ActionId`, `LooperAction`, and `ActionDispatcher` layer shared by mouse, keyboard, and future MIDI inputs.
- Complete default keyboard shortcuts in `KeybindingManager` (C1) while preserving all existing command IDs: `Space` (Start/Stop All), `Tab` (Tap Tempo), `N` (Metronome), `Cmd/Ctrl+S` / `Cmd/Ctrl+Shift+S` / `Cmd/Ctrl+O` (Save / Save As / Open), `Cmd/Ctrl+Z` / `Cmd/Ctrl+Shift+Z` (Undo / Redo), `Cmd/Ctrl+1..5` (Mute Tracks 1–5), `5..8` (Input FX Slots A–D), `Shift+5..8` (Track FX Slots A–D), `Esc` (Panic), `F6` (Move Focus Next), and `F12` (Shortcuts Overview).
- `KeybindingManager::LayoutPreset` (`QWERTZ` and `QWERTY` with Y/Z swap and replacements for `ß`, `ü`, `ä`, `ö`, `+`, `#`), `suggestPresetForSystemLanguage()`, `applyPreset()`, `findDuplicateBindings()`, `findConflict()`, `getShortcutDescription()`, `exportKeyMappings()`, `importKeyMappings()`, and `isRepeatableCommand()` (C2, C3).
- `ShortHoldKeyDetector::getHoldProgress()`, `isKeyHeld()`, `hasActiveKeys()`, `isTimerRunning()`, and `setClockFunction()` for deterministic hold timing tests.
- `MainComponent::clearAllHeldKeys()`, `toggleStartStopAll()`, `toggleMetronome()`, `triggerPanic()`, `saveCurrentProject()`, `saveProjectAs()`, `openProjectDialog()`, `undoLastAction()`, `redoLastAction()`, `toggleTrackMute()`, `handleFxSlotAction()`, `activateFxButtonSlot()`, and `showShortcutsOverview()` (F12).
- `KeyboardAndHoldTests` unit test suite covering hold threshold timing, progress reporting, focus-loss clearing, auto-repeat filtering, QWERTZ/QWERTY duplicate-free preset validation, legacy command ID preservation, and repeatable command classification.

### Fixed
- **H21**: `InputController` now records pressed `keyCode -> commandID` mappings on key-down and releases only tracked keys in `keyStateChanged()` instead of querying `getDefaultKeyPress()`. Ignored automatic key repeat except for value and volume commands (A1).
- **A2**: Implemented `MainComponent::focusLost()` and cleared active/held keys in both `InputController` and all `LoopTrackComponent`s when focus is lost or dialogs open, without firing release or hold actions.
- **A3**: Stopped `LoopTrackComponent::keyPressed()` from swallowing unhandled keys and bypassed global shortcuts while a `juce::TextEditor` has keyboard focus.
- **A4**: Connected `+` and `#` (value inc/dec keys) to `SettingsCategories`, `SettingsList`, `SettingsValue`, `TrackSettings`, and `TrackSettingsValue` menu modes.
- **H22**: Track Record/Play/Overdub, Stop, and direct FX slot shortcuts now react immediately on **Press** with zero hold-detection delay.
- **M4**: Merged the four duplicated `handleInputFxButtonClick/Hold` and `handleTrackFxButtonClick/Hold` handlers into `MainComponent::activateFxButtonSlot()`, resolving the bound effect index first and comparing effect index against `menuState.currentEffectIndex` instead of the slot index.
- **M5 & M8**: `ShortHoldKeyDetector` now fires `onHoldPress` immediately when the hold threshold is reached (not on release) and fires `onShortPress` on release only if the hold callback has not fired. Fixed `InputController` hold callbacks to switch on command IDs rather than raw key codes.
- **M6**: Unified all `LoopTrackComponent` hold timers and progress rings on `juce::Time::getMillisecondCounterHiRes()` (eliminating `currentTimeMillis()` vs `getMillisecondCounterHiRes()` mismatches) and read keyboard hold progress directly from `ShortHoldKeyDetector`.

### Changed
- **Important UX change**: Recording, playback, overdub, and stop now trigger immediately on key **press** rather than key **release** (H22). Holding Stop still clears the track once the hold threshold is reached; Undo hold is now reserved for Redo (Plan 03 Part B) rather than resetting effect parameters to master.
- `KeybindingManager::getDefaultKeyPress()` now checks the full command ID range through `track5Mute` and uses `ModifierKeys::commandModifier` (Cmd on macOS, Ctrl on Windows/Linux).
- Unified `KeybindingManager::holdTimeSeconds` default (`0.5 s`) and clamping range (`0.3..2.0 s`) with `SettingsManager::Defaults` (M7).
- Bumped version to `0.5.10` across `CMakeLists.txt`, `src/CMakeLists.txt`, `src/Main.cpp`, and `CPACK_PACKAGE_VERSION`.

## [0.5.9] - 2027-01-01

### Added
- `SettingsManager::Defaults` single source of truth for all application defaults (`bpm = 120`, `loopLengthInBeats = 4`, `buttonHoldDuration = 0.5f` with range `0.3..2.0 s`, volumes, track defaults, colors, and default FX button indices) (M7, M26).
- `SettingsManager::getAudioDeviceStateXml()`, `setAudioDeviceStateXml()`, and `clearAudioDeviceStateXml()` for storing real `AudioDeviceManager::createStateXml()` state (C10).
- `SettingsManager::getInputFxButtonBindingName()`, `setInputFxButtonBindingName()`, `getTrackFxButtonBindingName()`, `setTrackFxButtonBindingName()`, `migrateEffectBindings()`, and `resolveEffectIndex()` to persist A–D FX bindings by effect name with one-time legacy index migration (M27).
- `SettingsManager::getDefaultSettingsDirectory()` and `getSettingsDirectory()` shared with `KeybindingManager`, plus one-time migration from `JUCELoopStation/JUCELoopStation.settings` to `VirtualLooper/VirtualLooper.settings` (M26).
- `AudioEngine(SettingsManager* settingsManager = nullptr)` constructor so `MainComponent` shares its single `SettingsManager` instance instead of creating a second one (M26).
- `MainComponent::changeListenerCallback()` to safely stop recording (preserving loops), report disconnect/reconnect status, and persist device state when the audio device changes (C10).
- `AudioDeviceAndSettingsTests` unit test suite covering canonical defaults and hold duration clamping, shared `SettingsManager` initialization, audio device XML round-trip & legacy key ignoring, effect bindings by name & migration, and live session isolation from defaults.

### Fixed
- **Part A (Session Reset)**: Removed live BPM, metronome, input gain, input route volume, and main volume overwrites from `MainComponent::applySettings()`. Defaults now apply only at startup and for new sessions. Renamed the tab to `"Defaults for new sessions"` and loaded `buttonHoldDurationSlider` when opening Settings.
- **C10**: Removed the separate `AudioDeviceManager` from `SettingsWindow` and passed `MainComponent`'s live `deviceManager` into an embedded `juce::AudioDeviceSelectorComponent`. Restored device state with `setAudioChannels(2, 2, savedXml.get())`, checked `getCurrentAudioDevice()` instead of relying on `try/catch`, fell back to the default device with a status message if a saved device is missing, and ignored legacy `"Default Input"`/`"Default Output"` device entries. Added a recording warning banner and confirmation before resetting audio while recording.
- **M7**: Unified hold duration default (`0.5 s`) and range (`0.3–2.0 s`) across `SettingsManager`, `SettingsWindow`, `KeybindingsTab`, `KeybindingManager::resetToDefaults()`, and `LoopTrackComponent`.
- **M14**: Removed the unconnected Font Size slider from the Appearance tab.
- **M24**: Persisted slider changes on `sliderDragEnded()` instead of every `sliderValueChanged()` step in `SettingsWindow` and `KeybindingsTab`. Guarded verbose `EffectsProcessor` toggle/unknown-param logging behind `#if JUCE_DEBUG`.
- **M25**: Replaced the self-deleting `SettingsClosureTimer` with an owned `std::unique_ptr<juce::DialogWindow>` in `MainComponent` (re-opening Settings brings the existing window to front). Replaced raw `new juce::Label` allocations in `SettingsWindow` with `juce::OwnedArray<juce::Component>`. Fixed `KeybindingsTab` double ownership by passing `deleteComponentWhenNotNeeded = false` to `TabbedComponent::addTab()`. Protected delayed/modal callbacks in `MainComponent` and `SettingsWindow` with `juce::Component::SafePointer`. Enabled `JUCE_CHECK_MEMORY_LEAKS=1` in Debug builds.
- **M26**: Replaced `SettingsManager`'s dedicated `juce::Thread` flush thread with `juce::PropertiesFile::Options::millisecondsBeforeSaving = 500`. Consolidated settings and key mappings into a single `VirtualLooper` folder and reordered `MainComponent`'s `settingsManager` before `audioEngine`.
- **M27**: Stored A–D input and track FX button assignments by effect name instead of list position; removed/missing effect names resolve to `-1` and display as empty (`"None"`).

### Changed
- Bumped version to `0.5.9` across `CMakeLists.txt`, `src/CMakeLists.txt`, `src/Main.cpp`, and `CPACK_PACKAGE_VERSION`.

## [0.5.8] - 2027-01-01

### Added
- `src/Effects/ProcessContext.h` defining `VirtualLooper::ProcessContext`, `VirtualLooper::CarrierView`, `maxDelaySecondsForTempo()` (4.5 s worst case at 40 BPM, 1/2 note, 1.5x stereo offset), and shared musical note-division helpers (`delaySyncBeats`, `delaySyncMs`, `lfoSyncBeatsPerCycle`, `slicerStepsPerBeat`).
- `BaseEffect::process(audio, ctx)` and `EffectsProcessor::process(buffer, ctx)` for sample-accurate timing, carrier, and in-place chaining context.
- Lock-free `EffectsProcessor::effectNeedsReset` flags to reset effect internal state on the audio thread before the first block after re-enabling (M17).
- `VoCoderEffect::setCarrierView()` and `VoCoderEffect::isCarrierStopped()`, plus `EffectsProcessor::setCarrierViews()`.
- `EffectsProcessingTests` suite covering `ProcessContext` helpers, `Delay` right-channel echo & 4.5 s capacity (H13/M18), tempo sync at 60/90/120/174 BPM (H12), reset-on-enable tail clearing (M17), `GranularDelay` mono/stereo pitch parity (H15), `VoCoder` `CarrierView` wrapping/stopped/self-carrier guards (H14), `Filter` Notch attenuation (M13), `Electric` fixed-array scale quantization (M20), track effect chaining & neutral bypass (H10/H11), and live tempo changes across all input effects.

### Fixed
- **H10, H11**: Chained track effects in place via `ProcessContext`: `BeatShift` runs first (only "Future" lookahead reads `ctx.preRenderedLoop`), `BeatShift` "Past" mode, `BeatRepeat`, and `VinylFlick` read exclusively from internal ring buffers, and `Slicer` processes in place with gain only. Fixed `BeatShiftEffect` advancing `smoothedMix_` once per channel in stereo.
- **H12**: Routed `samplesPerBeat` and `beatPosition` to all effects (`Delay`, `PanningDelay`, `Tremolo`, `Slicer`) via `ProcessContext` and shared note-division helpers. Removed the commented-out `inputEffects->updateTrackTempo(-1, ...)` block from `AudioEngine::setBPM()`.
- **H13, M18**: Fixed `DelayEffect` right-channel `popSample(1, delaySamplesR, true)` so the right channel echoes properly. Expanded `DelayEffect` and `PanningDelayEffect` delay buffers to 4.5 s (`maxDelaySecondsForTempo()`), clamped read delays to buffer capacity, removed the hardcoded 2000 ms clamp in `PanningDelayEffect`, and synced `PanningDelayEffect` from `ParameterBank`.
- **H14**: `VoCoderEffect` now consumes `CarrierView` from `ProcessContext` on both input and track processors, reads at the carrier track's play position, wraps at `loopLengthInSamples`, passes dry when stopped, and refuses a track as its own carrier.
- **H15**: Moved `grain.position += grain.increment` out of `GranularDelayEffect::processGrain()` to run once per sample after all channels so stereo no longer plays one octave too high.
- **M13**: Implemented a real Notch response in `FilterEffect` (`input - (1/Q) * bandpass`) and added logarithmic skew (`0.25`) to `FilterCutoffFreq` in `assets/effects.json`.
- **M17**: Reset effect state on the audio thread before its first block whenever an effect transitions from disabled to enabled.
- **M20**: Replaced `ElectricEffect::scaleNotes` `std::vector<int>` with a fixed `std::array<int, 12>` and marked `ElectricFormant` as `"hidden": true` in `assets/effects.json`.

### Changed
- Removed dynamic buffer allocations in `DelayEffect::processBlock()` (`dryBuffer.makeCopyOf`) and `VoCoderEffect::processBlock()` (`setSize`).
- Bumped version to `0.5.8` across `CMakeLists.txt`, `src/CMakeLists.txt`, `src/Main.cpp`, and `CPACK_PACKAGE_VERSION`.

## [0.5.7] - 2027-01-01

### Added
- `src/Effects/ParamSpec.h` with canonical real-unit parameter specs, `toNormalised`/`fromNormalised`/`clampReal`, shared `stepReal` discrete stepping helper, and formatted `toText` readouts.
- `src/Effects/EffectRegistry.h` defining the canonical `VirtualLooper::EffectId` enum and `EffectSpecRegistry` loaded and validated once from `assets/effects.json`.
- `src/Effects/ParameterBank.h` providing lock-free, per-processor atomic parameter storage in real units.
- `BaseEffect::bindParameterBank()`, `getBankParam()`, `getBankParamInt()`, and `getBankParamBool()`.
- `EffectsProcessor::getParameterBank()`, `getEffectByIndex()`, and `getEffectById()` replacing the long `if/else` dispatch chains.
- `ParameterSystemTests` suite covering `ParamSpec` conversions (negative ranges, skewed frequency ranges, multi- and single-entry enums), `stepReal` mouse/keyboard consistency, `assets/effects.json` validation, `ParameterBank` round-trip for all 25 effects, cross-track isolation (H9), and `prepareToPlay()` persistence (H17).

### Fixed
- **C9**: Migrated all 25 input and track effects off shared APVTS raw pointers and listeners onto per-processor `ParameterBank` reads using real units. Fixed parameter index mismatches in `TransposeEffect` (Semitones/Mode/DryWet) and `VinylFlickEffect` (Velocity/Brake/Friction/Mix), and added `VinylFlick` routing to `EffectsProcessor::setNamedEffectParameter` / `getNamedEffectParameter`.
- **H9**: Eliminated cross-track parameter interference by isolating each `EffectsProcessor` with its own `ParameterBank`; removed shared APVTS writes from `RadioEffect` and `PanningDelayEffect`.
- **H16**: `HeaderComponent::applyEffectParamValue()`, encoder stepping, and `InputController` now only update the main parameter value/knob when editing the effect's main parameter.
- **H17**: Removed `initializeEffectParameters()` from `AudioEngine::prepareToPlay()` so audio device restarts preserve current effect settings.
- **M3**: Guarded the 20 Hz UI tick from overwriting `inputFxKnob` and `trackFxKnob` while the user is holding/dragging them.
- **M10**: Both JSON parsers in `MenuStateManager` now accept `"int"`/`"integer"` and `"bool"`/`"boolean"`. Corrected the `track_beats` description in `assets/menu.json`.

### Changed
- Renamed unprefixed VoCoder parameter IDs in `assets/effects.json` to `VoCoder_CarrierTrack`, `VoCoder_Bands`, `VoCoder_Formant`, `VoCoder_Attack`, `VoCoder_Release`, and `VoCoder_Mix`.
- Removed the hardcoded `0.5f` effect parameter overwrite loop from `MainComponent` constructor so defaults come strictly from `assets/effects.json`.
- Updated `HeaderComponent` and `InputController` to convert UI knob positions (`0..1`) to real units at the engine boundary and use `ParamSpec::stepReal()` for enum/bool stepping.
- Kept `BaseEffect(AudioProcessorValueTreeState&)` constructor compatibility until legacy effect unit tests are migrated off APVTS.
- Bumped version to `0.5.7` across `CMakeLists.txt`, `src/CMakeLists.txt`, `src/Main.cpp`, and `CPACK_PACKAGE_VERSION`.

## [0.5.6] - 2027-01-01

### Added
- `src/Engine/EngineCommand.h` with trivially copyable `EngineCommand`, lock-free SPSC `EngineCommandQueue` and `RetiredBufferQueue` backed by `juce::AbstractFifo`, `TrackState`, `AfterRecordMode`, `QuantizeMode`, `PublishedTrackState`, and `PublishedEngineState`.
- `src/Engine/Transport.h` shared sample-accurate transport clock using `double` sample position and `double` BPM with `samplesUntilNext(Beat | Bar | Loop)`.
- `AudioEngine` APIs for command enqueueing (message and MIDI queues), dropped command diagnostics, retired buffer reclamation, published lock-free state access, `AfterRecordMode`, and toggleable output limiter (`isLimiterActive()`).
- `LoopTrack::processRecording(buffer, startSample, numSamples)`, `LoopTrack::transitionAfterRecordingComplete()`, `LoopTrack::getDoublePlayPosition()`, `LoopTrack::getRecordPosition()`, and `LoopTrack::getTrackState()`.
- `RealtimeAndTransportTests` suite covering command queues, retired buffers, transport math, sample-accurate recording transition, fractional playhead stretch, atomic effect flags, output limiter & NaN sanitization, oscillator bounds guard, and continuous metronome clicks.

### Fixed
- **C6**: Initial recording completion now splits the audio block at the exact loop boundary inside `AudioEngine::processSubBlock()` and transitions immediately on the audio thread (to Overdubbing or Playing per `AfterRecordMode`). Removed the auto-transition from `LoopTrackComponent::timerCallback()`.
- **H6**: Introduced shared `Transport` clock with `double` samples-per-beat precision instead of integer rounding.
- **H18**: Replaced `std::map<juce::String, bool>` and `CriticalSection` in `EffectsProcessor` with a fixed `std::array<std::atomic<bool>, kNumEffects>`. Pre-allocated `AudioEngine` callback scratch buffers in `prepareToPlay()` and removed debug logging from `TremoloEffect::processBlock()`.
- **H19**: Added separate lock-free SPSC command queues for message and MIDI threads, retired buffer return queue, and atomic published per-track and global engine state.
- **H20**: Added −1 dBFS peak limiter (enabled by default, toggleable) with active indicator and NaN/Inf output sanitization.
- **M15**: Metronome clicks now continue seamlessly across audio block boundaries and use a distinct higher-pitched accent click for beat 1.
- **M16**: Smoothed `mainVolume`, `inputGain`, and `inputRouteVolume` over ~15 ms with `juce::SmoothedValue`.
- **M19**: Chunked `AudioEngine::processBlock()` into sub-blocks `<= preparedMaxBlockSize` and clamped oscillator mixing to available buffer bounds.

### Changed
- Stored `LoopTrack::playPosition` as `double` so fractional stretch speeds below 1x do not truncate across blocks.
- Defaulted `directMonitoringEnabled` to `false` on launch for safer output.
- Bumped version to `0.5.6` across `CMakeLists.txt`, `src/CMakeLists.txt`, `src/Main.cpp`, and `CPACK_PACKAGE_VERSION`.

## [0.5.5] - 2027-01-01

### Added
- `LoopTrack::getRecordedBPM()` and `LoopTrack::getRecordedSampleRate()` to preserve loop recording metadata.
- Original-rate loop snapshot (`originalLoopBuffer`) and periodic Catmull-Rom cubic resampling in `LoopTrack::prepareToPlay()` so repeated sample-rate switches preserve loop duration, tone frequency, and seam continuity.
- Expanded `LoopTrackTests` with deterministic coverage for C8 (stereo channel sync), C3 (fixed loop length on BPM changes), C4 (sample-rate resampling), C7 (overdub position and guards), H5 (seamless loop boundary), and H7 (stop playback preserving undo).

### Fixed
- **C8**: Reset floating-point `readPos` inside the channel loop in `LoopTrack::getPlaybackSegment()` so left and right channels stay in sync across all block sizes, directions, and stretch values.
- **C3**: `LoopTrack::updateBPM()` and `AudioEngine::setTrackLoopLength()` only recalculate loop length when a track is empty and idle; `LoopTrack::startRecording()` refuses tracks with existing content. Logged/tooltipped `"Loops keep their original tempo"` when BPM changes while loops exist.
- **C4**: `LoopTrack::prepareToPlay()` preserves and resamples recorded loops from their original snapshot instead of discarding content when the sample rate changes; scales play/record positions and clears stale undo buffers.
- **C7**: `LoopTrack::startOverdubbing()` now prepares undo buffers and sets `recordPosition = playPosition` before arming recording/overdubbing flags, and blocks overdubbing on reversed or time-stretched tracks.
- **H5**: `LoopTrack::applyLoopCrossfade()` now fades the active `loopLengthInSamples` region (~5 ms fade-in/fade-out) once when the initial recording finishes rather than re-fading the full buffer on every overdub; removed the unreachable condition in `LoopTrack::stopRecording()`.
- **H7 (Part 1)**: Global stop in `MainComponent` now calls `stopRecording()` before `stopPlayback()` (and includes overdubbing tracks), and `LoopTrack::stopPlayback()` finishes any running overdub cleanly so undo data is preserved regardless of stop order.

### Changed
- `LoopTrack::startOverdubbing()` now returns `bool` so `AudioEngine::startRecording()` reports when overdubbing is refused.
- Bumped version to `0.5.5` across `CMakeLists.txt`, `src/CMakeLists.txt`, `src/Main.cpp`, and `CPACK_PACKAGE_VERSION`.

## [0.5.4] - 2027-01-01

### Added
- `LoopTrack::TrackProjectData`, `LoopTrack::parseFromXml`, and `LoopTrack::applyProjectData` with shared `LoopTrack::kMaxLoopSeconds` constant.
- Multi-header recovery in `AudioEngine::loadProject` for project files previously corrupted by appended XML documents, returning an optional recovery notice without modifying the original file.
- `ProjectAndExportTests` test suite covering overwrite-safe saving, multi-header recovery, malformed file rejection, empty-session clearing, non-finite sample sanitization, and WAV export.

### Fixed
- **C2**: `AudioEngine::saveProject` now writes via `juce::TemporaryFile` and atomically replaces the target file, returning `juce::Result`.
- **C5**: `AudioEngine::loadProject` and `LoopTrack::parseFromXml` validate root tag, track indices, 64-bit audio sample lengths and byte sizes, Base64 decoding, parameter bounds, and finite audio samples before mutating live session state.
- **H3**: Loading a valid project stops and clears all tracks and resets missing input effects before applying the new session; `MainComponent::loadProject` holds `deviceManager.getAudioCallbackLock()` during the swap and refreshes track and header UI state.
- **C1**: `AudioEngine::exportAudio` transfers output stream ownership to `juce::AudioFormatWriter` only after creation succeeds, writes 24-bit WAV via `juce::TemporaryFile`, checks `Track::hasContent()` before exporting, and returns `juce::Result`.

### Changed
- `MainComponent::saveProject` and `MainComponent::exportAudio` append default `.jls`/`.wav` extensions when missing, enable `warnAboutOverwriting`, and display success/failure dialogs.
- Hidden the "Export as MP3..." menu item when `JUCE_USE_LAME_AUDIO_FORMAT` is not enabled.
- Bumped version to `0.5.4` across `CMakeLists.txt`, `src/CMakeLists.txt`, `src/Main.cpp`, and `CPACK_PACKAGE_VERSION`.

## [0.5.3] - 2027-01-01

### Added
- Separate `VirtualLooperTests` console test runner executable with CTest integration (`VIRTUALLOOPER_BUILD_TESTS` option, default `ON`).
- `--test-filter=<text>` flag in the test runner to execute matching suites only.
- Expected-failure support (`registerExpectedFailure` / `markExpectedFailure`) and `expectNear` tolerance helper in `TestSuite`.
- Deterministic headless `EngineRig` test helper (`src/Tests/Helpers/EngineRig.h`) with signal generators (`impulse`, `constant`, `sine`, `sweep`) and measurement utilities (`firstSampleAbove`, `rms`, `maxJump`, `strongestFrequency`).
- Optional custom settings directory overrides for `SettingsManager` and `KeybindingManager`, and headless `openAudioDevice` option for `MainComponent`, isolating UI tests from user settings and hardware audio devices.
- GitHub Actions CI workflow (`.github/workflows/build.yml`) with Linux release + CTest, Linux ASan/UBSan, Windows build-only, and macOS build-only jobs.

### Changed
- `TestRunner::runAllTests()` now returns the failure count and prints failures and summaries to stdout in addition to `test_log.txt`; `VirtualLooperTests` exits with non-zero status on unexpected failures or unexpected passes.
- Removed test sources, `--run-tests`, and the "Run System Tests" menu entry from the `JUCELoopStation` application binary.
- Updated `AudioEngineTests`, `LoopTrackTests`, `RobotEffectTests`, `ChorusEffectTests`, and `HeaderComponentTests` to use tolerant float comparisons (`expectNear`).
- Marked known failing effect tests tracked by plans 05 and 06 as expected failures.
- Aligned version strings across `CMakeLists.txt`, `src/CMakeLists.txt`, `src/Main.cpp`, and `CPACK_PACKAGE_VERSION` to `0.5.3`.

## [0.5.2]

- Previous release tag.
- Updated README with screenshot and updated `BUILD.md` for Windows and Linux Fedora RPM packaging.
