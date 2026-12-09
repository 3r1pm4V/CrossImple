#pragma once

#include "components/themes/dpreader/DpReaderTheme.h"

namespace DpReaderNoelMetrics {
constexpr ThemeMetrics makeValues() {
  ThemeMetrics v = BaseMetrics::values;
  v.homeTopPadding = 61;
  v.homeCoverHeight = 240;
  v.homeCoverTileHeight = 320;
  v.homeRecentBooksCount = 5;
  v.homeContinueReadingInMenu = false;
  v.homeMenuTopOffset = 0;
  v.menuRowHeight = 80;
  v.menuSpacing = 0;
  return v;
}
constexpr ThemeMetrics values = makeValues();
}  // namespace DpReaderNoelMetrics

class DpReaderNoelTheme final : public DpReaderTheme {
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
