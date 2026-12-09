#pragma once

#if (FREEINK_DEVICE_METALIO_EINK4 || FREEINK_DEVICE_METALIO_EINK4_PLUS)

#include <MetalioAudio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <sonic.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>

namespace metalioPlayback {

// Only control calls take this lock. Workers can finish while start/stop waits.
inline std::recursive_mutex& controlMutex() {
  static std::recursive_mutex mutex;
  return mutex;
}

inline constexpr TickType_t kControlTimeout = pdMS_TO_TICKS(2000);

inline bool lockControl(std::unique_lock<std::recursive_mutex>& lock) {
  const TickType_t start = xTaskGetTickCount();
  while (!lock.try_lock()) {
    if (xTaskGetTickCount() - start >= kControlTimeout) return false;
    vTaskDelay(TickType_t{1});
  }
  return true;
}

inline bool waitForWorker(const std::atomic<bool>& running) {
  const TickType_t start = xTaskGetTickCount();
  while (running.load()) {
    if (xTaskGetTickCount() - start >= kControlTimeout) return false;
    vTaskDelay(std::max<TickType_t>(1, pdMS_TO_TICKS(10)));
  }
  return true;
}

class Output {
 public:
  Output(i2s_chan_handle_t tx, int channels, int16_t* sonicBuffer, int32_t* outputBuffer, size_t capacity,
         const std::atomic<bool>& stop)
      : tx_(tx), channels_(channels), sonicBuffer_(sonicBuffer), outputBuffer_(outputBuffer), capacity_(capacity),
        stop_(stop) {}
  ~Output() { discard(); }
  Output(const Output&) = delete;
  Output& operator=(const Output&) = delete;

  bool play(int16_t* samples, size_t frames, float speed, uint8_t volume) {
    if (std::abs(speed - 1.0f) < 0.05f) speed = 1.0f;
    if (stream_ && speed != speed_) {
      if (!flush(volume)) return false;
      if (speed == 1.0f) discard();
    }
    if (speed == 1.0f) return writeSamples(samples, frames, volume);
    if (!stream_) stream_ = sonicCreateStream(freeink::metalio::AUDIO_RATE, channels_);
    if (!stream_) return false;
    speed_ = speed;
    sonicSetSpeed(stream_, speed_);
    return sonicWriteShortToStream(stream_, samples, static_cast<int>(frames)) &&
           readSonic(volume);
  }

  bool flush(uint8_t volume) {
    return !stream_ || (sonicFlushStream(stream_) && readSonic(volume));
  }

  // A seek or explicit skip invalidates buffered samples from the old position.
  void discard() {
    if (stream_) sonicDestroyStream(stream_);
    stream_ = nullptr;
  }

  bool drainSilence() {
    // Writing a full DMA ring of zeros makes earlier PCM leave the queue before disable.
    size_t frames = freeink::metalio::TX_DMA_FRAMES;
    std::fill_n(outputBuffer_, capacity_ * 2, 0);
    while (frames > 0) {
      const size_t count = std::min(frames, capacity_);
      if (!write(count, true)) return false;
      frames -= count;
    }
    return true;
  }

 private:
  bool readSonic(uint8_t volume) {
    for (;;) {
      if (stop_.load()) return false;
      const int frames = sonicReadShortFromStream(stream_, sonicBuffer_, static_cast<int>(capacity_));
      if (frames == 0) return true;
      if (!writeSamples(sonicBuffer_, frames, volume)) return false;
    }
  }

  bool writeSamples(const int16_t* samples, size_t frames, uint8_t volume) {
    for (size_t i = 0; i < frames; ++i) {
      outputBuffer_[i * 2] = freeink::metalio::outputSample(samples[i * channels_], volume);
      outputBuffer_[i * 2 + 1] = freeink::metalio::outputSample(samples[i * channels_ + channels_ - 1], volume);
    }
    return write(frames, false);
  }

  bool write(size_t frames, bool draining) {
    constexpr uint32_t kWriteTimeoutMs = 40;
    const auto* bytes = reinterpret_cast<const uint8_t*>(outputBuffer_);
    size_t remaining = frames * 2 * sizeof(*outputBuffer_);
    // I2S accepts milliseconds. Cap retries even if the driver reports success with no progress.
    const TickType_t started = xTaskGetTickCount();
    while (remaining != 0) {
      if ((!draining && stop_.load()) || xTaskGetTickCount() - started >= pdMS_TO_TICKS(200)) return false;
      size_t written = 0;
      const esp_err_t result = i2s_channel_write(tx_, bytes, remaining, &written, kWriteTimeoutMs);
      if (written > remaining || (result != ESP_OK && result != ESP_ERR_TIMEOUT)) return false;
      if (written == 0) {
        if (draining) return false;
        vTaskDelay(TickType_t{1});
      }
      bytes += written;
      remaining -= written;
    }
    return true;
  }

  i2s_chan_handle_t tx_;
  int channels_;
  int16_t* sonicBuffer_;
  int32_t* outputBuffer_;
  size_t capacity_;
  const std::atomic<bool>& stop_;
  sonicStream stream_ = nullptr;
  float speed_ = 1.0f;
};

}  // namespace metalioPlayback

#endif
