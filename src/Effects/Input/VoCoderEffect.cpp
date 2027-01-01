#include "VoCoderEffect.h"

#include <algorithm>
#include <cmath>

namespace VirtualLoopStationEffects {

namespace {
constexpr float kMinBandFreq = 80.0f;
constexpr float kMaxBandFreq = 8000.0f;
constexpr float kPreEmphasisFreq = 2000.0f;
constexpr float kPreEmphasisGainDb = 6.0f;
// Empirical per-band makeup gain. Narrow bandpasses attenuate energy; summing
// N of them doesn't recover unity. This keeps loudness roughly constant
// across band counts.
constexpr float kBandMakeupGain = 3.0f;
}  // namespace

VoCoderEffect::VoCoderEffect(juce::AudioProcessorValueTreeState& apvts)
    : BaseEffect(apvts),
      noiseRng(0xC0DEC0DE) {
  for (int i = 0; i < kNumTracks; ++i) {
    trackBufferReady[i] = false;
    trackReadPosition[i] = 0;
  }
}

VoCoderEffect::~VoCoderEffect() = default;

void VoCoderEffect::prepareToPlay(double sampleRateIn, int samplesPerBlock,
                                  int numChannelsIn) {
  sampleRate = sampleRateIn > 0.0 ? sampleRateIn : 44100.0;
  numChannels = juce::jmax(1, numChannelsIn);
  maxBlockSize = juce::jmax(1, samplesPerBlock);

  // Smoothers
  smoothedMix.reset(sampleRate, 0.025);       // 25 ms
  smoothedFormant.reset(sampleRate, 0.050);   // 50 ms
  smoothedMix.setCurrentAndTargetValue(mixValue);
  smoothedFormant.setCurrentAndTargetValue(formantValue);

  // Allocate filter/envelope arrays for max band count (we only use the first
  // currentBands at a time). This avoids reallocation when Bands changes.
  // Note: cannot use .assign(n, value) because inner vectors hold unique_ptr
  // (non-copyable); we size the outer vector and fill channels below.
  modulatorFilters.clear();
  carrierFilters.clear();
  envelopeFollowers.clear();
  modulatorFilters.resize(static_cast<size_t>(numChannels));
  carrierFilters.resize(static_cast<size_t>(numChannels));
  envelopeFollowers.resize(static_cast<size_t>(numChannels));
  preEmphasis.clear();

  juce::dsp::ProcessSpec envSpec;
  envSpec.sampleRate = sampleRate;
  envSpec.maximumBlockSize = static_cast<juce::uint32>(maxBlockSize);
  envSpec.numChannels = 1;

  for (int ch = 0; ch < numChannels; ++ch) {
    auto& modCh = modulatorFilters[static_cast<size_t>(ch)];
    auto& carCh = carrierFilters[static_cast<size_t>(ch)];
    auto& envCh = envelopeFollowers[static_cast<size_t>(ch)];
    modCh.reserve(kMaxBands);
    carCh.reserve(kMaxBands);
    envCh.reserve(kMaxBands);
    for (int b = 0; b < kMaxBands; ++b) {
      modCh.push_back(std::make_unique<juce::dsp::IIR::Filter<float>>());
      carCh.push_back(std::make_unique<juce::dsp::IIR::Filter<float>>());
      auto env = std::make_unique<juce::dsp::BallisticsFilter<float>>();
      env->prepare(envSpec);
      env->setLevelCalculationType(
          juce::dsp::BallisticsFilterLevelCalculationType::peak);
      envCh.push_back(std::move(env));
    }
    preEmphasis.push_back(std::make_unique<juce::dsp::IIR::Filter<float>>());
  }

  // Pre-allocate work buffers sized to max block.
  dryBuffer.setSize(numChannels, maxBlockSize, false, false, true);
  carrierWorkBuffer.setSize(numChannels, maxBlockSize, false, false, true);
  dryBuffer.clear();
  carrierWorkBuffer.clear();

  // Track buffer pointers — reset to null; set fresh each block.
  for (auto& p : trackBufferPtrs) p = nullptr;
  for (int i = 0; i < kNumTracks; ++i) {
    trackBufferReady[i] = false;
    trackReadPosition[i] = 0;
    carrierViews[static_cast<size_t>(i)] = {};
    hasCarrierView[static_cast<size_t>(i)] = false;
  }
  ownerTrackIndex = -1;
  carrierStoppedFlag.store(true, std::memory_order_relaxed);

  currentBands = juce::jlimit(kMinBands, kMaxBands, bandsValue);
  currentFormant = formantValue;
  rebuildFilterCoefficients();
  updateEnvelopeTimes();
  reset();
}

void VoCoderEffect::reset() {
  for (auto& channelFilters : modulatorFilters)
    for (auto& f : channelFilters)
      if (f) f->reset();
  for (auto& channelFilters : carrierFilters)
    for (auto& f : channelFilters)
      if (f) f->reset();
  for (auto& channelEnvs : envelopeFollowers)
    for (auto& e : channelEnvs)
      if (e) e->reset();
  for (auto& f : preEmphasis)
    if (f) f->reset();

  dryBuffer.clear();
  carrierWorkBuffer.clear();

  smoothedMix.setCurrentAndTargetValue(mixValue);
  smoothedFormant.setCurrentAndTargetValue(formantValue);
}

void VoCoderEffect::process(juce::AudioBuffer<float>& audio,
                            const VirtualLooper::ProcessContext& ctx) {
  ownerTrackIndex = ctx.trackIndex;
  for (int i = 0; i < kNumTracks; ++i) {
    const auto idx = static_cast<size_t>(i);
    if (ctx.carriers[idx].buffer != nullptr &&
        ctx.carriers[idx].loopLengthInSamples > 0) {
      carrierViews[idx] = ctx.carriers[idx];
      hasCarrierView[idx] = true;
    } else {
      carrierViews[idx] = {};
      hasCarrierView[idx] = false;
    }
  }
  processBlock(audio);
}

void VoCoderEffect::processBlock(juce::AudioBuffer<float>& buffer) {
  juce::ScopedNoDenormals noDenormals;
  int numSamples = buffer.getNumSamples();
  int numCh = buffer.getNumChannels();
  if (numSamples <= 0 || numCh <= 0) return;

  // Never allocate inside the audio callback: clamp to pre-allocated work
  // buffer capacity if a host ever sends an unexpectedly large block.
  if (dryBuffer.getNumSamples() <= 0 || dryBuffer.getNumChannels() <= 0) return;
  numSamples = juce::jmin(numSamples, dryBuffer.getNumSamples(),
                          carrierWorkBuffer.getNumSamples());
  numCh = juce::jmin(numCh, dryBuffer.getNumChannels(),
                     carrierWorkBuffer.getNumChannels());

  // --- 1. Capture dry copy of input (modulator) ---
  for (int ch = 0; ch < numCh; ++ch)
    dryBuffer.copyFrom(ch, 0, buffer, ch, 0, numSamples);

  // --- 2. Rebuild filter coefficients if band count or formant changed ---
  const int targetBands = juce::jlimit(kMinBands, kMaxBands, bandsValue);
  smoothedFormant.setTargetValue(formantValue);
  smoothedMix.setTargetValue(mixValue);

  const float formantTarget = smoothedFormant.getCurrentValue();
  const bool bandsChanged = (targetBands != currentBands);
  const bool formantChanged =
      std::abs(formantTarget - currentFormant) > 1.0e-3f;
  if (bandsChanged || formantChanged) {
    currentBands = targetBands;
    currentFormant = formantTarget;
    rebuildFilterCoefficients();
  }

  const int bandsInUse = currentBands;

  // --- 3. Fetch carrier signal from the selected track buffer ---
  const int carrierIdx = juce::jlimit(0, kNumTracks - 1, carrierTrackValue);
  carrierWorkBuffer.clear(0, numSamples);
  bool carrierHasAudio = false;
  bool carrierStopped = true;

  // Disallow a track from using itself as its own carrier (H14).
  const bool isSelfCarrier = (ownerTrackIndex >= 0 && carrierIdx == ownerTrackIndex);

  if (!isSelfCarrier && hasCarrierView[static_cast<size_t>(carrierIdx)]) {
    const auto& view = carrierViews[static_cast<size_t>(carrierIdx)];
    if (view.isPlaying && view.buffer != nullptr && view.loopLengthInSamples > 0) {
      const auto& src = *view.buffer;
      const int loopLen = juce::jmin(view.loopLengthInSamples, src.getNumSamples());
      const int srcChans = src.getNumChannels();
      if (loopLen > 0 && srcChans > 0) {
        int startPos = view.playPosition % loopLen;
        if (startPos < 0) startPos += loopLen;
        for (int ch = 0; ch < numCh; ++ch) {
          const int srcCh = juce::jmin(ch, srcChans - 1);
          const float* srcData = src.getReadPointer(srcCh);
          float* dst = carrierWorkBuffer.getWritePointer(ch);
          int pos = startPos;
          for (int i = 0; i < numSamples; ++i) {
            dst[i] = srcData[pos];
            if (++pos >= loopLen) pos = 0;
          }
        }
        carrierStopped = false;
        carrierHasAudio =
            carrierWorkBuffer.getMagnitude(0, numSamples) > 1.0e-5f;
      }
    }
  } else if (!isSelfCarrier && trackBufferReady[carrierIdx] &&
             trackBufferPtrs[static_cast<size_t>(carrierIdx)] != nullptr) {
    // Legacy fallback when callers only supply setTrackAudioBuffer() without
    // CarrierView.
    const auto& src = *trackBufferPtrs[static_cast<size_t>(carrierIdx)];
    const int srcSamples = src.getNumSamples();
    const int srcChans = src.getNumChannels();
    if (srcSamples > 0 && srcChans > 0) {
      int& readPos = trackReadPosition[carrierIdx];
      if (readPos >= srcSamples) readPos = 0;
      for (int ch = 0; ch < numCh; ++ch) {
        const int srcCh = juce::jmin(ch, srcChans - 1);
        const float* srcData = src.getReadPointer(srcCh);
        float* dst = carrierWorkBuffer.getWritePointer(ch);
        int pos = readPos;
        for (int i = 0; i < numSamples; ++i) {
          dst[i] = srcData[pos];
          if (++pos >= srcSamples) pos = 0;
        }
      }
      readPos = (readPos + numSamples) % srcSamples;
      carrierStopped = false;
      carrierHasAudio =
          carrierWorkBuffer.getMagnitude(0, numSamples) > 1.0e-5f;
    }
  }

  carrierStoppedFlag.store(carrierStopped, std::memory_order_relaxed);

  // --- 4. If no carrier available, pass dry through (with smoothed mix ramp
  // so we don't hear a discontinuity if the carrier comes back). When there
  // is no carrier, wet == 0, so the output is just dry * dryGain; we still
  // advance the mix smoother to keep it in sync.
  if (!carrierHasAudio) {
    for (int i = 0; i < numSamples; ++i) {
      const float mixNow = juce::jlimit(0.0f, 1.0f, smoothedMix.getNextValue());
      const float dryGain = std::sqrt(1.0f - mixNow);
      for (int ch = 0; ch < numCh; ++ch) {
        const float dry = dryBuffer.getSample(ch, i);
        // Important: pass dry straight through (no attenuation) so the user
        // keeps hearing their mic when the chosen carrier track is empty.
        (void)dryGain;
        buffer.setSample(ch, i, dry);
      }
    }
    return;
  }

  // --- 5. Per-sample vocoder processing ---
  // Single pass: for each sample, run modulator & carrier through the per-band
  // filter banks, gate carrier bands with the modulator envelopes, sum, limit,
  // and mix with dry using an equal-power crossfade (smoothed).
  const float noiseAmpScale = 0.05f;  // mild sibilance injection

  for (int i = 0; i < numSamples; ++i) {
    const float mixNow = juce::jlimit(0.0f, 1.0f, smoothedMix.getNextValue());
    const float dryGain = std::sqrt(1.0f - mixNow);
    const float wetGain = std::sqrt(mixNow);

    for (int ch = 0; ch < numCh; ++ch) {
      if (static_cast<size_t>(ch) >= modulatorFilters.size()) continue;
      auto& modBank = modulatorFilters[static_cast<size_t>(ch)];
      auto& carBank = carrierFilters[static_cast<size_t>(ch)];
      auto& envBank = envelopeFollowers[static_cast<size_t>(ch)];
      auto& preEmph = preEmphasis[static_cast<size_t>(ch)];

      const float dry = dryBuffer.getSample(ch, i);
      const float modSample = preEmph ? preEmph->processSample(dry) : dry;
      const float carSample =
          carrierWorkBuffer.getSample(ch, i) +
          (noiseRng.nextFloat() * 2.0f - 1.0f) * noiseAmpScale *
              std::abs(modSample);

      float wet = 0.0f;
      for (int b = 0; b < bandsInUse; ++b) {
        const float modBand =
            modBank[static_cast<size_t>(b)]->processSample(modSample);
        const float env = envBank[static_cast<size_t>(b)]->processSample(
            0, std::abs(modBand));
        const float carBand =
            carBank[static_cast<size_t>(b)]->processSample(carSample);
        wet += carBand * env;
      }
      wet = softLimit(wet * kBandMakeupGain);

      buffer.setSample(ch, i, dry * dryGain + wet * wetGain);
    }
  }
}

void VoCoderEffect::setCarrierView(int trackIndex,
                                   const VirtualLooper::CarrierView& view) {
  if (trackIndex < 0 || trackIndex >= kNumTracks) return;
  const auto idx = static_cast<size_t>(trackIndex);
  carrierViews[idx] = view;
  hasCarrierView[idx] = (view.buffer != nullptr && view.loopLengthInSamples > 0);
}

void VoCoderEffect::setTrackAudioBuffer(
    int trackIndex, const juce::AudioBuffer<float>& trackBuffer) {
  if (trackIndex < 0 || trackIndex >= kNumTracks) return;
  const int n = trackBuffer.getNumSamples();
  const int c = trackBuffer.getNumChannels();
  if (n <= 0 || c <= 0) {
    trackBufferPtrs[static_cast<size_t>(trackIndex)] = nullptr;
    trackBufferReady[trackIndex] = false;
    return;
  }
  trackBufferPtrs[static_cast<size_t>(trackIndex)] = &trackBuffer;
  trackBufferReady[trackIndex] = true;
  // Clamp read position in case source shrank.
  if (trackReadPosition[trackIndex] >= n) trackReadPosition[trackIndex] = 0;
}

void VoCoderEffect::parameterChanged(const juce::String& parameterID,
                                     float newValue) {
  if (parameterID == "VoCoderCarrierTrack") {
    carrierTrackValue = juce::jlimit(0, kNumTracks - 1,
                                     static_cast<int>(std::round(newValue)));
  } else if (parameterID == "VoCoderBands") {
    bandsValue = juce::jlimit(kMinBands, kMaxBands,
                              static_cast<int>(std::round(newValue)));
  } else if (parameterID == "VoCoderFormant") {
    formantValue = juce::jlimit(0.5f, 2.0f, newValue);
    smoothedFormant.setTargetValue(formantValue);
  } else if (parameterID == "VoCoderAttack") {
    attackMsValue = juce::jlimit(1.0f, 100.0f, newValue);
    updateEnvelopeTimes();
  } else if (parameterID == "VoCoderRelease") {
    releaseMsValue = juce::jlimit(5.0f, 500.0f, newValue);
    updateEnvelopeTimes();
  } else if (parameterID == "VoCoderMix") {
    mixValue = juce::jlimit(0.0f, 1.0f, newValue);
    smoothedMix.setTargetValue(mixValue);
  }
}

void VoCoderEffect::updateLocalValuesFromAPVTS() {
  if (parameterBank == nullptr) return;
  carrierTrackValue = juce::jlimit(0, kNumTracks - 1, getBankParamInt(CarrierTrack));
  bandsValue = juce::jlimit(kMinBands, kMaxBands, getBankParamInt(Bands));
  formantValue = juce::jlimit(0.5f, 2.0f, getBankParam(Formant));
  attackMsValue = juce::jlimit(1.0f, 100.0f, getBankParam(Attack));
  releaseMsValue = juce::jlimit(5.0f, 500.0f, getBankParam(Release));
  mixValue = juce::jlimit(0.0f, 100.0f, getBankParam(Mix)) * 0.01f;
}

void VoCoderEffect::rebuildFilterCoefficients() {
  if (sampleRate <= 0.0) return;
  const int N = juce::jlimit(kMinBands, kMaxBands, currentBands);
  const float fMin = kMinBandFreq;
  const float fMax = kMaxBandFreq;
  // Bandwidth in octaves per band: spans log2(fMax/fMin) across N bands.
  const float totalOctaves = std::log2(fMax / fMin);
  const float bwOctaves = juce::jmax(0.1f, totalOctaves / static_cast<float>(N));
  // Q = sqrt(2) / bandwidth_in_octaves   (approximation from KB).
  const float q = juce::jlimit(0.707f, 20.0f,
                               juce::MathConstants<float>::sqrt2 / bwOctaves);

  const float formant = juce::jlimit(0.5f, 2.0f, currentFormant);

  for (int ch = 0; ch < numChannels; ++ch) {
    // Pre-emphasis high-shelf (+6dB @ 2 kHz).
    const float preGainLin = std::pow(10.0f, kPreEmphasisGainDb / 20.0f);
    if (static_cast<size_t>(ch) < preEmphasis.size() && preEmphasis[ch]) {
      auto preCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf(
          sampleRate, kPreEmphasisFreq, 0.707f, preGainLin);
      preEmphasis[ch]->coefficients = preCoeffs;
    }

    auto& modBank = modulatorFilters[static_cast<size_t>(ch)];
    auto& carBank = carrierFilters[static_cast<size_t>(ch)];

    for (int b = 0; b < N; ++b) {
      const float ratio = (N == 1) ? 0.5f
                                   : static_cast<float>(b) /
                                         static_cast<float>(N - 1);
      float freq = fMin * std::pow(fMax / fMin, ratio) * formant;
      // Keep safely inside Nyquist.
      freq = juce::jlimit(20.0f, static_cast<float>(sampleRate) * 0.45f, freq);

      auto coeffs = juce::dsp::IIR::Coefficients<float>::makeBandPass(
          sampleRate, freq, q);
      if (modBank[static_cast<size_t>(b)])
        modBank[static_cast<size_t>(b)]->coefficients = coeffs;
      if (carBank[static_cast<size_t>(b)])
        carBank[static_cast<size_t>(b)]->coefficients = coeffs;
    }
  }
}

void VoCoderEffect::updateEnvelopeTimes() {
  for (auto& channelEnvs : envelopeFollowers) {
    for (auto& env : channelEnvs) {
      if (env) {
        env->setAttackTime(attackMsValue);
        env->setReleaseTime(releaseMsValue);
      }
    }
  }
}

float VoCoderEffect::softLimit(float x) noexcept {
  // Simple, cheap soft clipper; bounded within ~[-1.1, 1.1].
  constexpr float threshold = 0.95f;
  if (x > threshold)
    return threshold + std::tanh((x - threshold) * 2.0f) * (1.0f - threshold);
  if (x < -threshold)
    return -threshold + std::tanh((x + threshold) * 2.0f) * (1.0f - threshold);
  return x;
}

void VoCoderEffect::setParameterValue(int paramIndex, float value) {
  if (parameterBank != nullptr)
    parameterBank->set(boundEffectId, static_cast<size_t>(paramIndex), value);

  switch (paramIndex) {
    case CarrierTrack: {
      carrierTrackValue = juce::jlimit(0, kNumTracks - 1, juce::roundToInt(value));
      break;
    }
    case Bands: {
      bandsValue = juce::jlimit(kMinBands, kMaxBands, juce::roundToInt(value));
      break;
    }
    case Formant: {
      formantValue = juce::jlimit(0.5f, 2.0f, value);
      smoothedFormant.setTargetValue(formantValue);
      break;
    }
    case Attack: {
      attackMsValue = juce::jlimit(1.0f, 100.0f, value);
      updateEnvelopeTimes();
      break;
    }
    case Release: {
      releaseMsValue = juce::jlimit(5.0f, 500.0f, value);
      updateEnvelopeTimes();
      break;
    }
    case Mix: {
      // effects.json VoCoder_Mix is 0..100 %
      mixValue = juce::jlimit(0.0f, 100.0f, value) * 0.01f;
      smoothedMix.setTargetValue(mixValue);
      break;
    }
    default:
      break;
  }
}

float VoCoderEffect::getParameterValue(int paramIndex) const {
  if (parameterBank != nullptr)
    return parameterBank->get(boundEffectId, static_cast<size_t>(paramIndex));

  switch (paramIndex) {
    case CarrierTrack: return static_cast<float>(carrierTrackValue);
    case Bands: return static_cast<float>(bandsValue);
    case Formant: return formantValue;
    case Attack: return attackMsValue;
    case Release: return releaseMsValue;
    case Mix: return mixValue * 100.0f;
    default: return 0.0f;
  }
}

}  // namespace VirtualLoopStationEffects

