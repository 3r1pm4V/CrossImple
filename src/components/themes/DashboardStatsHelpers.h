#pragma once

#include <cstdint>

#include "activities/reader/BookReadingStats.h"

namespace DashboardStatsHelpers {

inline bool fallbackEstimatedTimeLeft(const BookReadingStats& stats, const float progressPercent, uint32_t& seconds) {
  seconds = 0;
  if (progressPercent <= 0.0f || progressPercent >= 100.0f || stats.totalReadingSeconds < 120) {
    return false;
  }
  const float progress = progressPercent / 100.0f;
  const float estimate = (static_cast<float>(stats.totalReadingSeconds) * (1.0f - progress)) / progress;
  if (estimate <= 0.0f) {
    return false;
  }
  seconds = static_cast<uint32_t>(estimate + 0.5f);
  return seconds > 0;
}

/**
 * Prefer the reader's pace-based `estimatedTimeLeftSeconds` when available; fall
 * back to the progress-based estimate only when the cached value is 0.
 */
inline bool estimatedTimeLeft(const BookReadingStats& stats, const float progressPercent, uint32_t& seconds,
                              bool* usedCached = nullptr) {
  if (stats.estimatedTimeLeftSeconds > 0) {
    seconds = stats.estimatedTimeLeftSeconds;
    if (usedCached != nullptr) *usedCached = true;
    return true;
  }
  if (usedCached != nullptr) *usedCached = false;
  return fallbackEstimatedTimeLeft(stats, progressPercent, seconds);
}

}  // namespace DashboardStatsHelpers
