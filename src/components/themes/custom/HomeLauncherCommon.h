#pragma once

#include <GfxRenderer.h>
#include <cstdint>
#include <string>
#include <vector>

#include "RecentBooksStore.h"
#include "components/UITheme.h"

struct HomeLauncherData {
  int screenW = 480;
  int screenH = 800;
  Rect contentRect{0, 0, 480, 724};
  Rect dockRect{16, 732, 448, 54};

  uint16_t year = 2026;
  uint8_t month = 12;
  uint8_t day = 18;
  uint8_t hour = 8;
  uint8_t minute = 41;
  uint8_t weekday = 5;  // 0 = Sunday .. 6 = Saturday
  bool clockValid = false;

  int batteryPercent = 100;

  const RecentBook* book = nullptr;
  uint32_t currentPage = 0;
  uint32_t totalPages = 0;
  float progressPercent = 0.0f;

  uint32_t todayMinutes = 0;
  uint32_t last7DaysMinutes[7] = {};
  uint32_t last7DaysTotalMinutes = 0;
  char last7DaysShort[7][4] = {};      // e.g. "T6", "CN"
  char last7DaysDate[7][12] = {};      // e.g. "T6 11/12"
  int selectedSlot = 3;
};

class HomeLauncherLayout {
 public:
  virtual ~HomeLauncherLayout() = default;
  virtual void home_draw_full(const GfxRenderer& renderer, const HomeLauncherData& data) = 0;
  virtual void home_tick_minute(const GfxRenderer& renderer, const HomeLauncherData& data) = 0;
  virtual void home_on_data_changed(const GfxRenderer& renderer, const HomeLauncherData& data) = 0;
};

namespace home_launcher {

void* allocPsram(size_t bytes);
void freePsram(void* ptr);

void setCurrentBookPages(uint32_t currentPage, uint32_t totalPages);
void invalidateStatsCache();
uint32_t computeStateTag(const HomeLauncherData& data);
HomeLauncherData buildHomeLauncherData(const GfxRenderer& renderer, const std::vector<RecentBook>& recentBooks,
                                       float progressPercent, int selectedSlot);

const char* vietnameseWeekdayUpper(uint8_t weekday);
const char* vietnameseWeekdayShort(uint8_t weekday);
std::string cleanAuthorName(const std::string& raw);

// PSRAM static background cache for a layout's contentRect (1-bit packed MSB-first).
class PsramBgCache {
 public:
  ~PsramBgCache();
  bool matches(int w, int h, uint32_t tag) const;
  bool ensureAllocated(int w, int h, uint32_t tag);
  bool captureFromFramebuffer(const GfxRenderer& renderer, int w, int h, uint32_t tag);
  bool blitToFramebuffer(const GfxRenderer& renderer) const;
  void release();

 private:
  uint8_t* buffer_ = nullptr;
  size_t bytes_ = 0;
  int width_ = 0;
  int height_ = 0;
  uint32_t tag_ = 0;
};

// PSRAM + SD (.cov) 1-bit dithered cover cache.
class PsramCoverCache {
 public:
  ~PsramCoverCache();
  // Returns 1bpp packed MSB-first bitmap (0 = black, 1 = white), rowStride = (w + 7) / 8.
  const uint8_t* getOrBuild1BitCover(const std::string& coverBmpPath, int targetW, int targetH, int& outStride,
                                       const std::string& bookPath = {});
  void draw1BitCover(const GfxRenderer& renderer, const std::string& coverBmpPath, int x, int y, int targetW,
                     int targetH, const std::string& bookPath = {});
  void release();

 private:
  uint8_t* buffer_ = nullptr;
  size_t bytes_ = 0;
  size_t capacity_ = 0;
  int width_ = 0;
  int height_ = 0;
  uint64_t hash_ = 0;
};

}  // namespace home_launcher
