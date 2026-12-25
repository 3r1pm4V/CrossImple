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
