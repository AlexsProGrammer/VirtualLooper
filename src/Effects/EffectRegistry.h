/*
  ==============================================================================

    EffectRegistry.h
    VirtualLooper - Canonical Effect IDs & Specification Registry

    Loads effect and parameter metadata once from assets/effects.json (via
    BinaryData::effects_json) and validates all definitions.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <array>
#include <unordered_map>
#include <utility>
#include <vector>

#include "ParamSpec.h"

namespace VirtualLooper {

enum class EffectId : size_t {
  GranDelay = 0,
  LoFi,
  Reverb,
  Filter,
  Dynamics,
  EQ,
  VocalDist,
  Distortion,
  G2B,
  SlowGear,
  Transpose,
  PitchBend,
  Tremolo,
  Slicer,
  Delay,
  PanningDelay,
  Chorus,
  Radio,
  Electric,
  Robot,
  Warp,
  VoCoder,
  BeatRepeat,
  BeatShift,
  VinylFlick,
  Count
};

static constexpr size_t kNumEffects = static_cast<size_t>(EffectId::Count);
static constexpr size_t kMaxEffectParams = 10;

struct EffectSpec {
  EffectId id = EffectId::GranDelay;
  juce::String name;
  juce::String description;
  bool isTrackEffect = false;
  std::vector<ParamSpec> params;

  int getMainParamIndex() const noexcept {
    for (size_t i = 0; i < params.size(); ++i) {
      if (params[i].isMain) return static_cast<int>(i);
    }
    return params.empty() ? -1 : 0;
  }
};

class EffectSpecRegistry {
 public:
  static const std::array<const char*, kNumEffects>& getEffectNameTable() {
    static const std::array<const char*, kNumEffects> kNames = {
        "GranDelay",    "LoFi",      "Reverb",     "Filter",   "Dynamics",
        "EQ",           "VocalDist", "Distortion", "G2B",      "SlowGear",
        "Transpose",    "PitchBend", "Tremolo",    "Slicer",   "Delay",
        "PanningDelay", "Chorus",    "Radio",      "Electric", "Robot",
        "Warp",         "VoCoder",   "BeatRepeat", "BeatShift", "VinylFlick"};
    return kNames;
  }

  static int findEffectIndex(const juce::String& effectName) {
    const auto& names = getEffectNameTable();
    for (size_t i = 0; i < names.size(); ++i) {
      if (effectName == names[i]) return static_cast<int>(i);
    }
    return -1;
  }

  static const char* getEffectName(EffectId id) {
    const size_t idx = static_cast<size_t>(id);
    const auto& names = getEffectNameTable();
    if (idx < names.size()) return names[idx];
    return "";
  }

  static const EffectSpecRegistry& instance() {
    static EffectSpecRegistry reg = loadDefault();
    return reg;
  }

  bool loadFromJsonString(const juce::String& jsonText,
                          juce::StringArray* outErrors = nullptr) {
    specs_ = {};
    paramLookup_.clear();
    loaded_ = false;
    validationErrors_.clear();

    const auto& names = getEffectNameTable();
    for (size_t i = 0; i < kNumEffects; ++i) {
      specs_[i].id = static_cast<EffectId>(i);
      specs_[i].name = names[i];
      specs_[i].isTrackEffect =
          (i >= static_cast<size_t>(EffectId::BeatRepeat));
    }

    juce::var parsed;
    const auto result = juce::JSON::parse(jsonText, parsed);
    if (result.failed() || !parsed.isObject()) {
      validationErrors_.add("Failed to parse effects.json: " +
                            result.getErrorMessage());
      if (outErrors != nullptr) *outErrors = validationErrors_;
      return false;
    }

    auto parseSection = [this](const juce::var& arr, bool isTrack) {
      if (!arr.isArray()) return;
      for (int i = 0; i < arr.size(); ++i) {
        const auto& effVar = arr[i];
        if (!effVar.isObject()) continue;

        const juce::String name = effVar["name"].toString();
        const int idx = findEffectIndex(name);
        if (idx < 0) {
          validationErrors_.add("Unknown effect name in effects.json: " + name);
          continue;
        }

        auto& spec = specs_[static_cast<size_t>(idx)];
        spec.id = static_cast<EffectId>(idx);
        spec.name = name;
        spec.description = effVar["description"].toString();
        spec.isTrackEffect = isTrack;
        spec.params.clear();

        const auto paramsVar = effVar["parameters"];
        if (!paramsVar.isArray()) continue;

        if (paramsVar.size() > static_cast<int>(kMaxEffectParams)) {
          validationErrors_.add("Effect '" + name + "' has " +
                                juce::String(paramsVar.size()) +
                                " parameters (max " +
                                juce::String(kMaxEffectParams) + ")");
        }

        for (int p = 0; p < paramsVar.size(); ++p) {
          const auto& pVar = paramsVar[p];
          if (!pVar.isObject()) continue;
          ParamSpec ps = parseParamSpec(pVar, name, validationErrors_);
          if (ps.id.isNotEmpty()) {
            const auto existing = paramLookup_.find(ps.id.toStdString());
            if (existing != paramLookup_.end()) {
              validationErrors_.add("Duplicate parameter ID '" + ps.id +
                                    "' in effect '" + name + "'");
            } else {
              paramLookup_[ps.id.toStdString()] = {idx, p};
            }
          }
          if (spec.params.size() < kMaxEffectParams) spec.params.push_back(ps);
        }
      }
    };

    if (parsed.hasProperty("input_effects"))
      parseSection(parsed["input_effects"], false);
    if (parsed.hasProperty("track_effects"))
      parseSection(parsed["track_effects"], true);

    validate(validationErrors_);
    loaded_ = validationErrors_.isEmpty();
    if (outErrors != nullptr) *outErrors = validationErrors_;
    return loaded_;
  }

  bool validate(juce::StringArray& errors) const {
    const int initialCount = errors.size();
    for (size_t i = 0; i < kNumEffects; ++i) {
      const auto& spec = specs_[i];
      if (spec.params.empty()) {
        errors.add("Effect '" + spec.name + "' has no parameters defined");
        continue;
      }
      if (spec.params.size() > kMaxEffectParams) {
        errors.add("Effect '" + spec.name + "' exceeds max parameter count");
      }
      for (size_t p = 0; p < spec.params.size(); ++p) {
        const auto& ps = spec.params[p];
        if (ps.id.isEmpty()) {
          errors.add("Effect '" + spec.name + "' param " + juce::String(p) +
                     " has empty ID");
        }
        if (ps.type == ParamType::Enum) {
          if (ps.options.isEmpty()) {
            errors.add("Enum param '" + ps.id + "' has no options");
          } else {
            const int defIdx = juce::roundToInt(ps.defaultValue);
            if (defIdx < 0 || defIdx >= ps.options.size()) {
              errors.add("Enum param '" + ps.id + "' default index " +
                         juce::String(defIdx) + " out of range");
            }
          }
        } else if (ps.type == ParamType::Float || ps.type == ParamType::Int) {
          if (ps.range.end < ps.range.start) {
            errors.add("Numeric param '" + ps.id +
                       "' has invalid range (max < min)");
          } else if (ps.defaultValue < ps.range.start - 1e-4f ||
                     ps.defaultValue > ps.range.end + 1e-4f) {
            errors.add("Numeric param '" + ps.id + "' default " +
                       juce::String(ps.defaultValue) + " outside [" +
                       juce::String(ps.range.start) + ", " +
                       juce::String(ps.range.end) + "]");
          }
        }
      }
    }
    return errors.size() == initialCount;
  }

  const EffectSpec& getEffectSpec(EffectId id) const noexcept {
    const size_t idx = static_cast<size_t>(id);
    return specs_[idx < kNumEffects ? idx : 0];
  }

  const EffectSpec* getEffectSpec(const juce::String& name) const noexcept {
    const int idx = findEffectIndex(name);
    if (idx < 0) return nullptr;
    return &specs_[static_cast<size_t>(idx)];
  }

  const ParamSpec* getParamSpec(size_t effectIdx, size_t paramIdx) const noexcept {
    if (effectIdx >= kNumEffects) return nullptr;
    const auto& params = specs_[effectIdx].params;
    if (paramIdx >= params.size()) return nullptr;
    return &params[paramIdx];
  }

  const ParamSpec* getParamSpec(EffectId id, size_t paramIdx) const noexcept {
    return getParamSpec(static_cast<size_t>(id), paramIdx);
  }

  std::pair<int, int> findParam(const juce::String& paramId) const {
    auto it = paramLookup_.find(paramId.toStdString());
    if (it != paramLookup_.end()) return it->second;
    return {-1, -1};
  }

  const juce::StringArray& getValidationErrors() const noexcept {
    return validationErrors_;
  }

  bool isValid() const noexcept { return loaded_; }

 private:
  static ParamSpec parseParamSpec(const juce::var& pVar,
                                  const juce::String& effectName,
                                  juce::StringArray& errors) {
    ParamSpec ps;
    ps.label = pVar["label"].toString();
    ps.id = pVar["parameterID"].toString();
    ps.unit = pVar["unit"].toString();
    ps.description = pVar["description"].toString();
    ps.isMain = pVar.hasProperty("main") ? static_cast<bool>(pVar["main"])
                                         : false;

    const juce::String typeStr = pVar["type"].toString().toLowerCase();
    if (typeStr == "float")
      ps.type = ParamType::Float;
    else if (typeStr == "int" || typeStr == "integer")
      ps.type = ParamType::Int;
    else if (typeStr == "enum")
      ps.type = ParamType::Enum;
    else if (typeStr == "bool" || typeStr == "boolean")
      ps.type = ParamType::Bool;
    else {
      errors.add("Unknown param type '" + typeStr + "' for " + effectName +
                 "." + ps.id);
      ps.type = ParamType::Float;
    }

    if (pVar.hasProperty("range") && pVar["range"].isObject()) {
      const auto& r = pVar["range"];
      const float minV = static_cast<float>(r["min"]);
      const float maxV = static_cast<float>(r["max"]);
      const float stepV =
          r.hasProperty("step") ? static_cast<float>(r["step"]) : 0.0f;
      const float skewV =
          r.hasProperty("skew") ? static_cast<float>(r["skew"]) : 1.0f;
      if (maxV > minV) {
        ps.range = juce::NormalisableRange<float>(minV, maxV, stepV, skewV);
        if (r.hasProperty("skewCentre")) {
          const float centre = static_cast<float>(r["skewCentre"]);
          if (centre > minV && centre < maxV) ps.range.setSkewForCentre(centre);
        }
      } else {
        ps.range = juce::NormalisableRange<float>(minV, minV, 0.0f, 1.0f);
      }
    } else if (ps.type == ParamType::Bool) {
      ps.range = juce::NormalisableRange<float>(0.0f, 1.0f, 1.0f);
    }

    if (ps.type == ParamType::Enum && pVar.hasProperty("values") &&
        pVar["values"].isArray()) {
      const auto& values = pVar["values"];
      for (int i = 0; i < values.size(); ++i)
        ps.options.add(values[i].toString());
      if (ps.options.size() > 1) {
        ps.range = juce::NormalisableRange<float>(
            0.0f, static_cast<float>(ps.options.size() - 1), 1.0f);
      } else {
        ps.range = juce::NormalisableRange<float>(0.0f, 0.0f, 0.0f);
      }
    }

    if (pVar.hasProperty("default")) {
      if (ps.type == ParamType::Enum) {
        const juce::String defStr = pVar["default"].toString();
        const int idx = ps.options.indexOf(defStr);
        if (idx >= 0) {
          ps.defaultValue = static_cast<float>(idx);
        } else {
          ps.defaultValue = -1.0f;  // Flagged by validate()
          errors.add("Enum param '" + ps.id + "' default '" + defStr +
                     "' not found in values list");
        }
      } else if (ps.type == ParamType::Bool) {
        ps.defaultValue = static_cast<bool>(pVar["default"]) ? 1.0f : 0.0f;
      } else {
        ps.defaultValue = static_cast<float>(pVar["default"]);
      }
    }

    return ps;
  }

  static EffectSpecRegistry loadDefault() {
    EffectSpecRegistry reg;
    juce::StringArray errs;
    if (BinaryData::effects_json != nullptr &&
        BinaryData::effects_jsonSize > 0) {
      const juce::String jsonText = juce::String::fromUTF8(
          BinaryData::effects_json, BinaryData::effects_jsonSize);
      reg.loadFromJsonString(jsonText, &errs);
      for (const auto& err : errs) {
        juce::Logger::writeToLog("EffectSpecRegistry VALIDATION ERROR: " + err);
      }
    }
    return reg;
  }

  std::array<EffectSpec, kNumEffects> specs_{};
  std::unordered_map<std::string, std::pair<int, int>> paramLookup_;
  juce::StringArray validationErrors_;
  bool loaded_ = false;
};

}  // namespace VirtualLooper
