#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"
#include <array>

namespace VirtualLoopStationTrackEffects {

/**
 * @brief BeatShift Effect.
 * Shifts the playback of the track forward or backward by a rhythmic division of the beat.
 * Uses crossfade smoothing for click-free transitions when changing shift amount.
 *
 * Parameters:
 * - Type (enum): Future / Past — direction of the time shift
 * - Shift (enum): Thru, 1/4, 1/8, 1/16, 1/32, 1/8T, 1/16T, 1/32T — rhythmic amount
 * - Mix (float 0-100): Dry/wet blend
 */
class BeatShiftEffect : public BaseEffect
{
public:
    // Parameter indices for setParameterValue / getParameterValue
    enum ParamIndex { TypeIdx = 0, ShiftIdx, MixIdx, NumParams };

    // Shift amount enum matching AudioEngine registration order
    enum ShiftAmount {
        Thru = 0,
        Quarter,    // 1/4
        Eighth,     // 1/8
        Sixteenth,  // 1/16
        ThirtySecond, // 1/32
        EighthT,    // 1/8T (triplet)
        SixteenthT, // 1/16T (triplet)
        ThirtySecondT, // 1/32T (triplet)
        NumShiftAmounts
    };

    BeatShiftEffect(juce::AudioProcessorValueTreeState& apvts);
    ~BeatShiftEffect() override;

    void prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn) override;
    void processBlock(juce::AudioBuffer<float>& buffer) override;
    void reset() override;

    // Parameter handling
    void parameterChanged(const juce::String& parameterID, float newValue) override;
    void setParameterValue(int paramIndex, float normalizedValue) override;
    float getParameterValue(int paramIndex) const override;

    void processTrackBlock(const juce::AudioBuffer<float>& fullLoopBuffer,
        juce::AudioBuffer<float>& outputBuffer,
        int numSamples,
        int trackPlayPosition,
        int loopLengthInSamples,
        double samplesPerBeat,
        const juce::AudioPlayHead::CurrentPositionInfo& posInfo) override;
    void updateTempo(double bpm, double sampleRate, int loopLength) override;

    void onEffectEnabled();

private:
    int calculateShiftSamples(int shiftIndex, int loopLengthInSamples) const;
    static int wrapPosition(int pos, int loopLength);

    // Fraction-of-loop for each ShiftAmount enum value
    static constexpr std::array<double, NumShiftAmounts> kDivisionFractions = {
        0.0,          // Thru
        1.0 / 4.0,    // 1/4
        1.0 / 8.0,    // 1/8
        1.0 / 16.0,   // 1/16
        1.0 / 32.0,   // 1/32
        1.0 / 6.0,    // 1/8T (triplet eighth = 1/3 of half = 1/6)
        1.0 / 12.0,   // 1/16T (triplet sixteenth = 1/12)
        1.0 / 24.0    // 1/32T (triplet thirty-second = 1/24)
    };

    // Crossfade constant
    static constexpr float kCrossfadeMs = 5.0f;

    // Parameter pointers (from APVTS)
    std::atomic<float>* typeParam = nullptr;
    std::atomic<float>* shiftParam = nullptr;
    std::atomic<float>* mixParam = nullptr;

    // Local parameter values
    float typeValue = 0.0f;       // 0 = Future, 1 = Past
    int currentShiftIndex = 0;    // ShiftAmount enum index
    
    // DSP state
    double sampleRate_ = 44100.0;
    int numChannels_ = 2;
    int crossfadeSamples_ = 0;    // kCrossfadeMs converted to samples

    // Shift state
    int currentShiftInSamples_ = 0;
    int previousShiftInSamples_ = 0;
    bool isCrossfading_ = false;
    int crossfadeCounter_ = 0;

    // Smoothed mix parameter
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedMix_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BeatShiftEffect)
};

} // namespace VirtualLoopStationTrackEffects