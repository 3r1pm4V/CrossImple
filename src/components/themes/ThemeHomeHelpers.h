#pragma once

#include <Bitmap.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>
#include <I18nKeys.h>
#include <Logging.h>
#include <Utf8.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "RecentBooksStore.h"
#include "components/UITheme.h"
#include "components/themes/SketchDraw.h"
#include "components/themes/ThemeTextHelpers.h"
#include "fontIds.h"

namespace ThemeHomeHelpers {

using ThemeTextHelpers::containsCjk;

inline void formatCompactDuration(const uint32_t seconds, char* buf, const size_t len) {
  if (!buf || len == 0) return;
  if (seconds < 60) {
    snprintf(buf, len, "%s", tr(STR_STATS_LESS_THAN_MIN));
    return;
  }
  const uint32_t minutes = (seconds + 30u) / 60u;
  if (minutes < 60) {
    snprintf(buf, len, "%lum", static_cast<unsigned long>(minutes));
    return;
  }
  const uint32_t hours = minutes / 60u;
  const uint32_t remainder = minutes % 60u;
  if (remainder == 0) {
    snprintf(buf, len, "%luh", static_cast<unsigned long>(hours));
  } else {
    snprintf(buf, len, "%luh %lum", static_cast<unsigned long>(hours), static_cast<unsigned long>(remainder));
  }
}

inline void stripParentheticals(const char* src, char* dst, const size_t dstLen) {
  if (!dst || dstLen == 0) return;
  dst[0] = '\0';
  if (!src) return;
  size_t out = 0;
  int parenDepth = 0;
  int bracketDepth = 0;
  for (size_t i = 0; src[i] != '\0' && out + 1 < dstLen;) {
    const unsigned char c = static_cast<unsigned char>(src[i]);
    if (c == '(' || c == '[') {
      if (c == '(') ++parenDepth;
      if (c == '[') ++bracketDepth;
      ++i;
      continue;
    }
    if (c == ')' && parenDepth > 0) {
      --parenDepth;
      ++i;
      continue;
    }
    if (c == ']' && bracketDepth > 0) {
      --bracketDepth;
      ++i;
      continue;
    }
    if (c == 0xEF && static_cast<unsigned char>(src[i + 1]) == 0xBC &&
        (static_cast<unsigned char>(src[i + 2]) == 0x88 || static_cast<unsigned char>(src[i + 2]) == 0x89)) {
      if (static_cast<unsigned char>(src[i + 2]) == 0x88) {
        ++parenDepth;
      } else if (parenDepth > 0) {
        --parenDepth;
      }
      i += 3;
      continue;
    }
    if (c == 0xE3 && static_cast<unsigned char>(src[i + 1]) == 0x80 &&
        (static_cast<unsigned char>(src[i + 2]) == 0x90 || static_cast<unsigned char>(src[i + 2]) == 0x91)) {
      if (static_cast<unsigned char>(src[i + 2]) == 0x90) {
        ++bracketDepth;
      } else if (bracketDepth > 0) {
        --bracketDepth;
      }
      i += 3;
      continue;
    }
    if (parenDepth == 0 && bracketDepth == 0) {
      if (c == ' ' && (out == 0 || dst[out - 1] == ' ')) {
        ++i;
        continue;
      }
      dst[out++] = src[i];
    }
    ++i;
  }
  while (out > 0 && dst[out - 1] == ' ') --out;
  dst[out] = '\0';
}

inline int drawBookTitleAndAuthor(const GfxRenderer& renderer, const int x, const int y, const int maxW,
                                  const RecentBook& book, const char* subtitleOverride = nullptr,
                                  const int maxTitleLines = 2, const int titleToAuthorGap = 6,
                                  const bool black = true, const bool centered = false) {
  const char* title = book.title.empty() ? book.path.c_str() : book.title.c_str();
  const int titleFont = renderer.filenameFontId(PLAYPEN_12_FONT_ID);
  auto titleLines = renderer.wrappedText(titleFont, title, maxW, maxTitleLines, EpdFontFamily::BOLD);
  const int titleLineH = renderer.getLineHeight(titleFont);
  int curY = y;
  for (const auto& line : titleLines) {
    const int lw = centered ? renderer.getTextWidth(titleFont, line.c_str(), EpdFontFamily::BOLD) : 0;
    const int drawX = centered ? x + std::max(0, (maxW - lw) / 2) : x;
    renderer.drawText(titleFont, drawX, curY, line.c_str(), black, EpdFontFamily::BOLD);
    curY += titleLineH;
  }

  const char* subtitle =
      (subtitleOverride != nullptr && subtitleOverride[0] != '\0') ? subtitleOverride : book.author.c_str();
  if (subtitle != nullptr && subtitle[0] != '\0') {
    const int subFont = renderer.filenameFontId(PLAYPEN_10_FONT_ID);
    char cleanSub[192];
    const char* candidate = subtitle;
    if (renderer.getTextWidth(subFont, subtitle, EpdFontFamily::REGULAR) > maxW) {
      stripParentheticals(subtitle, cleanSub, sizeof(cleanSub));
      if (cleanSub[0] != '\0') {
        candidate = cleanSub;
      }
    }
    const std::string line = renderer.truncatedText(subFont, candidate, maxW, EpdFontFamily::REGULAR);
    const int subtitleY = curY + titleToAuthorGap;
    const bool hasCjk = containsCjk(line.c_str());
    const int lw = centered ? renderer.getTextWidth(subFont, line.c_str(), EpdFontFamily::REGULAR) : 0;
    const int drawX = centered ? x + std::max(0, (maxW - lw) / 2) : x;
    renderer.drawText(subFont, drawX, subtitleY, line.c_str(), black, EpdFontFamily::REGULAR);
    if (hasCjk) {
      renderer.drawText(subFont, drawX + 1, subtitleY, line.c_str(), black, EpdFontFamily::REGULAR);
    }
    curY = subtitleY + renderer.getLineHeight(subFont);
  }
  return curY;
}

inline Rect fittedBitmapRect(const Bitmap& bitmap, const Rect& target) {
  if (bitmap.getWidth() <= 0 || bitmap.getHeight() <= 0 || target.width <= 0 || target.height <= 0) {
    return target;
  }
  const float widthScale = static_cast<float>(target.width) / static_cast<float>(bitmap.getWidth());
  const float heightScale = static_cast<float>(target.height) / static_cast<float>(bitmap.getHeight());
  const float scale = std::min(1.0f, std::min(widthScale, heightScale));
  const int drawnW = std::min(target.width, std::max(1, static_cast<int>(std::ceil(bitmap.getWidth() * scale))));
  const int drawnH = std::min(target.height, std::max(1, static_cast<int>(std::ceil(bitmap.getHeight() * scale))));
  return Rect{target.x + (target.width - drawnW) / 2, target.y + (target.height - drawnH) / 2, drawnW, drawnH};
}

inline std::string coverPathForSize(const RecentBook& book, const int width, const int height,
                                    const bool allowAdaptive = true) {
  if (book.coverBmpPath.empty()) return {};
  if (allowAdaptive && FsHelpers::hasEpubExtension(book.path)) {
    const std::string adaptivePath = Epub(book.path, "/.crosspoint").getAdaptiveThumbBmpPath(width, height);
    if (Storage.exists(adaptivePath.c_str())) {
      return adaptivePath;
    }
  }
  return UITheme::getCoverThumbPath(book.coverBmpPath, width, height);
}

inline bool drawCoverWithSketchBorder(const GfxRenderer& renderer, const Rect& coverRect, const RecentBook& book,
                                      const int cornerRadius, const Color backgroundColor,
                                      const bool allowAdaptive = true, const uint8_t seed = 13) {
  const std::string coverBmpPath = coverPathForSize(book, coverRect.width, coverRect.height, allowAdaptive);
  const bool exists = !coverBmpPath.empty() && Storage.exists(coverBmpPath.c_str());
  const unsigned freeHeap =
#ifdef ESP_PLATFORM
      static_cast<unsigned>(ESP.getFreeHeap());
#else
      0U;
#endif
  if (!exists) {
    LOG_INF("COVER", "Cover missing: path='%s' req=%dx%d freeHeap=%u", coverBmpPath.c_str(), coverRect.width,
            coverRect.height, freeHeap);
    return false;
  }

  FsFile file;
  if (!Storage.openFileForRead("HOME", coverBmpPath, file)) {
    LOG_INF("COVER", "Cover open failed: path='%s' req=%dx%d freeHeap=%u", coverBmpPath.c_str(), coverRect.width,
            coverRect.height, freeHeap);
    return false;
  }

  Bitmap bitmap(file);
  const bool parsed = (bitmap.parseHeaders() == BmpReaderError::Ok);
  if (parsed) {
    const Rect bitmapRect = fittedBitmapRect(bitmap, coverRect);
    renderer.fillRoundedRect(coverRect.x, coverRect.y, coverRect.width, coverRect.height, cornerRadius,
                             backgroundColor);
    renderer.fillRoundedRect(bitmapRect.x, bitmapRect.y, bitmapRect.width, bitmapRect.height, cornerRadius,
                             Color::White);
    renderer.drawBitmap(bitmap, bitmapRect.x, bitmapRect.y, bitmapRect.width, bitmapRect.height);
    renderer.maskRoundedRectOutsideCorners(bitmapRect.x, bitmapRect.y, bitmapRect.width, bitmapRect.height,
                                           cornerRadius, backgroundColor);
    SketchDraw::drawSketchRoundedRect(renderer, bitmapRect.x, bitmapRect.y, bitmapRect.width, bitmapRect.height,
                                      cornerRadius, 2, true, seed);
  } else {
    LOG_INF("COVER", "Cover parse failed: path='%s' req=%dx%d freeHeap=%u", coverBmpPath.c_str(), coverRect.width,
            coverRect.height, freeHeap);
  }
  file.close();
  if (!parsed) {
    Storage.remove(coverBmpPath.c_str());
  }
  return parsed;
}

}  // namespace ThemeHomeHelpers
