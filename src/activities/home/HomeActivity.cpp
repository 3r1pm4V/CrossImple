#include "HomeActivity.h"
#include "components/CustomCoverResolver.h"

#include <Bitmap.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalDisplay.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Memory.h>
#include <MemoryBudget.h>
#include <Serialization.h>
#include <Txt.h>
#include <Utf8.h>
#include <Xtc.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include "../reader/BookReadingStats.h"
#include "../reader/BookStatsActivity.h"
#include "../reader/BookStatsTracking.h"
#include "../reader/EpubReaderUtils.h"
#include "BookmarkStore.h"
#include "ClippingStore.h"
#include "CrossPointSettings.h"
#include "FilenameFontSystem.h"
#include "CrossPointState.h"
#include "DeviceCapabilities.h"
#include "FilenameFontSystem.h"
#include "GlobalActions.h"
#include "MappedInputManager.h"
#include "RecentBookProgress.h"
#include "RecentBooksStore.h"
#include "SavedItemsHomeActivity.h"
#include "components/TouchRegistry.h"
#include "components/UITheme.h"
#include "components/themes/dashboard/DashboardTheme.h"
#include "components/themes/custom/HomeLauncherCommon.h"
#include "components/themes/desktop/DesktopTheme.h"
#include "components/themes/editorial/EditorialTheme.h"
#include "components/themes/minimal/MinimalTheme.h"
#include "fontIds.h"

namespace {
constexpr unsigned long HOME_BOOK_SWAP_LONG_PRESS_MS = 1000;
constexpr int HOME_BOOK_SWAP_RECENT_COUNT = 2;

enum class HomeMenuAction {
  BrowseFiles,
  ContinueReading,
  Library,
  ReadingStats,
  Bookmarks,
  FileTransfer,
  Settings,
};

struct HomeMenuEntry {
  const char* label;
  UIIcon icon;
  HomeMenuAction action;
};

struct HomeMenuEntries {
  static constexpr int kCapacity = 12;
  std::array<HomeMenuEntry, kCapacity> entries{};
  int count = 0;

  void push(const HomeMenuEntry& entry) {
    if (count >= kCapacity) return;
    entries[count++] = entry;
  }

  int size() const { return count; }

  const HomeMenuEntry& operator[](int index) const { return entries[index]; }
};

bool containsPoint(const Rect& rect, const int x, const int y) {
  return x >= rect.x && x < rect.x + rect.width && y >= rect.y && y < rect.y + rect.height;
}

bool hasAnyBookStats(const BookReadingStats& stats) {
  return stats.sessionCount > 0 || stats.totalReadingSeconds > 0 || stats.totalPagesTurned > 0 || stats.isCompleted ||
         stats.startDate.isValid() || stats.finishedDate.isValid();
}

bool hasAnyGlobalStats(const GlobalReadingStats& stats) {
  return stats.totalSessions > 0 || stats.totalReadingSeconds > 0 || stats.totalPagesTurned > 0 ||
         stats.completedBooks > 0 || stats.displayLongestReadingStreak() > 0;
}

std::string getRecentBookCachePath(const RecentBook& book) {
  if (FsHelpers::hasEpubExtension(book.path)) {
    return Epub::resolveCachePathForFilePath(book.path, "/.crosspoint");
  }
  if (FsHelpers::hasXtcExtension(book.path)) {
    return "/.crosspoint/xtc_" + std::to_string(std::hash<std::string>{}(book.path));
  }
  if (FsHelpers::hasTxtExtension(book.path) || FsHelpers::hasMarkdownExtension(book.path)) {
    return "/.crosspoint/txt_" + std::to_string(std::hash<std::string>{}(book.path));
  }
  return "";
}

BookReadingStats visibleRecentBookStats(const RecentBook& book, BookReadingStats stats) {
  const std::string cachePath = getRecentBookCachePath(book);
  if (!BookStatsTracking::isEnabled(cachePath)) {
    BookReadingStats paceOnly;
    paceOnly.setAverageForwardPageMillis(stats.averageForwardPageMillis());
    paceOnly.paceSampleCount = stats.paceSampleCount;
    paceOnly.estimatedTimeLeftSeconds = stats.estimatedTimeLeftSeconds;
    return paceOnly;
  }
  return stats;
}

BookReadingStats loadRecentBookStats(const RecentBook& book) {
  if (!FsHelpers::hasEpubExtension(book.path) && !FsHelpers::hasXtcExtension(book.path)) {
    return BookReadingStats{};
  }

  return visibleRecentBookStats(book, BookReadingStats::load(getRecentBookCachePath(book)));
}

float loadRecentBookProgress(const RecentBook& book) {
  return FsHelpers::hasEpubExtension(book.path) ? RecentBookProgress::loadCachedEpubPercent(book)
                                                : RecentBookProgress::loadPercent(book);
}

std::string loadEpubHighlightedChapterTitle(const RecentBook& book) {
  const std::string cachePath = getRecentBookCachePath(book);
  EpubReaderUtils::Progress progress;
  if (!EpubReaderUtils::loadProgressPath(cachePath + "/progress.bin", progress, "HOME")) {
    return {};
  }

  // This metadata owner contains several strings and file handles. Keep it off
  // the small activity stack, and never parse/index a book just to paint Home.
  auto metadata = makeUniqueNoThrow<BookMetadataCache>(cachePath);
  if (!metadata) {
    LOG_ERR("HOME", "Cannot allocate chapter metadata");
    return {};
  }
  if (!metadata->load() || progress.spineIndex >= metadata->getSpineCount()) return {};
  const int tocIndex = metadata->getSpineEntry(progress.spineIndex).tocIndex;
  if (tocIndex < 0 || tocIndex >= metadata->getTocCount()) return {};
  return metadata->getTocEntry(tocIndex).title;
}

void loadRecentBookPageProgress(const RecentBook& book, const float cachedProgressPercent, uint32_t& outCurrentPage,
                                uint32_t& outTotalPages) {
  outCurrentPage = 0;
  outTotalPages = 0;
  if (FsHelpers::hasEpubExtension(book.path)) {
    if (!Epub::hasCache(book.path, "/.crosspoint")) {
      return;
    }
    auto epub = makeUniqueNoThrow<Epub>(book.path, "/.crosspoint");
    if (!epub || !epub->load(false, true, Epub::XLocationLoadMode::Skip)) {
      return;
    }
    EpubReaderUtils::Progress progress;
    const bool hasProgress = EpubReaderUtils::loadProgress(*epub, progress, "HOME");
    if (!hasProgress && cachedProgressPercent < 0.0f) {
      return;
    }
    epub->loadXLocations();
    const uint32_t refTotal = epub->getReferencePageCount();
    if (refTotal > 0) {
      if (hasProgress) {
        const float spineRead =
            (progress.hasPageCount && progress.pageCount > 0)
                ? static_cast<float>(progress.pageNumber + 1) / static_cast<float>(progress.pageCount)
                : 0.0f;
        if (epub->resolveReferencePage(progress.spineIndex, spineRead, outCurrentPage, outTotalPages)) {
          return;
        }
      }
      outCurrentPage = 0;
      outTotalPages = refTotal;
      return;
    }

    // Fallback when EPUB has no xlocations manifest: estimate book pages from BookMetadataCache + progress.bin.
    const int spineCount = epub->getSpineItemsCount();
    const size_t bookSize = epub->getBookSize();
    if (spineCount <= 0 || bookSize == 0) {
      return;
    }

    size_t prevChapterSize = 0;
    size_t currentChapterSize = 0;
    if (hasProgress && progress.spineIndex >= 0 && progress.spineIndex < spineCount) {
      prevChapterSize = progress.spineIndex >= 1 ? epub->getCumulativeSpineItemSize(progress.spineIndex - 1) : 0;
      const size_t cumSize = epub->getCumulativeSpineItemSize(progress.spineIndex);
      if (cumSize > prevChapterSize) {
        currentChapterSize = cumSize - prevChapterSize;
      }
    }

    // Scale bytes-per-page with reader font size and line height so total pages
    // reflects layout density while staying constant across chapters and page turns.
    const double fontPt = std::clamp<double>(SETTINGS.readerFontPointSize, 8, 48);
    const double linePct = std::clamp<double>(SETTINGS.lineHeightPercent, 50, 250);
    const double bytesPerPage = 1500.0 * (14.0 / fontPt) * (14.0 / fontPt) * (100.0 / linePct);
    outTotalPages =
        std::max<uint32_t>(1, static_cast<uint32_t>(std::lround(static_cast<double>(bookSize) / bytesPerPage)));

    if (cachedProgressPercent >= 0.0f) {
      outCurrentPage = std::clamp<uint32_t>(
          static_cast<uint32_t>(std::lround(static_cast<double>(outTotalPages) * cachedProgressPercent / 100.0)), 0,
          outTotalPages);
    } else if (hasProgress && progress.hasPageCount && progress.pageCount > 0 && currentChapterSize > 0) {
      const float chapterProgress =
          std::clamp(static_cast<float>(progress.pageNumber + 1) / static_cast<float>(progress.pageCount), 0.0f, 1.0f);
      const double readBytes = static_cast<double>(prevChapterSize) + static_cast<double>(currentChapterSize) * chapterProgress;
      const double ratio = std::clamp(readBytes / static_cast<double>(bookSize), 0.0, 1.0);
      outCurrentPage = std::clamp<uint32_t>(static_cast<uint32_t>(std::lround(ratio * outTotalPages)), 0, outTotalPages);
      if (outCurrentPage == 0 && (progress.spineIndex > 0 || progress.pageNumber > 0)) {
        outCurrentPage = 1;
      }
    }
    return;
  }

  if (FsHelpers::hasXtcExtension(book.path)) {
    auto xtc = makeUniqueNoThrow<Xtc>(book.path, "/.crosspoint");
    if (!xtc || !xtc->load()) {
      return;
    }
    outTotalPages = xtc->getPageCount();
    if (outTotalPages == 0) {
      return;
    }
    FsFile file;
    if (Storage.openFileForRead("HOME", xtc->getCachePath() + "/progress.bin", file)) {
      uint8_t data[4];
      const int bytesRead = file.read(data, sizeof(data));
      file.close();
      if (bytesRead == 4) {
        const uint32_t pageIdx = static_cast<uint32_t>(data[0]) | (static_cast<uint32_t>(data[1]) << 8) |
                                 (static_cast<uint32_t>(data[2]) << 16) | (static_cast<uint32_t>(data[3]) << 24);
        outCurrentPage = std::min(pageIdx + 1, outTotalPages);
      }
    }
    return;
  }

  if (FsHelpers::hasTxtExtension(book.path)) {
    auto txt = makeUniqueNoThrow<Txt>(book.path, "/.crosspoint");
    if (!txt || !txt->load()) {
      return;
    }
    FsFile indexFile;
    if (!Storage.openFileForRead("HOME", txt->getCachePath() + "/index.bin", indexFile)) {
      return;
    }
    uint32_t magic = 0;
    uint8_t version = 0;
    uint32_t fileSize = 0;
    int8_t characterSpacing = 0;
    int32_t cachedWidth = 0;
    int32_t cachedLines = 0;
    int32_t fontId = 0;
    int32_t verticalMargin = 0;
    int32_t horizontalMargin = 0;
    uint8_t alignment = 0;
    uint32_t totalPages = 0;
    const bool readOk =
        serialization::tryReadPod(indexFile, magic) && serialization::tryReadPod(indexFile, version) &&
        serialization::tryReadPod(indexFile, fileSize) && serialization::tryReadPod(indexFile, characterSpacing) &&
        serialization::tryReadPod(indexFile, cachedWidth) && serialization::tryReadPod(indexFile, cachedLines) &&
        serialization::tryReadPod(indexFile, fontId) && serialization::tryReadPod(indexFile, verticalMargin) &&
        serialization::tryReadPod(indexFile, horizontalMargin) && serialization::tryReadPod(indexFile, alignment) &&
        serialization::tryReadPod(indexFile, totalPages);
    indexFile.close();
    if (!readOk || totalPages == 0) {
      return;
    }
    outTotalPages = totalPages;
    FsFile progressFile;
    if (Storage.openFileForRead("HOME", txt->getCachePath() + "/progress.bin", progressFile)) {
      uint8_t progressData[4];
      const int progressBytes = progressFile.read(progressData, sizeof(progressData));
      progressFile.close();
      if (progressBytes == static_cast<int>(sizeof(progressData))) {
        const uint16_t pageIdx =
            static_cast<uint16_t>(progressData[0]) | (static_cast<uint16_t>(progressData[1]) << 8);
        outCurrentPage = std::min<uint32_t>(pageIdx + 1, outTotalPages);
      }
    }
  }
}

void updateRecentBookCover(const RecentBook& book) {
  if (!RECENT_BOOKS.updateBook(book.path, book.title, book.author, book.coverBmpPath, book.coverState)) {
    LOG_ERR("HOME", "failed to update recent book metadata: %s", book.path.c_str());
  }
}

void markCoverMissing(RecentBook& book) {
  book.coverBmpPath.clear();
  book.coverState = RecentBook::CoverState::Missing;
  updateRecentBookCover(book);
}

bool hasThumbnailPlaceholder(const std::string& coverBmpPath) {
  return coverBmpPath.find("[WIDTH]") != std::string::npos || coverBmpPath.find("[HEIGHT]") != std::string::npos;
}

std::string getReusableCoverPath(const RecentBook& book) {
  if (FsHelpers::hasEpubExtension(book.path)) {
    const std::string thumb = Epub(book.path, "/.crosspoint").getThumbBmpPath();
    if (!thumb.empty()) return thumb;
  }
  if (FsHelpers::hasXtcExtension(book.path)) {
    const std::string thumb = Xtc(book.path, "/.crosspoint").getThumbBmpPath();
    if (!thumb.empty()) return thumb;
  }
  const std::string customCover = CustomCoverResolver::resolveCustomCoverBmpPath(book.path);
  if (!customCover.empty()) {
    return customCover;
  }
  return book.coverBmpPath;
}

bool ensureReusableCoverPath(RecentBook& book) {
  if (book.coverState == RecentBook::CoverState::Missing || hasThumbnailPlaceholder(book.coverBmpPath)) {
    return false;
  }

  const std::string reusablePath = getReusableCoverPath(book);
  if (reusablePath.empty() || reusablePath == book.coverBmpPath) {
    return false;
  }

  book.coverBmpPath = reusablePath;
  updateRecentBookCover(book);
  return true;
}

const char* savedItemsLabel(bool hasBookmarks, bool hasClippings) {
  if (hasBookmarks && hasClippings) return tr(STR_BOOKMARKS_AND_CLIPPINGS);
  if (hasClippings) return tr(STR_CLIPPINGS);
  return tr(STR_BOOKMARKS);
}

void appendHomeMenuItems(HomeMenuEntries& items, bool hasReadingStats, bool hasBookmarks,
                         bool hasClippings) {
  items.push({tr(STR_BROWSE_FILES), Folder, HomeMenuAction::BrowseFiles});
  items.push({tr(STR_LIBRARY), Library, HomeMenuAction::Library});

  if (hasReadingStats) {
    items.push({tr(STR_READING_STATS), Chart, HomeMenuAction::ReadingStats});
  }
  if (hasBookmarks || hasClippings) {
    items.push({savedItemsLabel(hasBookmarks, hasClippings), BookmarkIcon, HomeMenuAction::Bookmarks});
  }

  items.push({tr(STR_FILE_TRANSFER), Transfer, HomeMenuAction::FileTransfer});
  items.push({tr(STR_SETTINGS_TITLE), Settings, HomeMenuAction::Settings});
}

HomeMenuEntries buildHomeMenuItems(bool hasReadingStats, bool hasBookmarks, bool hasClippings) {
  HomeMenuEntries items;
  appendHomeMenuItems(items, hasReadingStats, hasBookmarks, hasClippings);
  return items;
}

HomeMenuEntries buildMinimalMenuItems(bool hasReadingStats, bool hasBookmarks, bool hasClippings) {
  HomeMenuEntries items;
  if (SETTINGS.isLibraryFileBrowserSwapped()) {
    items.push({tr(STR_BROWSE_FILES), Folder, HomeMenuAction::BrowseFiles});
  } else {
    items.push({tr(STR_LIBRARY), Library, HomeMenuAction::Library});
  }

  if (hasBookmarks || hasClippings) {
    items.push({savedItemsLabel(hasBookmarks, hasClippings), BookmarkIcon, HomeMenuAction::Bookmarks});
  }
  if (hasReadingStats) {
    items.push({tr(STR_READING_STATS), Chart, HomeMenuAction::ReadingStats});
  }

  items.push({tr(STR_FILE_TRANSFER), Transfer, HomeMenuAction::FileTransfer});
  items.push({tr(STR_SETTINGS_SHORT), Settings, HomeMenuAction::Settings});
  return items;
}

HomeMenuEntries buildSelectableHomeMenuItems(bool hasReadingStats, bool hasBookmarks,
                                             bool hasClippings, bool includeContinueReading) {
  HomeMenuEntries items;
  if (includeContinueReading) {
    items.push({tr(STR_CONTINUE_READING), Book, HomeMenuAction::ContinueReading});
  }
  appendHomeMenuItems(items, hasReadingStats, hasBookmarks, hasClippings);
  return items;
}

HomeMenuAction homeActionForInitialMenuItem(HomeMenuItem item) {
  switch (item) {
    case HomeMenuItem::FILE_BROWSER:
      return HomeMenuAction::BrowseFiles;
    case HomeMenuItem::LIBRARY:
      return HomeMenuAction::Library;
    case HomeMenuItem::FILE_TRANSFER:
      return HomeMenuAction::FileTransfer;
    case HomeMenuItem::SETTINGS_MENU:
      return HomeMenuAction::Settings;
    case HomeMenuItem::NONE:
    default:
      return HomeMenuAction::ContinueReading;
  }
}

int findMenuActionIndex(const HomeMenuEntries& items, HomeMenuAction action) {
  for (int i = 0; i < items.size(); ++i) {
    if (items[i].action == action) {
      return i;
    }
  }
  return -1;
}

bool isMinimalTheme() {
  return static_cast<CrossPointSettings::UI_THEME>(SETTINGS.uiTheme) == CrossPointSettings::UI_THEME::MINIMAL;
}

bool isDashboardTheme() {
#if defined(CROSSINK_NOEL_EDITION)
  return static_cast<CrossPointSettings::UI_THEME>(SETTINGS.uiTheme) == CrossPointSettings::UI_THEME::DASHBOARD ||
         static_cast<CrossPointSettings::UI_THEME>(SETTINGS.uiTheme) == CrossPointSettings::UI_THEME::DASHBOARD_NOEL;
#else
  return static_cast<CrossPointSettings::UI_THEME>(SETTINGS.uiTheme) == CrossPointSettings::UI_THEME::DASHBOARD;
#endif
}

bool isDesktopTheme() {
  return static_cast<CrossPointSettings::UI_THEME>(SETTINGS.uiTheme) == CrossPointSettings::UI_THEME::DESKTOP;
}

bool isEditorialTheme() {
  const auto t = static_cast<CrossPointSettings::UI_THEME>(SETTINGS.uiTheme);
  return t == CrossPointSettings::UI_THEME::EDITORIAL || t == CrossPointSettings::UI_THEME::LIBRARY_CARD ||
         t == CrossPointSettings::UI_THEME::AFTERNOON_SUN;
}

bool usesMinimalHomeInteraction() {
  return isMinimalTheme() || isDashboardTheme() || isDesktopTheme() || isEditorialTheme();
}

bool showMinimalHomeButtonHints(const MappedInputManager& mappedInput) {
  (void)mappedInput;
  return deviceUsesFrontButtonHints(gpio);
}

bool isAnyFrontButtonPressed(const MappedInputManager& mappedInput) {
  return mappedInput.isFrontButtonPressed(HalGPIO::BTN_BACK) ||
         mappedInput.isFrontButtonPressed(HalGPIO::BTN_CONFIRM) ||
         mappedInput.isFrontButtonPressed(HalGPIO::BTN_LEFT) || mappedInput.isFrontButtonPressed(HalGPIO::BTN_RIGHT);
}

int minimalHomeNavCount(const bool hasCurrentBook) { return hasCurrentBook ? 4 : 3; }

bool exactHomeCoverDimensions(int& outW, int& outH) {
  switch (static_cast<CrossPointSettings::UI_THEME>(SETTINGS.uiTheme)) {
    case CrossPointSettings::UI_THEME::MINIMAL:
      outW = MinimalMetrics::homeCoverImageWidth;
      outH = MinimalMetrics::homeCoverImageHeight;
      return true;
    case CrossPointSettings::UI_THEME::DASHBOARD:
#if defined(CROSSINK_NOEL_EDITION)
    case CrossPointSettings::UI_THEME::DASHBOARD_NOEL:
#endif
      outW = DashboardMetrics::homeCoverImageWidth;
      outH = DashboardMetrics::homeCoverImageHeight;
      return true;
    case CrossPointSettings::UI_THEME::DESKTOP:
      outW = DesktopMetrics::homeCoverImageWidth;
      outH = DesktopMetrics::homeCoverImageHeight;
      return true;
    case CrossPointSettings::UI_THEME::EDITORIAL:
      outW = EditorialMetrics::homeCoverImageWidth;
      outH = EditorialMetrics::homeCoverImageHeight;
      return true;
    case CrossPointSettings::UI_THEME::AFTERNOON_SUN:
      outW = 196;
      outH = 300;
      return true;
    case CrossPointSettings::UI_THEME::LIBRARY_CARD:
      outW = 156;
      outH = 224;
      return true;
    default:
      return false;
  }
}

std::string exactHomeCoverPath(const RecentBook& book, const int thumbW, const int thumbH) {
  if (book.coverBmpPath.empty()) {
    return {};
  }
  if (FsHelpers::hasEpubExtension(book.path)) {
    Epub epub(book.path, "/.crosspoint");
    return isEditorialTheme() ? epub.getThumbBmpPath(thumbW, thumbH) : epub.getAdaptiveThumbBmpPath(thumbW, thumbH);
  }
  return UITheme::getCoverThumbPath(book.coverBmpPath, thumbW, thumbH);
}

int getVisibleRecentBookCount(const std::vector<RecentBook>& recentBooks) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  return std::min(static_cast<int>(recentBooks.size()), metrics.homeRecentBooksCount);
}

int getHomeMenuSelectionOffset(const std::vector<RecentBook>& recentBooks) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  return metrics.homeContinueReadingInMenu ? 0 : getVisibleRecentBookCount(recentBooks);
}

}  // namespace

int HomeActivity::getMenuItemCount() const {
  const auto& metrics = UITheme::getInstance().getMetrics();
  int count = 4;  // File Browser, Library, File transfer, Settings
  if (!metrics.homeContinueReadingInMenu && !recentBooks.empty()) {
    count += getVisibleRecentBookCount();
  } else if (metrics.homeContinueReadingInMenu && !recentBooks.empty()) {
    count++;  // Continue Reading menu item
  }
  if (hasReadingStats) {
    count++;
  }
  if (hasBookmarks || hasClippings) {
    count++;
  }
  return count;
}

void HomeActivity::loadRecentBooks(int maxBooks) {
  recentBooks.clear();
  const auto& books = RECENT_BOOKS.getBooks();
  recentBooks.reserve(std::min(static_cast<int>(books.size()), maxBooks));

  for (const RecentBook& storedBook : books) {
    // Limit to maximum number of recent books
    if (recentBooks.size() >= maxBooks) {
      break;
    }

    RecentBook book = storedBook;
#if !FREEINK_DEVICE_X3
    if (RecentBooksStore::isMissing(book)) {
      continue;
    }
#endif

    ensureReusableCoverPath(book);
    recentBooks.push_back(book);
  }
}

void HomeActivity::loadRecentCovers(int coverHeight) {
  recentsLoading = true;
  bool showingLoading = false;
  Rect popupRect;
  // Every thumbnail generation path shows progress before its ZIP/image work.
  auto showLoadingProgress = [&](const int value) {
    if (!showingLoading) {
      showingLoading = true;
      // Thumbnail generation may need a 32 KB contiguous inflate buffer. The
      // Home cover snapshot is only a redraw cache, so release it before ZIP
      // work. Keep it when every thumbnail already exists: navigation can then
      // restore the cover from RAM instead of decoding it from SD again.
      if (coverBuffer) {
        freeCoverBuffer();
        coverRendered = false;
      }
      popupRect = GUI.drawPopup(renderer, tr(STR_LOADING));
    }
    GUI.fillPopupProgress(renderer, popupRect, std::clamp(value, 0, 100));  // refreshes the panel itself
  };

  int exactThumbW = 0;
  int exactThumbH = 0;
  const bool hasExactThemeThumb = exactHomeCoverDimensions(exactThumbW, exactThumbH);
  const size_t recentBookCount = recentBooks.size();
  const int progressIncrement = 90 / static_cast<int>(std::max<size_t>(1, recentBookCount));

  int progress = 0;
  for (size_t bookIdx = 0; bookIdx < recentBooks.size(); ++bookIdx) {
    RecentBook& book = recentBooks[bookIdx];
    if (!Storage.exists(book.path.c_str())) {
      progress++;
      continue;
    }
    ensureReusableCoverPath(book);
    if (!book.coverBmpPath.empty()) {
      {
        // Generate the active theme's thumbnail size.
        const bool supportsExactHomeThumb =
            FsHelpers::hasEpubExtension(book.path) || FsHelpers::hasXtcExtension(book.path);
        const bool useExactHomeThumb = hasExactThemeThumb && supportsExactHomeThumb;
        const std::string coverPath = useExactHomeThumb
                                          ? exactHomeCoverPath(book, exactThumbW, exactThumbH)
                                          : UITheme::getCoverThumbPath(book.coverBmpPath, coverHeight);
        const bool existsBefore = !coverPath.empty() && Storage.exists(coverPath.c_str());
        const unsigned freeHeap =
#ifdef ESP_PLATFORM
            static_cast<unsigned>(ESP.getFreeHeap());
#else
            0U;
#endif
        LOG_INF("HOME", "Thumb check: path='%s' req=%dx%d exists=%d freeHeap=%u", coverPath.c_str(),
                useExactHomeThumb ? exactThumbW : 0, useExactHomeThumb ? exactThumbH : coverHeight,
                existsBefore ? 1 : 0, freeHeap);
        if (coverPath.empty() || !existsBefore) {
          if (FsHelpers::hasEpubExtension(book.path)) {
            Epub epub(book.path, "/.crosspoint");
            showLoadingProgress(10 + progress * progressIncrement);
            if (!epub.load(true, true, Epub::XLocationLoadMode::Skip)) {
              LOG_ERR("HOME", "failed to load EPUB cache for thumb generation: %s", book.path.c_str());
              coverRendered = false;
              requestUpdate();
              progress++;
              continue;
            }
            const bool useAdaptiveThumb = useExactHomeThumb && !isEditorialTheme();
            const bool success =
                useAdaptiveThumb
                    ? epub.generateAdaptiveThumbBmp(exactThumbW, exactThumbH, &renderer, SETTINGS.getReaderFontId())
                    : epub.generateThumbBmp(useExactHomeThumb ? exactThumbW : 0,
                                            useExactHomeThumb ? exactThumbH : coverHeight, &renderer,
                                            SETTINGS.getReaderFontId());
            LOG_INF("HOME", "Thumb gen epub: path='%s' ok=%d hasCover=%d freeHeap=%u", coverPath.c_str(),
                    success ? 1 : 0, epub.hasCoverImage() ? 1 : 0,
#ifdef ESP_PLATFORM
                    static_cast<unsigned>(ESP.getFreeHeap())
#else
                    0U
#endif
            );
            if (!success && !epub.hasCoverImage()) {
              markCoverMissing(book);
            }
            coverRendered = false;
            requestUpdate();
          } else if (FsHelpers::hasXtcExtension(book.path)) {
            Xtc xtc(book.path, "/.crosspoint");
            if (xtc.load()) {
              showLoadingProgress(10 + progress * progressIncrement);
              useExactHomeThumb ? xtc.generateThumbBmp(static_cast<uint16_t>(exactThumbW),
                                                     static_cast<uint16_t>(exactThumbH))
                                : xtc.generateThumbBmp(coverHeight);
              coverRendered = false;
              requestUpdate();
            }
          }
        }
      }
    }
    progress++;
  }

  recentsLoaded = true;
  recentsLoading = false;
}

namespace {
struct HomeSessionCache {
  uint32_t generation = 0;
  bool valid = false;
  uint8_t uiTheme = 0;
  size_t recentStoreCount = 0;
  std::vector<RecentBook> recentStoreSnapshot;
  std::vector<RecentBook> recentBooks;
  static constexpr size_t kSessionCachedBooks = 3;
  std::array<BookReadingStats, kSessionCachedBooks> cachedBookStats{};
  std::array<float, kSessionCachedBooks> cachedBookProgress{};
  std::array<std::string, kSessionCachedBooks> cachedBookChapterTitle{};
  std::array<uint32_t, kSessionCachedBooks> cachedBookPage{};
  std::array<uint32_t, kSessionCachedBooks> cachedBookTotalPages{};
  std::array<bool, kSessionCachedBooks> cachedBookStatsValid{};
  std::array<bool, kSessionCachedBooks> cachedBookChapterValid{};
  std::array<bool, kSessionCachedBooks> cachedBookPageValid{};
  GlobalReadingStats globalStats;
  bool showAllDevicesStats = false;
  GlobalReadingStats allDevicesGlobalStats;
  bool globalStatsValid = false;
  uint8_t* coverBuffer = nullptr;
  size_t coverBufferSize = 0;
  int coverRectX = 0;
  int coverRectY = 0;
  int coverRectW = 0;
  int coverRectH = 0;
  bool coverInverted = false;
  uint8_t coverTheme = 0;
  uint8_t coverWallpaperMode = 0;
  uint8_t coverUiScale = 0;
  uint8_t coverOrientation = 0;
  int coverScreenW = 0;
  int coverScreenH = 0;
  std::string coverBookPath;
  std::string coverBookCoverPath;
  bool coverValid = false;
};

HomeSessionCache sHomeSessionCache;
uint32_t sHomeSessionGeneration = 1;
}  // namespace

void HomeActivity::invalidateSessionCache() {
  ++sHomeSessionGeneration;
  sHomeSessionCache.valid = false;
  sHomeSessionCache.globalStatsValid = false;
  sHomeSessionCache.coverValid = false;
}

void HomeActivity::invalidateBookCache(const std::string& bookPath) {
  if (!sHomeSessionCache.valid) return;
  sHomeSessionCache.globalStatsValid = false;
  if (bookPath.empty()) return;
  for (size_t i = 0; i < sHomeSessionCache.recentBooks.size() && i < HomeSessionCache::kSessionCachedBooks; ++i) {
    if (sHomeSessionCache.recentBooks[i].path == bookPath) {
      sHomeSessionCache.cachedBookStatsValid[i] = false;
      sHomeSessionCache.cachedBookChapterValid[i] = false;
      sHomeSessionCache.cachedBookPageValid[i] = false;
      break;
    }
  }
}

void HomeActivity::onEnter() {
  home_launcher::invalidateStatsCache();
  Activity::onEnter();

  // Check if any books have bookmarks (directory scan only, no file parsing)
#if FREEINK_DEVICE_X3
  hasBookmarks = true;
  hasClippings = true;
#else
  hasBookmarks = BookmarkStore::hasAnyBookmarks();
  hasClippings = ClippingStore::hasAnyClippings();
#endif

  // Retry thumbnail generation on Home re-entry if cover was not rendered from real cache.
  if (!coverRendered) {
    recentsLoaded = false;
  }

  selectorIndex = 0;
  minimalMenuOpen = false;
  minimalSuppressInitialFrontRelease = usesMinimalHomeInteraction();
  backPressSeen = false;
  minimalMenuIndex = 0;
  minimalHomeNavIndex = -1;

  const auto& metrics = UITheme::getInstance().getMetrics();
  const int recentBooksToLoad =
      std::min(kMaxCachedBooks, std::max(metrics.homeRecentBooksCount, HOME_BOOK_SWAP_RECENT_COUNT));
  RECENT_BOOKS.ensureLoaded();
  const auto& storedRecentBooks = RECENT_BOOKS.getBooks();
  const size_t snapCount = std::min(storedRecentBooks.size(), static_cast<size_t>(recentBooksToLoad));
  bool recentCacheMatches =
      sHomeSessionCache.valid && sHomeSessionCache.generation == sHomeSessionGeneration &&
      sHomeSessionCache.uiTheme == SETTINGS.uiTheme &&
      sHomeSessionCache.recentStoreCount == storedRecentBooks.size() &&
      sHomeSessionCache.recentStoreSnapshot.size() == snapCount;
  if (recentCacheMatches) {
    for (size_t i = 0; i < snapCount; ++i) {
      const auto& cachedEntry = sHomeSessionCache.recentStoreSnapshot[i];
      const auto& liveEntry = storedRecentBooks[i];
      if (cachedEntry.path != liveEntry.path || cachedEntry.title != liveEntry.title ||
          cachedEntry.author != liveEntry.author || cachedEntry.coverBmpPath != liveEntry.coverBmpPath ||
          cachedEntry.coverState != liveEntry.coverState) {
        recentCacheMatches = false;
        break;
      }
    }
  }
  if (recentCacheMatches && !sHomeSessionCache.recentBooks.empty()) {
    int exactThumbW = 0;
    int exactThumbH = 0;
    const RecentBook& firstBook = sHomeSessionCache.recentBooks[0];
    if (!firstBook.coverBmpPath.empty() && exactHomeCoverDimensions(exactThumbW, exactThumbH)) {
      const std::string exactPath = exactHomeCoverPath(firstBook, exactThumbW, exactThumbH);
      if (exactPath.empty() || !Storage.exists(exactPath.c_str())) {
        recentCacheMatches = false;
      }
    }
  }
  if (recentCacheMatches) {
    recentBooks = sHomeSessionCache.recentBooks;
    recentsLoaded = true;
    cachedBookStats = sHomeSessionCache.cachedBookStats;
    cachedBookProgress = sHomeSessionCache.cachedBookProgress;
    cachedBookChapterTitle = sHomeSessionCache.cachedBookChapterTitle;
    cachedBookPage = sHomeSessionCache.cachedBookPage;
    cachedBookTotalPages = sHomeSessionCache.cachedBookTotalPages;
    cachedBookStatsValid = sHomeSessionCache.cachedBookStatsValid;
    cachedBookChapterValid = sHomeSessionCache.cachedBookChapterValid;
    cachedBookPageValid = sHomeSessionCache.cachedBookPageValid;
  } else {
    loadRecentBooks(recentBooksToLoad);
    sHomeSessionCache.generation = sHomeSessionGeneration;
    sHomeSessionCache.valid = true;
    sHomeSessionCache.uiTheme = SETTINGS.uiTheme;
    sHomeSessionCache.recentStoreCount = storedRecentBooks.size();
    sHomeSessionCache.recentStoreSnapshot.assign(storedRecentBooks.begin(), storedRecentBooks.begin() + snapCount);
    sHomeSessionCache.recentBooks = recentBooks;
    sHomeSessionCache.cachedBookStatsValid.fill(false);
    sHomeSessionCache.cachedBookChapterValid.fill(false);
    sHomeSessionCache.cachedBookPageValid.fill(false);
    sHomeSessionCache.globalStatsValid = false;
  }
  const auto selectInitialBook = [this, &metrics](const std::string& path) {
    if (path.empty()) {
      return false;
    }

    for (int i = 0; i < static_cast<int>(recentBooks.size()); ++i) {
      if (recentBooks[i].path == path) {
        if (metrics.homeRecentBooksCount == 1 && i > 0) {
          std::rotate(recentBooks.begin(), recentBooks.begin() + i, recentBooks.end());
          selectorIndex = 0;
        } else {
          selectorIndex = i;
        }
        return true;
      }
    }
    return false;
  };

  if (!selectInitialBook(initialBookPath)) {
    selectInitialBook(APP_STATE.openEpubPath);
  }

  const bool needsGlobalStats = isDashboardTheme();
  if (needsGlobalStats) {
    if (sHomeSessionCache.valid && sHomeSessionCache.generation == sHomeSessionGeneration &&
        sHomeSessionCache.globalStatsValid) {
      globalStats = sHomeSessionCache.globalStats;
      showAllDevicesStats = sHomeSessionCache.showAllDevicesStats;
      allDevicesGlobalStats = sHomeSessionCache.allDevicesGlobalStats;
    } else {
      globalStats = GlobalReadingStats::load();
      showAllDevicesStats = GlobalReadingStats::hasSyncedStats();
      allDevicesGlobalStats = showAllDevicesStats ? GlobalReadingStats::loadAggregated(globalStats) : globalStats;
      sHomeSessionCache.globalStats = globalStats;
      sHomeSessionCache.showAllDevicesStats = showAllDevicesStats;
      sHomeSessionCache.allDevicesGlobalStats = allDevicesGlobalStats;
      sHomeSessionCache.globalStatsValid = true;
    }
  }
  updateHighlightedBookContext(false);
  if (sHomeSessionCache.valid && sHomeSessionCache.generation == sHomeSessionGeneration) {
    sHomeSessionCache.cachedBookStats = cachedBookStats;
    sHomeSessionCache.cachedBookProgress = cachedBookProgress;
    sHomeSessionCache.cachedBookChapterTitle = cachedBookChapterTitle;
    sHomeSessionCache.cachedBookPage = cachedBookPage;
    sHomeSessionCache.cachedBookTotalPages = cachedBookTotalPages;
    sHomeSessionCache.cachedBookStatsValid = cachedBookStatsValid;
    sHomeSessionCache.cachedBookChapterValid = cachedBookChapterValid;
    sHomeSessionCache.cachedBookPageValid = cachedBookPageValid;
  }

  if (initialMenuItem != HomeMenuItem::NONE) {
    const bool includeContinueReading = metrics.homeContinueReadingInMenu && !recentBooks.empty();
    const auto menuItems =
        buildSelectableHomeMenuItems(hasReadingStats, hasBookmarks, hasClippings, includeContinueReading);
    const int menuIndex = findMenuActionIndex(menuItems, homeActionForInitialMenuItem(initialMenuItem));
    if (menuIndex >= 0) {
      selectorIndex = getHomeMenuSelectionOffset(recentBooks) + menuIndex;
    }
  }

  requestUpdate();
}

int HomeActivity::getHighlightedBookIndex() const {
  if (recentBooks.empty()) {
    return -1;
  }

  const int visibleBookCount = getVisibleRecentBookCount();
  const int highlightedBookIdx = (selectorIndex < visibleBookCount) ? selectorIndex : 0;
  return std::clamp(highlightedBookIdx, 0, visibleBookCount - 1);
}

int HomeActivity::getVisibleRecentBookCount() const { return ::getVisibleRecentBookCount(recentBooks); }

bool HomeActivity::canSwapHomeBook() const {
  return UITheme::getInstance().getMetrics().homeRecentBooksCount == 1 && recentBooks.size() > 1;
}

void HomeActivity::showNextRecentBookOnHome() {
  if (!canSwapHomeBook()) {
    return;
  }

  std::rotate(recentBooks.begin(), recentBooks.begin() + 1, recentBooks.end());
  selectorIndex = 0;
  invalidateBookStatsCache();
  updateHighlightedBookContext();
  invalidateCoverCache();
  requestUpdate();
}

std::string HomeActivity::getCurrentBookPath() const {
  const int idx = getHighlightedBookIndex();
  return idx >= 0 ? recentBooks[idx].path : std::string{};
}

std::string HomeActivity::getCurrentBookTitle() const {
  const int idx = getHighlightedBookIndex();
  return idx >= 0 ? recentBooks[idx].title : std::string{};
}

std::unique_ptr<Activity> HomeActivity::createFrontlightReadingStatsActivity() {
  const std::string path = APP_STATE.openEpubPath;
  const bool validEpub = FsHelpers::hasEpubExtension(path) && Storage.exists(path.c_str());
  std::string title = tr(STR_READING_STATS);
  float progress = -1.0f;
  if (validEpub) {
    const auto recent = std::find_if(recentBooks.begin(), recentBooks.end(),
                                     [&path](const RecentBook& book) { return book.path == path; });
    if (recent != recentBooks.end()) {
      title = recent->title;
      progress = RecentBookProgress::loadCachedEpubPercent(*recent);
    } else {
      const size_t slash = path.find_last_of('/');
      title = slash == std::string::npos ? path : path.substr(slash + 1);
    }
  }
  const std::string cachePath = validEpub ? Epub::cachePathForFilePath(path, "/.crosspoint") : std::string{};
  const bool showBookStats = validEpub && BookStatsTracking::isEnabled(cachePath);
  const BookReadingStats bookStats = showBookStats ? BookReadingStats::load(cachePath) : BookReadingStats{};
  if (!SETTINGS.shouldTrackReadingStats()) return {};
  if (!showBookStats) {
    title = tr(STR_READING_STATS);
    progress = -1.0f;
  }
  const GlobalReadingStats deviceStats = GlobalReadingStats::load();
  auto activity = GlobalReadingStats::hasSyncedStats()
                      ? makeUniqueNoThrow<BookStatsActivity>(
                            renderer, mappedInput, title, showBookStats ? cachePath : std::string{}, bookStats,
                            progress, false, 0, deviceStats, GlobalReadingStats::loadAggregated(deviceStats))
                      : makeUniqueNoThrow<BookStatsActivity>(renderer, mappedInput, title,
                                                             showBookStats ? cachePath : std::string{}, bookStats,
                                                             progress, false, 0, deviceStats);
  if (activity && showBookStats) activity->setSyncBookPath(path);
  return activity;
}

void HomeActivity::onFrontlightPanelOpened() {
  insetsBeforeFrontlightPanel = renderer.getViewableInsets();
  themeBeforeFrontlightPanel = SETTINGS.uiTheme;
  scaleBeforeFrontlightPanel = SETTINGS.uiScale;
  filenameFontBeforeFrontlightPanel = filenameFontSystem.fingerprint();
  statusSizeBeforeFrontlightPanel = SETTINGS.displayStatusBarTextSize;
  // Save the selection before changed theme metrics can reinterpret its index.
  initialBookPath = getCurrentBookPath();
}

void HomeActivity::onFrontlightPanelClosed() {
  if (themeBeforeFrontlightPanel != SETTINGS.uiTheme || scaleBeforeFrontlightPanel != SETTINGS.uiScale ||
      filenameFontBeforeFrontlightPanel != filenameFontSystem.fingerprint() ||
      statusSizeBeforeFrontlightPanel != SETTINGS.displayStatusBarTextSize ||
      insetsBeforeFrontlightPanel != renderer.getViewableInsets()) {
    // Drawer Settings keeps Home alive. Recreate its theme-specific controls,
    // cover snapshots and thumbnail loading state through the normal lifecycle.
    // ActivityManager owns the replacement; its heavy caches allocate onEnter,
    // after the outgoing Home has released its buffers in onExit.
    auto home = makeUniqueNoThrow<HomeActivity>(renderer, mappedInput, HomeMenuItem::NONE, HalDisplay::FAST_REFRESH,
                                                initialBookPath);
    if (home) {
      activityManager.replaceActivity(std::move(home));
      return;
    }
    LOG_ERR("HOME", "Cannot rebuild Home after layout change");
  }
  globalStats = GlobalReadingStats::load();
  showAllDevicesStats = GlobalReadingStats::hasSyncedStats();
  allDevicesGlobalStats = showAllDevicesStats ? GlobalReadingStats::loadAggregated(globalStats) : globalStats;
  invalidateBookStatsCache();
  updateHighlightedBookContext();
  requestUpdate();
}

void HomeActivity::updateHighlightedBookContext(const bool allowChapterTitleRead) {
  currentBookStats = BookReadingStats{};
  currentBookProgressPercent = -1.0f;
  currentBookChapterTitle.clear();
  uint32_t currentBookPage = 0;
  uint32_t currentBookTotalPages = 0;

  const int idx = getHighlightedBookIndex();
  const bool canCache = idx >= 0 && idx < kMaxCachedBooks;
  if (idx >= 0) {
    const RecentBook& book = recentBooks[idx];
    filenameFontSystem.ensureLoadedIfHasCjk(renderer, book.title.c_str());
    filenameFontSystem.ensureLoadedIfHasCjk(renderer, book.author.c_str());
    const bool isEpub = FsHelpers::hasEpubExtension(book.path);
    const bool loadChapterTitle = isDashboardTheme() || isEditorialTheme();
    if (canCache) {
      if (!cachedBookStatsValid[idx]) {
        cachedBookStats[idx] =
            SETTINGS.shouldTrackReadingStats() ? loadRecentBookStats(book) : BookReadingStats{};
        cachedBookProgress[idx] = loadRecentBookProgress(book);
        cachedBookStatsValid[idx] = true;
      }
      currentBookStats = visibleRecentBookStats(book, cachedBookStats[idx]);
      currentBookProgressPercent = cachedBookProgress[idx];
      if (allowChapterTitleRead && loadChapterTitle && isEpub) {
        if (!cachedBookChapterValid[idx]) {
          cachedBookChapterTitle[idx] = loadEpubHighlightedChapterTitle(book);
          cachedBookChapterValid[idx] = true;
        }
        currentBookChapterTitle = cachedBookChapterTitle[idx];
      }
      if (isEditorialTheme()) {
        if (!cachedBookPageValid[idx]) {
          loadRecentBookPageProgress(book, currentBookProgressPercent, cachedBookPage[idx],
                                     cachedBookTotalPages[idx]);
          cachedBookPageValid[idx] = true;
        }
        currentBookPage = cachedBookPage[idx];
        currentBookTotalPages = cachedBookTotalPages[idx];
      }
    } else {
      currentBookStats = SETTINGS.shouldTrackReadingStats() ? loadRecentBookStats(book) : BookReadingStats{};
      currentBookProgressPercent = loadRecentBookProgress(book);
      if (isEpub && allowChapterTitleRead && loadChapterTitle) {
        currentBookChapterTitle = loadEpubHighlightedChapterTitle(book);
      }
      if (isEditorialTheme()) {
        loadRecentBookPageProgress(book, currentBookProgressPercent, currentBookPage, currentBookTotalPages);
      }
    }
  }
  EditorialTheme::setPageProgress(currentBookPage, currentBookTotalPages);
  home_launcher::setCurrentBookPages(currentBookPage, currentBookTotalPages);

  hasReadingStats =
      SETTINGS.shouldTrackReadingStats() && (hasAnyBookStats(currentBookStats) || hasAnyGlobalStats(globalStats) ||
                                             (showAllDevicesStats && hasAnyGlobalStats(allDevicesGlobalStats)));
}

void HomeActivity::onExit() {
  Activity::onExit();

  freeCoverBuffer();
}

bool HomeActivity::storeCoverBuffer() {
  // render() must have already set the cover rect; without it we'd be back to
  // cloning the whole framebuffer.
  if (coverRectW <= 0 || coverRectH <= 0) return false;
  freeCoverBuffer();
  const size_t needed = renderer.getRegionByteSize(coverRectX, coverRectY, coverRectW, coverRectH);
  if (needed == 0) return false;
  if (psramHeapAvailable()) {
    coverBuffer = static_cast<uint8_t*>(heap_caps_malloc(needed, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  } else {
    if (ESP.getFreeHeap() < needed || ESP.getMaxAllocHeap() < needed) {
      LOG_DBG("HOME", "Skipping cover buffer cache (%zu bytes, free=%u, maxAlloc=%u)", needed, ESP.getFreeHeap(),
              ESP.getMaxAllocHeap());
      return false;
    }
    coverBuffer = static_cast<uint8_t*>(malloc(needed));
  }
  if (!coverBuffer) {
    LOG_ERR("HOME", "OOM: cover buffer (%u bytes)", (unsigned)needed);
    return false;
  }
  coverBufferSize = needed;
  if (!renderer.copyRegionToBuffer(coverRectX, coverRectY, coverRectW, coverRectH, coverBuffer, coverBufferSize)) {
    free(coverBuffer);
    coverBuffer = nullptr;
    coverBufferSize = 0;
    return false;
  }
  coverBufferInverted = SETTINGS.screenInverted != 0;
  if (psramHeapAvailable()) {
    if (sHomeSessionCache.coverBufferSize < coverBufferSize) {
      free(sHomeSessionCache.coverBuffer);
      sHomeSessionCache.coverBuffer =
          static_cast<uint8_t*>(heap_caps_malloc(coverBufferSize, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
      sHomeSessionCache.coverBufferSize = sHomeSessionCache.coverBuffer ? coverBufferSize : 0;
    }
    if (sHomeSessionCache.coverBuffer && sHomeSessionCache.coverBufferSize >= coverBufferSize) {
      memcpy(sHomeSessionCache.coverBuffer, coverBuffer, coverBufferSize);
      sHomeSessionCache.coverRectX = coverRectX;
      sHomeSessionCache.coverRectY = coverRectY;
      sHomeSessionCache.coverRectW = coverRectW;
      sHomeSessionCache.coverRectH = coverRectH;
      sHomeSessionCache.coverInverted = coverBufferInverted;
      sHomeSessionCache.coverTheme = SETTINGS.uiTheme;
      sHomeSessionCache.coverWallpaperMode = SETTINGS.desktopWallpaperMode;
      sHomeSessionCache.coverUiScale = SETTINGS.uiScale;
      sHomeSessionCache.coverOrientation = static_cast<uint8_t>(renderer.getOrientation());
      sHomeSessionCache.coverScreenW = renderer.getScreenWidth();
      sHomeSessionCache.coverScreenH = renderer.getScreenHeight();
      if (!recentBooks.empty() && selectorIndex >= 0 && selectorIndex < static_cast<int>(recentBooks.size())) {
        sHomeSessionCache.coverBookPath = recentBooks[selectorIndex].path;
        sHomeSessionCache.coverBookCoverPath = recentBooks[selectorIndex].coverBmpPath;
      } else {
        sHomeSessionCache.coverBookPath.clear();
        sHomeSessionCache.coverBookCoverPath.clear();
      }
      sHomeSessionCache.coverValid = true;
    }
  }
  return true;
}

bool HomeActivity::restoreCoverBuffer() {
  if (coverBuffer && coverRectW > 0 && coverRectH > 0) {
    return renderer.copyBufferToRegion(coverRectX, coverRectY, coverRectW, coverRectH, coverBuffer, coverBufferSize);
  }
  if (!sHomeSessionCache.coverValid || !sHomeSessionCache.coverBuffer || sHomeSessionCache.coverRectW <= 0 ||
      sHomeSessionCache.coverRectH <= 0) {
    return false;
  }
  const bool darkModeEnabled = SETTINGS.screenInverted != 0;
  if (sHomeSessionCache.coverInverted != darkModeEnabled || sHomeSessionCache.coverTheme != SETTINGS.uiTheme ||
      sHomeSessionCache.coverWallpaperMode != SETTINGS.desktopWallpaperMode ||
      sHomeSessionCache.coverUiScale != SETTINGS.uiScale ||
      sHomeSessionCache.coverOrientation != static_cast<uint8_t>(renderer.getOrientation()) ||
      sHomeSessionCache.coverScreenW != renderer.getScreenWidth() ||
      sHomeSessionCache.coverScreenH != renderer.getScreenHeight()) {
    return false;
  }
  std::string currentPath;
  std::string currentCoverPath;
  if (!recentBooks.empty() && selectorIndex >= 0 && selectorIndex < static_cast<int>(recentBooks.size())) {
    currentPath = recentBooks[selectorIndex].path;
    currentCoverPath = recentBooks[selectorIndex].coverBmpPath;
  }
  if (sHomeSessionCache.coverBookPath != currentPath || sHomeSessionCache.coverBookCoverPath != currentCoverPath) {
    return false;
  }
  if (!renderer.copyBufferToRegion(sHomeSessionCache.coverRectX, sHomeSessionCache.coverRectY,
                                   sHomeSessionCache.coverRectW, sHomeSessionCache.coverRectH,
                                   sHomeSessionCache.coverBuffer, sHomeSessionCache.coverBufferSize)) {
    return false;
  }
  coverRendered = true;
  return true;
}

void HomeActivity::freeCoverBuffer() {
  if (coverBuffer) {
    free(coverBuffer);
    coverBuffer = nullptr;
  }
  coverBufferSize = 0;
  coverBufferStored = false;
}

void HomeActivity::invalidateCoverCache() {
  coverRendered = false;
  freeCoverBuffer();
  sHomeSessionCache.coverValid = false;
}

void HomeActivity::invalidatePolarityMismatchedCaches() {
  const bool darkModeEnabled = SETTINGS.screenInverted != 0;
  if (coverBufferStored && coverBufferInverted != darkModeEnabled) {
    invalidateCoverCache();
  }
}

void HomeActivity::loop() {
  if (quickActionsLongPowerHandled) {
    if (!mappedInput.isPressed(MappedInputManager::Button::Power)) {
      quickActionsLongPowerHandled = false;
    }
    return;
  }

  if (SETTINGS.longPwrBtn == CrossPointSettings::SHORT_PWRBTN::QUICK_ACTIONS &&
      mappedInput.isPressed(MappedInputManager::Button::Power) &&
      mappedInput.getHeldTime() >= SETTINGS.getPowerButtonLongPressDuration()) {
    quickActionsLongPowerHandled = true;
    handleShortcutAction(CrossPointSettings::SHORT_PWRBTN::QUICK_ACTIONS);
    return;
  }

  if (quickActionsPopup.handleInput(mappedInput, [this] { requestUpdate(); })) return;

  // 1) Home / Menu key (e.g. Orange button on Metalio 4) opens Settings while on Home screen
#if FREEINK_DEVICE_METALIO_EINK4
  if (BoardConfig::isMetalioEInk4() && (mappedInput.wasHomeGesture() || mappedInput.wasReaderMenuHold())) {
    onSettingsOpen();
    return;
  }
#endif

  // 2) Tapping the top status bar / header area on ANY theme opens Settings
  if (mappedInput.hasTouchHardware() && !minimalMenuOpen) {
    const int touchTopH =
        std::max(UITheme::getTopStatusBarY(renderer) + UITheme::getDisplayStatusBarTextHeight(renderer) + 4, 28);
    int tapX = 0, tapY = 0;
    int btnId = -1;
    if (mappedInput.wasScreenTapped(tapX, tapY) && tapY >= 0 && tapY <= touchTopH &&
        !TouchRegistry::getInstance().hitTest(tapX, tapY, TouchRegistry::Kind::Button, btnId)) {
      onSettingsOpen();
      return;
    }
  }

  // 3) Global swipe down on non-Control-Center boards opens Settings; boards with
  // a top-edge Control Center swipe (e.g. Metalio E-Ink 4, X4 Pro) reserve it
  // for ActivityManager::openFrontlightPanel().
  if (!mappedInput.hasHomeKey() && mappedInput.wasSwipe() == MappedInputManager::SwipeDir::Down) {
    onSettingsOpen();
    return;
  }

  if (SETTINGS.uiTheme == CrossPointSettings::UI_THEME::LIBRARY_CARD ||
      SETTINGS.uiTheme == CrossPointSettings::UI_THEME::AFTERNOON_SUN) {
    static uint32_t lastClockPollMs = 0;
    const uint32_t nowMs = millis();
    if (lastClockPollMs == 0) {
      lastClockPollMs = nowMs;
    } else if (nowMs - lastClockPollMs >= 60000U) {
      lastClockPollMs = nowMs;
      requestUpdate();
    }
  }

  if (usesMinimalHomeInteraction()) {
    const int pressedFrontButton = mappedInput.getPressedFrontButton();
    const int releasedFrontButton = mappedInput.getReleasedFrontButton();

    if (minimalSuppressInitialFrontRelease) {
      if (releasedFrontButton >= 0) {
        minimalSuppressInitialFrontRelease = false;
        return;
      }
      if (isAnyFrontButtonPressed(mappedInput)) {
        return;
      }
      minimalSuppressInitialFrontRelease = false;
    }

    if (homeBookSwapLongPressHandled) {
      if (releasedFrontButton == HalGPIO::BTN_BACK || !mappedInput.isFrontButtonPressed(HalGPIO::BTN_BACK)) {
        homeBookSwapLongPressHandled = false;
      }
      return;
    }

    if (minimalMenuOpen) {
      const auto menuItems = buildMinimalMenuItems(hasReadingStats, hasBookmarks, hasClippings);
      const int menuCount = static_cast<int>(menuItems.size());
      if (menuCount <= 0) {
        minimalMenuOpen = false;
        minimalHomeNavIndex = -1;
        requestUpdate();
        return;
      }

      if (minimalMenuIndex >= menuCount) {
        minimalMenuIndex = menuCount - 1;
      }

      auto activateMinimalMenuAction = [this, &menuItems]() {
        switch (menuItems[minimalMenuIndex].action) {
          case HomeMenuAction::BrowseFiles:
            onFileBrowserOpen();
            break;
          case HomeMenuAction::Library:
            onLibraryOpen();
            break;
          case HomeMenuAction::ReadingStats:
            onReadingStatsOpen();
            break;
          case HomeMenuAction::Bookmarks:
            onSavedItemsOpen();
            break;
          case HomeMenuAction::FileTransfer:
            onFileTransferOpen();
            break;
          case HomeMenuAction::ContinueReading:
            break;
          case HomeMenuAction::Settings:
            onSettingsOpen();
            break;
        }
      };

      int touchedMenuIndex = -1;
      if (mappedInput.wasItemTouchedDown(touchedMenuIndex) && touchedMenuIndex >= 0 && touchedMenuIndex < menuCount) {
        if (minimalMenuIndex != touchedMenuIndex) {
          minimalMenuIndex = touchedMenuIndex;
          requestUpdate();
        }
        return;
      }
      if (mappedInput.wasItemTapped(touchedMenuIndex) && touchedMenuIndex >= 0 && touchedMenuIndex < menuCount) {
        minimalMenuIndex = touchedMenuIndex;
        activateMinimalMenuAction();
        return;
      }

      int touchX = 0;
      int touchY = 0;
      if (mappedInput.wasScreenTouchDown(touchX, touchY) &&
          !containsPoint(MinimalTheme::buttonMenuPanelRect(renderer, menuCount), touchX, touchY)) {
        mappedInput.suppressCurrentTouchContact();
        minimalMenuOpen = false;
        minimalHomeNavIndex = -1;
        requestUpdate();
        return;
      }

      buttonNavigator.onPreviousPress([this, menuCount] {
        minimalMenuIndex = ButtonNavigator::previousIndex(minimalMenuIndex, menuCount);
        requestUpdate();
      });
      buttonNavigator.onNextPress([this, menuCount] {
        minimalMenuIndex = ButtonNavigator::nextIndex(minimalMenuIndex, menuCount);
        requestUpdate();
      });
      if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
        minimalMenuOpen = false;
        minimalHomeNavIndex = -1;
        requestUpdate();
        return;
      }
      if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
        activateMinimalMenuAction();
      }
      return;
    }

    switch (mappedInput.wasSwipe()) {
      case MappedInputManager::SwipeDir::Down:
        minimalHomeNavIndex = 2;
        onSettingsOpen();
        return;
      case MappedInputManager::SwipeDir::Right:
        minimalHomeNavIndex = 1;
        onMinimalBrowseOpen();
        return;
      case MappedInputManager::SwipeDir::Up:
        minimalHomeNavIndex = 0;
        minimalMenuOpen = true;
        minimalMenuIndex = 0;
        requestUpdate();
        return;
      case MappedInputManager::SwipeDir::Left:
        if (mappedInput.hasTouch() && canSwapHomeBook()) {
          showNextRecentBookOnHome();
          return;
        }
        break;
      case MappedInputManager::SwipeDir::None:
        break;
    }

    if (canSwapHomeBook() && mappedInput.isFrontButtonPressed(HalGPIO::BTN_BACK) &&
        mappedInput.getHeldTime() >= HOME_BOOK_SWAP_LONG_PRESS_MS) {
      homeBookSwapLongPressHandled = true;
      showNextRecentBookOnHome();
      return;
    }

    const int homeNavCount =
        (isDesktopTheme() && mappedInput.hasTouch() && !deviceUsesFrontButtonHints(gpio))
            ? 4
            : minimalHomeNavCount(!recentBooks.empty());
    if (minimalHomeNavIndex >= homeNavCount) {
      minimalHomeNavIndex = homeNavCount - 1;
    }

    // Touch readers do not show the front-button hints, so let Up/Down cycle
    // recent books, or open continue reading if only one book exists.
    if (mappedInput.hasTouch()) {
      if (mappedInput.wasPressed(MappedInputManager::Button::Up) ||
          mappedInput.wasPressed(MappedInputManager::Button::Down)) {
        if (canSwapHomeBook()) {
          showNextRecentBookOnHome();
          return;
        }
        if (!recentBooks.empty()) {
          onContinueReading();
          return;
        }
      }
    }

    auto activateMinimalHomeNav = [this](int index) {
      switch (index) {
        case 0:
          minimalMenuOpen = true;
          minimalMenuIndex = 0;
          requestUpdate();
          break;
        case 1:
          if (isDesktopTheme() && mappedInput.hasTouch() && !deviceUsesFrontButtonHints(gpio)) {
            if (SETTINGS.isLibraryFileBrowserSwapped())
              onFileBrowserOpen();
            else
              onLibraryOpen();
          } else {
            onMinimalBrowseOpen();
          }
          break;
        case 2:
          onSettingsOpen();
          break;
        case 3:
          if (isDesktopTheme() && mappedInput.hasTouch() && !deviceUsesFrontButtonHints(gpio)) {
            if (SETTINGS.isLibraryFileBrowserSwapped())
              onLibraryOpen();
            else
              onFileBrowserOpen();
          } else {
            onContinueReading();
          }
          break;
      }
    };

    int touchedHomeNav = -1;
    if (mappedInput.wasItemTouchedDown(touchedHomeNav) && touchedHomeNav >= 0 && touchedHomeNav < homeNavCount) {
      if (minimalHomeNavIndex != touchedHomeNav) {
        minimalHomeNavIndex = touchedHomeNav;
        requestUpdate();
      }
      return;
    }
    int touchedBookIndex = -1;
    if (mappedInput.wasCoverTouchedDown(touchedBookIndex) && touchedBookIndex >= 0 && !recentBooks.empty()) {
      if (minimalHomeNavIndex != 3) {
        minimalHomeNavIndex = 3;
        requestUpdate();
      }
      return;
    }
    if (mappedInput.wasItemTapped(touchedHomeNav) && touchedHomeNav >= 0 && touchedHomeNav < homeNavCount) {
      minimalHomeNavIndex = touchedHomeNav;
      activateMinimalHomeNav(minimalHomeNavIndex);
      return;
    }
    if (mappedInput.wasCoverTapped(touchedBookIndex) && touchedBookIndex >= 0 && !recentBooks.empty()) {
      minimalHomeNavIndex = 3;
      onContinueReading();
      return;
    }

    if (releasedFrontButton == HalGPIO::BTN_BACK) {
      minimalHomeNavIndex = 0;
      activateMinimalHomeNav(minimalHomeNavIndex);
      return;
    }
    if (releasedFrontButton == HalGPIO::BTN_CONFIRM) {
      minimalHomeNavIndex = 1;
      activateMinimalHomeNav(minimalHomeNavIndex);
      return;
    }
    if (releasedFrontButton == HalGPIO::BTN_LEFT) {
      minimalHomeNavIndex = 2;
      activateMinimalHomeNav(minimalHomeNavIndex);
      return;
    }
    if (releasedFrontButton == HalGPIO::BTN_RIGHT) {
      if (!recentBooks.empty()) {
        minimalHomeNavIndex = 3;
        activateMinimalHomeNav(minimalHomeNavIndex);
      }
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      onContinueReading();
      return;
    }
    return;
  }

  const int previousHighlightedBookIdx = getHighlightedBookIndex();
  const int visibleBookCount = getVisibleRecentBookCount();

  if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    backPressSeen = true;
  }

  // Minimal and Dashboard already returned through their dedicated home
  // interaction path above. On other themes, Back opens the most recent book.
  // Requiring a press observed on Home ignores the stale release that can
  // arrive after Back closed the previous activity.
  if (mappedInput.wasReleased(MappedInputManager::Button::Back) && backPressSeen && !recentBooks.empty()) {
    onContinueReading();
    return;
  }

  auto activateHomeMenuAction = [this](const HomeMenuAction action) {
    switch (action) {
      case HomeMenuAction::BrowseFiles:
        onFileBrowserOpen();
        break;
      case HomeMenuAction::ContinueReading:
        onContinueReading();
        break;
      case HomeMenuAction::Library:
        onLibraryOpen();
        break;
      case HomeMenuAction::ReadingStats:
        onReadingStatsOpen();
        break;
      case HomeMenuAction::Bookmarks:
        onSavedItemsOpen();
        break;
      case HomeMenuAction::FileTransfer:
        onFileTransferOpen();
        break;
      case HomeMenuAction::Settings:
        onSettingsOpen();
        break;
    }
  };

  auto activateSelectedHomeItem = [this, visibleBookCount, &activateHomeMenuAction]() {
    const auto& metrics = UITheme::getInstance().getMetrics();
    if (!metrics.homeContinueReadingInMenu && selectorIndex < visibleBookCount) {
      onSelectBook(recentBooks[selectorIndex].path);
      return;
    }

    auto menuItems = buildSelectableHomeMenuItems(hasReadingStats, hasBookmarks, hasClippings,
                                                  metrics.homeContinueReadingInMenu && !recentBooks.empty());
    const int menuSelectedIndex = selectorIndex - getHomeMenuSelectionOffset(recentBooks);
    if (menuSelectedIndex < 0 || menuSelectedIndex >= static_cast<int>(menuItems.size())) {
      return;
    }

    activateHomeMenuAction(menuItems[menuSelectedIndex].action);
  };

  if (homeBookSwapLongPressHandled) {
    if (!mappedInput.isPressed(MappedInputManager::Button::Confirm)) {
      homeBookSwapLongPressHandled = false;
    }
    return;
  }

  if (canSwapHomeBook() && mappedInput.isPressed(MappedInputManager::Button::Confirm) &&
      mappedInput.getHeldTime() >= HOME_BOOK_SWAP_LONG_PRESS_MS) {
    homeBookSwapLongPressHandled = true;
    showNextRecentBookOnHome();
    return;
  }

  {
    const auto& metrics = UITheme::getInstance().getMetrics();
    const auto menuItems = buildSelectableHomeMenuItems(hasReadingStats, hasBookmarks, hasClippings,
                                                        metrics.homeContinueReadingInMenu && !recentBooks.empty());
    auto handleTouch = [&](const bool activate) {
      int touchedBookIndex = -1;
      if (activate ? mappedInput.wasCoverTapped(touchedBookIndex) : mappedInput.wasCoverTouchedDown(touchedBookIndex)) {
        if (touchedBookIndex < 0 || touchedBookIndex >= visibleBookCount) return false;
        const int previousSelectorIndex = selectorIndex;
        selectorIndex = metrics.homeContinueReadingInMenu ? 0 : touchedBookIndex;
        if (activate) {
          activateSelectedHomeItem();
        } else if (selectorIndex != previousSelectorIndex) {
          requestUpdate();
        }
        return true;
      }

      int touchedMenuIndex = -1;
      if (activate ? mappedInput.wasItemTapped(touchedMenuIndex) : mappedInput.wasItemTouchedDown(touchedMenuIndex)) {
        if (touchedMenuIndex < 0 || touchedMenuIndex >= static_cast<int>(menuItems.size())) return false;
        const int previousSelectorIndex = selectorIndex;
        selectorIndex = getHomeMenuSelectionOffset(recentBooks) + touchedMenuIndex;
        if (activate) {
          activateSelectedHomeItem();
        } else if (selectorIndex != previousSelectorIndex) {
          requestUpdate();
        }
        return true;
      }
      return false;
    };

    if (handleTouch(/*activate=*/false)) {
      return;
    }
    if (handleTouch(/*activate=*/true)) {
      return;
    }

    const int menuCount = getMenuItemCount();
    buttonNavigator.onNext([this, menuCount] {
      selectorIndex = ButtonNavigator::nextIndex(selectorIndex, menuCount);
      requestUpdate();
    });
    buttonNavigator.onPrevious([this, menuCount] {
      selectorIndex = ButtonNavigator::previousIndex(selectorIndex, menuCount);
      requestUpdate();
    });
  }

  if (getHighlightedBookIndex() != previousHighlightedBookIdx) {
    updateHighlightedBookContext();
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    activateSelectedHomeItem();
  }
}

bool HomeActivity::handleShortcutAction(const CrossPointSettings::SHORT_PWRBTN action) {
  if (action == CrossPointSettings::SHORT_PWRBTN::FILE_BROWSER) {
    onFileBrowserOpen();
    return true;
  }

  if (action != CrossPointSettings::SHORT_PWRBTN::QUICK_ACTIONS) {
    return false;
  }

  if (quickActionsLongPowerHandled && mappedInput.wasReleased(MappedInputManager::Button::Power)) {
    quickActionsLongPowerHandled = false;
    return true;
  }

  QuickActions::showConfiguredPopup(
      quickActionsPopup, [this] { requestUpdate(); },
      [this](const auto selectedAction) {
        if (selectedAction == CrossPointSettings::SHORT_PWRBTN::FORCE_REFRESH) {
          // OptionPopup has already dismissed itself. Repaint Home before flushing
          // so the full refresh cannot preserve the popup in the panel image.
          initialRefreshMode = HalDisplay::FULL_REFRESH;
          requestUpdate();
          return;
        }
        dispatchShortcutAction(selectedAction);
      },
      [](const auto selectedAction) {
        return isPowerButtonActionAvailableOutsideReader(selectedAction) ||
               selectedAction == CrossPointSettings::SHORT_PWRBTN::FILE_BROWSER;
      });
  return true;
}

void HomeActivity::render(RenderLock&&) {
  if (quickActionsPopup.processRender(renderer, mappedInput)) {
    return;
  }

  invalidatePolarityMismatchedCaches();

  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const int homeTop = metrics.homeTopPadding + UITheme::getHeaderRect(renderer, 0).y - metrics.topPadding;
  const auto displayHomeBuffer = [this] {
    renderer.displayBuffer(initialRefreshMode);
    initialRefreshMode = HalDisplay::FAST_REFRESH;
  };

  if (usesMinimalHomeInteraction()) {
    renderer.clearScreen();

    if (minimalMenuOpen) {
      GUI.drawHeader(renderer, UITheme::getHeaderRect(renderer, metrics.homeTopPadding), nullptr);
      const auto menuItems = buildMinimalMenuItems(hasReadingStats, hasBookmarks, hasClippings);
      GUI.drawButtonMenu(
          renderer, Rect{safe.x, homeTop, safe.width, std::max(0, safe.y + safe.height - homeTop)},
          static_cast<int>(menuItems.size()), minimalMenuIndex,
          [&menuItems](int index) { return menuItems[index].label; },
          [&menuItems](int index) { return menuItems[index].icon; });
      if (showMinimalHomeButtonHints(mappedInput)) {
        const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), tr(STR_SELECT),
                                                  tr(STR_DIR_UP), tr(STR_DIR_DOWN), DockAction::Back,
                                                  DockAction::Confirm, DockAction::Up, DockAction::Down);
        GUI.drawButtonHints(renderer, labels);
      }
      displayHomeBuffer();
      return;
    }

    bool bufferRestored = restoreCoverBuffer();
    if (!isEditorialTheme()) {
      GUI.drawHeader(renderer, UITheme::getHeaderRect(renderer, metrics.homeTopPadding), nullptr);
    }

    int safeTop = 0, safeRight = 0, safeBottom = 0, safeLeft = 0;
    renderer.getOrientedViewableTRBL(&safeTop, &safeRight, &safeBottom, &safeLeft);
    const Rect editorialSafeRect{safeLeft, safeTop, std::max(1, renderer.getScreenWidth() - safeLeft - safeRight),
                                 std::max(1, renderer.getScreenHeight() - safeTop - safeBottom)};
    const Rect coverTargetRect =
        isEditorialTheme() ? editorialSafeRect : Rect{safe.x, homeTop, safe.width, metrics.homeCoverTileHeight};
    const Rect cachedCoverRect =
        isEditorialTheme() ? EditorialTheme::coverHeroRect(renderer, coverTargetRect) : coverTargetRect;
    coverRectX = cachedCoverRect.x;
    coverRectY = cachedCoverRect.y;
    coverRectW = cachedCoverRect.width;
    coverRectH = cachedCoverRect.height;

    DesktopTheme::setContinueCardFocused(isDesktopTheme() && minimalHomeNavIndex == 3);
    EditorialTheme::setNavSelection(minimalHomeNavIndex);
    GUI.drawRecentBookCover(renderer, coverTargetRect, recentBooks, selectorIndex, coverRendered, coverBufferStored,
                            bufferRestored, std::bind(&HomeActivity::storeCoverBuffer, this),
                            (isDashboardTheme() || isDesktopTheme() || isEditorialTheme() ||
                             hasAnyBookStats(currentBookStats))
                                ? &currentBookStats
                                : nullptr,
                            currentBookProgressPercent, &globalStats, currentBookChapterTitle.c_str());

    const int homeNavCount = minimalHomeNavCount(!recentBooks.empty());
    if (minimalHomeNavIndex >= homeNavCount) {
      minimalHomeNavIndex = homeNavCount - 1;
    }
    if (!isEditorialTheme() && showMinimalHomeButtonHints(mappedInput)) {
      MinimalTheme::drawDefaultHomeBottomDock(renderer, minimalHomeNavIndex, !recentBooks.empty());
    }

    if (isDesktopTheme() && DesktopTheme::hasPendingWallpaperGrayscale()) {
      DesktopTheme::displayHomeWithGrayscale(renderer, initialRefreshMode,
                                             Rect{safe.x, homeTop, safe.width, metrics.homeCoverTileHeight});
      initialRefreshMode = HalDisplay::FAST_REFRESH;
    } else {
      displayHomeBuffer();
    }

    if (!recentsLoaded && !recentsLoading) {
      recentsLoading = true;
      loadRecentCovers(metrics.homeCoverHeight);
    }
    return;
  }

  renderer.clearScreen();
  bool bufferRestored = restoreCoverBuffer();

  auto menuItems = buildSelectableHomeMenuItems(hasReadingStats, hasBookmarks, hasClippings,
                                                metrics.homeContinueReadingInMenu && !recentBooks.empty());
  int homeCoverTileHeight = metrics.homeCoverTileHeight;
  if (SETTINGS.uiTheme == CrossPointSettings::UI_THEME::CLASSIC) {
    // Keep the four always-present actions clear of the button-hint strip on
    // shorter displays; any optional actions paginate below them.
    const int menuRows = std::min(4, static_cast<int>(menuItems.size()));
    const int requiredMenuHeight =
        metrics.verticalSpacing + menuRows * metrics.menuRowHeight + std::max(0, menuRows - 1) * metrics.menuSpacing;
    const int maxCoverHeight = safe.y + safe.height - homeTop - metrics.homeMenuTopOffset - requiredMenuHeight;
    homeCoverTileHeight = std::clamp(maxCoverHeight, 0, metrics.homeCoverTileHeight);
  }

  GUI.drawHeader(renderer, UITheme::getHeaderRect(renderer, metrics.homeTopPadding),
                 metrics.homeContinueReadingInMenu && !recentBooks.empty() ? recentBooks[0].title.c_str() : nullptr,
                 nullptr, false, true, true);

  // Record the tile rect so storeCoverBuffer (called from the theme) knows
  // which sub-region of the framebuffer to snapshot. ~16 KB in Portrait
  // instead of the 48 KB full framebuffer the previous bind captured.
  coverRectX = safe.x;
  coverRectY = homeTop;
  coverRectW = safe.width;
  coverRectH = homeCoverTileHeight;

  GUI.drawRecentBookCover(renderer, Rect{safe.x, homeTop, safe.width, homeCoverTileHeight}, recentBooks, selectorIndex,
                          coverRendered, coverBufferStored, bufferRestored,
                          std::bind(&HomeActivity::storeCoverBuffer, this),
                          hasAnyBookStats(currentBookStats) ? &currentBookStats : nullptr, currentBookProgressPercent);

  const int menuStartY = homeTop + homeCoverTileHeight + metrics.homeMenuTopOffset;
  const int menuEndY = safe.y + safe.height;
  const int menuHeight = std::max(0, menuEndY - menuStartY);

  const int menuSelectedIndex = selectorIndex - getHomeMenuSelectionOffset(recentBooks);
  GUI.drawButtonMenu(
      renderer, Rect{safe.x, menuStartY, safe.width, menuHeight}, static_cast<int>(menuItems.size()), menuSelectedIndex,
      [&menuItems](int index) { return menuItems[index].label; },
      [&menuItems](int index) { return menuItems[index].icon; });

  const char* readLabel = recentBooks.empty() ? "" : tr(STR_READ);
  const auto labels = mappedInput.mapLabels(
      readLabel, tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN),
      recentBooks.empty() ? DockAction::None : DockAction::Play, DockAction::Confirm, DockAction::Up, DockAction::Down);
  GUI.drawButtonHints(renderer, labels);

  displayHomeBuffer();

  // The panel already shows Home, so missing-thumbnail work can start now.
  // loadRecentCovers() requests its own repaint only when artwork changes;
  // repainting the identical first frame cost a full panel refresh.
  if (!recentsLoaded && !recentsLoading) {
    recentsLoading = true;
    loadRecentCovers(metrics.homeCoverHeight);
  }
}

void HomeActivity::onSelectBook(const std::string& path) { activityManager.goToReader(path, false, true); }

void HomeActivity::onMinimalBrowseOpen() {
  if (SETTINGS.isLibraryFileBrowserSwapped()) {
    onLibraryOpen();
  } else {
    onFileBrowserOpen();
  }
}

void HomeActivity::onFileBrowserOpen() { activityManager.goToFileBrowser(); }

void HomeActivity::onContinueReading() {
  if (recentBooks.empty()) return;

  onSelectBook(recentBooks[0].path);
}

void HomeActivity::onLibraryOpen() { activityManager.goToLibrary(); }

void HomeActivity::onSettingsOpen() { activityManager.goToSettings(); }

void HomeActivity::onFileTransferOpen() { activityManager.goToFileTransfer(); }


void HomeActivity::onReadingStatsOpen() {
  if (!SETTINGS.shouldTrackReadingStats()) return;
  const int highlightedBookIdx = getHighlightedBookIndex();
  std::string bookTitle =
      highlightedBookIdx >= 0 ? recentBooks[highlightedBookIdx].title : std::string(tr(STR_READING_STATS));
  const bool hasBookStats =
      highlightedBookIdx >= 0 && (FsHelpers::hasEpubExtension(recentBooks[highlightedBookIdx].path) ||
                                  FsHelpers::hasXtcExtension(recentBooks[highlightedBookIdx].path));
  std::string cachePath = hasBookStats ? getRecentBookCachePath(recentBooks[highlightedBookIdx]) : std::string{};
  const bool showBookStats = !cachePath.empty() && BookStatsTracking::isBookEnabled(cachePath);
  if (!showBookStats) {
    cachePath.clear();
    bookTitle = tr(STR_READING_STATS);
  }
  const BookReadingStats displayBookStats = showBookStats ? currentBookStats : BookReadingStats{};
  const float progress = showBookStats ? currentBookProgressPercent : -1.0f;
  const std::string syncBookPath = showBookStats ? recentBooks[highlightedBookIdx].path : std::string{};
  if (showAllDevicesStats) {
    auto stats = std::make_unique<BookStatsActivity>(renderer, mappedInput, bookTitle, cachePath, displayBookStats,
                                                     progress, false, 0, globalStats, allDevicesGlobalStats, true);
    stats->setSyncBookPath(syncBookPath);
    startActivityForResult(std::move(stats), [this](const ActivityResult& result) {
      mappedInput.suppressNextConfirmRelease();
      const auto* statsResult = std::get_if<ReadingStatsResult>(&result.data);
      if (statsResult && statsResult->changed) {
        globalStats = GlobalReadingStats::load();
        showAllDevicesStats = GlobalReadingStats::hasSyncedStats();
        allDevicesGlobalStats = showAllDevicesStats ? GlobalReadingStats::loadAggregated(globalStats) : globalStats;
        invalidateBookStatsCache();
        updateHighlightedBookContext();
      }
      requestUpdate();
    });
  } else {
    auto stats = std::make_unique<BookStatsActivity>(renderer, mappedInput, bookTitle, cachePath, displayBookStats,
                                                     progress, false, 0, globalStats, true);
    stats->setSyncBookPath(syncBookPath);
    startActivityForResult(std::move(stats), [this](const ActivityResult& result) {
      mappedInput.suppressNextConfirmRelease();
      const auto* statsResult = std::get_if<ReadingStatsResult>(&result.data);
      if (statsResult && statsResult->changed) {
        globalStats = GlobalReadingStats::load();
        showAllDevicesStats = GlobalReadingStats::hasSyncedStats();
        allDevicesGlobalStats = showAllDevicesStats ? GlobalReadingStats::loadAggregated(globalStats) : globalStats;
        invalidateBookStatsCache();
        updateHighlightedBookContext();
      }
      requestUpdate();
    });
  }
}

void HomeActivity::onSavedItemsOpen() {
  auto savedItems = makeUniqueNoThrow<SavedItemsHomeActivity>(renderer, mappedInput);
  if (!savedItems) {
    LOG_ERR("HOME", "OOM: saved items activity (%u bytes)", static_cast<unsigned>(sizeof(SavedItemsHomeActivity)));
    requestUpdate();
    return;
  }
  startActivityForResult(std::move(savedItems), [this](const ActivityResult&) { requestUpdate(); });
}
