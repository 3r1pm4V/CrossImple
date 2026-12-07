#pragma once

#include <cstdint>
#include <string>

class GfxRenderer;

namespace SleepCollage {
void drawBackground(const GfxRenderer& renderer, uint16_t libraryBookCount);
bool drawHero(const GfxRenderer& renderer, const std::string& coverPath, int centerX, int centerY, int maxWidth,
              int maxHeight);
}  // namespace SleepCollage
