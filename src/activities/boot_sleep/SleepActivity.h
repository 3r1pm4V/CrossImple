#pragma once
#include <ImageToneProfile.h>

#include <string>
#include <utility>

#include "activities/Activity.h"

class Bitmap;

class SleepActivity final : public Activity {
 public:
  explicit SleepActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, bool canSnapshotOverlayBackground,
                         std::string currentBookPath = {}, bool fromTimeout = false,
                         GfxRenderer::Orientation sleepPopupOrientation = GfxRenderer::Orientation::Portrait)
      : Activity("Sleep", renderer, mappedInput),
        canSnapshotOverlayBackground(canSnapshotOverlayBackground),
        currentBookPath(std::move(currentBookPath)),
        fromTimeout(fromTimeout),
        sleepPopupOrientation(sleepPopupOrientation) {}
  void onEnter() override;
  // Snapshot the outgoing BW framebuffer before exitActivity() for OVERLAY mode (no SD I/O).
  void capturePreExitOverlay();
  // Whether this screen is independent of the outgoing activity's saves.
  bool rendersBeforeExit() const;

 private:
#ifdef SIMULATOR
  friend struct UpstreamFeatureSmokeTest;
#endif
  void renderDefaultSleepScreen() const;
  void renderCustomSleepScreen() const;
  void renderCoverSleepScreen() const;
  void renderReadingStatsSleepScreen() const;
  void renderMinimalSleepScreen() const;
  void renderMinimalStatsSleepScreen() const;
  void renderDashboardSleepScreen() const;
  void renderCollageSleepScreen() const;
  struct BitmapPlacement {
    int x, y, width, height;
    float cropX, cropY;
  };
  BitmapPlacement prepareSleepBitmap(Bitmap& bitmap) const;
  bool drawSleepBitmap(Bitmap& bitmap, const BitmapPlacement& placement) const;
  bool renderBitmapSleepScreen(Bitmap& bitmap) const;
  bool renderCustomSleepBmp(const std::string& path) const;
  void renderLastScreenSleepScreen() const;
  void renderBlankSleepScreen() const;
  void renderOverlaySleepScreen(Bitmap* cover = nullptr) const;
  const std::string& resolveCachedCoverPath(const std::string& path, bool cropped, ImageToneProfile toneProfile,
                                            bool oneBit, bool* sourceBitmap = nullptr) const;
  struct CachedCoverLookup {
    bool valid = false;
    std::string bookPath;
    bool cropped = false;
    ImageToneProfile toneProfile = ImageToneProfile::Legacy;
    bool oneBit = false;
    std::string coverPath;
    bool sourceBitmap = false;
  };
  mutable CachedCoverLookup cachedCoverLookup;
  bool canSnapshotOverlayBackground = false;
  bool overlayBackgroundBufferStored = false;
  std::string currentBookPath;
  bool fromTimeout = false;
  GfxRenderer::Orientation sleepPopupOrientation = GfxRenderer::Orientation::Portrait;
};
