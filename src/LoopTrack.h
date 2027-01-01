/*
  ==============================================================================

    LoopTrack.h
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Handles recording, playback, and overdubbing for a single loop track

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

#include <atomic>
#include <map>     // Needed for std::map
#include <memory>  // If using std::unique_ptr
#include <vector>

#include "Engine/EngineCommand.h"

// Forward declarations
class AudioEngine;
class EffectsProcessor;

/**
 * A class for recording and playing back audio loops.
 * Each track handles recording, playback, overdubbing and track settings.
 */
class LoopTrack {
 public:
  enum class PlaybackStretch {
    x1_8 = 0,  // 1/8 speed (8x faster)
    x1_4,
    x1_2,
    Normal,  // 1x
    x2,
    x4,
    x8
  };

  LoopTrack(int trackIdx);
  ~LoopTrack();
  //==============================================================================
  void prepareToPlay(int samplesPerBlockExpected, double sampleRate);
  void releaseResources();

  //==============================================================================
  bool startRecording(int bpm, double sampleRate);
  void stopRecording();
  void fillRemainingWithSilence();
  void stopRecordingButMaintainPosition();
  void startPlayback();
  void startPlaybackFromCurrentPosition();
  void stopPlayback();
  bool startOverdubbing();
  void stopOverdubbing();
  void completeLoopCycle();
  void clear();

  //==============================================================================
  void processRecording(const juce::AudioBuffer<float>& inputBuffer,
                        int numSamples);
  void processRecording(const juce::AudioBuffer<float>& inputBuffer,
                        int inputStartSample, int numSamples);
  void transitionAfterRecordingComplete(AfterRecordMode mode);
  void processPlayback(juce::AudioBuffer<float>& outputBuffer, int numSamples);
  void processBlock(const juce::AudioBuffer<float>& inputBuffer,
                    juce::AudioBuffer<float>& outputBuffer, int numSamples);
  void mixToBuffer(juce::AudioBuffer<float>& destBuffer, int startSample,
                   int numSamples);

  //==============================================================================
  // Track settings methods
  void setVolume(float newVolume);
  float getVolume() const;

  void setPan(float newPan);
  float getPan() const;

  void setInputMonitoring(bool enabled);
  bool isInputMonitoringEnabled() const;

  void setLoopLengthInBeats(int numBeats);
  int getLoopLengthInBeats() const;

  void setSynchronizedToTempo(bool shouldSync);
  bool isSynchronizedToTempo() const;

  void updateBPM(int newBpm, double sampleRate);

  //==============================================================================
  // State query methods
  bool isRecording() const;
  bool isPlaying() const;
  bool isOverdubbing() const;
  float getPlaybackProgress() const;
  float getRecordingProgress() const;
  bool isLoopFinished() const;
  bool hasContent() const;

  //==============================================================================
  // Playback direction control
  void setPlaybackDirection(bool isForward);
  bool isPlaybackForward() const;

  // Additional access for track effects
  juce::AudioBuffer<float>* getAudioBufferPtr() { return &loopBuffer; }

  //==============================================================================
  // Read-only access to the loop buffer
  const juce::AudioBuffer<float>& getLoopBuffer() const;

  // Get current playback position (intended position before effects)
  int getCurrentPlayPosition() const;
  double getDoublePlayPosition() const { return playPosition; }
  int getRecordPosition() const { return recordPosition; }
  TrackState getTrackState() const;

  // Get loop length
  int getLengthInSamples() const;

  // Get sample rate (needed by effects)
  double getCurrentSampleRate() const;

  // Get BPM (needed by effects)
  int getCurrentBPM() const;

  // Get BPM at which the current loop was recorded (0 if empty)
  int getRecordedBPM() const;

  // Get sample rate at which the current loop was recorded
  double getRecordedSampleRate() const;

  /** Advances the internal playhead by the specified number of samples. */
  void advancePlayhead(int samplesToAdvance);

  // Method to set playhead (for seeking, beat shift reset etc.)
  void setPlayPosition(int newPosition);

  // Setter geter for mute
  void setMute(bool shouldMute) { isMuted = shouldMute; }
  bool getMute() const { return isMuted; }

  //==============================================================================
  static constexpr int kMaxLoopSeconds = 120;

  struct TrackProjectData {
    float volume = 0.8f;
    float pan = 0.0f;
    bool inputMonitoring = false;
    bool synchronizedToTempo = true;
    int loopLengthInBeats = 16;
    bool hasAudio = false;
    int lengthInSamples = 0;
    juce::AudioBuffer<float> audioBuffer;
  };

  static juce::Result parseFromXml(const juce::XmlElement* xml,
                                   double sampleRate,
                                   TrackProjectData& outData);
  void applyProjectData(const TrackProjectData& data);

  void saveToXml(juce::XmlElement* xml) const;
  void loadFromXml(const juce::XmlElement* xml);

  // Undo functionality
  bool undoLastOverdub();
  bool canUndo() const;

  //==============================================================================
  // Add debug method to check buffer levels
  void printBufferLevels() {
    if (loopBuffer.getNumSamples() > 0) {
      float peakLevel = 0.0f;
      for (int ch = 0; ch < loopBuffer.getNumChannels(); ++ch) {
        peakLevel = std::max(peakLevel, loopBuffer.getMagnitude(
                                            ch, 0, loopBuffer.getNumSamples()));
      }

      juce::Logger::writeToLog(
          "Loop buffer peak level: " + juce::String(peakLevel) +
          ", Samples: " + juce::String(loopBuffer.getNumSamples()) +
          ", Has content: " + juce::String(hasRecordedContent ? "yes" : "no"));
    } else {
      juce::Logger::writeToLog("Loop buffer is empty (0 samples)");
    }
  }

  // Add a new method to get the actual playback level
  float getCurrentPlaybackLevel() const {
    // Return the last measured playback level
    return currentPlaybackLevel;
  }

  // Get the current audio level (for visualization)
  float getCurrentLevel() const { return currentAudioLevel; }

  /** Applies panning to stereo audio data. */
  void applyPanToBuffer(float* leftChannel, float* rightChannel,
                        int numSamples);

  /** Gets the current smoothed audio level for metering. */
  float getCurrentAudioLevel() const { return currentAudioLevel; }

  //===============================================================================
  // Set the effects processor for this track

  // Add this new type definition
  // using ProcessingCallback = std::function<void(juce::AudioBuffer<float>&,
  // int, int)>;

  // NEW: Method to get the raw playback segment for the current block
  void getPlaybackSegment(juce::AudioBuffer<float>& destBuffer,
                          int numSamplesToFill);
  void setPlaybackStretch(PlaybackStretch stretch) {
    playbackStretch = stretch;
  }
  PlaybackStretch getPlaybackStretch() const { return playbackStretch; }

  void setCurrentRMSLevel(juce::AudioBuffer<float>& rawSegment, int numSamples);

 private:
  void calculateLoopLengthInSamples(int bpm, double sampleRate);
  void resizeLoopBufferIfNeeded(int requiredLength);
  void applyLoopCrossfade(juce::AudioBuffer<float>& buffer, double sampleRate,
                          float crossfadeDurationSecs);
  void captureOriginalLoopSnapshot();
  void resampleLoopToSampleRate(double newRate);

  static constexpr float kLoopSeamFadeSeconds = 0.005f;

  int trackIndex = -1;  // Track index for this loop track

  // Audio data and settings
  juce::AudioBuffer<float> loopBuffer;
  juce::AudioBuffer<float> originalLoopBuffer;  // Preserved for resampling
  int originalLoopLengthInSamples = 0;
  double originalLoopSampleRate = 0.0;
  juce::AudioBuffer<float> lastOverdubBuffer;  // For undo functionality
  std::vector<uint8_t> overdubBackupMask;  // 1 = backed up, 0 = not backed up

  bool hasLastOverdub = false;
  bool seamCrossfadeApplied = false;
  int loopLengthInSamples = 0;
  int initialLoopLengthInBeats = 16;
  int recordPosition = 0;
  double playPosition = 0.0;
  double currentSampleRate = 44100.0;
  double recordedSampleRate = 44100.0;
  int blockSize = 512;

  // Loop state
  std::atomic<bool> recording{false};
  std::atomic<bool> playing{false};
  std::atomic<bool> overdubbing{false};
  std::atomic<bool> firstRecording{true};
  std::atomic<bool> hasRecordedContent{false};
  std::atomic<bool> loopFinished{false};

  // Track settings
  float volume = 0.8f;
  float pan = 0.0f;
  bool inputMonitoring = false;
  bool synchronizedToTempo = true;
  bool isMuted = false;  // Track mute state

  // Audio processing helpers
  float currentPlaybackLevel = 0.0f;
  int currentBpm = 120;  // Add this to store the current BPM for debugging
  int recordedBpm = 0;   // BPM at which the current loop was recorded

  // Add member variable to track current audio level
  float currentAudioLevel = 0.0f;
  const float levelSmoothingFactor = 0.8f;  // For smoothing level changes

  // Playback control
  bool playForward = true;  // Controls playback direction
  PlaybackStretch playbackStretch = PlaybackStretch::Normal;

  // For effects that manipulate playback
  bool positionOverride = false;
  int requestedPlayPosition = 0;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LoopTrack)
};