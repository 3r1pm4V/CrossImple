#pragma once

#include <cstdint>

#include "components/themes/minimal/MinimalTheme.h"

namespace DashboardMetrics {
constexpr ThemeMetrics makeValues() {
  ThemeMetrics v = MinimalMetrics::values;
  v.homeTopPadding = 50;
  v.homeCoverHeight = 450;
  v.homeCoverTileHeight = 684;
  v.homeRecentBooksCount = 1;
  v.homeContinueReadingInMenu = false;
  v.homeMenuTopOffset = 0;
  return v;
}

constexpr ThemeMetrics values = makeValues();
constexpr int homeCoverImageWidth = 300;
constexpr int homeCoverImageHeight = 450;
}  // namespace DashboardMetrics

class DashboardTheme : public MinimalTheme {
 public:
  void drawRecentBookCover(GfxRenderer& renderer, Rect rect, const std::vector<RecentBook>& recentBooks,
                           int selectorIndex, bool& coverRendered, bool& coverBufferStored, bool& bufferRestored,
                           const std::function<bool()>& storeCoverBuffer, const BookReadingStats* stats = nullptr,
                           float progressPercent = -1.0f, const GlobalReadingStats* globalStats = nullptr,
                           const char* currentChapterTitle = nullptr) const override;
  void drawSleepScreen(const GfxRenderer& renderer, const RecentBook& book, const BookReadingStats* stats,
                       const GlobalReadingStats* globalStats, float progressPercent = -1.0f,
                       const char* currentChapterTitle = nullptr, bool inverted = false) const;

 protected:
  virtual void drawDashboardHeaderDecoration(const GfxRenderer& renderer, const Rect& rect, bool black) const {
    (void)renderer;
    (void)rect;
    (void)black;
  }
  virtual void drawBookCoverDecoration(const GfxRenderer& renderer, const Rect& coverRect, bool black) const {
    (void)renderer;
    (void)coverRect;
    (void)black;
  }
  virtual void drawDashboardFooterDecoration(const GfxRenderer& renderer, const Rect& coverRect, int dividerY,
                                             int footerCenterY, bool black) const;
};
