#pragma once

#include <Utf8.h>

#include <cstddef>

namespace ThemeTextHelpers {

/** True when the UTF-8 string holds a CJK or fullwidth codepoint. */
inline bool containsCjk(const char* text) {
  if (text == nullptr) return false;
  const auto* p = reinterpret_cast<const unsigned char*>(text);
  while (const uint32_t cp = utf8NextCodepoint(&p)) {
    if ((cp >= 0x2E80 && cp <= 0x9FFF) || (cp >= 0xF900 && cp <= 0xFAFF) ||
        (cp >= 0xFF00 && cp <= 0xFFEF) || (cp >= 0x20000 && cp <= 0x3FFFF)) {
      return true;
    }
  }
  return false;
}

/**
 * Strip ASCII and full-width CJK parenthetical/bracketed segments and collapse
 * repeated spaces while never splitting a multi-byte UTF-8 sequence at `dstLen - 1`.
 */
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
    if (c == 0xEF && src[i + 1] != '\0' && src[i + 2] != '\0' &&
        static_cast<unsigned char>(src[i + 1]) == 0xBC &&
        (static_cast<unsigned char>(src[i + 2]) == 0x88 || static_cast<unsigned char>(src[i + 2]) == 0x89)) {
      if (static_cast<unsigned char>(src[i + 2]) == 0x88) {
        ++parenDepth;
      } else if (parenDepth > 0) {
        --parenDepth;
      }
      i += 3;
      continue;
    }
    if (c == 0xE3 && src[i + 1] != '\0' && src[i + 2] != '\0' &&
        static_cast<unsigned char>(src[i + 1]) == 0x80 &&
        (static_cast<unsigned char>(src[i + 2]) == 0x90 || static_cast<unsigned char>(src[i + 2]) == 0x91)) {
      if (static_cast<unsigned char>(src[i + 2]) == 0x90) {
        ++bracketDepth;
      } else if (bracketDepth > 0) {
        --bracketDepth;
      }
      i += 3;
      continue;
    }

    size_t charLen = 1;
    if ((c & 0xE0) == 0xC0) {
      charLen = 2;
    } else if ((c & 0xF0) == 0xE0) {
      charLen = 3;
    } else if ((c & 0xF8) == 0xF0) {
      charLen = 4;
    }
    for (size_t k = 1; k < charLen; ++k) {
      if (src[i + k] == '\0') {
        charLen = k;
        break;
      }
    }

    if (parenDepth == 0 && bracketDepth == 0) {
      if (c == ' ' && (out == 0 || dst[out - 1] == ' ')) {
        ++i;
        continue;
      }
      if (out + charLen >= dstLen) {
        break;
      }
      for (size_t k = 0; k < charLen; ++k) {
        dst[out++] = src[i + k];
      }
    }
    i += charLen;
  }
  while (out > 0 && dst[out - 1] == ' ') --out;
  dst[out] = '\0';
}

}  // namespace ThemeTextHelpers
