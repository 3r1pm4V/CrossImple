#include "DpReaderTheme.h"

#include <Bitmap.h>
#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalPowerManager.h>
#include <HalStorage.h>
#include <Utf8.h>

#include <algorithm>
#include <cmath>
#include <string>

#include "RecentBooksStore.h"
#include "components/UITheme.h"
#include "components/icons/blocks.h"
#include "components/icons/book.h"
#include "components/icons/bookmark.h"
#include "components/icons/folder.h"
#include "components/icons/hotspot.h"
#include "components/icons/library.h"
#include "components/icons/recent.h"
#include "components/icons/settings2.h"
#include "components/icons/transfer.h"
#include "components/icons/wifi.h"
#include "fontIds.h"

namespace {
constexpr float kPi = 3.14159265f;
}

int DpReaderTheme::Canvas::x(const int designX) const {
  return content.x + designX * content.width / DpReaderTheme::designWidth;
}

int DpReaderTheme::Canvas::y(const int designY) const {
  return content.y + designY * content.height / DpReaderTheme::designHeight;
}

int DpReaderTheme::Canvas::w(const int designW) const {
  return std::max(1, designW * content.width / DpReaderTheme::designWidth);
}

int DpReaderTheme::Canvas::h(const int designH) const {
  return std::max(1, designH * content.height / DpReaderTheme::designHeight);
}

DpReaderTheme::Canvas DpReaderTheme::canvasFor(const GfxRenderer& renderer) {
  return Canvas{UITheme::getContentArea(renderer)};
}

void DpReaderTheme::drawCard(const GfxRenderer& renderer, const Rect rect, const int radius, const Color fill) {
  if (rect.width <= 0 || rect.height <= 0) return;
  renderer.fillRoundedRect(rect.x, rect.y, rect.width, rect.height, radius, fill);
  renderer.drawRoundedRect(rect.x, rect.y, rect.width, rect.height, 1, radius, true);
}

void DpReaderTheme::fillCircle(const GfxRenderer& renderer, const int cx, const int cy, const int radius,
                               const bool black) {
  for (int dy = -radius; dy <= radius; ++dy) {
    const int span = static_cast<int>(sqrtf(static_cast<float>(radius * radius - dy * dy)));
    renderer.drawLine(cx - span, cy + dy, cx + span, cy + dy, black);
  }
}

void DpReaderTheme::drawRing(const GfxRenderer& renderer, const int cx, const int cy, const int radius,
                             const int thickness, int percent) {
  if (radius <= 0 || thickness <= 0) return;
  percent = std::clamp(percent, 0, 100);
  constexpr int kSegments = 180;  // one step every two degrees
  for (int i = 0; i < kSegments; ++i) {
    const float angle = -kPi / 2.0f + (2.0f * kPi * i) / kSegments;
    const float cs = cosf(angle);
    const float sn = sinf(angle);
    const bool filled = i * 100 < percent * kSegments;
    // The track is a 50% dither so it reads lighter than the filled arc.
    if (!filled && (i & 1) != 0) continue;
    for (int t = 0; t < thickness; ++t) {
      const int px = cx + static_cast<int>(lroundf((radius - t) * cs));
      const int py = cy + static_cast<int>(lroundf((radius - t) * sn));
      renderer.drawPixel(px, py, true);
    }
  }
}

void DpReaderTheme::drawProgressBar(const GfxRenderer& renderer, const Rect rect, int percent) {
  if (rect.width <= 0 || rect.height <= 0) return;
  percent = std::clamp(percent, 0, 100);
  const int radius = std::max(1, rect.height / 2);
  renderer.fillRoundedRect(rect.x, rect.y, rect.width, rect.height, radius, Color::LightGray);
  const int filled = rect.width * percent / 100;
  if (filled > 0) renderer.fillRoundedRect(rect.x, rect.y, filled, rect.height, radius, Color::Black);
}

int DpReaderTheme::drawScaledText(const GfxRenderer& renderer, const int fontId, const int x, const int top,
                                  const char* text, const int scale256) {
  if (text == nullptr || *text == '\0' || scale256 <= 0) return 0;
  const int baseline = top + renderer.getFontAscenderSize(fontId);
  int cursor = x;
  const auto* p = reinterpret_cast<const unsigned char*>(text);
  while (*p != 0) {
    const uint32_t cp = utf8NextCodepoint(&p);
    if (cp == '\n' || cp == '\r') break;
    int32_t advanceFP = 0;
    int glyphTop = 0;
    if (!renderer.getCodepointMetrics(fontId, cp, EpdFontFamily::REGULAR, advanceFP, glyphTop)) continue;
    cursor += renderer.drawScaledCodepoint(fontId, cp, EpdFontFamily::REGULAR, cursor, baseline, scale256);
  }
  return cursor - x;
}

const uint8_t* DpReaderTheme::iconForName(const UIIcon icon) {
  switch (icon) {
    case UIIcon::Folder:
      return FolderIcon;
    case UIIcon::Book:
      return BookIcon;
    case UIIcon::Recent:
      return RecentIcon;
    case UIIcon::Settings:
      return Settings2Icon;
    case UIIcon::Transfer:
      return TransferIcon;
    case UIIcon::Library:
      return LibraryIcon;
    case UIIcon::Plugins:
    case UIIcon::Blocks:
      return BlocksIcon;
    case UIIcon::Wifi:
      return WifiIcon;
    case UIIcon::Hotspot:
      return HotspotIcon;
    case UIIcon::Bookmark:
      return BookmarkIcon;
    default:
      return nullptr;
  }
}

bool DpReaderTheme::drawCover(const GfxRenderer& renderer, const RecentBook& book, const Rect slot,
                              const int thumbHeight) {
  if (book.coverBmpPath.empty() || slot.width <= 0 || slot.height <= 0) return false;
  const std::string coverPath = UITheme::getCoverThumbPath(book.coverBmpPath, thumbHeight);
  HalFile file;
  if (!Storage.openFileForRead("HOME", coverPath, file)) return false;
  Bitmap bitmap(file);
  bool drawn = false;
  if (bitmap.parseHeaders() == BmpReaderError::Ok) {
    drawn = drawCoverThumbFill(renderer, bitmap, slot);
  }
  file.close();
  return drawn;
}

void DpReaderTheme::drawStatusStrip(const GfxRenderer& renderer, const Canvas canvas) const {
  const ThemeMetrics& metrics = UITheme::getInstance().getMetrics();
  if (halClock.isAvailable()) {
    struct tm local{};
    if (halClock.localTime(local)) {
      char dateBuf[16];
      const int day = local.tm_mday;
      const int mon = local.tm_mon + 1;
      const int year = local.tm_year + 1900;
      switch (SETTINGS.dateFormat) {
        case CrossPointSettings::DATE_DMY_DOT:
          snprintf(dateBuf, sizeof(dateBuf), "%02d.%02d.%04d", day, mon, year);
          break;
        case CrossPointSettings::DATE_DMY_DASH:
          snprintf(dateBuf, sizeof(dateBuf), "%02d-%02d-%04d", day, mon, year);
          break;
        case CrossPointSettings::DATE_DM_SLASH:
          snprintf(dateBuf, sizeof(dateBuf), "%d/%d", day, mon);
          break;
        case CrossPointSettings::DATE_DM_DOT:
          snprintf(dateBuf, sizeof(dateBuf), "%d.%d", day, mon);
          break;
        case CrossPointSettings::DATE_DM_DASH:
          snprintf(dateBuf, sizeof(dateBuf), "%d-%d", day, mon);
          break;
        case CrossPointSettings::DATE_DMY_SLASH:
        default:
          snprintf(dateBuf, sizeof(dateBuf), "%02d/%02d/%04d", day, mon, year);
          break;
      }
      renderer.drawText(SMALL_FONT_ID, canvas.x(36), canvas.y(24), dateBuf);
    }

    char timeBuf[10];
    if (halClock.formatTime(timeBuf, sizeof(timeBuf), SETTINGS.clockFormat == 1)) {
      const int timeW = renderer.getTextWidth(SMALL_FONT_ID, timeBuf);
      renderer.drawText(SMALL_FONT_ID, canvas.x(342) - timeW / 2, canvas.y(24), timeBuf);
    }
  }
  const char* sample = "100%";
  const int textWidth = renderer.getTextWidth(SMALL_FONT_ID, sample);
  const int totalWidth = metrics.batteryWidth + batteryPercentSpacing + 2 + textWidth;
  drawBatteryLeft(renderer, Rect{canvas.x(648) - totalWidth, canvas.y(24), metrics.batteryWidth, metrics.batteryHeight},
                  true);
}

void DpReaderTheme::drawHomeNav(const GfxRenderer& renderer, const Canvas canvas, const int buttonCount,
                                const int selectedIndex, const std::function<std::string(int)>& buttonLabel,
                                const std::function<UIIcon(int)>& rowIcon) {
  if (buttonCount <= 0) return;
  const Rect bar{canvas.content.x, canvas.y(1096), canvas.content.width, canvas.h(120)};
  renderer.fillRect(bar.x, bar.y, bar.width, bar.height, false);
  renderer.drawLine(bar.x, bar.y, bar.x + bar.width - 1, bar.y);
  const int itemWidth = bar.width / buttonCount;
  const int iconSize = canvas.w(40);
  for (int i = 0; i < buttonCount; ++i) {
    const int centerX = bar.x + itemWidth * i + itemWidth / 2;
    const bool selected = selectedIndex == i;
    const uint8_t* icon = iconForName(rowIcon(i));
    if (icon != nullptr) {
      renderer.drawIcon(icon, centerX - iconSize / 2, bar.y + canvas.h(20), iconSize);
    }
    const std::string label = renderer.truncatedText(SMALL_FONT_ID, buttonLabel(i).c_str(), itemWidth - 8);
    renderer.drawText(SMALL_FONT_ID, centerX - renderer.getTextWidth(SMALL_FONT_ID, label.c_str()) / 2,
                      bar.y + canvas.h(74), label.c_str());
    if (selected) {
      renderer.fillRect(centerX - canvas.w(24), bar.y + canvas.h(6), canvas.w(48), canvas.h(4));
    }
  }
}

bool DpReaderTheme::homeNavTouch(const GfxRenderer& renderer, const int x, const int y, const int bookCount,
                                 const int menuCount, int& index) {
  const Canvas canvas = canvasFor(renderer);
  const int rows = menuCount - bookCount;
  const int barTop = canvas.y(1096);
  if (rows <= 0 || x < canvas.content.x || y < barTop || y >= barTop + canvas.h(120)) return false;
  const int itemWidth = canvas.content.width / rows;
  if (itemWidth <= 0) return false;
  const int item = (x - canvas.content.x) / itemWidth;
  if (item >= rows) return false;
  index = bookCount + item;
  return true;
}
