#include "EditorialTheme.h"

#include <Bitmap.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalGPIO.h>
#include <HalStorage.h>
#include <I18n.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <string>

#include "CrossPointSettings.h"
#include "components/themes/DockStyle.h"
#include "components/themes/SketchDraw.h"
#include "components/themes/ThemeHomeHelpers.h"
#include "RecentBooksStore.h"
#include "activities/reader/BookReadingStats.h"
#include "activities/reader/DailyReadingStats.h"
#include "activities/reader/GlobalReadingStats.h"
#include "activities/reader/ReadingStatsUtils.h"
#include "components/HeaderDate.h"
#include "components/TouchRegistry.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace {
std::atomic<int> activeNavSelection{3};
std::atomic<uint32_t> activeCurrentPage{0};
std::atomic<uint32_t> activeTotalPages{0};

struct CachedWeekStats {
  bool valid = false;
  uint32_t dayIndex = 0;
  std::array<uint32_t, 7> minutes{};
};
CachedWeekStats cachedWeekStats;

struct EditorialLayout {
  Rect coverRect{};
  Rect statusBarRect{};
  Rect infoRect{};
  Rect statsRect{};
  Rect dockRect{};
};

EditorialLayout computeEditorialLayout(const GfxRenderer& renderer, const Rect& rect) {
  EditorialLayout out;
  const int screenW = rect.width > 0 ? rect.width : renderer.getScreenWidth();
  const int screenH = rect.height > 0 ? rect.height : renderer.getScreenHeight();
  out.statusBarRect = Rect{rect.x, rect.y, screenW, 30};

  if (screenW > screenH) {
    // Landscape two-column layout: hero cover on the left, info/stats/dock stacked on the right.
    const int leftW = (screenW * 38) / 100;
    const int rightX = rect.x + leftW + 14;
    const int rightW = std::max(120, screenW - leftW - 24);
    constexpr int kDockH = 46;
    constexpr int kDockBottomPad = 8;
    constexpr int kStatsH = 86;
    constexpr int kInfoH = 128;

    const int dockY = rect.y + screenH - kDockH - kDockBottomPad;
    const int statsY = dockY - kStatsH - 8;
    const int infoY = std::max(rect.y + 38, statsY - kInfoH - 8);

    out.coverRect = Rect{rect.x, rect.y, leftW, screenH};
    out.infoRect = Rect{rightX, infoY, rightW, kInfoH};
    out.statsRect = Rect{rightX, statsY, rightW, kStatsH};
    out.dockRect = Rect{rightX, dockY, rightW, kDockH};
    return out;
  }

  constexpr int kDockH = DockStyle::kDockHeight;
  constexpr int kDockBottomPad = DockStyle::kDockBottomPad;
  constexpr int kDockSidePad = DockStyle::kDockSidePad;
  constexpr int kStatsH = 92;
  constexpr int kInfoH = 138;

  const int dockY = rect.y + screenH - kDockH - kDockBottomPad;
  const int statsY = dockY - kStatsH - 12;
  const int infoY = statsY - kInfoH - 10;
  const int coverH = std::max(120, infoY - rect.y - 12);

  out.coverRect = Rect{rect.x, rect.y, screenW, coverH};
  out.infoRect = Rect{rect.x + 18, infoY, screenW - 36, kInfoH};
  out.statsRect = Rect{rect.x + 18, statsY, screenW - 36, kStatsH};
  const Rect stdDock = DockStyle::computeStandardDockRect(renderer);
  out.dockRect = Rect{rect.x + stdDock.x, rect.y + stdDock.y, stdDock.width, stdDock.height};
  return out;
}

std::string resolveEditorialCoverPath(const RecentBook& book, const Rect& target) {
  if (book.coverBmpPath.empty()) return {};
  const std::string sizedPath = UITheme::getCoverThumbPath(book.coverBmpPath, target.width, target.height);
  if (!sizedPath.empty() && Storage.exists(sizedPath.c_str())) {
    return sizedPath;
  }
  if (target.width != EditorialMetrics::homeCoverImageWidth ||
      target.height != EditorialMetrics::homeCoverImageHeight) {
    const std::string defaultSizedPath = UITheme::getCoverThumbPath(
        book.coverBmpPath, EditorialMetrics::homeCoverImageWidth, EditorialMetrics::homeCoverImageHeight);
    if (!defaultSizedPath.empty() && Storage.exists(defaultSizedPath.c_str())) {
      return defaultSizedPath;
    }
  }
  if (FsHelpers::hasEpubExtension(book.path)) {
    const std::string adaptivePath =
        Epub(book.path, "/.crosspoint").getAdaptiveThumbBmpPath(target.width, target.height);
    if (Storage.exists(adaptivePath.c_str())) {
      return adaptivePath;
    }
  }
  if (Storage.exists(book.coverBmpPath.c_str())) {
    return book.coverBmpPath;
  }
  return {};
}

int editorialStatusBarHeight(const GfxRenderer& renderer, const int statusY) {
  const int statusFontId = UITheme::getDisplayStatusBarFontId();
  const int dateY = UITheme::getTopStatusBarY(renderer) + ReaderStatusBarConfig::TOP_TEXT_INSET;
  return std::max(30, (dateY - statusY) + renderer.getLineHeight(statusFontId) + 6);
}

void drawCornerBrackets(const GfxRenderer& renderer, const Rect& area, const int statusBarH, const bool black) {
  constexpr int margin = 12;
  constexpr int len = 14;
  constexpr int thick = 2;
  const int left = area.x + margin;
  const int right = area.x + area.width - margin;
  const int top = area.y + statusBarH + margin;
  const int bottom = area.y + area.height - margin;

  // Top-left
  renderer.fillRect(left, top, len, thick, black);
  renderer.fillRect(left, top, thick, len, black);
  // Top-right
  renderer.fillRect(right - len, top, len, thick, black);
  renderer.fillRect(right - thick, top, thick, len, black);
  // Bottom-left
  renderer.fillRect(left, bottom - thick, len, thick, black);
  renderer.fillRect(left, bottom - len, thick, len, black);
  // Bottom-right
  renderer.fillRect(right - len, bottom - thick, len, thick, black);
  renderer.fillRect(right - thick, bottom - len, thick, len, black);
}

Rect fittedEditorialBitmapRect(const Bitmap& bitmap, const Rect& target) {
  if (bitmap.getWidth() <= 0 || bitmap.getHeight() <= 0 || target.width <= 0 || target.height <= 0) {
    return target;
  }
  const float widthScale = static_cast<float>(target.width) / static_cast<float>(bitmap.getWidth());
  const float heightScale = static_cast<float>(target.height) / static_cast<float>(bitmap.getHeight());
  const float scale = std::min(1.0f, std::min(widthScale, heightScale));
  const int drawnW = std::min(target.width, std::max(1, static_cast<int>(std::ceil(bitmap.getWidth() * scale))));
  const int drawnH = std::min(target.height, std::max(1, static_cast<int>(std::ceil(bitmap.getHeight() * scale))));
  return Rect{target.x + (target.width - drawnW) / 2, target.y + (target.height - drawnH) / 2, drawnW, drawnH};
}

void drawStatusBadge(const GfxRenderer& renderer, const Rect& coverRect, const int statusBarH, const char* label,
                     const bool inverted) {
  if (!label || label[0] == '\0') return;
  constexpr int badgeX = 18;
  const int badgeY = coverRect.y + statusBarH + 22;
  const int textW = renderer.getTextWidth(SMALL_FONT_ID, label, EpdFontFamily::BOLD);
  const int badgeW = std::max(72, textW + 28);
  constexpr int badgeH = 22;
  const Color pillColor = inverted ? Color::White : Color::Black;
  const Color borderColor = inverted ? Color::Black : Color::White;
  const bool textBlack = inverted;

  // 1px contrasting outer border keeps the badge legible over dark or busy cover corners
  renderer.fillRoundedRect(coverRect.x + badgeX - 1, badgeY - 1, badgeW + 2, badgeH + 2, 7, borderColor);
  renderer.fillRoundedRect(coverRect.x + badgeX, badgeY, badgeW, badgeH, 6, pillColor);
  renderer.drawText(SMALL_FONT_ID, coverRect.x + badgeX + 10, badgeY + 4, label, textBlack, EpdFontFamily::BOLD);
  renderer.fillRoundedRect(coverRect.x + badgeX + badgeW - 15, badgeY + badgeH / 2 - 3, 6, 6, 3, borderColor);
}

bool drawCoverHero(const GfxRenderer& renderer, const Rect& coverRect, const std::vector<RecentBook>& recentBooks,
                   const char* badgeLabel, const bool inverted) {
  const bool fg = !inverted;
  const bool bg = inverted;
  renderer.fillRect(coverRect.x, coverRect.y, coverRect.width, coverRect.height, bg);

  const int statusBarH = editorialStatusBarHeight(renderer, coverRect.y);
  const Rect contentRect{coverRect.x, coverRect.y + statusBarH, coverRect.width,
                         std::max(1, coverRect.height - statusBarH)};

  bool drewBitmap = false;
  bool fullBleed = false;
  if (!recentBooks.empty()) {
    const std::string coverPath = resolveEditorialCoverPath(recentBooks[0], contentRect);
    if (!coverPath.empty()) {
      FsFile file;
      if (Storage.openFileForRead("HOME", coverPath, file)) {
        Bitmap bitmap(file, true, ImageToneProfile::Even);
        bitmap.setOneBitOutput(true);
        if (bitmap.parseHeaders() == BmpReaderError::Ok && bitmap.getWidth() > 0 && bitmap.getHeight() > 0) {
          const Rect drawnRect = fittedEditorialBitmapRect(bitmap, contentRect);
          // 1-bit drawBitmap paints only black pixels; ensure a white backing rect so
          // covers remain visible when the hero background is inverted (e.g. Sleep).
          renderer.fillRect(drawnRect.x, drawnRect.y, drawnRect.width, drawnRect.height, false);
          renderer.drawBitmap(bitmap, drawnRect.x, drawnRect.y, contentRect.width, contentRect.height);
          drewBitmap = true;
          fullBleed = (drawnRect.width >= contentRect.width - 4 && drawnRect.height >= contentRect.height - 4);
        }
        file.close();
        if (!drewBitmap) {
          Storage.remove(coverPath.c_str());
        }
      }
    }
  }

  if (!drewBitmap) {
    renderer.fillRect(coverRect.x, coverRect.y, coverRect.width, coverRect.height, bg);
    if (!recentBooks.empty()) {
      const int fallbackFont = renderer.filenameFontId(PLAYPEN_12_FONT_ID);
      const auto title = renderer.truncatedText(fallbackFont, recentBooks[0].title.c_str(), coverRect.width - 64,
                                                EpdFontFamily::BOLD);
      const int tw = renderer.getTextWidth(fallbackFont, title.c_str(), EpdFontFamily::BOLD);
      renderer.drawText(fallbackFont, coverRect.x + (coverRect.width - tw) / 2,
                        coverRect.y + coverRect.height / 2 - 12, title.c_str(), fg, EpdFontFamily::BOLD);
    } else {
      const char* emptyLabel = tr(STR_NO_RECENT_BOOKS);
      const int emptyFont = renderer.filenameFontId(PLAYPEN_10_FONT_ID);
      const int tw = renderer.getTextWidth(emptyFont, emptyLabel);
      renderer.drawText(emptyFont, coverRect.x + (coverRect.width - tw) / 2, coverRect.y + coverRect.height / 2,
                        emptyLabel, fg);
    }
  }

  SketchDraw::drawSketchLine(renderer, coverRect.x, coverRect.y + coverRect.height - 1, coverRect.x + coverRect.width,
                             coverRect.y + coverRect.height - 1, 2, fg, 7);

  // Subtle corner framing inside the hero cover
  drawCornerBrackets(renderer, coverRect, statusBarH, !drewBitmap || !fullBleed ? fg : !fg);

  if (!recentBooks.empty()) {
    drawStatusBadge(renderer, coverRect, statusBarH, badgeLabel, inverted);
  }
  return drewBitmap;
}

void drawTopStatusOverlay(const BaseTheme& theme, const GfxRenderer& renderer, const Rect& statusRect,
                          const bool inverted) {
  const bool fg = !inverted;
  const bool bg = inverted;
  const int statusFontId = UITheme::getDisplayStatusBarFontId();
  const int dateY = UITheme::getTopStatusBarY(renderer) + ReaderStatusBarConfig::TOP_TEXT_INSET;
  const int barH = editorialStatusBarHeight(renderer, statusRect.y);
  renderer.fillRect(statusRect.x, statusRect.y, statusRect.width, barH, bg);
  theme.drawDisplayStatusBar(renderer, statusRect.y);

  char dateBuf[32];
  if (formatHeaderDateText(dateBuf, sizeof(dateBuf)) && dateBuf[0] != '\0') {
    const int dateW = renderer.getTextWidth(statusFontId, dateBuf);
    renderer.drawText(statusFontId, statusRect.x + (statusRect.width - dateW) / 2, dateY, dateBuf, fg);
  }
  SketchDraw::drawSketchLine(renderer, statusRect.x, statusRect.y + barH, statusRect.x + statusRect.width,
                             statusRect.y + barH, 2, fg, 5);
}

void drawSegmentedProgressBar(const GfxRenderer& renderer, const int x, const int y, const int width, const int pct,
                              const bool fg) {
  constexpr int tickW = 4;
  constexpr int tickGap = 6;
  constexpr int tickH = 14;
  const int step = tickW + tickGap;
  const int count = std::max(1, (width + tickGap) / step);
  const int filledCount = (count * std::clamp(pct, 0, 100) + 50) / 100;

  for (int i = 0; i < count; ++i) {
    const int tx = x + i * step;
    if (i < filledCount) {
      renderer.fillRect(tx, y, tickW, tickH, fg);
    } else {
      renderer.drawRect(tx, y, tickW, tickH, fg);
    }
  }
}

void drawBookInfoSection(const GfxRenderer& renderer, const Rect& infoRect, const std::vector<RecentBook>& recentBooks,
                         const float progressPercent, const char* currentChapterTitle, const bool inverted,
                         const bool showContinueButton, const bool showPageProgress) {
  const bool fg = !inverted;
  const bool bg = inverted;
  if (recentBooks.empty()) {
    const char* msg = tr(STR_NO_OPEN_BOOK);
    renderer.drawText(UI_10_FONT_ID, infoRect.x, infoRect.y + 28, msg, fg);
    return;
  }

  const RecentBook& book = recentBooks[0];
  constexpr int btnSize = 38;
  const int btnX = infoRect.x + infoRect.width - btnSize;
  const int textMaxW = showContinueButton ? (infoRect.width - btnSize - 14) : infoRect.width;

  // Row 1: Book Title (left, always on top) + Circular "->" continue button (right)
  const int titleY = infoRect.y;
  const int titleFont = renderer.filenameFontId(PLAYPEN_12_FONT_ID);
  const auto titleTrunc = renderer.truncatedText(titleFont, book.title.c_str(), textMaxW, EpdFontFamily::BOLD);
  renderer.drawText(titleFont, infoRect.x, titleY + 2, titleTrunc.c_str(), fg, EpdFontFamily::BOLD);

  if (showContinueButton) {
    const int btnCenterX = btnX + btnSize / 2;
    const int btnCenterY = titleY + btnSize / 2 - 2;
    const Color btnFill = inverted ? Color::White : Color::Black;
    if (activeNavSelection == 3) {
      SketchDraw::drawSketchCircle(renderer, btnX + btnSize / 2, titleY - 2 + btnSize / 2, btnSize / 2 + 3, false, 2,
                                   fg, 7);
    }
    renderer.fillRoundedRect(btnX, titleY - 2, btnSize, btnSize, btnSize / 2, btnFill);
    // Draw crisp right arrow inside the circle
    renderer.fillRect(btnCenterX - 7, btnCenterY - 1, 12, 2, bg);
    renderer.drawLine(btnCenterX + 1, btnCenterY - 5, btnCenterX + 6, btnCenterY, bg);
    renderer.drawLine(btnCenterX + 1, btnCenterY + 5, btnCenterX + 6, btnCenterY, bg);
    renderer.drawLine(btnCenterX + 1, btnCenterY - 4, btnCenterX + 5, btnCenterY, bg);
    renderer.drawLine(btnCenterX + 1, btnCenterY + 4, btnCenterX + 5, btnCenterY, bg);

    if (gpio.hasTouch()) {
      TouchRegistry::getInstance().add(Rect{btnX - 4, titleY - 6, btnSize + 8, btnSize + 8}, 3,
                                       TouchRegistry::Button);
    }
  }

  // Row 2: Author (left, below title) + Chapter (right)
  const int row2Y = titleY + renderer.getLineHeight(titleFont) + 8;
  int chapterReserveW = 0;
  if (currentChapterTitle && currentChapterTitle[0] != '\0') {
    const int maxChapW = std::min(160, std::max(60, infoRect.width / 2));
    const auto chapTrunc = renderer.truncatedText(SMALL_FONT_ID, currentChapterTitle, maxChapW, EpdFontFamily::BOLD);
    const int cw = renderer.getTextWidth(SMALL_FONT_ID, chapTrunc.c_str(), EpdFontFamily::BOLD);
    renderer.drawText(SMALL_FONT_ID, infoRect.x + infoRect.width - cw, row2Y + 2, chapTrunc.c_str(), fg,
                      EpdFontFamily::BOLD);
    chapterReserveW = cw + 12;
  }

  if (!book.author.empty()) {
    const int authorMaxW = std::max(0, infoRect.width - chapterReserveW);
    if (authorMaxW > 16) {
      const int authorFont = renderer.filenameFontId(PLAYPEN_10_FONT_ID);
      char noParen[192];
      const char* cand = book.author.c_str();
      if (renderer.getTextWidth(authorFont, cand, EpdFontFamily::REGULAR) > authorMaxW) {
        ThemeHomeHelpers::stripParentheticals(cand, noParen, sizeof(noParen));
        if (noParen[0] != '\0') cand = noParen;
      }
      const auto authorTrunc = renderer.truncatedText(authorFont, cand, authorMaxW, EpdFontFamily::REGULAR);
      renderer.drawText(authorFont, infoRect.x, row2Y, authorTrunc.c_str(), fg);
    }
  }

  // Row 3: Segmented progress bar + percentage + page progress
  const int pct = progressPercent >= 0.0f ? std::clamp(static_cast<int>(std::lround(progressPercent)), 0, 100) : 0;
  const int barY = row2Y + renderer.getLineHeight(PLAYPEN_10_FONT_ID) + 8;
  drawSegmentedProgressBar(renderer, infoRect.x, barY, infoRect.width, pct, fg);

  const int metaY = barY + 18;
  char pctBuf[16];
  snprintf(pctBuf, sizeof(pctBuf), "%d%%", pct);
  renderer.drawText(SMALL_FONT_ID, infoRect.x, metaY, pctBuf, fg, EpdFontFamily::BOLD);

  if (showPageProgress && activeTotalPages > 0) {
    char pageBuf[32];
    snprintf(pageBuf, sizeof(pageBuf), "%lu/%lu", static_cast<unsigned long>(activeCurrentPage),
             static_cast<unsigned long>(activeTotalPages));
    const int tw = renderer.getTextWidth(SMALL_FONT_ID, pageBuf);
    renderer.drawText(SMALL_FONT_ID, infoRect.x + infoRect.width - tw, metaY, pageBuf, fg);
  }
}

const char* weekdayShortLabel(const int dowIndex) {
  static constexpr StrId kWeekdayIds[7] = {StrId::STR_STATS_MON, StrId::STR_STATS_TUE, StrId::STR_STATS_WED,
                                           StrId::STR_STATS_THU, StrId::STR_STATS_FRI, StrId::STR_STATS_SAT,
                                           StrId::STR_STATS_SUN};
  return I18n::getInstance().get(kWeekdayIds[(dowIndex % 7 + 7) % 7]);
}

void drawStatsSection(const GfxRenderer& renderer, const Rect& statsRect, const bool inverted) {
  const bool fg = !inverted;
  SketchDraw::drawSketchLine(renderer, statsRect.x, statsRect.y, statsRect.x + statsRect.width, statsRect.y, 2, fg, 11);

  const int topY = statsRect.y + 10;
  const int splitX = statsRect.x + (statsRect.width * 42) / 100;

  uint32_t todayMinutes = 0;
  std::array<uint32_t, 7> last7Minutes{};
  ReadingStatsDateTime now{};
  int todayDow = 6;
  bool hasValidDate = false;
  if (SETTINGS.shouldTrackReadingStats() && getCurrentLocalDailyReadingDateTime(now) && now.date.isValid()) {
    hasValidDate = true;
    todayDow = readingStatsDayOfWeekIndex(now.date);
    const uint32_t todayIdx = readingStatsDayIndex(now.date);
    if (!cachedWeekStats.valid || cachedWeekStats.dayIndex != todayIdx) {
      cachedWeekStats.minutes.fill(0);
      for (int i = 0; i < 7; ++i) {
        uint32_t sec = 0;
        if (todayIdx >= static_cast<uint32_t>(6 - i) && DailyReadingStats::secondsFor(todayIdx - (6 - i), sec)) {
          cachedWeekStats.minutes[i] = sec / 60;
        }
      }
      cachedWeekStats.dayIndex = todayIdx;
      cachedWeekStats.valid = true;
    }
    last7Minutes = cachedWeekStats.minutes;
    todayMinutes = last7Minutes[6];
  }

  // Left: TODAY + compact duration ("2h 40m")
  renderer.drawText(SMALL_FONT_ID, statsRect.x, topY, tr(STR_STATS_TODAY_LBL), fg);
  char todayBuf[32];
  if (todayMinutes == 0) {
    snprintf(todayBuf, sizeof(todayBuf), "0m");
  } else {
    ThemeHomeHelpers::formatCompactDuration(todayMinutes * 60u, todayBuf, sizeof(todayBuf));
  }
  const int maxTodayW = std::max(1, splitX - statsRect.x - 8);
  int todayFont = PLAYPEN_12_FONT_ID;
  if (renderer.getTextWidth(todayFont, todayBuf, EpdFontFamily::BOLD) > maxTodayW) {
    todayFont = PLAYPEN_10_FONT_ID;
  }
  renderer.drawText(todayFont, statsRect.x, topY + 26, todayBuf, fg, EpdFontFamily::BOLD);

  // Right: LAST 7 DAYS + 7-bar mini chart + weekday labels
  renderer.drawText(SMALL_FONT_ID, splitX, topY, tr(STR_EDITORIAL_LAST_7_DAYS), fg);

  const int chartX = splitX;
  const int chartY = topY + 20;
  const int chartW = statsRect.x + statsRect.width - chartX;
  constexpr int chartH = 28;
  const uint32_t maxMin =
      std::max<uint32_t>(10, *std::max_element(last7Minutes.begin(), last7Minutes.end()));

  const int colW = chartW / 7;
  const int barW = std::max(8, colW - 8);
  const int labelY = chartY + chartH + 4;
  for (int i = 0; i < 7; ++i) {
    const int bx = chartX + i * colW + (colW - barW) / 2;
    const int baseH = static_cast<int>((last7Minutes[i] * static_cast<uint32_t>(chartH - 4)) / maxMin);
    const int bh = last7Minutes[i] > 0 ? std::max(4, baseH) : 2;
    const int by = chartY + chartH - bh;
    renderer.fillRect(bx, by, barW, bh, fg);

    const int dow = hasValidDate ? ((todayDow + 7 - (6 - i)) % 7) : i;
    const char* rawDayLbl = weekdayShortLabel(dow);
    const auto fitLbl = colW > 2 ? renderer.truncatedText(SMALL_FONT_ID, rawDayLbl, colW - 2) : std::string(rawDayLbl);
    const int lw = renderer.getTextWidth(SMALL_FONT_ID, fitLbl.c_str());
    const int lx = chartX + i * colW + std::max(0, (colW - lw) / 2);
    renderer.drawText(SMALL_FONT_ID, lx, labelY, fitLbl.c_str(), fg);
  }
}

}  // namespace

void EditorialTheme::setNavSelection(const int navIndex) {
  activeNavSelection.store(navIndex, std::memory_order_relaxed);
}

int EditorialTheme::getNavSelection() {
  return activeNavSelection.load(std::memory_order_relaxed);
}

void EditorialTheme::setPageProgress(const uint32_t currentPage, const uint32_t totalPages) {
  activeCurrentPage.store(currentPage, std::memory_order_relaxed);
  activeTotalPages.store(totalPages, std::memory_order_relaxed);
  cachedWeekStats.valid = false;
}

Rect EditorialTheme::coverHeroRect(const GfxRenderer& renderer, const Rect rect) {
  return computeEditorialLayout(renderer, rect).coverRect;
}

void EditorialTheme::drawRecentBookCover(GfxRenderer& renderer, Rect rect, const std::vector<RecentBook>& recentBooks,
                                         int selectorIndex, bool& coverRendered, bool& coverBufferStored,
                                         bool& bufferRestored, const std::function<bool()>& storeCoverBuffer,
                                         const BookReadingStats* stats, float progressPercent,
                                         const GlobalReadingStats* globalStats,
                                         const char* currentChapterTitle) const {
  (void)selectorIndex;
  (void)globalStats;
  (void)stats;

  // ActivityManager already applies display.setInverted() for dark mode on Home.
  constexpr bool inverted = false;
  const EditorialLayout layout = computeEditorialLayout(renderer, rect);
  const char* badgeLabel = tr(STR_EDITORIAL_READING);

  if (!coverRendered) {
    const bool drewCover = drawCoverHero(renderer, layout.coverRect, recentBooks, badgeLabel, inverted);
    drawTopStatusOverlay(*this, renderer, layout.statusBarRect, inverted);
    if (drewCover) {
      coverBufferStored = storeCoverBuffer();
      coverRendered = coverBufferStored;
    } else {
      coverBufferStored = false;
      coverRendered = false;
    }
  } else if (bufferRestored) {
    drawTopStatusOverlay(*this, renderer, layout.statusBarRect, inverted);
  } else {
    drawCoverHero(renderer, layout.coverRect, recentBooks, badgeLabel, inverted);
    drawTopStatusOverlay(*this, renderer, layout.statusBarRect, inverted);
  }

  if (gpio.hasTouch() && !recentBooks.empty()) {
    TouchRegistry::getInstance().add(layout.coverRect, 0, TouchRegistry::Cover);
  }

  drawBookInfoSection(renderer, layout.infoRect, recentBooks, progressPercent, currentChapterTitle, inverted, true, true);
  drawStatsSection(renderer, layout.statsRect, inverted);
  MinimalTheme::drawHomeBottomDock(renderer, layout.dockRect, activeNavSelection.load(std::memory_order_relaxed),
                                   !recentBooks.empty(), inverted, true);
}

void EditorialTheme::drawSleepScreen(const GfxRenderer& renderer, const RecentBook& book, const float progressPercent,
                                     const bool inverted) const {
  const Rect fullRect{0, 0, renderer.getScreenWidth(), renderer.getScreenHeight()};
  renderer.clearScreen(inverted ? 0x00 : 0xFF);

  const EditorialLayout layout = computeEditorialLayout(renderer, fullRect);
  std::vector<RecentBook> singleBook;
  if (!book.path.empty()) {
    singleBook.push_back(book);
  }

  drawCoverHero(renderer, layout.coverRect, singleBook, tr(STR_SLEEPING), inverted);
  drawTopStatusOverlay(*this, renderer, layout.statusBarRect, inverted);
  drawBookInfoSection(renderer, layout.infoRect, singleBook, progressPercent, nullptr, inverted, false, false);
  drawStatsSection(renderer, layout.statsRect, inverted);
}
