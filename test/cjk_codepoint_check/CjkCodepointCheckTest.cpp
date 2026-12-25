#include <gtest/gtest.h>

#include "components/themes/ThemeTextHelpers.h"

TEST(CjkCodepointCheck, NullAndEmptyReturnFalse) {
  EXPECT_FALSE(ThemeTextHelpers::containsCjk(nullptr));
  EXPECT_FALSE(ThemeTextHelpers::containsCjk(""));
}

TEST(CjkCodepointCheck, VietnameseAndPunctuationWithE2BytesReturnFalse) {
  // Ellipsis U+2026 (E2 80 A6) and em-dash U+2014 (E2 80 94) start with 0xE2.
  EXPECT_FALSE(ThemeTextHelpers::containsCjk("T\xC3\xA2n Xuy\xC3\xAAn\xE2\x80\xA6"));
  EXPECT_FALSE(ThemeTextHelpers::containsCjk("A \xE2\x80\x94 B"));
  EXPECT_FALSE(ThemeTextHelpers::containsCjk("\xE2\x80\x9CQuoted\xE2\x80\x9D"));
}

TEST(CjkCodepointCheck, CjkAndFullwidthCodepointsReturnTrue) {
  EXPECT_TRUE(ThemeTextHelpers::containsCjk("\xE6\x96\xB0\xE5\xB7\x9D\xE5\xB8\x86\xE7\xAB\x8B"));  // 新川帆立
  EXPECT_TRUE(ThemeTextHelpers::containsCjk("Title \xE3\x81\x82"));                            // Hiragana あ
  EXPECT_TRUE(ThemeTextHelpers::containsCjk("\xEF\xBC\x81"));                                    // Fullwidth ！ U+FF01
}

TEST(StripParentheticals, StripsAsciiAndCjkBrackets) {
  char out[64];
  ThemeTextHelpers::stripParentheticals("T\xC3\xA2n Xuy\xC3\xAAn (Shinkawa) \xE3\x80\x90\xE6\x97\xA5\xE3\x80\x91", out,
                                          sizeof(out));
  EXPECT_STREQ(out, "T\xC3\xA2n Xuy\xC3\xAAn");
}

TEST(StripParentheticals, NeverSplitsMultiByteUtf8AtBufferLimit) {
  // Repeat 3-byte UTF-8 character "ậ" (E1 BA AD) so raw byte truncation at 10 would split mid-sequence.
  std::string src;
  for (int i = 0; i < 10; ++i) {
    src += "\xE1\xBA\xAD";  // 3 bytes each -> 30 bytes total
  }
  char out[10];  // Room for 9 payload bytes + NUL -> exact 3 codepoints (9 bytes).
  ThemeTextHelpers::stripParentheticals(src.c_str(), out, sizeof(out));
  EXPECT_EQ(std::string(out), "\xE1\xBA\xAD\xE1\xBA\xAD\xE1\xBA\xAD");

  char outOdd[11];  // Room for 10 payload bytes + NUL -> still 3 codepoints (9 bytes), not 10!
  ThemeTextHelpers::stripParentheticals(src.c_str(), outOdd, sizeof(outOdd));
  EXPECT_EQ(std::string(outOdd), "\xE1\xBA\xAD\xE1\xBA\xAD\xE1\xBA\xAD");
}
