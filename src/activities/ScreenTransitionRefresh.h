#pragma once

#include <BoardConfig.h>
#include <HalDisplay.h>
#include <HalGPIO.h>

#include <cstdint>

// Network workflows replace large parts of the screen as their state changes.
// X3 and Metalio use fast refresh throughout. Other boards use a clean
// refresh on state changes and fast refresh for repeated renders.
class ScreenTransitionRefresh {
 public:
  HalDisplay::RefreshMode modeFor(const uint8_t screenState) {
    const bool screenChanged = !hasRendered_ || screenState != lastScreenState_;
    lastScreenState_ = screenState;
    hasRendered_ = true;
    return screenChanged && !gpio.deviceIsX3() && !BoardConfig::isMetalioEInk4() && !BoardConfig::isX4Classic() &&
                   !BoardConfig::isX4Pro()
               ? HalDisplay::HALF_REFRESH
               : HalDisplay::FAST_REFRESH;
  }

 private:
  uint8_t lastScreenState_ = 0;
  bool hasRendered_ = false;
};
