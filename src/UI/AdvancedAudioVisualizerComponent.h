#pragma once

#include <JuceHeader.h>
#include <atomic>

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
          peakHoldDuration(15)
    {
        pendingLevel.store(0.0f, std::memory_order_relaxed);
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
    
    // Update the level directly (used for monitoring existing signals)
    void setLevel(float level)
    {
        // Ensure level is in valid range
        level = juce::jlimit(0.0f, 1.0f, level);
        
        // Smooth transition to new level
        currentLevel = 0.7f * currentLevel + 0.3f * level;
        
        // Update peak level
        if (currentLevel > peakLevel)
        {
            peakLevel = currentLevel;
            peakHoldTime = peakHoldDuration;
        }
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
        // Background
        g.fillAll(juce::Colours::black.withAlpha(0.3f));

        auto bounds = getLocalBounds().toFloat();
        const int totalBars = juce::jmax(1, numBars);  // Ensure at least 1 bar

        // Compute bar width based on total available width and spacing.
        float totalSpacing = barSpacing * (totalBars - 1);
        float barWidth = (bounds.getWidth() - totalSpacing) / static_cast<float>(totalBars);
        float componentHeight = bounds.getHeight() - (showDbLabel ? 15.0f : 0.0f);

        // --- GUARD: skip painting if too small ---
        if (componentHeight <= 2.0f || barWidth <= 1.0f)
            return;

        // Compute fill height for the current level
        float fillHeight = juce::jlimit(0.0f, componentHeight, currentLevel * componentHeight * 2.0f); // *2 for better visibility with typical audio levels

        // Calculate thresholds in terms of pixels
        float blueHeight = juce::jlimit(0.0f, jmax(0.0f, componentHeight), blueThreshold * componentHeight);
        float yellowHeight = juce::jlimit(0.0f, jmax(0.0f, componentHeight), yellowThreshold * componentHeight);

        // For each bar, draw the outline and the filled segments
        for (int i = 0; i < totalBars; ++i)
        {
            float x = bounds.getX() + i * (barWidth + barSpacing);
            juce::Rectangle<float> barRect(x, bounds.getY(), barWidth, componentHeight);
            
            // Draw empty bar background (dark grey outline)
            g.setColour(juce::Colours::dimgrey);
            g.drawRect(barRect, 1.0f);
            
            // Draw filled segments if fillHeight > 0
            if (fillHeight > 0)
            {
                // Calculate bar-specific height to create a gradient effect
                float barFillFactor = powf((i + 1.0f) / totalBars, 0.7f);
                float thisBarFillHeight = fillHeight * barFillFactor;
                
                // Blue part: from bottom up to min(blueHeight, fillHeight)
                float blueFill = juce::jmin(thisBarFillHeight, blueHeight);
                if (blueFill > 0)
                {
                    juce::Rectangle<float> blueRect(x, bounds.getY() + componentHeight - blueFill, barWidth, blueFill);
                    g.setColour(juce::Colours::blue);
                    g.fillRect(blueRect);
                }
                
                // Yellow part: if fillHeight exceeds blueHeight, fill up to min(yellowHeight, fillHeight)
                if (thisBarFillHeight > blueHeight)
                {
                    float yellowFill = juce::jmin(thisBarFillHeight, yellowHeight) - blueHeight;
                    if (yellowFill > 0)
                    {
                        juce::Rectangle<float> yellowRect(x, bounds.getY() + componentHeight - (blueHeight + yellowFill), barWidth, yellowFill);
                        g.setColour(juce::Colours::yellow);
                        g.fillRect(yellowRect);
                    }
                }
                
                // Red part: if fillHeight exceeds yellowHeight, fill remaining portion.
                if (thisBarFillHeight > yellowHeight)
                {
                    float redFill = thisBarFillHeight - yellowHeight;
                    if (redFill > 0)
                    {
                        // Position red rectangle directly above the yellow section
                        float redY = bounds.getY() + componentHeight - yellowHeight - redFill;
                        juce::Rectangle<float> redRect(x, redY, barWidth, redFill);
                        g.setColour(juce::Colours::red);
                        g.fillRect(redRect);
                    }
                }
            }
        }
        
        // Draw peak indicator
        if (peakLevel > 0.001f)
        {
            float peakY = bounds.getY() + componentHeight - (peakLevel * componentHeight * 2.0f);
            peakY = juce::jlimit(bounds.getY(), bounds.getY() + componentHeight - 2, peakY);
            
            g.setColour(juce::Colours::white);
            g.drawLine(bounds.getX(), peakY, bounds.getRight(), peakY, 1.0f);
        }
        
        // Draw dB value at the bottom if enabled
        if (showDbLabel)
        {
            float db = getLevelInDecibels();
            juce::String dbText;
            
            if (db <= -60.0f)
                dbText = "-inf dB"; // Changed from "-∞ dB" to "-inf dB" for better display
            else
                dbText = juce::String(db, 1) + " dB";
                
            g.setColour(juce::Colours::white);
            g.setFont(11.0f);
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
        // Consume any level published from the audio thread and smooth it in.
        const float rms = pendingLevel.exchange(-1.0f, std::memory_order_relaxed);
        if (rms >= 0.0f)
        {
            currentLevel = 0.7f * currentLevel + 0.3f * rms;
            if (currentLevel > peakLevel)
            {
                peakLevel = currentLevel;
                peakHoldTime = peakHoldDuration;
            }
        }

        // Handle peak level decay and hold time
        if (peakHoldTime > 0)
            peakHoldTime--;
        else if (peakLevel > 0.0f)
            peakLevel = juce::jmax(0.0f, peakLevel - peakDecayRate);

        repaint();
    }

private:
    std::atomic<float> pendingLevel { 0.0f };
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
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AdvancedAudioVisualizerComponent)
};