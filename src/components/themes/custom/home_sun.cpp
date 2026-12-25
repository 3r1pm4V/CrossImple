#include "home_sun.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <ScalableBuiltins.h>
#include <Utf8.h>
#include <ft2build.h>
#include FT_FREETYPE_H

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "components/themes/SketchDraw.h"
#include "components/themes/ThemeHomeHelpers.h"
#include "components/themes/minimal/MinimalTheme.h"
#include "fontIds.h"

namespace {

constexpr int kPadX = 24;
constexpr int kHeaderH = 40;
constexpr uint32_t kDotHalfMin = 10;
constexpr uint32_t kDotFullMin = 40;
constexpr uint32_t kBgCacheTag = 0x53554E33U;  // 'SUN3'

// PSRAM cache for 11 large (~104px) serif bold characters: '0'-'9' and '%'
struct BigGlyph {
  uint8_t* mono = nullptr;  // 1bpp packed, row-aligned to pitch
  int width = 0;
  int height = 0;
  int pitch = 0;
  int left = 0;
  int top = 0;  // relative to baseline (positive = above baseline)
  int advance = 0;
};

class PsramBigDigitCache {
 public:
  ~PsramBigDigitCache() { release(); }

  void release() {
    for (auto& g : glyphs_) {
      home_launcher::freePsram(g.mono);
      g = BigGlyph{};
    }
    ready_ = false;
  }

  bool ensureBuilt(const int pixelHeight) {
    if (ready_ && pixelHeight_ == pixelHeight) return true;
    release();
    pixelHeight_ = pixelHeight;

    size_t ttfLen = 0;
    const uint8_t* ttfData = getBitterBoldTtfData(ttfLen);
    if (!ttfData || ttfLen == 0) return false;

    FT_Library lib = nullptr;
    FT_Face face = nullptr;
    if (FT_Init_FreeType(&lib) != 0) return false;
    if (FT_New_Memory_Face(lib, ttfData, static_cast<FT_Long>(ttfLen), 0, &face) != 0) {
      FT_Done_FreeType(lib);
      return false;
    }
    FT_Set_Pixel_Sizes(face, 0, static_cast<FT_UInt>(pixelHeight));

    static constexpr char kChars[11] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', '%'};
    for (int i = 0; i < 11; ++i) {
      if (FT_Load_Char(face, static_cast<FT_ULong>(kChars[i]), FT_LOAD_RENDER | FT_LOAD_TARGET_MONO) != 0) {
        FT_Done_Face(face);
        FT_Done_FreeType(lib);
        return false;
      }
      const FT_GlyphSlot slot = face->glyph;
      const FT_Bitmap& bm = slot->bitmap;
      BigGlyph& g = glyphs_[i];
      g.width = static_cast<int>(bm.width);
      g.height = static_cast<int>(bm.rows);
      g.pitch = std::abs(bm.pitch);
      g.left = slot->bitmap_left;
      g.top = slot->bitmap_top;
      g.advance = static_cast<int>(slot->advance.x >> 6);
      if (g.width > 0 && g.height > 0 && g.pitch > 0) {
        const size_t bytes = static_cast<size_t>(g.pitch) * static_cast<size_t>(g.height);
        g.mono = static_cast<uint8_t*>(home_launcher::allocPsram(bytes));
        if (!g.mono) {
          FT_Done_Face(face);
          FT_Done_FreeType(lib);
          return false;
        }
        for (int r = 0; r < g.height; ++r) {
          const uint8_t* srcRow = (bm.pitch >= 0) ? (bm.buffer + r * bm.pitch)
                                                  : (bm.buffer + (g.height - 1 - r) * (-bm.pitch));
          std::memcpy(g.mono + r * g.pitch, srcRow, static_cast<size_t>(g.pitch));
        }
      }
    }

    FT_Done_Face(face);
    FT_Done_FreeType(lib);
    ready_ = true;
    return true;
  }

  int measureWidth(const char* text, const int letterSpacing) const {
    if (!ready_ || !text) return 0;
    int w = 0;
    for (const char* p = text; *p; ++p) {
      const int idx = indexFor(*p);
      if (idx < 0) continue;
      w += glyphs_[idx].advance;
      if (*(p + 1)) w += letterSpacing;
    }
    return std::max(0, w);
  }

  void draw(const GfxRenderer& renderer, int x, const int baselineY, const char* text, const int letterSpacing) const {
    if (!ready_ || !text) return;
    for (const char* p = text; *p; ++p) {
      const int idx = indexFor(*p);
      if (idx < 0) continue;
      const BigGlyph& g = glyphs_[idx];
      if (g.mono) {
        const int gx0 = x + g.left;
        const int gy0 = baselineY - g.top;
        for (int r = 0; r < g.height; ++r) {
          const uint8_t* row = g.mono + r * g.pitch;
          for (int c = 0; c < g.width; ++c) {
            if (row[c >> 3] & (0x80 >> (c & 7))) {
              renderer.drawPixel(gx0 + c, gy0 + r, true);
            }
          }
        }
      }
      x += g.advance + letterSpacing;
    }
  }

 private:
  static int indexFor(const char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c == '%') return 10;
    return -1;
  }

  BigGlyph glyphs_[11];
  int pixelHeight_ = 0;
  bool ready_ = false;
};

PsramBigDigitCache gBigDigitCache;

void drawLetterSpacedText(const GfxRenderer& renderer, const int fontId, int x, const int y, const char* text,
                          const int spacingPx, const bool black,
                          const EpdFontFamily::Style style = EpdFontFamily::REGULAR) {
  if (!text) return;
  const unsigned char* p = reinterpret_cast<const unsigned char*>(text);
  char ch[5];
  while (*p) {
    const unsigned char* prev = p;
    const uint32_t cp = utf8NextCodepoint(&p);
    if (cp == 0) break;
    const size_t len = static_cast<size_t>(p - prev);
    if (len == 0 || len >= sizeof(ch)) continue;
    std::memcpy(ch, prev, len);
    ch[len] = '\0';
    renderer.drawText(fontId, x, y, ch, black, style);
    x += renderer.getTextWidth(fontId, ch, style) + spacingPx;
  }
}

int measureLetterSpacedText(const GfxRenderer& renderer, const int fontId, const char* text, const int spacingPx,
                            const EpdFontFamily::Style style = EpdFontFamily::REGULAR) {
  if (!text || text[0] == '\0') return 0;
  const unsigned char* p = reinterpret_cast<const unsigned char*>(text);
  char ch[5];
  int w = 0;
  int count = 0;
  while (*p) {
    const unsigned char* prev = p;
    const uint32_t cp = utf8NextCodepoint(&p);
    if (cp == 0) break;
    const size_t len = static_cast<size_t>(p - prev);
    if (len == 0 || len >= sizeof(ch)) continue;
    std::memcpy(ch, prev, len);
    ch[len] = '\0';
    w += renderer.getTextWidth(fontId, ch, style);
    ++count;
  }
  if (count > 1) w += (count - 1) * spacingPx;
  return w;
}

void drawCircleOutline(const GfxRenderer& renderer, const int cx, const int cy, const int r, const int thickness) {
  const int rOutSq = r * r;
  const int rIn = std::max(0, r - thickness);
  const int rInSq = rIn * rIn;
  for (int dy = -r; dy <= r; ++dy) {
    for (int dx = -r; dx <= r; ++dx) {
      const int d2 = dx * dx + dy * dy;
      if (d2 <= rOutSq && d2 >= rInSq) {
        renderer.drawPixel(cx + dx, cy + dy, true);
      }
    }
  }
}

void drawCircleHalf(const GfxRenderer& renderer, const int cx, const int cy, const int r, const int thickness) {
  drawCircleOutline(renderer, cx, cy, r, thickness);
  const int rSq = r * r;
  for (int dy = -r; dy <= r; ++dy) {
    for (int dx = -r; dx <= 0; ++dx) {
      if (dx * dx + dy * dy <= rSq) {
        renderer.drawPixel(cx + dx, cy + dy, true);
      }
    }
  }
}

void drawStaticSunBackground(const GfxRenderer& renderer, const HomeLauncherData& data) {
  renderer.clearScreen(0xFF);
  const int W = data.contentRect.width;
  const int H = data.contentRect.height;

  constexpr int coverW = 200;
  constexpr int coverH = 304;
  const int coverX = data.contentRect.x + W - kPadX - coverW;
  const int coverY = data.contentRect.y + 56;
  const int statsTopY = data.contentRect.y + 396;
  const int statsBotY = statsTopY + 98;
  const int statsW = W - kPadX * 2;

  // Soft-edged diagonal afternoon sunbeam (top-left & bottom-right window shadows using 4x4 Bayer dither,
  // leaving a bright diagonal sunbeam across the center, with no rectangular cutouts around text).
  static constexpr uint8_t kBayer4[4][4] = {
      {0, 8, 2, 10},
      {12, 4, 14, 6},
      {3, 11, 1, 9},
      {15, 7, 13, 5},
  };
  const float invW1 = 1.0f / static_cast<float>(std::max(1, (W * 54) / 100));
  const float invH1 = 1.0f / static_cast<float>(std::max(1, (H * 46) / 100));
  const float invW2 = 1.0f / static_cast<float>(std::max(1, (W * 74) / 100));
  const float invH2 = 1.0f / static_cast<float>(std::max(1, (H * 78) / 100));

  for (int y = 0; y < H; ++y) {
    const float fy1 = static_cast<float>(y) * invH1;
    const float fy2 = static_cast<float>(H - y) * invH2;
    const int by = y & 3;
    for (int x = 0; x < W; ++x) {
      // s1 > 0 inside top-left shadow; s2 > 0 inside bottom-right shadow
      const float s1 = 1.0f - (static_cast<float>(x) * invW1 + fy1);
      const float s2 = 1.0f - (static_cast<float>(W - x) * invW2 + fy2);
      const float s = std::max(s1, s2);
      if (s > 0.0f) {
        // Feather across edge and cap at 3/16 (~19%) density so black text on top remains crisp
        const int level = std::min(3, static_cast<int>(s * 10.0f) + 1);
        if (kBayer4[by][x & 3] < level) {
          renderer.drawPixel(data.contentRect.x + x, data.contentRect.y + y, true);
        }
      }
    }
  }

  // Cover frame (200x304 at right)
  renderer.fillRect(coverX, coverY, coverW, coverH, false);
  SketchDraw::drawSketchRoundedRect(renderer, coverX, coverY, coverW, coverH, 8, 2, true, 5);

  // Two stats boxes frame (top 2px, bottom 2px, vertical divider 2px)
  SketchDraw::drawSketchLine(renderer, data.contentRect.x + kPadX, statsTopY, data.contentRect.x + kPadX + statsW,
                             statsTopY, 2, true, 7);
  SketchDraw::drawSketchLine(renderer, data.contentRect.x + kPadX, statsBotY, data.contentRect.x + kPadX + statsW,
                             statsBotY, 2, true, 9);
  SketchDraw::drawSketchLine(renderer, data.contentRect.x + W / 2, statsTopY + 14, data.contentRect.x + W / 2,
                             statsBotY - 14, 2, true, 11);
}

void drawSunHeader(const GfxRenderer& renderer, const HomeLauncherData& data) {
  const int y = data.contentRect.y + 12;
  char leftBuf[40];
  char timeBuf[16];
  char batBuf[16];
  if (data.clockValid) {
    std::snprintf(leftBuf, sizeof(leftBuf), "%s · %02u/%02u", home_launcher::vietnameseWeekdayUpper(data.weekday),
                  data.day, data.month);
    std::snprintf(timeBuf, sizeof(timeBuf), "%02u:%02u", data.hour, data.minute);
  } else {
    std::snprintf(leftBuf, sizeof(leftBuf), "--/--");
    std::snprintf(timeBuf, sizeof(timeBuf), "--:--");
  }
  std::snprintf(batBuf, sizeof(batBuf), "%d%%", data.batteryPercent);

  drawLetterSpacedText(renderer, SMALL_FONT_ID, data.contentRect.x + kPadX, y, leftBuf, 1, true, EpdFontFamily::BOLD);
  const int tw = measureLetterSpacedText(renderer, SMALL_FONT_ID, timeBuf, 1, EpdFontFamily::BOLD);
  drawLetterSpacedText(renderer, SMALL_FONT_ID, data.contentRect.x + (data.contentRect.width - tw) / 2, y, timeBuf, 1,
                       true, EpdFontFamily::BOLD);
  const int bw = measureLetterSpacedText(renderer, SMALL_FONT_ID, batBuf, 1, EpdFontFamily::BOLD);
  drawLetterSpacedText(renderer, SMALL_FONT_ID, data.contentRect.x + data.contentRect.width - kPadX - bw, y, batBuf, 1,
                       true, EpdFontFamily::BOLD);
}

}  // namespace

void HomeSunLayout::home_draw_full(const GfxRenderer& renderer, const HomeLauncherData& data) {
  const uint32_t stateTag = home_launcher::computeStateTag(data);
  if (fullFrameCache_.matches(data.screenW, data.screenH, stateTag) && fullFrameCache_.blitToFramebuffer(renderer)) {
    return;
  }

  if (!bgCache_.matches(data.screenW, data.screenH, kBgCacheTag) || !bgCache_.blitToFramebuffer(renderer)) {
    drawStaticSunBackground(renderer, data);
    bgCache_.captureFromFramebuffer(renderer, data.screenW, data.screenH, kBgCacheTag);
  }

  drawSunHeader(renderer, data);

  const int W = data.contentRect.width;
  const int leftX = data.contentRect.x + kPadX;
  constexpr int coverW = 200;
  constexpr int coverH = 304;
  const int coverX = data.contentRect.x + W - kPadX - coverW;
  const int coverY = data.contentRect.y + 56;
  const int leftW = coverX - leftX - 18;

  // Right: 1-bit dithered cover (200x304)
  if (data.book && (!data.book->coverBmpPath.empty() || !data.book->path.empty())) {
    coverCache_.draw1BitCover(renderer, data.book->coverBmpPath, coverX + 2, coverY + 2, coverW - 4, coverH - 4,
                              data.book->path);
  } else {
    renderer.fillRectDither(coverX + 2, coverY + 2, coverW - 4, coverH - 4, Color::LightGray);
    renderer.drawText(SMALL_FONT_ID, coverX + 12, coverY + coverH - 28, tr(STR_CARD_COVER_PLACEHOLDER), true);
  }

  // Left: Large % (~84px serif bold, -3px tracking)
  const int pct = static_cast<int>(std::lround(data.progressPercent));
  char pctBuf[12];
  std::snprintf(pctBuf, sizeof(pctBuf), "%d%%", pct);

  int curY = coverY;
  if (gBigDigitCache.ensureBuilt(84)) {
    const int baselineY = curY + 68;
    gBigDigitCache.draw(renderer, leftX, baselineY, pctBuf, -3);
    curY = baselineY + 10;
  } else {
    ensureScalableBuiltinSize(const_cast<GfxRenderer&>(renderer), 1, 44);
    const int bigFallback = scalableBuiltinReaderFontId(1, 44);
    renderer.drawText(bigFallback, leftX, curY, pctBuf, true, EpdFontFamily::BOLD);
    curY += renderer.getLineHeight(bigFallback) + 4;
  }

  // Page label "Trang a / b" or "Page a / b"
  char pageBuf[32];
  if (data.totalPages > 0) {
    std::snprintf(pageBuf, sizeof(pageBuf), tr(STR_SUN_PAGE_FMT), static_cast<unsigned long>(data.currentPage),
                  static_cast<unsigned long>(data.totalPages));
  } else {
    std::snprintf(pageBuf, sizeof(pageBuf), "%s", tr(STR_SUN_PAGE_EMPTY));
  }
  renderer.drawText(SMALL_FONT_ID, leftX, curY, pageBuf, true);
  curY += renderer.getLineHeight(SMALL_FONT_ID) + 8;

  // Progress bar (h=10, border 2px) + "Continue ->" button at bottom of hero block
  const int btnH = 38;
  const int btnY = coverY + coverH - btnH;
  const int barY = btnY - 18;

  // Title (Playpen Bold) + Author (Playpen Medium), constrained strictly above barY
  const int titleFontId = renderer.filenameFontId(PLAYPEN_12_FONT_ID);
  const int authorFontId = renderer.filenameFontId(PLAYPEN_10_FONT_ID);
  const int authorLineH = renderer.getLineHeight(authorFontId);
  const int maxTitleLines = (barY - curY >= renderer.getLineHeight(titleFontId) * 2 + authorLineH + 10) ? 2 : 1;

  if (data.book) {
    const int titleLimitY = barY - authorLineH - 8;
    const char* titleStr = data.book->title.empty() ? tr(STR_CARD_NO_BOOK) : data.book->title.c_str();
    const auto titleLines = renderer.wrappedText(titleFontId, titleStr, leftW, maxTitleLines, EpdFontFamily::BOLD);
    for (const auto& line : titleLines) {
      if (curY + renderer.getLineHeight(titleFontId) > titleLimitY) break;
      renderer.drawText(titleFontId, leftX, curY, line.c_str(), true, EpdFontFamily::BOLD);
      curY += renderer.getLineHeight(titleFontId);
    }
    curY += 6;
    const std::string cleanedAuthor = home_launcher::cleanAuthorName(data.book->author);
    const char* authorStr = !cleanedAuthor.empty() ? cleanedAuthor.c_str() : "—";
    if (curY + authorLineH <= barY - 4) {
      char noParen[192];
      const char* cand = authorStr;
      if (renderer.getTextWidth(authorFontId, authorStr, EpdFontFamily::REGULAR) > leftW) {
        ThemeHomeHelpers::stripParentheticals(authorStr, noParen, sizeof(noParen));
        if (noParen[0] != '\0') cand = noParen;
      }
      const std::string line = renderer.truncatedText(authorFontId, cand, leftW, EpdFontFamily::REGULAR);
      renderer.drawText(authorFontId, leftX, curY, line.c_str(), true, EpdFontFamily::REGULAR);
    }
  } else {
    renderer.drawText(titleFontId, leftX, curY, tr(STR_CARD_NO_BOOK), true, EpdFontFamily::BOLD);
  }

  SketchDraw::drawSketchProgressBar(renderer, leftX, barY, leftW, 10, data.progressPercent / 100.0f, true, 9);

  SketchDraw::fillSketchRoundedRect(renderer, leftX, btnY, leftW, btnH, 8, Color::Black, 11);
  const char* btnLabel = tr(STR_SUN_CONTINUE);
  const int btnTextW = renderer.getTextWidth(PLAYPEN_12_FONT_ID, btnLabel, EpdFontFamily::BOLD);
  const int btnTextH = renderer.getLineHeight(PLAYPEN_12_FONT_ID);
  renderer.drawText(PLAYPEN_12_FONT_ID, leftX + (leftW - btnTextW) / 2, btnY + (btnH - btnTextH) / 2, btnLabel, false,
                    EpdFontFamily::BOLD);

  // 4. Two stats boxes side by side
  const int statsTopY = data.contentRect.y + 396;
  const int midX = data.contentRect.x + W / 2;
  ensureScalableBuiltinSize(const_cast<GfxRenderer&>(renderer), 1, 22);
  const int bigStatFont = scalableBuiltinReaderFontId(1, 22);

  renderer.drawText(SMALL_FONT_ID, leftX, statsTopY + 14, tr(STR_CARD_TODAY), true);
  char todayBuf[24];
  std::snprintf(todayBuf, sizeof(todayBuf), tr(STR_CARD_MINUTES_FMT), static_cast<unsigned long>(data.todayMinutes));
  renderer.drawText(bigStatFont, leftX, statsTopY + 38, todayBuf, true, EpdFontFamily::BOLD);

  const int rightStatX = midX + 18;
  renderer.drawText(SMALL_FONT_ID, rightStatX, statsTopY + 14, tr(STR_SUN_LAST_7_DAYS), true);
  char weekBuf[24];
  std::snprintf(weekBuf, sizeof(weekBuf), tr(STR_CARD_MINUTES_FMT),
                static_cast<unsigned long>(data.last7DaysTotalMinutes));
  renderer.drawText(bigStatFont, rightStatX, statsTopY + 38, weekBuf, true, EpdFontFamily::BOLD);

  // 5. Row of 7 circles (<10: empty, 10..39: half, >=40: full; today i==6 has double ring)
  const int circlesY = data.contentRect.y + 544;
  const int spanW = W - kPadX * 2;
  const int stepX = spanW / 7;
  for (int i = 0; i < 7; ++i) {
    const int cx = leftX + stepX * i + stepX / 2;
    const uint32_t m = data.last7DaysMinutes[i];
    if (m >= kDotFullMin) {
      SketchDraw::drawSketchCircle(renderer, cx, circlesY, 10, true, 2, true, static_cast<uint8_t>(i + 1));
    } else if (m >= kDotHalfMin) {
      drawCircleHalf(renderer, cx, circlesY, 10, 2);
    } else {
      SketchDraw::drawSketchCircle(renderer, cx, circlesY, 10, false, 2, true, static_cast<uint8_t>(i + 1));
    }
    if (i == 6) {
      SketchDraw::drawSketchCircle(renderer, cx, circlesY, 13, false, 2, true, 17);
    }
    const int lw = renderer.getTextWidth(SMALL_FONT_ID, data.last7DaysShort[i], EpdFontFamily::BOLD);
    renderer.drawText(SMALL_FONT_ID, cx - lw / 2, circlesY + 20, data.last7DaysShort[i], true, EpdFontFamily::BOLD);
  }

  // 6. Balanced summary strip below circles (fills empty space cleanly when quote is omitted)
  const int summaryY = data.contentRect.y + 608;
  const int line1H = renderer.getLineHeight(UI_12_FONT_ID);
  const int line2Y = summaryY + 2 + line1H + 6;
  const int barH = (data.totalPages > 0) ? (line2Y + renderer.getLineHeight(SMALL_FONT_ID) - summaryY) : (line1H + 4);
  renderer.fillRect(leftX, summaryY, 3, barH, true);
  const uint32_t avgMin = (data.last7DaysTotalMinutes + 3U) / 7U;
  char sumLine1[64];
  if (I18N.getLanguage() == Language::VI) {
    std::snprintf(sumLine1, sizeof(sumLine1), "Trung bình 7 ngày: %lu phút/ngày", static_cast<unsigned long>(avgMin));
  } else {
    std::snprintf(sumLine1, sizeof(sumLine1), "7-day daily average: %lu min/day", static_cast<unsigned long>(avgMin));
  }
  renderer.drawText(UI_12_FONT_ID, leftX + 12, summaryY + 2, sumLine1, true, EpdFontFamily::ITALIC);
  if (data.totalPages > 0) {
    char sumLine2[64];
    const uint32_t pagesLeft = data.totalPages > data.currentPage ? (data.totalPages - data.currentPage) : 0;
    if (I18N.getLanguage() == Language::VI) {
      std::snprintf(sumLine2, sizeof(sumLine2), "Còn %lu trang để hoàn thành", static_cast<unsigned long>(pagesLeft));
    } else {
      std::snprintf(sumLine2, sizeof(sumLine2), "%lu pages remaining in current book",
                    static_cast<unsigned long>(pagesLeft));
    }
    renderer.drawText(SMALL_FONT_ID, leftX + 12, line2Y, sumLine2, true);
  }
  fullFrameCache_.captureFromFramebuffer(renderer, data.screenW, data.screenH, stateTag);
}

void HomeSunLayout::home_tick_minute(const GfxRenderer& renderer, const HomeLauncherData& data) {
  home_draw_full(renderer, data);
}

void HomeSunLayout::home_on_data_changed(const GfxRenderer& renderer, const HomeLauncherData& data) {
  home_draw_full(renderer, data);
}

void AfternoonSunTheme::drawRecentBookCover(GfxRenderer& renderer, Rect rect,
                                            const std::vector<RecentBook>& recentBooks, int selectorIndex,
                                            bool& coverRendered, bool& coverBufferStored, bool& bufferRestored,
                                            const std::function<bool()>& storeCoverBuffer,
                                            const BookReadingStats* stats, float progressPercent,
                                            const GlobalReadingStats* globalStats,
                                            const char* currentChapterTitle) const {
  (void)rect;
  (void)selectorIndex;
  (void)coverBufferStored;
  (void)bufferRestored;
  (void)storeCoverBuffer;
  (void)stats;
  (void)globalStats;
  (void)currentChapterTitle;

  const auto data = home_launcher::buildHomeLauncherData(renderer, recentBooks, progressPercent,
                                                         EditorialTheme::getNavSelection());
  layout_.home_draw_full(renderer, data);
  coverRendered = true;
  MinimalTheme::drawHomeBottomDock(renderer, data.dockRect, data.selectedSlot, data.book != nullptr, false, true);
}
