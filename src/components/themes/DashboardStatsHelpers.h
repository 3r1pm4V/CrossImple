#pragma once

#include <I18n.h>
#include <I18nKeys.h>

#include <cstdint>
#include <cstdio>

#include "activities/reader/BookReadingStats.h"
#include "activities/reader/GlobalReadingStats.h"
#include "activities/reader/ReadingStatsUtils.h"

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

/** Single source of truth for reading streak calculation across all themes and stats views. */
inline uint16_t computeReadingStreakDays(const GlobalReadingStats* globalStats) {
  if (globalStats == nullptr) {
    return 0;
  }
  ReadingStatsDateTime today{};
  return getCurrentLocalReadingStatsDateTime(today) ? globalStats->currentReadingStreak(&today.date) : 0;
}

inline void formatReadingStreakLabel(const GlobalReadingStats* globalStats, char* buf, const size_t len) {
  if (!buf || len == 0) {
    return;
  }
  const uint16_t streak = computeReadingStreakDays(globalStats);
  if (streak == 0) {
    snprintf(buf, len, "%s", tr(STR_STATS_NO_STREAK));
    return;
  }
  snprintf(buf, len, tr(STR_STATS_DAY_STREAK_FORMAT), static_cast<unsigned>(streak));
}

}  // namespace DashboardStatsHelpers
