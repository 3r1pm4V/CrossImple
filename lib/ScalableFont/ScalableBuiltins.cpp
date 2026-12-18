#include "ScalableBuiltins.h"
#if CROSSINK_SCALABLE_FONTS
#include <GfxRenderer.h>
#include <Logging.h>

#include <optional>
#include <vector>

#include "../../src/ReaderFontSizeStep.h"
#include "../../src/fontIds.h"
#include "HalScalableFont.h"
#include "ScalableAssets.generated.h"
namespace {
std::optional<HalScalableFont> faces[8];
bool ready[2] = {};
uint64_t loadedSizesMask[2] = {};
const uint8_t* const assets[] = {lexenddeca_regularOutline,    lexenddeca_boldOutline,  lexenddeca_italicOutline,
                                 lexenddeca_bolditalicOutline, bitter_regularOutline,   bitter_boldOutline,
                                 bitter_italicOutline,         bitter_bolditalicOutline};
constexpr size_t lengths[] = {sizeof(lexenddeca_regularOutline), sizeof(lexenddeca_boldOutline),
                              sizeof(lexenddeca_italicOutline),  sizeof(lexenddeca_bolditalicOutline),
                              sizeof(bitter_regularOutline),     sizeof(bitter_boldOutline),
                              sizeof(bitter_italicOutline),      sizeof(bitter_bolditalicOutline)};
constexpr int ids[2][4] = {{LEXENDDECA_10_FONT_ID, LEXENDDECA_12_FONT_ID, LEXENDDECA_14_FONT_ID, LEXENDDECA_16_FONT_ID},
                           {BITTER_10_FONT_ID, BITTER_12_FONT_ID, BITTER_14_FONT_ID, BITTER_16_FONT_ID}};
}  // namespace
int scalableBuiltinFontId(int id) {
  for (unsigned f = 0; f < 2; ++f)
    for (unsigned s = 0; s < 4; ++s)
      if (ids[f][s] == id && !ready[f]) return UI_12_FONT_ID;
  const int result = int(uint32_t(id) ^ OutlineFingerprint ^ 0x53544600u ^ HalScalableFont::renderingRevision());
  return result ? result : 1;
}
const uint8_t* getBitterBoldTtfData(size_t& outLen) {
  outLen = lengths[5];
  return assets[5];
}

int scalableBuiltinReaderFontId(unsigned family, unsigned points) {
  if (family >= 2 || !ready[family]) return UI_12_FONT_ID;
  // Preserve existing cache IDs for the original four sizes.
  for (unsigned s = 0; s < 4; ++s)
    if (points == 10 + s * 2) return scalableBuiltinFontId(ids[family][s]);
  return scalableBuiltinFontId(0x54540000 | (family << 8) | points);
}
namespace {
bool openBuiltinFaces(const unsigned family) {
  if (family >= 2) return false;
  if (ready[family]) return true;
  for (unsigned style = 0; style < 4; ++style) {
    const unsigned i = family * 4 + style;
    faces[i].emplace();
    if (!faces[i]->openMemory(assets[i], lengths[i])) {
      for (unsigned s = 0; s <= style; ++s) faces[family * 4 + s].reset();
      return false;
    }
  }
  ready[family] = true;
  return true;
}

bool insertBuiltinPointSize(GfxRenderer& renderer, const unsigned family, const uint8_t points) {
  if (points < ScalableContentMinPointSize || points > ScalableContentMaxPointSize) return false;
  const uint64_t bit = 1ULL << (points - ScalableContentMinPointSize);
  if (loadedSizesMask[family] & bit) return true;
  const auto* const f0 = faces[family * 4]->atSize(points);
  const auto* const f1 = faces[family * 4 + 1]->atSize(points);
  const auto* const f2 = faces[family * 4 + 2]->atSize(points);
  const auto* const f3 = faces[family * 4 + 3]->atSize(points);
  if (!f0 || !f1 || !f2 || !f3) {
    LOG_ERR("TTF", "Built-in size %u unavailable", unsigned(points));
    return false;
  }
  const EpdFontFamily font(f0, f1, f2, f3);
  renderer.insertFont(scalableBuiltinReaderFontId(family, points), font);
  for (unsigned size = 0; size < 4; ++size) {
    if (points == 10 + size * 2) renderer.insertFont(ids[family][size], font);
  }
  loadedSizesMask[family] |= bit;
  return true;
}
}  // namespace

void ensureScalableBuiltinSize(GfxRenderer& renderer, unsigned family, uint8_t points) {
  ScalableFontAccess access;
  if (!openBuiltinFaces(family)) {
    LOG_ERR("TTF", "Built-in family unavailable; using UI recovery font");
    const auto it = renderer.getFontMap().find(UI_12_FONT_ID);
    if (it != renderer.getFontMap().end()) {
      for (unsigned size = 0; size < 4; ++size)
        renderer.insertFont(ids[family][size], it->second.withFallbackFonts(nullptr));
    }
    return;
  }
  insertBuiltinPointSize(renderer, family, points);
}

void ensureScalableBuiltinFamily(GfxRenderer& renderer, unsigned family) {
  ScalableFontAccess access;
  if (family >= 2) return;
  constexpr uint8_t sizeCount = ScalableContentMaxPointSize - ScalableContentMinPointSize + 1;
  constexpr uint64_t allMask = (sizeCount >= 64) ? ~0ULL : ((1ULL << sizeCount) - 1ULL);
  if (ready[family] && (loadedSizesMask[family] & allMask) == allMask) return;

  if (!openBuiltinFaces(family)) {
    LOG_ERR("TTF", "Built-in family unavailable; using UI recovery font");
    const auto it = renderer.getFontMap().find(UI_12_FONT_ID);
    if (it != renderer.getFontMap().end()) {
      for (unsigned size = 0; size < 4; ++size)
        // Recovery reader fonts must not borrow the selected UI font: the
        // latter can be released independently for selection/storage changes.
        renderer.insertFont(ids[family][size], it->second.withFallbackFonts(nullptr));
    }
    return;
  }

  for (uint8_t points = ScalableContentMinPointSize; points <= ScalableContentMaxPointSize; ++points) {
    if (!insertBuiltinPointSize(renderer, family, points)) break;
  }
}
#endif
