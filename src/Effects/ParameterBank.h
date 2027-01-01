/*
  ==============================================================================

    ParameterBank.h
    VirtualLooper - Lock-free per-processor effect parameter storage

    Each EffectsProcessor owns its own ParameterBank, eliminating shared APVTS
    cross-track interference (H9). All values are stored in real units.

  ==============================================================================
*/

#pragma once

#include <array>
#include <atomic>

#include "EffectRegistry.h"

namespace VirtualLooper {

class ParameterBank {
 public:
  ParameterBank() {
    for (auto& eff : values_) {
      for (auto& v : eff) v.store(0.0f, std::memory_order_relaxed);
    }
  }

  // Apply defaults from the validated EffectSpecRegistry.
  void applyDefaults(const EffectSpecRegistry& registry =
                         EffectSpecRegistry::instance()) noexcept {
    for (size_t e = 0; e < kNumEffects; ++e) {
      const auto& spec = registry.getEffectSpec(static_cast<EffectId>(e));
      for (size_t p = 0; p < kMaxEffectParams; ++p) {
        const float def = (p < spec.params.size()) ? spec.params[p].defaultValue
                                                   : 0.0f;
        values_[e][p].store(def, std::memory_order_relaxed);
      }
    }
  }

  // Set real value (clamped to ParamSpec bounds when spec exists).
  void set(size_t effectIdx, size_t paramIdx, float realValue) noexcept {
    if (effectIdx >= kNumEffects || paramIdx >= kMaxEffectParams) return;
    if (const auto* spec =
            EffectSpecRegistry::instance().getParamSpec(effectIdx, paramIdx)) {
      realValue = spec->clampReal(realValue);
    }
    values_[effectIdx][paramIdx].store(realValue, std::memory_order_relaxed);
  }

  void set(EffectId id, size_t paramIdx, float realValue) noexcept {
    set(static_cast<size_t>(id), paramIdx, realValue);
  }

  // Read real value (lock-free, safe from any thread).
  float get(size_t effectIdx, size_t paramIdx) const noexcept {
    if (effectIdx >= kNumEffects || paramIdx >= kMaxEffectParams) return 0.0f;
    return values_[effectIdx][paramIdx].load(std::memory_order_relaxed);
  }

  float get(EffectId id, size_t paramIdx) const noexcept {
    return get(static_cast<size_t>(id), paramIdx);
  }

  int getInt(EffectId id, size_t paramIdx) const noexcept {
    return juce::roundToInt(get(id, paramIdx));
  }

  bool getBool(EffectId id, size_t paramIdx) const noexcept {
    return get(id, paramIdx) >= 0.5f;
  }

 private:
  std::array<std::array<std::atomic<float>, kMaxEffectParams>, kNumEffects>
      values_{};
};

}  // namespace VirtualLooper
