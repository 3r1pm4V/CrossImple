#pragma once

#include <cstdint>

#include "components/themes/minimal/MinimalTheme.h"

namespace EditorialMetrics {
constexpr ThemeMetrics makeValues() {
  ThemeMetrics v = MinimalMetrics::values;
  v.homeTopPadding = 0;
  v.homeCoverHeight = 430;
  v.homeCoverTileHeight = 800;
  v.homeRecentBooksCount = 1;
  v.homeContinueReadingInMenu = false;
  v.homeMenuTopOffset = 0;
  return v;
}

constexpr ThemeMetrics values = makeValues();
constexpr int homeCoverImageWidth = 480;
constexpr int homeCoverImageHeight = 448;
}  // namespace EditorialMetrics

class EditorialTheme : public MinimalTheme {
 public:
  static void setNavSelection(int navIndex);
  static int getNavSelection();
  static void setPageProgress(uint32_t currentPage, uint32_t totalPages);
  static Rect coverHeroRect(const GfxRenderer& renderer, Rect rect);
  void drawRecentBookCover(GfxRenderer& renderer, Rect rect, const std::vector<RecentBook>& recentBooks,
                           int selectorIndex, bool& coverRendered, bool& coverBufferStored, bool& bufferRestored,
                           const std::function<bool()>& storeCoverBuffer, const BookReadingStats* stats = nullptr,
                           float progressPercent = -1.0f, const GlobalReadingStats* globalStats = nullptr,
                           const char* currentChapterTitle = nullptr) const override;
  void drawSleepScreen(const GfxRenderer& renderer, const RecentBook& book, float progressPercent = -1.0f,
                       bool inverted = false) const;
};
