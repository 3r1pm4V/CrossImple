#pragma once

#include <GfxRenderer.h>

#include <cstdint>
#include <functional>
#include <string>

#include "components/themes/BaseTheme.h"

struct RecentBook;

// Shared drawing primitives for the dpReader-style home themes.
//
// Every coordinate is authored in dpReader's 684x1216 portrait design space
// and mapped onto the renderer's runtime content area. That keeps one layout
// source for the 4.7" panel and any other size without hardcoding 684/1216.
class DpReaderTheme : public BaseTheme {
 public:
  static constexpr int designWidth = 684;
  static constexpr int designHeight = 1216;

  struct Canvas {
    Rect content;
    int x(int designX) const;
    int y(int designY) const;
    int w(int designWidth) const;
    int h(int designHeight) const;
  };

  // Shared drawing primitives (public so theme-local layout helpers can use
  // them without becoming member functions).
  static void drawCard(const GfxRenderer& renderer, Rect rect, int radius, Color fill = Color::White);
  static void fillCircle(const GfxRenderer& renderer, int cx, int cy, int radius, bool black = true);
  // Dotted track plus a solid arc for the filled share.
  static void drawRing(const GfxRenderer& renderer, int cx, int cy, int radius, int thickness, int percent);
  static void drawProgressBar(const GfxRenderer& renderer, Rect rect, int percent);
  // Scaled glyph-by-glyph text for headings larger than the built-in UI faces.
  // Returns the drawn advance width.
  static int drawScaledText(const GfxRenderer& renderer, int fontId, int x, int top, const char* text, int scale256);
  static Canvas canvasFor(const GfxRenderer& renderer);

 protected:

  static const uint8_t* iconForName(UIIcon icon);
  static bool drawCover(const GfxRenderer& renderer, const RecentBook& book, Rect slot, int thumbHeight);

  // Shared home chrome.
  void drawStatusStrip(const GfxRenderer& renderer, Canvas canvas) const;
  static void drawHomeNav(const GfxRenderer& renderer, Canvas canvas, int buttonCount, int selectedIndex,
                          const std::function<std::string(int)>& buttonLabel,
                          const std::function<UIIcon(int)>& rowIcon);
  // Bottom nav hit test shared by the themes that draw drawHomeNav().
  static bool homeNavTouch(const GfxRenderer& renderer, int x, int y, int bookCount, int menuCount, int& index);
};
