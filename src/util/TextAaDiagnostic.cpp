#include "TextAaDiagnostic.h"

#if CROSSINK_TEXT_AA_TRACE

#include <Arduino.h>
#include <HalStorage.h>
#include <Logging.h>

#include <atomic>
#include <cstdio>

namespace {
constexpr char LOG_PATH[] = "/aa_log.txt";
constexpr size_t MAX_LOG_BYTES = 64 * 1024;
std::atomic<const char*> activeDriver{"unknown"};
std::atomic<bool> driverEligible{false};
std::atomic<bool> driverReady{false};
std::atomic<unsigned> waveformCount{0};
std::atomic<unsigned long> waveformMs{0};
std::atomic<bool> waveformBusy{false};
std::atomic<int> grayPixels{-1};
}

extern "C" void crossinkAaTraceDriver(const char* name, bool eligible, bool ready) {
  activeDriver.store(name);
  driverEligible.store(eligible);
  driverReady.store(ready);
}

extern "C" void crossinkAaTraceWaveform(unsigned long elapsedMs, bool busy, int grayPixelCount) {
  waveformMs.store(elapsedMs);
  waveformBusy.store(busy);
  grayPixels.store(grayPixelCount);
  ++waveformCount;
}

namespace TextAaDiagnostic {

Page::Page(const char* reader, bool textGray, bool images, bool enabled, bool fast, bool inverted, bool queued,
           bool combined, bool deferred, int countdown)
    : reader(reader),
      textGray(textGray),
      images(images),
      enabled(enabled),
      fast(fast),
      inverted(inverted),
      queued(queued),
      combined(combined),
      deferred(deferred),
      countdown(countdown),
      waveformBefore(waveformCount.load()) {}

Page::~Page() {
  const bool ranWaveform = waveformCount.load() != waveformBefore;
  const char* waveform = !ranWaveform ? "none" : waveformBusy.load() ? "busy" : "complete";
  char line[256];
  const int bytes = snprintf(
      line, sizeof(line),
      "ms=%lu driver=%s eligible=%d ready=%d reader=%s text=%d images=%d textAA=%d fast=%d inverted=%d queued=%d "
      "combined=%d deferred=%d countdown=%d waveform=%s wait_ms=%lu gray_pixels=%d\r\n",
      millis(), activeDriver.load(), driverEligible.load(), driverReady.load(), reader, textGray, images, enabled,
      fast, inverted, queued, combined, deferred, countdown, waveform, ranWaveform ? waveformMs.load() : 0UL,
      ranWaveform ? grayPixels.load() : -1);
  if (bytes <= 0 || static_cast<size_t>(bytes) >= sizeof(line)) return;

  auto file = Storage.open(LOG_PATH, O_WRONLY | O_CREAT | O_APPEND);
  if (!file) {
    LOG_ERR("AA", "Could not open %s", LOG_PATH);
    return;
  }
  const size_t length = static_cast<size_t>(bytes);
  if (file.size() <= MAX_LOG_BYTES - length &&
      (file.write(line, length) != length || !file.sync())) {
    LOG_ERR("AA", "Could not save %s", LOG_PATH);
  }
}

}  // namespace TextAaDiagnostic

#endif
