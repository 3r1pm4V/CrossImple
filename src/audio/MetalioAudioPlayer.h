#pragma once

#if (FREEINK_DEVICE_METALIO_EINK4 || FREEINK_DEVICE_METALIO_EINK4_PLUS)

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

// Background MP3 / WAV audio player for Metalio E-Ink 4.
// Supports folder playlist, auto-next, duration tracking, seek by seconds or
// percentage, PSRAM preloading (<= 4 MB), and Mode 1 Speaker / Mode 2 BT Headset.
class MetalioAudioPlayer {
 public:
  static MetalioAudioPlayer& instance();

  bool playFile(const std::string& path);
  bool stop();
  void togglePause();
  void setPaused(bool paused);
  void seekBySeconds(int deltaSeconds);
  void seekToPercent(uint8_t percent);
  bool nextTrack();
  bool prevTrack();
  void setVolume(uint8_t percent);
  void setSpeed(float speed);
  void cycleSpeed();

  bool isActive() const { return active_.load(); }
  bool isPaused() const { return paused_.load(); }
  uint8_t volume() const { return volume_.load(); }
  float speed() const { return speed_.load(); }
  uint32_t elapsedSeconds() const { return elapsedSeconds_.load(); }
  uint32_t totalSeconds() const { return totalSeconds_.load(); }
  uint8_t progressPercent() const { return progressPercent_.load(); }
  uint16_t trackIndex() const { return trackIndex_.load(); }
  uint16_t trackCount() const { return trackCount_.load(); }
  std::string currentPath() const;
  std::string currentTitle() const;
  std::string lastError() const;

 private:
  MetalioAudioPlayer() = default;
  ~MetalioAudioPlayer() = default;

  void buildPlaylist(const std::string& path);
  static void taskEntry(void* arg);
  void runTask();

  std::atomic<bool> active_{false};
  std::atomic<bool> paused_{false};
  std::atomic<bool> stopRequested_{false};
  std::atomic<uint8_t> volume_{80};
  std::atomic<float> speed_{1.0f};
  std::atomic<uint32_t> elapsedSeconds_{0};
  std::atomic<uint32_t> totalSeconds_{0};
  std::atomic<uint8_t> progressPercent_{0};
  std::atomic<uint16_t> trackIndex_{0};
  std::atomic<uint16_t> trackCount_{0};
  std::atomic<int> pendingSeekSec_{0};
  std::atomic<int16_t> pendingSeekPct_{-1};
  std::atomic<int8_t> pendingTrackDelta_{0};

  std::atomic<bool> taskRunning_{false};
  mutable std::mutex stateMutex_;
  std::string path_;
  std::string error_;
  std::vector<std::string> playlist_;
};

#endif  // (FREEINK_DEVICE_METALIO_EINK4 || FREEINK_DEVICE_METALIO_EINK4_PLUS)
