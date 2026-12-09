#include "TouchHeaderBackButton.h"

#include <algorithm>

#include "components/UITheme.h"
#include "fontIds.h"

namespace TouchHeaderBackButton {

namespace {
constexpr int actionSize = 52;
constexpr int touchSize = 68;
constexpr int titleGap = 8;
}  // namespace

Layout layout(const Rect& header) {
  const int actionWidth = std::min(actionSize, header.width);
  const int actionHeight = std::min(actionSize, header.height);
  const int actionX = header.x;
  const int actionY = header.y + (header.height - actionHeight) / 2;
  const int touchWidth = std::min(touchSize, header.width);
  const int touchHeight = touchSize;
  const int touchX = std::max(header.x, actionX + (actionWidth - touchWidth) / 2);
  const int touchY = std::max(header.y, actionY + (actionHeight - touchHeight) / 2);
  return {Rect{actionX, actionY, actionWidth, actionHeight}, Rect{touchX, touchY, touchWidth, touchHeight},
          actionX + actionWidth + titleGap};
}

Rect standardHeaderRect(const GfxRenderer& renderer) {
  return UITheme::getInstance().getHeaderRect(renderer);
}

int height(const ThemeMetrics& metrics, const MappedInputManager&) { return metrics.headerHeight; }

Rect headerRect(const GfxRenderer& renderer, const MappedInputManager&) { return standardHeaderRect(renderer); }

Rect headerRect(const GfxRenderer& renderer, const MappedInputManager&, const Rect& area) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  return Rect{area.x, area.y, area.width, metrics.headerHeight};
}

Rect compactHeaderRect(const GfxRenderer& renderer) { return standardHeaderRect(renderer); }

int contentTop(const GfxRenderer& renderer, const MappedInputManager& input, const int areaTop) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  return areaTop + height(metrics, input);
}

bool wasTapped(const MappedInputManager& input, const Rect& header) {
  int tapX = 0, tapY = 0;
  if (!input.wasScreenTapped(tapX, tapY)) return false;
  const Layout l = layout(header);
  return tapX >= l.touchRect.x && tapX < (l.touchRect.x + l.touchRect.width) && tapY >= l.touchRect.y &&
         tapY < (l.touchRect.y + l.touchRect.height);
}

bool wasTapped(const MappedInputManager& input, const GfxRenderer& renderer) {
  return wasTapped(input, headerRect(renderer, input));
}

void draw(GfxRenderer& renderer, const Rect& header, const char* title, const bool, const int, const char*,
          const int, const bool) {
  GUI.drawHeader(renderer, header, title ? title : "");
  const Layout l = layout(header);
  const int lineH = renderer.getLineHeight(UI_12_FONT_ID);
  const int textY = l.iconRect.y + (l.iconRect.height - lineH) / 2;
  renderer.drawText(UI_12_FONT_ID, l.iconRect.x + 12, textY, "<", true);
}

}  // namespace TouchHeaderBackButton
