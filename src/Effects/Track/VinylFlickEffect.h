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
    enum ParamIndex { VelocityIdx = 0, FrictionIdx, BrakeIdx, MixIdx, NumParams };

    VinylFlickEffect(juce::AudioProcessorValueTreeState& apvts);
    ~VinylFlickEffect() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock, int numChannels) override;
    void processBlock(juce::AudioBuffer<float>& buffer) override;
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
    // Turntable physics model — leaky integrator with friction/brake
    struct TurntablePhysics {
        float currentRate = 1.0f;

        void applyFlick(float velocity) { currentRate = velocity; }

        float getNextRate(float friction, float brakeForce) {
            float effectiveTarget = (brakeForce > 0.01f) ? 0.0f : 1.0f;
            float alpha = friction * 0.01f; // per-sample coefficient
            if (brakeForce > 0.01f)
                alpha = brakeForce * 0.1f;  // faster stop when braking

            currentRate += (effectiveTarget - currentRate) * alpha;

            // Snap to target to prevent denormals
            if (std::abs(effectiveTarget - currentRate) < 0.0001f)
                currentRate = effectiveTarget;

            return currentRate;
        }

        void reset() { currentRate = 1.0f; }
    };

    // 4-point Lagrange interpolation from ring buffer with wrap
    float getInterpolatedSample(const float* data, int bufSize, int bufMask, double pos) const;

    static int nextPowerOfTwo(int v);

    // Parameter pointers (from APVTS)
    std::atomic<float>* velocityParam = nullptr;
    std::atomic<float>* frictionParam = nullptr;
    std::atomic<float>* brakeParam = nullptr;
    std::atomic<float>* mixParam = nullptr;

    // Local parameter values
    float velocityValue = 1.0f;
    float frictionValue = 0.15f;
    float brakeValue = 0.0f;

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

    // Physics engine
    TurntablePhysics physics_;

    // Pre-computed per-sample rate array (reused across blocks)
    std::vector<float> ratesBuffer_;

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