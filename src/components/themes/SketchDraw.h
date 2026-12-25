#pragma once

#include <GfxRenderer.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>

namespace SketchDraw {

// Deterministic hand-drawn wobble offsets (max +/-1 px) so every repaint
// lands on the exact same pixels and never leaves e-ink ghosting.
inline constexpr int8_t kWobbleTable[16] = {0, 1, 1, 0, -1, -1, 0, 1, 0, -1, 1, 1, 0, -1, 0, 1};

inline void stampBrush(const GfxRenderer& renderer, const int cx, const int cy, const int thickness, const bool black) {
  if (thickness <= 1) {
    renderer.drawPixel(cx, cy, black);
    return;
  }
  const int r = thickness / 2;
  renderer.fillRect(cx - r, cy - r, thickness, thickness, black);
}

inline void drawThickSegment(const GfxRenderer& renderer, int x0, int y0, const int x1, const int y1,
                             const int thickness, const bool black) {
  const int dx = std::abs(x1 - x0);
  const int sx = x0 < x1 ? 1 : -1;
  const int dy = -std::abs(y1 - y0);
  const int sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  for (;;) {
    stampBrush(renderer, x0, y0, thickness, black);
    if (x0 == x1 && y0 == y1) break;
    const int e2 = 2 * err;
    if (e2 >= dy) {
      err += dy;
      x0 += sx;
    }
    if (e2 <= dx) {
      err += dx;
      y0 += sy;
    }
  }
}

inline void drawSketchLine(const GfxRenderer& renderer, const int x0, const int y0, const int x1, const int y1,
                           const int thickness = 2, const bool black = true, const uint8_t seed = 0) {
  const int dx = x1 - x0;
  const int dy = y1 - y0;
  const int len = std::max(std::abs(dx), std::abs(dy));
  const int thick = std::max(2, thickness);
  constexpr int kWaveSegmentPx = 70;  // 60-80 px hand-drawn wave period
  if (len <= 24) {
    drawThickSegment(renderer, x0, y0, x1, y1, thick, black);
    return;
  }

  const int segments = std::max(2, (len + kWaveSegmentPx / 2) / kWaveSegmentPx);
  const bool mostlyHorizontal = std::abs(dx) >= std::abs(dy);
  int prevX = x0;
  int prevY = y0;
  for (int i = 1; i <= segments; ++i) {
    int nx = x0 + (dx * i) / segments;
    int ny = y0 + (dy * i) / segments;
    if (i < segments) {
      const int wobble = kWobbleTable[(i + seed) & 15];
      if (mostlyHorizontal) {
        ny += wobble;
      } else {
        nx += wobble;
      }
    }
    drawThickSegment(renderer, prevX, prevY, nx, ny, thick, black);
    prevX = nx;
    prevY = ny;
  }
}

inline void drawSketchRoundedRect(const GfxRenderer& renderer, const int x, const int y, const int width,
                                  const int height, const int radius, const int thickness = 2, const bool black = true,
                                  const uint8_t seed = 0) {
  if (width <= 0 || height <= 0) return;
  const int thick = std::max(2, thickness);
  const int r = std::min(radius, std::min(width, height) / 2);

  // Straight edges with deterministic hand-drawn wobble
  drawSketchLine(renderer, x + r, y, x + width - 1 - r, y, thick, black, seed);
  drawSketchLine(renderer, x + r, y + height - 1, x + width - 1 - r, y + height - 1, thick, black,
                 static_cast<uint8_t>(seed + 3));
  drawSketchLine(renderer, x, y + r, x, y + height - 1 - r, thick, black, static_cast<uint8_t>(seed + 5));
  drawSketchLine(renderer, x + width - 1, y + r, x + width - 1, y + height - 1 - r, thick, black,
                 static_cast<uint8_t>(seed + 7));

  if (r <= 1) return;

  // Rounded corners using midpoint circle octants
  int cx = r;
  int cy = 0;
  int err = 1 - cx;
  const int tlx = x + r;
  const int tly = y + r;
  const int trx = x + width - 1 - r;
  const int try_ = y + r;
  const int blx = x + r;
  const int bly = y + height - 1 - r;
  const int brx = x + width - 1 - r;
  const int bry = y + height - 1 - r;

  while (cx >= cy) {
    stampBrush(renderer, tlx - cx, tly - cy, thick, black);
    stampBrush(renderer, tlx - cy, tly - cx, thick, black);
    stampBrush(renderer, trx + cx, try_ - cy, thick, black);
    stampBrush(renderer, trx + cy, try_ - cx, thick, black);
    stampBrush(renderer, blx - cx, bly + cy, thick, black);
    stampBrush(renderer, blx - cy, bly + cx, thick, black);
    stampBrush(renderer, brx + cx, bry + cy, thick, black);
    stampBrush(renderer, brx + cy, bry + cx, thick, black);
    ++cy;
    if (err < 0) {
      err += 2 * cy + 1;
    } else {
      --cx;
      err += 2 * (cy - cx) + 1;
    }
  }
}

inline void fillSketchRoundedRect(const GfxRenderer& renderer, const int x, const int y, const int width,
                                  const int height, const int radius, const Color color, const uint8_t seed = 0) {
  if (width <= 0 || height <= 0) return;
  renderer.fillRoundedRect(x, y, width, height, radius, color);
  if (color == Color::Black || color == Color::White) {
    drawSketchRoundedRect(renderer, x, y, width, height, radius, 2, color == Color::Black, seed);
  }
}

inline void drawSketchProgressBar(const GfxRenderer& renderer, const int x, const int y, const int width,
                                  const int height, const float progress01, const bool black = true,
                                  const uint8_t seed = 0) {
  if (width <= 4 || height <= 4) return;
  const float clamped = std::clamp(progress01, 0.0f, 1.0f);
  const int r = std::max(2, height / 2);
  renderer.fillRoundedRect(x, y, width, height, r, black ? Color::White : Color::Black);
  drawSketchRoundedRect(renderer, x, y, width, height, r, 2, black, seed);
  const int innerMaxW = width - 6;
  const int innerW = static_cast<int>(static_cast<float>(innerMaxW) * clamped + 0.5f);
  if (innerW > 0 && height > 6) {
    const int fillR = std::max(1, (height - 6) / 2);
    renderer.fillRoundedRect(x + 3, y + 3, innerW, height - 6, fillR, black ? Color::Black : Color::White);
  }
}

inline void drawSketchCircle(const GfxRenderer& renderer, const int cx, const int cy, const int radius,
                             const bool filled, const int thickness = 2, const bool black = true,
                             const uint8_t seed = 0) {
  if (radius <= 0) return;
  const int thick = std::max(2, thickness);
  if (filled) {
    for (int dy = -radius; dy <= radius; ++dy) {
      for (int dx = -radius; dx <= radius; ++dx) {
        const int wobble = kWobbleTable[(static_cast<unsigned>(dx + dy + seed)) & 15];
        const int effR = std::max(1, radius + (wobble > 0 ? 0 : wobble));
        if (dx * dx + dy * dy <= effR * effR) {
          renderer.drawPixel(cx + dx, cy + dy, black);
        }
      }
    }
    return;
  }

  int x = radius;
  int y = 0;
  int err = 1 - x;
  while (x >= y) {
    stampBrush(renderer, cx + x, cy + y, thick, black);
    stampBrush(renderer, cx + y, cy + x, thick, black);
    stampBrush(renderer, cx - y, cy + x, thick, black);
    stampBrush(renderer, cx - x, cy + y, thick, black);
    stampBrush(renderer, cx - x, cy - y, thick, black);
    stampBrush(renderer, cx - y, cy - x, thick, black);
    stampBrush(renderer, cx + y, cy - x, thick, black);
    stampBrush(renderer, cx + x, cy - y, thick, black);
    ++y;
    if (err < 0) {
      err += 2 * y + 1;
    } else {
      --x;
      err += 2 * (y - x) + 1;
    }
  }
}

inline void drawSketchSelection(const GfxRenderer& renderer, const int x, const int y, const int width,
                                const int height, const int radius = 10, const bool black = true,
                                const uint8_t seed = 0) {
  fillSketchRoundedRect(renderer, x, y, width, height, radius, black ? Color::Black : Color::White, seed);
}

}  // namespace SketchDraw
