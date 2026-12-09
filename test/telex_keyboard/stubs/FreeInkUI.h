#pragma once

#include <cstdint>

// Host-test stub for FreeInkUI.h: KeyboardLayoutSet.h only needs the layout id
// enum to compile its table. Keep the enumerators it names.
namespace freeink {
namespace ui {

enum class KeyboardLayoutId : uint8_t {
  QwertyEn,
  AzertyFr,
  QwertzDe,
  SpanishEs,
  CyrillicRu,
  CyrillicUk,
  CyrillicBe,
  CyrillicKk,
  HebrewIl,
  ArabicAr,
  GreekEl,
};

}  // namespace ui
}  // namespace freeink
