#pragma once

#include <GfxRenderer.h>

#include <algorithm>
#include <cstdint>

struct Rect {
  int x;
  int y;
  int width;
  int height;

  explicit Rect(int x = 0, int y = 0, int width = 0, int height = 0) : x(x), y(y), width(width), height(height) {}
};

#include "components/themes/SketchDraw.h"

enum class DockAction : uint8_t {
  None = 0,
  TextOnly,
  Back,
  Home,
  Cancel,
  Confirm,
  Play,
  Up,
  Down,
  Left,
  Right,
  Plus,
  Minus,
  Trash,
  Download,
  Retry,
  Connect,
  Files,
  Library,
  Settings,
  Continue,
  Menu,
  Wifi,
  Refresh,
};

namespace DockStyle {
constexpr int kDockHeight = 54;
constexpr int kDockBottomPad = 14;
constexpr int kDockSidePad = 16;
constexpr int kDockRadius = 14;
constexpr int kDockBorderWidth = 2;
constexpr int kDockSlotPad = 5;
constexpr int kDockSelectedRadius = 10;
constexpr int kDockIconSize = 32;
constexpr int kDockTotalReserve = kDockHeight + kDockBottomPad;

inline Rect computeStandardDockRect(const GfxRenderer& renderer) {
  const int w = renderer.getScreenWidth();
  const int h = renderer.getScreenHeight();
  const auto& insets = renderer.getViewableInsets();
  const int leftPad = std::max(kDockSidePad, static_cast<int>(insets.edges[3]) + 4);
  const int rightPad = std::max(kDockSidePad, static_cast<int>(insets.edges[1]) + 4);
  const int bottomPad = kDockBottomPad + static_cast<int>(insets.edges[2]);
  const int dockW = std::max(40, w - leftPad - rightPad);
  const int dockY = h - kDockHeight - bottomPad;
  return Rect{leftPad, dockY, dockW, kDockHeight};
}

inline Rect dockSlotRect(const Rect& dockRect, const int slotIndex) {
  const int slotX = dockRect.x + (dockRect.width * slotIndex) / 4;
  const int nextSlotX = dockRect.x + (dockRect.width * (slotIndex + 1)) / 4;
  return Rect{slotX, dockRect.y, nextSlotX - slotX, dockRect.height};
}

inline void drawDockFrame(const GfxRenderer& renderer, const Rect& dockRect, const bool inverted = false) {
  const Color bg = inverted ? Color::Black : Color::White;
  renderer.fillRoundedRect(dockRect.x, dockRect.y, dockRect.width, dockRect.height, kDockRadius, bg);
  SketchDraw::drawSketchRoundedRect(renderer, dockRect.x, dockRect.y, dockRect.width, dockRect.height, kDockRadius,
                                    kDockBorderWidth, !inverted, 1);
}

inline void drawDockSlotSelection(const GfxRenderer& renderer, const Rect& dockRect, const int slotIndex,
                                  const bool inverted = false) {
  if (slotIndex < 0 || slotIndex >= 4) return;
  const Rect slot = dockSlotRect(dockRect, slotIndex);
  const int fillW = slot.width - kDockSlotPad * 2;
  const int fillH = slot.height - kDockSlotPad * 2;
  if (fillW <= 0 || fillH <= 0) return;
  SketchDraw::drawSketchSelection(renderer, slot.x + kDockSlotPad, slot.y + kDockSlotPad, fillW, fillH,
                                  kDockSelectedRadius, !inverted, static_cast<uint8_t>(slotIndex + 2));
}
}  // namespace DockStyle
