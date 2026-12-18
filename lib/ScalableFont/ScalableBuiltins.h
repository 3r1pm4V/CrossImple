#pragma once
#include <cstddef>
#include <cstdint>
#if CROSSINK_SCALABLE_FONTS
class GfxRenderer;
void ensureScalableBuiltinFamily(GfxRenderer& renderer, unsigned family);
void ensureScalableBuiltinSize(GfxRenderer& renderer, unsigned family, uint8_t points);
int scalableBuiltinFontId(int legacyId);
int scalableBuiltinReaderFontId(unsigned family, unsigned points);
const uint8_t* getBitterBoldTtfData(size_t& outLen);
#endif
