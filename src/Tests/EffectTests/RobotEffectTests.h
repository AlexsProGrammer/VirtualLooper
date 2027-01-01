#pragma once

#include <JuceHeader.h>

#include "../../Effects/Input/RobotEffect.h"
#include "../TestRunner.h"

using namespace VirtualLoopStationEffects;

class RobotMockProcessor : public juce::AudioProcessor {
 public:
  RobotMockProcessor()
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

class RobotEffectTests : public TestSuite {
 public:
  RobotEffectTests() : TestSuite("RobotEffect") {
    registerTest("Parameter Initialization", [this]() {
      RobotMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS",
          {std::make_unique<juce::AudioParameterFloat>("RobotNote", "Note", 36.0f, 84.0f, 60.0f),
           std::make_unique<juce::AudioParameterFloat>("RobotFormant", "Formant", -12.0f, 12.0f, 0.0f),
           std::make_unique<juce::AudioParameterChoice>("RobotMode", "Mode", juce::StringArray{"Vocoder", "RingMod", "PitchFix"}, 0),
           std::make_unique<juce::AudioParameterFloat>("RobotWidth", "Width", 0.0f, 1.0f, 0.0f),
           std::make_unique<juce::AudioParameterFloat>("RobotRelease", "Release", 1.0f, 500.0f, 50.0f),
           std::make_unique<juce::AudioParameterFloat>("RobotDryWet", "Mix", 0.0f, 1.0f, 1.0f)});

      RobotEffect effect(apvts);

      expectNear(effect.getParameterValue(0), juce::jmap(60.0f, 36.0f, 84.0f, 0.0f, 1.0f), 1e-5, "Note normalized");
      expectNear(effect.getParameterValue(2), 0.0, 1e-5, "Mode is Vocoder");
    });

    registerTest("RingMod Modifies Signal", [this]() {
      RobotMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS",
          {std::make_unique<juce::AudioParameterFloat>("RobotNote", "Note", 36.0f, 84.0f, 60.0f),
           std::make_unique<juce::AudioParameterChoice>("RobotMode", "Mode", juce::StringArray{"Vocoder", "RingMod", "PitchFix"}, 0),
           std::make_unique<juce::AudioParameterFloat>("RobotDryWet", "Mix", 0.0f, 1.0f, 1.0f)});

      RobotEffect effect(apvts);
      effect.prepareToPlay(44100.0, 512, 1);
      effect.parameterChanged("RobotMode", 1.0f);   // RingMod
      effect.parameterChanged("RobotNote", 69.0f);  // 440 Hz
      effect.parameterChanged("RobotDryWet", 1.0f); // Fully wet

      juce::AudioBuffer<float> buffer(1, 44100);
      generateSineWave(buffer, 1000.0f, 44100.0f);

      effect.processBlock(buffer);

      float rms = calculateRMS(buffer);
      expectTrue(rms > 0.01f, "Output should not be silent");
      
      bool differenceFound = false;
      for (int i = 0; i < 100; ++i) {
        float input = std::sin(2.0f * juce::MathConstants<float>::pi * 1000.0f * i / 44100.0f);
        if (std::abs(buffer.getSample(0, i) - input) > 0.001f) {
          differenceFound = true;
          break;
        }
      }
      expectTrue(differenceFound, "Output should operate on input");
    });

    registerTest("Vocoder Silence Gates", [this]() {
      RobotMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS",
          {std::make_unique<juce::AudioParameterChoice>("RobotMode", "Mode", juce::StringArray{"Vocoder", "RingMod", "PitchFix"}, 0),
           std::make_unique<juce::AudioParameterFloat>("RobotDryWet", "Mix", 0.0f, 1.0f, 1.0f)});

      RobotEffect effect(apvts);
      effect.prepareToPlay(44100.0, 512, 1);
      effect.parameterChanged("RobotMode", 0.0f); // Vocoder
      effect.parameterChanged("RobotDryWet", 1.0f);

      juce::AudioBuffer<float> buffer(1, 512);
      buffer.clear();

      effect.processBlock(buffer);

      float rms = calculateRMS(buffer);
      expectTrue(rms < 0.0001f, "Vocoder should be silent with null input");
    });
    
    registerTest("PitchFix Produces Output", [this]() {
      RobotMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(
          processor, nullptr, "PARAMS",
          {std::make_unique<juce::AudioParameterChoice>("RobotMode", "Mode", juce::StringArray{"Vocoder", "RingMod", "PitchFix"}, 0),
           std::make_unique<juce::AudioParameterFloat>("RobotDryWet", "Mix", 0.0f, 1.0f, 1.0f)});

      RobotEffect effect(apvts);
      effect.prepareToPlay(44100.0, 512, 1);
      effect.parameterChanged("RobotMode", 2.0f); // PitchFix
      effect.parameterChanged("RobotDryWet", 1.0f);

      juce::AudioBuffer<float> buffer(1, 2048);
      generateSineWave(buffer, 440.0f, 44100.0f);

      effect.processBlock(buffer);

      float rms = calculateRMS(buffer);
      expectTrue(rms > 0.01f, "PitchFix should produce output");
    });
    
    registerTest("No NaN or Inf", [this]() {
      RobotMockProcessor processor;
      juce::AudioProcessorValueTreeState apvts(processor, nullptr, "PARAMS", 
          {std::make_unique<juce::AudioParameterChoice>("RobotMode", "Mode", juce::StringArray{"Vocoder", "RingMod", "PitchFix"}, 0),
           std::make_unique<juce::AudioParameterFloat>("RobotDryWet", "Mix", 0.0f, 1.0f, 1.0f)});
           
      RobotEffect effect(apvts);
      effect.prepareToPlay(44100.0, 512, 2);
      
      for(int mode = 0; mode < 3; ++mode) {
        effect.parameterChanged("RobotMode", static_cast<float>(mode));
        juce::AudioBuffer<float> buffer(2, 2048);
        generateSineWave(buffer, 440.0f, 44100.0f);
        effect.processBlock(buffer);
        expectTrue(!hasNaNOrInf(buffer), "Mode " + std::to_string(mode) + " has NaN/Inf");
      }
    });
  }

 private:
  void generateSineWave(juce::AudioBuffer<float>& buffer, float frequency, double sampleRate, float amplitude = 0.5f) {
    const float twoPi = juce::MathConstants<float>::twoPi;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel) {
      float* data = buffer.getWritePointer(channel);
      for (int sample = 0; sample < buffer.getNumSamples(); ++sample) {
        data[sample] = amplitude * std::sin(twoPi * frequency * static_cast<float>(sample) / static_cast<float>(sampleRate));
      }
    }
  }

  float calculateRMS(const juce::AudioBuffer<float>& buffer, int channel = 0) {
    const float* data = buffer.getReadPointer(channel);
    float sum = 0.0f;
    for (int i = 0; i < buffer.getNumSamples(); ++i) {
      sum += data[i] * data[i];
    }
    return std::sqrt(sum / static_cast<float>(buffer.getNumSamples()));
  }
  
  bool hasNaNOrInf(const juce::AudioBuffer<float>& buffer) {
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel) {
      const float* data = buffer.getReadPointer(channel);
      for (int i = 0; i < buffer.getNumSamples(); ++i) {
        if (std::isnan(data[i]) || std::isinf(data[i])) return true;
      }
    }
    return false;
  }
};
