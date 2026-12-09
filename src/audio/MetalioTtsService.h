#pragma once

#if (FREEINK_DEVICE_METALIO_EINK4 || FREEINK_DEVICE_METALIO_EINK4_PLUS)

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>

// Offline Read-Aloud (TTS) service for Metalio E-Ink 4 powered by lib/vtts + lib/sonic.
// Streams 16 kHz audio to MetalioAudio (Mode 1 Speaker or Mode 2 BT Headset).
class MetalioTtsService {
 public:
  enum class VoiceId : uint8_t {
    ViS = 0,
    ViM,
    ViEnS,
    ViEnM,
    EnS,
    EnM,
    Count,
  };

  static MetalioTtsService& instance();

  bool start(const std::string& pageText);
  void queuePageText(const std::string& pageText);
  bool stop();
  void togglePause();
  void setPaused(bool paused);

  void setVoice(VoiceId voice);
  VoiceId voice() const { return voice_.load(); }
  const char* voiceLabel() const;
  void cycleVoice();

  void setSpeed(float speed);
  float speed() const { return speed_.load(); }
  void cycleSpeed();

  void setVolume(uint8_t percent);
  uint8_t volume() const { return volume_.load(); }

  bool isActive() const { return active_.load(); }
  bool isLoading() const { return loading_.load(); }
  bool isPaused() const { return paused_.load(); }
  bool isStopRequested() const { return stopRequested_.load(); }
  bool takePageFinished();
  std::string lastError() const;

 private:
  MetalioTtsService() = default;
  ~MetalioTtsService() = default;

  static void taskEntry(void* arg);
  void runTask();

  std::atomic<bool> active_{false};
  std::atomic<bool> loading_{false};
  std::atomic<bool> paused_{false};
  std::atomic<bool> stopRequested_{false};
  std::atomic<bool> pageFinished_{false};
  std::atomic<bool> hasNextPage_{false};
  std::atomic<VoiceId> voice_{VoiceId::ViS};
  std::atomic<float> speed_{1.0f};
  std::atomic<uint8_t> volume_{85};

  std::atomic<bool> taskRunning_{false};
  mutable std::mutex mutex_;
  std::string currentText_;
  std::string nextText_;
  std::string error_;
};

#endif  // (FREEINK_DEVICE_METALIO_EINK4 || FREEINK_DEVICE_METALIO_EINK4_PLUS)
