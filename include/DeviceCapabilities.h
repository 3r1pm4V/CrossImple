#pragma once

#include <HalGPIO.h>

#include "AppCapabilities.h"

// Current button-only images target X3/X4/X4 Classic. Use the image capability
// so a failed touch probe on another device cannot advertise front buttons.
inline constexpr bool deviceHasFrontButtons() { return !CROSSINK_APP_CAP_TOUCH; }

// Metalio has a touchscreen but deliberately mirrors X4 Classic's four-key
// footer. The registered footer hitboxes provide Back/Confirm/Left/Right while
// still reserving layout space, so they never cover page content.
inline bool deviceUsesFrontButtonHints(const HalGPIO& gpio) {
#if FREEINK_DEVICE_METALIO_EINK4
  (void)gpio;
  return true;
#else
  return !gpio.hasTouch();
#endif
}

// Picco's physical slide switch locks screen input across the whole app.
inline constexpr bool deviceUsesGlobalTouchscreenLock() { return false; }

inline bool deviceHasEdgeSideButtons(const HalGPIO& gpio) {
#ifdef SIMULATOR
  return gpio.deviceIsX3();
#else
  return gpio.hasEdgeSideButtons();
#endif
}

// Portrait side-button geometry for orientation-aware menu and slider input.
// Keep the legacy side-button hint layout separate.
inline bool deviceUsesHorizontalSideButtonsForMenus(const HalGPIO& gpio) {
#if defined(SIMULATOR_DEVICE_X4_PRO) || defined(SIMULATOR_DEVICE_X4_CLASSIC)
  return true;
#else
  return deviceHasEdgeSideButtons(gpio) || gpio.deviceIsX3();
#endif
}

inline bool deviceUsesSideButtonHintGutters(const HalGPIO& gpio) {
  if (!deviceHasEdgeSideButtons(gpio)) return false;
#if CROSSINK_APP_CAP_TOUCH
  return !gpio.hasTouch();
#else
  return true;
#endif
}

// Touch readers can safely dedicate both side buttons to a chord because Back
// and Confirm remain available on-screen. X4 Classic has the same two edge
// buttons plus a separate four-button front cluster, so it has the same escape
// path without a touchscreen.
inline bool deviceSupportsSideButtonChord(const HalGPIO& gpio) {
#if CROSSINK_APP_DEVICE_X4CLASSIC || defined(SIMULATOR_DEVICE_X4_CLASSIC)
  return true;
#else
  return gpio.hasTouch();
#endif
}
