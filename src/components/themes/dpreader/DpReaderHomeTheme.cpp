#include "DpReaderHomeTheme.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <string>

#include "RecentBooksStore.h"
#include "components/UITheme.h"
#include "components/icons/book.h"
#include "fontIds.h"

namespace {

using Canvas = DpReaderTheme::Canvas;

Rect continueCardRect(const Canvas& c) { return Rect{c.x(36), c.y(184), c.w(612), c.h(378)}; }

Rect utilityCardRect(const Canvas& c) { return Rect{c.x(36), c.y(590), c.w(612), c.h(206)}; }

Rect utilityButtonRect(const Canvas& c, const int index, const int count) {
  constexpr int kSideInset = 24;  // design px inside the utility card
  constexpr int kGap = 12;
  const int usable = 612 - kSideInset * 2 - kGap * (count - 1);
  const int width = count > 0 ? usable / count : 0;
  return Rect{c.x(36 + kSideInset + index * (width + kGap)), c.y(650), c.w(width), c.h(124)};
}

Rect recentSlotRect(const Canvas& c, const int index) {
  return Rect{c.x(60 + index * 194), c.y(884), c.w(176), c.h(240)};
}

}  // namespace

void DpReaderHomeTheme::drawHeader(const GfxRenderer& renderer, Rect rect, const char* title, const char* subtitle,
                                   const bool backButton) const {
  if (backButton) {
    BaseTheme::drawHeader(renderer, rect, title, subtitle, backButton);
    return;
  }
  const Canvas c = canvasFor(renderer);
  drawStatusStrip(renderer, c);
  drawScaledText(renderer, NOTOSANS_18_FONT_ID, c.x(36), c.y(84), tr(STR_HOME_SHORTCUT), 2 * 256);
}

void DpReaderHomeTheme::drawRecentBookCover(GfxRenderer& renderer, Rect rect,
                                            const std::vector<RecentBook>& recentBooks, const int selectorIndex,
                                            bool& coverRendered, bool& coverBufferStored, bool& bufferRestored,
                                            std::function<bool()> storeCoverBuffer, const int progress) const {
  (void)rect;
  (void)coverRendered;
  (void)coverBufferStored;
  (void)bufferRestored;
  (void)storeCoverBuffer;
  const Canvas c = canvasFor(renderer);
  const Rect card = continueCardRect(c);
  const bool selected = selectorIndex == 0;
  drawCard(renderer, card, c.w(14));
  if (selected) {
    renderer.drawRoundedRect(card.x + 2, card.y + 2, card.width - 4, card.height - 4, 2, c.w(12), true);
  }

  renderer.drawText(UI_12_FONT_ID, c.x(60), c.y(212), tr(STR_CONTINUE_READING), true, EpdFontFamily::BOLD);

  if (recentBooks.empty()) {
    const char* hint = tr(STR_START_READING);
    renderer.drawText(UI_12_FONT_ID, c.x(342) - renderer.getTextWidth(UI_12_FONT_ID, hint) / 2, c.y(410), hint);
    return;
  }

  const RecentBook& book = recentBooks.front();
  const Rect cover{c.x(60), c.y(278), c.w(176), c.h(240)};
  const auto& metrics = UITheme::getInstance().getMetrics();
  if (!drawCover(renderer, book, cover, metrics.homeCoverHeight)) {
    renderer.fillRoundedRect(cover.x, cover.y, cover.width, cover.height, c.w(10), Color::LightGray);
    renderer.drawRoundedRect(cover.x, cover.y, cover.width, cover.height, 1, c.w(10), true);
    const int iconSize = std::min(cover.width, cover.height) / 3;
    renderer.drawIcon(BookIcon, cover.x + (cover.width - iconSize) / 2, cover.y + (cover.height - iconSize) / 2,
                      iconSize);
  }

  const int textX = c.x(264);
  const int textWidth = c.w(358);
  const int lineHeight = renderer.getLineHeight(UI_12_FONT_ID);
  int textY = c.y(286);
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

  const int pct = std::clamp(progress < 0 ? 0 : progress, 0, 100);
  char pctText[16];
  if (progress < 0) {
    snprintf(pctText, sizeof(pctText), "--");
  } else {
    snprintf(pctText, sizeof(pctText), "%d%%", pct);
  }
  drawScaledText(renderer, NOTOSANS_18_FONT_ID, textX, c.y(444), pctText, 384);
  const std::string resume = std::string(tr(STR_RESUME)) + " \xE2\x80\xBA";
  renderer.drawText(UI_12_FONT_ID, c.x(622) - renderer.getTextWidth(UI_12_FONT_ID, resume.c_str(), EpdFontFamily::BOLD),
                    c.y(482), resume.c_str(), true, EpdFontFamily::BOLD);
  drawProgressBar(renderer, Rect{textX, c.y(514), textWidth, std::max(4, c.h(6))}, pct);
}

void DpReaderHomeTheme::drawButtonMenu(GfxRenderer& renderer, Rect rect, const int buttonCount, const int selectedIndex,
                                       const std::function<std::string(int index)>& buttonLabel,
                                       const std::function<UIIcon(int index)>& rowIcon) const {
  (void)rect;
  const Canvas c = canvasFor(renderer);
  const Rect card = utilityCardRect(c);
  drawCard(renderer, card, c.w(12));
  renderer.drawText(UI_12_FONT_ID, c.x(60), c.y(612), tr(STR_UTILITIES), true, EpdFontFamily::BOLD);

  const int count = std::min(buttonCount, 5);
  for (int i = 0; i < count; ++i) {
    const Rect box = utilityButtonRect(c, i, count);
    const bool selected = selectedIndex == i;
    renderer.fillRoundedRect(box.x, box.y, box.width, box.height, c.w(16), selected ? Color::Black : Color::White);
    renderer.drawRoundedRect(box.x, box.y, box.width, box.height, 1, c.w(16), true);
    const uint8_t* icon = iconForName(rowIcon(i));
    if (icon != nullptr) {
      const int iconSize = c.w(38);
      renderer.drawIcon(icon, box.x + (box.width - iconSize) / 2, box.y + c.h(16), iconSize);
    }
    const std::string label = renderer.truncatedText(UI_10_FONT_ID, buttonLabel(i).c_str(), box.width - 8);
    renderer.drawText(UI_10_FONT_ID, box.x + (box.width - renderer.getTextWidth(UI_10_FONT_ID, label.c_str())) / 2,
                      box.y + c.h(68), label.c_str(), !selected);
  }
}

void DpReaderHomeTheme::drawHomeExtras(GfxRenderer& renderer, Rect content, const std::vector<RecentBook>& recentBooks,
                                       const int selectorIndex, const int progress) const {
  const Canvas c{content};
  const int pct = std::clamp(progress < 0 ? 0 : progress, 0, 100);
  char pctText[16];
  if (progress < 0) {
    snprintf(pctText, sizeof(pctText), "--");
  } else {
    snprintf(pctText, sizeof(pctText), "%d%%", pct);
  }
  const int pctWidth = renderer.getTextWidth(UI_12_FONT_ID, pctText);
  renderer.drawText(UI_12_FONT_ID, c.x(490) - pctWidth, c.y(104), pctText);
  drawRing(renderer, c.x(540), c.y(118), c.w(30), std::max(2, c.w(7)), pct);

  const int avatarRadius = c.w(30);
  fillCircle(renderer, c.x(618), c.y(118), avatarRadius, true);
  const int letterWidth = renderer.getTextWidth(UI_12_FONT_ID, "C", EpdFontFamily::BOLD);
  renderer.drawText(UI_12_FONT_ID, c.x(618) - letterWidth / 2, c.y(118) - renderer.getLineHeight(UI_12_FONT_ID) / 2,
                    "C", false, EpdFontFamily::BOLD);

  for (int i = 1; i < static_cast<int>(recentBooks.size()) && i <= 3; ++i) {
    const Rect slot = recentSlotRect(c, i - 1);
    const bool selected = selectorIndex == i;
    if (!drawCover(renderer, recentBooks[i], slot, UITheme::getInstance().getMetrics().homeCoverHeight)) {
      renderer.fillRoundedRect(slot.x, slot.y, slot.width, slot.height, c.w(10), Color::LightGray);
      const int iconSize = std::min(slot.width, slot.height) / 3;
      renderer.drawIcon(BookIcon, slot.x + (slot.width - iconSize) / 2, slot.y + (slot.height - iconSize) / 2,
                        iconSize);
    }
    renderer.drawRoundedRect(slot.x, slot.y, slot.width, slot.height, selected ? 2 : 1, c.w(10), true);
    const std::string title = renderer.truncatedText(UI_10_FONT_ID, recentBooks[i].title.c_str(), slot.width);
    renderer.drawText(UI_10_FONT_ID, slot.x + (slot.width - renderer.getTextWidth(UI_10_FONT_ID, title.c_str())) / 2,
                      slot.y + slot.height + c.h(10), title.c_str());
  }
}

bool DpReaderHomeTheme::homeTouchTarget(const GfxRenderer& renderer, Rect content, const int x, const int y,
                                        const int bookCount, const int menuCount, int& index) const {
  (void)renderer;
  const Canvas c{content};
  const auto inside = [&](const Rect r) { return x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height; };
  if (inside(continueCardRect(c))) {
    index = 0;  // featured book, or the first menu row when there is none
    return true;
  }
  const int count = std::min(menuCount - bookCount, 5);
  for (int i = 0; i < count; ++i) {
    if (inside(utilityButtonRect(c, i, count))) {
      index = bookCount + i;
      return true;
    }
  }
  for (int i = 1; i < bookCount && i <= 3; ++i) {
    if (inside(recentSlotRect(c, i - 1))) {
      index = i;
      return true;
    }
  }
  return false;
}
