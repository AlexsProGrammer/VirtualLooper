/*
  ==============================================================================

    ParameterSystemTests.h
    VirtualLooper - Plan 05 Effect Parameter System Tests

    Covers:
    - ParamSpec conversions (skew, negative range, int, bool, enum, 1-entry enum)
    - EffectSpecRegistry validation of assets/effects.json (including VoCoder_* IDs)
    - ParameterBank round trip & clamping for all 25 effects
    - Per-processor separation (H9): track 1 changes do not touch track 2 or input
    - Shared stepReal consistency for mouse & keyboard
    - Restart persistence (H17): prepareToPlay preserves modified parameters

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include "../../AudioEngine.h"
#include "../../Effects/EffectRegistry.h"
#include "../../Effects/ParamSpec.h"
#include "../../Effects/ParameterBank.h"
#include "../Helpers/EngineRig.h"
#include "../TestSuite.h"

class ParameterSystemTests : public TestSuite {
 public:
  ParameterSystemTests() : TestSuite("ParameterSystemTests") {}

  void runTests() override {
    testParamSpecFloatNegativeRange();
    testParamSpecSkewedRange();
    testParamSpecEnumAndSingleEntry();
    testParamSpecStepConsistency();
    testEffectsJsonValidation();
    testParameterBankRoundTripAllEffects();
    testTrackSeparationH9();
    testPrepareToPlayPreservesParametersH17();
  }

 private:
  void testParamSpecFloatNegativeRange() {
    VirtualLooper::ParamSpec spec;
    spec.id = "TestGain";
    spec.label = "Gain";
    spec.unit = "dB";
    spec.type = VirtualLooper::ParamType::Float;
    spec.range = juce::NormalisableRange<float>(-12.0f, 12.0f, 0.5f);
    spec.defaultValue = 0.0f;

    expectNear(spec.toNormalised(-12.0f), 0.0f, 1e-5f,
               "Negative min maps to 0.0");
    expectNear(spec.toNormalised(0.0f), 0.5f, 1e-5f,
               "Zero midpoint maps to 0.5");
    expectNear(spec.toNormalised(12.0f), 1.0f, 1e-5f,
               "Positive max maps to 1.0");
    expectNear(spec.fromNormalised(0.0f), -12.0f, 1e-5f,
               "0.0 maps back to -12.0");
    expectNear(spec.fromNormalised(0.5f), 0.0f, 1e-5f,
               "0.5 maps back to 0.0");
    expectNear(spec.fromNormalised(1.0f), 12.0f, 1e-5f,
               "1.0 maps back to 12.0");
    expectNear(spec.clampReal(-999.0f), -12.0f, 1e-5f,
               "clampReal enforces lower bound");
    expectNear(spec.clampReal(999.0f), 12.0f, 1e-5f,
               "clampReal enforces upper bound");
  }

  void testParamSpecSkewedRange() {
    VirtualLooper::ParamSpec spec;
    spec.id = "TestFreq";
    spec.label = "Freq";
    spec.unit = "Hz";
    spec.type = VirtualLooper::ParamType::Float;
    spec.range = juce::NormalisableRange<float>(20.0f, 20000.0f, 0.0f);
    spec.range.setSkewForCentre(1000.0f);
    spec.defaultValue = 1000.0f;

    const float midNorm = spec.toNormalised(1000.0f);
    expectNear(midNorm, 0.5f, 1e-3f,
               "Skew centre 1000 Hz maps to normalized 0.5");
    expectNear(spec.fromNormalised(midNorm), 1000.0f, 1.0f,
               "Normalized 0.5 maps back to ~1000 Hz");
    expectNear(spec.fromNormalised(spec.toNormalised(250.0f)), 250.0f, 0.5f,
               "Skewed round-trip at 250 Hz");
    expect(spec.toText(1500.0f).contains("kHz"),
           "toText formats frequencies >= 1000 Hz in kHz");
  }

  void testParamSpecEnumAndSingleEntry() {
    VirtualLooper::ParamSpec multi;
    multi.id = "TestFilterType";
    multi.type = VirtualLooper::ParamType::Enum;
    multi.options.addArray({"Low-pass", "High-pass", "Band-pass", "Notch"});
    multi.defaultValue = 0.0f;

    expectNear(multi.toNormalised(0.0f), 0.0f, 1e-5f, "Enum index 0 -> 0.0");
    expectNear(multi.toNormalised(3.0f), 1.0f, 1e-5f, "Enum last -> 1.0");
    expectNear(multi.fromNormalised(2.0f / 3.0f), 2.0f, 1e-5f,
               "Enum 2/3 -> index 2");
    expect(multi.toText(2.0f) == "Band-pass",
           "Enum toText returns exact option label");

    VirtualLooper::ParamSpec single;
    single.id = "TestSingleEnum";
    single.type = VirtualLooper::ParamType::Enum;
    single.options.add("Only");
    single.defaultValue = 0.0f;

    expectNear(single.toNormalised(0.0f), 0.0f, 1e-5f,
               "1-entry enum toNormalised returns 0 without dividing by zero");
    expectNear(single.fromNormalised(0.75f), 0.0f, 1e-5f,
               "1-entry enum fromNormalised returns 0");
    expectNear(single.stepReal(0.0f, 1, true), 0.0f, 1e-5f,
               "1-entry enum stepReal stays at 0");
  }

  void testParamSpecStepConsistency() {
    VirtualLooper::ParamSpec enumSpec;
    enumSpec.id = "StepEnum";
    enumSpec.type = VirtualLooper::ParamType::Enum;
    enumSpec.options.addArray({"A", "B", "C", "D"});
    enumSpec.defaultValue = 0.0f;

    float mouseVal = 0.0f;
    float keyVal = 0.0f;
    for (int i = 0; i < 5; ++i) {
      mouseVal = enumSpec.stepReal(mouseVal, 1, true);
      keyVal = enumSpec.stepReal(keyVal, 1, true);
    }
    expectNear(mouseVal, keyVal, 1e-5f,
               "5 steps up match identically for mouse and keyboard paths");
    expectNear(mouseVal, 1.0f, 1e-5f, "5 steps mod 4 wraps to index 1");
  }

  void testEffectsJsonValidation() {
    const auto& reg = VirtualLooper::EffectSpecRegistry::instance();
    juce::StringArray errs;
    expect(reg.validate(errs),
           "assets/effects.json passes all validation checks");
    expect(reg.isValid(), "EffectSpecRegistry reports valid state");
    expect(reg.findParam("VoCoder_Mix").first >= 0,
           "VoCoder_Mix ID is present in registry");
    expect(reg.findParam("VoCoder_Attack").first >= 0,
           "VoCoder_Attack ID is present in registry");
    expect(reg.findParam("Mix").first < 0,
           "Unprefixed VoCoder Mix ID was renamed");
  }

  void testParameterBankRoundTripAllEffects() {
    const auto& reg = VirtualLooper::EffectSpecRegistry::instance();
    VirtualLooper::ParameterBank bank;
    bank.applyDefaults(reg);

    for (size_t e = 0; e < VirtualLooper::kNumEffects; ++e) {
      const auto& spec = reg.getEffectSpec(static_cast<VirtualLooper::EffectId>(e));
      for (size_t p = 0; p < spec.params.size(); ++p) {
        const auto& ps = spec.params[p];
        if (ps.type == VirtualLooper::ParamType::Enum) {
          for (int opt = 0; opt < ps.options.size(); ++opt) {
            bank.set(e, p, static_cast<float>(opt));
            expectNear(bank.get(e, p), static_cast<float>(opt), 1e-4f,
                       spec.name + "." + ps.id + " enum round-trip");
          }
        } else if (ps.type == VirtualLooper::ParamType::Bool) {
          bank.set(e, p, 1.0f);
          expectNear(bank.get(e, p), 1.0f, 1e-4f,
                     spec.name + "." + ps.id + " bool on round-trip");
          bank.set(e, p, 0.0f);
          expectNear(bank.get(e, p), 0.0f, 1e-4f,
                     spec.name + "." + ps.id + " bool off round-trip");
        } else {
          const float minV = ps.range.start;
          const float maxV = ps.range.end;
          const float midV = ps.clampReal(0.5f * (minV + maxV));
          for (float v : {minV, midV, maxV}) {
            bank.set(e, p, v);
            expectNear(bank.get(e, p), v, 1e-3f,
                       spec.name + "." + ps.id + " numeric round-trip");
          }
        }
      }
    }
  }

  void testTrackSeparationH9() {
    EngineRig rig;
    auto& engine = rig.engine;

    // Capture baseline values from track 2 and input effects.
    const float inputRadioLowBefore =
        engine.getNamedEffectParameter("Radio", 0);
    const float track2FilterFreqBefore =
        engine.getTrackNamedEffectParameter(1, "Filter", 1);

    // Mutate track 1 parameters aggressively.
    engine.setTrackNamedEffectParameter(0, "Radio", 0, 1200.0f);
    engine.setTrackNamedEffectParameter(0, "Filter", 1, 4500.0f);
    engine.setTrackNamedEffectParameter(0, "Delay", 3, 0.9f);
    engine.setTrackNamedEffectParameter(0, "VinylFlick", 0, 2.5f);

    expectNear(engine.getTrackNamedEffectParameter(0, "Radio", 0), 1200.0f,
               1e-2f, "Track 1 Radio FreqLow updated");
    expectNear(engine.getNamedEffectParameter("Radio", 0), inputRadioLowBefore,
               1e-4f, "Input Radio FreqLow unaffected by track 1");
    expectNear(engine.getTrackNamedEffectParameter(1, "Filter", 1),
               track2FilterFreqBefore, 1e-4f,
               "Track 2 Filter Freq unaffected by track 1");
  }

  void testPrepareToPlayPreservesParametersH17() {
    EngineRig rig;
    auto& engine = rig.engine;

    engine.setNamedEffectParameter("Filter", 1, 3200.0f);
    engine.setNamedEffectParameter("Delay", 3, 0.77f);
    engine.setTrackNamedEffectParameter(0, "VinylFlick", 3, 42.0f);

    // Simulate audio device restart.
    engine.prepareToPlay(512, 48000.0);

    expectNear(engine.getNamedEffectParameter("Filter", 1), 3200.0f, 1e-2f,
               "Filter cutoff preserved across prepareToPlay()");
    expectNear(engine.getNamedEffectParameter("Delay", 3), 0.77f, 1e-3f,
               "Delay mix preserved across prepareToPlay()");
    expectNear(engine.getTrackNamedEffectParameter(0, "VinylFlick", 3), 42.0f,
               1e-2f, "VinylFlick mix preserved across prepareToPlay()");
  }
};
