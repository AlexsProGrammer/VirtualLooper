# HeaderComponent Code Migration Guide

## Overview
This document provides a quick reference for developers to understand what code moved where during the HeaderComponent extraction.

## Quick Reference: Where Did It Go?

### UI Components
| Old Location (MainComponent) | New Location (HeaderComponent) |
|------------------------------|--------------------------------|
| `inputFxKnob` | `HeaderComponent::inputFxKnob` |
| `inputFxLabel` | `HeaderComponent::inputFxLabel` |
| `inputEditButton` | `HeaderComponent::inputEditButton` |
| `inputEditLabel` | `HeaderComponent::inputEditLabel` |
| `inputVolumeKnob` | `HeaderComponent::inputVolumeKnob` |
| `inputVolumeLabel` | `HeaderComponent::inputVolumeLabel` |
| `inputLevelVisualizer` | `HeaderComponent::inputLevelVisualizer` |
| `outputLevelKnob` | `HeaderComponent::outputLevelKnob` |
| `outputLevelLabel` | `HeaderComponent::outputLevelLabel` |
| `outputLevelVisualizer` | `HeaderComponent::outputLevelVisualizer` |
| `inputFxButtonA/B/C/D` | `HeaderComponent::inputFxButtonA/B/C/D` |
| `tapTempoButton` | `HeaderComponent::tapTempoButton` |
| `metronomeStartStopButton` | `HeaderComponent::metronomeStartStopButton` |
| `metronomeButton` | `HeaderComponent::metronomeButton` |

### State Variables
| Old Location (MainComponent) | New Location (HeaderComponent) |
|------------------------------|--------------------------------|
| `currentBPM` | `HeaderComponent::currentBPM` |
| `metronomeActive` | `HeaderComponent::metronomeActive` |
| `metronomeVolume` | `HeaderComponent::metronomeVolume` |
| `isInputFxButton*BeingHeld` | `HeaderComponent::isInputFxButton*BeingHeld` |
| `inputFxButton*MouseDownTime` | `HeaderComponent::inputFxButton*MouseDownTime` |
| `inputEditButtonMouseDownTime` | `HeaderComponent::inputEditButtonMouseDownTime` |
| `isInputEditButtonBeingHeld` | `HeaderComponent::isInputEditButtonBeingHeld` |
| `tapTimes` | `HeaderComponent::tapTimes` |
| `lastTapTime` | `HeaderComponent::lastTapTime` |
| `tapTempoTimeoutMs` | `HeaderComponent::tapTempoTimeoutMs` |
| `minTapsRequired` | `HeaderComponent::minTapsRequired` |
| `isTapTempoButtonBeingHeld` | `HeaderComponent::isTapTempoButtonBeingHeld` |
| `tapTempoButtonMouseDownTime` | `HeaderComponent::tapTempoButtonMouseDownTime` |
| `isMetronomeButtonBeingHeld` | `HeaderComponent::isMetronomeButtonBeingHeld` |
| `metronomeButtonMouseDownTime` | `HeaderComponent::metronomeButtonMouseDownTime` |
| `standardBPMs` | `HeaderComponent::standardBPMs` |

### Methods
| Old Location (MainComponent) | New Location (HeaderComponent) |
|------------------------------|--------------------------------|
| `handleInputEditButtonHold()` | `HeaderComponent::handleInputEditButtonHold()` |
| `handleInputFxButtonClick()` | `HeaderComponent::handleInputFxButtonClick()` |
| `handleInputFxButtonHold()` | `HeaderComponent::handleInputFxButtonHold()` |
| `handleTapTempo()` | `HeaderComponent::handleTapTempo()` |
| `roundToStandardBPM()` | `HeaderComponent::roundToStandardBPM()` |
| `handleTapTempoButtonHold()` | `HeaderComponent::handleTapTempoButtonHold()` |
| `handleMetronomeButtonHold()` | `HeaderComponent::handleMetronomeButtonHold()` |
| `updateMetronomeButtonColor()` | `HeaderComponent::updateMetronomeButtonColor()` |
| `getInputEffectNameForIndex()` | `HeaderComponent::getInputEffectNameForIndex()` |
| Part of `buttonClicked()` | `HeaderComponent::buttonClicked()` |
| Part of `sliderValueChanged()` | `HeaderComponent::sliderValueChanged()` |
| Part of `mouseDown()` | `HeaderComponent::mouseDown()` |
| Part of `mouseUp()` | `HeaderComponent::mouseUp()` |
| Part of `mouseExit()` | `HeaderComponent::mouseExit()` |
| Part of `paint()` | `HeaderComponent::paint()` |
| Part of `timerCallback()` | `HeaderComponent::timerCallback()` |

## Code Patterns

### Accessing Header Components
**Before (in MainComponent):**
```cpp
inputVolumeKnob.setValue(0.5);
inputLevelVisualizer->pushBuffer(data);
```

**After (from MainComponent):**
```cpp
// Components are now private in HeaderComponent
// Access via HeaderComponent methods:
headerComponent->applySettings();
headerComponent->pushInputAudioToVisualizer(data, channels, samples);
```

**After (in HeaderComponent):**
```cpp
// Direct access within HeaderComponent:
inputVolumeKnob.setValue(0.5);
inputLevelVisualizer->pushBuffer(data);
```

### Accessing Shared Services
**Before (in MainComponent):**
```cpp
// Direct access to members
audioEngine.setBPM(120);
float gain = settingsManager.getDefaultInputGain();
```

**After (in HeaderComponent):**
```cpp
// Through references passed in constructor
audioEngine.setBPM(120);
float gain = settingsManager.getDefaultInputGain();
```

### Event Handling
**Before (MainComponent::buttonClicked):**
```cpp
void MainComponent::buttonClicked(Button* button) {
    if (button == &inputEditButton) {
        // Handle input edit button
    }
    if (button == &trackEditButton) {  // Still in MainComponent
        // Handle track edit button
    }
}
```

**After:**
```cpp
// MainComponent::buttonClicked - Only track-related buttons
void MainComponent::buttonClicked(Button* button) {
    if (button == &trackEditButton) {
        // Handle track edit button
    }
}

// HeaderComponent::buttonClicked - Only header buttons
void HeaderComponent::buttonClicked(Button* button) {
    if (button == &inputEditButton) {
        // Handle input edit button
    }
}
```

## Common Tasks

### Adding a New Header Button
1. Add button member to `HeaderComponent.h`
2. Set up button in `HeaderComponent::setupUIComponents()`
3. Layout button in `HeaderComponent::resized()`
4. Handle click in `HeaderComponent::buttonClicked()`
5. Add listener registration

### Adding a New Header Knob
1. Add slider member to `HeaderComponent.h`
2. Set up slider in `HeaderComponent::setupUIComponents()`
3. Layout slider in `HeaderComponent::resized()`
4. Handle value change in `HeaderComponent::sliderValueChanged()`
5. Add listener registration

### Accessing Header State from MainComponent
**Don't:** Try to access private members directly
**Do:** Add public getter method to HeaderComponent

Example:
```cpp
// In HeaderComponent.h
public:
    int getCurrentBPM() const { return currentBPM; }

// In MainComponent.cpp
int bpm = headerComponent->getCurrentBPM();
```

### Updating Header State from MainComponent
**Don't:** Modify HeaderComponent internals directly
**Do:** Add public setter method to HeaderComponent

Example:
```cpp
// In HeaderComponent.h
public:
    void setBPM(int bpm);

// In MainComponent.cpp
headerComponent->setBPM(120);
```

## Debugging Tips

### Button Not Responding?
1. Check if button is in HeaderComponent or MainComponent
2. Verify listener is registered
3. Check buttonClicked() in correct class
4. Verify component is visible

### Knob Not Working?
1. Check if knob is in HeaderComponent or MainComponent
2. Verify listener is registered
3. Check sliderValueChanged() in correct class
4. Verify knob is enabled

### Visual Feedback Missing?
1. Check paint() in HeaderComponent
2. Verify repaint() is called
3. Check timer callback if time-based

### Hold Detection Not Working?
1. Verify hold time setting from SettingsManager
2. Check mouseDown/mouseUp/mouseExit handlers
3. Verify hold state variables updated
4. Check timerCallback for hold detection

## Integration Points

### MainComponent ↔ HeaderComponent
```cpp
// MainComponent creates HeaderComponent
headerComponent = std::make_unique<HeaderComponent>(
    audioEngine,
    settingsManager,
    menuState
);

// MainComponent layouts HeaderComponent
headerComponent->setBounds(topSectionArea);

// MainComponent pushes audio to visualizers
headerComponent->pushInputAudioToVisualizer(...);
headerComponent->pushOutputAudioToVisualizer(...);
```

### HeaderComponent ↔ AudioEngine
```cpp
// HeaderComponent uses audioEngine reference
audioEngine.setBPM(newBPM);
audioEngine.setMetronomeActive(true);
audioEngine.setInputGain(gain);
audioEngine.setMainVolume(volume);
```

### HeaderComponent ↔ SettingsManager
```cpp
// HeaderComponent uses settingsManager reference
float holdTime = settingsManager.getButtonHoldDuration();
int binding = settingsManager.getInputFxButtonBinding(index, isHold);
float defaultGain = settingsManager.getDefaultInputGain();
```

### HeaderComponent ↔ MenuStateManager
```cpp
// HeaderComponent uses menuState reference
menuState.currentMode = MenuStateManager::MenuMode::InputFxList;
menuState.enterEffectEdit();
auto effectName = menuState.inputEffects[index];
```

## File Structure

```
VirtualLooper/
├── src/
│   ├── MainComponent.h              (438 lines, reduced from 521)
│   ├── MainComponent.cpp            (3,707 lines, reduced from 4,718)
│   └── UI/
│       ├── HeaderComponent.h        (189 lines, NEW)
│       └── HeaderComponent.cpp      (1,181 lines, NEW)
```

## Build System

### CMakeLists.txt Changes
```cmake
# Added to src/CMakeLists.txt
target_sources(JUCELoopStation PRIVATE
    ...
    UI/HeaderComponent.cpp  # NEW
    ...
)
```

## Testing

See `HEADER_COMPONENT_TEST_CHECKLIST.md` for comprehensive testing guide.

## Questions?

For detailed implementation information, see:
- `HEADER_EXTRACTION_SUMMARY.md` - Complete implementation summary
- `core_update.md` - Original refactoring plan (Phase 3, Step 3.2)
- Source code comments in HeaderComponent.h/cpp

---
*Last updated: January 26, 2026*
