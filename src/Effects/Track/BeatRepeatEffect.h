#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"

namespace VirtualLoopStationTrackEffects
{

enum BeatRepeatType
{
    Forward = 0,
    Reverse,
    Mix,
    Saw
};

enum BeatRepeatLength
{
    Thru = 0,
    Half,
    Quarter,
    Eighth,
    Sixteenth,
    ThirtySecond,
    SixtyFourth,
    OneTwentyEighth,
    TwoFiftySixth
};

class BeatRepeatEffect : public BaseEffect
{
public:
    // Parameter indices for setParameterValue / getParameterValue
    enum ParamIndex { TypeIdx = 0, LengthIdx, GateIdx, MixIdx, NumParams };

    BeatRepeatEffect(juce::AudioProcessorValueTreeState& apvts);
    ~BeatRepeatEffect() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock, int numChannels) override;
    void processBlock(juce::AudioBuffer<float>& buffer) override;
    void process(juce::AudioBuffer<float>& audio,
                 const VirtualLooper::ProcessContext& ctx) override;
    void processTrackBlock(const juce::AudioBuffer<float>& fullLoopBuffer,
        juce::AudioBuffer<float>& outputBuffer,
        int numSamples,
        int trackPlayPosition,
        int loopLengthInSamples,
        double samplesPerBeat,
        const juce::AudioPlayHead::CurrentPositionInfo& posInfo) override;
    void updateTempo(double bpm, double sampleRate, int loopLength) override;
    void reset() override;
    void parameterChanged(const juce::String& parameterID, float newValue) override;
    void setParameterValue(int paramIndex, float normalizedValue) override;
    float getParameterValue(int paramIndex) const override;
    void onEffectEnabled();

private:
    void updateLocalValues();
    void calculateRepeatLength();
    static int nextPowerOfTwo(int v);

    // Local parameter values
    BeatRepeatType currentType_ = Forward;
    BeatRepeatLength currentLength_ = Thru;
    float gateValue_ = 100.0f;
    float mixValue_ = 100.0f;

    // DSP State
    double sampleRate_ = 44100.0;
    int numChannels_ = 2;
    double tempoBPM_ = 120.0;
    int loopLengthInSamples_ = 0;
    int repeatLengthInSamples_ = 0;

    // Phasor-based playback
    float phasor_ = 0.0f;           // 0.0 – 1.0 within loop segment
    float phaseStep_ = 0.0f;        // pre-computed: 1.0 / repeatLengthInSamples_
    int loopStartPosInOriginal_ = 0; // start position in the original loop buffer
    bool isRepeating_ = false;
    int cycleCount_ = 0;            // for Mix mode alternation

    // Crossfade (de-clicking)
    static constexpr float kCrossfadeMs = 5.0f;
    int crossfadeSamples_ = 0;       // kCrossfadeMs converted to samples

    // Smoothed parameters (avoid zipper noise)
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedGate_;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedMix_;

    // Ring buffer (history — always recording, power-of-2 size)
    juce::AudioBuffer<float> ringBuffer_;
    int ringBufferSize_ = 0;        // always power-of-2
    int ringBufferMask_ = 0;        // ringBufferSize_ - 1
    int writePos_ = 0;
    int repeatStartWritePos_ = 0;   // ring-buffer start index of captured segment

    // Snapping
    bool needsToSnap_ = false;
    int snapReferencePos_ = -1;  // -1 = use trackPlayPosition, >= 0 = use this position for snap

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BeatRepeatEffect)
};

} // namespace VirtualLoopStationTrackEffects