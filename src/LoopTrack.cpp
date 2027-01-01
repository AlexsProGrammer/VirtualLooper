/*
  ==============================================================================

    LoopTrack.cpp
    Created: 4 Mar 2025
    Author:  JUCE Loop Station

    Implementation of the loop track

  ==============================================================================
*/

#include "LoopTrack.h"

#include <cmath>
#include <limits>

//==============================================================================

LoopTrack::LoopTrack(int trackIdx)
    : trackIndex(trackIdx),
      recording(false),
      playing(false),
      overdubbing(false),
      firstRecording(true),
      hasRecordedContent(false),
      loopFinished(false) {}

LoopTrack::~LoopTrack() { releaseResources(); }

//==============================================================================

void LoopTrack::prepareToPlay(int samplesPerBlockExpected, double rate) {
  // CRITICAL FIX: Validate sample rate
  if (rate <= 1000.0) {  // If suspiciously low
    juce::Logger::writeToLog(
        "WARNING: LoopTrack::prepareToPlay received abnormally low sample "
        "rate: " +
        juce::String(rate) + " - forcing to 44100Hz");
    rate = 44100.0;  // Force standard rate
  }

  const double previousSampleRate = currentSampleRate;
  const bool rateChanged =
      previousSampleRate > 1000.0 && std::abs(rate - previousSampleRate) > 1e-6;
  const bool preserveContent =
      hasRecordedContent && loopLengthInSamples > 0 && rateChanged;

  // Capture the original loop before any buffer resize if not yet saved
  if (preserveContent &&
      (originalLoopLengthInSamples <= 0 || originalLoopSampleRate <= 1000.0)) {
    captureOriginalLoopSnapshot();
  }

  // Store the sample rate
  currentSampleRate = rate;
  blockSize = samplesPerBlockExpected;

  // Log for debugging
  juce::Logger::writeToLog("LoopTrack::prepareToPlay - Sample rate: " +
                           juce::String(currentSampleRate) +
                           ", Block size: " + juce::String(blockSize));

  // Pre-allocate the loop buffer to the maximum supported loop length
  // (kMaxLoopSeconds stereo @ sampleRate) so the audio thread NEVER needs to
  // resize it during recording, overdubbing, or BPM changes. This is the
  // primary defence against audio-thread allocations and is the key to
  // keeping the UI responsive while effects are active.
  const int maxSamples = static_cast<int>(currentSampleRate * kMaxLoopSeconds);
  if (loopBuffer.getNumSamples() < maxSamples || loopBuffer.getNumChannels() < 2) {
    loopBuffer.setSize(2, maxSamples, /*keepExisting*/ false, /*clearExtra*/ true, /*avoidReallocating*/ false);
    loopBuffer.clear();
  }

  if (preserveContent) {
    resampleLoopToSampleRate(currentSampleRate);
  } else if (rateChanged && !hasRecordedContent && !recording && !overdubbing &&
             loopLengthInSamples > 0) {
    calculateLoopLengthInSamples(currentBpm, currentSampleRate);
  }

  // No longer need to prepare effectsProcessor - AudioEngine handles this
}

void LoopTrack::releaseResources() {
  // No longer need to release effectsProcessor resources
}

//==============================================================================

bool LoopTrack::startRecording(int bpm, double sampleRate) {
  if (recording || hasRecordedContent) return false;

  const double effectiveRate = (sampleRate > 1000.0) ? sampleRate : 44100.0;
  const int effectiveBpm = (bpm > 0) ? bpm : 120;
  currentSampleRate = effectiveRate;

  // Calculate loop length based on BPM and beats
  calculateLoopLengthInSamples(effectiveBpm, effectiveRate);

  // Ensure buffer is allocated BEFORE recording starts
  // processRecording relies on this being done here to avoid audio thread
  // allocation
  resizeLoopBufferIfNeeded(loopLengthInSamples);

  // If this is the first recording, clear any existing content
  if (firstRecording) {
    // Do NOT shrink the pre-allocated 120 s buffer — just zero it. Keeping
    // the full capacity means the audio thread can never hit a realloc
    // when a longer loop/overdub is requested later.
    loopBuffer.clear();
    recordPosition = 0;
    playPosition = 0;
    hasRecordedContent = false;
    loopFinished = false;
    seamCrossfadeApplied = false;
    originalLoopLengthInSamples = 0;
    originalLoopSampleRate = 0.0;
    originalLoopBuffer.clear();
  }

  recordedBpm = effectiveBpm;
  recordedSampleRate = effectiveRate;

  recording = true;
  firstRecording = false;
  return true;
}

void LoopTrack::stopRecording() {
  // Handle overdub stop cleanly if active
  if (overdubbing) {
    stopOverdubbing();
    return;
  }

  const bool wasRecording = recording;
  recording = false;

  if (wasRecording || hasRecordedContent) {
    hasRecordedContent = true;

    // Apply seam fade-out/fade-in once when the initial recording finishes
    if (!seamCrossfadeApplied && loopLengthInSamples > 0) {
      applyLoopCrossfade(loopBuffer, currentSampleRate, kLoopSeamFadeSeconds);
      seamCrossfadeApplied = true;
    }

    if (loopLengthInSamples > 0) {
      captureOriginalLoopSnapshot();
    }
  }
}

void LoopTrack::fillRemainingWithSilence() {
  // Don't check hasRecordedContent here, we want to fill with silence
  // even during initial recording
  const int activeLength =
      juce::jmin(loopLengthInSamples, loopBuffer.getNumSamples());
  if (activeLength <= 0) return;

  const int safeRecordPos = juce::jlimit(0, activeLength, recordPosition);

  // Clear any remaining samples in the loop
  for (int channel = 0; channel < loopBuffer.getNumChannels(); ++channel) {
    float* data = loopBuffer.getWritePointer(channel);
    for (int i = safeRecordPos; i < activeLength; ++i) {
      data[i] = 0.0f;
    }
  }

  // Ensure we mark as having content even with partial recording
  hasRecordedContent = true;

  // --- Crossfade between last recorded sample and silence at the boundary ---
  int crossfadeSamples =
      static_cast<int>(currentSampleRate * kLoopSeamFadeSeconds);
  crossfadeSamples = std::min(crossfadeSamples, activeLength / 2);
  if (crossfadeSamples > 1 && safeRecordPos > crossfadeSamples) {
    for (int chan = 0; chan < loopBuffer.getNumChannels(); ++chan) {
      for (int i = 0; i < crossfadeSamples; ++i) {
        float gainOut =
            1.0f - static_cast<float>(i) / static_cast<float>(crossfadeSamples - 1);
        float recordedSample =
            loopBuffer.getSample(chan, safeRecordPos - crossfadeSamples + i);
        loopBuffer.setSample(chan, safeRecordPos - crossfadeSamples + i,
                             recordedSample * gainOut);
      }
    }
  }

  // Apply seam fade-in/fade-out once
  if (!seamCrossfadeApplied) {
    applyLoopCrossfade(loopBuffer, currentSampleRate, kLoopSeamFadeSeconds);
    seamCrossfadeApplied = true;
  }

  captureOriginalLoopSnapshot();
}

void LoopTrack::stopRecordingButMaintainPosition() {
  if (!recording) return;

  recording = false;
  hasRecordedContent = true;
}

void LoopTrack::startPlayback() {
  if (!hasRecordedContent) return;

  playing = true;
  playPosition = 0;

  // Ensure we consider the track having content once we start playback
  hasRecordedContent = true;
}

void LoopTrack::startPlaybackFromCurrentPosition() {
  if (!hasRecordedContent) {
    juce::Logger::writeToLog("Cannot start playback - no content");
    return;
  }

  // CRITICAL FIX: Start playback from current position
  playing = true;

  // Ensure the position is within valid bounds
  if (recordPosition >= loopLengthInSamples) {
    recordPosition = 0;
  }

  // Use the record position as the play position
  playPosition = recordPosition;

  juce::Logger::writeToLog(
      "Starting playback from position: " + juce::String(playPosition) + "/" +
      juce::String(loopLengthInSamples));

  hasRecordedContent = true;  // Ensure this is set
}

void LoopTrack::stopPlayback() {
  // Finish any running overdub cleanly so undo data is preserved regardless
  // of whether stopRecording() or stopPlayback() is called first.
  if (overdubbing) {
    stopOverdubbing();
  }
  playing = false;
  playPosition = 0;
}

bool LoopTrack::startOverdubbing() {
  // Only allow overdubbing if we have content and are playing
  if (!playing || !hasRecordedContent || loopLengthInSamples <= 0) return false;

  // Block overdubbing on reversed or time-stretched tracks until reverse /
  // stretch-aware recording is implemented.
  if (!playForward || playbackStretch != PlaybackStretch::Normal) {
    juce::Logger::writeToLog(
        "Cannot overdub on a reversed or time-stretched track");
    return false;
  }

  // If we're already overdubbing, nothing to do
  if (overdubbing) return true;

  // Prepare last overdub buffer for undo functionality BEFORE arming flags
  lastOverdubBuffer.setSize(loopBuffer.getNumChannels(), loopLengthInSamples);
  lastOverdubBuffer.clear();

  // Resize and clear mask
  int totalMaskSize = loopBuffer.getNumChannels() * loopLengthInSamples;
  overdubBackupMask.assign(totalMaskSize, 0);  // 0 = not backed up

  hasLastOverdub = false;

  // Sync overdub write position to the current audible playhead position
  // BEFORE setting the recording flags.
  int safePlayPos = static_cast<int>(playPosition) % loopLengthInSamples;
  if (safePlayPos < 0) safePlayPos += loopLengthInSamples;
  recordPosition = safePlayPos;

  // Ensure that if we're at the start, we properly mark loop as finished
  if (static_cast<int>(playPosition) == 0) {
    loopFinished = true;
  }

  // Set recording flags LAST after all buffers and positions are ready
  overdubbing = true;
  recording = true;
  return true;
}

void LoopTrack::stopOverdubbing() {
  if (overdubbing) {
    overdubbing = false;
    recording = false;  // Stop recording when overdub stops

    // Mark that we have an overdub that can be undone
    hasLastOverdub = true;

    // Update resampling snapshot with the new overdubbed audio
    if (loopLengthInSamples > 0) {
      captureOriginalLoopSnapshot();
    }
  }
}

void LoopTrack::completeLoopCycle() {
  // Mark the loop as complete for continuous playback
  if (hasRecordedContent) {
    loopFinished = true;

    // Apply seam fade-in/fade-out once after the initial recording completes.
    // Re-applying after overdubs would attenuate the seam on every pass.
    if (!seamCrossfadeApplied && loopLengthInSamples > 0) {
      applyLoopCrossfade(loopBuffer, currentSampleRate, kLoopSeamFadeSeconds);
      seamCrossfadeApplied = true;
    }

    if (loopLengthInSamples > 0) {
      captureOriginalLoopSnapshot();
    }
  }
}

void LoopTrack::clear() {
  // Stop all activity
  playing = false;
  recording = false;
  overdubbing = false;

  // Reset all position tracking
  recordPosition = 0;
  playPosition = 0;

  // Reset content flags explicitly
  hasRecordedContent = false;
  firstRecording = true;
  loopFinished = false;
  seamCrossfadeApplied = false;

  // Clear recorded metadata and resampling snapshot
  recordedBpm = 0;
  recordedSampleRate = currentSampleRate;
  originalLoopBuffer.clear();
  originalLoopLengthInSamples = 0;
  originalLoopSampleRate = 0.0;

  // Clear last overdub data for undo functionality
  lastOverdubBuffer.clear();
  overdubBackupMask.clear();
  hasLastOverdub = false;

  // If there's an existing buffer, clear its content but keep its size
  if (loopBuffer.getNumSamples() > 0) {
    loopBuffer.clear();
  }
}

//==============================================================================
void LoopTrack::processRecording(const juce::AudioBuffer<float>& inputBuffer,
                                 int numSamples) {
  processRecording(inputBuffer, 0, numSamples);
}

void LoopTrack::processRecording(const juce::AudioBuffer<float>& inputBuffer,
                                 int inputStartSample, int numSamples) {
  if (numSamples <= 0) return;

  const int numInputChannels = inputBuffer.getNumChannels();
  const int numLoopChannels = loopBuffer.getNumChannels();

  // Safety check: ensure we have a valid buffer and length
  if (numLoopChannels == 0 || loopLengthInSamples <= 0 ||
      loopBuffer.getNumSamples() < loopLengthInSamples) {
    return;
  }

  // Copy/mix input samples into the loop buffer
  for (int channel = 0; channel < numLoopChannels; ++channel) {
    // Determine the input channel to read from (handle mono input -> stereo
    // loop)
    const int inputChannel = (channel < numInputChannels) ? channel : 0;
    if (inputChannel >= inputBuffer.getNumChannels()) continue;  // Safety check

    float* loopData = loopBuffer.getWritePointer(channel);
    const float* inputData =
        inputBuffer.getReadPointer(inputChannel) + inputStartSample;

    for (int i = 0; i < numSamples; ++i) {
      // Calculate the write position, wrapping around the loop length
      int writePos = (recordPosition + i) % loopLengthInSamples;
      if (writePos < 0)
        writePos += loopLengthInSamples;  // Ensure positive index

      // Strict bounds check against the actual buffer size
      if (writePos >= 0 && writePos < loopBuffer.getNumSamples()) {
        if (overdubbing) {
          // Store the original sample before overwriting for undo
          if (channel < lastOverdubBuffer.getNumChannels()) {
            size_t maskIndex = static_cast<size_t>(channel) *
                                   static_cast<size_t>(loopLengthInSamples) +
                               static_cast<size_t>(writePos);

            if (maskIndex < overdubBackupMask.size()) {
              if (overdubBackupMask[maskIndex] == 0) {
                lastOverdubBuffer.setSample(channel, writePos,
                                            loopData[writePos]);
                overdubBackupMask[maskIndex] = 1;
              }
            }
          }
          // Add input to existing data (mix)
          loopData[writePos] += inputData[i];
        } else {
          // Overwrite existing data
          loopData[writePos] = inputData[i];
        }
      }
    }
  }

  // Update record position, wrapping around the loop length
  int prevPosition = recordPosition;
  recordPosition = (recordPosition + numSamples) % loopLengthInSamples;
  if (recordPosition < 0)
    recordPosition += loopLengthInSamples;  // Ensure positive index

  // Check if the loop cycle completed during this recording block
  if (recordPosition < prevPosition && loopLengthInSamples > 0) {
    loopFinished = true;
    hasRecordedContent = true;  // Mark content as available
  }

  // Calculate RMS level of the input being recorded for metering
  float sumSquared = 0.0f;
  int totalSamplesProcessed = numSamples * numInputChannels;

  if (totalSamplesProcessed > 0) {
    for (int channel = 0; channel < numInputChannels; ++channel) {
      const float* channelData =
          inputBuffer.getReadPointer(channel) + inputStartSample;
      for (int sample = 0; sample < numSamples; ++sample) {
        sumSquared += channelData[sample] * channelData[sample];
      }
    }
    float rmsLevel = std::sqrt(sumSquared / totalSamplesProcessed);
    // Apply smoothing for the level meter
    currentAudioLevel = levelSmoothingFactor * currentAudioLevel +
                        (1.0f - levelSmoothingFactor) * rmsLevel;
  } else {
    // Decay level if no input
    currentAudioLevel = levelSmoothingFactor * currentAudioLevel;
  }
}

void LoopTrack::transitionAfterRecordingComplete(AfterRecordMode mode) {
  // Real-time safe state transition executed on the audio thread when initial
  // recording reaches loopLengthInSamples (C6). No allocations or logging.
  hasRecordedContent.store(true, std::memory_order_release);
  loopFinished.store(true, std::memory_order_release);
  firstRecording.store(false, std::memory_order_release);

  if (!seamCrossfadeApplied && loopLengthInSamples > 0) {
    applyLoopCrossfade(loopBuffer, currentSampleRate, kLoopSeamFadeSeconds);
    seamCrossfadeApplied = true;
  }

  playPosition = 0.0;
  recordPosition = 0;
  playing.store(true, std::memory_order_release);

  if (mode == AfterRecordMode::Overdub && playForward &&
      playbackStretch == PlaybackStretch::Normal) {
    overdubbing.store(true, std::memory_order_release);
    recording.store(true, std::memory_order_release);
  } else {
    overdubbing.store(false, std::memory_order_release);
    recording.store(false, std::memory_order_release);
  }
}

// TODO: Remove this method and use the new getPlaybackSegment and
// setCurrentRMSLevel instead Now only mixes the raw loop segment into the
// provided output buffer, applying volume/pan. Effects are handled externally.
void LoopTrack::processPlayback(juce::AudioBuffer<float>& outputBuffer,
                                int numSamples) {
  // Safety checks
  if (!playing || !hasRecordedContent || loopBuffer.getNumSamples() == 0 ||
      loopLengthInSamples <= 0) {
    // Set level to 0 when not playing or no content
    currentAudioLevel =
        levelSmoothingFactor * currentAudioLevel;  // Decay level
    return;
  }

  // Create a temporary buffer to hold the raw segment for this block
  juce::AudioBuffer<float> rawSegment(outputBuffer.getNumChannels(),
                                      numSamples);
  rawSegment.clear();

  // Fill the rawSegment buffer with data from the loop buffer
  getPlaybackSegment(rawSegment, numSamples);  // Use the new helper method

  // --- Apply Volume and Pan ---
  // Apply volume directly to the raw segment before mixing
  rawSegment.applyGain(volume);

  // Apply panning if stereo
  if (rawSegment.getNumChannels() >= 2) {
    applyPanToBuffer(rawSegment.getWritePointer(0),
                     rawSegment.getWritePointer(1), numSamples);
  }

  // --- Mix into Output Buffer ---
  // Add the volume/pan adjusted segment to the output buffer
  for (int channel = 0; channel < juce::jmin(rawSegment.getNumChannels(),
                                             outputBuffer.getNumChannels());
       ++channel) {
    outputBuffer.addFrom(channel, 0, rawSegment, channel, 0, numSamples);
  }
}

void LoopTrack::setCurrentRMSLevel(juce::AudioBuffer<float>& rawSegment,
                                   int numSamples) {
  // --- Update Level Meter ---
  // Calculate RMS level *after* volume/pan for accurate metering
  float sumSquared = 0.0f;
  for (int channel = 0; channel < rawSegment.getNumChannels(); ++channel) {
    const float* channelData = rawSegment.getReadPointer(channel);
    for (int sample = 0; sample < numSamples; ++sample) {
      sumSquared += channelData[sample] * channelData[sample];
    }
  }
  float rmsLevel = 0.0f;
  if (numSamples > 0 && rawSegment.getNumChannels() > 0) {
    rmsLevel =
        std::sqrt(sumSquared / (numSamples * rawSegment.getNumChannels()));
  }
  currentAudioLevel = levelSmoothingFactor * currentAudioLevel +
                      (1.0f - levelSmoothingFactor) * rmsLevel;
}

void LoopTrack::getPlaybackSegment(juce::AudioBuffer<float>& destBuffer,
                                   int numSamplesToFill) {
  destBuffer.clear();
  if (!hasRecordedContent || loopLengthInSamples <= 0) return;

  int channels =
      juce::jmin(destBuffer.getNumChannels(), loopBuffer.getNumChannels());

  // Calculate stretch ratio
  static const double stretchTable[] = {1.0 / 8.0, 1.0 / 4.0, 1.0 / 2.0, 1.0,
                                        2.0,       4.0,       8.0};
  int stretchIdx = static_cast<int>(playbackStretch);
  double stretch =
      (stretchIdx >= 0 && stretchIdx < 7) ? stretchTable[stretchIdx] : 1.0;

  // The increment per output sample in the source buffer
  double readIncrement = stretch;

  for (int ch = 0; ch < channels; ++ch) {
    // Reset floating-point read position for each channel so left and right
    // stay perfectly in sync.
    double readPos = playPosition;
    float* dest = destBuffer.getWritePointer(ch);
    const float* src = loopBuffer.getReadPointer(ch);

    for (int i = 0; i < numSamplesToFill; ++i) {
      // Wrap readPos to buffer length
      double wrappedReadPos = readPos;
      while (wrappedReadPos < 0) wrappedReadPos += loopLengthInSamples;
      while (wrappedReadPos >= loopLengthInSamples)
        wrappedReadPos -= loopLengthInSamples;

      // Linear interpolation
      int idx0 = static_cast<int>(wrappedReadPos);
      int idx1 = (idx0 + 1) % loopLengthInSamples;
      float frac = static_cast<float>(wrappedReadPos - idx0);
      float sample = src[idx0] * (1.0f - frac) + src[idx1] * frac;

      dest[i] = sample;

      // Advance or decrement read position depending on direction
      if (playForward)
        readPos += readIncrement;
      else
        readPos -= readIncrement;
    }
  }
}

// TODO: Remove gets handled now through audioengine directly
void LoopTrack::processBlock(const juce::AudioBuffer<float>& inputBuffer,
                             juce::AudioBuffer<float>& outputBuffer,
                             int numSamples) {
  // Clear output buffer first
  outputBuffer.clear();

  // Handle recording if active
  if (recording || overdubbing) {
    processRecording(inputBuffer, numSamples);

    // Monitor input if enabled
    if (inputMonitoring) {
      // Create temporary buffer for monitored input
      juce::AudioBuffer<float> monitorBuffer(outputBuffer.getNumChannels(),
                                             numSamples);
      monitorBuffer.makeCopyOf(inputBuffer);

      // Apply effects to monitored input
      // effectsProcessor.process(monitorBuffer); // No longer needed

      // Add to output buffer with volume and pan
      for (int channel = 0; channel < outputBuffer.getNumChannels();
           ++channel) {
        float* outData = outputBuffer.getWritePointer(channel);
        const float* monitorData = monitorBuffer.getReadPointer(channel);

        for (int i = 0; i < numSamples; ++i) {
          outData[i] += monitorData[i] * volume;
        }
      }

      // Apply panning to monitored input if stereo
      if (outputBuffer.getNumChannels() == 2) {
        applyPanToBuffer(outputBuffer.getWritePointer(0),
                         outputBuffer.getWritePointer(1), numSamples);
      }
    }
  }

  // Handle playback if active
  if (playing) {
    processPlayback(outputBuffer, numSamples);
  }
}

void LoopTrack::mixToBuffer(juce::AudioBuffer<float>& destBuffer,
                            int startSample, int numSamples) {
  if (!hasRecordedContent || loopLengthInSamples == 0) return;

  const int numChannels =
      juce::jmin(destBuffer.getNumChannels(), loopBuffer.getNumChannels());

  // Log output removed for audio thread safety

  // Create a temporary buffer with enough channels
  juce::AudioBuffer<float> tempBuffer(numChannels, numSamples);
  tempBuffer.clear();

  // Mix from loop buffer to temp buffer
  int currentPos = 0;  // Start at 0 for export
  for (int channel = 0; channel < numChannels; ++channel) {
    float* tempData = tempBuffer.getWritePointer(channel);
    const float* loopData = loopBuffer.getReadPointer(channel);

    for (int i = 0; i < numSamples; ++i) {
      int readPos = (currentPos + i) % loopLengthInSamples;
      tempData[i] = loopData[readPos];
    }
  }

  // We no longer process effects here - AudioEngine will do that

  // Apply volume
  tempBuffer.applyGain(volume);

  // Apply pan if stereo
  if (numChannels >= 2) {
    applyPanToBuffer(tempBuffer.getWritePointer(0),
                     tempBuffer.getWritePointer(1), numSamples);
  }

  // Add to destination buffer
  for (int channel = 0; channel < numChannels; ++channel) {
    destBuffer.addFrom(channel, startSample, tempBuffer, channel, 0,
                       numSamples);
  }
}

//==============================================================================
// Track settings methods

void LoopTrack::setVolume(float newVolume) {
  volume = juce::jlimit(0.0f, 1.0f, newVolume);
}

float LoopTrack::getVolume() const { return volume; }

void LoopTrack::setPan(float newPan) {
  pan = juce::jlimit(-1.0f, 1.0f, newPan);
}

float LoopTrack::getPan() const { return pan; }

void LoopTrack::setInputMonitoring(bool enabled) { inputMonitoring = enabled; }

bool LoopTrack::isInputMonitoringEnabled() const { return inputMonitoring; }

void LoopTrack::setLoopLengthInBeats(int numBeats) {
  initialLoopLengthInBeats = numBeats;
}

int LoopTrack::getLoopLengthInBeats() const { return initialLoopLengthInBeats; }

void LoopTrack::setSynchronizedToTempo(bool shouldSync) {
  synchronizedToTempo = shouldSync;
}

bool LoopTrack::isSynchronizedToTempo() const { return synchronizedToTempo; }

// Make sure updateBPM also updates the member variable
void LoopTrack::updateBPM(int newBpm, double sampleRate) {
  currentBpm = newBpm;             // Store the BPM
  currentSampleRate = sampleRate;  // Store sample rate

  // Once a track has recorded content (or is actively recording/overdubbing),
  // its loop length is fixed so tempo changes never truncate or corrupt audio.
  if (!hasRecordedContent && !recording && !overdubbing) {
    calculateLoopLengthInSamples(currentBpm, currentSampleRate);
    juce::Logger::writeToLog(
        "LoopTrack::updateBPM - New BPM: " + juce::String(currentBpm) +
        ", New Length (samples): " + juce::String(loopLengthInSamples));
  } else {
    juce::Logger::writeToLog(
        "LoopTrack::updateBPM - BPM changed to " + juce::String(currentBpm) +
        "; keeping existing loop length (" +
        juce::String(loopLengthInSamples) + " samples)");
  }
}

//==============================================================================
// State query methods

bool LoopTrack::isRecording() const { return recording; }

bool LoopTrack::isPlaying() const { return playing; }

bool LoopTrack::isOverdubbing() const { return overdubbing; }

float LoopTrack::getPlaybackProgress() const {
  if (!hasRecordedContent || loopLengthInSamples == 0) return 0.0f;

  return static_cast<float>(playPosition) / loopLengthInSamples;
}

float LoopTrack::getRecordingProgress() const {
  if (loopLengthInSamples == 0) return 0.0f;

  return static_cast<float>(recordPosition) / loopLengthInSamples;
}

int LoopTrack::getLengthInSamples() const { return loopLengthInSamples; }

bool LoopTrack::isLoopFinished() const { return loopFinished; }

bool LoopTrack::hasContent() const { return hasRecordedContent; }

//==============================================================================

void LoopTrack::calculateLoopLengthInSamples(int bpm, double sampleRate) {
  // Store the current BPM for debugging
  currentBpm = bpm;

  // CRITICAL FIX: Ensure we have a valid sample rate
  if (sampleRate <= 1000.0) {  // If sample rate is suspiciously low
    juce::Logger::writeToLog(
        "WARNING: calculateLoopLengthInSamples received abnormally low sample "
        "rate: " +
        juce::String(sampleRate) + " - forcing to 44100Hz");
    sampleRate = 44100.0;  // Force a standard sample rate as fallback
  }

  // Safety check for BPM
  if (bpm <= 0) {
    juce::Logger::writeToLog("WARNING: Invalid BPM " + juce::String(bpm) +
                             " - forcing to 120");
    bpm = 120;
  }

  // Calculate samples per beat
  double samplesPerBeat = (60.0 / bpm) * sampleRate;

  // Calculate total samples needed for the loop
  int newLoopLength =
      static_cast<int>(samplesPerBeat * initialLoopLengthInBeats);

  // Log the calculation to debug the issue
  juce::Logger::writeToLog(
      "Loop length calculation: BPM=" + juce::String(bpm) +
      ", SampleRate=" + juce::String(sampleRate) +
      ", BeatsPerLoop=" + juce::String(initialLoopLengthInBeats) +
      ", SamplesPerBeat=" + juce::String(samplesPerBeat) +
      ", NewLoopLength=" + juce::String(newLoopLength));

  // If the new loop length is significantly different, it might indicate a
  // problem
  if (loopLengthInSamples > 0 && std::abs(newLoopLength - loopLengthInSamples) >
                                     (loopLengthInSamples / 2)) {
    juce::Logger::writeToLog("WARNING: Large change in loop length: " +
                             juce::String(loopLengthInSamples) + " -> " +
                             juce::String(newLoopLength));
  }

  // Update the loop length
  loopLengthInSamples = newLoopLength;

  // Resize the buffer if needed
  resizeLoopBufferIfNeeded(loopLengthInSamples);
}

void LoopTrack::resizeLoopBufferIfNeeded(int requiredLength) {
  // The loop buffer is pre-allocated to 120 s in prepareToPlay() so that
  // the audio thread never needs to allocate. This path should therefore
  // be a no-op in all normal cases. It remains as a safety net in case
  // an extreme BPM/beat configuration requests more than the pre-allocated
  // capacity — we log it and only then reallocate.
  if (loopBuffer.getNumSamples() >= requiredLength)
    return;

  juce::Logger::writeToLog(
      "WARNING: LoopTrack::resizeLoopBufferIfNeeded exceeded pre-allocated "
      "capacity (" +
      juce::String(loopBuffer.getNumSamples()) + " -> " +
      juce::String(requiredLength) +
      " samples). This should not happen in normal use.");

  // Create new buffer with the required size
  juce::AudioBuffer<float> newBuffer(2, requiredLength);
  newBuffer.clear();

  // Copy existing content if any
  if (loopBuffer.getNumSamples() > 0) {
    for (int channel = 0; channel < 2; ++channel) {
      newBuffer.copyFrom(channel, 0, loopBuffer, channel, 0,
                         loopBuffer.getNumSamples());
    }
  }

  // Replace the old buffer with the new one
  loopBuffer = std::move(newBuffer);
}

void LoopTrack::applyPanToBuffer(float* leftChannel, float* rightChannel,
                                 int numSamples) {
  // Convert pan value (-1.0 to +1.0) to gain coefficients
  // Using a simple linear pan law for now, constant power might be better
  float leftGain = juce::jlimit(0.0f, 1.0f, 1.0f - std::max(0.0f, pan));
  float rightGain = juce::jlimit(0.0f, 1.0f, 1.0f - std::max(0.0f, -pan));

  // Apply gain to channels
  juce::FloatVectorOperations::multiply(leftChannel, leftGain, numSamples);
  juce::FloatVectorOperations::multiply(rightChannel, rightGain, numSamples);
}

//==============================================================================

void LoopTrack::saveToXml(juce::XmlElement* xml) const {
  if (xml == nullptr) return;

  xml->setAttribute("volume", volume);
  xml->setAttribute("pan", pan);
  xml->setAttribute("inputMonitoring", inputMonitoring);
  xml->setAttribute("synchronizedToTempo", synchronizedToTempo);
  xml->setAttribute("loopLengthInBeats", initialLoopLengthInBeats);

  // Save audio data if we have content
  if (hasRecordedContent) {
    auto* audioXml = xml->createNewChildElement("AudioData");
    audioXml->setAttribute("lengthInSamples", loopLengthInSamples);

    // Serialize only the ACTIVE loop region. The underlying loopBuffer is
    // pre-allocated to 120 s, but only the first loopLengthInSamples
    // contain meaningful audio; serialising the rest would bloat project
    // files with silence.
    const int numSamples = juce::jmin(loopLengthInSamples,
                                      loopBuffer.getNumSamples());
    juce::MemoryBlock audioData;
    audioData.setSize(sizeof(float) * 2 * numSamples);
    float* ptr = static_cast<float*>(audioData.getData());

    for (int channel = 0; channel < 2; ++channel) {
      const float* channelData = loopBuffer.getReadPointer(channel);
      std::memcpy(ptr + (channel * numSamples), channelData,
                  sizeof(float) * numSamples);
    }

    audioXml->setAttribute("audioData", audioData.toBase64Encoding());
  }
}

juce::Result LoopTrack::parseFromXml(const juce::XmlElement* xml,
                                     double sampleRate,
                                     TrackProjectData& outData) {
  if (xml == nullptr)
    return juce::Result::fail("Track XML element is null.");

  const double effectiveRate = (sampleRate > 1000.0) ? sampleRate : 44100.0;
  const juce::int64 maxAllowedSamples =
      static_cast<juce::int64>(kMaxLoopSeconds) *
      static_cast<juce::int64>(effectiveRate);

  outData = TrackProjectData{};
  outData.volume = juce::jlimit(
      0.0f, 1.0f, static_cast<float>(xml->getDoubleAttribute("volume", 0.8)));
  if (!std::isfinite(outData.volume)) outData.volume = 0.8f;

  outData.pan = juce::jlimit(
      -1.0f, 1.0f, static_cast<float>(xml->getDoubleAttribute("pan", 0.0)));
  if (!std::isfinite(outData.pan)) outData.pan = 0.0f;

  outData.inputMonitoring = xml->getBoolAttribute("inputMonitoring", false);
  outData.synchronizedToTempo =
      xml->getBoolAttribute("synchronizedToTempo", true);
  outData.loopLengthInBeats =
      juce::jlimit(1, 128, xml->getIntAttribute("loopLengthInBeats", 16));

  if (auto* audioXml = xml->getChildByName("AudioData")) {
    const juce::String lengthStr =
        audioXml->getStringAttribute("lengthInSamples", "").trim();
    if (lengthStr.isEmpty() || !lengthStr.containsOnly("0123456789-"))
      return juce::Result::fail("Track AudioData has invalid lengthInSamples: '" +
                                lengthStr + "'.");

    const juce::int64 parsedLength = lengthStr.getLargeIntValue();
    if (parsedLength <= 0)
      return juce::Result::fail("Track audio length must be positive (got " +
                                lengthStr + ").");

    if (parsedLength > maxAllowedSamples ||
        parsedLength > std::numeric_limits<int>::max())
      return juce::Result::fail("Track audio length (" + lengthStr +
                                " samples) exceeds maximum allowed (" +
                                juce::String(maxAllowedSamples) + " samples).");

    const juce::String audioBase64 =
        audioXml->getStringAttribute("audioData", "");
    if (audioBase64.isEmpty())
      return juce::Result::fail("Track AudioData is missing audioData payload.");

    juce::MemoryBlock audioData;
    if (!audioData.fromBase64Encoding(audioBase64))
      return juce::Result::fail("Track AudioData has invalid Base64 encoding.");

    const juce::uint64 expectedBytes =
        static_cast<juce::uint64>(parsedLength) * 2ULL * sizeof(float);
    if (static_cast<juce::uint64>(audioData.getSize()) != expectedBytes) {
      return juce::Result::fail(
          "Track AudioData size mismatch: expected " +
          juce::String(static_cast<juce::int64>(expectedBytes)) +
          " bytes, got " +
          juce::String(static_cast<juce::int64>(audioData.getSize())) +
          " bytes.");
    }

    const int numSamples = static_cast<int>(parsedLength);
    outData.audioBuffer.setSize(2, numSamples, false, true, false);
    outData.audioBuffer.clear();
    const float* ptr = static_cast<const float*>(audioData.getData());

    for (int channel = 0; channel < 2; ++channel) {
      float* channelData = outData.audioBuffer.getWritePointer(channel);
      const float* srcData = ptr + (static_cast<size_t>(channel) *
                                    static_cast<size_t>(numSamples));
      for (int i = 0; i < numSamples; ++i) {
        const float s = srcData[i];
        channelData[i] = std::isfinite(s) ? s : 0.0f;
      }
    }

    outData.hasAudio = true;
    outData.lengthInSamples = numSamples;
  }

  return juce::Result::ok();
}

void LoopTrack::applyProjectData(const TrackProjectData& data) {
  clear();

  volume = juce::jlimit(0.0f, 1.0f, data.volume);
  pan = juce::jlimit(-1.0f, 1.0f, data.pan);
  inputMonitoring = data.inputMonitoring;
  synchronizedToTempo = data.synchronizedToTempo;
  initialLoopLengthInBeats = juce::jlimit(1, 128, data.loopLengthInBeats);

  if (data.hasAudio && data.lengthInSamples > 0 &&
      data.audioBuffer.getNumSamples() >= data.lengthInSamples &&
      data.audioBuffer.getNumChannels() >= 2) {
    // Grow the pre-allocated buffer only if the project requires more
    // than the current pre-allocation. Never shrink — shrinking would
    // reintroduce audio-thread realloc risk on the next overdub.
    if (loopBuffer.getNumSamples() < data.lengthInSamples ||
        loopBuffer.getNumChannels() < 2) {
      loopBuffer.setSize(2, data.lengthInSamples, false, true, false);
    }
    loopBuffer.clear();

    for (int channel = 0; channel < 2; ++channel) {
      loopBuffer.copyFrom(channel, 0, data.audioBuffer, channel, 0,
                          data.lengthInSamples);
    }

    loopLengthInSamples = data.lengthInSamples;
    recordedBpm = currentBpm;
    recordedSampleRate = currentSampleRate;
    hasRecordedContent = true;
    firstRecording = false;
    loopFinished = true;
    seamCrossfadeApplied = true;
    captureOriginalLoopSnapshot();
  } else {
    calculateLoopLengthInSamples(currentBpm, currentSampleRate);
  }
}

void LoopTrack::loadFromXml(const juce::XmlElement* xml) {
  TrackProjectData data;
  auto result = parseFromXml(xml, currentSampleRate, data);
  if (result.failed()) {
    juce::Logger::writeToLog("LoopTrack::loadFromXml failed: " +
                             result.getErrorMessage());
    return;
  }
  applyProjectData(data);
}

// Add undo functionality methods

bool LoopTrack::undoLastOverdub() {
  // Check if we have an overdub to undo
  if (!hasLastOverdub) {
    juce::Logger::writeToLog("No overdub to undo");
    return false;
  }

  // Verify consistency
  int expectedMaskSize = loopBuffer.getNumChannels() * loopLengthInSamples;
  if (overdubBackupMask.size() != expectedMaskSize) {
    juce::Logger::writeToLog("Undo failed: mask size mismatch");
    return false;
  }

  // Restore samples based on mask
  for (int channel = 0; channel < loopBuffer.getNumChannels(); ++channel) {
    if (channel < lastOverdubBuffer.getNumChannels()) {
      float* loopData = loopBuffer.getWritePointer(channel);
      const float* overdubData = lastOverdubBuffer.getReadPointer(channel);

      for (int i = 0; i < loopLengthInSamples; ++i) {
        int maskIndex = channel * loopLengthInSamples + i;
        if (overdubBackupMask[maskIndex] == 1) {
          // This sample was modified, restore original
          loopData[i] = overdubData[i];
        }
      }
    }
  }

  // Clear the overdub buffer and reset the flag
  lastOverdubBuffer.clear();
  overdubBackupMask.clear();
  hasLastOverdub = false;

  // Keep original loop snapshot in sync with the restored loop
  if (loopLengthInSamples > 0) {
    captureOriginalLoopSnapshot();
  }

  juce::Logger::writeToLog("Undid last overdub successfully");
  return true;
}

bool LoopTrack::canUndo() const { return hasLastOverdub; }

// Playback control
void LoopTrack::setPlaybackDirection(bool isForward) {
  playForward = isForward;
}

bool LoopTrack::isPlaybackForward() const { return playForward; }

// Method to set playhead
void LoopTrack::setPlayPosition(int newPosition) {
  if (loopLengthInSamples > 0) {
    playPosition = juce::jmax(0, newPosition % loopLengthInSamples);
  } else {
    playPosition = 0;
  }
}

// Read-only access to the loop buffer
const juce::AudioBuffer<float>& LoopTrack::getLoopBuffer() const {
  return loopBuffer;
}

// Get current playback position (intended position before effects)
int LoopTrack::getCurrentPlayPosition() const {
  // Ensure position wraps correctly if somehow set outside bounds externally
  if (loopLengthInSamples > 0) {
    int pos = static_cast<int>(playPosition) % loopLengthInSamples;
    return (pos < 0) ? (pos + loopLengthInSamples) : pos;
  }
  return 0;
}

TrackState LoopTrack::getTrackState() const {
  if (overdubbing.load(std::memory_order_relaxed)) return TrackState::Overdubbing;
  if (recording.load(std::memory_order_relaxed)) return TrackState::Recording;
  if (playing.load(std::memory_order_relaxed)) return TrackState::Playing;
  if (hasRecordedContent.load(std::memory_order_relaxed))
    return TrackState::Stopped;
  return TrackState::Empty;
}

// Get BPM
int LoopTrack::getCurrentBPM() const {
  return currentBpm;  // Assuming you update this when BPM changes
}

int LoopTrack::getRecordedBPM() const { return recordedBpm; }

double LoopTrack::getRecordedSampleRate() const { return recordedSampleRate; }

// Get sample rate
double LoopTrack::getCurrentSampleRate() const { return currentSampleRate; }

void LoopTrack::advancePlayhead(int samplesToAdvance) {
  if (loopLengthInSamples == 0) return;

  // Stretch table must match getPlaybackSegment
  static const double stretchTable[] = {1.0 / 8.0, 1.0 / 4.0, 1.0 / 2.0, 1.0,
                                        2.0,       4.0,       8.0};
  int stretchIdx = static_cast<int>(playbackStretch);
  double stretch =
      (stretchIdx >= 0 && stretchIdx < 7) ? stretchTable[stretchIdx] : 1.0;

  // The increment per output sample in the source buffer
  double readIncrement = stretch;

  double delta = samplesToAdvance * readIncrement;
  if (!playForward) delta = -delta;

  // Advance playPosition as double so fractional stretch increments (< 1.0)
  // are preserved across audio blocks.
  playPosition += delta;

  // Wrap playPosition to buffer length
  while (playPosition < 0.0)
    playPosition += static_cast<double>(loopLengthInSamples);
  while (playPosition >= static_cast<double>(loopLengthInSamples))
    playPosition -= static_cast<double>(loopLengthInSamples);
}

void LoopTrack::captureOriginalLoopSnapshot() {
  const int numChannels = juce::jmin(2, loopBuffer.getNumChannels());
  const int activeLength =
      juce::jmin(loopLengthInSamples, loopBuffer.getNumSamples());
  if (numChannels <= 0 || activeLength <= 0 || currentSampleRate <= 1000.0) {
    return;
  }

  originalLoopBuffer.setSize(numChannels, activeLength, false, false, false);
  for (int ch = 0; ch < numChannels; ++ch) {
    originalLoopBuffer.copyFrom(ch, 0, loopBuffer, ch, 0, activeLength);
  }
  originalLoopLengthInSamples = activeLength;
  originalLoopSampleRate = currentSampleRate;
}

void LoopTrack::resampleLoopToSampleRate(double newRate) {
  if (originalLoopLengthInSamples <= 0 || originalLoopSampleRate <= 1000.0 ||
      newRate <= 1000.0) {
    return;
  }

  const int oldLength = juce::jmax(1, loopLengthInSamples);
  const int srcLen = originalLoopLengthInSamples;
  const int newLength = std::max(
      1, static_cast<int>(std::llround(static_cast<double>(srcLen) *
                                       (newRate / originalLoopSampleRate))));

  if (loopBuffer.getNumSamples() < newLength ||
      loopBuffer.getNumChannels() < originalLoopBuffer.getNumChannels()) {
    loopBuffer.setSize(originalLoopBuffer.getNumChannels(), newLength, false,
                       true, false);
  }
  loopBuffer.clear();

  const int numChannels =
      juce::jmin(loopBuffer.getNumChannels(), originalLoopBuffer.getNumChannels());

  if (std::abs(newRate - originalLoopSampleRate) < 1e-6 &&
      newLength == srcLen) {
    // Switching back to the original sample rate: restore bit-identically.
    for (int ch = 0; ch < numChannels; ++ch) {
      loopBuffer.copyFrom(ch, 0, originalLoopBuffer, ch, 0, srcLen);
    }
  } else {
    // Periodic Catmull-Rom cubic interpolation keeps the loop seam clean and
    // preserves tone frequency across repeated sample-rate switches because
    // we always resample from originalLoopBuffer.
    const double ratio =
        static_cast<double>(srcLen) / static_cast<double>(newLength);
    for (int ch = 0; ch < numChannels; ++ch) {
      const float* src = originalLoopBuffer.getReadPointer(ch);
      float* dst = loopBuffer.getWritePointer(ch);

      for (int i = 0; i < newLength; ++i) {
        const double srcPos = static_cast<double>(i) * ratio;
        const int i1 = static_cast<int>(std::floor(srcPos));
        const float t = static_cast<float>(srcPos - static_cast<double>(i1));

        const int i0 = ((i1 - 1) % srcLen + srcLen) % srcLen;
        const int i1w = ((i1 % srcLen) + srcLen) % srcLen;
        const int i2 = (i1w + 1) % srcLen;
        const int i3 = (i1w + 2) % srcLen;

        const float y0 = src[i0];
        const float y1 = src[i1w];
        const float y2 = src[i2];
        const float y3 = src[i3];

        const float c0 = y1;
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);

        dst[i] = ((c3 * t + c2) * t + c1) * t + c0;
      }
    }
  }

  // Scale playback and record positions proportionally
  const double posScale =
      static_cast<double>(newLength) / static_cast<double>(oldLength);
  int scaledPlayPos = static_cast<int>(std::llround(playPosition * posScale)) %
                      newLength;
  if (scaledPlayPos < 0) scaledPlayPos += newLength;
  playPosition = static_cast<double>(scaledPlayPos);

  recordPosition = static_cast<int>(std::llround(recordPosition * posScale)) %
                   newLength;
  if (recordPosition < 0) recordPosition += newLength;

  loopLengthInSamples = newLength;

  // Clear undo data because sample indices no longer match the old rate
  lastOverdubBuffer.clear();
  overdubBackupMask.clear();
  hasLastOverdub = false;
}

// Fade out the end and fade in the start of the active loop region for
// seamless looping without clicks.
void LoopTrack::applyLoopCrossfade(juce::AudioBuffer<float>& buffer,
                                   double sampleRate,
                                   float crossfadeDurationSecs) {
  const int activeLength =
      juce::jmin(loopLengthInSamples, buffer.getNumSamples());
  if (activeLength <= 1) return;

  int crossfadeSamples = static_cast<int>(sampleRate * crossfadeDurationSecs);
  crossfadeSamples = std::min(crossfadeSamples, activeLength / 2);
  if (crossfadeSamples < 2) return;

  const float denom = static_cast<float>(crossfadeSamples - 1);
  for (int chan = 0; chan < buffer.getNumChannels(); ++chan) {
    float* data = buffer.getWritePointer(chan);
    for (int i = 0; i < crossfadeSamples; ++i) {
      const float gainIn = static_cast<float>(i) / denom;
      const float gainOut = 1.0f - gainIn;

      // Fade in the start of the loop: data[0] becomes 0.0f
      data[i] *= gainIn;
      // Fade out the end of the loop: data[activeLength - 1] becomes 0.0f
      data[activeLength - crossfadeSamples + i] *= gainOut;
    }
  }
}