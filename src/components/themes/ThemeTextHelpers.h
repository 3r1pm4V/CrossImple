#pragma once

#include <Utf8.h>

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

}  // namespace ThemeTextHelpers
