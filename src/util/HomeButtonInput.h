#pragma once

#include <cstdint>

// Ported from CrossPoint's HomeButtonInput state machine: fires single-tap
// immediately when doubleTap == ignoreAction, otherwise waits DOUBLE_TAP_MS
// while tracking a second contact so a double-tap is not split.
class HomeButtonInput {
 public:
  static constexpr uint32_t DOUBLE_TAP_MS = 350;

  uint8_t update(uint32_t now, bool tapped, bool held, bool swiped, bool pressed, uint8_t tap, uint8_t doubleTap,
                 uint8_t longPress, uint8_t ignoreAction = 0) {
    if (swiped) {
      reset();
      return ignoreAction;
    }
    if (held) {
      reset();
      return longPress;
    }
    if (pending && !secondContact && now - tappedAt > DOUBLE_TAP_MS) {
      pending = tapped;
      tappedAt = now;
      return tap;
    }
    if (pending && pressed) secondContact = true;
    if (!tapped) return ignoreAction;
    if (doubleTap == ignoreAction) {
      reset();
      return tap;
    }
    if (pending) {
      reset();
      return doubleTap;
    }
    pending = true;
    tappedAt = now;
    return ignoreAction;
  }

  bool hasPending() const { return pending; }

  void reset() {
    pending = false;
    secondContact = false;
  }

 private:
  uint32_t tappedAt = 0;
  bool pending = false;
  bool secondContact = false;
};
