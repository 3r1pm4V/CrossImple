#include "HomeLauncherCommon.h"

#include <Bitmap.h>
#include <BitmapHelpers.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <HalClock.h>
#include <HalPowerManager.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

#if defined(ESP_PLATFORM)
#include <esp_heap_caps.h>
#endif

#include "CrossPointSettings.h"
#include "activities/reader/DailyReadingStats.h"
#include "activities/reader/ReadingStatsUtils.h"

namespace home_launcher {

namespace {
std::atomic<uint32_t> gCurrentBookPage{0};
std::atomic<uint32_t> gCurrentBookTotalPages{0};
std::atomic<uint32_t> gStatsGeneration{1};

struct CachedWeekStats {
  uint32_t todayIdx = 0;
  uint32_t fetchedAtMs = 0;
  uint32_t generation = 0;
  Language lang = Language::EN;
  bool valid = false;
  uint32_t todayMinutes = 0;
  uint32_t last7DaysMinutes[7] = {};
  uint32_t last7DaysTotalMinutes = 0;
  char last7DaysShort[7][4] = {};
  char last7DaysDate[7][12] = {};
};
CachedWeekStats gCachedStats;

uint64_t fnv1a64(const std::string& s, const int w, const int h) {
  uint64_t hash = 14695981039346656037ULL;
  for (const unsigned char c : s) {
    hash ^= c;
    hash *= 1099511628211ULL;
  }
  hash ^= static_cast<uint64_t>(w);
  hash *= 1099511628211ULL;
  hash ^= static_cast<uint64_t>(h);
  hash *= 1099511628211ULL;
  hash ^= 0x5632ULL;  // v2 salt: invalidate v1 bottom-up cover cache
  hash *= 1099511628211ULL;
  return hash;
}
}  // namespace

void* allocPsram(const size_t bytes) {
  if (bytes == 0) return nullptr;
#if defined(ESP_PLATFORM)
  void* ptr = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM);
  if (ptr) return ptr;
#endif
  return std::malloc(bytes);
}

void freePsram(void* ptr) {
  if (ptr) std::free(ptr);
}

void setCurrentBookPages(const uint32_t currentPage, const uint32_t totalPages) {
  gCurrentBookPage.store(currentPage, std::memory_order_relaxed);
  gCurrentBookTotalPages.store(totalPages, std::memory_order_relaxed);
}

void invalidateStatsCache() { gStatsGeneration.fetch_add(1, std::memory_order_relaxed); }

uint32_t computeStateTag(const HomeLauncherData& d) {
  uint32_t h = 2166136261u;
  auto mix = [&](const uint32_t v) {
    h ^= v;
    h *= 16777619u;
  };
  mix(static_cast<uint32_t>(d.screenW));
  mix(static_cast<uint32_t>(d.screenH));
  mix(static_cast<uint32_t>(d.year));
  mix(static_cast<uint32_t>(d.month));
  mix(static_cast<uint32_t>(d.day));
  mix(static_cast<uint32_t>(d.hour));
  mix(static_cast<uint32_t>(d.minute));
  mix(static_cast<uint32_t>(d.clockValid ? 1 : 0));
  mix(static_cast<uint32_t>(d.batteryPercent));
  mix(d.currentPage);
  mix(d.totalPages);
  mix(d.todayMinutes);
  mix(d.last7DaysTotalMinutes);
  mix(static_cast<uint32_t>(d.progressPercent + 0.5f));
  mix(static_cast<uint32_t>(I18N.getLanguage()));
  if (d.book) {
    for (const unsigned char c : d.book->path) mix(c);
    for (const unsigned char c : d.book->coverBmpPath) mix(c);
  }
  return h ? h : 1u;
}

const char* vietnameseWeekdayUpper(const uint8_t weekday) {
  if (I18N.getLanguage() == Language::VI) {
    static constexpr const char* kViNames[7] = {
        "CHỦ NHẬT", "THỨ HAI", "THỨ BA", "THỨ TƯ", "THỨ NĂM", "THỨ SÁU", "THỨ BẢY",
    };
    return kViNames[weekday % 7];
  }
  static constexpr const char* kEnNames[7] = {
      "SUNDAY", "MONDAY", "TUESDAY", "WEDNESDAY", "THURSDAY", "FRIDAY", "SATURDAY",
  };
  return kEnNames[weekday % 7];
}

const char* vietnameseWeekdayShort(const uint8_t weekday) {
  if (I18N.getLanguage() == Language::VI) {
    static constexpr const char* kViShort[7] = {"CN", "T2", "T3", "T4", "T5", "T6", "T7"};
    return kViShort[weekday % 7];
  }
  static constexpr const char* kEnShort[7] = {"Su", "Mo", "Tu", "We", "Th", "Fr", "Sa"};
  return kEnShort[weekday % 7];
}

std::string cleanAuthorName(const std::string& raw) {
  if (raw.empty()) return {};
  size_t cut = raw.size();
  const size_t pParen = raw.find('(');
  if (pParen != std::string::npos) cut = std::min(cut, pParen);
  const size_t pDash = raw.find(" — ");
  if (pDash != std::string::npos) cut = std::min(cut, pDash);
  const size_t pHyphen = raw.find(" - ");
  if (pHyphen != std::string::npos) cut = std::min(cut, pHyphen);
  while (cut > 0 && (raw[cut - 1] == ' ' || raw[cut - 1] == '\t' || raw[cut - 1] == ',')) {
    --cut;
  }
  return cut > 0 ? raw.substr(0, cut) : raw;
}

HomeLauncherData buildHomeLauncherData(const GfxRenderer& renderer, const std::vector<RecentBook>& recentBooks,
                                       const float progressPercent, const int selectedSlot) {
  HomeLauncherData d;
  d.screenW = renderer.getScreenWidth();
  d.screenH = renderer.getScreenHeight();

  constexpr int kDockH = 54;
  constexpr int kDockBottomPad = 14;
  constexpr int kDockSidePad = 16;
  const int dockY = d.screenH - kDockH - kDockBottomPad;
  d.dockRect = Rect{kDockSidePad, dockY, d.screenW - kDockSidePad * 2, kDockH};
  d.contentRect = Rect{0, 0, d.screenW, std::max(1, dockY - 6)};

  // Clock & date + reading stats unified through getCurrentLocalDailyReadingDateTime (same timezone & date boundary)
  ReadingStatsDateTime localNow;
  if (getCurrentLocalDailyReadingDateTime(localNow)) {
    d.year = localNow.date.year;
    d.month = localNow.date.month;
    d.day = localNow.date.day;
    d.hour = localNow.hour;
    d.minute = localNow.minute;

    std::tm wdayTm{};
    wdayTm.tm_year = static_cast<int>(localNow.date.year) - 1900;
    wdayTm.tm_mon = static_cast<int>(localNow.date.month) - 1;
    wdayTm.tm_mday = static_cast<int>(localNow.date.day);
    wdayTm.tm_hour = 12;
    const std::time_t wdayEpoch = std::mktime(&wdayTm);
    std::tm wdayLocal{};
    if (localtime_r(&wdayEpoch, &wdayLocal) != nullptr) {
      d.weekday = static_cast<uint8_t>(wdayLocal.tm_wday);
    }
    d.clockValid = true;
  }

  d.batteryPercent = std::clamp<int>(powerManager.getBatteryPercentage(), 0, 100);
  d.book = recentBooks.empty() ? nullptr : &recentBooks[0];
  d.currentPage = gCurrentBookPage.load(std::memory_order_relaxed);
  d.totalPages = gCurrentBookTotalPages.load(std::memory_order_relaxed);
  d.progressPercent = std::clamp(progressPercent, 0.0f, 100.0f);
  d.selectedSlot = selectedSlot;

  // Reading stats: today + 7 recent days (cached for 15s to avoid 24-32 SD opens on dock repaints)
  if (d.clockValid) {
    const uint32_t todayIdx = readingStatsDayIndex(localNow.date);
    const uint32_t nowMs = millis();
    const uint32_t gen = gStatsGeneration.load(std::memory_order_relaxed);
    const Language curLang = I18N.getLanguage();
    const bool cacheHit = gCachedStats.valid && gCachedStats.generation == gen && gCachedStats.lang == curLang &&
                          gCachedStats.todayIdx == todayIdx && (nowMs - gCachedStats.fetchedAtMs) < 15000U;
    if (!cacheHit) {
      gCachedStats.todayIdx = todayIdx;
      gCachedStats.fetchedAtMs = nowMs;
      gCachedStats.generation = gen;
      gCachedStats.lang = curLang;
      gCachedStats.valid = true;
      gCachedStats.todayMinutes = 0;
      gCachedStats.last7DaysTotalMinutes = 0;

      uint32_t todaySec = 0;
      if (DailyReadingStats::secondsFor(todayIdx, todaySec)) {
        gCachedStats.todayMinutes = todaySec / 60U;
      }

      std::tm baseTm{};
      baseTm.tm_year = static_cast<int>(localNow.date.year) - 1900;
      baseTm.tm_mon = static_cast<int>(localNow.date.month) - 1;
      baseTm.tm_mday = static_cast<int>(localNow.date.day);
      baseTm.tm_hour = 12;
      const std::time_t baseEpoch = std::mktime(&baseTm);

      for (int i = 0; i < 7; ++i) {
        const int daysBack = 6 - i;
        uint32_t sec = 0;
        gCachedStats.last7DaysMinutes[i] =
            (todayIdx >= static_cast<uint32_t>(daysBack) && DailyReadingStats::secondsFor(todayIdx - daysBack, sec))
                ? (sec / 60U)
                : 0U;
        gCachedStats.last7DaysTotalMinutes += gCachedStats.last7DaysMinutes[i];

        const std::time_t dayEpoch = baseEpoch - static_cast<std::time_t>(daysBack) * 86400;
        std::tm dayTm{};
        if (localtime_r(&dayEpoch, &dayTm) != nullptr) {
          const char* wd = vietnameseWeekdayShort(static_cast<uint8_t>(dayTm.tm_wday));
          std::snprintf(gCachedStats.last7DaysShort[i], sizeof(gCachedStats.last7DaysShort[i]), "%s", wd);
          std::snprintf(gCachedStats.last7DaysDate[i], sizeof(gCachedStats.last7DaysDate[i]), "%s %02d/%02d", wd,
                        dayTm.tm_mday, dayTm.tm_mon + 1);
        } else {
          std::snprintf(gCachedStats.last7DaysShort[i], sizeof(gCachedStats.last7DaysShort[i]), "N%d", i + 1);
          std::snprintf(gCachedStats.last7DaysDate[i], sizeof(gCachedStats.last7DaysDate[i]), "--/--");
        }
      }
    }

    d.todayMinutes = gCachedStats.todayMinutes;
    d.last7DaysTotalMinutes = gCachedStats.last7DaysTotalMinutes;
    std::memcpy(d.last7DaysMinutes, gCachedStats.last7DaysMinutes, sizeof(d.last7DaysMinutes));
    std::memcpy(d.last7DaysShort, gCachedStats.last7DaysShort, sizeof(d.last7DaysShort));
    std::memcpy(d.last7DaysDate, gCachedStats.last7DaysDate, sizeof(d.last7DaysDate));
  } else {
    static constexpr const char* kFallbackShort[7] = {"T6", "T7", "CN", "T2", "T3", "T4", "T5"};
    for (int i = 0; i < 7; ++i) {
      std::snprintf(d.last7DaysShort[i], sizeof(d.last7DaysShort[i]), "%s", kFallbackShort[i]);
      std::snprintf(d.last7DaysDate[i], sizeof(d.last7DaysDate[i]), "%s --/--", kFallbackShort[i]);
    }
  }

  return d;
}

// --- PsramBgCache ---

PsramBgCache::~PsramBgCache() { release(); }

void PsramBgCache::release() {
  freePsram(buffer_);
  buffer_ = nullptr;
  bytes_ = 0;
  width_ = 0;
  height_ = 0;
  tag_ = 0;
}

bool PsramBgCache::matches(const int w, const int h, const uint32_t tag) const {
  return buffer_ != nullptr && width_ == w && height_ == h && tag_ == tag;
}

bool PsramBgCache::ensureAllocated(const int w, const int h, const uint32_t tag) {
  const size_t need = static_cast<size_t>((w + 7) / 8) * static_cast<size_t>(h);
  if (need == 0) return false;
  if (buffer_ && bytes_ == need) {
    width_ = w;
    height_ = h;
    tag_ = tag;
    return true;
  }
  release();
  buffer_ = static_cast<uint8_t*>(allocPsram(need));
  if (!buffer_) return false;
  bytes_ = need;
  width_ = w;
  height_ = h;
  tag_ = tag;
  return true;
}

bool PsramBgCache::captureFromFramebuffer(const GfxRenderer& renderer, const int w, const int h, const uint32_t tag) {
  if (renderer.isStripTargetActive()) return false;
  const uint8_t* fb = renderer.getWriteTarget();
  const size_t fbSize = renderer.getFrameBufferSize();
  if (!fb || !ensureAllocated(w, h, tag)) return false;
  const size_t copyBytes = std::min(bytes_, fbSize);
  std::memcpy(buffer_, fb, copyBytes);
  return true;
}

bool PsramBgCache::blitToFramebuffer(const GfxRenderer& renderer) const {
  if (renderer.isStripTargetActive()) return false;
  uint8_t* fb = renderer.getWriteTarget();
  const size_t fbSize = renderer.getFrameBufferSize();
  if (!buffer_ || !fb || bytes_ == 0) return false;
  std::memcpy(fb, buffer_, std::min(bytes_, fbSize));
  return true;
}

// --- PsramCoverCache ---

PsramCoverCache::~PsramCoverCache() { release(); }

void PsramCoverCache::release() {
  freePsram(buffer_);
  buffer_ = nullptr;
  bytes_ = 0;
  capacity_ = 0;
  width_ = 0;
  height_ = 0;
  hash_ = 0;
}

const uint8_t* PsramCoverCache::getOrBuild1BitCover(const std::string& coverBmpPath, const int targetW,
                                                    const int targetH, int& outStride, const std::string& bookPath) {
  outStride = (targetW + 7) / 8;
  if ((coverBmpPath.empty() && bookPath.empty()) || targetW <= 0 || targetH <= 0) return nullptr;

  const std::string& cacheKey = !coverBmpPath.empty() ? coverBmpPath : bookPath;
  const uint64_t h = fnv1a64(cacheKey, targetW, targetH);
  const size_t need = static_cast<size_t>(outStride) * static_cast<size_t>(targetH);
  if (buffer_ && hash_ == h && width_ == targetW && height_ == targetH && bytes_ == need) {
    return buffer_;
  }

  // Grow-only PSRAM allocation to prevent fragmentation on book switches
  if (!buffer_ || capacity_ < need) {
    release();
    buffer_ = static_cast<uint8_t*>(allocPsram(need));
    if (!buffer_) {
      LOG_ERR("COV", "PSRAM alloc failed for cover: %u bytes", static_cast<unsigned>(need));
      return nullptr;
    }
    capacity_ = need;
  }
  bytes_ = need;
  width_ = targetW;
  height_ = targetH;
  hash_ = h;

  char covPath[64];
  std::snprintf(covPath, sizeof(covPath), "/.crosspoint/%016llx.cov", static_cast<unsigned long long>(h));

  // 1. Try fast load from SD .cov cache
  FsFile covFile;
  if (Storage.openFileForRead("COV", covPath, covFile)) {
    const int rd = covFile.read(buffer_, need);
    covFile.close();
    if (rd == static_cast<int>(need)) {
      LOG_INF("COV", "Loaded .cov cache %s (%dx%d, %u bytes)", covPath, targetW, targetH, static_cast<unsigned>(need));
      return buffer_;
    }
  }

  // 2. Resolve actual thumbnail/cover BMP path on SD (coverBmpPath may contain [WIDTH]/[HEIGHT])
  auto resolveCoverBmp = [&]() -> std::string {
    if (!coverBmpPath.empty()) {
      const int themeCoverH = UITheme::getInstance().getMetrics().homeCoverHeight;
      const std::string candidates[] = {
          UITheme::getCoverThumbPath(coverBmpPath, targetW, targetH),
          UITheme::getCoverThumbPath(coverBmpPath, themeCoverH),
          UITheme::getCoverThumbPath(coverBmpPath, 480, 448),
          UITheme::getCoverThumbPath(coverBmpPath, 240, 360),
          UITheme::getCoverThumbPath(coverBmpPath, 186, 286),
          UITheme::getCoverThumbPath(coverBmpPath, 156, 232),
      };
      for (const auto& c : candidates) {
        if (!c.empty() && c.find("[WIDTH]") == std::string::npos && c.find("[HEIGHT]") == std::string::npos &&
            Storage.exists(c.c_str())) {
          return c;
        }
      }
      if (coverBmpPath.find("[WIDTH]") == std::string::npos && coverBmpPath.find("[HEIGHT]") == std::string::npos &&
          Storage.exists(coverBmpPath.c_str())) {
        return coverBmpPath;
      }
    }
    if (!bookPath.empty() && FsHelpers::hasEpubExtension(bookPath)) {
      Epub epub(bookPath, "/.crosspoint");
      const std::string epubCandidates[] = {
          epub.getThumbBmpPath(targetW, targetH),
          epub.getAdaptiveThumbBmpPath(targetW, targetH),
          epub.getThumbBmpPath(480, 448),
          epub.getThumbBmpPath(),
      };
      for (const auto& c : epubCandidates) {
        if (!c.empty() && Storage.exists(c.c_str())) {
          return c;
        }
      }
    }
    return {};
  };

  const std::string resolvedPath = resolveCoverBmp();
  std::memset(buffer_, 0xFF, need);
  FsFile bmpFile;
  if (resolvedPath.empty() || !Storage.openFileForRead("COV", resolvedPath, bmpFile)) {
    LOG_ERR("COV", "Cover BMP not found (raw=%s, book=%s)", coverBmpPath.c_str(), bookPath.c_str());
    hash_ = 0;
    bytes_ = 0;
    return nullptr;
  }
  Bitmap bmp(bmpFile, true, ImageToneProfile::Even);
  bmp.setOneBitOutput(true);
  const BmpReaderError hdrErr = bmp.parseHeaders();
  if (hdrErr != BmpReaderError::Ok || bmp.getWidth() <= 0 || bmp.getHeight() <= 0) {
    LOG_ERR("COV", "Cover parseHeaders failed (%d) path=%s", static_cast<int>(hdrErr), resolvedPath.c_str());
    bmpFile.close();
    hash_ = 0;
    bytes_ = 0;
    return nullptr;
  }
  LOG_INF("COV", "Decoding cover path=%s src=%dx%d dst=%dx%d buf=%p (%u bytes)", resolvedPath.c_str(), bmp.getWidth(),
          bmp.getHeight(), targetW, targetH, static_cast<const void*>(buffer_), static_cast<unsigned>(need));

  const int srcW = bmp.getWidth();
  const int srcH = bmp.getHeight();
  const int outRowBytes = (srcW + 3) / 4;
  const int rawRowBytes = bmp.getRowBytes();
  std::unique_ptr<uint8_t[]> rowBuf(new (std::nothrow) uint8_t[outRowBytes]);
  std::unique_ptr<uint8_t[]> scratchRowBuf(new (std::nothrow) uint8_t[rawRowBytes]);
  if (!rowBuf || !scratchRowBuf || bmp.rewindToData() != BmpReaderError::Ok) {
    bmpFile.close();
    hash_ = 0;
    bytes_ = 0;
    return nullptr;
  }

  // Sequential read from BMP row 0..srcH-1, mapping bottom-up or top-down to target rows
  bool decodeComplete = true;
  for (int bmpY = 0; bmpY < srcH; ++bmpY) {
    if (bmp.readNextRow(rowBuf.get(), scratchRowBuf.get()) != BmpReaderError::Ok) {
      decodeComplete = false;
      break;
    }
    const int screenY = bmp.isTopDown() ? bmpY : (srcH - 1 - bmpY);
    const int ty0 = (screenY * targetH) / srcH;
    const int ty1 = std::min(targetH, ((screenY + 1) * targetH) / srcH);
    const int tyEnd = std::max(ty0 + 1, ty1);
    for (int ty = ty0; ty < tyEnd && ty < targetH; ++ty) {
      uint8_t* dstRow = buffer_ + static_cast<size_t>(ty) * static_cast<size_t>(outStride);
      std::memset(dstRow, 0xFF, static_cast<size_t>(outStride));
      for (int tx = 0; tx < targetW; ++tx) {
        const int sx = (tx * srcW) / targetW;
        const uint8_t val = (rowBuf[sx / 4] >> (6 - ((sx * 2) % 8))) & 0x03;
        if (val < 2) {
          dstRow[tx >> 3] &= static_cast<uint8_t>(~(0x80 >> (tx & 7)));
        }
      }
    }
  }
  bmpFile.close();

  // Persist .cov to SD only when the entire BMP decoded cleanly
  if (!decodeComplete) {
    hash_ = 0;
    bytes_ = 0;
    return nullptr;
  }
  Storage.mkdir("/.crosspoint");
  FsFile outCov;
  if (Storage.openFileForWrite("COV", covPath, outCov)) {
    outCov.write(buffer_, need);
    outCov.close();
  }
  return buffer_;
}

void PsramCoverCache::draw1BitCover(const GfxRenderer& renderer, const std::string& coverBmpPath, const int x,
                                    const int y, const int targetW, const int targetH, const std::string& bookPath) {
  int stride = 0;
  const uint8_t* bits = getOrBuild1BitCover(coverBmpPath, targetW, targetH, stride, bookPath);
  if (!bits) {
    renderer.fillRectDither(x, y, targetW, targetH, Color::LightGray);
    renderer.drawText(SMALL_FONT_ID, x + 10, y + targetH - 22, tr(STR_CARD_COVER_PLACEHOLDER), true);
    return;
  }
  LOG_DBG("COV", "Blitting cover at (%d,%d) %dx%d ptr=%p", x, y, targetW, targetH, static_cast<const void*>(bits));

  // Fast direct blit for landscape-native panels in Portrait (90 deg CW: phyX = y + row, phyY = scrW - 1 - (x + col))
  uint8_t* fb = renderer.getWriteTarget();
  const int scrW = renderer.getScreenWidth();
  const int scrH = renderer.getScreenHeight();
  if (fb && !renderer.isStripTargetActive() && renderer.getOrientation() == GfxRenderer::Portrait &&
      renderer.getDisplayWidth() == scrH) {
    const int panelStride = renderer.getDisplayWidthBytes();
    const int maxRow = std::min(targetH, scrH - y);
    const int maxCol = std::min(targetW, scrW - x);
    for (int row = (y < 0 ? -y : 0); row < maxRow; ++row) {
      const uint8_t* src = bits + static_cast<size_t>(row) * static_cast<size_t>(stride);
      const int phyX = y + row;
      const int byteOff = phyX >> 3;
      const uint8_t setMask = static_cast<uint8_t>(0x80 >> (phyX & 7));
      const uint8_t clrMask = static_cast<uint8_t>(~setMask);
      for (int col = (x < 0 ? -x : 0); col < maxCol; ++col) {
        const int phyY = scrW - 1 - (x + col);
        uint8_t& dst = fb[phyY * panelStride + byteOff];
        if ((src[col >> 3] & (0x80 >> (col & 7))) == 0) {
          dst &= clrMask;
        } else {
          dst |= setMask;
        }
      }
    }
    return;
  }

  for (int row = 0; row < targetH; ++row) {
    const uint8_t* src = bits + static_cast<size_t>(row) * static_cast<size_t>(stride);
    for (int col = 0; col < targetW; ++col) {
      const bool isBlack = (src[col >> 3] & (0x80 >> (col & 7))) == 0;
      renderer.drawPixel(x + col, y + row, isBlack);
    }
  }
}

}  // namespace home_launcher
