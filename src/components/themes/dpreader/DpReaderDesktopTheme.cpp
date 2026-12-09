#include "DpReaderDesktopTheme.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <string>

#include "DesktopWallpaperBmp.h"
#include "RecentBooksStore.h"
#include "components/UITheme.h"
#include "components/icons/book.h"
#include "fontIds.h"

namespace {

using Canvas = DpReaderTheme::Canvas;

Rect wallpaperRect(const Canvas& c) { return Rect{c.x(36), c.y(92), c.w(612), c.h(408)}; }

Rect statsRect(const Canvas& c) { return Rect{c.x(36), c.y(516), c.w(612), c.h(176)}; }

Rect bookCardRect(const Canvas& c) { return Rect{c.x(36), c.y(708), c.w(612), c.h(366)}; }

void drawWallpaper(const GfxRenderer& renderer, const Canvas& c, const Rect card) {
  const int pad = std::max(6, c.w(12));
  const int dstX = card.x + pad;
  const int dstY = card.y + pad;
  const int dstW = card.width - pad * 2;
  const int dstH = card.height - pad * 2;
  if (dstW <= 0 || dstH <= 0) return;

  renderer.drawGray2bppImage(dstX, dstY, dstW, dstH, DESKTOP_WALLPAPER_2BPP, DESKTOP_WALLPAPER_W,
                             DESKTOP_WALLPAPER_H, DESKTOP_WALLPAPER_ROW_BYTES);
}

}  // namespace

void DpReaderDesktopTheme::drawHeader(const GfxRenderer& renderer, Rect rect, const char* title, const char* subtitle,
                                      const bool backButton) const {
  if (backButton) {
    BaseTheme::drawHeader(renderer, rect, title, subtitle, backButton);
    return;
  }
  drawStatusStrip(renderer, canvasFor(renderer));
}

void DpReaderDesktopTheme::drawRecentBookCover(GfxRenderer& renderer, Rect rect,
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

  // 1. Wallpaper card.
  const Rect wallpaper = wallpaperRect(c);
  drawCard(renderer, wallpaper, c.w(20));
  drawWallpaper(renderer, c, wallpaper);

  // 2. Stats card: progress on the left, goal ring on the right.
  const Rect stats = statsRect(c);
  drawCard(renderer, stats, c.w(20));
  renderer.drawText(UI_10_FONT_ID, c.x(60), c.y(530), tr(STR_PROGRESS));
  drawScaledText(renderer, NOTOSANS_18_FONT_ID, c.x(60), c.y(572), pctText, 384);
  const std::string featured = recentBooks.empty()
                                   ? std::string(tr(STR_NO_OPEN_BOOK))
                                   : renderer.truncatedText(UI_10_FONT_ID, recentBooks.front().title.c_str(), c.w(264));
  renderer.drawText(UI_10_FONT_ID, c.x(60), c.y(644), featured.c_str());
  for (int y = c.y(534); y <= c.y(672); y += 4) {
    renderer.drawPixel(c.x(342), y, true);
  }
  renderer.drawText(UI_10_FONT_ID, c.x(362), c.y(530), tr(STR_READING_GOAL));
  drawRing(renderer, c.x(576), c.y(602), c.w(30), std::max(2, c.w(7)), pct);
  renderer.drawText(UI_12_FONT_ID, c.x(362), c.y(592), pctText, true, EpdFontFamily::BOLD);
  renderer.drawText(UI_10_FONT_ID, c.x(362), c.y(644), tr(STR_PROGRESS));

  // 3. Continue-reading card.
  const Rect bookCard = bookCardRect(c);
  drawCard(renderer, bookCard, c.w(20));
  if (selectorIndex == 0 && !recentBooks.empty()) {
    renderer.drawRoundedRect(bookCard.x + 2, bookCard.y + 2, bookCard.width - 4, bookCard.height - 4, 2, c.w(18), true);
  }
  const int lineHeight = renderer.getLineHeight(UI_12_FONT_ID);
  const int headerY = c.y(734);
  renderer.drawText(UI_12_FONT_ID, c.x(60), headerY, tr(STR_CONTINUE_READING), true, EpdFontFamily::BOLD);
  const int headerBottom = headerY + lineHeight + c.h(6);
  renderer.drawLine(c.x(60), headerBottom, c.x(624), headerBottom);

  if (recentBooks.empty()) {
    const int iconSize = c.w(48);
    renderer.drawIcon(BookIcon, c.x(342) - iconSize / 2, c.y(856), iconSize);
    const char* hint = tr(STR_NO_OPEN_BOOK);
    renderer.drawText(UI_12_FONT_ID, c.x(342) - renderer.getTextWidth(UI_12_FONT_ID, hint) / 2, c.y(924), hint);
    return;
  }

  const RecentBook& book = recentBooks.front();
  const int contentTop = headerBottom + c.h(12);
  const int maxCoverH = std::max(c.h(140), (bookCard.y + bookCard.height - c.h(16)) - contentTop);
  const Rect cover{c.x(60), contentTop, c.w(168), std::min(c.h(224), maxCoverH)};
  if (!drawCover(renderer, book, cover, UITheme::getInstance().getMetrics().homeCoverHeight)) {
    renderer.fillRoundedRect(cover.x, cover.y, cover.width, cover.height, c.w(10), Color::LightGray);
    renderer.drawRoundedRect(cover.x, cover.y, cover.width, cover.height, 1, c.w(10), true);
  }

  const int textX = c.x(250);
  const int textWidth = c.w(372);
  int textY = contentTop;
  const auto titleLines = renderer.wrappedText(UI_12_FONT_ID, book.title.c_str(), textWidth, 2, EpdFontFamily::BOLD);
  for (const auto& line : titleLines) {
    renderer.drawText(UI_12_FONT_ID, textX, textY, line.c_str(), true, EpdFontFamily::BOLD);
    textY += lineHeight + c.h(4);
  }
  if (!book.author.empty()) {
    textY += c.h(4);
    const std::string author = renderer.truncatedText(UI_10_FONT_ID, book.author.c_str(), textWidth);
    renderer.drawText(UI_10_FONT_ID, textX, textY, author.c_str());
  }

  const int barH = std::max(4, c.h(6));
  const int barY = cover.y + cover.height - barH;
  const int statusY = barY - lineHeight - c.h(8);
  renderer.drawText(UI_12_FONT_ID, textX, statusY, pctText, true, EpdFontFamily::BOLD);
  const std::string resume = std::string(tr(STR_RESUME)) + " \xE2\x80\xBA";
  renderer.drawText(UI_12_FONT_ID, c.x(622) - renderer.getTextWidth(UI_12_FONT_ID, resume.c_str(), EpdFontFamily::BOLD),
                    statusY, resume.c_str(), true, EpdFontFamily::BOLD);
  drawProgressBar(renderer, Rect{textX, barY, textWidth, barH}, pct);
}

void DpReaderDesktopTheme::drawButtonMenu(GfxRenderer& renderer, Rect rect, const int buttonCount,
                                          const int selectedIndex,
                                          const std::function<std::string(int index)>& buttonLabel,
                                          const std::function<UIIcon(int index)>& rowIcon) const {
  (void)rect;
  drawHomeNav(renderer, canvasFor(renderer), buttonCount, selectedIndex, buttonLabel, rowIcon);
}

bool DpReaderDesktopTheme::homeTouchTarget(const GfxRenderer& renderer, Rect content, const int x, const int y,
                                           const int bookCount, const int menuCount, int& index) const {
  const Canvas c{content};
  const auto inside = [&](const Rect r) { return x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height; };
  if (inside(wallpaperRect(c)) || inside(statsRect(c)) || inside(bookCardRect(c))) {
    index = 0;  // featured book, or the first menu row when there is none
    return true;
  }
  return homeNavTouch(renderer, x, y, bookCount, menuCount, index);
}
