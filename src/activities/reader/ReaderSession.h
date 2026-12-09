#pragma once

#include <cstdint>

// Fixed-scalar active-reading summary. The owner reports turn outcomes before
// render and completed pages after render; no allocation or I/O occurs here.
class ReaderSession {
 public:
  void noteTurn(bool forward, bool succeeded);
  void onRenderComplete(uint32_t monotonicMs, int64_t trustedEpoch, int progressBp);
  void setRenderedPageWords(uint32_t count) { renderedWords = count; }
  void reset();

  uint32_t wordsRead() const { return words; }
  uint32_t wordReadingSeconds() const { return wordSeconds; }
  static constexpr uint16_t wordsPerMinute(const uint32_t words, const uint32_t seconds) {
    if (words == 0 || seconds == 0) return 0;
    const uint64_t rounded = (static_cast<uint64_t>(words) * 60 + seconds / 2) / seconds;
    return rounded > UINT16_MAX ? UINT16_MAX : static_cast<uint16_t>(rounded);
  }

  bool isEmitWorthy() const { return startEpoch > 0 && duration >= 10 && endTime() > startEpoch; }
  int64_t startTime() const { return startEpoch; }
  int64_t endTime() const { return startEpoch > 0 ? startEpoch + duration : 0; }
  uint32_t durationSeconds() const { return duration; }
  uint16_t startProgressBp() const { return startProgress; }
  uint16_t endProgressBp() const { return endProgress; }

 private:
  static uint16_t clampProgress(int progressBp);

  // A render that reports no page must not credit the previous page as read.
  static constexpr uint32_t NO_RENDERED_PAGE = UINT32_MAX;

  int64_t anchorEpoch = 0;
  int64_t startEpoch = 0;
  uint32_t anchorMs = 0;
  uint32_t duration = 0;
  uint32_t anchorWords = 0;
  uint32_t renderedWords = NO_RENDERED_PAGE;
  uint32_t words = 0;
  uint32_t wordSeconds = 0;
  uint16_t anchorProgress = 0;
  uint16_t startProgress = 0;
  uint16_t endProgress = 0;
  bool hasAnchor = false;
  bool pendingForward = false;
};
