#include "DashboardNoelTheme.h"

#if defined(CROSSINK_NOEL_EDITION)

#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "activities/reader/ReadingStatsUtils.h"
#include "components/UITheme.h"
#include "components/themes/SketchDraw.h"
#include "fontIds.h"
#include "util/ReaderStatusBarConfig.h"

namespace {
constexpr int kContentInsetX4 = 20;
constexpr int kContentInsetX3 = 75;

bool isWideScreen(const GfxRenderer& renderer) { return renderer.getScreenWidth() >= 560; }

int contentInset(const GfxRenderer& renderer) {
  const auto edges = renderer.getViewableInsets().rotated(static_cast<unsigned>(renderer.getOrientation())).edges;
  return std::max(isWideScreen(renderer) ? kContentInsetX3 : kContentInsetX4,
                  static_cast<int>(std::max(edges[1], edges[3])));
}

// Draw Fairy Lights Garland
void drawGarland(const GfxRenderer& renderer, int startX, int endX, int y, int swagsCount = 5, bool black = true) {
  if (endX <= startX || swagsCount <= 0) return;
  const float swagW = static_cast<float>(endX - startX) / swagsCount;
  for (int i = 0; i < swagsCount; ++i) {
    const int sx = startX + static_cast<int>(i * swagW);
    const int ex = startX + static_cast<int>((i + 1) * swagW);
    const int midX = (sx + ex) / 2;
    const int dropY = y + 5;

    renderer.drawLine(sx, y, midX, dropY, black);
    renderer.drawLine(midX, dropY, ex, y, black);

    renderer.fillRect(midX - 1, dropY, 3, 2, black);
    if (i % 2 == 0) {
      renderer.fillRect(midX - 2, dropY + 2, 4, 4, black);
    } else {
      renderer.drawRect(midX - 2, dropY + 2, 4, 4, black);
    }
  }
}

// Draw Pine Forest Border
void drawPineForest(const GfxRenderer& renderer, int startX, int endX, int groundY, bool black = true) {
  if (endX <= startX) return;
  const int treeW = 16;
  const int treeH = 18;
  const int numTrees = std::max(1, (endX - startX) / treeW);
  const int step = (endX - startX) / numTrees;

  SketchDraw::drawSketchLine(renderer, startX, groundY, endX, groundY, 2, black, 23);

  for (int i = 0; i < numTrees; ++i) {
    const int tx = startX + i * step + step / 2;
    const bool isSolid = (i % 2 == 0);

    const int topX[3] = {tx, tx - 4, tx + 4};
    const int topY[3] = {groundY - treeH, groundY - treeH + 6, groundY - treeH + 6};
    if (isSolid) {
      renderer.fillPolygon(topX, topY, 3, black);
    } else {
      renderer.drawLine(topX[0], topY[0], topX[1], topY[1], black);
      renderer.drawLine(topX[1], topY[1], topX[2], topY[2], black);
      renderer.drawLine(topX[2], topY[2], topX[0], topY[0], black);
    }

    const int midX[3] = {tx, tx - 6, tx + 6};
    const int midY[3] = {groundY - treeH + 5, groundY - treeH + 11, groundY - treeH + 11};
    if (isSolid) {
      renderer.fillPolygon(midX, midY, 3, black);
    } else {
      renderer.drawLine(midX[0], midY[0], midX[1], midY[1], black);
      renderer.drawLine(midX[1], midY[1], midX[2], midY[2], black);
      renderer.drawLine(midX[2], midY[2], midX[0], midY[0], black);
    }

    const int botX[3] = {tx, tx - 8, tx + 8};
    const int botY[3] = {groundY - treeH + 9, groundY, groundY};
    if (isSolid) {
      renderer.fillPolygon(botX, botY, 3, black);
    } else {
      renderer.drawLine(botX[0], botY[0], botX[1], botY[1], black);
      renderer.drawLine(botX[1], botY[1], botX[2], botY[2], black);
      renderer.drawLine(botX[2], botY[2], botX[0], botY[0], black);
    }
  }
}

// Festive Corner Ribbon on Book Cover (Top Right)
void drawFestiveCornerRibbon(const GfxRenderer& renderer, const Rect& coverRect, bool black = true) {
  const int rw = 32;
  const int rh = 32;
  const int rx = coverRect.x + coverRect.width - rw;
  const int ry = coverRect.y;

  const int px[4] = {rx, rx + 12, coverRect.x + coverRect.width, coverRect.x + coverRect.width};
  const int py[4] = {ry, ry, ry + rh, ry + rh - 12};
  renderer.fillPolygon(px, py, 4, black);

  for (int d = 6; d < rw + rh - 10; d += 4) {
    const int sx = rx + d / 2;
    const int sy = ry + d / 2;
    renderer.drawPixel(sx, sy, !black);
  }
}

void drawNoelDecorativeElements(const GfxRenderer& renderer, const Rect& coverRect, const int spanTop,
                                const int footerCenterY, const bool black = true) {
  const int W = renderer.getScreenWidth();
  const int inset = contentInset(renderer);
  const int footerTop = footerCenterY - 14;
  const int totalSpan = std::max(0, footerTop - spanTop);

  // Elements: Countdown (~18px) + Mid Garland (~8px) + Pine Forest (~18px)
  constexpr int kElementsTotalHeight = 44;
  const int availableGapSpace = std::max(0, totalSpan - kElementsTotalHeight);
  const int gap = std::clamp(availableGapSpace / 4, 6, 20);

  int daysUntilNoel = 32;
  ReadingStatsDateTime today;
  if (getCurrentLocalReadingStatsDateTime(today) && today.date.isValid()) {
    int targetYear = today.date.year;
    if (today.date.month == 12 && today.date.day > 25) {
      targetYear++;
    }
    ReadingStatsDate xmasDate{static_cast<uint16_t>(targetYear), 12, 25};
    daysUntilNoel = readingSpanDaysElapsed(today.date, xmasDate);
  }

  char countdownBuf[64];
  if (daysUntilNoel == 0) {
    snprintf(countdownBuf, sizeof(countdownBuf), "%s", tr(STR_CHRISTMAS_TODAY));
  } else if (daysUntilNoel == 1) {
    snprintf(countdownBuf, sizeof(countdownBuf), "%s", tr(STR_DAY_UNTIL_CHRISTMAS_FORMAT));
  } else {
    snprintf(countdownBuf, sizeof(countdownBuf), tr(STR_DAYS_UNTIL_CHRISTMAS_FORMAT),
             static_cast<unsigned>(daysUntilNoel));
  }

  const int countdownY = spanTop + gap;
  const int treeX = coverRect.x;
  const int treeW = 10;
  const int maxCountdownW = std::max(1, W - inset - (treeX + treeW + 6));
  int countdownFont = PLAYPEN_12_FONT_ID;
  if (renderer.getTextWidth(countdownFont, countdownBuf, EpdFontFamily::BOLD) > maxCountdownW) {
    countdownFont = PLAYPEN_10_FONT_ID;
  }
  const int textH = renderer.getLineHeight(countdownFont);
  const int iconCenterY = countdownY + textH / 2;
  const int treeTopY = iconCenterY - 7;
  const int treeBaseY = iconCenterY + 4;

  const int t1X[3] = {treeX + 5, treeX + 1, treeX + 9};
  const int t1Y[3] = {treeTopY, treeTopY + 6, treeTopY + 6};
  renderer.fillPolygon(t1X, t1Y, 3, black);

  const int t2X[3] = {treeX + 5, treeX - 1, treeX + 11};
  const int t2Y[3] = {treeTopY + 4, treeBaseY, treeBaseY};
  renderer.fillPolygon(t2X, t2Y, 3, black);
  renderer.fillRect(treeX + 4, treeBaseY, 3, 3, black);

  renderer.drawText(countdownFont, treeX + treeW + 6, countdownY, countdownBuf, black, EpdFontFamily::BOLD);

  const int midGarlandY = countdownY + textH + gap;
  if (midGarlandY + 8 <= footerTop - 2) {
    drawGarland(renderer, inset, W - inset, midGarlandY, isWideScreen(renderer) ? 7 : 5, black);
  }

  const int pineGroundY = std::min(footerTop - 4, midGarlandY + 8 + gap + 18);
  if (pineGroundY >= midGarlandY + 22) {
    drawPineForest(renderer, inset, W - inset, pineGroundY, black);
  }
}
}  // namespace

void DashboardNoelTheme::drawHeader(const GfxRenderer& renderer, Rect rect, const char* title, const char* subtitle,
                                    const bool readerContext, const bool showStatus, const bool filenameTitle) const {
  MinimalTheme::drawHeader(renderer, rect, title, subtitle, readerContext, showStatus, filenameTitle);
  if (!readerContext) {
    const char* headerText = tr(STR_CHRISTMAS_IS_COMING);
    const int fontId = UITheme::getDisplayStatusBarFontId();
    const int textW = renderer.getTextWidth(fontId, headerText, EpdFontFamily::BOLD);
    const int textX = (renderer.getScreenWidth() - textW) / 2;
    const int textY = UITheme::getTopStatusBarY(renderer) + ReaderStatusBarConfig::TOP_TEXT_INSET;
    renderer.fillRect(textX - 8, textY, textW + 16, renderer.getLineHeight(fontId) + 2, false);
    renderer.drawText(fontId, textX, textY, headerText, true, EpdFontFamily::BOLD);
  }
}

void DashboardNoelTheme::drawDashboardHeaderDecoration(const GfxRenderer& renderer, const Rect& rect,
                                                       const bool black) const {
  const int W = renderer.getScreenWidth();
  const int inset = contentInset(renderer);
  const int topGarlandY = std::max(28, rect.y - 12);
  drawGarland(renderer, inset, W - inset, topGarlandY, isWideScreen(renderer) ? 7 : 5, black);
}

void DashboardNoelTheme::drawBookCoverDecoration(const GfxRenderer& renderer, const Rect& coverRect,
                                                   const bool black) const {
  drawFestiveCornerRibbon(renderer, coverRect, black);
}

void DashboardNoelTheme::drawDashboardFooterDecoration(const GfxRenderer& renderer, const Rect& coverRect,
                                                       const int dividerY, const int footerCenterY,
                                                       const bool black) const {
  if (dividerY > coverRect.y + coverRect.height) {
    SketchDraw::drawSketchLine(renderer, contentInset(renderer), dividerY,
                               renderer.getScreenWidth() - contentInset(renderer), dividerY, 2, black, 21);
  }
  drawNoelDecorativeElements(renderer, coverRect, dividerY + 4, footerCenterY, black);
}

#endif  // CROSSINK_NOEL_EDITION
