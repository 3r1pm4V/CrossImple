// Standalone host test for the Telex composer in KeyboardLayoutSet.h.
//
// clang++ -std=c++17 -Wall -Wextra -Werror \
//   -I test/telex_keyboard/stubs -I src/activities/util \
//   test/telex_keyboard/TelexKeyboardTest.cpp -o telex_keyboard_test

#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <string>
#include <vector>

#include "KeyboardLayoutSet.h"

namespace {

int failures = 0;

std::string encode(const std::vector<uint32_t>& cps) {
  std::string out;
  for (const uint32_t cp : cps) {
    if (cp < 0x80) {
      out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800) {
      out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
      out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
      out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
      out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
      out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
      out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
  }
  return out;
}

std::string hexOf(const std::string& text) {
  std::string out;
  char buf[8];
  for (const unsigned char ch : text) {
    snprintf(buf, sizeof(buf), "%02X ", ch);
    out += buf;
  }
  return out;
}

void expectText(const char* name, const std::string& actual, const std::vector<uint32_t>& expected) {
  const std::string want = encode(expected);
  if (actual == want) {
    printf("ok   %s\n", name);
    return;
  }
  ++failures;
  printf("FAIL %s\n  got  %s\n  want %s\n", name, hexOf(actual).c_str(), hexOf(want).c_str());
}

void expectTrue(const char* name, const bool value) {
  if (value) {
    printf("ok   %s\n", name);
    return;
  }
  ++failures;
  printf("FAIL %s\n", name);
}

struct Key {
  char ch;
  bool upper;
};

// Mirrors KeyboardEntryActivity: compose when the composer accepts the key,
// otherwise insert the plain ASCII letter.
std::string typeKeys(const std::initializer_list<Key>& keys, const size_t maxLength = 0) {
  std::string text;
  size_t cursor = 0;
  for (const Key& key : keys) {
    if (!keyboard_layouts::telex::applyLetter(text, cursor, key.ch, key.upper, maxLength)) {
      text.insert(cursor, 1, key.ch);
      ++cursor;
    }
  }
  return text;
}

void check(const char* name, const std::initializer_list<Key>& keys, const std::vector<uint32_t>& expected) {
  expectText(name, typeKeys(keys), expected);
}

}  // namespace

int main() {
  // Shape keys.
  check("aa -> a-circumflex", {{'a', false}, {'a', false}}, {0x00E2});
  check("aaa -> aa", {{'a', false}, {'a', false}, {'a', false}}, {0x61, 0x61});
  check("aw -> a-breve", {{'a', false}, {'w', false}}, {0x0103});
  check("ee -> e-circumflex", {{'e', false}, {'e', false}}, {0x00EA});
  check("oo -> o-circumflex", {{'o', false}, {'o', false}}, {0x00F4});
  check("ow -> o-horn", {{'o', false}, {'w', false}}, {0x01A1});
  check("uw -> u-horn", {{'u', false}, {'w', false}}, {0x01B0});
  check("dd -> d-bar", {{'d', false}, {'d', false}}, {0x0111});
  check("DD -> D-bar", {{'D', true}, {'D', true}}, {0x0110});
  check("ddd -> dd", {{'d', false}, {'d', false}, {'d', false}}, {0x64, 0x64});
  check("uow -> uo-horn", {{'u', false}, {'o', false}, {'w', false}}, {0x01B0, 0x01A1});
  check("uows -> uo-horn-acute", {{'u', false}, {'o', false}, {'w', false}, {'s', false}}, {0x01B0, 0x1EDB});

  // Tone keys.
  check("as -> a-acute", {{'a', false}, {'s', false}}, {0x00E1});
  check("af -> a-grave", {{'a', false}, {'f', false}}, {0x00E0});
  check("ar -> a-hook", {{'a', false}, {'r', false}}, {0x1EA3});
  check("ax -> a-tilde", {{'a', false}, {'x', false}}, {0x00E3});
  check("aj -> a-dot", {{'a', false}, {'j', false}}, {0x1EA1});
  check("az -> az (z without a tone is literal)", {{'a', false}, {'z', false}}, {0x61, 0x7A});
  check("asz -> a (z removes the tone)", {{'a', false}, {'s', false}, {'z', false}}, {0x61});
  check("ass -> as (second tone key reverts)", {{'a', false}, {'s', false}, {'s', false}}, {0x61, 0x73});
  check("A + s -> A-acute", {{'A', true}, {'s', false}}, {0x00C1});

  // Tone placement.
  check("hoas -> hoa-acute on o", {{'h', false}, {'o', false}, {'a', false}, {'s', false}},
        {0x68, 0x00F3, 0x61});
  check("hoans -> hoan-acute on a", {{'h', false}, {'o', false}, {'a', false}, {'n', false}, {'s', false}},
        {0x68, 0x6F, 0xE1, 0x6E});
  check("quas -> qua-acute on a", {{'q', false}, {'u', false}, {'a', false}, {'s', false}}, {0x71, 0x75, 0xE1});
  check("gias -> gia-acute on a", {{'g', false}, {'i', false}, {'a', false}, {'s', false}}, {0x67, 0x69, 0xE1});
  check("duwong -> duong with horns", {{'d', false}, {'u', false}, {'w', false}, {'o', false}, {'n', false}, {'g', false}},
        {0x64, 0x01B0, 0x01A1, 0x6E, 0x67});

  // Words and boundaries.
  check("as b -> acute word then b", {{'a', false}, {'s', false}, {' ', false}, {'b', false}},
        {0xE1, 0x20, 0x62});
  check("hi aw -> hi a-breve", {{'h', false}, {'i', false}, {' ', false}, {'a', false}, {'w', false}},
        {0x68, 0x69, 0x20, 0x0103});

  // Cursor in the middle: only the word ending at the cursor changes.
  {
    std::string text = "ab";
    size_t cursor = 1;
    const bool applied = keyboard_layouts::telex::applyLetter(text, cursor, 'a', false, 0);
    expectTrue("cursor: key consumed", applied);
    expectText("cursor: word before cursor composed, suffix kept", text, {0x00E2, 'b'});
    expectTrue("cursor: moved to end of composed word", cursor == 2);
  }

  // Length limit: refuse the composition instead of truncating.
  {
    std::string text = "a";
    size_t cursor = 1;
    const bool applied = keyboard_layouts::telex::applyLetter(text, cursor, 'a', false, 1);
    expectTrue("maxLength: rejected", !applied);
    expectText("maxLength: text unchanged", text, {'a'});
  }

  if (failures != 0) {
    printf("\n%d test(s) FAILED\n", failures);
    return 1;
  }
  printf("\nall tests passed\n");
  return 0;
}
