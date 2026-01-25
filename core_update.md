# VirtualLooper Core Update Plan

This document outlines the step-by-step execution plan to refactor and optimize the VirtualLooper project. It is designed to be followed sequentially.

## Phase 1: Testing Infrastructure & Safety Validation

**Goal**: Establish a safety net to verify functionality before and after critical changes.

### Step 1.1: Create Test Runner System
*   **Action**: Create `src/Tests` directory.
*   **Action**: Create `src/Tests/TestSuite.h` (Base class).
    *   Should map string names to test functions.
    *   Helper methods for assertions (`expectEquals`, `expectTrue`).
*   **Action**: Create `src/Tests/TestRunner.h` / `.cpp`.
    *   Registry for `TestSuite` instances.
    *   `runAllTests()` method that iterates suites, runs tests, and prints a summary (Total, Passed, Failed).

### Step 1.2: Implement Core Test Suites
*   **Action**: Create `src/Tests/CoreTests/LoopTrackTests.h`.
    *   Test: `testInitialState` (check default values).
    *   Test: `testRecordState` (verify `isRecording` after start).
    *   Test: `testBufferHandling` (simulate `processRecording` and check write position).
*   **Action**: Create `src/Tests/CoreTests/AudioEngineTests.h`.
    *   Test: `testTrackManagement` (add/remove tracks logic, if applicable).

### Step 1.3: Integrate Tests into Main Application
*   **Action**: Modify `src/MainComponent.cpp`.
    *   In `createMenuBar`, add a "Debug" menu.
    *   Add "Run System Tests" item.
    *   In `menuItemSelected`, call `TestRunner::runAllTests()`.

---

## Phase 2: Critical Audio Thread Safety

**Goal**: Eliminate memory allocations and blocking calls (logging) from the audio thread.

### Step 2.1: Fix LoopTrack Memory Management
*   **Target**: `src/LoopTrack.h`, `src/LoopTrack.cpp`.
*   **Analysis**: `resizeLoopBufferIfNeeded` is currently called inside `processRecording`.
*   **Action**:
    *   Remove `resizeLoopBufferIfNeeded` call from `processRecording`.
    *   Update `startRecording` (Message Thread) to allocate the maximum expected buffer size based on `initialLoopLengthInBeats` and `BPM`.
    *   In `processRecording`, if `writePos` exceeds buffer size, handle gracefully (wrap around or stop recording) instead of resizing.

### Step 2.2: Remove Audio Thread Logging
*   **Target**: `src/LoopTrack.cpp`, `src/LoopTrack.h`.
*   **Action**:
    *   Identify all `juce::Logger::writeToLog` calls.
    *   Remove them from: `processRecording`, `processPlayback`, `processBlock`.
    *   (Optional) Replace with a lock-free ring buffer logger or atomic counters if debugging is needed, but for now, removal is safest.

### Step 2.3: Thread-Safety Primitives
*   **Target**: `src/LoopTrack.h`.
*   **Action**:
    *   Change `bool recording`, `playing`, `overdubbing` to `std::atomic<bool>`.
    *   Ensure cross-thread flags are safe between Message Thread (UI) and Audio Thread.

---

## Phase 3: Architectural Refactoring (De-God-Object MainComponent)

**Goal**: Split `MainComponent` into focused classes for maintainability.

### Step 3.1: Extract Input Controller
*   **Action**: Create `src/UI/InputController.h` / `.cpp`.
*   **Logic to Move**:
    *   `keyPressed`, `keyStateChanged`.
    *   `handleButtonPress`, `handleButtonHold`.
    *   Logic mapping hardware/keyboard inputs to Actions.
*   **Integration**:
    *   `MainComponent` instantiates `InputController`.
    *   `MainComponent` forwards key events to `InputController`.
    *   `InputController` takes a reference to `AudioEngine` (or an abstract `CommandReceiver`) to trigger actions.

### Step 3.2: Extract Header Component
*   **Action**: Create `src/UI/HeaderComponent.h` / `.cpp`.
*   **Logic to Move**:
    *   Top bar visualizers (Input level, Metronome toggle).
    *   Input FX selection buttons and knobs.
    *   Master Volume / Input Gain knobs.
*   **Integration**:
    *   Remove these GUI elements from `MainComponent`.
    *   Add `HeaderComponent` to `MainComponent`.
    *   Connect callbacks/value listeners.

### Step 3.3: Cleanup MainComponent
*   **Action**:
    *   Remove relocated variables and methods from `MainComponent.h/cpp`.
    *   `resized()` should now layout `HeaderComponent`, `LoopTrackContainer` (existing), and `InputController` (if it has a view).
    *   Verify `MainComponent` lines of code dropped significantly (Target: < 2000 lines).

---

## Phase 4: Final Verification & Optimization

**Goal**: Verify stability and performance.

### Step 4.1: Code Cleanup
*   **Action**: Run static analysis / checking.
*   **Action**: Verify `SettingsManager` is not doing file I/O on audio callbacks (check `AudioEngine` usage).

### Step 4.2: Full System Test
*   **Action**: Run `TestRunner` one last time.
*   **Action**: Perform manual "Long Runtime" test (Recording 5+ tracks, 10 min runtime).
