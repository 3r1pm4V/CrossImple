#pragma once

#include <atomic>
#include <memory>
#include <string>
#include <vector>

#include "AppCapabilities.h"
#if CROSSINK_SCALABLE_FONTS
#include <HalScalableFont.h>
#include <SdCardFontRegistry.h>
#include <EpdFont.h>
#endif

class GfxRenderer;

// The persisted filename-font choice fills missing characters in shared UI fonts.
class FilenameFontSystem {
 public:
#if CROSSINK_SCALABLE_FONTS
  struct Family {
    std::string name;
    FontLoadError error = FontLoadError::None;
  };
  bool discover(std::vector<Family>& families);
  FontLoadError lastError() const { return lastError_; }
#endif
  static constexpr const char* FONT_DIR = "/.crossink/languages/fonts";
  bool ensureLoaded(GfxRenderer& renderer);
  bool ensureLoadedIfHasCjk(GfxRenderer& renderer, const char* utf8Text);
  void release(GfxRenderer& renderer);
  // File-transfer screens can replace fonts or hand the SD card to the host.
  // Keep the suspension across child screens until storage is safe again.
  void suspend(GfxRenderer& renderer);
  void resume();
  void invalidate() { dirty_.store(true, std::memory_order_release); }
  void invalidateForPath(const char* path);
  uint32_t fingerprint() const;

 private:
  std::atomic<bool> dirty_{true};
#if CROSSINK_SCALABLE_FONTS
  unsigned suspensionCount_ = 0;
  char attemptedFamily_[64] = {};
  std::unique_ptr<HalScalableFont> regular_, bold_;
  std::string regularPath_, boldPath_;
  FontLoadError lastError_ = FontLoadError::None;
  FontLoadError scanFamilyInDir(const char* baseDir, const char* name, SdCardFontFamilyInfo& family);
  FontLoadError scanFamily(const char* name, SdCardFontFamilyInfo& family);

  struct MiniCache {
    std::vector<uint32_t> codepoints;
    std::vector<EpdGlyph> glyphs;
    std::vector<EpdUnicodeInterval> intervals;
    std::vector<uint8_t> bitmap;
    EpdFontData fontData{};
    std::unique_ptr<EpdFont> font;
    bool loadedFromDisk = false;
    bool attachedToRenderer = false;
  };
  MiniCache miniCache_;
  bool loadMiniCacheFromSd();
  void saveMiniCacheToSd() const;
  bool attachMiniCache(GfxRenderer& renderer);
#endif
};

extern FilenameFontSystem filenameFontSystem;
