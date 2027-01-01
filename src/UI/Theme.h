#pragma once

#include <JuceHeader.h>

/**
 * VirtualLooper 2026 visual theme.
 *
 * Centralizes the modern "Studio glass" look:
 *  - deep neutral surfaces with hairline borders and subtle inner highlights
 *  - cyan/violet accents
 *  - rounded geometry
 *  - reusable draw helpers for soft panels, faux drop shadows, and progress
 *    arcs (used by hold animations and the loop-button progress ring).
 *
 * All values are constexpr-style juce::Colour constants so they can be used
 * directly in component constructors and paint() bodies without heap traffic.
 */
namespace Theme
{
    // ============================================================================
    // Palette
    // ============================================================================
    namespace Colors
    {
        // Surfaces
        inline const juce::Colour bgBase         { 0xFF0E1116 };
        inline const juce::Colour bgPanel        { 0xFF161B22 };
        inline const juce::Colour bgPanelRaised  { 0xFF1E242D };
        inline const juce::Colour bgPanelHover   { 0xFF2A313C };
        inline const juce::Colour bgPanelDown    { 0xFF0B0E13 };

        // Hairlines / strokes
        inline const juce::Colour stroke         { 0xFF2E3642 };
        inline const juce::Colour strokeStrong   { 0xFF3A4453 };

        // Inner top highlight (drawn at 1px inside top edge of panels/buttons)
        inline const juce::Colour innerHighlight { 0x14FFFFFF }; // white @ ~8%

        // Text
        inline const juce::Colour textPrimary    { 0xFFE6EAF2 };
        inline const juce::Colour textSecondary  { 0xFF9AA4B2 };
        inline const juce::Colour textMuted      { 0xFF6B7382 };
        inline const juce::Colour textOnAccent   { 0xFF0B0E13 };

        // Accents
        inline const juce::Colour accent         { 0xFF5EC8FF }; // cyan-blue, primary action
        inline const juce::Colour accentAlt      { 0xFFA78BFA }; // violet, secondary / FX

        // Semantic state
        inline const juce::Colour success        { 0xFF34D399 }; // PLAY
        inline const juce::Colour warn           { 0xFFFBBF24 }; // DUB / hold
        inline const juce::Colour danger         { 0xFFF87171 }; // REC / stop hold
        inline const juce::Colour info           { 0xFF60A5FA };

        // Display panel (the central blue-ish status box)
        inline const juce::Colour displayBgTop   { 0xFF0F1230 };
        inline const juce::Colour displayBgBot   { 0xFF1A1E55 };
        inline const juce::Colour displayText    { 0xFF7DF9FF };
        inline const juce::Colour displayGlow    { 0x405EC8FF }; // cyan @ ~25%
    }

    // ============================================================================
    // Metrics
    // ============================================================================
    namespace Metrics
    {
        constexpr float radiusPanel   = 12.0f;
        constexpr float radiusButton  = 8.0f;
        constexpr float radiusChip    = 6.0f;
        constexpr float radiusDisplay = 10.0f;

        constexpr float strokeHairline = 1.0f;
        constexpr float strokeMedium   = 1.5f;

        constexpr float padPanel = 8.0f;
        constexpr float padChip  = 4.0f;
    }

    // ============================================================================
    // Typography
    // ============================================================================
    namespace Type
    {
        inline juce::Font sans (float h, int style = juce::Font::plain)
        {
            return juce::Font (juce::Font::getDefaultSansSerifFontName(), h, style);
        }

        inline juce::Font mono (float h, int style = juce::Font::plain)
        {
            return juce::Font (juce::Font::getDefaultMonospacedFontName(), h, style);
        }

        inline juce::Font title()       { return sans (14.0f, juce::Font::bold); }
        inline juce::Font body()        { return sans (12.0f); }
        inline juce::Font button()      { return sans (12.0f, juce::Font::bold); }
        inline juce::Font label()       { return sans (10.0f); }
        inline juce::Font mini()        { return sans (9.0f); }
        inline juce::Font display()     { return mono (16.0f, juce::Font::bold); }
        inline juce::Font readout()     { return mono (10.0f); }
    }

    // ============================================================================
    // Drawing helpers
    // ============================================================================

    /** Draws a rounded panel: filled, then 1px hairline border, then a 1px
     *  inner top highlight that fades out across the top edge. Cheap.
     */
    inline void drawSoftPanel (juce::Graphics& g,
                               juce::Rectangle<float> bounds,
                               juce::Colour fill,
                               juce::Colour stroke,
                               float radius,
                               bool drawInnerHighlight = true)
    {
        g.setColour (fill);
        g.fillRoundedRectangle (bounds, radius);

        if (drawInnerHighlight)
        {
            // Subtle top-edge highlight (1px inside the rounded rect)
            auto inner = bounds.reduced (1.0f);
            juce::Path hl;
            hl.addRoundedRectangle (inner, juce::jmax (1.0f, radius - 1.0f));
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (hl);

            juce::ColourGradient grad (Colors::innerHighlight,
                                       inner.getCentreX(), inner.getY(),
                                       juce::Colours::transparentBlack,
                                       inner.getCentreX(), inner.getY() + juce::jmin (10.0f, inner.getHeight() * 0.5f),
                                       false);
            g.setGradientFill (grad);
            g.fillRect (inner.withHeight (juce::jmin (10.0f, inner.getHeight() * 0.5f)));
        }

        g.setColour (stroke);
        g.drawRoundedRectangle (bounds, radius, Metrics::strokeHairline);
    }

    /** Cheap "faux" drop shadow: a darker offset rounded rectangle drawn
     *  beneath a target rect. Use for high-frequency components (footswitch,
     *  meters) where DropShadow::drawForRectangle would be too costly.
     */
    inline void drawFauxShadow (juce::Graphics& g,
                                juce::Rectangle<float> bounds,
                                float radius,
                                float yOffset = 2.0f,
                                float alpha = 0.35f)
    {
        g.setColour (juce::Colours::black.withAlpha (alpha));
        g.fillRoundedRectangle (bounds.translated (0.0f, yOffset).expanded (1.0f, 1.0f),
                                radius);
    }

    /** Draws a 270° progress arc (start at 7 o'clock, sweep clockwise to
     *  5 o'clock). Used for the loop button and unified hold animations.
     *
     *  @param progress 0..1
     *  @param thickness stroke thickness in pixels
     *  @param drawTrack if true, draws a faint full-arc track behind progress
     */
    inline void drawProgressArc (juce::Graphics& g,
                                 juce::Rectangle<float> bounds,
                                 float progress,
                                 juce::Colour color,
                                 float thickness,
                                 bool drawTrack = true)
    {
        progress = juce::jlimit (0.0f, 1.0f, progress);

        constexpr float startAngle = juce::MathConstants<float>::pi * 1.25f;
        constexpr float fullSweep  = juce::MathConstants<float>::pi * 1.5f;

        const auto cx = bounds.getCentreX();
        const auto cy = bounds.getCentreY();
        const auto r  = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f - thickness * 0.5f;

        if (r <= 0.0f)
            return;

        if (drawTrack)
        {
            juce::Path track;
            track.addCentredArc (cx, cy, r, r, 0.0f,
                                 startAngle, startAngle + fullSweep, true);
            g.setColour (Colors::stroke);
            g.strokePath (track, juce::PathStrokeType (thickness,
                                                       juce::PathStrokeType::curved,
                                                       juce::PathStrokeType::rounded));
        }

        if (progress > 0.0f)
        {
            juce::Path arc;
            arc.addCentredArc (cx, cy, r, r, 0.0f,
                               startAngle, startAngle + fullSweep * progress, true);
            g.setColour (color);
            g.strokePath (arc, juce::PathStrokeType (thickness,
                                                     juce::PathStrokeType::curved,
                                                     juce::PathStrokeType::rounded));
        }
    }

    /** Hold animation overlay: pulses a rounded outline around `bounds`,
     *  fading from `color` @ low alpha to full alpha as `progress` -> 1.
     *  Replaces bespoke hold rectangles scattered through paint() methods.
     */
    inline void drawHoldOutline (juce::Graphics& g,
                                 juce::Rectangle<float> bounds,
                                 float progress,
                                 juce::Colour color,
                                 float radius,
                                 float thickness = 2.0f)
    {
        progress = juce::jlimit (0.0f, 1.0f, progress);
        const float alpha = 0.25f + 0.55f * progress;
        g.setColour (color.withAlpha (alpha));
        g.drawRoundedRectangle (bounds.expanded (2.0f), radius, thickness);
    }

    // ============================================================================
    // Track state visual definitions (Plan 10 Part B1 + A4)
    // Shared by tracks, buttons, and MIDI LEDs so colour is never used alone.
    // ============================================================================
    enum class TrackVisualState
    {
        Empty,
        Armed,
        Recording,
        Overdubbing,
        Playing,
        Stopped,
        Muted
    };

    struct TrackVisual
    {
        juce::Colour colour;
        const char* symbol;
        const char* stateLabel;      // Shown on the track indicator
        const char* nextActionLabel; // Shown on the main loop button (M9)
    };

    inline TrackVisual getTrackVisual(TrackVisualState state)
    {
        switch (state)
        {
            case TrackVisualState::Empty:
                return { Colors::textMuted, "\xe2\x97\x8b", "Empty", "\xe2\x97\x8f Rec" };
            case TrackVisualState::Armed:
                return { Colors::danger, "\xe2\x97\x8c", "Ready", "\xe2\x97\x8f Rec" };
            case TrackVisualState::Recording:
                return { Colors::danger, "\xe2\x97\x8f", "Rec", "\xe2\x97\x8f+ Dub" };
            case TrackVisualState::Overdubbing:
                return { Colors::warn, "\xe2\x97\x8f+", "Dub", "\xe2\x96\xb6 Play" };
            case TrackVisualState::Playing:
                return { Colors::success, "\xe2\x96\xb6", "Play", "\xe2\x97\x8f+ Dub" };
            case TrackVisualState::Stopped:
                return { juce::Colour(0xFF64748B), "\xe2\x96\xa0", "Stop", "\xe2\x96\xb6 Play" };
            case TrackVisualState::Muted:
                return { Colors::textMuted.darker(0.25f), "M", "Muted", "M Unmute" };
        }
        return { Colors::textMuted, "?", "Unknown", "\xe2\x97\x8f Rec" };
    }

    /** Returns a vertical gradient between two surface colors for the app
     *  background or a panel header strip.
     */
    inline juce::ColourGradient backgroundGradient (juce::Rectangle<float> bounds)
    {
        return juce::ColourGradient (Colors::bgBase,
                                     bounds.getCentreX(), bounds.getY(),
                                     Colors::bgBase.darker (0.15f),
                                     bounds.getCentreX(), bounds.getBottom(),
                                     false);
    }
}
