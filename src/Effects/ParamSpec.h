/*
  ==============================================================================

    ParamSpec.h
    VirtualLooper - Effect Parameter Specification

    Single source of truth for effect parameter metadata and conversions.
    Rule: Store real values everywhere. Convert to/from 0..1 only at edges
    (knob positions, MIDI CC).

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <cmath>

namespace VirtualLooper {

enum class ParamType { Float, Int, Enum, Bool };

struct ParamSpec {
  juce::String id;
  juce::String label;
  juce::String unit;
  juce::String description;
  ParamType type = ParamType::Float;
  juce::NormalisableRange<float> range{0.0f, 1.0f, 0.0f};
  float defaultValue = 0.0f;  // Real value (index for Enum, 0/1 for Bool)
  juce::StringArray options;  // Valid labels for Enum
  bool isMain = false;

  float clampReal(float real) const noexcept {
    if (!std::isfinite(real)) return defaultValue;

    switch (type) {
      case ParamType::Enum: {
        const int count = options.size();
        if (count <= 1) return 0.0f;
        const int idx = juce::jlimit(0, count - 1, juce::roundToInt(real));
        return static_cast<float>(idx);
      }
      case ParamType::Bool:
        return (real >= 0.5f) ? 1.0f : 0.0f;
      case ParamType::Int: {
        if (range.end <= range.start) return range.start;
        float clamped = juce::jlimit(range.start, range.end, real);
        if (range.interval > 0.0f) {
          clamped = range.start +
                    std::round((clamped - range.start) / range.interval) *
                        range.interval;
          clamped = juce::jlimit(range.start, range.end, clamped);
        } else {
          clamped = std::round(clamped);
        }
        return clamped;
      }
      case ParamType::Float:
      default: {
        if (range.end <= range.start) return range.start;
        return juce::jlimit(range.start, range.end, real);
      }
    }
  }

  float toNormalised(float real) const noexcept {
    if (!std::isfinite(real)) real = defaultValue;

    switch (type) {
      case ParamType::Enum: {
        const int count = options.size();
        if (count <= 1) return 0.0f;
        const int idx = juce::jlimit(0, count - 1, juce::roundToInt(real));
        return static_cast<float>(idx) / static_cast<float>(count - 1);
      }
      case ParamType::Bool:
        return (real >= 0.5f) ? 1.0f : 0.0f;
      case ParamType::Int:
      case ParamType::Float:
      default: {
        if (range.end <= range.start) return 0.0f;
        const float clamped = juce::jlimit(range.start, range.end, real);
        return juce::jlimit(0.0f, 1.0f, range.convertTo0to1(clamped));
      }
    }
  }

  float fromNormalised(float normalised) const noexcept {
    if (!std::isfinite(normalised)) return defaultValue;
    const float n = juce::jlimit(0.0f, 1.0f, normalised);

    switch (type) {
      case ParamType::Enum: {
        const int count = options.size();
        if (count <= 1) return 0.0f;
        const int idx = juce::jlimit(
            0, count - 1,
            juce::roundToInt(n * static_cast<float>(count - 1)));
        return static_cast<float>(idx);
      }
      case ParamType::Bool:
        return (n >= 0.5f) ? 1.0f : 0.0f;
      case ParamType::Int: {
        if (range.end <= range.start) return range.start;
        return clampReal(range.convertFrom0to1(n));
      }
      case ParamType::Float:
      default: {
        if (range.end <= range.start) return range.start;
        float val = range.convertFrom0to1(n);
        if (range.interval > 0.0f) {
          val = range.start +
                std::round((val - range.start) / range.interval) *
                    range.interval;
        }
        return juce::jlimit(range.start, range.end, val);
      }
    }
  }

  // Shared helper for stepping Enum/Bool/Int/Float by discrete steps so mouse
  // and keyboard produce identical results.
  float stepReal(float currentReal, int delta, bool wrapEnum = true) const noexcept {
    switch (type) {
      case ParamType::Enum: {
        const int count = options.size();
        if (count <= 1) return 0.0f;
        int idx = juce::jlimit(0, count - 1, juce::roundToInt(currentReal));
        if (wrapEnum) {
          idx = ((idx + delta) % count + count) % count;
        } else {
          idx = juce::jlimit(0, count - 1, idx + delta);
        }
        return static_cast<float>(idx);
      }
      case ParamType::Bool: {
        if (delta == 0) return clampReal(currentReal);
        if ((std::abs(delta) % 2) == 1)
          return (currentReal >= 0.5f) ? 0.0f : 1.0f;
        return clampReal(currentReal);
      }
      case ParamType::Int: {
        const float step = (range.interval > 0.0f) ? range.interval : 1.0f;
        return clampReal(currentReal + static_cast<float>(delta) * step);
      }
      case ParamType::Float:
      default: {
        const float span = range.end - range.start;
        const float step =
            (range.interval > 0.0f) ? range.interval : (span * 0.05f);
        return clampReal(currentReal + static_cast<float>(delta) * step);
      }
    }
  }

  juce::String toText(float real) const {
    const float clamped = clampReal(real);
    switch (type) {
      case ParamType::Enum: {
        if (options.isEmpty()) return {};
        const int idx =
            juce::jlimit(0, options.size() - 1, juce::roundToInt(clamped));
        return options[idx];
      }
      case ParamType::Bool:
        return (clamped >= 0.5f) ? "On" : "Off";
      case ParamType::Int: {
        juce::String text(juce::roundToInt(clamped));
        if (unit.isNotEmpty()) text += " " + unit;
        return text;
      }
      case ParamType::Float:
      default: {
        if (unit.equalsIgnoreCase("Hz") && std::abs(clamped) >= 1000.0f) {
          return juce::String(clamped / 1000.0f, 2) + " kHz";
        }
        const int decimals =
            (range.interval > 0.0f && range.interval >= 1.0f) ? 0 : 2;
        juce::String text(clamped, decimals);
        if (unit.isNotEmpty()) text += " " + unit;
        return text;
      }
    }
  }
};

}  // namespace VirtualLooper
