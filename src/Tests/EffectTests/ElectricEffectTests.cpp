#include "ElectricEffectTests.h"

#include "../../Effects/Input/ElectricEffect.h"

namespace VirtualLoopStationEffects {

class MockProcessor : public juce::AudioProcessor {
 public:
  MockProcessor()
      : AudioProcessor(
            BusesProperties()
                .withInput("Input", juce::AudioChannelSet::stereo(), true)
                .withOutput("Output", juce::AudioChannelSet::stereo(), true)) {}
  void prepareToPlay(double, int) override {}
  void releaseResources() override {}
  void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
  using AudioProcessor::processBlock;
  const juce::String getName() const override { return "Mock"; }
  bool acceptsMidi() const override { return false; }
  bool producesMidi() const override { return false; }
  double getTailLengthSeconds() const override { return 0.0; }
  int getNumPrograms() override { return 1; }
  int getCurrentProgram() override { return 0; }
  void setCurrentProgram(int) override {}
  const juce::String getProgramName(int) override { return "Program"; }
  void changeProgramName(int, const juce::String&) override {}
  void getStateInformation(juce::MemoryBlock&) override {}
  void setStateInformation(const void*, int) override {}
  bool hasEditor() const override { return false; }
  juce::AudioProcessorEditor* createEditor() override { return nullptr; }
};

ElectricEffectTests::ElectricEffectTests() : TestSuite("ElectricEffect") {
  registerTest("Scale Quantization", [this]() {
    MockProcessor processor;
    juce::AudioProcessorValueTreeState apvts(
        processor, nullptr, "PARAMS",
        {std::make_unique<juce::AudioParameterFloat>("ElectricShift", "Shift",
                                                     -12.0f, 12.0f, 0.0f),
         std::make_unique<juce::AudioParameterFloat>(
             "ElectricFormant", "Formant", -50.0f, 50.0f, 0.0f),
         std::make_unique<juce::AudioParameterFloat>("ElectricSpeed", "Speed",
                                                     0.0f, 10.0f, 5.0f),
         std::make_unique<juce::AudioParameterFloat>(
             "ElectricStability", "Stability", -10.0f, 10.0f, 0.0f),
         std::make_unique<juce::AudioParameterChoice>(
             "ElectricScale", "Scale", juce::StringArray({"Chromatic", "Key"}),
             0),
         std::make_unique<juce::AudioParameterChoice>(
             "ElectricKey", "Key",
             juce::StringArray({"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#",
                                "A", "A#", "B"}),
             0),
         std::make_unique<juce::AudioParameterFloat>(
             "ElectricDryWet", "Dry/Wet", 0.0f, 1.0f, 1.0f)});

    ElectricEffect effect(apvts);
    effect.prepareToPlay(44100.0, 512, 1);

    // C4 is 261.63 Hz
    float inputHz = 265.0f;
    float target = effect.quantizeHzToScale(inputHz);

    // Should be near 261.63
    expectTrue(std::abs(target - 261.63f) < 1.0f, "Should snap near C4");

    // Test 2: Major Scale (C Major: C, D, E, F, G, A, B)
    effect.parameterChanged("ElectricScale", 1.0f);

    float ds4 = 311.13f;
    float quantized = effect.quantizeHzToScale(ds4);
    bool isD = std::abs(quantized - 293.66f) < 1.0f;
    bool isE = std::abs(quantized - 329.63f) < 1.0f;
    expectTrue(isD || isE, "Should snap to D or E in C Major scale");
  });

  registerTest("Smoothing Ballistics", [this]() {
    MockProcessor processor;
    juce::AudioProcessorValueTreeState apvts(
        processor, nullptr, "PARAMS",
        {std::make_unique<juce::AudioParameterFloat>("ElectricShift", "Shift",
                                                     -12.0f, 12.0f, 0.0f),
         std::make_unique<juce::AudioParameterFloat>(
             "ElectricFormant", "Formant", -50.0f, 50.0f, 0.0f),
         std::make_unique<juce::AudioParameterFloat>("ElectricSpeed", "Speed",
                                                     0.0f, 10.0f, 5.0f),
         std::make_unique<juce::AudioParameterFloat>(
             "ElectricStability", "Stability", -10.0f, 10.0f, 0.0f),
         std::make_unique<juce::AudioParameterChoice>(
             "ElectricScale", "Scale", juce::StringArray({"Chromatic", "Key"}),
             0),
         std::make_unique<juce::AudioParameterChoice>(
             "ElectricKey", "Key",
             juce::StringArray({"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#",
                                "A", "A#", "B"}),
             0),
         std::make_unique<juce::AudioParameterFloat>(
             "ElectricDryWet", "Dry/Wet", 0.0f, 1.0f, 1.0f)});

    ElectricEffect effect(apvts);
    effect.prepareToPlay(44100.0, 512, 1);

    effect.parameterChanged("ElectricSpeed", 5.0f);
    effect.parameterChanged("ElectricDryWet", 1.0f);
    effect.reset();
  });

  registerTest("Dry/Wet Logic", [this]() {
    MockProcessor processor;
    juce::AudioProcessorValueTreeState apvts(
        processor, nullptr, "PARAMS",
        {std::make_unique<juce::AudioParameterFloat>("ElectricShift", "Shift",
                                                     -12.0f, 12.0f, 0.0f),
         std::make_unique<juce::AudioParameterFloat>(
             "ElectricFormant", "Formant", -50.0f, 50.0f, 0.0f),
         std::make_unique<juce::AudioParameterFloat>("ElectricSpeed", "Speed",
                                                     0.0f, 10.0f, 5.0f),
         std::make_unique<juce::AudioParameterFloat>(
             "ElectricStability", "Stability", -10.0f, 10.0f, 0.0f),
         std::make_unique<juce::AudioParameterChoice>(
             "ElectricScale", "Scale", juce::StringArray({"Chromatic", "Key"}),
             0),
         std::make_unique<juce::AudioParameterChoice>(
             "ElectricKey", "Key",
             juce::StringArray({"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#",
                                "A", "A#", "B"}),
             0),
         std::make_unique<juce::AudioParameterFloat>(
             "ElectricDryWet", "Dry/Wet", 0.0f, 1.0f, 1.0f)});

    ElectricEffect effect(apvts);
    effect.prepareToPlay(44100.0, 512, 1);

    // 1. Fully Wet (1.0) with Shift
    effect.parameterChanged("ElectricDryWet", 1.0f);
    effect.parameterChanged("ElectricShift", 7.0f);  // Perfect fifth up

    juce::AudioBuffer<float> buffer(1, 512);
    for (int i = 0; i < 512; ++i) {
      buffer.setSample(0, i,
                       std::sin(2.0f * juce::MathConstants<float>::pi * 440.0f *
                                i / 44100.0f));
    }
    juce::AudioBuffer<float> original(buffer);

    effect.processBlock(buffer);

    // Verify output differs from original when shifted and wet
    float diff = 0.0f;
    for (int i = 0; i < 512; ++i) {
      diff += std::abs(buffer.getSample(0, i) - original.getSample(0, i));
    }
    expectTrue(diff > 0.001f, "Wet output should differ from input");

    // 2. Fully Dry (0.0)
    // Run multiple blocks to allow smoothing (20ms) to reach 0.0
    effect.parameterChanged("ElectricDryWet", 0.0f);
    const int numBlocksToPrime = 5;
    for (int b = 0; b < numBlocksToPrime; ++b) {
      effect.processBlock(buffer);
    }

    buffer = original;
    effect.processBlock(buffer);

    diff = 0.0f;
    for (int i = 0; i < 512; ++i) {
      diff += std::abs(buffer.getSample(0, i) - original.getSample(0, i));
    }
    expectTrue(diff < 0.00001f, "Dry output should be identical to input");
  });
}

}  // namespace VirtualLoopStationEffects
