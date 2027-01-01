# VirtualLooper: Full Audit

| | |
|---|---|
| Date | 2027-01-01 |
| Revision | `6c0d15d` (`main`), app version 0.5.2 |
| Scope | First-party code in `src/`, `assets/*.json`, build and packaging files, docs |
| Changes made | None. This file is the only addition to the repository |

## Contents

1. [Summary](#1-summary)
2. [How this was checked](#2-how-this-was-checked)
3. [Critical findings](#3-critical-findings)
4. [High findings](#4-high-findings)
5. [Medium findings](#5-medium-findings)
6. [Effects matrix](#6-effects-matrix)
7. [Keyboard shortcuts](#7-keyboard-shortcuts)
8. [MIDI integration](#8-midi-integration)
9. [UI/UX improvements](#9-uiux-improvements)
10. [Security overview](#10-security-overview)
11. [Recommended order of work](#11-recommended-order-of-work)

---

## 1. Summary

The app has a good base. Loop buffers are pre-allocated, the track model is clear, there are many effects, and CPU load is comfortable: 5 tracks with every effect enabled used about 43% of the time available per audio callback on the test PC (512 samples, 44.1 kHz). The problems are mostly in how the parts connect.

| Severity | Count | Meaning |
|---|---|---|
| **Critical** | 10 | Crashes, loses work, corrupts recordings, or breaks a core feature |
| **High** | 22 | A feature is wrong, unreliable or missing in a way users will notice |
| **Medium** | 30 | Polish, maintainability, smaller bugs, limited impact |

**The five most important points**

1. **Saving and exporting are not safe.** Saving over an existing project leaves the *old* session in the file, and WAV export crashes the app ([C1](#c1), [C2](#c2)).
2. **Recorded loops can be damaged by unrelated actions.** Changing BPM changes the length of finished loops, and raising the sample rate erases them ([C3](#c3), [C4](#c4)).
3. **Recording and overdubbing are not sample-accurate.** The UI timer controls the switch to overdub, and overdubs land at the wrong place in the loop ([C6](#c6), [C7](#c7)).
4. **Many effect knobs do nothing or select the wrong option.** UI, engine and effects disagree about what a parameter value means ([C9](#c9)).
5. **There is no MIDI support yet.** Fix the parameter system first, because MIDI CC would inherit the same errors ([H1](#h1), [section 8](#8-midi-integration)).

---

## 2. How this was checked

- **Code reading** of the first-party source, focusing on the engine, tracks, effects, input handling, settings and persistence.
- **Test harness** built outside the repository. It compiles the real source files against the pinned JUCE commit (`51a8a6d`), drives `AudioEngine` with test signals, and measures the output. Memory errors were confirmed with AddressSanitizer.
- **The app's own test suite**: 363 checks passed, 10 failed.

Each finding has one of these labels:

- **Reproduced**: observed by running the real code.
- **Code**: found by reading the code, not run.

**Not tested:** the live GUI, real audio hardware, real key presses, and Windows/macOS builds. All UI and keyboard findings are therefore labelled *Code*. These parts were only skimmed: the oscillator window, the visualizer, `Effects/Extra`, and the inner DSP of Warp, G2B, LoFi, Reverb, EQ, SlowGear and Distortion.

---

## 3. Critical findings

<a id="c1"></a>
### C1. WAV export crashes the app · Reproduced

[AudioEngine.cpp:1181-1222](src/AudioEngine.cpp#L1181-L1222)

Two objects own the same file stream: `fileStream` and the JUCE writer. The stream is deleted first, then the writer uses it. AddressSanitizer reports a heap use-after-free, and the release build ends with a segmentation fault, with or without recorded content.

**Related export problems**

- **MP3 export creates an empty 0-byte file** and shows no error, because the MP3 encoder is not compiled in. *Reproduced.*
- The mixdown runs every track's *effects* one after another over the *whole mix*, so the export would not match what you hear ([AudioEngine.cpp:1208-1214](src/AudioEngine.cpp#L1208-L1214)). *Code.*
- Mute, reverse and stretch are ignored. *Code.*
- It uses the live effect instances on the UI thread while the audio thread is also using them. *Code.*

**Fix:** release the stream to the writer once the writer has been created. Render offline with separate effect instances, using the same per-track signal path as playback. Hide MP3 until an encoder is available.

<a id="c2"></a>
### C2. Saving over an existing project keeps the old session · Reproduced

[AudioEngine.cpp:1148-1157](src/AudioEngine.cpp#L1148-L1157)

`file.createOutputStream()` appends to an existing file. After a second save, the file contained two XML documents (1600 → 3199 bytes), and loading returned the **first, old** one: saved BPM 77, loaded BPM 104. The user believes the work is saved, but it is not.

**Fix:** write to a `juce::TemporaryFile` and then replace the target. This also protects against a crash or full disk during saving. Report success or failure.

**Existing files:** projects already saved twice can often be recovered, because the newer document is still at the end of the file.

<a id="c3"></a>
### C3. Changing BPM changes the length of finished loops · Reproduced

[LoopTrack.cpp:621-631](src/LoopTrack.cpp#L621-L631), [LoopTrack.cpp:661-710](src/LoopTrack.cpp#L661-L710)

`updateBPM()` recalculates the loop length even when a track has audio. A 4-beat loop recorded at 120 BPM (88,200 samples) became 70,560 samples at 150 BPM, which cuts off the end, and 117,600 at 90 BPM, which adds silence. The audio is not time-stretched.

It can be triggered by tap tempo, the tempo menu, loading a project, and **closing the Settings window** ([C10](#c10)). It also breaks undo, because the undo mask no longer matches the loop length ([LoopTrack.cpp:840-845](src/LoopTrack.cpp#L840-L845)).

**Fix:** keep the recorded length fixed while a track has content. Then choose a clear tempo rule: lock the tempo while loops exist, or time-stretch the tracks that are synced to tempo.

<a id="c4"></a>
### C4. Raising the sample rate erases all loops · Reproduced

[LoopTrack.cpp:54-59](src/LoopTrack.cpp#L54-L59)

If the device restarts at a higher rate, the buffer is re-created without keeping its contents. The loop went from a level of 0.5 to 0.0 while `hasContent` stayed true, so the UI still shows a recorded track. At a *lower* rate, old loops play at the wrong speed and pitch. Switching audio devices can trigger this.

**Fix:** store the recording sample rate with each loop and resample when the device rate changes. Save that rate in the project file too.

<a id="c5"></a>
### C5. A damaged or crafted project file reads invalid memory · Reproduced

[LoopTrack.cpp:802-823](src/LoopTrack.cpp#L802-L823)

`lengthInSamples` from the file is trusted without comparing it to the decoded audio size. A modified file caused a 16 MB read past a 0.7 MB buffer and a crash. Any shared `.jls` file can do this, and so can a file damaged by an interrupted save. A very large value can also request several GB of memory.

**Fix:** check that the length is within a sensible limit and that the decoded size equals `length × 2 × sizeof(float)`. Limit volume, pan, BPM and beats to valid ranges. Load into temporary objects and apply them only if everything is valid.

<a id="c6"></a>
### C6. The switch from recording to overdub depends on the UI timer · Reproduced

[LoopTrackComponent.cpp:2208-2215](src/UI/LoopTrackComponent.cpp#L2208-L2215), [AudioEngine.cpp:928-946](src/AudioEngine.cpp#L928-L946)

When the loop is full, recording continues from the start in *overwrite* mode until a 33 ms UI timer notices. In the test, a transition 1,912 samples (43 ms) late replaced the start of the loop with new input and then reset playback to 0. Results for the user:

- The first beat, often the most important transient, is overwritten.
- The loop starts late by a different amount each time, so tracks drift apart.
- It gets worse when the UI is busy.

**Fix:** make the transition inside the audio callback, at the exact sample. Split the block at the loop end. The UI should only display the state.

<a id="c7"></a>
### C7. Overdubs are written to the wrong position · Reproduced

[LoopTrack.cpp:210-237](src/LoopTrack.cpp#L210-L237), [LoopTrack.cpp:316](src/LoopTrack.cpp#L316)

Playback uses `playPosition` and overdubbing uses `recordPosition`, and nothing aligns them when an overdub starts. An impulse played when the playhead was at sample 20,480 was stored at sample 376. An overdub added later to a playing loop is therefore out of time with what the performer heard. The first overdub directly after recording is closer, but still off by the delay in [C6](#c6).

**Fix:** set `recordPosition = playPosition` when overdubbing starts, or better, use one position for both. Add input/output latency compensation ([H6](#h6)). Define how overdubbing works when a track is reversed or stretched.

<a id="c8"></a>
### C8. The right channel plays one audio block ahead of the left · Reproduced

[LoopTrack.cpp:469-497](src/LoopTrack.cpp#L469-L497)

`readPos` is declared outside the channel loop, so the right channel starts where the left one finished. An impulse recorded at sample 20,000 was heard at 20,000 on the left and **19,488 on the right** (512 samples, about 12 ms). This affects every loop, damages the stereo image and causes comb filtering in mono. The offset changes with the buffer size.

**Fix:** move `double readPos = playPosition;` inside the channel loop. This is a one-line fix with a large audible benefit.

<a id="c9"></a>
### C9. Many effect parameters are dead or select the wrong option · Reproduced

The menu, engine and effects do not agree on what a parameter value means. There are four separate causes:

| Cause | Result | Affected |
|---|---|---|
| **Option lists send the raw index (0, 1, 2…), but effects expect 0..1** ([HeaderComponent.cpp:771](src/UI/HeaderComponent.cpp#L771), [HeaderComponent.cpp:931](src/UI/HeaderComponent.cpp#L931)) | Index 1 jumps to the last option or an invalid one. Middle options can't be selected | Filter, LoFi, VoCoder, Slicer, PanningDelay, Distortion, Dynamics, VocalDist, Robot, SlowGear, Tremolo, Electric |
| **The setter does nothing, or the effect overwrites the value on every block** | The knob moves, the sound doesn't change | Delay ([DelayEffect.cpp:283](src/Effects/Input/DelayEffect.cpp#L283)), Transpose ([TransposeEffect.h:185](src/Effects/Input/TransposeEffect.h#L185)), PitchBend ([PitchBendEffect.h:101](src/Effects/Input/PitchBendEffect.h#L101)), VocalDist Drive (returns to its old value after about 50 ms) |
| **The effect expects real units but receives 0..1** | Only a tiny part of the range is usable | Warp ([WarpEffect.h:231](src/Effects/Input/WarpEffect.h#L231)), BeatRepeat Gate/Mix ([BeatRepeatEffect.cpp:159](src/Effects/Track/BeatRepeatEffect.cpp#L159)), BeatShift Mix ([BeatShiftEffect.cpp:92](src/Effects/Track/BeatShiftEffect.cpp#L92)) |
| **No routing for the effect** | All parameters are dead | VinylFlick: missing from [EffectsProcessor.cpp:871](src/EffectsProcessor.cpp#L871) |

**Examples**

- **Tremolo does nothing with its default settings.** "Square" becomes an invalid shape and the output stays constant.
- **Filter** can't reach High-pass or Band-pass from the menu.
- **BeatRepeat:** setting Mix to 100% makes the effect almost disappear (difference from dry fell from 0.367 to 0.009).
- **VinylFlick:** maximum brake should be silent, but the level did not change.
- **The keyboard path** ([InputController.cpp:345-380](src/UI/InputController.cpp#L345-L380)) uses a different conversion from the mouse path, so the same option gives different results and displays. (*Code*)

There is also an ID mismatch: effects request **20 parameter IDs that the engine never registers**, for example `Distortion_Drive` vs `DistortionAmount`, and `ChorusCentre`. Those effects fall back to internal defaults.

**Fix:** use one parameter table with ID, type, range, skew, default, unit and option names. Store real values everywhere and convert to 0..1 only at the edges (knob, MIDI CC). Add one automated test that sets every option of every effect and reads it back.

<a id="c10"></a>
### C10. The Settings window doesn't change the audio device and resets the live session · Code

- **Separate device manager.** The window creates its own `AudioDeviceManager` ([SettingsWindow.cpp:122-123](src/UI/SettingsWindow.cpp#L122-L123)). Device, sample rate and buffer changes never reach the manager that plays the audio. Opening the window also opens a second device, which can conflict on ASIO or exclusive ALSA.
- **Closing the window resets the session.** `applySettings()` applies the saved *defaults* to input gain, input route, main volume, metronome and BPM ([MainComponent.cpp:1924-1975](src/MainComponent.cpp#L1924-L1975)), even if nothing was changed. Because of [C3](#c3), the BPM reset can also cut finished loops. On stage, this means sudden level jumps.
- **Hold duration is overwritten.** The hold slider is never loaded with the saved value, but it is always saved ([SettingsWindow.cpp:931](src/UI/SettingsWindow.cpp#L931)), so it returns to 0.5 s.

**Fix:** pass the app's real `AudioDeviceManager` to the window and use JUCE's `AudioDeviceSelectorComponent`. Keep "defaults for new sessions" separate from "current session", and apply only what the user changed.

---

## 4. High findings

### Missing or unreliable core functions

<a id="h1"></a>
**H1. No MIDI support · Code.** No MIDI input code exists, and `acceptsMidi()` returns false ([AudioEngine.h:40](src/AudioEngine.h#L40)). Foot control is essential for a loop station. See [section 8](#8-midi-integration).

<a id="h2"></a>
**H2. Projects lose most of the session · Reproduced.** Not saved: effect parameters, which track effects are on, the Radio on/off state, mute, reverse, stretch, input route volume and sample rate. After a round trip, track Reverb was off, Reverb size went from 0.90 to 0.50, and mute and reverse were reset. *Fix:* save the whole state with a format version number.

<a id="h3"></a>
**H3. Loading doesn't clear the previous session · Reproduced.** Loading an empty project left the old loop on track 1. An invalid file is ignored without a message. The effect menu is not updated after loading ([MainComponent.cpp:1832-1859](src/MainComponent.cpp#L1832-L1859)).

<a id="h4"></a>
**H4. Unsaved work can be lost · Code.** Quitting closes at once without asking ([Main.cpp:66](src/Main.cpp#L66)). There is no autosave, overwrite warning, success message or automatic `.jls` extension.

<a id="h5"></a>
**H5. Loops click at the seam · Reproduced.** A constant signal jumped from 0.5 to 0.0 exactly at the loop end. The crossfade uses the end of the 120-second *buffer* instead of the end of the *loop* ([LoopTrack.cpp:936-962](src/LoopTrack.cpp#L936-L961)), which also fades the start of the loop in from silence. In the normal stop path it never runs, because its condition can't be true ([LoopTrack.cpp:113](src/LoopTrack.cpp#L113)).

<a id="h6"></a>
**H6. No shared clock between tracks · Code.** Each track starts when its button event arrives. There is no quantized start/stop, count-in, master loop or latency compensation. The metronome runs from app start, so it doesn't line up with loop starts. *Fix:* add a master transport in the audio thread and schedule actions on beat or bar boundaries.

<a id="h7"></a>
**H7. Undo is limited and can be lost · Reproduced.** There is one undo level and no redo. The global stop calls `stopPlayback` before `stopRecording` ([MainComponent.cpp:2122-2124](src/MainComponent.cpp#L2122-L2124)), so an overdub stopped this way **can't be undone**; stopping the single track keeps undo. The large UNDO/REDO button has no function ([MainComponent.cpp:271](src/MainComponent.cpp#L271)).

<a id="h8"></a>
**H8. Holding Stop clears a track without confirmation or undo · Code.** ([LoopTrackComponent.cpp:1070-1077](src/UI/LoopTrackComponent.cpp#L1070-L1077)) With the 0.5 s hold time from [C10](#c10), this is easy to do by accident. *Fix:* keep the cleared loop so that Undo restores it. That is better on stage than a dialog.

### Effects and module interaction

<a id="h9"></a>
**H9. Changing one track's effect changes other tracks · Reproduced.** All 6 effect processors share one parameter store ([AudioEngine.cpp:59](src/AudioEngine.cpp#L59), [AudioEngine.cpp:86](src/AudioEngine.cpp#L86)). PanningDelay and Radio write into it ([PanningDelayEffect.cpp:262](src/Effects/Input/PanningDelayEffect.cpp#L262), [RadioEffect.cpp:214](src/Effects/Input/RadioEffect.cpp#L214)), so editing them on track 1 also changed track 2. *Fix:* give each processor its own state.

<a id="h10"></a>
**H10. Track effects replace each other · Reproduced.** BeatRepeat, BeatShift and Slicer read from the original loop and overwrite the previous effect's output ([EffectsProcessor.cpp:669-717](src/EffectsProcessor.cpp#L669-L717)). BeatRepeat + Slicer sounded **identical** to Slicer alone. *Fix:* each effect should process the signal it receives and keep its own short history buffer.

<a id="h11"></a>
**H11. Track effects cancel reverse and stretch · Reproduced for reverse.** On a reversed track, enabling BeatShift at "Thru" should change nothing, but the audio switched back to forward playback. The cause is the same as [H10](#h10).

<a id="h12"></a>
**H12. Time-based effects ignore the tempo · Reproduced for delays.** At 60 BPM, a 1/4 delay should be 1000 ms. Delay gave 500 ms and PanningDelay 167 ms (wrong even at 120 BPM because of [C9](#c9)). Tremolo and Slicer also stay at 120 BPM (*Code*). Only BeatRepeat, BeatShift and VinylFlick receive tempo ([EffectsProcessor.cpp:732-742](src/EffectsProcessor.cpp#L732-L742)). For input effects the update is commented out "to prevent crash" ([AudioEngine.cpp:1081-1089](src/AudioEngine.cpp#L1081-L1089)); find and fix that crash.

<a id="h13"></a>
**H13. Delay has no right-channel echo · Reproduced.** Echo energy was 0.0102 left and 0.0000 right, because the right read pointer is never advanced ([DelayEffect.cpp:134](src/Effects/Input/DelayEffect.cpp#L134)). One of the app's own tests already fails on this.

<a id="h14"></a>
**H14. VoCoder stops working after the first loop cycle · Reproduced.** It reads the full 120-second buffer instead of the recorded loop. With a 2-second carrier it worked for about 2 seconds, then only the unprocessed voice came through. It also has its own read position, so it isn't in sync with the carrier track. As a *track* effect it does nothing, because track processors never receive carrier audio. *Fix:* pass loop length and play position with the buffer.

<a id="h15"></a>
**H15. GranularDelay plays one octave too high in stereo · Reproduced.** A 220 Hz input gave 440 Hz output. The grain position advances once per channel ([GranularDelayEffect.h:416](src/Effects/Input/GranularDelayEffect.h#L416)) instead of once per sample.

<a id="h16"></a>
**H16. Editing a secondary track-effect parameter changes the main one · Code.** In master mode, [HeaderComponent.cpp:1316](src/UI/HeaderComponent.cpp#L1316) stores every edited value as the *main* parameter without checking which one was edited. Line [812](src/UI/HeaderComponent.cpp#L812) moves the main knob too.

<a id="h17"></a>
**H17. Effect settings reset when the audio device restarts · Code.** `prepareToPlay` loads the defaults again ([AudioEngine.cpp:775-778](src/AudioEngine.cpp#L775-L778)), while the UI keeps showing the old values.

### Real-time safety

<a id="h18"></a>
**H18. Memory allocation in the audio callback · Reproduced.** About **70 allocations per callback when idle and 440 with 5 tracks playing**. Average time is fine, but one slow allocation can cause a dropout, most likely at small buffers (64–128 samples). Main sources:

- A copy of a `std::map<String, bool>` per processor ([EffectsProcessor.cpp:474-478](src/EffectsProcessor.cpp#L474-L478)), which also takes a lock shared with the UI
- Temporary buffers ([AudioEngine.cpp:1460](src/AudioEngine.cpp#L1460), [1503](src/AudioEngine.cpp#L1503), [1521](src/AudioEngine.cpp#L1521), [1607](src/AudioEngine.cpp#L1607)), plus Delay, GranularDelay and VocalDist
- New filter coefficients in the callback (Radio, EQ, VocalDist, VoCoder)
- Logging from Tremolo ([TremoloEffect.h:105](src/Effects/Input/TremoloEffect.h#L105))

*Fix:* use an enum-indexed array of `std::atomic<bool>`, pre-allocate buffers in `prepareToPlay`, and remove logging from the callback.

<a id="h19"></a>
**H19. Data races between UI and audio threads · Code.** The recording and playback flags are atomic, but positions, loop length, volume, pan, BPM, and the metronome and oscillator buffers are plain variables used by both threads. The most serious case is `startOverdubbing()`: it sets the recording flag *before* resizing the undo buffers ([LoopTrack.cpp:215-233](src/LoopTrack.cpp#L215-L233)), so the audio thread can write to memory being reallocated. This is a possible random crash whenever an overdub starts. *Fix:* send UI commands through a lock-free queue that is processed at the start of each audio block.

<a id="h20"></a>
**H20. No output protection · Reproduced.** Five loud loops gave a peak of **4.5** (about +13 dBFS). There is no limiter, soft clip or NaN check. Direct monitoring is on by default, so a laptop microphone with speakers can feed back. *Fix:* add a safety limiter on the master output and start with monitoring off.

### Keyboard

<a id="h21"></a>
**H21. Rebound keys don't work correctly · Code.** Key release is checked only for the *default* keys ([InputController.cpp:147-206](src/UI/InputController.cpp#L147-L206)). Because actions run on release, a rebound key may do nothing or stay "held". *Fix:* check the current key mapping and track which keys are down.

<a id="h22"></a>
**H22. Record, play and overdub react on key/button release · Code.** This adds the length of your press to the timing, often 50–150 ms. *Fix:* run the main action on press. Keep "hold" for secondary actions on other buttons, or undo the press action when a hold is detected.

---

## 5. Medium findings

All are *Code* findings unless marked otherwise.

### Interaction and display

- **M1. The level meter applies main volume twice** ([MainComponent.cpp:734](src/MainComponent.cpp#L734)). The "input" meter shows the level *after* effects.
- **M2. Cancel doesn't cancel.** Leaving a parameter with Cancel/Exit keeps the new value.
- **M3. The main FX knob jumps back** for option-type parameters, because a 20 Hz refresh overwrites it.
- **M4. FX button hold compares the wrong numbers.** Slot constants are compared with the effect index ([MainComponent.cpp:2548-2555](src/MainComponent.cpp#L2548-L2555)).
- **M5. The short-press action also fires before a hold**, so a hold briefly toggles the effect.
- **M6. Hold progress rings can jump to 100%.** Two different clocks are mixed ([LoopTrackComponent.cpp:2486](src/UI/LoopTrackComponent.cpp#L2486), [2509](src/UI/LoopTrackComponent.cpp#L2509)).
- **M7. Hold times are inconsistent.** Defaults are 0.5, 1.0 and 2.0 s in different places, and the header uses a fixed 0.5 s.
- **M8. Hold actions run only on release**, so there is no clear moment when the hold is accepted.
- **M9. "PLAY" has unclear meaning.** The button label doesn't clearly separate current state from next action.
- **M10. Tempo and Track Beats appear as decimals** ("120.00"). `menu.json` uses `"int"`, but one parser accepts only `"integer"` ([MenuStateManager.cpp:1225](src/UI/MenuStateManager.cpp#L1225)). Track Beats also has the wrong description.
- **M11. Menu entries without a function:** Phrase Memory and all Rhythm settings ([menu.json:82-136](assets/menu.json#L82-L136)). Hide them until they work.
- **M12. Tap tempo is imprecise.** It uses a millisecond clock, whole BPM and rounding to "standard" values ([MainComponent.cpp:2382](src/MainComponent.cpp#L2382)). The allowed range (40–300) also differs from the menu (60–300).
- **M13. Filter labels don't match the sound.** "Notch" behaves as band-pass, and cutoff is shown linearly although it is logarithmic.
- **M14. Unused settings:** font size does nothing; the track settings dialog, tempo-sync and per-track input monitoring can't be reached.

### Sound quality

- **M15. Metronome clicks are cut off** at the end of an audio block ([AudioEngine.cpp:842](src/AudioEngine.cpp#L842)). There is no accent on beat 1.
- **M16. No smoothing** on volume, pan, mute and effect on/off, which can cause clicks.
- **M17. Old echo tails return** when an effect is switched on again.
- **M18. The synced delay silently stops at 2 s**, so slow tempos lose sync. The right side can need up to 1.5× the time.
- **M19. The oscillator can read past its buffer** when the block size is larger than 512 ([AudioEngine.cpp:1480](src/AudioEngine.cpp#L1480)).
- **M20. Electric "Formant" is a placeholder** with no audible effect ([ElectricEffect.h:199](src/Effects/Input/ElectricEffect.h#L199)). *Reproduced.*

### Efficiency

- **M21. High memory use.** Each track reserves 120 s: about 230 MB in total at 48 kHz and 920 MB at 192 kHz. Clearing or starting a recording erases the full buffer.
- **M22. Slow project files.** Audio is stored as text inside XML. A 2-second loop took 0.9 MB and 271 ms to load, on the UI thread. *Reproduced.* Use FLAC/WAV files in a ZIP container plus a small JSON/XML file.
- **M23. Extra repainting and timers.** There are several permanent UI timers, `paint()` changes component state, and the Settings window runs `resized()` 20 times per second.
- **M24. Heavy logging** on every parameter change, and Settings saves on every slider step.

### Robustness and maintenance

- **M25. Leaks and lifetime risks.** The Settings window leaks components each time it opens ([SettingsWindow.cpp:353-356](src/UI/SettingsWindow.cpp#L353-L356)). A self-deleting timer finds it by its title and keeps a raw pointer ([MainComponent.cpp:1889-1919](src/MainComponent.cpp#L1889-L1919)). Delayed callbacks capture `this` without protection.
- **M26. Settings are duplicated.** There are two `SettingsManager` instances, two settings folders, and different defaults (BPM 104 vs 120, beats 4 vs 16).
- **M27. FX button assignments are saved by list position.** Changing the order in `effects.json` assigns different effects. Save the effect name.
- **M28. Tests don't protect releases.** Tests are compiled into the release app, and `--run-tests` always exits with success even though 10 checks fail. *Reproduced.* There is no CI. The failures are: Delay dry/wet, right echo, parameter initialization, two parameter round trips, BeatRepeat periodicity, crossfade clicks, and three VinylFlick checks.
- **M29. Build problems.** Versions disagree (1.0.0 in [CMakeLists.txt:5](CMakeLists.txt#L5), 0.5.2 in [src/CMakeLists.txt](src/CMakeLists.txt)). ASIO is always enabled and requires an external SDK, JACK is off although the docs ask for it, and include paths are hard-coded ([CMakeLists.txt:33-43](CMakeLists.txt#L33-L43)).
- **M30. Repository cleanup.** The README calls the app a "dual-deck DJ application" and its license badge points to another project. The changelog is a template. `old_maincomponent.cpp` (5,623 lines) is unused, and two `.DS_Store` files are committed. Long `if/else` effect chains should become a registry: VinylFlick's missing route in [C9](#c9) is a direct result of them.

---

## 6. Effects matrix

- **Controls:** do the UI parameters reach the sound correctly?
- **Tempo:** does it follow the BPM? "–" means not relevant.
- **Separate per track:** does editing one track leave the others unchanged?

Effect *on/off* is saved for input effects only, and **no effect parameters are saved** ([H2](#h2)).

| Effect | Controls | Tempo | Separate per track | Main issue |
|---|---|---|---|---|
| Delay | **Dead** | No | Yes | All 6 knobs dead, no right echo |
| PanningDelay | Options wrong | No | **No** | Default 1/4 plays as 1/8T |
| GranularDelay | Works | – | Yes | One octave too high |
| Chorus | Works | – | Yes | Parameter IDs don't match |
| Reverb | Works | – | Yes | None found |
| EQ | Works | – | Yes | Allocates in the callback |
| Filter | Type wrong | – | Yes | Middle types unreachable |
| LoFi | Options wrong | – | Yes | Bits and rate lists jump to the last option |
| Radio | Works | – | **No** | On/off not saved |
| Distortion | Type wrong | – | Yes | Middle types unreachable |
| VocalDist | Partly | – | Yes | Drive resets itself, Vowel and Character wrong |
| Dynamics | Mode wrong | – | Yes | Invalid mode values |
| SlowGear | Curve wrong | – | Yes | Invalid curve values |
| Transpose | **Dead** | – | Yes | Stays at 0 semitones, indexes don't match |
| PitchBend | **Dead** | – | Yes | Values never reach the effect |
| G2B | Works | – | Yes | Allocates in the callback |
| Robot | Mode wrong | – | Yes | Rebuilds tables in the callback |
| Electric | Key wrong | – | Yes | Wrong key, Formant missing |
| VoCoder | Carrier wrong | – | Yes | Stops after one loop, no function on tracks |
| Warp | Range too small | – | Yes | Expects real units, receives 0..1 |
| Tremolo | **Options broken** | No | Yes | No effect at default settings |
| Slicer | Options wrong | No | Yes | Overwrites earlier effects |
| BeatRepeat | Gate and Mix wrong | Yes | Yes | Overwritten by later effects |
| BeatShift | Mix wrong | Yes | Yes | Overwrites earlier effects, cancels reverse |
| VinylFlick | **Dead** | Yes | Yes | Parameters not routed |

"Works" means that the values arrived and changed the sound. It is not a rating of sound quality.

---

## 7. Keyboard shortcuts

**Current defaults** ([KeybindingManager.cpp:203-315](src/KeybindingManager.cpp#L203-L315))

| | T1 | T2 | T3 | T4 | T5 |
|---|---|---|---|---|---|
| Edit | Q | E | T | U | O |
| FX | W | R | Z | I | P |
| Record/Play | Y | C | B | M | . |
| Stop | S | F | H | K | Ö |
| Undo | A | D | G | J | L |

The layout idea is good: each track has its own group of keys. These points need work:

1. **Fix key release for rebound keys** ([H21](#h21)) and trigger on press ([H22](#h22)).
2. **QWERTZ only.** Ö, Ä, Ü and ß don't exist on US/UK keyboards, and Y/Z are swapped. Offer QWERTZ and QWERTY presets.
3. **Keys can get stuck** when the window loses focus during a press, because `focusLost` is empty ([MainComponent.cpp:2310](src/MainComponent.cpp#L2310)).
4. **Shortcuts stop after using Tab.** A focused track accepts every key without acting on it ([LoopTrackComponent.cpp:2625-2632](src/UI/LoopTrackComponent.cpp#L2625-L2632)).
5. **+ and # do nothing in settings menus** ([InputController.cpp:623-630](src/UI/InputController.cpp#L623-L630)).
6. **Important actions have no shortcut.** Suggested defaults:

| Action | Suggested key |
|---|---|
| Start/stop all | Space |
| Tap tempo | Tab (after fixing point 4) |
| Metronome on/off | N |
| Save / Save as / Open | Ctrl+S / Ctrl+Shift+S / Ctrl+O |
| Undo / Redo (last action) | Ctrl+Z / Ctrl+Shift+Z |
| Mute track 1–5 | Ctrl+1 … Ctrl+5 |
| Input FX A–D | 5, 6, 7, 8 |
| Track FX A–D | Shift+5, 6, 7, 8 |
| Stop everything immediately (panic) | Esc |
| Show shortcuts | F12 |

Also add conflict warnings when rebinding, "reset this key", and import/export of key layouts.

---

## 8. MIDI integration

There is no MIDI code today, so it can be designed cleanly. The main idea is **one command layer** for mouse, keyboard and MIDI, so all three behave the same.

```
Mouse    ─┐
Keyboard ─┼─► Command layer ─► lock-free queue ─► audio thread (exact sample)
MIDI     ─┘         ▲                                     │
                    └────── state for UI and LEDs ◄───────┘
```

**Before starting:** fix [C9](#c9) (parameter values), [H19](#h19) (command queue) and [C6](#c6) (timing in the audio thread). Otherwise MIDI inherits these bugs.

| Phase | Content |
|---|---|
| **1. Foot control** | Device selection, Note/CC/Program Change → record, play, overdub, stop, undo, clear, start/stop all, tap. MIDI Learn: click a control, press a pedal. Save mappings |
| **2. Knobs and faders** | CC → volume, pan, effect parameters. *Soft takeover* so values don't jump. Support relative encoders |
| **3. Reliability** | Reconnect devices automatically, ignore double presses from pedals, filter by channel, MIDI monitor for troubleshooting |
| **4. Sync and feedback** | MIDI Clock in/out, Start/Stop, LED feedback for track states, templates for common controllers |

**Technical notes**

- Use the message timestamps to place actions inside the audio block.
- Never call UI or engine functions directly from the MIDI thread.
- Identify devices by ID and name so that mappings survive reconnecting.
- Support momentary and latching pedals, because many cheap pedals send only one type.

---

## 9. UI/UX improvements

These are design suggestions in addition to the bugs above. They were derived from the code, not from tests with users.

**For live use**

1. **Show the state clearly.** Use one colour per state (empty, armed, recording, playing, overdubbing, stopped, muted) *plus* text or an icon, for colour-blind users. Show the state and the next action separately.
2. **Show the bar and beat** in large format, with a count-in display before recording.
3. **Free-length first loop.** Let the first recording set the loop length and tempo. Today a fixed number of beats must be chosen beforehand.
4. **Solo** per track, and **fade out** instead of a hard stop.
5. **Run a hold action when the ring is full**, not on release, and show what will happen ("Hold to clear").
6. **Performance lock** that disables Settings, Load and Clear on stage.

**For everyday use**

7. **Tooltips** on all controls with function and shortcut. There are none today.
8. **Error and success messages** for save, load, export and audio device problems. Show device, sample rate, buffer, latency and dropouts in a small status bar.
9. **Direct value entry and double-click to reset** on all knobs, and real units (ms, Hz, dB).
10. **Scenes/presets** for effect setups, and **recent projects**.
11. **Reorder effects** by drag and drop. The order is fixed today. Show the chain of active effects.
12. **Accessibility:** add names for screen readers, a visible focus frame and a working Tab order. None are set today.
13. **First-start assistant:** select the device, test the input level, and warn about feedback when built-in speakers are used.

---

## 10. Security overview

The overall risk is **low**. It is a local app without network features, accounts or plugin loading, and it starts no other programs. JUCE's web browser, cURL and usage reporting are switched off.

| Topic | Result |
|---|---|
| Opening project files | **Main risk.** Invalid memory access with a modified file ([C5](#c5)). A crash was shown; running foreign code was not tested, and the read-only overflow makes it unlikely |
| Denial of service by file | Possible through very large length values ([C5](#c5)) |
| File writing | Not atomic, so a crash can damage projects ([C2](#c2)) |
| Secrets in the repository | None found in the files reviewed |
| Dependency | JUCE is pinned to a fixed commit, which is good. `.gitmodules` follows `master`, so an update could bring unexpected changes. Use a release tag |
| Binary hardening and signing | No hardening flags or code signing are configured. Recommended before public releases |

**Recommended:** run the tests with AddressSanitizer and ThreadSanitizer in CI, and add a small fuzz test for project loading.

---

## 11. Recommended order of work

**Step 1: Protect the user's work (small changes, large benefit)**
- [C8](#c8) right-channel offset (one line), [C2](#c2) saving, [C1](#c1) export crash, [C5](#c5) file checks
- [C3](#c3) keep loop length, [C4](#c4) sample rate, [H7](#h7) stop order
- In [C10](#c10): stop resetting the session when Settings closes

**Step 2: Correct timing**
- Command queue and master transport in the audio thread: [C6](#c6), [C7](#c7), [H6](#h6), [H19](#h19), [H22](#h22)
- Loop crossfade [H5](#h5), latency compensation, output limiter [H20](#h20)

**Step 3: Make the effects reliable**
- One parameter table and separate state per processor: [C9](#c9), [H9](#h9), [H17](#h17)
- Chaining and tempo: [H10](#h10), [H11](#h11), [H12](#h12)
- Single effects: [H13](#h13), [H14](#h14), [H15](#h15)
- Automated test for every parameter of every effect

**Step 4: Complete sessions and settings**
- Full project format [H2](#h2), clean loading [H3](#h3), save prompts and autosave [H4](#h4), real device settings [C10](#c10)

**Step 5: Control and comfort**
- Keyboard fixes [H21](#h21) and presets, MIDI phases 1–2, tooltips, multi-level undo/redo
- Then MIDI phases 3–4 and the remaining UX and Medium items

**Throughout:** set up CI early (build on all platforms, tests with a correct exit code) and add a regression test for each fix.
