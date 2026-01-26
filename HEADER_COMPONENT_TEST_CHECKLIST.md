# HeaderComponent Testing Checklist

## Purpose
This checklist should be used when the VirtualLooper project is built to verify that the HeaderComponent extraction was successful and all functionality works as expected.

## Prerequisites
- VirtualLooper application built and running
- Audio input device connected
- MIDI controller optional but recommended for full testing

## Critical Tests (Must Pass)

### 1. Input Volume Control
- [ ] Rotate inputVolumeKnob - audio input level changes
- [ ] Input level visualizer shows audio activity
- [ ] Visualizer bars respond to input level changes
- [ ] Visualizer shows yellow/red at threshold

### 2. Output Volume Control
- [ ] Rotate outputLevelKnob - audio output level changes
- [ ] Output level visualizer shows audio activity
- [ ] Visualizer responds to output level changes

### 3. Input FX Knob
- [ ] Select an input effect (using Input Edit button)
- [ ] InputFxKnob becomes enabled
- [ ] Rotating knob changes effect parameter
- [ ] Knob disabled when no effect selected

### 4. Input Edit Button (Short Press)
- [ ] Press inputEditButton briefly (< 500ms)
- [ ] Effect toggles on/off (when in effect list mode)
- [ ] Button color changes (lime = on, grey = off)

### 5. Input Edit Button (Long Hold)
- [ ] Hold inputEditButton for > 500ms
- [ ] Visual feedback: red → purple transition
- [ ] Enters Input FX List mode
- [ ] Display shows effect list
- [ ] Button turns orange

### 6. Input FX Buttons A/B/C/D (Short Click)
- [ ] Click button A briefly
- [ ] Activates effect bound to A (click mode)
- [ ] Button flashes red briefly
- [ ] Button stays red if effect is active
- [ ] Repeat for B, C, D buttons

### 7. Input FX Buttons A/B/C/D (Long Hold)
- [ ] Hold button A for > 500ms
- [ ] Visual feedback: red → purple transition
- [ ] Activates effect bound to A (hold mode)
- [ ] Enters effect edit mode
- [ ] Button stays purple during hold
- [ ] Repeat for B, C, D buttons

### 8. Tap Tempo (Short Taps)
- [ ] Tap tapTempoButton 3+ times rhythmically
- [ ] Button flashes orange on each tap
- [ ] BPM calculated from tap interval
- [ ] BPM rounds to standard values
- [ ] Display shows new BPM
- [ ] If taps stop > 2 seconds, sequence resets

### 9. Tap Tempo (Long Hold)
- [ ] Hold tapTempoButton for > 500ms
- [ ] Visual feedback: red → purple
- [ ] Enters tempo settings directly
- [ ] Display shows tempo setting
- [ ] Can adjust with valueKnob

### 10. Metronome Toggle (Short Press)
- [ ] Click metronomeStartStopButton
- [ ] Metronome toggles on/off
- [ ] Button color: lime = on, dark = off
- [ ] Hear metronome click if enabled

### 11. Metronome Volume (Long Hold)
- [ ] Hold metronomeStartStopButton for > 500ms
- [ ] Visual feedback: red → purple
- [ ] Enters metronome volume setting
- [ ] Can adjust with valueKnob

## Additional Verification Tests

### 12. Effect Selection Integration
- [ ] Select input effect using Input Edit
- [ ] Effect name shows in display
- [ ] Main parameter knob updates
- [ ] Effect toggle button works

### 13. Visual Feedback Tests
- [ ] All button holds show red→purple transition
- [ ] Button holds trigger at correct time (check settings)
- [ ] Mouse exit during hold cancels action
- [ ] Buttons return to correct color after release

### 14. Audio Processing
- [ ] Input audio reaches visualizer in real-time
- [ ] Output audio reaches visualizer in real-time
- [ ] No audio glitches or dropouts
- [ ] Volume changes are smooth

### 15. Settings Integration
- [ ] Input volume default loads correctly
- [ ] Output volume default loads correctly
- [ ] Button hold duration respected
- [ ] Input FX button bindings work

## Regression Tests (Ensure Nothing Broke)

### 16. Track FX Buttons
- [ ] Track FX buttons A/B/C/D still work
- [ ] Short click activates track effects
- [ ] Long hold enters track effect edit mode
- [ ] Visual feedback correct

### 17. Loop Tracks
- [ ] All 5 loop tracks visible
- [ ] Record/play/overdub still works
- [ ] Track controls functional
- [ ] Track edit button still works

### 18. Menu System
- [ ] Menu navigation still works
- [ ] Settings menu accessible
- [ ] Effect lists accessible
- [ ] Display updates correctly

### 19. Keyboard Shortcuts
- [ ] All keyboard shortcuts still work
- [ ] Key combinations function
- [ ] No conflicts with new code

## Performance Tests

### 20. Audio Performance
- [ ] No audio latency increase
- [ ] No buffer underruns
- [ ] Smooth real-time processing
- [ ] CPU usage acceptable

### 21. UI Responsiveness
- [ ] Button clicks responsive
- [ ] Knob rotation smooth
- [ ] Visual updates immediate
- [ ] No UI lag or freezing

## Edge Cases

### 22. Rapid Button Presses
- [ ] Rapid clicks don't cause issues
- [ ] Hold detection still works
- [ ] No stuck states

### 23. Multiple Simultaneous Operations
- [ ] Can adjust volume while recording
- [ ] Can change effects during playback
- [ ] Visualizers update during effect changes

### 24. State Persistence
- [ ] Settings save correctly
- [ ] State loads on restart
- [ ] No lost configuration

## Test Results

**Date Tested:** ___________  
**Tested By:** ___________  
**Build Version:** ___________

**Tests Passed:** _____ / 24  
**Tests Failed:** _____  
**Critical Issues:** _____

### Issues Found:

1. ___________________________________________
2. ___________________________________________
3. ___________________________________________

### Notes:

_______________________________________________
_______________________________________________
_______________________________________________

## Sign-off

**Tester Signature:** ___________  
**Date:** ___________  
**Approved for Release:** [ ] Yes [ ] No
