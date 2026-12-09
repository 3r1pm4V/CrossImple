#include "DpReaderDashboardTheme.h"

#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalPowerManager.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <string>

#include "RecentBooksStore.h"
#include "components/UITheme.h"
#include "components/icons/book.h"
#include "fontIds.h"
#include "sync/ReadingSessionLog.h"

namespace {

using Canvas = DpReaderTheme::Canvas;

Rect heroRect(const Canvas& c) { return Rect{c.x(36), c.y(92), c.w(360), c.h(540)}; }

Rect continueButtonRect(const Canvas& c) { return Rect{c.x(36), c.y(976), c.w(612), c.h(76)}; }

void drawStatRow(const GfxRenderer& renderer, const Canvas& c, const int rightX, const int y, const char* value,
                 const char* label) {
  const int valueWidth = renderer.getTextWidth(UI_12_FONT_ID, value, EpdFontFamily::BOLD);
  renderer.drawText(UI_12_FONT_ID, rightX - valueWidth, c.y(y), value, true, EpdFontFamily::BOLD);
  const std::string truncated = renderer.truncatedText(UI_10_FONT_ID, label, c.w(232));
  renderer.drawText(UI_10_FONT_ID, rightX - renderer.getTextWidth(UI_10_FONT_ID, truncated.c_str()), c.y(y + 32),
                    truncated.c_str());
}

}  // namespace

void DpReaderDashboardTheme::drawHeader(const GfxRenderer& renderer, Rect rect, const char* title, const char* subtitle,
                                        const bool backButton) const {
  if (backButton) {
    BaseTheme::drawHeader(renderer, rect, title, subtitle, backButton);
    return;
  }
  drawStatusStrip(renderer, canvasFor(renderer));
}

void DpReaderDashboardTheme::drawRecentBookCover(GfxRenderer& renderer, Rect rect,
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
  char value[32];

  // 1. Hero cover.
  const Rect hero = heroRect(c);
  if (!recentBooks.empty() &&
      drawCover(renderer, recentBooks.front(), hero, UITheme::getInstance().getMetrics().homeCoverHeight)) {
    renderer.drawRoundedRect(hero.x, hero.y, hero.width, hero.height, 1, c.w(12), true);
  } else {
    renderer.fillRoundedRect(hero.x, hero.y, hero.width, hero.height, c.w(12), Color::LightGray);
    renderer.drawRoundedRect(hero.x, hero.y, hero.width, hero.height, 1, c.w(12), true);
    const int iconSize = c.w(48);
    renderer.drawIcon(BookIcon, hero.x + (hero.width - iconSize) / 2, hero.y + (hero.height - iconSize) / 2, iconSize);
  }
  if (selectorIndex == 0 && !recentBooks.empty()) {
    renderer.drawRoundedRect(hero.x - 2, hero.y - 2, hero.width + 4, hero.height + 4, 2, c.w(14), true);
  }

  // 2. Right-hand stats column (5 rows spaced along the hero cover height).
  const int rightX = c.x(648);
  snprintf(value, sizeof(value), "%d%%", pct);
  drawStatRow(renderer, c, rightX, 100, value, tr(STR_PROGRESS));

  const unsigned wpm = readingSessionLog::latestWordsPerMinute();
  if (wpm == 0) {
    snprintf(value, sizeof(value), "--");
  } else {
    snprintf(value, sizeof(value), "%u", wpm);
  }
  drawStatRow(renderer, c, rightX, 238, value, "WPM");

  char timeBuf[16] = "--:--";
  if (halClock.isAvailable()) {
    (void)halClock.formatTime(timeBuf, sizeof(timeBuf), SETTINGS.clockFormat == 1);
  }
  drawStatRow(renderer, c, rightX, 376, timeBuf, tr(STR_CLOCK));

  snprintf(value, sizeof(value), "%u", static_cast<unsigned>(recentBooks.size()));
  drawStatRow(renderer, c, rightX, 514, value, tr(STR_MENU_RECENT_BOOKS));

  // 3. Title, author and progress bar block.
  if (!recentBooks.empty()) {
    const RecentBook& book = recentBooks.front();
    int textY = c.y(644);
    const int lineHeight = renderer.getLineHeight(UI_12_FONT_ID);
    const auto lines = renderer.wrappedText(UI_12_FONT_ID, book.title.c_str(), c.w(612), 2, EpdFontFamily::BOLD);
    for (const auto& line : lines) {
      renderer.drawText(UI_12_FONT_ID, c.x(36), textY, line.c_str(), true, EpdFontFamily::BOLD);
      textY += lineHeight + c.h(6);
    }
    if (!book.author.empty()) {
      const std::string author = renderer.truncatedText(UI_10_FONT_ID, book.author.c_str(), c.w(612));
      renderer.drawText(UI_10_FONT_ID, c.x(36), textY, author.c_str());
    }
    drawProgressBar(renderer, Rect{c.x(36), c.y(782), c.w(612), std::max(4, c.h(6))}, pct);
  } else {
    const char* hint = tr(STR_START_READING);
    renderer.drawText(UI_12_FONT_ID, c.x(342) - renderer.getTextWidth(UI_12_FONT_ID, hint) / 2, c.y(700), hint);
  }

  // 4. Footer summary and continue action.
  renderer.drawLine(c.x(36), c.y(808), c.x(648), c.y(808));
  char left[64];
  if (pct >= 0) {
    snprintf(left, sizeof(left), "%s %d%%", tr(STR_PROGRESS), pct);
  } else {
    snprintf(left, sizeof(left), "%s", tr(STR_CONTINUE_READING));
  }
  renderer.drawText(UI_10_FONT_ID, c.x(36), c.y(840), left);
  char right[64];
  snprintf(right, sizeof(right), "%u %s", static_cast<unsigned>(recentBooks.size()), tr(STR_MENU_RECENT_BOOKS));
  renderer.drawText(UI_10_FONT_ID, c.x(648) - renderer.getTextWidth(UI_10_FONT_ID, right), c.y(840), right);

  const Rect button = continueButtonRect(c);
  renderer.fillRoundedRect(button.x, button.y, button.width, button.height, c.w(20), Color::Black);
  if (selectorIndex == (recentBooks.empty() ? 1 : 0)) {
    renderer.drawRoundedRect(button.x - 2, button.y - 2, button.width + 4, button.height + 4, 2, c.w(22), true);
  }
  const std::string action = std::string(recentBooks.empty() ? tr(STR_LIBRARY) : tr(STR_RESUME)) + " \xE2\x80\xBA";
  renderer.drawText(UI_12_FONT_ID, button.x + (button.width - renderer.getTextWidth(UI_12_FONT_ID, action.c_str())) / 2,
                    button.y + (button.height - renderer.getLineHeight(UI_12_FONT_ID)) / 2, action.c_str(), false);
}

void DpReaderDashboardTheme::drawButtonMenu(GfxRenderer& renderer, Rect rect, const int buttonCount,
                                            const int selectedIndex,
                                            const std::function<std::string(int index)>& buttonLabel,
                                            const std::function<UIIcon(int index)>& rowIcon) const {
  (void)rect;
  drawHomeNav(renderer, canvasFor(renderer), buttonCount, selectedIndex, buttonLabel, rowIcon);
}

bool DpReaderDashboardTheme::homeTouchTarget(const GfxRenderer& renderer, Rect content, const int x, const int y,
                                             const int bookCount, const int menuCount, int& index) const {
  const Canvas c{content};
  const auto inside = [&](const Rect r) { return x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height; };
  if (inside(heroRect(c))) {
    index = 0;  // featured book, or the first menu row when there is none
    return true;
  }
  if (inside(continueButtonRect(c))) {
    if (menuCount <= 0) return false;
    index = bookCount > 0 ? 0 : std::min(bookCount + 1, menuCount - 1);
    return true;
  }
  return homeNavTouch(renderer, x, y, bookCount, menuCount, index);
}
