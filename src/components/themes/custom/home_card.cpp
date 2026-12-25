#include "home_card.h"

#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <I18n.h>
#include <ScalableBuiltins.h>
#include <Utf8.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

#include "components/themes/SketchDraw.h"
#include "components/themes/ThemeHomeHelpers.h"
#include "components/themes/minimal/MinimalTheme.h"
#include "fontIds.h"

namespace {

constexpr int kCardMarginX = 14;
constexpr int kHeaderH = 38;
constexpr int kPadX = 16;
constexpr uint32_t kBgCacheTag = 0x43415233U;  // 'CAR3'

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
    x += renderer.getTextWidth(fontId, ch, style) + (cp == ' ' ? spacingPx + 3 : spacingPx);
  }
}

class TiltedStampCache {
 public:
  ~TiltedStampCache() {
    home_launcher::freePsram(bits_);
    bits_ = nullptr;
  }

  void draw(const GfxRenderer& renderer, const int fontId, const int centerX, const int centerY, const char* label) {
    if (!label) return;
    if (bits_ && cachedFontId_ == fontId && std::strcmp(cachedLabel_, label) == 0) {
      const int ox = centerX - w_ / 2;
      const int oy = centerY - h_ / 2;
      for (int y = 0; y < h_; ++y) {
        const uint8_t* row = bits_ + static_cast<size_t>(y) * static_cast<size_t>(w_);
        for (int x = 0; x < w_; ++x) {
          if (row[x]) renderer.drawPixel(ox + x, oy + y, true);
        }
      }
      return;
    }

    const int textW = renderer.getTextWidth(fontId, label, EpdFontFamily::BOLD);
    const int textH = renderer.getLineHeight(fontId);
    const int boxW = std::max(114, textW + 24);
    const int boxH = std::max(28, textH + 10);

    const int radW = boxW + 28;
    const int radH = boxH + 28;
    const int ox = centerX - radW / 2;
    const int oy = centerY - radH / 2;
    const int scrW = renderer.getScreenWidth();
    const int scrH = renderer.getScreenHeight();
    const uint8_t* fb = renderer.getWriteTarget();
    const size_t bufBytes = static_cast<size_t>(radW * radH);
    std::unique_ptr<uint8_t[]> savedBg(new (std::nothrow) uint8_t[bufBytes]);
    std::unique_ptr<uint8_t[]> stampSrc(new (std::nothrow) uint8_t[bufBytes]);
    if (!savedBg || !stampSrc || !fb || renderer.isStripTargetActive() || ox < 0 || oy < 0 || ox + radW > scrW ||
        oy + radH > scrH) {
      const int bx = centerX - boxW / 2;
      const int by = centerY - boxH / 2;
      renderer.drawRect(bx, by, boxW, boxH, 2, true);
      renderer.drawRect(bx + 3, by + 3, boxW - 6, boxH - 6, 1, true);
      renderer.drawText(fontId, centerX - textW / 2, centerY - textH / 2, label, true, EpdFontFamily::BOLD);
      return;
    }

    const auto orient = renderer.getOrientation();
    const bool isPortrait = (orient == GfxRenderer::Portrait || orient == GfxRenderer::PortraitInverted);
    const int panelW = isPortrait ? scrH : scrW;
    const int panelH = isPortrait ? scrW : scrH;
    const int panelStride = panelW / 8;

    auto readLogicalPixel = [&](const int lx, const int ly) -> uint8_t {
      int px = 0;
      int py = 0;
      switch (orient) {
        case GfxRenderer::Portrait:
          px = ly;
          py = panelH - 1 - lx;
          break;
        case GfxRenderer::PortraitInverted:
          px = panelW - 1 - ly;
          py = lx;
          break;
        case GfxRenderer::LandscapeClockwise:
          px = panelW - 1 - lx;
          py = panelH - 1 - ly;
          break;
        case GfxRenderer::LandscapeCounterClockwise:
        default:
          px = lx;
          py = ly;
          break;
      }
      if (px < 0 || px >= panelW || py < 0 || py >= panelH) return 0;
      const uint8_t b = fb[py * panelStride + (px >> 3)];
      return (b & (0x80 >> (px & 7))) ? 0 : 1;  // 1 = black
    };

    for (int y = 0; y < radH; ++y) {
      for (int x = 0; x < radW; ++x) {
        savedBg[y * radW + x] = readLogicalPixel(ox + x, oy + y);
      }
    }

    renderer.fillRect(ox, oy, radW, radH, false);
    const int bx = centerX - boxW / 2;
    const int by = centerY - boxH / 2;
    renderer.drawRect(bx, by, boxW, boxH, 2, true);
    renderer.drawRect(bx + 3, by + 3, boxW - 6, boxH - 6, 1, true);
    renderer.drawText(fontId, centerX - textW / 2, centerY - textH / 2 + 1, label, true, EpdFontFamily::BOLD);

    for (int y = 0; y < radH; ++y) {
      for (int x = 0; x < radW; ++x) {
        stampSrc[y * radW + x] = readLogicalPixel(ox + x, oy + y);
      }
    }

    for (int y = 0; y < radH; ++y) {
      for (int x = 0; x < radW; ++x) {
        renderer.drawPixel(ox + x, oy + y, savedBg[y * radW + x] != 0);
      }
    }

    if (capacity_ < bufBytes) {
      home_launcher::freePsram(bits_);
      bits_ = static_cast<uint8_t*>(home_launcher::allocPsram(bufBytes));
      capacity_ = bits_ ? bufBytes : 0;
    }
    if (bits_) {
      std::memset(bits_, 0, bufBytes);
      w_ = radW;
      h_ = radH;
      cachedFontId_ = fontId;
      std::snprintf(cachedLabel_, sizeof(cachedLabel_), "%s", label);
    }

    constexpr float kAngle = -6.0f * 3.14159265f / 180.0f;
    const float cosA = std::cos(kAngle);
    const float sinA = std::sin(kAngle);
    const float cx = radW * 0.5f;
    const float cy = radH * 0.5f;
    for (int dy = 0; dy < radH; ++dy) {
      for (int dx = 0; dx < radW; ++dx) {
        const float rx = dx - cx;
        const float ry = dy - cy;
        const int sx = static_cast<int>(std::round(rx * cosA + ry * sinA + cx));
        const int sy = static_cast<int>(std::round(-rx * sinA + ry * cosA + cy));
        if (sx >= 0 && sx < radW && sy >= 0 && sy < radH && stampSrc[sy * radW + sx]) {
          if (bits_) bits_[dy * radW + dx] = 1;
          renderer.drawPixel(ox + dx, oy + dy, true);
        }
      }
    }
  }

 private:
  uint8_t* bits_ = nullptr;
  size_t capacity_ = 0;
  int w_ = 0;
  int h_ = 0;
  int cachedFontId_ = -1;
  char cachedLabel_[24] = {};
};

TiltedStampCache gStampCache;

void drawStaticCardBackground(const GfxRenderer& renderer, const HomeLauncherData& data) {
  renderer.clearScreen(0xFF);
  const int cardX = data.contentRect.x + kCardMarginX;
  const int cardY = data.contentRect.y + kHeaderH;
  const int cardW = data.contentRect.width - kCardMarginX * 2;
  const int cardH = data.contentRect.height - kHeaderH - 6;
  const int innerX = cardX + kPadX;
  const int innerW = cardW - kPadX * 2;

  SketchDraw::drawSketchRoundedRect(renderer, cardX, cardY, cardW, cardH, 8, 2, true, 3);

  const int titleRuleY = cardY + 10 + renderer.getLineHeight(UI_12_FONT_ID) + 6;
  SketchDraw::drawSketchLine(renderer, innerX, titleRuleY, innerX + innerW, titleRuleY, 2, true, 5);
  SketchDraw::drawSketchLine(renderer, innerX, titleRuleY + 4, innerX + innerW, titleRuleY + 4, 2, true, 7);

  const int coverX = innerX;
  const int coverY = titleRuleY + 14;
  SketchDraw::drawSketchRoundedRect(renderer, coverX, coverY, 160, 228, 6, 2, true, 9);

  const int progBarY = coverY + 228 + 32;
  constexpr int progBarH = 14;
  (void)progBarH;

  const int tableTopY = progBarY + progBarH + 22;
  SketchDraw::drawSketchLine(renderer, innerX, tableTopY, innerX + innerW, tableTopY, 2, true, 11);
  const int tableHdrBotY = tableTopY + 28;
  SketchDraw::drawSketchLine(renderer, innerX, tableHdrBotY, innerX + innerW, tableHdrBotY, 2, true, 13);

  constexpr int rowH = 36;
  const int tableBotY = tableHdrBotY + 5 * rowH + 6;
  SketchDraw::drawSketchLine(renderer, innerX, tableBotY, innerX + innerW, tableBotY, 2, true, 15);
}

void drawHeaderStrip(const GfxRenderer& renderer, const HomeLauncherData& data) {
  const int y = data.contentRect.y + 10;
  char timeBuf[16];
  char dateBuf[24];
  char batBuf[16];
  if (data.clockValid) {
    std::snprintf(timeBuf, sizeof(timeBuf), "%02u:%02u", data.hour, data.minute);
    std::snprintf(dateBuf, sizeof(dateBuf), "%02u.%02u.%04u", data.day, data.month, data.year);
  } else {
    std::snprintf(timeBuf, sizeof(timeBuf), "--:--");
    std::snprintf(dateBuf, sizeof(dateBuf), "--.--.----");
  }
  std::snprintf(batBuf, sizeof(batBuf), "%d%%", data.batteryPercent);

  renderer.drawText(UI_12_FONT_ID, data.contentRect.x + kCardMarginX, y, timeBuf, true, EpdFontFamily::BOLD);
  const int dateW = renderer.getTextWidth(UI_12_FONT_ID, dateBuf, EpdFontFamily::BOLD);
  renderer.drawText(UI_12_FONT_ID, data.contentRect.x + (data.contentRect.width - dateW) / 2, y, dateBuf, true,
                    EpdFontFamily::BOLD);
  const int batW = renderer.getTextWidth(UI_12_FONT_ID, batBuf, EpdFontFamily::BOLD);
  renderer.drawText(UI_12_FONT_ID, data.contentRect.x + data.contentRect.width - kCardMarginX - batW, y, batBuf, true,
                    EpdFontFamily::BOLD);
}

}  // namespace

void HomeCardLayout::home_draw_full(const GfxRenderer& renderer, const HomeLauncherData& data) {
  const uint32_t stateTag = home_launcher::computeStateTag(data);
  if (fullFrameCache_.matches(data.screenW, data.screenH, stateTag) && fullFrameCache_.blitToFramebuffer(renderer)) {
    return;
  }

  if (!bgCache_.matches(data.screenW, data.screenH, kBgCacheTag) || !bgCache_.blitToFramebuffer(renderer)) {
    drawStaticCardBackground(renderer, data);
    bgCache_.captureFromFramebuffer(renderer, data.screenW, data.screenH, kBgCacheTag);
  }

  drawHeaderStrip(renderer, data);

  const int cardX = data.contentRect.x + kCardMarginX;
  const int cardY = data.contentRect.y + kHeaderH;
  const int cardW = data.contentRect.width - kCardMarginX * 2;
  const int innerX = cardX + kPadX;
  const int innerW = cardW - kPadX * 2;

  drawLetterSpacedText(renderer, UI_12_FONT_ID, innerX, cardY + 12, tr(STR_CARD_HEADER_TITLE), 2, true,
                       EpdFontFamily::BOLD);
  uint32_t cardSerial = 0;
  if (data.book) {
    const std::string& key = !data.book->path.empty() ? data.book->path : data.book->title;
    uint32_t h = 2166136261u;
    for (const unsigned char c : key) {
      h ^= c;
      h *= 16777619u;
    }
    cardSerial = (h % 999999u) + 1u;
  }
  char numBuf[24];
  std::snprintf(numBuf, sizeof(numBuf), tr(STR_CARD_NO_FMT), static_cast<unsigned long>(cardSerial));
  const int numW = renderer.getTextWidth(UI_12_FONT_ID, numBuf, EpdFontFamily::REGULAR);
  renderer.drawText(UI_12_FONT_ID, innerX + innerW - numW, cardY + 12, numBuf, true, EpdFontFamily::REGULAR);

  const int titleRuleY = cardY + 40;
  const int coverX = innerX;
  const int coverY = titleRuleY + 18;
  if (data.book && (!data.book->coverBmpPath.empty() || !data.book->path.empty())) {
    coverCache_.draw1BitCover(renderer, data.book->coverBmpPath, coverX + 2, coverY + 2, 156, 224, data.book->path);
  } else {
    renderer.fillRectDither(coverX + 2, coverY + 2, 156, 224, Color::LightGray);
    renderer.drawText(SMALL_FONT_ID, coverX + 12, coverY + 202, tr(STR_CARD_COVER_PLACEHOLDER), true);
  }

  const int infoX = coverX + 160 + 18;
  const int infoW = innerX + innerW - infoX;

  const int titleFontId = renderer.filenameFontId(PLAYPEN_12_FONT_ID);
  const int authorFontId = renderer.filenameFontId(PLAYPEN_10_FONT_ID);

  int curY = coverY;
  renderer.drawText(SMALL_FONT_ID, infoX, curY, tr(STR_CARD_LABEL_TITLE), true);
  curY += renderer.getLineHeight(SMALL_FONT_ID) + 4;

  const char* titleStr =
      (data.book && !data.book->title.empty()) ? data.book->title.c_str() : tr(STR_CARD_NO_BOOK);
  const auto titleLines = renderer.wrappedText(titleFontId, titleStr, infoW, 2, EpdFontFamily::BOLD);
  for (const auto& line : titleLines) {
    renderer.drawText(titleFontId, infoX, curY, line.c_str(), true, EpdFontFamily::BOLD);
    curY += renderer.getLineHeight(titleFontId) + 2;
  }
  curY += 4;
  SketchDraw::drawSketchLine(renderer, infoX, curY, infoX + infoW, curY, 2, true, 17);
  curY += 8;

  renderer.drawText(SMALL_FONT_ID, infoX, curY, tr(STR_CARD_LABEL_AUTHOR), true);
  curY += renderer.getLineHeight(SMALL_FONT_ID) + 4;
  const std::string cleanedAuthor = data.book ? home_launcher::cleanAuthorName(data.book->author) : std::string{};
  const char* authorStr = !cleanedAuthor.empty() ? cleanedAuthor.c_str() : "—";
  char noParen[192];
  const char* cand = authorStr;
  if (renderer.getTextWidth(authorFontId, authorStr, EpdFontFamily::REGULAR) > infoW) {
    ThemeHomeHelpers::stripParentheticals(authorStr, noParen, sizeof(noParen));
    if (noParen[0] != '\0') cand = noParen;
  }
  const std::string authorLine = renderer.truncatedText(authorFontId, cand, infoW, EpdFontFamily::REGULAR);
  renderer.drawText(authorFontId, infoX, curY, authorLine.c_str(), true);
  curY += renderer.getLineHeight(authorFontId) + 6;
  SketchDraw::drawSketchLine(renderer, infoX, curY, infoX + infoW, curY, 2, true, 19);

  const int stampCenterY = std::max(curY + 26, coverY + 198);
  gStampCache.draw(renderer, UI_12_FONT_ID, infoX + infoW / 2, std::min(stampCenterY, coverY + 214),
                   data.book ? tr(STR_CARD_STAMP_READING) : tr(STR_CARD_STAMP_EMPTY));

  const int progLabelY = coverY + 228 + 14;
  const int progBarY = coverY + 228 + 36;
  constexpr int progBarH = 14;
  const int pct = static_cast<int>(std::lround(data.progressPercent));
  char progLeft[32];
  char progRight[32];
  std::snprintf(progLeft, sizeof(progLeft), tr(STR_CARD_PROGRESS_FMT), pct);
  if (data.totalPages > 0) {
    std::snprintf(progRight, sizeof(progRight), tr(STR_CARD_PAGE_UPPER_FMT),
                  static_cast<unsigned long>(data.currentPage), static_cast<unsigned long>(data.totalPages));
  } else {
    std::snprintf(progRight, sizeof(progRight), "%s", tr(STR_CARD_PAGE_UPPER_EMPTY));
  }
  renderer.drawText(SMALL_FONT_ID, innerX, progLabelY, progLeft, true);
  const int prW = renderer.getTextWidth(SMALL_FONT_ID, progRight, EpdFontFamily::BOLD);
  renderer.drawText(SMALL_FONT_ID, innerX + innerW - prW, progLabelY, progRight, true, EpdFontFamily::BOLD);

  SketchDraw::drawSketchProgressBar(renderer, innerX, progBarY, innerW, progBarH, data.progressPercent / 100.0f, true,
                                    21);

  const int tableTopY = progBarY + progBarH + 22;
  const int tableHdrY = tableTopY + 7;
  const int barX = innerX + 114;
  constexpr int maxBarW = 190;
  drawLetterSpacedText(renderer, SMALL_FONT_ID, innerX, tableHdrY, tr(STR_CARD_LAST_5_DAYS), 2, true);
  const char* colMinLabel = tr(STR_CARD_COL_MIN);
  const int phutW = renderer.getTextWidth(SMALL_FONT_ID, colMinLabel);
  renderer.drawText(SMALL_FONT_ID, innerX + innerW - phutW - 4, tableHdrY, colMinLabel, true);

  uint32_t maxMin = 1;
  for (int i = 2; i < 7; ++i) {
    if (data.last7DaysMinutes[i] > maxMin) maxMin = data.last7DaysMinutes[i];
  }

  const int tableHdrBotY = tableTopY + 28;
  constexpr int rowH = 36;
  constexpr int barH = 14;
  const int rowTextH = renderer.getTextHeight(UI_10_FONT_ID);
  const int rowAsc = renderer.getFontAscenderSize(UI_10_FONT_ID);
  const int textYOff = std::max(2, (rowH - rowTextH) / 2 - 1);
  const int barYOff = std::max(4, textYOff + rowAsc - barH);
  for (int idx = 0; idx < 5; ++idx) {
    const int i = idx + 2;
    const int rowY = tableHdrBotY + idx * rowH;
    renderer.drawText(UI_10_FONT_ID, innerX, rowY + textYOff, data.last7DaysDate[i], true);
    if (data.last7DaysMinutes[i] > 0) {
      const int bw = std::max(6, static_cast<int>((data.last7DaysMinutes[i] * maxBarW) / maxMin));
      renderer.fillRect(barX, rowY + barYOff, bw, barH, true);
    }
    char minBuf[16];
    std::snprintf(minBuf, sizeof(minBuf), "%lu", static_cast<unsigned long>(data.last7DaysMinutes[i]));
    const int mw = renderer.getTextWidth(UI_10_FONT_ID, minBuf);
    renderer.drawText(UI_10_FONT_ID, innerX + innerW - mw, rowY + textYOff, minBuf, true);
  }

  const int footY = tableHdrBotY + 5 * rowH + 20;
  renderer.drawText(SMALL_FONT_ID, innerX, footY + 6, tr(STR_CARD_TODAY), true);
  char todayBuf[24];
  if (data.todayMinutes == 0) {
    std::snprintf(todayBuf, sizeof(todayBuf), "0m");
  } else {
    ThemeHomeHelpers::formatCompactDuration(data.todayMinutes * 60u, todayBuf, sizeof(todayBuf));
  }
  const int todayMaxW = std::max(1, innerW - renderer.getTextWidth(SMALL_FONT_ID, tr(STR_CARD_TODAY)) - 12);
  const int todayFontId =
      renderer.getTextWidth(PLAYPEN_16_FONT_ID, todayBuf, EpdFontFamily::BOLD) > todayMaxW ? PLAYPEN_12_FONT_ID
                                                                                          : PLAYPEN_16_FONT_ID;
  const int tw = renderer.getTextWidth(todayFontId, todayBuf, EpdFontFamily::BOLD);
  renderer.drawText(todayFontId, innerX + innerW - tw, footY, todayBuf, true, EpdFontFamily::BOLD);
  fullFrameCache_.captureFromFramebuffer(renderer, data.screenW, data.screenH, stateTag);
}

void HomeCardLayout::home_tick_minute(const GfxRenderer& renderer, const HomeLauncherData& data) {
  renderer.fillRect(data.contentRect.x, data.contentRect.y, data.contentRect.width, kHeaderH, false);
  drawHeaderStrip(renderer, data);
}

void HomeCardLayout::home_on_data_changed(const GfxRenderer& renderer, const HomeLauncherData& data) {
  home_draw_full(renderer, data);
}

void LibraryCardTheme::drawRecentBookCover(GfxRenderer& renderer, Rect rect, const std::vector<RecentBook>& recentBooks,
                                           int selectorIndex, bool& coverRendered, bool& coverBufferStored,
                                           bool& bufferRestored, const std::function<bool()>& storeCoverBuffer,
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
