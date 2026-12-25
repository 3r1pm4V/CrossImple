#include <gtest/gtest.h>

#include <cstdio>
#include <string>

#include "components/themes/DashboardStatsHelpers.h"

namespace {

std::string formatHoursMins(const uint32_t seconds) {
  const uint32_t minutes = (seconds + 30u) / 60u;
  char buf[32];
  if (minutes < 60) {
    snprintf(buf, sizeof(buf), "%lum", static_cast<unsigned long>(minutes));
  } else {
    snprintf(buf, sizeof(buf), "%luh %lum", static_cast<unsigned long>(minutes / 60u),
             static_cast<unsigned long>(minutes % 60u));
  }
  return std::string(buf);
}

TEST(DashboardTimeLeft, PrefersReaderCachedEstimateOverProgressFallback) {
  BookReadingStats stats;
  stats.totalReadingSeconds = 9600;
  stats.estimatedTimeLeftSeconds = 8400;  // 2h 20m from reader WPM estimate

  uint32_t outSeconds = 0;
  bool usedCached = false;
  ASSERT_TRUE(DashboardStatsHelpers::estimatedTimeLeft(stats, 22.0f, outSeconds, &usedCached));
  EXPECT_TRUE(usedCached);
  EXPECT_EQ(outSeconds, 8400u);
  EXPECT_EQ(formatHoursMins(outSeconds), "2h 20m");
}

TEST(DashboardTimeLeft, FallsBackToProgressEstimateWhenCachedIsZero) {
  BookReadingStats stats;
  stats.totalReadingSeconds = 9600;
  stats.estimatedTimeLeftSeconds = 0;

  uint32_t outSeconds = 0;
  bool usedCached = true;
  ASSERT_TRUE(DashboardStatsHelpers::estimatedTimeLeft(stats, 22.0f, outSeconds, &usedCached));
  EXPECT_FALSE(usedCached);
  EXPECT_EQ(formatHoursMins(outSeconds), "9h 27m");
}

}  // namespace
