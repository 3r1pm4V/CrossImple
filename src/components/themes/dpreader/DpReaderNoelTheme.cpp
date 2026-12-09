#include "DpReaderNoelTheme.h"

#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalPowerManager.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <string>

#include "RecentBooksStore.h"
#include "components/UITheme.h"
#include "components/icons/book.h"
#include "fontIds.h"
#include "sync/ReadingSessionLog.h"

namespace {

using Canvas = DpReaderTheme::Canvas;

Rect bannerRect(const Canvas& c) { return Rect{c.x(36), c.y(80), c.w(612), c.h(214)}; }

Rect continueRect(const Canvas& c) { return Rect{c.x(36), c.y(308), c.w(612), c.h(300)}; }

Rect promptRect(const Canvas& c) { return Rect{c.x(36), c.y(622), c.w(612), c.h(60)}; }

Rect recentTileRect(const Canvas& c, const int slot) {
  const int tileW = c.w(108);
  const int gap = c.w(18);
  return Rect{c.x(36) + slot * (tileW + gap), c.y(738), tileW, c.h(152)};
}

int daysUntilChristmas(bool& valid) {
  valid = false;
  if (!halClock.isAvailable()) return -1;
  struct tm tmNow{};
  if (!halClock.localTime(tmNow) || tmNow.tm_year + 1900 < 2024) return -1;
  valid = true;
  if (tmNow.tm_mon == 11 && tmNow.tm_mday == 25) return 0;

  struct tm target = tmNow;
  target.tm_mon = 11;
  target.tm_mday = 25;
  target.tm_hour = 0;
  target.tm_min = 0;
  target.tm_sec = 0;
  if (tmNow.tm_mon == 11 && tmNow.tm_mday > 25) {
    target.tm_year += 1;
  }
  struct tm today = tmNow;
  today.tm_hour = 0;
  today.tm_min = 0;
  today.tm_sec = 0;
  const time_t tNow = std::mktime(&today);
  const time_t tTarget = std::mktime(&target);
  if (tNow < 0 || tTarget < 0) return -1;
  return static_cast<int>((tTarget - tNow) / 86400);
}

void drawPineTree(const GfxRenderer& renderer, const int cx, const int topY, const int width, const int height) {
  const int trunkH = std::max(4, height / 6);
  const int foliageH = height - trunkH;
  for (int row = 0; row < foliageH; ++row) {
    const int halfW = std::max(1, ((row + 1) * (width / 2)) / std::max(1, foliageH));
    renderer.fillRect(cx - halfW, topY + row, halfW * 2, 1, false);
  }
  const int trunkW = std::max(3, width / 6);
  renderer.fillRect(cx - trunkW / 2, topY + foliageH, trunkW, trunkH, false);
}

void drawCrescentMoon(const GfxRenderer& renderer, const int cx, const int cy, const int r) {
  const int offset = std::max(3, r / 2);
  for (int dy = -r; dy <= r; ++dy) {
    for (int dx = -r; dx <= r; ++dx) {
      const int d2 = dx * dx + dy * dy;
      const int cutX = dx - offset;
      const int cutY = dy + offset / 3;
      if (d2 <= r * r && (cutX * cutX + cutY * cutY) > (r - 2) * (r - 2)) {
        renderer.drawPixel(cx + dx, cy + dy, false);
      }
    }
  }
}

void drawNoelBanner(const GfxRenderer& renderer, const Canvas& c, const Rect r, const int daysLeft,
                    const bool dateValid) {
  renderer.fillRoundedRect(r.x, r.y, r.width, r.height, c.w(20), Color::Black);

  // Snowflakes & stars in the night sky.
  static constexpr int16_t kSnow[][2] = {
      {310, 26}, {356, 52}, {404, 22}, {448, 44}, {508, 26}, {566, 36},
      {332, 86}, {388, 96}, {468, 82}, {548, 96}, {584, 78}, {426, 128},
  };
  for (const auto& pt : kSnow) {
    const int sx = r.x + c.w(pt[0]);
    const int sy = r.y + c.h(pt[1]);
    renderer.fillRect(sx, sy, 2, 2, false);
  }

  // Crescent moon & 3 layered pine trees on the right (kept clear of the countdown pill).
  drawCrescentMoon(renderer, r.x + c.w(554), r.y + c.h(50), std::max(8, c.w(18)));
  drawPineTree(renderer, r.x + c.w(402), r.y + c.h(94), c.w(76), c.h(110));
  drawPineTree(renderer, r.x + c.w(470), r.y + c.h(72), c.w(92), c.h(132));
  drawPineTree(renderer, r.x + c.w(544), r.y + c.h(102), c.w(76), c.h(102));

  // Left greeting text & countdown pill (drawn after trees so text is never occluded).
  const int textX = r.x + c.w(24);
  renderer.drawText(UI_10_FONT_ID, textX, r.y + c.h(20), "MERRY CHRISTMAS", false);
  const int titleLineH = renderer.getLineHeight(UI_12_FONT_ID);
  renderer.drawText(UI_12_FONT_ID, textX, r.y + c.h(54), tr(STR_NOEL_BANNER_LINE1), false, EpdFontFamily::BOLD);
  renderer.drawText(UI_12_FONT_ID, textX, r.y + c.h(54) + titleLineH + c.h(2), tr(STR_NOEL_BANNER_LINE2), false,
                    EpdFontFamily::BOLD);

  char pillBuf[48];
  if (dateValid && daysLeft >= 0) {
    snprintf(pillBuf, sizeof(pillBuf), tr(STR_NOEL_COUNTDOWN_FORMAT), daysLeft);
  } else {
    snprintf(pillBuf, sizeof(pillBuf), "%s", tr(STR_NOEL_MERRY));
  }
  const int maxPillW = r.width - c.w(48);
  const std::string pillStr = renderer.truncatedText(UI_10_FONT_ID, pillBuf, maxPillW - c.w(24));
  const int pillTextW = renderer.getTextWidth(UI_10_FONT_ID, pillStr.c_str());
  const int pillH = renderer.getLineHeight(UI_10_FONT_ID) + c.h(10);
  const int pillY = r.y + r.height - pillH - c.h(18);
  const int pillW = std::min(maxPillW, pillTextW + c.w(24));
  renderer.fillRoundedRect(textX, pillY, pillW, pillH, pillH / 2, Color::White);
  renderer.drawText(UI_10_FONT_ID, textX + c.w(12), pillY + c.h(5), pillStr.c_str(), true);
}

}  // namespace

void DpReaderNoelTheme::drawHeader(const GfxRenderer& renderer, Rect rect, const char* title, const char* subtitle,
                                   const bool backButton) const {
  if (backButton) {
    BaseTheme::drawHeader(renderer, rect, title, subtitle, backButton);
    return;
  }
  drawStatusStrip(renderer, canvasFor(renderer));
}

void DpReaderNoelTheme::drawRecentBookCover(GfxRenderer& renderer, Rect rect,
                                            const std::vector<RecentBook>& recentBooks, const int selectorIndex,
                                            bool& coverRendered, bool& coverBufferStored, bool& bufferRestored,
                                            std::function<bool()> storeCoverBuffer, const int progress) const {
  (void)rect;
  (void)coverRendered;
  (void)coverBufferStored;
  (void)bufferRestored;
  (void)storeCoverBuffer;
  const Canvas c = canvasFor(renderer);
  const int pct = std::clamp(progress < 0 ? 0 : progress, 0, 100);
  char pctText[16];
  snprintf(pctText, sizeof(pctText), "%d%%", pct);

  bool dateValid = false;
  const int daysLeft = daysUntilChristmas(dateValid);

  // 1. Noel Banner.
  drawNoelBanner(renderer, c, bannerRect(c), daysLeft, dateValid);

  // 2. Continue Reading Card.
  const Rect bookCard = continueRect(c);
  drawCard(renderer, bookCard, c.w(20));
  if (selectorIndex == 0 && !recentBooks.empty()) {
    renderer.drawRoundedRect(bookCard.x + 2, bookCard.y + 2, bookCard.width - 4, bookCard.height - 4, 2, c.w(18), true);
  }
  if (recentBooks.empty()) {
    const int iconSize = c.w(48);
    renderer.drawIcon(BookIcon, c.x(342) - iconSize / 2, bookCard.y + c.h(90), iconSize);
    const char* hint = tr(STR_NO_OPEN_BOOK);
    renderer.drawText(UI_12_FONT_ID, c.x(342) - renderer.getTextWidth(UI_12_FONT_ID, hint) / 2,
                      bookCard.y + c.h(156), hint);
  } else {
    const RecentBook& book = recentBooks.front();
    const Rect cover{c.x(56), bookCard.y + c.h(20), c.w(164), bookCard.height - c.h(40)};
    if (!drawCover(renderer, book, cover, UITheme::getInstance().getMetrics().homeCoverHeight)) {
      renderer.fillRoundedRect(cover.x, cover.y, cover.width, cover.height, c.w(10), Color::LightGray);
      renderer.drawRoundedRect(cover.x, cover.y, cover.width, cover.height, 1, c.w(10), true);
    }

    const int textX = c.x(240);
    const int textW = c.w(388);
    const int smallH = renderer.getLineHeight(UI_10_FONT_ID);
    const int lineH = renderer.getLineHeight(UI_12_FONT_ID);
    int y = bookCard.y + c.h(20);
    renderer.drawText(UI_10_FONT_ID, textX, y, tr(STR_CONTINUE_READING));
    y += smallH + c.h(6);

    const auto titleLines = renderer.wrappedText(UI_12_FONT_ID, book.title.c_str(), textW, 2, EpdFontFamily::BOLD);
    for (const auto& line : titleLines) {
      renderer.drawText(UI_12_FONT_ID, textX, y, line.c_str(), true, EpdFontFamily::BOLD);
      y += lineH + c.h(4);
    }
    if (!book.author.empty()) {
      const std::string author = renderer.truncatedText(UI_10_FONT_ID, book.author.c_str(), textW);
      renderer.drawText(UI_10_FONT_ID, textX, y, author.c_str());
    }

    const int btnH = lineH + c.h(14);
    const int btnY = bookCard.y + bookCard.height - btnH - c.h(18);
    const int barH = std::max(4, c.h(6));
    const int barY = btnY - barH - c.h(12);
    const int pctY = barY - lineH - c.h(6);
    renderer.drawText(UI_12_FONT_ID, textX, pctY, pctText, true, EpdFontFamily::BOLD);
    drawProgressBar(renderer, Rect{textX, barY, textW, barH}, pct);

    const char* resumeLbl = tr(STR_RESUME);
    const int btnW = std::min(textW, renderer.getTextWidth(UI_12_FONT_ID, resumeLbl, EpdFontFamily::BOLD) + c.w(40));
    renderer.fillRoundedRect(textX, btnY, btnW, btnH, btnH / 2, Color::Black);
    renderer.drawText(UI_12_FONT_ID, textX + c.w(20), btnY + c.h(7), resumeLbl, false, EpdFontFamily::BOLD);
  }

  // 3. Festive Prompt Pill.
  const Rect prompt = promptRect(c);
  drawCard(renderer, prompt, prompt.height / 2);
  const std::string promptText = renderer.truncatedText(UI_10_FONT_ID, tr(STR_NOEL_PROMPT), prompt.width - c.w(72));
  const int promptTextY = prompt.y + (prompt.height - renderer.getLineHeight(UI_10_FONT_ID)) / 2;
  renderer.drawText(UI_10_FONT_ID, prompt.x + c.w(24), promptTextY, promptText.c_str());
  renderer.drawText(UI_10_FONT_ID, prompt.x + prompt.width - c.w(32), promptTextY, "\xE2\x80\xBA");

  // 4. Recent Books Strip.
  renderer.drawText(UI_10_FONT_ID, c.x(36), c.y(698), tr(STR_MENU_RECENT_BOOKS), true, EpdFontFamily::BOLD);
  const int countShown = std::min(5, static_cast<int>(recentBooks.size()));
  for (int i = 0; i < countShown; ++i) {
    const Rect tile = recentTileRect(c, i);
    if (selectorIndex == i) {
      renderer.drawRoundedRect(tile.x - 2, tile.y - 2, tile.width + 4, tile.height + 4, 2, c.w(10), true);
    }
    if (!drawCover(renderer, recentBooks[i], tile, UITheme::getInstance().getMetrics().homeCoverHeight)) {
      renderer.fillRoundedRect(tile.x, tile.y, tile.width, tile.height, c.w(8), Color::LightGray);
      renderer.drawRoundedRect(tile.x, tile.y, tile.width, tile.height, 1, c.w(8), true);
    }
  }

  // 5. 3-Column Stats Strip.
  const int statsY = c.y(912);
  const int statsValH = renderer.getLineHeight(UI_12_FONT_ID);
  const int colW = c.w(204);
  char val[16];
  const auto drawCol = [&](const int col, const char* v, const char* lbl) {
    const int cx = c.x(36) + col * colW + colW / 2;
    renderer.drawText(UI_12_FONT_ID, cx - renderer.getTextWidth(UI_12_FONT_ID, v, EpdFontFamily::BOLD) / 2, statsY, v,
                      true, EpdFontFamily::BOLD);
    renderer.drawText(UI_10_FONT_ID, cx - renderer.getTextWidth(UI_10_FONT_ID, lbl) / 2, statsY + statsValH + c.h(4),
                      lbl);
  };
  if (dateValid && daysLeft >= 0) {
    snprintf(val, sizeof(val), "%d", daysLeft);
  } else {
    snprintf(val, sizeof(val), "--");
  }
  drawCol(0, val, tr(STR_NOEL_DAYS_LEFT));

  const unsigned wpm = readingSessionLog::latestWordsPerMinute();
  if (wpm == 0) {
    snprintf(val, sizeof(val), "--");
  } else {
    snprintf(val, sizeof(val), "%u", wpm);
  }
  drawCol(1, val, "WPM");

  if (progress >= 0) {
    snprintf(val, sizeof(val), "%d%%", pct);
  } else {
    snprintf(val, sizeof(val), "--");
  }
  drawCol(2, val, tr(STR_PROGRESS));
}

void DpReaderNoelTheme::drawButtonMenu(GfxRenderer& renderer, Rect rect, const int buttonCount,
                                        const int selectedIndex,
                                        const std::function<std::string(int index)>& buttonLabel,
                                        const std::function<UIIcon(int index)>& rowIcon) const {
  (void)rect;
  drawHomeNav(renderer, canvasFor(renderer), buttonCount, selectedIndex, buttonLabel, rowIcon);
}

bool DpReaderNoelTheme::homeTouchTarget(const GfxRenderer& renderer, Rect content, const int x, const int y,
                                        const int bookCount, const int menuCount, int& index) const {
  const Canvas c{content};
  const auto inside = [&](const Rect r) { return x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height; };
  if (bookCount > 0 && (inside(continueRect(c)) || inside(bannerRect(c)))) {
    index = 0;
    return true;
  }
  const int shown = std::min(5, bookCount);
  for (int i = 0; i < shown; ++i) {
    if (inside(recentTileRect(c, i))) {
      index = i;
      return true;
    }
  }
  if (inside(promptRect(c)) && menuCount > 0) {
    index = bookCount;  // open first menu action (Browse Files / Library)
    return true;
  }
  return homeNavTouch(renderer, x, y, bookCount, menuCount, index);
}
