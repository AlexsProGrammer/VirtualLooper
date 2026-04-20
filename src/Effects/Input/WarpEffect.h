#pragma once

#include <JuceHeader.h>
#include "../BaseEffect.h"
#include <array>
#include <cmath>

namespace VirtualLoopStationEffects
{

/**
 * @brief Warp Effect — Atmospheric spectral & time modulation.
 *
 * Three-stage signal path per sample:
 *   1. Variable Delay  — Lagrange-interpolated ring buffer (base 20 ms) driven by a
 *                        per-channel random-walk LFO for organic pitch warble.
 *   2. Diffusion       — 4 cascaded first-order all-pass filters smear phase and
 *                        transients into a dream-like blur.
 *   3. Frequency Shift — Lightweight ring-mod + one-pole LP applied to the feedback
 *                        path only, creating a barberpole ascending/descending texture.
 *
 * Real-time safety:
 *   - Zero heap allocations in processBlock.
 *   - No Logger calls on the audio thread.
 *   - SmoothedValue ramps on diffusion, feedback, mix (25 ms).
 *   - tanh limiter + hard 0.95 cap on feedback prevents self-oscillation.
 *   - Minimum 10 ms delay enforced (write pointer never overtaken).
 *
 * Parameters (index -> APVTS ID -> range):
 *   0  WarpDepth     Pitch jitter depth       0-100 %     default 50
 *   1  WarpRate      Drift LFO speed          0.05-5 Hz   default 0.5  (skew 0.5)
 *   2  WarpDiffusion All-pass feedback coeff  0.0-1.0     default 0.6
 *   3  WarpShift     Feedback freq-shift     -50-+50 Hz   default 5.0
 *   4  WarpFeedback  Feedback mix             0.0-0.95    default 0.4
 *   5  WarpMix       Dry/Wet                  0.0-1.0     default 0.5
 */
class WarpEffect : public BaseEffect
{
public:
    // Parameter index enum
    enum ParamIndex { Depth = 0, Rate, Diffusion, Shift, Feedback, Mix, NumParams };

    WarpEffect(juce::AudioProcessorValueTreeState& apvts)
        : BaseEffect(apvts)
    {
        depthParam     = processorState.getRawParameterValue("WarpDepth");
        rateParam      = processorState.getRawParameterValue("WarpRate");
        diffusionParam = processorState.getRawParameterValue("WarpDiffusion");
        shiftParam     = processorState.getRawParameterValue("WarpShift");
        feedbackParam  = processorState.getRawParameterValue("WarpFeedback");
        mixParam       = processorState.getRawParameterValue("WarpMix");

        processorState.addParameterListener("WarpDepth",     this);
        processorState.addParameterListener("WarpRate",      this);
        processorState.addParameterListener("WarpDiffusion", this);
        processorState.addParameterListener("WarpShift",     this);
        processorState.addParameterListener("WarpFeedback",  this);
        processorState.addParameterListener("WarpMix",       this);

        // Seed independently for stereo decorrelation (spec sec 7)
        randomL.setSeed(0x12345678DEADBEEFLL);
        randomR.setSeed(0x87654321CAFEBABLL);

        updateLocalValues();
    }

    ~WarpEffect() override
    {
        processorState.removeParameterListener("WarpDepth",     this);
        processorState.removeParameterListener("WarpRate",      this);
        processorState.removeParameterListener("WarpDiffusion", this);
        processorState.removeParameterListener("WarpShift",     this);
        processorState.removeParameterListener("WarpFeedback",  this);
        processorState.removeParameterListener("WarpMix",       this);
    }

    void prepareToPlay(double sampleRateIn, int samplesPerBlock, int numChannelsIn) override
    {
        sampleRate  = sampleRateIn;
        numChannels = juce::jlimit(1, 2, numChannelsIn);

        baseDelaySamples = static_cast<float>(sampleRate * 0.02);  // 20 ms
        minDelaySamples  = static_cast<float>(sampleRate * 0.01);  // 10 ms safety floor

        juce::dsp::ProcessSpec spec;
        spec.sampleRate       = sampleRate;
        spec.maximumBlockSize = static_cast<juce::uint32>(samplesPerBlock);
        spec.numChannels      = static_cast<juce::uint32>(numChannels);

        // prepare then resize to actual sampleRate-dependent max (100 ms)
        delayLine.prepare(spec);
        delayLine.setMaximumDelayInSamples(static_cast<int>(sampleRate * 0.1));

        // Sine LUT oscillator for freq-shift ring-mod
        freqShiftOsc.initialise([](float x) { return std::sin(x); }, 512);
        {
            juce::dsp::ProcessSpec monoSpec;
            monoSpec.sampleRate       = sampleRate;
            monoSpec.maximumBlockSize = static_cast<juce::uint32>(samplesPerBlock);
            monoSpec.numChannels      = 1;
            freqShiftOsc.prepare(monoSpec);
        }
        freqShiftOsc.setFrequency(shiftValue, true);

        // One-pole LP at 4 kHz to suppress lower sideband of ring-mod
        lpPole = std::exp(-juce::MathConstants<float>::twoPi * 4000.0f
                          / static_cast<float>(sampleRate));

        // SmoothedValues - 25 ms ramps for zipper-free live param changes
        const double rampSecs = 0.025;
        smoothDiffusion.reset(sampleRate, rampSecs);
        smoothFeedback .reset(sampleRate, rampSecs);
        smoothMix      .reset(sampleRate, rampSecs);
        smoothDiffusion.setCurrentAndTargetValue(diffusionValue);
        smoothFeedback .setCurrentAndTargetValue(juce::jmin(feedbackValue, kMaxFeedback));
        smoothMix      .setCurrentAndTargetValue(mixValue);

        updateSlewFromRate();
        reset();
    }

    void processBlock(juce::AudioBuffer<float>& buffer) override
    {
        const int numSamples = buffer.getNumSamples();
        const int numCh      = juce::jmin(buffer.getNumChannels(), numChannels);

        if (numCh == 0 || numSamples == 0)
            return;

        // Once-per-block updates
        updateSlewFromRate();
        freqShiftOsc.setFrequency(shiftValue);
        const bool doShift = (std::abs(shiftValue) > 0.1f);

        smoothDiffusion.setTargetValue(diffusionValue);
        smoothFeedback .setTargetValue(juce::jmin(feedbackValue, kMaxFeedback));
        smoothMix      .setTargetValue(mixValue);

        // Early exit when mix is settled at 0 (pure dry passthrough, no RT work)
        if (smoothMix.getCurrentValue() < 0.001f && !smoothMix.isSmoothing())
            return;

        float* ch0 = buffer.getWritePointer(0);
        float* ch1 = (numCh > 1) ? buffer.getWritePointer(1) : nullptr;

        for (int i = 0; i < numSamples; ++i)
        {
            // Advance shared smoothed values once per sample (not per channel)
            const float fb      = smoothFeedback .getNextValue();
            const float g       = smoothDiffusion.getNextValue();
            const float mix     = smoothMix       .getNextValue();
            const float dryGain = std::sqrt(1.0f - mix);
            const float wetGain = std::sqrt(mix);

            // Advance oscillator once per sample - shared across channels
            const float carrier = doShift ? freqShiftOsc.processSample(0.0f) : 0.0f;

            for (int ch = 0; ch < numCh; ++ch)
            {
                float* data       = (ch == 0) ? ch0 : ch1;
                juce::Random& rng = (ch == 0) ? randomL : randomR;

                const float dry = data[i];

                // 1. Random-walk LFO (per channel for stereo decorrelation)
                //    Slew = 1 - exp(-1 / (sr * (0.1 + rate)))  spec sec 4A
                if (std::abs(rwTarget[ch] - rwCurrent[ch]) < 0.0005f)
                    rwTarget[ch] = rng.nextFloat() * 2.0f - 1.0f;
                rwCurrent[ch] += (rwTarget[ch] - rwCurrent[ch]) * slewRate;

                // depth 0-100 -> +/- 2 ms max jitter at full depth
                const float jitterSamples = rwCurrent[ch]
                    * (depthValue * 0.01f)
                    * static_cast<float>(sampleRate * 0.002);

                const float delaySamples = juce::jmax(
                    baseDelaySamples + jitterSamples, minDelaySamples);

                // 2. Freq-shift applied to feedback path only (ring-mod + LP)
                float fbSig = fbLast[ch];
                if (doShift)
                {
                    fbSig *= carrier;
                    // One-pole LP: suppress lower sideband
                    lpState[ch] = fbSig * (1.0f - lpPole) + lpState[ch] * lpPole;
                    fbSig = lpState[ch];
                }

                // 3. Push: dry + tanh-limited feedback (tanh prevents NaN / runaway)
                delayLine.pushSample(ch, dry + std::tanh(fbSig * fb));

                // 4. Pop at modulated time (Lagrange interpolation)
                float wet = delayLine.popSample(ch, delaySamples, true);

                // 5. Diffusion - 4 cascaded first-order all-pass filters
                //    y[n] = -g*x[n] + x[n-1] + g*y[n-1]
                for (int s = 0; s < kNumAllPassStages; ++s)
                {
                    const float xn = wet;
                    wet = -g * xn + apX[ch][s] + g * apY[ch][s];
                    apX[ch][s] = xn;
                    apY[ch][s] = wet;
                }

                fbLast[ch] = wet;

                // 6. Equal-power dry/wet mix
                data[i] = dry * dryGain + wet * wetGain;
            }
        }
    }

    void reset() override
    {
        delayLine.reset();
        freqShiftOsc.reset();
        for (int ch = 0; ch < 2; ++ch)
        {
            rwTarget[ch]  = 0.0f;
            rwCurrent[ch] = 0.0f;
            fbLast[ch]    = 0.0f;
            apX[ch].fill(0.0f);
            apY[ch].fill(0.0f);
            lpState[ch]   = 0.0f;
        }
        smoothDiffusion.setCurrentAndTargetValue(diffusionValue);
        smoothFeedback .setCurrentAndTargetValue(juce::jmin(feedbackValue, kMaxFeedback));
        smoothMix      .setCurrentAndTargetValue(mixValue);
    }

    void setParameterValue(int paramIndex, float value) override
    {
        switch (static_cast<ParamIndex>(paramIndex))
        {
            case Depth:
                depthValue = juce::jlimit(0.0f, 100.0f, value);
                break;
            case Rate:
                rateValue = juce::jlimit(0.05f, 5.0f, value);
                updateSlewFromRate();
                break;
            case Diffusion:
                diffusionValue = juce::jlimit(0.0f, 1.0f, value);
                smoothDiffusion.setTargetValue(diffusionValue);
                break;
            case Shift:
                shiftValue = juce::jlimit(-50.0f, 50.0f, value);
                break;
            case Feedback:
                feedbackValue = juce::jlimit(0.0f, kMaxFeedback, value);
                smoothFeedback.setTargetValue(feedbackValue);
                break;
            case Mix:
                mixValue = juce::jlimit(0.0f, 1.0f, value);
                smoothMix.setTargetValue(mixValue);
                break;
            default:
                break;
        }
    }

    float getParameterValue(int paramIndex) const override
    {
        switch (static_cast<ParamIndex>(paramIndex))
        {
            case Depth:     return depthValue;
            case Rate:      return rateValue;
            case Diffusion: return diffusionValue;
            case Shift:     return shiftValue;
            case Feedback:  return feedbackValue;
            case Mix:       return mixValue;
            default:        return 0.0f;
        }
    }

    void processTrackBlock(const juce::AudioBuffer<float>&,
                           juce::AudioBuffer<float>&,
                           int, int, int, double,
                           const juce::AudioPlayHead::CurrentPositionInfo&) override {}
    void updateTempo(double, double, int) override {}

    // parameterChanged is public (inherits from BaseEffect / Listener).
    // Called on the message thread when APVTS parameter changes.
    void parameterChanged(const juce::String& id, float newValue) override
    {
        if      (id == "WarpDepth")
            depthValue = newValue;
        else if (id == "WarpRate")
        {
            rateValue = newValue;
            updateSlewFromRate();
        }
        else if (id == "WarpDiffusion")
        {
            diffusionValue = newValue;
            smoothDiffusion.setTargetValue(diffusionValue);
        }
        else if (id == "WarpShift")
            shiftValue = newValue;
        else if (id == "WarpFeedback")
        {
            feedbackValue = juce::jmin(newValue, kMaxFeedback);
            smoothFeedback.setTargetValue(feedbackValue);
        }
        else if (id == "WarpMix")
        {
            mixValue = newValue;
            smoothMix.setTargetValue(mixValue);
        }
    }

private:
    void updateLocalValues()
    {
        if (depthParam)     depthValue     = depthParam->load();
        if (rateParam)      rateValue      = rateParam->load();
        if (diffusionParam) diffusionValue = diffusionParam->load();
        if (shiftParam)     shiftValue     = shiftParam->load();
        if (feedbackParam)  feedbackValue  = juce::jmin(feedbackParam->load(), kMaxFeedback);
        if (mixParam)       mixValue       = mixParam->load();
    }

    // Slew = 1 - exp(-1 / (sr * (0.1 + rate)))  spec sec 4A
    void updateSlewFromRate()
    {
        if (sampleRate > 0.0)
            slewRate = 1.0f - std::exp(
                -1.0f / static_cast<float>(sampleRate * (0.1 + rateValue)));
    }

    static constexpr int   kNumAllPassStages = 4;
    static constexpr float kMaxFeedback      = 0.95f;

    std::atomic<float>* depthParam     = nullptr;
    std::atomic<float>* rateParam      = nullptr;
    std::atomic<float>* diffusionParam = nullptr;
    std::atomic<float>* shiftParam     = nullptr;
    std::atomic<float>* feedbackParam  = nullptr;
    std::atomic<float>* mixParam       = nullptr;

    float depthValue     = 50.0f;
    float rateValue      = 0.5f;
    float diffusionValue = 0.6f;
    float shiftValue     = 5.0f;
    float feedbackValue  = 0.4f;
    float mixValue       = 0.5f;

    // Lagrange3rd: avoids HF damping and zipper artifacts during delay modulation
    juce::dsp::DelayLine<float,
        juce::dsp::DelayLineInterpolationTypes::Lagrange3rd> delayLine { 4800 };

    juce::dsp::Oscillator<float> freqShiftOsc;

    juce::SmoothedValue<float> smoothDiffusion;
    juce::SmoothedValue<float> smoothFeedback;
    juce::SmoothedValue<float> smoothMix;

    // Independent RNGs for L and R channels (stereo decorrelation)
    juce::Random randomL;
    juce::Random randomR;

    float rwTarget [2] = { 0.0f, 0.0f };
    float rwCurrent[2] = { 0.0f, 0.0f };
    float slewRate = 0.001f;

    std::array<float, kNumAllPassStages> apX[2] {};
    std::array<float, kNumAllPassStages> apY[2] {};

    float fbLast[2]  = { 0.0f, 0.0f };
    float lpState[2] = { 0.0f, 0.0f };
    float lpPole     = 0.5f;

    double sampleRate       = 44100.0;
    int    numChannels      = 2;
    float  baseDelaySamples = 882.0f;
    float  minDelaySamples  = 441.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WarpEffect)
};

} // namespace VirtualLoopStationEffects
