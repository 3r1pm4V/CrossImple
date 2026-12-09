#pragma once

#if (FREEINK_DEVICE_METALIO_EINK4 || FREEINK_DEVICE_METALIO_EINK4_PLUS)

#include <GfxRenderer.h>

#include <cstdint>
#include <string>

#include "activities/Activity.h"
#include "components/UITheme.h"

class MappedInputManager;

class AudioPlayerActivity final : public Activity {
 public:
  explicit AudioPlayerActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string filePath = "")
      : Activity("AudioPlayer", renderer, mappedInput), filePath_(std::move(filePath)) {}

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  struct Layout {
    Rect header{};
    int titleY = 0;
    int discCx = 0;
    int discCy = 0;
    int discR = 0;
    Rect seekBackRect{};
    Rect volDownRect{};
    Rect volUpRect{};
    Rect seekFwdRect{};
    Rect btRect{};
    Rect speedRect{};
    Rect stopRect{};
    int barX = 0;
    int barY = 0;
    int barW = 0;
    int timeY = 0;
    Rect prevRect{};
    Rect playRect{};
    Rect nextRect{};
  };

  Layout computeLayout() const;
  void drawCircleOutline(int cx, int cy, int r, int lineWidth) const;
  void drawTransportIcons(const Layout& l, bool playing) const;

  std::string filePath_;
  unsigned long lastPollMs_ = 0;
  uint32_t lastElapsedBucket_ = 0;
  uint16_t lastTrackIdx_ = 0;
  uint8_t lastProgress_ = 0;
  bool lastActive_ = false;
  bool lastPaused_ = false;
  uint8_t lastVolume_ = 0;
  uint8_t lastBtMode_ = 0;
  float lastSpeed_ = 1.0f;
};

#endif  // (FREEINK_DEVICE_METALIO_EINK4 || FREEINK_DEVICE_METALIO_EINK4_PLUS)
