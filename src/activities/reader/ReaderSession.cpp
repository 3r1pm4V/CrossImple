#include "ReaderSession.h"

#include <algorithm>

namespace {
constexpr uint32_t MIN_DWELL_SECONDS = 2;
constexpr uint32_t MAX_DWELL_SECONDS = 1800;
}  // namespace

uint16_t ReaderSession::clampProgress(const int progressBp) {
  return static_cast<uint16_t>(std::clamp(progressBp, 0, 10000));
}

void ReaderSession::noteTurn(const bool forward, const bool succeeded) { pendingForward = forward && succeeded; }

void ReaderSession::onRenderComplete(const uint32_t monotonicMs, const int64_t trustedEpoch, const int progressBp) {
  const uint16_t progress = clampProgress(progressBp);
  if (pendingForward && hasAnchor) {
    const uint32_t elapsedSeconds = (monotonicMs - anchorMs) / 1000;
    if (renderedWords != NO_RENDERED_PAGE && anchorWords != 0 &&
        elapsedSeconds >= MIN_DWELL_SECONDS && elapsedSeconds <= MAX_DWELL_SECONDS) {
      words += std::min(anchorWords, UINT32_MAX - words);
      wordSeconds += std::min(elapsedSeconds, UINT32_MAX - wordSeconds);
    }
    if (anchorEpoch > 0 && elapsedSeconds >= MIN_DWELL_SECONDS) {
      const uint32_t contribution = std::min(elapsedSeconds, MAX_DWELL_SECONDS);
      if (duration == 0) {
        startEpoch = anchorEpoch;
        startProgress = anchorProgress;
        endProgress = anchorProgress;
      }
      duration += contribution;
      endProgress = std::max(endProgress, progress);
    }
  }

  anchorMs = monotonicMs;
  anchorEpoch = trustedEpoch;
  anchorProgress = progress;
  anchorWords = renderedWords == NO_RENDERED_PAGE ? 0 : renderedWords;
  renderedWords = NO_RENDERED_PAGE;
  hasAnchor = true;
  pendingForward = false;
}

void ReaderSession::reset() {
  anchorMs = 0;
  anchorEpoch = 0;
  startEpoch = 0;
  duration = 0;
  anchorWords = 0;
  renderedWords = NO_RENDERED_PAGE;
  words = 0;
  wordSeconds = 0;
  anchorProgress = 0;
  startProgress = 0;
  endProgress = 0;
  hasAnchor = false;
  pendingForward = false;
}
