#pragma once

#include "components/themes/dpreader/DpReaderTheme.h"

namespace DpReaderDesktopMetrics {
constexpr ThemeMetrics makeValues() {
  ThemeMetrics v = BaseMetrics::values;
  // dpReader home_desktop.inc: wallpaper, stats and book cards above the nav.
  v.homeTopPadding = 61;
  v.homeCoverHeight = 160;
  v.homeCoverTileHeight = 670;
  v.homeRecentBooksCount = 1;
  v.homeContinueReadingInMenu = false;
  v.homeMenuTopOffset = 0;
  v.menuRowHeight = 80;
  v.menuSpacing = 0;
  return v;
}
constexpr ThemeMetrics values = makeValues();
}  // namespace DpReaderDesktopMetrics

// dpReader home_desktop.inc: wallpaper card, reading-stats card, continue
// card and a bottom nav bar.
class DpReaderDesktopTheme final : public DpReaderTheme {
 public:
  void drawHeader(const GfxRenderer& renderer, Rect rect, const char* title, const char* subtitle = nullptr,
                  bool backButton = true) const override;
  void drawRecentBookCover(GfxRenderer& renderer, Rect rect, const std::vector<RecentBook>& recentBooks,
                           const int selectorIndex, bool& coverRendered, bool& coverBufferStored, bool& bufferRestored,
                           std::function<bool()> storeCoverBuffer, int progress) const override;
  void drawButtonMenu(GfxRenderer& renderer, Rect rect, int buttonCount, int selectedIndex,
                      const std::function<std::string(int index)>& buttonLabel,
                      const std::function<UIIcon(int index)>& rowIcon) const override;
  bool ownsHomeLayout() const override { return true; }
  bool homeTouchTarget(const GfxRenderer& renderer, Rect content, int x, int y, int bookCount, int menuCount,
                       int& index) const override;
};
