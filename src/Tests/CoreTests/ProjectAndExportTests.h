/*
  ==============================================================================

    ProjectAndExportTests.h
    Tests for Plan 02 Part A: safe saving, recovery, validation, clean loading,
    and crash-free audio export.

  ==============================================================================
*/

#pragma once

#include <cmath>
#include <limits>
#include <memory>

#include "../../AudioEngine.h"
#include "../TestSuite.h"

class ProjectAndExportTests : public TestSuite {
 public:
  ProjectAndExportTests() : TestSuite("Project and Export Tests") {
    registerTest("Save twice overwrites cleanly",
                 [this]() { testSaveTwiceOverwritesCleanly(); });
    registerTest("Recover project with multiple XML headers",
                 [this]() { testRecoverAppendedProject(); });
    registerTest("Reject invalid project files without mutating session",
                 [this]() { testRejectInvalidProjects(); });
    registerTest("Load empty project clears full session",
                 [this]() { testLoadEmptyProjectClearsSession(); });
    registerTest("Sanitize non-finite audio samples on load",
                 [this]() { testSanitizeNonFiniteSamples(); });
    registerTest("Export empty session fails cleanly",
                 [this]() { testExportEmptySession(); });
    registerTest("Export with content writes readable WAV",
                 [this]() { testExportWithContent(); });
  }

 private:
  struct TempDir {
    juce::File dir;
    TempDir() {
      dir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                .getChildFile("VirtualLooperTests_" +
                              juce::Uuid().toString());
      dir.createDirectory();
    }
    ~TempDir() { dir.deleteRecursively(); }
    juce::File child(const juce::String& name) const {
      return dir.getChildFile(name);
    }
  };

  static juce::String encodeStereoPayload(int numSamples, float leftVal,
                                          float rightVal) {
    juce::MemoryBlock block;
    block.setSize(static_cast<size_t>(numSamples) * 2U * sizeof(float));
    float* ptr = static_cast<float*>(block.getData());
    for (int i = 0; i < numSamples; ++i) {
      ptr[i] = leftVal;
      ptr[static_cast<size_t>(numSamples) + static_cast<size_t>(i)] = rightVal;
    }
    return block.toBase64Encoding();
  }

  static juce::String makeProjectXmlWithAudio(int bpm, float mainVolume,
                                              int trackIndex,
                                              const juce::String& lengthStr,
                                              const juce::String& base64) {
    juce::XmlElement root("JUCELoopStationProject");
    root.setAttribute("bpm", bpm);
    root.setAttribute("mainVolume", mainVolume);
    root.setAttribute("inputGain", 0.5);
    root.setAttribute("metronomeActive", false);
    root.setAttribute("metronomeVolume", 0.7);
    auto* tracks = root.createNewChildElement("Tracks");
    auto* track = tracks->createNewChildElement("Track");
    track->setAttribute("index", trackIndex);
    track->setAttribute("volume", 0.8);
    track->setAttribute("pan", 0.0);
    auto* audio = track->createNewChildElement("AudioData");
    audio->setAttribute("lengthInSamples", lengthStr);
    audio->setAttribute("audioData", base64);
    return root.toString();
  }

  static void loadAudioOntoTrack(AudioEngine& engine, int trackIndex,
                                 int numSamples, float sampleVal) {
    const juce::String xmlStr = makeProjectXmlWithAudio(
        engine.getBPM(), engine.getMainVolume(), trackIndex,
        juce::String(numSamples),
        encodeStereoPayload(numSamples, sampleVal, sampleVal));
    auto xml = juce::XmlDocument::parse(xmlStr);
    engine.loadState(xml.get());
  }

  void testSaveTwiceOverwritesCleanly() {
    TempDir tmp;
    const auto file = tmp.child("overwrite.jls");

    AudioEngine writer;
    writer.prepareToPlay(512, 44100.0);
    writer.setBPM(95);
    writer.setMainVolume(0.35f);
    expect(writer.saveProject(file).wasOk(), "First save should succeed");

    writer.setBPM(142);
    writer.setMainVolume(0.88f);
    expect(writer.saveProject(file).wasOk(), "Second save should succeed");

    AudioEngine reader;
    reader.prepareToPlay(512, 44100.0);
    juce::String warning;
    expect(reader.loadProject(file, &warning).wasOk(),
           "Loading overwritten project should succeed");
    expect(warning.isEmpty(),
           "Clean overwrite must not trigger multi-header recovery");
    expectEquals(reader.getBPM(), 142, "Second saved BPM should be loaded");
    expectNear(reader.getMainVolume(), 0.88, 1e-4,
               "Second saved main volume should be loaded");
  }

  void testRecoverAppendedProject() {
    TempDir tmp;
    const auto file = tmp.child("appended.jls");

    juce::XmlElement first("JUCELoopStationProject");
    first.setAttribute("bpm", 90);
    first.setAttribute("mainVolume", 0.25);

    juce::XmlElement second("JUCELoopStationProject");
    second.setAttribute("bpm", 155);
    second.setAttribute("mainVolume", 0.65);

    const juce::String combined = first.toString() + "\n" + second.toString();
    expect(file.replaceWithText(combined), "Should write combined XML fixture");
    const juce::String originalBytes = file.loadFileAsString();

    AudioEngine engine;
    engine.prepareToPlay(512, 44100.0);
    juce::String recoveryNotice;
    expect(engine.loadProject(file, &recoveryNotice).wasOk(),
           "Recovery load should succeed");
    expect(recoveryNotice.isNotEmpty(),
           "Recovery load should provide a notice to the user");
    expectEquals(engine.getBPM(), 155,
                 "Should load the last complete BPM document");
    expectNear(engine.getMainVolume(), 0.65, 1e-4,
               "Should load the last complete volume document");
    expectEquals(file.loadFileAsString(), originalBytes,
                 "Recovery must never modify the original file");
  }

  void testRejectInvalidProjects() {
    TempDir tmp;
    AudioEngine engine;
    engine.prepareToPlay(512, 44100.0);
    engine.setBPM(123);
    engine.setMainVolume(0.42f);

    const auto checkRejected = [&](const juce::String& name,
                                   const juce::String& content) {
      const auto file = tmp.child(name);
      file.replaceWithText(content);
      auto res = engine.loadProject(file);
      expect(res.failed(), name + " should be rejected");
      expectEquals(engine.getBPM(), 123,
                   name + " must not change existing BPM");
      expectNear(engine.getMainVolume(), 0.42, 1e-4,
                 name + " must not change existing main volume");
    };

    checkRejected("empty.jls", "");
    checkRejected("text.jls", "this is not xml at all");
    checkRejected("truncated.jls",
                  "<?xml version=\"1.0\"?><JUCELoopStationProject bpm=\"99\">");
    checkRejected("wrong_root.jls",
                  "<?xml version=\"1.0\"?><WrongRoot bpm=\"99\"/>");

    const juce::String validBase64 = encodeStereoPayload(16, 0.1f, 0.1f);
    checkRejected("negative_len.jls",
                  makeProjectXmlWithAudio(99, 0.9f, 0, "-16", validBase64));
    checkRejected("zero_len.jls",
                  makeProjectXmlWithAudio(99, 0.9f, 0, "0", validBase64));
    checkRejected("huge_len.jls",
                  makeProjectXmlWithAudio(99, 0.9f, 0, "999999999999",
                                          validBase64));
    checkRejected("wrong_len.jls",
                  makeProjectXmlWithAudio(99, 0.9f, 0, "32", validBase64));
    checkRejected("bad_base64.jls",
                  makeProjectXmlWithAudio(99, 0.9f, 0, "16", "%%%INVALID%%%"));
    checkRejected("bad_len_chars.jls",
                  makeProjectXmlWithAudio(99, 0.9f, 0, "16abc", validBase64));
  }

  void testLoadEmptyProjectClearsSession() {
    TempDir tmp;
    AudioEngine engine;
    engine.prepareToPlay(512, 44100.0);
    loadAudioOntoTrack(engine, 0, 256, 0.5f);
    expect(engine.hasContent(0), "Track 0 should have content before load");

    const auto emptyProjectFile = tmp.child("empty_session.jls");
    AudioEngine emptyEngine;
    emptyEngine.prepareToPlay(512, 44100.0);
    expect(emptyEngine.saveProject(emptyProjectFile).wasOk(),
           "Saving empty project should succeed");

    expect(engine.loadProject(emptyProjectFile).wasOk(),
           "Loading empty project should succeed");
    for (int i = 0; i < 5; ++i) {
      expect(!engine.hasContent(i),
             "Track " + juce::String(i) + " should be empty after loading empty project");
    }
  }

  void testSanitizeNonFiniteSamples() {
    TempDir tmp;
    constexpr int numSamples = 8;
    juce::MemoryBlock block;
    block.setSize(static_cast<size_t>(numSamples) * 2U * sizeof(float));
    float* ptr = static_cast<float*>(block.getData());
    for (int i = 0; i < numSamples; ++i) {
      ptr[i] = (i == 1) ? std::numeric_limits<float>::quiet_NaN()
                        : std::numeric_limits<float>::infinity();
      ptr[numSamples + i] = -std::numeric_limits<float>::infinity();
    }

    const auto file = tmp.child("nan_inf.jls");
    file.replaceWithText(makeProjectXmlWithAudio(
        120, 0.5f, 0, juce::String(numSamples), block.toBase64Encoding()));

    AudioEngine engine;
    engine.prepareToPlay(512, 44100.0);
    expect(engine.loadProject(file).wasOk(),
           "Project with NaN/Inf samples should load safely");
    expect(engine.hasContent(0), "Track 0 should have content");
  }

  void testExportEmptySession() {
    TempDir tmp;
    const auto outFile = tmp.child("empty_export.wav");

    AudioEngine engine;
    engine.prepareToPlay(512, 44100.0);
    engine.setBPM(120);

    auto res = engine.exportAudio(outFile, false);
    expect(res.failed(), "Exporting an empty session should fail cleanly");
    expect(!outFile.existsAsFile(),
           "Failed empty export should not leave an output file behind");
  }

  void testExportWithContent() {
    TempDir tmp;
    const auto outFile = tmp.child("export_ok.wav");
    constexpr int numSamples = 1024;

    AudioEngine engine;
    engine.prepareToPlay(512, 44100.0);
    loadAudioOntoTrack(engine, 0, numSamples, 0.25f);

    auto res = engine.exportAudio(outFile, false);
    expect(res.wasOk(), "Export with content should succeed");
    expect(outFile.existsAsFile(), "Exported WAV file should exist");

    juce::AudioFormatManager formatManager;
    formatManager.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(
        formatManager.createReaderFor(outFile));
    expect(reader != nullptr, "Exported WAV should be readable");
    if (reader != nullptr) {
      expectEquals(static_cast<int>(reader->numChannels), 2,
                   "Exported WAV should be stereo");
      expectEquals(static_cast<int>(reader->lengthInSamples), numSamples,
                   "Exported WAV length should match track length");
      expectNear(reader->sampleRate, 44100.0, 0.1,
                 "Exported WAV sample rate should match engine");
    }
  }
};
