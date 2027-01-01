#pragma once

#include <JuceHeader.h>
#include <atomic>

#include "Theme.h"

class AdvancedAudioVisualizerComponent : public juce::Component,
                                         public juce::Timer
{
public:
    AdvancedAudioVisualizerComponent()
        : numBars(10),
          barSpacing(1),
          currentLevel(0.0f),
          blueThreshold(0.6f),  // first 60% displayed in blue
          yellowThreshold(0.8f), // next 20% yellow, top 20% red
          showDbLabel(true),
          peakLevel(0.0f),
          peakDecayRate(0.005f),
          peakHoldTime(0),
          peakHoldDuration(15),
          clipping(false)
    {
        pendingLevel.store(0.0f, std::memory_order_relaxed);
        pendingPeak.store(0.0f, std::memory_order_relaxed);
        setTitle("Level Meter");
        setDescription("Audio level meter with peak hold and click-to-clear clip indicator");
        startTimerHz(30); // update at 30Hz
    }

    ~AdvancedAudioVisualizerComponent() override
    {
        stopTimer();
    }

    // Update the displayed level based on an audio buffer - completely rewritten for safety
    void pushBuffer(const float* const* channelData, int numChannels, int numSamples)
    {
        // Strict safety checks - return early if any data is invalid
        if (channelData == nullptr || numChannels <= 0 || numSamples <= 0)
        {
            return;
        }

        float sumOfSquares = 0.0f;
        int validSamplesProcessed = 0;

        // Process each channel
        for (int channel = 0; channel < numChannels; ++channel)
        {
            // Skip null or invalid channel data
            if (channelData[channel] == nullptr)
            {
                continue;
            }

            // Calculate RMS directly without copying to another buffer
            for (int sample = 0; sample < numSamples; ++sample)
            {
                const float value = channelData[channel][sample];
                sumOfSquares += value * value;
                validSamplesProcessed++;
            }
        }

        if (validSamplesProcessed > 0)
        {
            const float rms = std::sqrt(sumOfSquares / validSamplesProcessed);
            // Real-time safe: publish RMS for the UI-thread timer to consume.
            pendingLevel.store(rms, std::memory_order_relaxed);
        }
    }

    /**
     * Real-time safe: may be called from the audio thread.
     * Publishes a pre-computed level (e.g. scaled RMS) without allocating,
     * locking or repainting. The UI-thread timerCallback() will consume it.
     */
    void pushLevelFromAudioThread(float rms) noexcept
    {
        pendingLevel.store(rms, std::memory_order_relaxed);
    }

    /**
     * Real-time safe: publishes both RMS and sample peak from the audio thread
     * so peak hold and sticky clip detection reflect true signal peaks.
     */
    void pushLevelAndPeakFromAudioThread(float rms, float peak) noexcept
    {
        pendingLevel.store(rms, std::memory_order_relaxed);
        float prevPeak = pendingPeak.load(std::memory_order_relaxed);
        if (peak > prevPeak)
            pendingPeak.store(peak, std::memory_order_relaxed);
    }

    /** Clears the latched clip indicator. */
    void clearClip() noexcept
    {
        if (clipping)
        {
            clipping = false;
            repaint();
        }
    }

    bool isClipping() const noexcept { return clipping; }
    float getPeakLevel() const noexcept { return peakLevel; }
    float getCurrentLevel() const noexcept { return currentLevel; }

    void mouseDown(const juce::MouseEvent&) override
    {
        clearClip();
    }
    
    // Update the level directly (used for monitoring existing signals)
    void setLevel(float level)
    {
        // Ensure level is in valid range
        level = juce::jlimit(0.0f, 1.0f, level);
        
        // Smooth transition to new level
        currentLevel = 0.7f * currentLevel + 0.3f * level;
        
        // Update peak level and sticky clip indicator
        if (currentLevel > peakLevel)
        {
            peakLevel = currentLevel;
            peakHoldTime = peakHoldDuration;
        }
        if (level >= 0.999f)
            clipping = true;
    }

    // Set the total number of bars in the visualizer
    void setNumBars(int bars)
    {
        numBars = juce::jmax(1, bars); // Ensure at least 1 bar
        repaint();
    }
    
    // Set spacing (in pixels) between bars
    void setBarSpacing(int spacing)
    {
        barSpacing = juce::jmax(0, spacing); // Ensure non-negative spacing
        repaint();
    }

    // Set the thresholds (percentage of height) for blue and yellow segments
    void setThresholds(float blueTh, float yellowTh)
    {
        blueThreshold = juce::jlimit(0.0f, 1.0f, blueTh);
        yellowThreshold = juce::jlimit(blueThreshold, 1.0f, yellowTh);
        repaint();
    }
    
    // Set whether to show the dB label
    void setShowDbLabel(bool show)
    {
        showDbLabel = show;
        repaint();
    }
    
    // Method to get the current level in dB
    float getLevelInDecibels() const
    {
        // Convert level to dB with a floor of -60 dB
        if (currentLevel <= 0.001f) // -60 dB
            return -60.0f;
            
        return 20.0f * std::log10(currentLevel);
    }

    void paint(juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat();

        // Background panel: subtle inset look
        g.setColour(Theme::Colors::bgPanelDown);
        g.fillRoundedRectangle(bounds, Theme::Metrics::radiusChip);
        g.setColour(Theme::Colors::stroke);
        g.drawRoundedRectangle(bounds.reduced(0.5f),
                               Theme::Metrics::radiusChip, 1.0f);

        const int totalBars = juce::jmax(1, numBars);  // Ensure at least 1 bar

        float totalSpacing = barSpacing * (totalBars - 1);
        float barWidth = (bounds.getWidth() - totalSpacing) / static_cast<float>(totalBars);
        float componentHeight = bounds.getHeight() - (showDbLabel ? 15.0f : 0.0f);

        if (componentHeight <= 2.0f || barWidth <= 1.0f)
            return;

        float fillHeight = juce::jlimit(0.0f, componentHeight, currentLevel * componentHeight * 2.0f);

        float blueHeight = juce::jlimit(0.0f, jmax(0.0f, componentHeight), blueThreshold * componentHeight);
        float yellowHeight = juce::jlimit(0.0f, jmax(0.0f, componentHeight), yellowThreshold * componentHeight);

        const float barRadius = juce::jmin(2.5f, barWidth * 0.45f);

        for (int i = 0; i < totalBars; ++i)
        {
            float x = bounds.getX() + i * (barWidth + barSpacing);
            juce::Rectangle<float> barRect(x, bounds.getY(), barWidth, componentHeight);

            // Empty bar background (subtle pill)
            g.setColour(Theme::Colors::stroke.withAlpha(0.35f));
            g.fillRoundedRectangle(barRect, barRadius);

            if (fillHeight > 0)
            {
                float barFillFactor = powf((i + 1.0f) / totalBars, 0.7f);
                float thisBarFillHeight = fillHeight * barFillFactor;

                // Green segment
                float greenFill = juce::jmin(thisBarFillHeight, blueHeight);
                if (greenFill > 0)
                {
                    juce::Rectangle<float> r(x, bounds.getY() + componentHeight - greenFill, barWidth, greenFill);
                    g.setColour(Theme::Colors::success);
                    g.fillRoundedRectangle(r, barRadius);
                }

                // Yellow/warn segment
                if (thisBarFillHeight > blueHeight)
                {
                    float yellowFill = juce::jmin(thisBarFillHeight, yellowHeight) - blueHeight;
                    if (yellowFill > 0)
                    {
                        juce::Rectangle<float> r(x, bounds.getY() + componentHeight - (blueHeight + yellowFill), barWidth, yellowFill);
                        g.setColour(Theme::Colors::warn);
                        g.fillRoundedRectangle(r, barRadius);
                    }
                }

                // Danger/red segment
                if (thisBarFillHeight > yellowHeight)
                {
                    float redFill = thisBarFillHeight - yellowHeight;
                    if (redFill > 0)
                    {
                        float redY = bounds.getY() + componentHeight - yellowHeight - redFill;
                        juce::Rectangle<float> r(x, redY, barWidth, redFill);
                        g.setColour(Theme::Colors::danger);
                        g.fillRoundedRectangle(r, barRadius);
                    }
                }
            }
        }

        // Draw peak indicator
        if (peakLevel > 0.001f)
        {
            float peakY = bounds.getY() + componentHeight - (peakLevel * componentHeight * 2.0f);
            peakY = juce::jlimit(bounds.getY(), bounds.getY() + componentHeight - 2, peakY);

            g.setColour(Theme::Colors::textPrimary.withAlpha(0.85f));
            g.drawLine(bounds.getX(), peakY, bounds.getRight(), peakY, 1.0f);
        }

        // Sticky clip indicator (click meter to clear)
        if (clipping)
        {
            auto clipRect = juce::Rectangle<float>(bounds.getX() + 1.0f, bounds.getY() + 1.0f,
                                                   bounds.getWidth() - 2.0f, 4.0f);
            g.setColour(Theme::Colors::danger);
            g.fillRoundedRectangle(clipRect, 1.5f);
        }

        // dB readout
        if (showDbLabel)
        {
            float db = getLevelInDecibels();
            juce::String dbText;

            if (db <= -60.0f)
                dbText = "-inf dB";
            else
                dbText = juce::String(db, 1) + " dB";

            g.setColour(Theme::Colors::textSecondary);
            g.setFont(Theme::Type::mini());
            g.drawText(dbText, bounds.getX(), bounds.getBottom() - 14, bounds.getWidth(), 14,
                       juce::Justification::centred, false);
        }
    }

    void resized() override
    {
        // Nothing dynamic for now
    }

    void timerCallback() override
    {
        // Consume any level/peak published from the audio thread and smooth it in.
        const float rms = pendingLevel.exchange(-1.0f, std::memory_order_relaxed);
        const float peak = pendingPeak.exchange(0.0f, std::memory_order_relaxed);
        const float prevLevel = currentLevel;
        const float prevPeak = peakLevel;
        const bool prevClip = clipping;

        if (rms >= 0.0f)
        {
            currentLevel = 0.7f * currentLevel + 0.3f * rms;
            if (currentLevel > peakLevel)
            {
                peakLevel = currentLevel;
                peakHoldTime = peakHoldDuration;
            }
        }

        if (peak > 0.0f)
        {
            if (peak > peakLevel)
            {
                peakLevel = juce::jmin(1.0f, peak);
                peakHoldTime = peakHoldDuration;
            }
            if (peak >= 0.999f)
                clipping = true;
        }

        // Handle peak level decay and hold time
        if (peakHoldTime > 0)
            peakHoldTime--;
        else if (peakLevel > 0.0f)
            peakLevel = juce::jmax(0.0f, peakLevel - peakDecayRate);

        // Only repaint when the displayed state actually changed (Plan 10 D)
        if (std::abs(currentLevel - prevLevel) > 0.0005f ||
            std::abs(peakLevel - prevPeak) > 0.0005f ||
            clipping != prevClip)
        {
            repaint();
        }
    }

private:
    std::atomic<float> pendingLevel { 0.0f };
    std::atomic<float> pendingPeak { 0.0f };
    int numBars;             // Total number of bars to display
    int barSpacing;          // Spacing between bars in pixels
    float currentLevel;      // Normalized level from 0.0 (quiet) to 1.0 (max)
    float blueThreshold;     // Portion of the bar to display in blue
    float yellowThreshold;   // Portion of the bar at which yellow starts
    bool showDbLabel;        // Whether to show the dB value text
    
    // Peak level display
    float peakLevel;         // Peak level value
    float peakDecayRate;     // Rate at which peak level decays
    int peakHoldTime;        // Counter for holding peak
    const int peakHoldDuration; // How long to hold peak before decay
    bool clipping;           // Sticky clip flag until clicked/cleared
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AdvancedAudioVisualizerComponent)
};