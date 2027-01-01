#pragma once

#include <JuceHeader.h>

#include "AudioEngine.h"
#include "KeybindingManager.h"
#include "Midi/MidiFeedback.h"
#include "Midi/MidiInputManager.h"
#include "Midi/MidiMapper.h"
#include "SettingsManager.h"
#include "UI/AdvancedAudioVisualizerComponent.h"
#include "UI/EncoderSlider.h"
#include "UI/InputController.h"
#include "UI/LoopTrackComponent.h"
#include "UI/MenuStateManager.h"
#include "UI/SettingsWindow.h"
#include "UI/Theme.h"
#include "utils/ShortHoldKeyDetector.h"

// =============================================================================
// Modern "Studio glass" LookAndFeel.
//
// Centralizes 2026 visual styling: rounded surfaces, hairline borders, soft
// inner highlights, gradient knobs, slim slider tracks, palette-driven popup
// menus and tabs. The user's saved primary/secondary colors override the
// default cyan/violet accents so existing customization continues to work.
// =============================================================================
class LoopStationLookAndFeel : public juce::LookAndFeel_V4 {
 public:
  LoopStationLookAndFeel(const SettingsManager& settingsManagerToUse)
      : settingsManager(settingsManagerToUse) {
    updateTheme();
  }

  void updateTheme() {
    // We don't actually use the V4 ColourScheme rendering paths anymore (we
    // override the relevant draw methods below), but keep it set so any
    // unhandled component still gets a sensible look.
    setColourScheme(settingsManager.isDarkModeEnabled()
                        ? getDarkColourScheme()
                        : getLightColourScheme());

    accent = settingsManager.getPrimaryColour();
    accentAlt = settingsManager.getSecondaryColour();

    // If the user hasn't customized (still on defaults that look like the old
    // hardcoded near-black), fall back to the new modern palette accents.
    if (accent.getPerceivedBrightness() < 0.15f)
      accent = Theme::Colors::accent;
    if (accentAlt.getPerceivedBrightness() < 0.15f)
      accentAlt = Theme::Colors::accentAlt;

    // Window / surface colors
    setColour(juce::ResizableWindow::backgroundColourId, Theme::Colors::bgBase);
    setColour(juce::DocumentWindow::backgroundColourId, Theme::Colors::bgBase);

    // Buttons
    setColour(juce::TextButton::buttonColourId, Theme::Colors::bgPanelRaised);
    setColour(juce::TextButton::buttonOnColourId, accent);
    setColour(juce::TextButton::textColourOffId, Theme::Colors::textPrimary);
    setColour(juce::TextButton::textColourOnId, Theme::Colors::textOnAccent);

    // Toggles
    setColour(juce::ToggleButton::tickColourId, accent);
    setColour(juce::ToggleButton::tickDisabledColourId, accent.withAlpha(0.4f));
    setColour(juce::ToggleButton::textColourId, Theme::Colors::textPrimary);

    // Sliders
    setColour(juce::Slider::thumbColourId, accent);
    setColour(juce::Slider::rotarySliderFillColourId, accent);
    setColour(juce::Slider::rotarySliderOutlineColourId, Theme::Colors::stroke);
    setColour(juce::Slider::trackColourId, Theme::Colors::stroke);
    setColour(juce::Slider::backgroundColourId, Theme::Colors::bgPanelDown);
    setColour(juce::Slider::textBoxTextColourId, Theme::Colors::textPrimary);
    setColour(juce::Slider::textBoxBackgroundColourId,
              juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxOutlineColourId,
              juce::Colours::transparentBlack);

    // Labels
    setColour(juce::Label::textColourId, Theme::Colors::textPrimary);
    setColour(juce::Label::backgroundColourId,
              juce::Colours::transparentBlack);

    // ComboBox
    setColour(juce::ComboBox::backgroundColourId, Theme::Colors::bgPanelRaised);
    setColour(juce::ComboBox::textColourId, Theme::Colors::textPrimary);
    setColour(juce::ComboBox::outlineColourId, Theme::Colors::stroke);
    setColour(juce::ComboBox::arrowColourId, Theme::Colors::textSecondary);
    setColour(juce::ComboBox::buttonColourId, Theme::Colors::bgPanelRaised);
    setColour(juce::ComboBox::focusedOutlineColourId, accent);

    // Popup menus
    setColour(juce::PopupMenu::backgroundColourId, Theme::Colors::bgPanel);
    setColour(juce::PopupMenu::textColourId, Theme::Colors::textPrimary);
    setColour(juce::PopupMenu::headerTextColourId, Theme::Colors::textSecondary);
    setColour(juce::PopupMenu::highlightedBackgroundColourId,
              accent.withAlpha(0.18f));
    setColour(juce::PopupMenu::highlightedTextColourId, Theme::Colors::textPrimary);

    // Text editor
    setColour(juce::TextEditor::backgroundColourId,
              Theme::Colors::bgPanelDown);
    setColour(juce::TextEditor::textColourId, Theme::Colors::textPrimary);
    setColour(juce::TextEditor::outlineColourId, Theme::Colors::stroke);
    setColour(juce::TextEditor::focusedOutlineColourId, accent);
    setColour(juce::TextEditor::highlightColourId, accent.withAlpha(0.3f));
    setColour(juce::TextEditor::highlightedTextColourId,
              Theme::Colors::textPrimary);
    setColour(juce::CaretComponent::caretColourId, accent);

    // Tabs
    setColour(juce::TabbedComponent::backgroundColourId,
              Theme::Colors::bgBase);
    setColour(juce::TabbedComponent::outlineColourId, Theme::Colors::stroke);
    setColour(juce::TabbedButtonBar::tabOutlineColourId,
              juce::Colours::transparentBlack);
    setColour(juce::TabbedButtonBar::tabTextColourId,
              Theme::Colors::textSecondary);
    setColour(juce::TabbedButtonBar::frontTextColourId,
              Theme::Colors::textPrimary);
    setColour(juce::TabbedButtonBar::frontOutlineColourId, accent);
  }

  juce::Colour getAccent() const { return accent; }
  juce::Colour getAccentAlt() const { return accentAlt; }

  // ---------------------------------------------------------------------------
  // Buttons
  // ---------------------------------------------------------------------------
  void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                            const juce::Colour& backgroundColour,
                            bool isMouseOverButton,
                            bool isButtonDown) override {
    auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
    const float radius = Theme::Metrics::radiusButton;
    const bool isToggleOn = button.getToggleState();

    // Resolve fill color: explicit caller color wins; otherwise use palette.
    juce::Colour fill = backgroundColour;
    const auto raised = Theme::Colors::bgPanelRaised;
    const bool callerProvidedColor =
        backgroundColour != findColour(juce::TextButton::buttonColourId);
    if (!callerProvidedColor) fill = isToggleOn ? accent : raised;

    if (isButtonDown)
      fill = fill.darker(0.15f);
    else if (isMouseOverButton)
      fill = fill.brighter(0.08f);

    Theme::drawSoftPanel(g, bounds, fill, Theme::Colors::stroke, radius, true);

    // Hover glow
    if (isMouseOverButton && !isButtonDown && !isToggleOn) {
      g.setColour(accent.withAlpha(0.18f));
      g.drawRoundedRectangle(bounds, radius, 1.0f);
    }
  }

  void drawButtonText(juce::Graphics& g, juce::TextButton& button,
                      bool /*isMouseOverButton*/,
                      bool /*isButtonDown*/) override {
    g.setFont(getTextButtonFont(button, button.getHeight()));

    juce::Colour textColor =
        button.findColour(button.getToggleState()
                              ? juce::TextButton::textColourOnId
                              : juce::TextButton::textColourOffId);
    g.setColour(textColor);

    const int yIndent = juce::jmin(4, button.proportionOfHeight(0.3f));
    const int cornerSize =
        juce::jmin(button.getHeight(), button.getWidth()) / 2;
    const int fontHeight = juce::roundToInt(g.getCurrentFont().getHeight() * 0.6f);
    const int leftIndent =
        juce::jmin(fontHeight, 2 + cornerSize / (button.isConnectedOnLeft() ? 4 : 2));
    const int rightIndent = juce::jmin(
        fontHeight, 2 + cornerSize / (button.isConnectedOnRight() ? 4 : 2));
    const int textWidth = button.getWidth() - leftIndent - rightIndent;

    if (textWidth > 0)
      g.drawFittedText(button.getButtonText(), leftIndent, yIndent, textWidth,
                       button.getHeight() - yIndent * 2,
                       juce::Justification::centred, 2);
  }

  juce::Font getTextButtonFont(juce::TextButton&, int /*buttonHeight*/) override {
    return Theme::Type::button();
  }

  // ---------------------------------------------------------------------------
  // Rotary slider (encoders)
  // ---------------------------------------------------------------------------
  void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                        float sliderPos, float rotaryStartAngle,
                        float rotaryEndAngle, juce::Slider& slider) override {
    auto bounds =
        juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                               static_cast<float>(width), static_cast<float>(height))
            .reduced(2.0f);
    const auto radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto cx = bounds.getCentreX();
    const auto cy = bounds.getCentreY();
    const float toAngle =
        rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
    const float trackThickness = juce::jmax(3.0f, radius * 0.12f);
    const float trackRadius = radius - trackThickness * 0.5f;

    // Outer track ring
    {
      juce::Path track;
      track.addCentredArc(cx, cy, trackRadius, trackRadius, 0.0f,
                          rotaryStartAngle, rotaryEndAngle, true);
      g.setColour(Theme::Colors::stroke);
      g.strokePath(track, juce::PathStrokeType(trackThickness,
                                               juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));
    }

    // Active arc
    if (slider.isEnabled()) {
      juce::Path arc;
      arc.addCentredArc(cx, cy, trackRadius, trackRadius, 0.0f,
                        rotaryStartAngle, toAngle, true);
      g.setColour(accent);
      g.strokePath(arc, juce::PathStrokeType(trackThickness,
                                             juce::PathStrokeType::curved,
                                             juce::PathStrokeType::rounded));
    }

    // Knob disc with subtle radial gradient
    const float knobRadius = trackRadius - trackThickness * 1.2f;
    if (knobRadius > 1.0f) {
      juce::Rectangle<float> knob(cx - knobRadius, cy - knobRadius,
                                  knobRadius * 2.0f, knobRadius * 2.0f);

      // Faux shadow under knob
      g.setColour(juce::Colours::black.withAlpha(0.35f));
      g.fillEllipse(knob.translated(0.0f, 1.5f));

      juce::ColourGradient grad(Theme::Colors::bgPanelRaised.brighter(0.15f),
                                cx, cy - knobRadius * 0.6f,
                                Theme::Colors::bgPanelDown, cx,
                                cy + knobRadius, false);
      g.setGradientFill(grad);
      g.fillEllipse(knob);

      g.setColour(Theme::Colors::strokeStrong);
      g.drawEllipse(knob, 1.0f);

      // Inner top highlight
      g.setColour(juce::Colours::white.withAlpha(0.06f));
      g.drawEllipse(knob.reduced(1.0f), 1.0f);

      // Indicator line from center to edge
      juce::Path tick;
      const float tickLen = knobRadius * 0.85f;
      const float tickInner = knobRadius * 0.25f;
      tick.startNewSubPath(cx + std::cos(toAngle - juce::MathConstants<float>::halfPi) * tickInner,
                           cy + std::sin(toAngle - juce::MathConstants<float>::halfPi) * tickInner);
      tick.lineTo(cx + std::cos(toAngle - juce::MathConstants<float>::halfPi) * tickLen,
                  cy + std::sin(toAngle - juce::MathConstants<float>::halfPi) * tickLen);
      g.setColour(Theme::Colors::textPrimary);
      g.strokePath(tick, juce::PathStrokeType(2.0f,
                                              juce::PathStrokeType::curved,
                                              juce::PathStrokeType::rounded));
    }
  }

  // ---------------------------------------------------------------------------
  // Linear slider (volume faders)
  // ---------------------------------------------------------------------------
  void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                        float sliderPos, float minSliderPos, float maxSliderPos,
                        const juce::Slider::SliderStyle style,
                        juce::Slider& slider) override {
    juce::ignoreUnused(minSliderPos, maxSliderPos);

    if (style == juce::Slider::LinearVertical ||
        style == juce::Slider::LinearBarVertical) {
      const float trackWidth = 4.0f;
      const float cx = x + width * 0.5f;
      juce::Rectangle<float> track(cx - trackWidth * 0.5f,
                                   static_cast<float>(y) + 2.0f, trackWidth,
                                   static_cast<float>(height) - 4.0f);
      g.setColour(Theme::Colors::stroke);
      g.fillRoundedRectangle(track, trackWidth * 0.5f);

      // Filled portion (above thumb)
      juce::Rectangle<float> fill(track.getX(), sliderPos, trackWidth,
                                  track.getBottom() - sliderPos);
      g.setColour(accent.withAlpha(0.85f));
      g.fillRoundedRectangle(fill, trackWidth * 0.5f);

      // Pill thumb
      const float thumbW = 16.0f;
      const float thumbH = 6.0f;
      juce::Rectangle<float> thumb(cx - thumbW * 0.5f, sliderPos - thumbH * 0.5f,
                                   thumbW, thumbH);
      g.setColour(juce::Colours::black.withAlpha(0.4f));
      g.fillRoundedRectangle(thumb.translated(0.0f, 1.0f), thumbH * 0.5f);
      g.setColour(Theme::Colors::textPrimary);
      g.fillRoundedRectangle(thumb, thumbH * 0.5f);
      g.setColour(Theme::Colors::strokeStrong);
      g.drawRoundedRectangle(thumb, thumbH * 0.5f, 1.0f);
    } else if (style == juce::Slider::LinearHorizontal ||
               style == juce::Slider::LinearBar) {
      const float trackHeight = 4.0f;
      const float cy = y + height * 0.5f;
      juce::Rectangle<float> track(static_cast<float>(x) + 2.0f,
                                   cy - trackHeight * 0.5f,
                                   static_cast<float>(width) - 4.0f, trackHeight);
      g.setColour(Theme::Colors::stroke);
      g.fillRoundedRectangle(track, trackHeight * 0.5f);

      juce::Rectangle<float> fill(track.getX(), track.getY(),
                                  sliderPos - track.getX(), trackHeight);
      g.setColour(accent.withAlpha(0.85f));
      g.fillRoundedRectangle(fill, trackHeight * 0.5f);

      const float thumbW = 6.0f;
      const float thumbH = 16.0f;
      juce::Rectangle<float> thumb(sliderPos - thumbW * 0.5f, cy - thumbH * 0.5f,
                                   thumbW, thumbH);
      g.setColour(juce::Colours::black.withAlpha(0.4f));
      g.fillRoundedRectangle(thumb.translated(1.0f, 0.0f), thumbW * 0.5f);
      g.setColour(Theme::Colors::textPrimary);
      g.fillRoundedRectangle(thumb, thumbW * 0.5f);
      g.setColour(Theme::Colors::strokeStrong);
      g.drawRoundedRectangle(thumb, thumbW * 0.5f, 1.0f);
    } else {
      juce::LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos,
                                             minSliderPos, maxSliderPos, style,
                                             slider);
    }
  }

  // ---------------------------------------------------------------------------
  // Combo box
  // ---------------------------------------------------------------------------
  void drawComboBox(juce::Graphics& g, int width, int height, bool /*isDown*/,
                    int /*buttonX*/, int /*buttonY*/, int /*buttonW*/,
                    int /*buttonH*/, juce::ComboBox& box) override {
    auto bounds = juce::Rectangle<float>(0.0f, 0.0f,
                                         static_cast<float>(width),
                                         static_cast<float>(height))
                      .reduced(0.5f);
    Theme::drawSoftPanel(g, bounds,
                         box.findColour(juce::ComboBox::backgroundColourId),
                         box.findColour(juce::ComboBox::outlineColourId),
                         Theme::Metrics::radiusChip, false);

    // Arrow
    const float arrowSize = 8.0f;
    const float ax = width - 14.0f;
    const float ay = height * 0.5f;
    juce::Path arrow;
    arrow.startNewSubPath(ax - arrowSize * 0.5f, ay - 2.0f);
    arrow.lineTo(ax, ay + 3.0f);
    arrow.lineTo(ax + arrowSize * 0.5f, ay - 2.0f);
    g.setColour(box.findColour(juce::ComboBox::arrowColourId));
    g.strokePath(arrow, juce::PathStrokeType(1.5f,
                                             juce::PathStrokeType::curved,
                                             juce::PathStrokeType::rounded));
  }

  juce::Font getComboBoxFont(juce::ComboBox&) override { return Theme::Type::body(); }
  juce::Font getPopupMenuFont() override
  {
      return Theme::Type::sans(15.0f);
  }
  juce::Font getLabelFont(juce::Label&) override { return Theme::Type::body(); }

  // ---------------------------------------------------------------------------
  // Popup menus
  // ---------------------------------------------------------------------------
  void drawPopupMenuBackground(juce::Graphics& g, int width,
                               int height) override {
      auto bounds = juce::Rectangle<int>(0, 0, width, height);

      g.setColour(Theme::Colors::bgPanel);
      g.fillRect(bounds);

      g.setColour(Theme::Colors::strokeStrong);
      g.drawRect(bounds, 1);
  }

  void getIdealPopupMenuItemSize(const juce::String& text,
                                 bool isSeparator,
                                 int standardMenuItemHeight,
                                 int& idealWidth,
                                 int& idealHeight) override
  {
      juce::LookAndFeel_V4::getIdealPopupMenuItemSize(
          text, isSeparator, standardMenuItemHeight, idealWidth, idealHeight);

      if (isSeparator)
          idealHeight = juce::jmax(idealHeight, 8);
      else
          idealHeight = juce::jmax(idealHeight, 28);

      idealWidth += 24;  // generous horizontal padding
  }

  // ---------------------------------------------------------------------------
  // Tabs
  // ---------------------------------------------------------------------------
  void drawTabButton(juce::TabBarButton& button, juce::Graphics& g,
                     bool isMouseOver, bool /*isMouseDown*/) override {
    auto bounds = button.getLocalBounds().toFloat();
    const bool isFront = button.isFrontTab();

    g.setColour(isFront ? Theme::Colors::bgPanel
                        : (isMouseOver ? Theme::Colors::bgPanelHover
                                       : Theme::Colors::bgBase));
    g.fillRect(bounds);

    g.setColour(isFront ? Theme::Colors::textPrimary
                        : Theme::Colors::textSecondary);
    g.setFont(Theme::Type::button());
    g.drawFittedText(button.getButtonText(), bounds.toNearestInt(),
                     juce::Justification::centred, 1);

    if (isFront) {
      g.setColour(accent);
      g.fillRect(bounds.removeFromBottom(2.0f));
    }
  }

 private:
  const SettingsManager& settingsManager;
  juce::Colour accent;
  juce::Colour accentAlt;
};

// Forward declaration for the DisplayManager
class DisplayManager;
class HeaderComponent;

class MainComponent : public juce::AudioAppComponent,
                      public juce::Button::Listener,
                      public juce::Slider::Listener,
                      public juce::MenuBarModel,
                      public juce::ApplicationCommandTarget,
                      public juce::ChangeListener,
                      private juce::Timer {
 public:
  friend class HeaderComponent;
  friend class InputController;  // Allow InputController to access private UI
  InputController* getInputController() const { return inputController.get(); }
  HeaderComponent* getHeaderComponent() const { return headerComponent.get(); }
  // components
  //==============================================================================
  explicit MainComponent(bool openAudioDevice = true,
                         const juce::File& customSettingsDir = {});
  ~MainComponent() override;

  //==============================================================================
  void prepareToPlay(int samplesPerBlockExpected, double sampleRate) override;
  void getNextAudioBlock(
      const juce::AudioSourceChannelInfo& bufferToFill) override;
  void releaseResources() override;

  //==============================================================================
  void paint(juce::Graphics& g) override;
  void resized() override;
  void timerCallback() override;

  //==============================================================================
  // Button and Slider event handlers
  void buttonClicked(juce::Button* button) override;
  void sliderValueChanged(juce::Slider* slider) override;
  void changeListenerCallback(juce::ChangeBroadcaster* source) override;

  //==============================================================================
  // Mouse handlers
  void mouseDown(const juce::MouseEvent& event) override;

  //==============================================================================
  // Public getters/setters
  float getHoldTime() const;

  // Public getter for track selection mode state
  bool isTrackSelectionActive() const;
  // Public setter for track selection mode valueknob and params
  void handleTrackSelection(int trackIndex);

  //==============================================================================
  // MenuBarModel implementation - remove override specifier since they're not
  // overrides
  juce::StringArray getMenuBarNames();
  juce::PopupMenu getMenuForIndex(int topLevelMenuIndex,
                                  const juce::String& menuName);
  void menuItemSelected(int menuItemID, int topLevelMenuIndex);

  // Apply settings after settings window closes
  void applySettings();

  // Add a method to connect the menu state manager to loop tracks
  void connectMenuStateManagerToTracks() {
    // Connect MenuStateManager to all loop tracks
    for (int i = 0; i < NUM_LOOP_TRACKS; ++i) {
      if (loopTracks[i] != nullptr) {
        loopTracks[i]->setMenuStateManager(&menuState);
      }
    }
  }

  // Add mouse event handlers for button hold detection
  void mouseUp(const juce::MouseEvent& event) override;
  void mouseExit(const juce::MouseEvent& event) override;

  // Add the new method declaration
  void updateEffectControls();
  void updateTrackCompatibilityForCurrentEffect();

  // Helper to check if we're in edit mode for the current effect
  bool isCurrentTrackEffectInEditMode() const;

  // ===================================================================
  // ApplicationCommandTarget implementation
  juce::ApplicationCommandTarget* getNextCommandTarget() override;
  void getAllCommands(juce::Array<juce::CommandID>& commands) override;
  void getCommandInfo(juce::CommandID commandID,
                      juce::ApplicationCommandInfo& result) override;
  bool perform(
      const juce::ApplicationCommandTarget::InvocationInfo& info) override;

  // Add methods to handle key commands with short/hold detection
  // Logic moved to InputController

  bool keyPressed(const juce::KeyPress& key) override;
  // bool keyReleased(const juce::KeyPress& key);
  bool keyStateChanged(
      bool isKeyDown) override;  // Override this form of keyStateChanged
  void focusLost(FocusChangeType cause) override;

  // Accessor for the keybinding manager
  KeybindingManager* getKeybindingManager() { return keybindingManager.get(); }

  //=====================================================================
  // Add methods to handle Menu and Track Settings
  // Logic moved to InputController

  // Update audioengine settings based on the current settings in menu
  void handleSettingValueChanged(const juce::String& settingID,
                                 float normalizedValue);

  // Helper to specify which looptrack button clicked
  void handleTrackEditButtonClick(int trackIndex);

  // Unified action handlers dispatched from InputController / KeybindingManager (Plan 08)
  void clearAllHeldKeys();
  void toggleStartStopAll();
  void toggleMetronome();
  void triggerPanic();
  void saveCurrentProject();
  void saveProjectAs();
  void openProjectDialog();
  void undoLastAction();
  void redoLastAction();
  void toggleTrackMute(int trackIndex);
  void handleFxSlotAction(bool isInputFx, int slotIndex, bool isKeyDown);
  void activateFxButtonSlot(bool isInputFx, int slotIndex, bool isHold);
  void showShortcutsOverview();

 private:
  // Modern diagonal split button: rounded corners, two-color diagonal split
  // (click vs. hold-action color cues), 1px hairline stroke, subtle inner
  // highlight.
  class DiagonalSplitButtonLookAndFeel : public juce::LookAndFeel_V4 {
   public:
    DiagonalSplitButtonLookAndFeel(juce::Colour leftColor,
                                   juce::Colour rightColor)
        : leftColour(leftColor), rightColour(rightColor) {}

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& /*backgroundColour*/,
                              bool isMouseOver, bool isButtonDown) override {
      auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
      const float radius = Theme::Metrics::radiusButton;

      auto leftCol = leftColour;
      auto rightCol = rightColour;
      if (isButtonDown) {
        leftCol = leftCol.darker(0.15f);
        rightCol = rightCol.darker(0.15f);
      } else if (isMouseOver) {
        leftCol = leftCol.brighter(0.08f);
        rightCol = rightCol.brighter(0.08f);
      }

      juce::Path clipPath;
      clipPath.addRoundedRectangle(bounds, radius);
      juce::Graphics::ScopedSaveState saveState(g);
      g.reduceClipRegion(clipPath);

      juce::Path leftTriangle;
      leftTriangle.startNewSubPath(bounds.getBottomLeft());
      leftTriangle.lineTo(bounds.getTopLeft());
      leftTriangle.lineTo(bounds.getTopRight());
      leftTriangle.closeSubPath();

      juce::Path rightTriangle;
      rightTriangle.startNewSubPath(bounds.getBottomLeft());
      rightTriangle.lineTo(bounds.getTopRight());
      rightTriangle.lineTo(bounds.getBottomRight());
      rightTriangle.closeSubPath();

      g.setColour(leftCol);
      g.fillPath(leftTriangle);
      g.setColour(rightCol);
      g.fillPath(rightTriangle);

      // Inner top highlight
      g.setColour(juce::Colours::white.withAlpha(0.08f));
      g.drawRoundedRectangle(bounds.reduced(1.0f), juce::jmax(1.0f, radius - 1.0f),
                             1.0f);

      // Outer hairline
      g.setColour(Theme::Colors::strokeStrong);
      g.drawRoundedRectangle(bounds, radius, 1.0f);
    }

   private:
    juce::Colour leftColour;
    juce::Colour rightColour;
  };

  //==============================================================================
  // Method to create the menu bar
  void createMenuBar();

  // Method to handle menu actions
  void handleMenuAction(int menuItemID);

  // Init
  void setupUIComponents();
  void initializeAudio();
  void initializeLoopTracks();

  // Methods for file operations
  void saveProject();
  void loadProject();
  void exportAudio(bool isMP3);

  // Method to show settings window
  void showSettingsWindow();

  // Method to handle the allstartstop playback on looptracks
  void handleAllStartStopButton();
  void updateAllStartStopButtonColor();

  // Method to update the display based on the current selection
  void updateDisplay();

  // Method to handle effect selection and parameter changes
  void updateEffectParameters();

  // UI Components
  juce::MenuBarComponent menuBar;

  //==============================================================================
  //==============================================================================
  // --- Middle Section Components ---
  juce::TextButton inputFxButtonA;
  juce::TextButton inputFxButtonB;
  juce::TextButton inputFxButtonC;
  juce::TextButton inputFxButtonD;

  juce::TextButton allStartStopButton;
  juce::TextButton undoRedoButton;

  // menuKnob1..4 are EncoderSliders bound at runtime to the first 4 non-main
  // parameters of the currently-selected effect (input or track). They live
  // in MainComponent because their visual position is in the middle button
  // row, but the binding/encoder logic is owned by HeaderComponent — see
  // HeaderComponent::onMenuKnobEncoderDelta and updateMenuKnobControls.
  EncoderSlider menuKnob1;
  EncoderSlider menuKnob2;
  EncoderSlider menuKnob3;
  EncoderSlider menuKnob4;

  juce::TextButton tapTempoButton;
  juce::TextButton metronomeStartStopButton;
  juce::Label bpmLabel;
  juce::ToggleButton metronomeButton;

  juce::TextButton trackFxButtonA;
  juce::TextButton trackFxButtonB;
  juce::TextButton trackFxButtonC;
  juce::TextButton trackFxButtonD;

  //==============================================================================
  // Add KeybindingManager instance
  std::unique_ptr<KeybindingManager> keybindingManager;
  std::unique_ptr<InputController> inputController;
  // ShortHoldKeyDetector removed - now in InputController

  // Add key detectors for hold/short detection
  // ShortHoldKeyDetector inputEditKeyDetector;
  // ShortHoldKeyDetector trackEditKeyDetector;
  // ShortHoldKeyDetector menuKeyDetector;

  //==============================================================================
  // --- Bottom Section - Loop Tracks ---
  static const int NUM_LOOP_TRACKS = 5;
  std::array<std::unique_ptr<LoopTrackComponent>, NUM_LOOP_TRACKS> loopTracks;

  //==============================================================================
  // Audio engine and settings (settingsManager MUST precede audioEngine so a
  // single instance is shared - M26)
  SettingsManager settingsManager;
  AudioEngine audioEngine;

  // Owned settings dialog window (M25)
  std::unique_ptr<juce::DialogWindow> settingsDialogWindow;
  bool lastAudioDeviceAvailable = false;
  bool isAnyTrackRecording() const;

  // Custom look and feel for the application
  LoopStationLookAndFeel lookAndFeel;

  // Application state variables
  int currentBPM;
  bool metronomeActive;
  float metronomeVolume;

  // Effect selection and menu state
  bool isInputFxMode;
  int currentTrackIndex;
  int currentFxBankIndex;
  int currentFxIndex;
  bool isEditingParameters;
  int currentParameterIndex;

  // Menu navigation
  enum MenuState {
    MainMenu,
    LoopMenu,
    InputFxMenu,
    TrackFxMenu,
    SettingsMenu,
    ParameterEditMenu
  };

  MenuState currentMenuState;

  // Selected effect information
  MenuStateManager menuState;
  bool statusChanged = false;

  // Retrieves the text to display, based on the MenuStateManager
  juce::String getDisplayText();

  // Button hold tracking variables
  bool isAllStartStopButtonBeingHeld = false;
  juce::int64 allStartStopButtonMouseDownTime = 0;

  // Private methods for button holds
  void handleAllStartStopButtonHold();

  // Track whether the undo button is being held for resetting params
  bool isUndoButtonBeingHeld = false;
  juce::uint32 undoButtonMouseDownTime = 0;

  // Method to toggle edit mode for track effects
  void toggleTrackEffectEditMode(const juce::String& effectName);

  // Method to update the blinking state for track edit buttons
  void updateTrackEditButtonBlinking(bool enable);

  // Method to handle the reset parameters to master
  void resetTrackParamsToMaster(int trackIndex);

  // Helper method to update knob position when a main parameter changes
  void updateMainParameterKnob(const juce::String& effectName, bool isInputFX,
                               float normalizedValue);

  // Maps to track which effects are in selection mode (dark green) and edit
  // mode (lime green)
  std::map<juce::String, bool> trackEffectSelectionMode;
  std::map<juce::String, bool> trackEffectEditMode;

  // Track effects handling methods
  void valueTreePropertyChanged(juce::ValueTree& tree,
                                const juce::Identifier& property);

  // Add these variables for tap tempo functionality
  std::vector<juce::int64> tapTimes;
  juce::int64 lastTapTime;
  const juce::int64 tapTempoTimeoutMs = 2000;  // 2 seconds timeout
  const int minTapsRequired = 3;

  // Method to handle tap tempo calculations
  void handleTapTempo();

  // Method to round BPM to standard values
  int roundToStandardBPM(int calculatedBPM);

  // Standard BPM values
  const std::vector<int> standardBPMs = {
      60,  70,  72,  75,  80,  84,  88,  90,  92,  96,  100, 104, 108,
      112, 116, 120, 124, 126, 128, 132, 136, 138, 140, 144, 148, 152,
      156, 160, 164, 168, 172, 174, 176, 180, 184, 188, 192};

  // Effect indices for Input FX buttons (A, B, C, D)
  static const int inputFxButtonAIndex =
      0;  // Effect index for Input FX button A (click)
  static const int inputFxButtonBIndex =
      1;  // Effect index for Input FX button B (click)
  static const int inputFxButtonCIndex =
      2;  // Effect index for Input FX button C (click)
  static const int inputFxButtonDIndex =
      3;  // Effect index for Input FX button D (click)

  // Effect indices for Input FX buttons when held
  static const int inputFxButtonAHoldIndex =
      4;  // Effect index for Input FX button A (hold)
  static const int inputFxButtonBHoldIndex =
      5;  // Effect index for Input FX button B (hold)
  static const int inputFxButtonCHoldIndex =
      6;  // Effect index for Input FX button C (hold)
  static const int inputFxButtonDHoldIndex =
      7;  // Effect index for Input FX button D (hold)

  // Effect indices for Track FX buttons (A, B, C, D)
  static const int trackFxButtonAIndex =
      0;  // Effect index for Track FX button A (click)
  static const int trackFxButtonBIndex =
      1;  // Effect index for Track FX button B (click)
  static const int trackFxButtonCIndex =
      2;  // Effect index for Track FX button C (click)
  static const int trackFxButtonDIndex =
      3;  // Effect index for Track FX button D (click)

  // Effect indices for Track FX buttons when held
  static const int trackFxButtonAHoldIndex =
      4;  // Effect index for Track FX button A (hold)
  static const int trackFxButtonBHoldIndex =
      5;  // Effect index for Track FX button B (hold)
  static const int trackFxButtonCHoldIndex =
      6;  // Effect index for Track FX button C (hold)
  static const int trackFxButtonDHoldIndex =
      7;  // Effect index for Track FX button D (hold)

  // Variables to track button hold states for Input FX buttons
  bool isInputFxButtonABeingHeld = false;
  bool isInputFxButtonBBeingHeld = false;
  bool isInputFxButtonCBeingHeld = false;
  bool isInputFxButtonDBeingHeld = false;
  juce::int64 inputFxButtonAMouseDownTime = 0;
  juce::int64 inputFxButtonBMouseDownTime = 0;
  juce::int64 inputFxButtonCMouseDownTime = 0;
  juce::int64 inputFxButtonDMouseDownTime = 0;

  // Variables to track button hold states for Track FX buttons
  bool isTrackFxButtonABeingHeld = false;
  bool isTrackFxButtonBBeingHeld = false;
  bool isTrackFxButtonCBeingHeld = false;
  bool isTrackFxButtonDBeingHeld = false;
  juce::int64 trackFxButtonAMouseDownTime = 0;
  juce::int64 trackFxButtonBMouseDownTime = 0;
  juce::int64 trackFxButtonCMouseDownTime = 0;
  juce::int64 trackFxButtonDMouseDownTime = 0;

  // Helper methods for handling button holds and clicks
  void handleInputFxButtonHold(juce::Button* button, int effectIndex);
  void handleTrackFxButtonHold(juce::Button* button, int effectIndex);
  void handleInputFxButtonClick(juce::Button* button, int effectIndex);
  void handleTrackFxButtonClick(juce::Button* button, int effectIndex);

  // Button hold vars for taptempo and metronomestartstop
  bool isTapTempoButtonBeingHeld = false;
  juce::int64 tapTempoButtonMouseDownTime = 0;
  void handleTapTempoButtonHold();
  bool isMetronomeButtonBeingHeld = false;
  juce::int64 metronomeButtonMouseDownTime = 0;
  void handleMetronomeButtonHold();
  void updateMetronomeButtonColor();

  // Static storage for diagonal split button look and feels
  std::map<juce::Button*, std::unique_ptr<DiagonalSplitButtonLookAndFeel>>
      splitLookAndFeels;
  // Helper to maintain button colors
  void updateButtonAppearanceFromState();
  // Helper methods for effect status visualization
  juce::String getInputEffectNameForIndex(int index) const;
  juce::String getTrackEffectNameForIndex(int index) const;
  bool isEffectActive(const juce::String& effectName, bool isInputEffect) const;
  void syncAudioEngineSettingsToMenu();

  // Oscillator window
  std::unique_ptr<OscillatorWindow> oscillatorWindow;
  void createOscillatorWindow();
  void updateOscillatorAudio();

  // Display-synced UI tick. Replaces per-frame work driven by juce::Timer:
  // the callback fires at the display's refresh rate (typically 60 Hz) and
  // is rate-limited internally to ~20 Hz so per-tick work stays cheap while
  // animation remains smooth and tear-free.
  juce::VBlankAttachment vblankAttachment;
  double lastTickSec = 0.0;
  static constexpr double uiTickIntervalSec = 0.05; // ~20 Hz

  void onUiTick();

  // Helper check if in track settings
  bool isTrackSettingsMenuActive() const;
  void handleSettingKnobStepping(float currentValue, bool isTrackSetting);

  // Header Component
  std::unique_ptr<HeaderComponent> headerComponent;

  // Shared tooltip window across the whole app (Plan 10 Part C)
  std::unique_ptr<juce::TooltipWindow> tooltipWindow;

  // MIDI integration (Plan 09)
  VirtualLooper::MidiMapper midiMapper;
  std::unique_ptr<VirtualLooper::MidiInputManager> midiInputManager;
  VirtualLooper::MidiFeedback midiFeedback;
  int selectedTrackIndex = 0;
  void processMidiEvents();

 public:
  // Accessors for child components
  MenuStateManager& getMenuStateManager() { return menuState; }
  SettingsManager& getSettingsManager() { return settingsManager; }
  AudioEngine& getAudioEngine() { return audioEngine; }
  VirtualLooper::MidiMapper& getMidiMapper() { return midiMapper; }
  VirtualLooper::MidiInputManager* getMidiInputManager() {
    return midiInputManager.get();
  }
  int getSelectedTrackIndex() const noexcept { return selectedTrackIndex; }
  void selectNextTrack();
  void selectPrevTrack();

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};

// (This function is called by the app startup code to create our main
// component)
juce::Component* createMainContentComponent();