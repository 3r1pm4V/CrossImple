#include "MetalioTtsService.h"

#if (FREEINK_DEVICE_METALIO_EINK4 || FREEINK_DEVICE_METALIO_EINK4_PLUS)

#include <Arduino.h>
#include <MetalioAudio.h>
#include <driver/i2s_std.h>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <vtts.h>
#include <vtts_lex.h>
#include <vtts_par.h>
#include <vtts_runtime.h>
#include <vtts_text.h>

#include <algorithm>
#include <cmath>
#include <cstring>

#include "HalStorage.h"
#include "MetalioPlayback.h"
#include "MetalioAudioPlayer.h"

namespace {

struct VoiceMeta {
  const char* label;
  const char* file;
  float calibration;
  float gainDb;
  const char* mode;
};

constexpr VoiceMeta kVoices[] = {
    {"Vi (S)", "/voices/vtts-vien-nu10-s-v0.11.q8.vtts", 1.00f, 4.8f, "vi"},
    {"Vi (M)", "/voices/vtts-vien-nu10-m-v0.11.q8.vtts", 1.00f, 4.0f, "vi"},
    {"Vi+En (S)", "/voices/vtts-vien-nuen-s-v0.13.q8.vtts", 1.00f, -4.0f, "auto"},
    {"Vi+En (M)", "/voices/vtts-vien-nuen-m-v0.13.q8.vtts", 1.00f, -4.0f, "auto"},
    {"En (S)", "/voices/vtts-en-nuen-s-v0.11.q8.vtts", 1.49f, 12.5f, "en"},
    {"En (M)", "/voices/vtts-en-nuen-m-v0.11.q8.vtts", 1.47f, 11.0f, "en"},
};

constexpr const char* kLexiconFile = "/voices/lex_en.bin";
constexpr int kStreamIds = VTTS_TEXT_MAX_IDS;
constexpr int kChunkFrames = 128;
constexpr int kFirstChunkFrames = 12;
constexpr size_t kFastScratchBytes = 40 * 1024;
constexpr size_t kMinInternalFree = 48 * 1024;
constexpr size_t kPcmRingSamples = 64 * 1024;  // 128 KB PSRAM (~4 s at 16 kHz mono)
constexpr size_t kTtsMaxIn = 1024;

uint8_t* allocPsramAligned(const size_t bytes, const bool zero = false) {
  auto* ptr = static_cast<uint8_t*>(heap_caps_aligned_alloc(16, bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (ptr && zero) std::memset(ptr, 0, bytes);
  return ptr;
}

uint8_t* readSdFileToPsram(const char* path, size_t& outSize, const std::atomic<bool>& stop) {
  outSize = 0;
  HalFile f;
  if (!Storage.openFileForRead("TTS", path, f)) return nullptr;
  const size_t sz = static_cast<size_t>(f.size());
  if (sz == 0) {
    f.close();
    return nullptr;
  }
  uint8_t* buf = allocPsramAligned(sz);
  if (!buf) {
    f.close();
    return nullptr;
  }
  size_t total = 0;
  while (total < sz && !stop.load()) {
    const int n = f.read(buf + total, std::min<size_t>(16384, sz - total));
    if (n <= 0) break;
    total += static_cast<size_t>(n);
  }
  f.close();
  if (total != sz) {
    heap_caps_free(buf);
    return nullptr;
  }
  outSize = sz;
  return buf;
}

struct PcmRing {
  int16_t* data = nullptr;
  size_t capacity = 0;
  std::atomic<size_t> head{0};
  std::atomic<size_t> tail{0};
  std::atomic<bool> synthDone{false};
  std::atomic<bool> flushReq{false};
  std::atomic<bool> flushDone{false};
  std::atomic<bool> outError{false};
  std::atomic<bool> outRunning{false};

  size_t availableRead() const {
    const size_t h = head.load(std::memory_order_acquire);
    const size_t t = tail.load(std::memory_order_relaxed);
    return (h >= t) ? (h - t) : (capacity - t + h);
  }

  size_t availableWrite() const {
    return capacity - 1 - availableRead();
  }

  size_t push(const int16_t* src, size_t count) {
    const size_t avail = availableWrite();
    const size_t n = std::min(count, avail);
    if (n == 0) return 0;
    size_t h = head.load(std::memory_order_relaxed);
    const size_t first = std::min(n, capacity - h);
    std::memcpy(data + h, src, first * sizeof(int16_t));
    if (n > first) {
      std::memcpy(data, src + first, (n - first) * sizeof(int16_t));
    }
    head.store((h + n) % capacity, std::memory_order_release);
    return n;
  }

  size_t pop(int16_t* dst, size_t maxCount) {
    const size_t avail = availableRead();
    const size_t n = std::min(maxCount, avail);
    if (n == 0) return 0;
    size_t t = tail.load(std::memory_order_relaxed);
    const size_t first = std::min(n, capacity - t);
    std::memcpy(dst, data + t, first * sizeof(int16_t));
    if (n > first) {
      std::memcpy(dst + first, data, (n - first) * sizeof(int16_t));
    }
    tail.store((t + n) % capacity, std::memory_order_release);
    return n;
  }
};

struct TtsOutTaskCtx {
  MetalioTtsService* service = nullptr;
  PcmRing* ring = nullptr;
  metalioPlayback::Output* output = nullptr;
  int16_t* popBuf = nullptr;
  bool ampOn = false;

  void setAmp(bool on) {
    if (ampOn == on) return;
    if (freeink::metalio::setPlaybackAmplifier(service, on)) ampOn = on;
  }
};

void ttsOutTaskEntry(void* arg) {
  auto* outCtx = static_cast<TtsOutTaskCtx*>(arg);
  auto* svc = outCtx->service;
  auto* ring = outCtx->ring;
  bool i2sPaused = false;
  while (!svc->isStopRequested() && !ring->outError.load()) {
    if (svc->isPaused()) {
      outCtx->setAmp(false);
      if (!i2sPaused) {
        outCtx->output->drainSilence();
        if (!freeink::metalio::stopAudio(svc, false)) {
          ring->outError.store(true);
          break;
        }
        i2sPaused = true;
      }
      if (ring->synthDone.load(std::memory_order_acquire) && ring->availableRead() == 0) {
        break;
      }
      vTaskDelay(pdMS_TO_TICKS(25));
      continue;
    }
    if (i2sPaused) {
      if (!freeink::metalio::startAudio(svc, false)) {
        ring->outError.store(true);
        break;
      }
      i2sPaused = false;
    }

    const size_t n = ring->pop(outCtx->popBuf, kTtsMaxIn);
    if (n > 0) {
      outCtx->setAmp(true);
      if (!outCtx->output->play(outCtx->popBuf, n, svc->speed(), svc->volume())) {
        ring->outError.store(true);
        break;
      }
      continue;
    }

    if (ring->flushReq.load(std::memory_order_acquire)) {
      if (!outCtx->output->flush(svc->volume()) || !outCtx->output->drainSilence()) {
        ring->outError.store(true);
        break;
      }
      outCtx->setAmp(false);
      ring->flushReq.store(false, std::memory_order_release);
      ring->flushDone.store(true, std::memory_order_release);
      continue;
    }

    if (ring->synthDone.load(std::memory_order_acquire)) {
      break;
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
  outCtx->setAmp(false);
  ring->outRunning.store(false, std::memory_order_release);
  vTaskDelete(nullptr);
}

struct TtsStreamCtx {
  MetalioTtsService* service = nullptr;
  vtts_model* model = nullptr;
  uint8_t* arena = nullptr;
  size_t arenaBytes = 0;
  int16_t* mono16k = nullptr;
  PcmRing* ring = nullptr;
  float lengthScale = 1.0f;
  float gainLinear = 1.0f;
  uint32_t stepQ16 = 0x10000u;
  uint32_t phaseQ16 = 0;
  int16_t prevSample = 0;
  bool aborted = false;
  int chunks = 0;
};

int onVttsPcm(const float* pcm, long count, void* user) {
  auto* ctx = static_cast<TtsStreamCtx*>(user);
  auto* svc = ctx->service;
  auto* ring = ctx->ring;
  if (!svc->isActive() || svc->isStopRequested() || ring->outError.load()) {
    ctx->aborted = true;
    return 1;
  }

  long idx = 0;
  while (idx < count) {
    if (!svc->isActive() || svc->isStopRequested() || ring->outError.load()) {
      ctx->aborted = true;
      return 1;
    }
    size_t outCount = 0;
    while (idx < count && outCount < kTtsMaxIn) {
      float s = pcm[idx] * ctx->gainLinear * 32767.0f;
      if (s > 32767.0f) s = 32767.0f;
      if (s < -32768.0f) s = -32768.0f;
      const int16_t cur = static_cast<int16_t>(s);

      if (ctx->stepQ16 == 0x10000u) {
        ctx->mono16k[outCount++] = cur;
        ++idx;
      } else {
        const int32_t frac = static_cast<int32_t>(ctx->phaseQ16 & 0xFFFFu);
        ctx->mono16k[outCount++] = static_cast<int16_t>(ctx->prevSample + (((cur - ctx->prevSample) * frac) >> 16));
        ctx->phaseQ16 += ctx->stepQ16;
        while (ctx->phaseQ16 >= 0x10000u) {
          ctx->phaseQ16 -= 0x10000u;
          ctx->prevSample = cur;
          ++idx;
          if (idx >= count) break;
        }
      }
    }

    size_t pushed = 0;
    while (pushed < outCount) {
      if (!svc->isActive() || svc->isStopRequested() || ring->outError.load()) {
        ctx->aborted = true;
        return 1;
      }
      const size_t n = ring->push(ctx->mono16k + pushed, outCount - pushed);
      pushed += n;
      if (pushed < outCount) {
        vTaskDelay(pdMS_TO_TICKS(15));
      }
    }
  }
  vTaskDelay(1);
  return 0;
}

int onVttsIds(const int32_t* ids, int count, void* user) {
  auto* ctx = static_cast<TtsStreamCtx*>(user);
  if (ctx->aborted || !ctx->service->isActive()) {
    ctx->aborted = true;
    return 1;
  }
  const int first = (ctx->chunks++ == 0) ? kFirstChunkFrames : kChunkFrames;
  const long res = vtts_synthesize_stream_ex(ctx->model, ids, count, ctx->lengthScale, first, kChunkFrames,
                                             onVttsPcm, ctx, ctx->arena, ctx->arenaBytes);
  if (res < 0) {
    ctx->aborted = true;
    return 1;
  }
  return ctx->aborted ? 1 : 0;
}

}  // namespace

MetalioTtsService& MetalioTtsService::instance() {
  static MetalioTtsService svc;
  return svc;
}

const char* MetalioTtsService::voiceLabel() const {
  const uint8_t idx = static_cast<uint8_t>(voice_.load());
  return kVoices[idx < static_cast<uint8_t>(VoiceId::Count) ? idx : 0].label;
}

void MetalioTtsService::setVoice(VoiceId voice) { voice_.store(voice); }

void MetalioTtsService::cycleVoice() {
  const uint8_t next = (static_cast<uint8_t>(voice_.load()) + 1) % static_cast<uint8_t>(VoiceId::Count);
  voice_.store(static_cast<VoiceId>(next));
}

void MetalioTtsService::setSpeed(float speed) {
  if (speed < 0.75f) speed = 0.75f;
  if (speed > 2.0f) speed = 2.0f;
  speed_.store(speed);
}

void MetalioTtsService::cycleSpeed() {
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

void MetalioTtsService::setVolume(uint8_t percent) {
  if (percent > 100) percent = 100;
  volume_.store(percent);
}

void MetalioTtsService::setPaused(bool paused) { paused_.store(paused); }
void MetalioTtsService::togglePause() { paused_.store(!paused_.load()); }

bool MetalioTtsService::takePageFinished() { return pageFinished_.exchange(false) && active_.load(); }

std::string MetalioTtsService::lastError() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return error_;
}

void MetalioTtsService::queuePageText(const std::string& pageText) {
  std::lock_guard<std::mutex> lock(mutex_);
  nextText_ = pageText;
  hasNextPage_.store(true);
}

bool MetalioTtsService::stop() {
  std::unique_lock control(metalioPlayback::controlMutex(), std::defer_lock);
  if (!metalioPlayback::lockControl(control)) return false;
  stopRequested_.store(true);
  active_.store(false);
  paused_.store(false);
  pageFinished_.store(false);
  hasNextPage_.store(false);
  if (metalioPlayback::waitForWorker(taskRunning_)) return true;
  std::lock_guard lock(mutex_);
  error_ = "TTS stop timed out";
  return false;
}

bool MetalioTtsService::start(const std::string& pageText) {
  std::unique_lock control(metalioPlayback::controlMutex(), std::defer_lock);
  if (!metalioPlayback::lockControl(control)) return false;
  if (!stop() || !MetalioAudioPlayer::instance().stop()) {
    std::lock_guard lock(mutex_);
    error_ = "Previous audio still stopping";
    return false;
  }

  if (!Storage.exists("/")) {
    std::lock_guard<std::mutex> lock(mutex_);
    error_ = "Storage busy";
    return false;
  }

  {
    std::lock_guard<std::mutex> lock(mutex_);
    currentText_ = pageText;
    nextText_.clear();
    error_.clear();
  }
  hasNextPage_.store(false);
  pageFinished_.store(false);
  paused_.store(false);
  stopRequested_.store(false);
  loading_.store(true);
  active_.store(true);
  // Publish liveness before creation. The worker may finish before creation returns.
  taskRunning_.store(true);

  // Pin synthesis to Core 0 so it runs in parallel with vtts_par (Core 1) and
  // avoids starving the UI/render loop on Core 1.
  BaseType_t created = xTaskCreatePinnedToCoreWithCaps(taskEntry, "metalio_tts", 20480, this, tskIDLE_PRIORITY + 2,
                                                       nullptr, 0, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (created != pdPASS) {
    created = xTaskCreatePinnedToCore(taskEntry, "metalio_tts", 20480, this, tskIDLE_PRIORITY + 2, nullptr, 0);
  }
  if (created != pdPASS) {
    taskRunning_.store(false);
    active_.store(false);
    loading_.store(false);
    std::lock_guard<std::mutex> lock(mutex_);
    error_ = "TTS task failed";
    return false;
  }
  return true;
}

void MetalioTtsService::taskEntry(void* arg) {
  auto* self = static_cast<MetalioTtsService*>(arg);
  self->runTask();
  self->loading_.store(false);
  self->active_.store(false);
  self->taskRunning_.store(false);
  vTaskDelete(nullptr);
}

void MetalioTtsService::runTask() {
  auto setErr = [&](const char* msg) {
    std::lock_guard<std::mutex> lock(mutex_);
    error_ = msg;
  };

  const uint8_t vIdx = static_cast<uint8_t>(voice_.load());
  const VoiceMeta& vMeta = kVoices[vIdx < static_cast<uint8_t>(VoiceId::Count) ? vIdx : 0];

  size_t modelSize = 0;
  uint8_t* modelBuf = readSdFileToPsram(vMeta.file, modelSize, stopRequested_);
  if (!modelBuf) {
    if (!stopRequested_.load()) setErr("Missing /voices/ model");
    return;
  }

  auto* model = reinterpret_cast<vtts_model*>(allocPsramAligned(sizeof(vtts_model), true));
  auto* ws = reinterpret_cast<vtts_text_ws*>(allocPsramAligned(sizeof(vtts_text_ws), true));
  const size_t rtBytes = vtts_runtime_bytes();
  uint8_t* rtBuf = rtBytes > 0 ? allocPsramAligned(rtBytes, true) : nullptr;

  size_t lexSize = 0;
  uint8_t* lexBuf = nullptr;
  vtts_lex lex{};
  bool hasLex = false;
  if (std::strcmp(vMeta.mode, "vi") != 0) {
    lexBuf = readSdFileToPsram(kLexiconFile, lexSize, stopRequested_);
    if (lexBuf && vtts_lex_init(&lex, lexBuf, lexSize) == 0) {
      hasLex = true;
    }
  }

  uint8_t* arena = nullptr;
  size_t arenaBytes = 0;
  uint8_t* fastScratch = nullptr;
  int16_t* mono16k = nullptr;
  int16_t* outPopBuf = nullptr;
  int16_t* ringBuf = nullptr;
  int16_t* sonicBuf = nullptr;
  int32_t* i2sOut = nullptr;
  bool parOk = false;

  auto cleanupAll = [&]() {
    vtts_set_fast_scratch(nullptr, 0);
    if (parOk) vtts_par_deinit();
    vtts_runtime_bind(nullptr, 0);
    if (i2sOut) heap_caps_free(i2sOut);
    if (sonicBuf) heap_caps_free(sonicBuf);
    if (ringBuf) heap_caps_free(ringBuf);
    if (outPopBuf) heap_caps_free(outPopBuf);
    if (mono16k) heap_caps_free(mono16k);
    if (fastScratch) heap_caps_free(fastScratch);
    if (arena) heap_caps_free(arena);
    if (rtBuf) heap_caps_free(rtBuf);
    if (lexBuf) heap_caps_free(lexBuf);
    if (ws) heap_caps_free(ws);
    if (model) heap_caps_free(model);
    if (modelBuf) heap_caps_free(modelBuf);
  };

  if (!model || !ws || (rtBytes > 0 && !rtBuf) || vtts_init(model, modelBuf, modelSize) != 0 || model->sample_rate <= 0) {
    setErr("TTS model init failed");
    cleanupAll();
    return;
  }

  if (rtBuf && vtts_runtime_bind(rtBuf, rtBytes) != 0) {
    setErr("TTS runtime failed");
    cleanupAll();
    return;
  }

  vtts_lang lang{};
  if (vtts_text_lang_for(vtts_token_set(model), vMeta.mode, &lang) != 0) {
    setErr("Unsupported voice mode");
    cleanupAll();
    return;
  }

  arenaBytes = vtts_stream_arena_bytes(model, kStreamIds, kChunkFrames);
  arena = arenaBytes > 0 ? allocPsramAligned(arenaBytes) : nullptr;
  if (!arena) {
    setErr("TTS out of PSRAM");
    cleanupAll();
    return;
  }

  parOk = (vtts_par_init() == 0);
  if (parOk) vtts_par_enable(1);

  if (heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) >= kFastScratchBytes + kMinInternalFree &&
      heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) >= kFastScratchBytes) {
    fastScratch = static_cast<uint8_t*>(
        heap_caps_aligned_alloc(16, kFastScratchBytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    if (fastScratch) vtts_set_fast_scratch(fastScratch, kFastScratchBytes);
  }

  mono16k = reinterpret_cast<int16_t*>(allocPsramAligned(kTtsMaxIn * 2 * sizeof(int16_t)));
  outPopBuf = reinterpret_cast<int16_t*>(allocPsramAligned(kTtsMaxIn * sizeof(int16_t)));
  ringBuf = reinterpret_cast<int16_t*>(allocPsramAligned(kPcmRingSamples * sizeof(int16_t)));
  sonicBuf = reinterpret_cast<int16_t*>(allocPsramAligned(kTtsMaxIn * 4 * sizeof(int16_t)));
  i2sOut = reinterpret_cast<int32_t*>(allocPsramAligned(kTtsMaxIn * 4 * 2 * sizeof(int32_t)));
  if (!mono16k || !outPopBuf || !ringBuf || !sonicBuf || !i2sOut) {
    setErr("TTS out of PSRAM");
    cleanupAll();
    return;
  }

  if (stopRequested_.load()) {
    cleanupAll();
    return;
  }
  if (!freeink::metalio::acquireAudio(this, false)) {
    setErr("Audio hardware busy");
    cleanupAll();
    return;
  }
  if (!freeink::metalio::startAudio(this, false)) {
    freeink::metalio::releaseAudio(this, false);
    setErr("Audio hardware busy");
    cleanupAll();
    return;
  }

  metalioPlayback::Output output(freeink::metalio::audioChannel(this, false), 1, sonicBuf, i2sOut,
                                 kTtsMaxIn * 4, stopRequested_);

  PcmRing ring;
  ring.data = ringBuf;
  ring.capacity = kPcmRingSamples;
  ring.outRunning.store(true);

  TtsOutTaskCtx outCtx{};
  outCtx.service = this;
  outCtx.ring = &ring;
  outCtx.output = &output;
  outCtx.popBuf = outPopBuf;

  BaseType_t outCreated = xTaskCreatePinnedToCoreWithCaps(ttsOutTaskEntry, "metalio_tts_out", 6144, &outCtx,
                                                          tskIDLE_PRIORITY + 4, nullptr, 0,
                                                          MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (outCreated != pdPASS) {
    outCreated = xTaskCreatePinnedToCore(ttsOutTaskEntry, "metalio_tts_out", 6144, &outCtx,
                                         tskIDLE_PRIORITY + 4, nullptr, 0);
  }
  if (outCreated != pdPASS) {
    ring.outRunning.store(false);
    freeink::metalio::releaseAudio(this, false);
    setErr("TTS output task failed");
    cleanupAll();
    return;
  }

  TtsStreamCtx ctx{};
  ctx.service = this;
  ctx.model = model;
  ctx.arena = arena;
  ctx.arenaBytes = arenaBytes;
  ctx.mono16k = mono16k;
  ctx.ring = &ring;
  ctx.lengthScale = vMeta.calibration;
  ctx.gainLinear = std::pow(10.0f, vMeta.gainDb / 20.0f);
  ctx.stepQ16 = static_cast<uint32_t>((static_cast<uint64_t>(model->sample_rate) << 16) / freeink::metalio::AUDIO_RATE);

  vtts_text_opts opts{};
  opts.lang = lang;
  opts.lex = hasLex ? &lex : nullptr;

  loading_.store(false);

  while (!stopRequested_.load() && active_.load() && !ring.outError.load()) {
    std::string text;
    {
      std::lock_guard<std::mutex> lock(mutex_);
      text = std::move(currentText_);
      currentText_.clear();
    }

    if (!text.empty()) {
      ctx.aborted = false;
      ctx.chunks = 0;
      vtts_text_to_ids_ex(text.c_str(), ws, &opts, onVttsIds, &ctx);
      if (!ctx.aborted && !stopRequested_.load() && !ring.outError.load()) {
        ring.flushDone.store(false, std::memory_order_release);
        ring.flushReq.store(true, std::memory_order_release);
        while (!ring.flushDone.load(std::memory_order_acquire) && !stopRequested_.load() &&
               ring.outRunning.load(std::memory_order_acquire)) {
          vTaskDelay(pdMS_TO_TICKS(15));
        }
        if (ring.outError.load()) ctx.aborted = true;
      }
    }

    if (stopRequested_.load() || !active_.load() || ctx.aborted || ring.outError.load()) break;

    pageFinished_.store(true);
    // Wait up to 10 seconds for EpubReaderActivity to turn page / load next chapter & queue text.
    const unsigned long waitStart = millis();
    while (!hasNextPage_.load() && !stopRequested_.load() && active_.load() && !ring.outError.load() &&
           (millis() - waitStart < 10000)) {
      vTaskDelay(pdMS_TO_TICKS(20));
    }
    if (!hasNextPage_.exchange(false)) break;

    std::lock_guard<std::mutex> lock(mutex_);
    currentText_ = std::move(nextText_);
    nextText_.clear();
  }

  ring.synthDone.store(true, std::memory_order_release);
  while (ring.outRunning.load(std::memory_order_acquire)) {
    vTaskDelay(pdMS_TO_TICKS(10));
  }
  freeink::metalio::releaseAudio(this, false);
  output.discard();
  if ((ctx.aborted || ring.outError.load()) && !stopRequested_.load()) setErr("TTS playback failed");
  cleanupAll();
}

#endif  // (FREEINK_DEVICE_METALIO_EINK4 || FREEINK_DEVICE_METALIO_EINK4_PLUS)
