#pragma once

#include "components/themes/dpreader/DpReaderTheme.h"

namespace DpReaderHomeMetrics {
constexpr ThemeMetrics makeValues() {
  ThemeMetrics v = BaseMetrics::values;
  // dpReader's home.inc layout, in the renderer's logical units.
  v.homeTopPadding = 123;
  v.homeCoverHeight = 160;
  v.homeCoverTileHeight = 270;
  v.homeRecentBooksCount = 4;
  v.homeContinueReadingInMenu = false;
  v.homeMenuTopOffset = 0;
  v.menuRowHeight = 137;
  v.menuSpacing = 0;
  return v;
}
constexpr ThemeMetrics values = makeValues();
}  // namespace DpReaderHomeMetrics

// dpReader home.inc: goal ring header, continue-reading card, four utility
// buttons and a row of recent covers.
class DpReaderHomeTheme final : public DpReaderTheme {
 public:
  void drawHeader(const GfxRenderer& renderer, Rect rect, const char* title, const char* subtitle = nullptr,
                  bool backButton = true) const override;
  void drawRecentBookCover(GfxRenderer& renderer, Rect rect, const std::vector<RecentBook>& recentBooks,
                           const int selectorIndex, bool& coverRendered, bool& coverBufferStored, bool& bufferRestored,
                           std::function<bool()> storeCoverBuffer, int progress) const override;
  void drawButtonMenu(GfxRenderer& renderer, Rect rect, int buttonCount, int selectedIndex,
                      const std::function<std::string(int index)>& buttonLabel,
                      const std::function<UIIcon(int index)>& rowIcon) const override;
  void drawHomeExtras(GfxRenderer& renderer, Rect content, const std::vector<RecentBook>& recentBooks,
                      int selectorIndex, int progress) const override;
  bool ownsHomeLayout() const override { return true; }
  bool homeTouchTarget(const GfxRenderer& renderer, Rect content, int x, int y, int bookCount, int menuCount,
                       int& index) const override;
};
