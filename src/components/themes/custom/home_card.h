#pragma once

#include "HomeLauncherCommon.h"
#include "components/themes/editorial/EditorialTheme.h"

class HomeCardLayout final : public HomeLauncherLayout {
 public:
  void home_draw_full(const GfxRenderer& renderer, const HomeLauncherData& data) override;
  void home_tick_minute(const GfxRenderer& renderer, const HomeLauncherData& data) override;
  void home_on_data_changed(const GfxRenderer& renderer, const HomeLauncherData& data) override;

 private:
  home_launcher::PsramBgCache bgCache_;
  home_launcher::PsramBgCache fullFrameCache_;
  home_launcher::PsramCoverCache coverCache_;
};

class LibraryCardTheme final : public EditorialTheme {
 public:
  void drawRecentBookCover(GfxRenderer& renderer, Rect rect, const std::vector<RecentBook>& recentBooks,
                           int selectorIndex, bool& coverRendered, bool& coverBufferStored, bool& bufferRestored,
                           const std::function<bool()>& storeCoverBuffer, const BookReadingStats* stats,
                           float progressPercent, const GlobalReadingStats* globalStats,
                           const char* currentChapterTitle) const override;

 private:
  mutable HomeCardLayout layout_;
};
