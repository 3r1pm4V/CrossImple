#pragma once

#include <FreeInkUI.h>
#include <I18n.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

namespace keyboard_layouts {

struct LayoutInfo {
  freeink::ui::KeyboardLayoutId id;
  Language language;
};

// Table position is the persisted bit assignment. Keep existing rows in place
// and append new layouts so SDK enum changes cannot reinterpret saved masks.
inline constexpr LayoutInfo ALL[] = {
    {freeink::ui::KeyboardLayoutId::QwertyEn, Language::EN},
    {freeink::ui::KeyboardLayoutId::AzertyFr, Language::FR},
    {freeink::ui::KeyboardLayoutId::QwertzDe, Language::DE},
    {freeink::ui::KeyboardLayoutId::SpanishEs, Language::ES},
    {freeink::ui::KeyboardLayoutId::CyrillicRu, Language::RU},
    {freeink::ui::KeyboardLayoutId::CyrillicUk, Language::UK},
    {freeink::ui::KeyboardLayoutId::CyrillicBe, Language::BE},
    {freeink::ui::KeyboardLayoutId::CyrillicKk, Language::KK},
    {freeink::ui::KeyboardLayoutId::HebrewIl, Language::HE},
    {freeink::ui::KeyboardLayoutId::ArabicAr, Language::AR},
};
inline constexpr uint8_t COUNT = sizeof(ALL) / sizeof(ALL[0]);
static_assert(COUNT <= 16, "keyboard layout mask is uint16_t");

inline constexpr uint16_t bitAt(const uint8_t i) { return static_cast<uint16_t>(1u << i); }
// Symbol layers have no Latin letters, so credentials and URLs require at
// least one of these layouts to remain enabled.
inline constexpr uint16_t LATIN_BITS = bitAt(0) | bitAt(1) | bitAt(2) | bitAt(3);

uint16_t enabled();
freeink::ui::KeyboardLayoutId startingLayout();
freeink::ui::KeyboardLayoutId next(freeink::ui::KeyboardLayoutId current);
// Telex needs Latin letters; the non-Latin tables have no Vietnamese forms.
bool supportsTelex(freeink::ui::KeyboardLayoutId id);
// Vietnamese is the only built-in UI language that uses Telex by default.
bool prefersTelex();

// Vietnamese Telex composition, ported from dpReader's ui_keyboard.c.
//
// Pure text transform so the same code runs on the device and in the host test
// (test/telex_keyboard): the caller owns the text buffer and the cursor byte
// offset, and there is no dependency on the renderer or on global state.
namespace telex {

enum Shape : uint8_t { ShapeNone = 0, ShapeCircumflex = 1, ShapeBreve = 2, ShapeHorn = 3, ShapeBar = 4 };
enum Tone : uint8_t { ToneNone = 0, ToneAcute = 1, ToneGrave = 2, ToneHook = 3, ToneTilde = 4, ToneDot = 5 };

struct Row {
  char base;
  uint8_t shape;
  uint32_t lower[6];
  uint32_t upper[6];
};

inline constexpr Row kTable[] = {
    {'a', ShapeNone, {'a', 0x00E1, 0x00E0, 0x1EA3, 0x00E3, 0x1EA1}, {'A', 0x00C1, 0x00C0, 0x1EA2, 0x00C3, 0x1EA0}},
    {'a', ShapeCircumflex, {0x00E2, 0x1EA5, 0x1EA7, 0x1EA9, 0x1EAB, 0x1EAD}, {0x00C2, 0x1EA4, 0x1EA6, 0x1EA8, 0x1EAA, 0x1EAC}},
    {'a', ShapeBreve, {0x0103, 0x1EAF, 0x1EB1, 0x1EB3, 0x1EB5, 0x1EB7}, {0x0102, 0x1EAE, 0x1EB0, 0x1EB2, 0x1EB4, 0x1EB6}},
    {'e', ShapeNone, {'e', 0x00E9, 0x00E8, 0x1EBB, 0x1EBD, 0x1EB9}, {'E', 0x00C9, 0x00C8, 0x1EBA, 0x1EBC, 0x1EB8}},
    {'e', ShapeCircumflex, {0x00EA, 0x1EBF, 0x1EC1, 0x1EC3, 0x1EC5, 0x1EC7}, {0x00CA, 0x1EBE, 0x1EC0, 0x1EC2, 0x1EC4, 0x1EC6}},
    {'i', ShapeNone, {'i', 0x00ED, 0x00EC, 0x1EC9, 0x0129, 0x1ECB}, {'I', 0x00CD, 0x00CC, 0x1EC8, 0x0128, 0x1ECA}},
    {'o', ShapeNone, {'o', 0x00F3, 0x00F2, 0x1ECF, 0x00F5, 0x1ECD}, {'O', 0x00D3, 0x00D2, 0x1ECE, 0x00D5, 0x1ECC}},
    {'o', ShapeCircumflex, {0x00F4, 0x1ED1, 0x1ED3, 0x1ED5, 0x1ED7, 0x1ED9}, {0x00D4, 0x1ED0, 0x1ED2, 0x1ED4, 0x1ED6, 0x1ED8}},
    {'o', ShapeHorn, {0x01A1, 0x1EDB, 0x1EDD, 0x1EDF, 0x1EE1, 0x1EE3}, {0x01A0, 0x1EDA, 0x1EDC, 0x1EDE, 0x1EE0, 0x1EE2}},
    {'u', ShapeNone, {'u', 0x00FA, 0x00F9, 0x1EE7, 0x0169, 0x1EE5}, {'U', 0x00DA, 0x00D9, 0x1EE6, 0x0168, 0x1EE4}},
    {'u', ShapeHorn, {0x01B0, 0x1EE9, 0x1EEB, 0x1EED, 0x1EEF, 0x1EF1}, {0x01AF, 0x1EE8, 0x1EEA, 0x1EEC, 0x1EEE, 0x1EF0}},
    {'y', ShapeNone, {'y', 0x00FD, 0x1EF3, 0x1EF7, 0x1EF9, 0x1EF5}, {'Y', 0x00DD, 0x1EF2, 0x1EF6, 0x1EF8, 0x1EF4}},
};

inline bool decompose(const uint32_t cp, char* base, uint8_t* shape, uint8_t* tone, bool* upper) {
  if (cp == 'd' || cp == 'D') {
    *base = 'd';
    *shape = ShapeNone;
    *tone = ToneNone;
    *upper = cp == 'D';
    return true;
  }
  if (cp == 0x0111 || cp == 0x0110) {
    *base = 'd';
    *shape = ShapeBar;
    *tone = ToneNone;
    *upper = cp == 0x0110;
    return true;
  }
  for (const Row& row : kTable) {
    for (uint8_t t = 0; t < 6; ++t) {
      if (row.lower[t] == cp) {
        *base = row.base;
        *shape = row.shape;
        *tone = t;
        *upper = false;
        return true;
      }
      if (row.upper[t] == cp) {
        *base = row.base;
        *shape = row.shape;
        *tone = t;
        *upper = true;
        return true;
      }
    }
  }
  if (cp >= 'a' && cp <= 'z') {
    *base = static_cast<char>(cp);
    *shape = ShapeNone;
    *tone = ToneNone;
    *upper = false;
    return true;
  }
  if (cp >= 'A' && cp <= 'Z') {
    *base = static_cast<char>(cp + 32);
    *shape = ShapeNone;
    *tone = ToneNone;
    *upper = true;
    return true;
  }
  return false;
}

inline uint32_t composeCodepoint(const char base, const uint8_t shape, const uint8_t tone, const bool upper) {
  if (base == 'd') {
    if (shape == ShapeBar) return upper ? 0x0110u : 0x0111u;
    return upper ? static_cast<uint32_t>('D') : static_cast<uint32_t>('d');
  }
  for (const Row& row : kTable) {
    if (row.base == base && row.shape == shape) {
      return upper ? row.upper[tone] : row.lower[tone];
    }
  }
  return static_cast<uint32_t>(upper ? (base - 32) : base);
}

inline bool isVowelBase(const char base) {
  return base == 'a' || base == 'e' || base == 'i' || base == 'o' || base == 'u' || base == 'y';
}

inline size_t utf8DecodeOne(const char* s, const size_t maxLen, uint32_t* cp) {
  const auto* p = reinterpret_cast<const unsigned char*>(s);
  if (maxLen == 0) return 0;
  if (p[0] < 0x80) {
    *cp = p[0];
    return 1;
  }
  if ((p[0] & 0xE0) == 0xC0 && maxLen >= 2 && (p[1] & 0xC0) == 0x80) {
    *cp = (static_cast<uint32_t>(p[0] & 0x1F) << 6) | (p[1] & 0x3F);
    return 2;
  }
  if ((p[0] & 0xF0) == 0xE0 && maxLen >= 3 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80) {
    *cp = (static_cast<uint32_t>(p[0] & 0x0F) << 12) | (static_cast<uint32_t>(p[1] & 0x3F) << 6) | (p[2] & 0x3F);
    return 3;
  }
  if ((p[0] & 0xF8) == 0xF0 && maxLen >= 4 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80 &&
      (p[3] & 0xC0) == 0x80) {
    *cp = (static_cast<uint32_t>(p[0] & 0x07) << 18) | (static_cast<uint32_t>(p[1] & 0x3F) << 12) |
          (static_cast<uint32_t>(p[2] & 0x3F) << 6) | (p[3] & 0x3F);
    return 4;
  }
  *cp = p[0];
  return 1;
}

inline size_t utf8EncodeOne(const uint32_t cp, char* out) {
  if (cp < 0x80) {
    out[0] = static_cast<char>(cp);
    return 1;
  }
  if (cp < 0x800) {
    out[0] = static_cast<char>(0xC0 | (cp >> 6));
    out[1] = static_cast<char>(0x80 | (cp & 0x3F));
    return 2;
  }
  if (cp < 0x10000) {
    out[0] = static_cast<char>(0xE0 | (cp >> 12));
    out[1] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
    out[2] = static_cast<char>(0x80 | (cp & 0x3F));
    return 3;
  }
  out[0] = static_cast<char>(0xF0 | (cp >> 18));
  out[1] = static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
  out[2] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
  out[3] = static_cast<char>(0x80 | (cp & 0x3F));
  return 4;
}

inline int findToneTarget(const uint32_t* cps, const size_t n) {
  size_t vIdx[16] = {0};
  char vBase[16] = {0};
  uint8_t vShape[16] = {0};
  size_t vc = 0;
  for (size_t i = 0; i < n; ++i) {
    char b = 0;
    uint8_t sh = 0, tn = 0;
    bool up = false;
    if (!decompose(cps[i], &b, &sh, &tn, &up)) continue;
    if (isVowelBase(b)) {
      vIdx[vc] = i;
      vBase[vc] = b;
      vShape[vc] = sh;
      vc++;
    }
  }
  if (vc == 0) return -1;
  // Strip 'u' in 'qu' and 'i' in 'gi' when followed by another vowel.
  size_t start = 0;
  if (vc >= 2) {
    char b0 = 0;
    uint8_t s0 = 0, t0 = 0;
    bool u0 = false;
    if (vIdx[0] >= 1 && decompose(cps[vIdx[0] - 1], &b0, &s0, &t0, &u0)) {
      if ((b0 == 'q' && vBase[0] == 'u') || (b0 == 'g' && vBase[0] == 'i')) start = 1;
    }
  }
  const size_t rem = vc - start;
  if (rem == 1) return static_cast<int>(vIdx[start]);
  // Prefer shaped vowel (â, ê, ô, ă, ơ, ư); for 'ươ' pick 'ơ'.
  int shaped = -1;
  for (size_t k = start; k < vc; ++k) {
    if (vShape[k] != ShapeNone) shaped = static_cast<int>(vIdx[k]);
  }
  if (shaped >= 0) return shaped;
  if (rem >= 3) return static_cast<int>(vIdx[start + 1]);
  // Two unshaped vowels: with a trailing consonant after the 2nd vowel the
  // tone sits on the 2nd, otherwise on the 1st.
  const bool hasCoda = (vIdx[vc - 1] + 1 < n);
  return static_cast<int>(hasCoda ? vIdx[start + 1] : vIdx[start]);
}

inline uint8_t toneForKey(const char lower) {
  switch (lower) {
    case 's':
      return ToneAcute;
    case 'f':
      return ToneGrave;
    case 'r':
      return ToneHook;
    case 'x':
      return ToneTilde;
    case 'j':
      return ToneDot;
    default:
      return ToneNone;
  }
}

inline void clearTones(uint32_t* cps, const size_t n, uint8_t* oldToneOut = nullptr) {
  uint8_t found = ToneNone;
  for (size_t i = 0; i < n; ++i) {
    char b = 0;
    uint8_t sh = 0, tn = 0;
    bool up = false;
    if (decompose(cps[i], &b, &sh, &tn, &up) && tn != ToneNone) {
      if (found == ToneNone) found = tn;
      cps[i] = composeCodepoint(b, sh, ToneNone, up);
    }
  }
  if (oldToneOut) *oldToneOut = found;
}

inline void applyToneAt(uint32_t* cps, const int idx, const uint8_t tone) {
  if (idx < 0 || tone == ToneNone) return;
  char b = 0;
  uint8_t sh = 0, tn = 0;
  bool up = false;
  if (decompose(cps[idx], &b, &sh, &tn, &up)) cps[idx] = composeCodepoint(b, sh, tone, up);
}

// Applies one Telex letter key to the Latin word ending at `cursor` and
// rewrites that word in `text`. Returns true when the key was consumed;
// false means the caller should insert the letter literally (the word buffer
// is full or the text limit would be exceeded).
inline bool applyLetter(std::string& text, size_t& cursor, const char letter, const bool upper, const size_t maxLength) {
  const char lower = (letter >= 'A' && letter <= 'Z') ? static_cast<char>(letter + 32) : letter;
  if (cursor > text.size()) cursor = text.size();

  // Start of the current Latin/Vietnamese word ending at the cursor.
  size_t wordStart = cursor;
  while (wordStart > 0) {
    size_t prev = wordStart - 1;
    while (prev > 0 && (static_cast<unsigned char>(text[prev]) & 0xC0) == 0x80) --prev;
    uint32_t cp = 0;
    utf8DecodeOne(text.data() + prev, wordStart - prev, &cp);
    char b = 0;
    uint8_t sh = 0, tn = 0;
    bool up = false;
    if (!decompose(cp, &b, &sh, &tn, &up)) break;
    wordStart = prev;
  }

  uint32_t cps[16] = {0};
  size_t n = 0;
  size_t pos = wordStart;
  while (pos < cursor && n < 15) {
    uint32_t cp = 0;
    const size_t adv = utf8DecodeOne(text.data() + pos, cursor - pos, &cp);
    if (adv == 0) break;
    cps[n++] = cp;
    pos += adv;
  }
  if (pos < cursor) return false;

  bool handled = false;
  uint8_t currentTone = ToneNone;
  for (size_t i = 0; i < n; ++i) {
    char b = 0;
    uint8_t sh = 0, tn = 0;
    bool up = false;
    if (decompose(cps[i], &b, &sh, &tn, &up) && tn != ToneNone) {
      currentTone = tn;
      break;
    }
  }

  if (lower == 'd' && n >= 1) {
    char b0 = 0;
    uint8_t s0 = 0, t0 = 0;
    bool u0 = false;
    if (decompose(cps[0], &b0, &s0, &t0, &u0) && b0 == 'd') {
      if (s0 == ShapeNone) {
        cps[0] = composeCodepoint('d', ShapeBar, ToneNone, u0);
        handled = true;
      } else if (s0 == ShapeBar && n == 1) {
        cps[0] = composeCodepoint('d', ShapeNone, ToneNone, u0);
        cps[n++] = static_cast<uint32_t>(upper ? 'D' : 'd');
        handled = true;
      }
    }
  } else if ((lower == 'a' || lower == 'e' || lower == 'o') && n >= 1) {
    for (size_t i = n; i > 0; --i) {
      char b = 0;
      uint8_t sh = 0, tn = 0;
      bool up = false;
      if (decompose(cps[i - 1], &b, &sh, &tn, &up) && b == lower) {
        if (sh == ShapeNone) {
          cps[i - 1] = composeCodepoint(b, ShapeCircumflex, tn, up);
          handled = true;
        } else if (sh == ShapeCircumflex) {
          cps[i - 1] = composeCodepoint(b, ShapeNone, tn, up);
          cps[n++] = static_cast<uint32_t>(upper ? (lower - 32) : lower);
          handled = true;
        }
        break;
      }
    }
  } else if (lower == 'w') {
    // 'uo' / 'ươ' pair first.
    for (size_t i = n; i >= 2; --i) {
      char b1 = 0, b2 = 0;
      uint8_t s1 = 0, t1 = 0, s2 = 0, t2 = 0;
      bool u1 = false, u2 = false;
      if (decompose(cps[i - 2], &b1, &s1, &t1, &u1) && decompose(cps[i - 1], &b2, &s2, &t2, &u2) && b1 == 'u' &&
          b2 == 'o') {
        if (s1 == ShapeHorn && s2 == ShapeHorn) {
          cps[i - 2] = composeCodepoint('u', ShapeNone, t1, u1);
          cps[i - 1] = composeCodepoint('o', ShapeNone, t2, u2);
          cps[n++] = static_cast<uint32_t>(upper ? 'W' : 'w');
        } else {
          cps[i - 2] = composeCodepoint('u', ShapeHorn, t1, u1);
          cps[i - 1] = composeCodepoint('o', ShapeHorn, t2, u2);
        }
        handled = true;
        break;
      }
    }
    if (!handled) {
      for (size_t i = n; i > 0; --i) {
        char b = 0;
        uint8_t sh = 0, tn = 0;
        bool up = false;
        if (decompose(cps[i - 1], &b, &sh, &tn, &up) && (b == 'a' || b == 'o' || b == 'u')) {
          const uint8_t targetShape = (b == 'a') ? ShapeBreve : ShapeHorn;
          if (sh == ShapeNone) {
            cps[i - 1] = composeCodepoint(b, targetShape, tn, up);
            handled = true;
          } else if (sh == targetShape) {
            cps[i - 1] = composeCodepoint(b, ShapeNone, tn, up);
            cps[n++] = static_cast<uint32_t>(upper ? 'W' : 'w');
            handled = true;
          }
          break;
        }
      }
    }
    if (!handled) {
      cps[n++] = composeCodepoint('u', ShapeHorn, ToneNone, upper);
      handled = true;
    }
  } else if (lower == 's' || lower == 'f' || lower == 'r' || lower == 'x' || lower == 'j' || lower == 'z') {
    if (findToneTarget(cps, n) >= 0) {
      const uint8_t targetTone = toneForKey(lower);
      if (lower == 'z') {
        if (currentTone != ToneNone) {
          clearTones(cps, n, nullptr);
          currentTone = ToneNone;
          handled = true;
        }
      } else if (currentTone == targetTone) {
        clearTones(cps, n, nullptr);
        currentTone = ToneNone;
        cps[n++] = static_cast<uint32_t>(upper ? (lower - 32) : lower);
        handled = true;
      } else {
        clearTones(cps, n, nullptr);
        currentTone = targetTone;
        handled = true;
      }
    }
  }

  if (!handled) {
    cps[n++] = static_cast<uint32_t>(upper ? (lower - 32) : lower);
    // Auto-upgrade 'ưo' + consonant (e.g. d-u-w-o-n-g -> đương).
    if (!isVowelBase(lower) && n >= 3) {
      for (size_t i = 0; i + 2 < n; ++i) {
        char b1 = 0, b2 = 0;
        uint8_t s1 = 0, t1 = 0, s2 = 0, t2 = 0;
        bool u1 = false, u2 = false;
        if (decompose(cps[i], &b1, &s1, &t1, &u1) && decompose(cps[i + 1], &b2, &s2, &t2, &u2) && b1 == 'u' &&
            s1 == ShapeHorn && b2 == 'o' && s2 == ShapeNone) {
          cps[i + 1] = composeCodepoint('o', ShapeHorn, t2, u2);
        }
      }
    }
  }

  if (currentTone != ToneNone) {
    clearTones(cps, n, nullptr);
    applyToneAt(cps, findToneTarget(cps, n), currentTone);
  }

  char out[80];
  size_t outLen = 0;
  for (size_t i = 0; i < n && outLen + 4 < sizeof(out); ++i) outLen += utf8EncodeOne(cps[i], out + outLen);

  const size_t oldWordLen = cursor - wordStart;
  if (maxLength != 0 && text.size() - oldWordLen + outLen > maxLength) return false;
  text.replace(wordStart, oldWordLen, out, outLen);
  cursor = wordStart + outLen;
  return true;
}

}  // namespace telex

}  // namespace keyboard_layouts
