#pragma once

#include <cstdint>

// Host-test stub for I18n.h: KeyboardLayoutSet.h only needs the Language enum
// to compile its layout table.
enum class Language : uint8_t { EN, FR, DE, ES, RU, UK, BE, KK, HE, AR, VI };
