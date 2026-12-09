#include "MetalioAudioPlayer.h"

#if (FREEINK_DEVICE_METALIO_EINK4 || FREEINK_DEVICE_METALIO_EINK4_PLUS)

#include <Arduino.h>
#include <MetalioAudio.h>
#include <driver/i2s_std.h>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <memory>

#include "HalStorage.h"
#include "MetalioPlayback.h"
#include "MetalioTtsService.h"

#define DR_MP3_IMPLEMENTATION
#define DR_MP3_NO_STDIO
#include "dr_mp3.h"

namespace {

bool endsWithIgnoreCase(const std::string& str, const char* suffix) {
  const size_t suffixLen = std::strlen(suffix);
  if (str.size() < suffixLen) return false;
  const size_t offset = str.size() - suffixLen;
  for (size_t i = 0; i < suffixLen; ++i) {
    if (std::tolower(static_cast<unsigned char>(str[offset + i])) !=
        std::tolower(static_cast<unsigned char>(suffix[i]))) {
      return false;
    }
  }
  return true;
}

bool isAudioFile(const std::string& name) {
  return endsWithIgnoreCase(name, ".mp3") || endsWithIgnoreCase(name, ".wav");
}

uint16_t readLe16(const uint8_t* p) { return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8); }
uint32_t readLe32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) | (static_cast<uint32_t>(p[2]) << 16) |
         (static_cast<uint32_t>(p[3]) << 24);
}

struct WavStream {
  HalFile* file = nullptr;
  uint32_t sampleRate = 0;
  uint16_t channels = 0;
  uint32_t dataStart = 0;
  uint32_t dataSize = 0;
  uint32_t consumed = 0;
};

bool parseWav(HalFile& file, WavStream& out) {
  uint8_t header[12];
  if (!file.seekSet(0) || file.read(header, sizeof(header)) != sizeof(header)) return false;
  if (std::memcmp(header, "RIFF", 4) != 0 || std::memcmp(header + 8, "WAVE", 4) != 0) return false;

  bool hasFmt = false;
  uint16_t audioFormat = 0;
  uint16_t bitsPerSample = 0;
  while (file.available() >= 8) {
    uint8_t chunk[8];
    if (file.read(chunk, 8) != 8) break;
    const uint32_t size = readLe32(chunk + 4);
    const uint32_t pos = static_cast<uint32_t>(file.position());
    if (std::memcmp(chunk, "fmt ", 4) == 0 && size >= 16) {
      uint8_t fmt[16];
      if (file.read(fmt, 16) != 16) return false;
      audioFormat = readLe16(fmt);
      out.channels = readLe16(fmt + 2);
      out.sampleRate = readLe32(fmt + 4);
      bitsPerSample = readLe16(fmt + 14);
      hasFmt = (audioFormat == 1 && bitsPerSample == 16 && (out.channels == 1 || out.channels == 2) &&
                out.sampleRate >= 8000 && out.sampleRate <= 48000);
    } else if (std::memcmp(chunk, "data", 4) == 0) {
      out.file = &file;
      out.dataStart = pos;
      out.dataSize = size;
      out.consumed = 0;
      return hasFmt;
    }
    const uint32_t skip = size + (size & 1u);
    if (!file.seekSet(pos + skip)) break;
  }
  return false;
}

size_t mp3ReadCb(void* userData, void* bufferOut, size_t bytesToRead) {
  auto* file = static_cast<HalFile*>(userData);
  const int n = file->read(bufferOut, bytesToRead);
  return n > 0 ? static_cast<size_t>(n) : 0;
}

drmp3_bool32 mp3SeekCb(void* userData, int offset, drmp3_seek_origin origin) {
  auto* file = static_cast<HalFile*>(userData);
  if (origin == DRMP3_SEEK_SET) {
    return file->seekSet(static_cast<uint32_t>(offset)) ? DRMP3_TRUE : DRMP3_FALSE;
  }
  if (origin == DRMP3_SEEK_CUR) {
    const int64_t target = static_cast<int64_t>(file->position()) + offset;
    return (target >= 0 && file->seekSet(static_cast<uint32_t>(target))) ? DRMP3_TRUE : DRMP3_FALSE;
  }
  const int64_t target = static_cast<int64_t>(file->size()) + offset;
  return (target >= 0 && file->seekSet(static_cast<uint32_t>(target))) ? DRMP3_TRUE : DRMP3_FALSE;
}

drmp3_bool32 mp3TellCb(void* userData, drmp3_int64* pCursor) {
  auto* file = static_cast<HalFile*>(userData);
  *pCursor = static_cast<drmp3_int64>(file->position());
  return DRMP3_TRUE;
}

}  // namespace

MetalioAudioPlayer& MetalioAudioPlayer::instance() {
  static MetalioAudioPlayer player;
  return player;
}

std::string MetalioAudioPlayer::currentPath() const {
  std::lock_guard<std::mutex> lock(stateMutex_);
  return path_;
}
std::string MetalioAudioPlayer::lastError() const {
  std::lock_guard<std::mutex> lock(stateMutex_);
  return error_;
}

std::string MetalioAudioPlayer::currentTitle() const {
  std::lock_guard<std::mutex> lock(stateMutex_);
  if (path_.empty()) return "";
  const size_t slash = path_.find_last_of('/');
  return slash == std::string::npos ? path_ : path_.substr(slash + 1);
}

void MetalioAudioPlayer::setVolume(uint8_t percent) {
  if (percent > 100) percent = 100;
  volume_.store(percent);
}

void MetalioAudioPlayer::setSpeed(float speed) {
  if (speed < 0.5f) speed = 0.5f;
  if (speed > 2.5f) speed = 2.5f;
  speed_.store(speed);
}

void MetalioAudioPlayer::cycleSpeed() {
  static constexpr float kSpeeds[] = {1.0f, 1.25f, 1.5f, 2.0f, 0.75f};
  const float cur = speed_.load();
  for (size_t i = 0; i < std::size(kSpeeds); ++i) {
    if (std::abs(cur - kSpeeds[i]) < 0.05f) {
      speed_.store(kSpeeds[(i + 1) % std::size(kSpeeds)]);
      return;
    }
  }
  speed_.store(1.0f);
}

void MetalioAudioPlayer::setPaused(bool paused) { paused_.store(paused); }
void MetalioAudioPlayer::togglePause() { paused_.store(!paused_.load()); }
void MetalioAudioPlayer::seekBySeconds(int deltaSeconds) { pendingSeekSec_.fetch_add(deltaSeconds); }
void MetalioAudioPlayer::seekToPercent(uint8_t percent) {
  if (percent > 100) percent = 100;
  pendingSeekPct_.store(static_cast<int16_t>(percent));
}

bool MetalioAudioPlayer::nextTrack() {
  if (trackCount_.load() <= 1 || !active_.load()) return false;
  pendingTrackDelta_.store(1);
  paused_.store(false);
  return true;
}

bool MetalioAudioPlayer::prevTrack() {
  if (trackCount_.load() <= 1 || !active_.load()) return false;
  pendingTrackDelta_.store(-1);
  paused_.store(false);
  return true;
}

void MetalioAudioPlayer::buildPlaylist(const std::string& path) {
  const size_t slash = path.find_last_of('/');
  const std::string dir = (slash == std::string::npos || slash == 0) ? "/" : path.substr(0, slash);

  std::vector<std::string> tracks;
  HalFile dirFile = Storage.open(dir.c_str());
  if (dirFile) {
    if (dirFile.isDirectory()) {
      char nameBuf[256];
      for (HalFile entry = dirFile.openNextFile(); entry; entry = dirFile.openNextFile()) {
        if (!entry.isDirectory() && entry.getName(nameBuf, sizeof(nameBuf))) {
          std::string name(nameBuf);
          if (name[0] != '.' && isAudioFile(name)) {
            tracks.push_back(dir == "/" ? ("/" + name) : (dir + "/" + name));
          }
        }
        entry.close();
      }
    }
    dirFile.close();
  }

  std::sort(tracks.begin(), tracks.end());
  if (tracks.empty()) tracks.push_back(path);

  uint16_t idx = 0;
  for (size_t i = 0; i < tracks.size(); ++i) {
    if (tracks[i] == path) {
      idx = static_cast<uint16_t>(i);
      break;
    }
  }

  std::lock_guard<std::mutex> lock(stateMutex_);
  playlist_ = std::move(tracks);
  trackIndex_.store(idx);
  trackCount_.store(static_cast<uint16_t>(playlist_.size()));
}

bool MetalioAudioPlayer::stop() {
  std::unique_lock control(metalioPlayback::controlMutex(), std::defer_lock);
  if (!metalioPlayback::lockControl(control)) return false;
  stopRequested_.store(true);
  active_.store(false);
  paused_.store(false);
  if (metalioPlayback::waitForWorker(taskRunning_)) return true;
  std::lock_guard lock(stateMutex_);
  error_ = "Audio stop timed out";
  return false;
}

bool MetalioAudioPlayer::playFile(const std::string& path) {
  std::unique_lock control(metalioPlayback::controlMutex(), std::defer_lock);
  if (!metalioPlayback::lockControl(control)) return false;
  if (!stop() || !MetalioTtsService::instance().stop()) {
    std::lock_guard lock(stateMutex_);
    error_ = "Previous audio still stopping";
    return false;
  }

  {
    std::lock_guard<std::mutex> lock(stateMutex_);
    error_.clear();
    path_ = path;
  }
  elapsedSeconds_.store(0);
  totalSeconds_.store(0);
  progressPercent_.store(0);
  pendingSeekSec_.store(0);
  pendingSeekPct_.store(-1);
  pendingTrackDelta_.store(0);
  paused_.store(false);
  stopRequested_.store(false);

  if (!Storage.exists(path.c_str())) {
    std::lock_guard<std::mutex> lock(stateMutex_);
    error_ = "File not found";
    return false;
  }

  buildPlaylist(path);

  active_.store(true);
  // Publish liveness before creation. The worker may finish before creation returns.
  taskRunning_.store(true);
  BaseType_t created = xTaskCreatePinnedToCoreWithCaps(taskEntry, "metalio_audio", 12288, this, tskIDLE_PRIORITY + 3,
                                                       nullptr, 0, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (created != pdPASS) {
    created = xTaskCreate(taskEntry, "metalio_audio", 12288, this, tskIDLE_PRIORITY + 3, nullptr);
  }
  if (created != pdPASS) {
    taskRunning_.store(false);
    active_.store(false);
    std::lock_guard<std::mutex> lock(stateMutex_);
    error_ = "Audio task failed";
    return false;
  }
  return true;
}

void MetalioAudioPlayer::taskEntry(void* arg) {
  auto* self = static_cast<MetalioAudioPlayer*>(arg);
  self->runTask();
  self->active_.store(false);
  self->taskRunning_.store(false);
  vTaskDelete(nullptr);
}

void MetalioAudioPlayer::runTask() {
  auto setErr = [&](const char* msg) {
    std::lock_guard<std::mutex> lock(stateMutex_);
    error_ = msg;
  };

  constexpr size_t kInFrames = 512;
  constexpr size_t kOutFrames = 256;
  int16_t* pcmIn = static_cast<int16_t*>(heap_caps_malloc(kInFrames * 2 * sizeof(int16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  int16_t* pcm16k = static_cast<int16_t*>(heap_caps_malloc(kOutFrames * 2 * sizeof(int16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  int16_t* sonicOut = static_cast<int16_t*>(heap_caps_malloc(kOutFrames * 4 * sizeof(int16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  int32_t* i2sOut = static_cast<int32_t*>(heap_caps_malloc(kOutFrames * 4 * 2 * sizeof(int32_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  auto freeBuffers = [&]() {
    if (i2sOut) heap_caps_free(i2sOut);
    if (sonicOut) heap_caps_free(sonicOut);
    if (pcm16k) heap_caps_free(pcm16k);
    if (pcmIn) heap_caps_free(pcmIn);
  };
  if (!pcmIn || !pcm16k || !sonicOut || !i2sOut) {
    setErr("Out of PSRAM");
    freeBuffers();
    return;
  }

  if (!freeink::metalio::acquireAudio(this, false)) {
    setErr("Audio hardware busy");
    freeBuffers();
    return;
  }
  if (!freeink::metalio::startAudio(this, false)) {
    freeink::metalio::releaseAudio(this, false);
    setErr("Audio hardware busy");
    freeBuffers();
    return;
  }

  metalioPlayback::Output output(freeink::metalio::audioChannel(this, false), 2, sonicOut, i2sOut,
                                 kOutFrames * 2, stopRequested_);
  bool ampOn = false;
  bool i2sPaused = false;
  auto setAmp = [&](bool on) {
    if (ampOn != on && freeink::metalio::setPlaybackAmplifier(this, on)) ampOn = on;
  };

  while (!stopRequested_.load()) {
    const std::string pathCopy = currentPath();
    elapsedSeconds_.store(0);
    totalSeconds_.store(0);
    progressPercent_.store(0);
    pendingSeekSec_.store(0);
    pendingSeekPct_.store(-1);

    HalFile file;
    if (!Storage.openFileForRead("AUDIO", pathCopy.c_str(), file)) {
      setErr("Cannot open file");
      break;
    }

    const bool isMp3 = endsWithIgnoreCase(pathCopy, ".mp3");
    const bool isWav = endsWithIgnoreCase(pathCopy, ".wav");
    if (!isMp3 && !isWav) {
      setErr("Unsupported format");
      file.close();
      break;
    }

    constexpr size_t kMaxPsramPreloadBytes = 4u * 1024u * 1024u;
    const uint32_t fileSize = static_cast<uint32_t>(file.size());
    uint8_t* psramData = nullptr;
    if (fileSize > 0 && fileSize <= kMaxPsramPreloadBytes) {
      psramData = static_cast<uint8_t*>(heap_caps_malloc(fileSize, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
      if (psramData) {
        size_t totalRead = 0;
        while (totalRead < fileSize && !stopRequested_.load()) {
          const int n = file.read(psramData + totalRead, std::min<size_t>(16384, fileSize - totalRead));
          if (n <= 0) break;
          totalRead += static_cast<size_t>(n);
        }
        if (totalRead == fileSize) {
          file.close();
        } else {
          heap_caps_free(psramData);
          psramData = nullptr;
          file.seekSet(0);
        }
      }
    }

    auto cleanupSource = [&]() {
      if (psramData) {
        heap_caps_free(psramData);
        psramData = nullptr;
      }
      if (file.isOpen()) file.close();
    };

    if (stopRequested_.load()) {
      cleanupSource();
      break;
    }

    std::unique_ptr<drmp3> mp3;
    WavStream wav{};
    uint32_t srcRate = 16000;
    uint16_t channels = 1;
    uint32_t psramOffset = 0;
    uint64_t totalSrcFrames = 0;

    if (isMp3) {
      mp3.reset(new (std::nothrow) drmp3());
      const bool ok = mp3 && (psramData ? drmp3_init_memory(mp3.get(), psramData, fileSize, nullptr)
                                        : drmp3_init(mp3.get(), mp3ReadCb, mp3SeekCb, mp3TellCb, nullptr, &file, nullptr));
      if (!ok) {
        setErr("Invalid MP3");
        cleanupSource();
        break;
      }
      srcRate = mp3->sampleRate;
      channels = static_cast<uint16_t>(mp3->channels);
      if (srcRate == 0 || channels == 0 || channels > 2) {
        setErr("Unsupported MP3");
        drmp3_uninit(mp3.get());
        cleanupSource();
        break;
      }
      if (psramData) {
        totalSrcFrames = drmp3_get_pcm_frame_count(mp3.get());
        drmp3_seek_to_pcm_frame(mp3.get(), 0);
      } else {
        totalSrcFrames = static_cast<uint64_t>((static_cast<uint64_t>(fileSize) * srcRate) / 16000ULL);
      }
      totalSeconds_.store(static_cast<uint32_t>(totalSrcFrames / srcRate));
    } else {
      if (psramData) {
        if (fileSize < 44 || std::memcmp(psramData, "RIFF", 4) != 0 || std::memcmp(psramData + 8, "WAVE", 4) != 0) {
          setErr("Invalid WAV");
          cleanupSource();
          break;
        }
        uint32_t pos = 12;
        bool hasFmt = false;
        bool hasData = false;
        while (pos + 8 <= fileSize) {
          const uint32_t sz = readLe32(psramData + pos + 4);
          const uint32_t body = pos + 8;
          if (body + sz > fileSize) break;
          if (std::memcmp(psramData + pos, "fmt ", 4) == 0 && sz >= 16) {
            const uint16_t fmt = readLe16(psramData + body);
            channels = readLe16(psramData + body + 2);
            srcRate = readLe32(psramData + body + 4);
            const uint16_t bits = readLe16(psramData + body + 14);
            hasFmt = (fmt == 1 && bits == 16 && (channels == 1 || channels == 2) && srcRate >= 8000 && srcRate <= 48000);
          } else if (std::memcmp(psramData + pos, "data", 4) == 0) {
            wav.dataStart = body;
            wav.dataSize = sz;
            wav.consumed = 0;
            psramOffset = body;
            hasData = true;
            break;
          }
          pos = body + sz + (sz & 1u);
        }
        if (!hasFmt || !hasData) {
          setErr("Invalid WAV");
          cleanupSource();
          break;
        }
      } else {
        if (!parseWav(file, wav)) {
          setErr("Invalid WAV");
          cleanupSource();
          break;
        }
        srcRate = wav.sampleRate;
        channels = wav.channels;
      }
      const uint32_t frameBytes = static_cast<uint32_t>(channels) * 2u;
      totalSrcFrames = frameBytes > 0 ? (wav.dataSize / frameBytes) : 0;
      totalSeconds_.store(static_cast<uint32_t>(totalSrcFrames / srcRate));
    }

    const uint32_t stepQ16 = static_cast<uint32_t>((static_cast<uint64_t>(srcRate) << 16) / freeink::metalio::AUDIO_RATE);
    uint32_t phaseQ16 = 0;
    size_t inAvail = 0;
    size_t inIndex = 0;
    int16_t prevL = 0;
    int16_t prevR = 0;
    uint64_t playedOutFrames = 0;
    bool trackSwitchRequested = false;

    while (!stopRequested_.load()) {
      if (pendingTrackDelta_.load() != 0) {
        trackSwitchRequested = true;
        break;
      }
      if (paused_.load()) {
        if (!i2sPaused) {
          setAmp(false);
          output.drainSilence();
          if (!freeink::metalio::stopAudio(this, false)) {
            setErr("Cannot pause audio output");
            break;
          }
          i2sPaused = true;
        }
        vTaskDelay(pdMS_TO_TICKS(30));
        continue;
      }
      if (i2sPaused) {
        if (!freeink::metalio::startAudio(this, false)) {
          setErr("Cannot resume audio output");
          break;
        }
        i2sPaused = false;
      }
      setAmp(true);

      const int16_t seekPct = pendingSeekPct_.exchange(-1);
      const int seekSec = pendingSeekSec_.exchange(0);
      if (seekPct >= 0 || seekSec != 0) {
        output.discard();
        uint64_t targetSrcFrame = 0;
        if (seekPct >= 0 && totalSrcFrames > 0) {
          targetSrcFrame = (totalSrcFrames * static_cast<uint64_t>(seekPct)) / 100ULL;
        } else {
          const int64_t curSrc = static_cast<int64_t>((playedOutFrames * srcRate) / freeink::metalio::AUDIO_RATE);
          const int64_t nextSrc = std::max<int64_t>(0, curSrc + static_cast<int64_t>(seekSec) * srcRate);
          targetSrcFrame = totalSrcFrames > 0 ? std::min<uint64_t>(totalSrcFrames, static_cast<uint64_t>(nextSrc))
                                              : static_cast<uint64_t>(nextSrc);
        }
        if (mp3) {
          drmp3_seek_to_pcm_frame(mp3.get(), targetSrcFrame);
        } else {
          const uint32_t frameBytes = static_cast<uint32_t>(channels) * 2u;
          const uint32_t byteOffset =
              static_cast<uint32_t>(std::min<uint64_t>(wav.dataSize, targetSrcFrame * frameBytes));
          if (psramData) {
            psramOffset = wav.dataStart + byteOffset;
          } else {
            file.seekSet(wav.dataStart + byteOffset);
          }
          wav.consumed = byteOffset;
        }
        playedOutFrames = (targetSrcFrame * freeink::metalio::AUDIO_RATE) / srcRate;
        elapsedSeconds_.store(static_cast<uint32_t>(playedOutFrames / freeink::metalio::AUDIO_RATE));
        inAvail = 0;
        inIndex = 0;
        phaseQ16 = 0;
      }

      auto refillInput = [&]() -> bool {
        if (mp3) {
          const drmp3_uint64 readFrames = drmp3_read_pcm_frames_s16(mp3.get(), kInFrames, pcmIn);
          inAvail = static_cast<size_t>(readFrames);
          inIndex = 0;
          return inAvail > 0;
        }
        const uint32_t frameBytes = static_cast<uint32_t>(channels) * 2u;
        const uint32_t remain = wav.dataSize - wav.consumed;
        if (remain < frameBytes) return false;
        const uint32_t toRead = std::min<uint32_t>(remain, static_cast<uint32_t>(kInFrames) * frameBytes);
        if (psramData) {
          std::memcpy(pcmIn, psramData + psramOffset, toRead);
          psramOffset += toRead;
          wav.consumed += toRead;
          inAvail = static_cast<size_t>(toRead) / frameBytes;
        } else {
          const int n = file.read(pcmIn, toRead);
          if (n <= 0) return false;
          wav.consumed += static_cast<uint32_t>(n);
          inAvail = static_cast<size_t>(n) / frameBytes;
        }
        inIndex = 0;
        return inAvail > 0;
      };

      size_t outCount = 0;
      while (outCount < kOutFrames) {
        while (inIndex >= inAvail) {
          if (!refillInput()) break;
        }
        if (inIndex >= inAvail) break;

        const int16_t curL = pcmIn[inIndex * channels];
        const int16_t curR = (channels == 2) ? pcmIn[inIndex * 2 + 1] : curL;

        const int32_t frac = static_cast<int32_t>(phaseQ16 & 0xFFFFu);
        pcm16k[outCount * 2] = static_cast<int16_t>(prevL + (((curL - prevL) * frac) >> 16));
        pcm16k[outCount * 2 + 1] = static_cast<int16_t>(prevR + (((curR - prevR) * frac) >> 16));
        ++outCount;

        phaseQ16 += stepQ16;
        while (phaseQ16 >= 0x10000u) {
          phaseQ16 -= 0x10000u;
          prevL = curL;
          prevR = curR;
          ++inIndex;
          if (inIndex >= inAvail) {
            if (!refillInput()) break;
          }
        }
      }

      if (outCount == 0) break;

      if (!output.play(pcm16k, outCount, speed_.load(), volume_.load())) {
        if (!stopRequested_.load()) setErr("Audio output failed");
        break;
      }

      playedOutFrames += outCount;
      elapsedSeconds_.store(static_cast<uint32_t>(playedOutFrames / freeink::metalio::AUDIO_RATE));
      if (totalSrcFrames > 0) {
        const uint64_t curSrc = (playedOutFrames * srcRate) / freeink::metalio::AUDIO_RATE;
        progressPercent_.store(static_cast<uint8_t>(std::min<uint64_t>(100, (curSrc * 100) / totalSrcFrames)));
      }
    }

    if (!stopRequested_.load() && !trackSwitchRequested && lastError().empty() && !output.flush(volume_.load())) {
      if (!stopRequested_.load()) setErr("Audio output failed");
    }
    output.discard();

    if (mp3) drmp3_uninit(mp3.get());
    cleanupSource();

    if (stopRequested_.load() || !lastError().empty()) break;

    const int8_t delta = trackSwitchRequested ? pendingTrackDelta_.exchange(0) : 1;
    std::lock_guard<std::mutex> lock(stateMutex_);
    if (playlist_.size() <= 1 && !trackSwitchRequested) break;
    const int n = static_cast<int>(playlist_.size());
    int nextIdx = (static_cast<int>(trackIndex_.load()) + delta) % n;
    if (nextIdx < 0) nextIdx += n;
    trackIndex_.store(static_cast<uint16_t>(nextIdx));
    path_ = playlist_[nextIdx];
  }

  if (stopRequested_.load() || !lastError().empty()) setAmp(false);
  if (!i2sPaused && !output.drainSilence() && !stopRequested_.load() && lastError().empty()) {
    setErr("Audio drain failed");
  }
  freeink::metalio::releaseAudio(this, false);
  freeBuffers();
}

#endif  // (FREEINK_DEVICE_METALIO_EINK4 || FREEINK_DEVICE_METALIO_EINK4_PLUS)
