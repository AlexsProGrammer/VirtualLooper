#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"
#include <vector>

namespace VirtualLoopStationTrackEffects {

/**
 * @brief Turntable physics vinyl flick/scratch effect.
 *
 * Simulates manipulating a vinyl record by applying a velocity impulse that
 * decays via friction, creating scratch, tape-stop, and backspin effects.
 * Uses a ring buffer with 4-point Lagrange interpolation for click-free
 * varispeed playback including reverse.
 *
 * Parameters:
 * - Velocity (float -4..+4): Playback speed impulse. 1.0 = normal.
 * - Friction (float 0.01..1.0): Return-to-normal speed (inertia/drag).
 * - Brake (float 0..1): Hand-on-record stop force.
 * - Mix (float 0..100): Dry/wet blend.
 */
class VinylFlickEffect : public BaseEffect
{
public:
    enum ParamIndex { VelocityIdx = 0, BrakeIdx, FrictionIdx, MixIdx, NumParams };

    VinylFlickEffect(juce::AudioProcessorValueTreeState& apvts);
    ~VinylFlickEffect() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock, int numChannels) override;
    void processBlock(juce::AudioBuffer<float>& buffer) override;
    void process(juce::AudioBuffer<float>& audio,
                 const VirtualLooper::ProcessContext& ctx) override;
    void reset() override;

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

private:
    // Varispeed engine: directly tracks the velocity parameter value.
    // Higher friction = snappier response (less platter inertia).
    // Lower friction = heavy turntable feel with gradual speed changes.
    struct TurntablePhysics {
        float currentRate = 1.0f;
        float targetRate  = 1.0f;

        // Knob position becomes the target speed directly
        void setTargetRate(float v) { targetRate = v; }

        // alpha: per-sample smoothing coefficient (0.001 = sluggish, 0.5 = instant)
        float getNextRate(float alpha) {
            currentRate += (targetRate - currentRate) * alpha;
            if (std::abs(targetRate - currentRate) < 1.0e-4f)
                currentRate = targetRate;
            return currentRate;
        }

        void reset() { currentRate = 1.0f; targetRate = 1.0f; }
    };

    // 4-point Lagrange interpolation from a loop buffer
    float getInterpolatedSample(const float* data, int loopLen, double pos) const;

    static int nextPowerOfTwo(int v);

    // Local parameter values
    float velocityValue = 1.0f;
    float frictionValue = 0.15f;
    float brakeValue = 0.0f;
    float mixValue = 100.0f;

    // DSP state
    double sampleRate_ = 44100.0;
    int numChannels_ = 2;

    // Ring buffer (always-on recording, power-of-2 size)
    juce::AudioBuffer<float> ringBuffer_;
    int ringBufferSize_ = 0;
    int ringBufferMask_ = 0;
    int writePos_ = 0;

    // Varispeed read head (fractional)
    double readPos_ = 0.0;
    double delaySamples_ = 0.0;  // causal distance behind writePos_ in ringBuffer_
    bool readPosInitialized_ = false;

    // Physics engine
    TurntablePhysics physics_;

    // Pre-computed per-sample work buffers (allocated once in prepareToPlay)
    std::vector<float> ratesBuffer_;
    std::vector<float> mixBuffer_;

    // Smoothed mix
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedMix_;

    // DC blocker (1st-order HPF at ~20Hz)
    struct DCBlocker {
        float x1 = 0.0f, y1 = 0.0f;
        float coeff = 0.0f;

        void prepare(double sampleRate) {
            // R = 1 - (2*pi*fc/fs), fc=20Hz
            coeff = 1.0f - (2.0f * juce::MathConstants<float>::pi * 20.0f
                            / static_cast<float>(sampleRate));
            x1 = 0.0f;
            y1 = 0.0f;
        }

        float process(float x) {
            y1 = coeff * y1 + x - x1;
            x1 = x;
            return y1;
        }

        void reset() { x1 = 0.0f; y1 = 0.0f; }
    };
    // One DC blocker per channel
    std::vector<DCBlocker> dcBlockers_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VinylFlickEffect)
};

} // namespace VirtualLoopStationTrackEffects