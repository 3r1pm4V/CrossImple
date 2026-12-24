#include "ReaderActivity.h"

#include <FsHelpers.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Memory.h>

#include <limits>

#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "Epub.h"
#include "EpubReaderActivity.h"
#include "RecentBooksStore.h"
#include "ReaderUtils.h"
#include "Txt.h"
#include "TxtReaderActivity.h"
#include "Xtc.h"
#include "XtcReaderActivity.h"
#include "activities/util/BmpViewerActivity.h"
#include "activities/util/FullScreenMessageActivity.h"
#include "components/UITheme.h"

bool ReaderActivity::isXtcFile(const std::string& path) { return FsHelpers::hasXtcExtension(path); }

bool ReaderActivity::isTxtFile(const std::string& path) {
  return FsHelpers::hasTxtExtension(path) ||
         FsHelpers::hasMarkdownExtension(path);  // Treat .md as txt files (until we have a markdown reader)
}

static bool isImagePreviewFile(const std::string& path) {
  return FsHelpers::hasBmpExtension(path) || FsHelpers::hasPngExtension(path);
}

int ReaderActivity::initialRefreshCountdown() const {
  if (!allowFastInitialRefresh) return 0;

  const int refreshFrequency = SETTINGS.getRefreshFrequency();
  if (openingPopupShown) {
    return ReaderUtils::refreshCountdownAfterPopup(refreshFrequency);
  }
  return refreshFrequency > 1 ? refreshFrequency : 2;
}

bool ReaderActivity::shouldSkipRecentBookUpdate(const std::string& path) const {
  if (!allowFastInitialRefresh) return false;
  const auto& books = RECENT_BOOKS.getBooks();
  return !books.empty() && books.front().path == path;
}

ReaderActivity::EpubOpenResult ReaderActivity::loadEpub(const std::string& path) {
  EpubOpenResult result;
  if (!Storage.exists(path.c_str())) {
    LOG_ERR("READER", "File does not exist: %s", path.c_str());
    return result;
  }

  auto epub = makeUniqueNoThrow<Epub>(path, "/.crosspoint");
  if (!epub) {
    LOG_ERR("READER", "Failed to allocate EPUB object");
    result.failure = Epub::OpenFailure::OutOfMemory;
    return result;
  }
  // Resolve the book orientation before any opening notice, without changing global settings.
  result.readerSettings = EpubReaderActivity::readBookReaderSettings(*epub);
  const auto previousOrientation = renderer.getOrientation();
  const uint8_t bookOrientation = result.readerSettings.readerSettings.orientation;
  ReaderUtils::applyOrientation(
      renderer, bookOrientation < CrossPointSettings::ORIENTATION_COUNT ? bookOrientation : SETTINGS.orientation);

  // First open: building the spine/TOC index (book.bin) takes a couple of seconds. Show the
  // indexing popup so it isn't a silent wait on the home screen. The cachePath/hash is known at
  // construction, so this check is valid before load(); a cached open loads in a blink -> no popup.
  const bool uncached = !Storage.exists((epub->getCachePath() + "/book.bin").c_str());
  if (uncached) {
    // The popup replaces the previous frame with FAST_REFRESH; let page 1 also
    // render with FAST_REFRESH and run HALF_REFRESH cleanup on page 2.
    openingPopupShown = true;
    openingFeedback.showIndexing(renderer);
  } else {
    openingFeedback.finish();
  }
  if (openingFeedback.showIfPending(renderer)) openingPopupShown = true;
  // Lend the framebuffer's 48 KB for every EPUB load: even a cached book may
  // rebuild stale/missing CSS and need miniz's ~43 KB streaming workspace. The
  // panel keeps showing its last image, and the next activity redraws fully.
  GfxRenderer::FrameBufferLoan loan(renderer);
  const auto xLocationLoadMode =
      skipXLocations ? Epub::XLocationLoadMode::Skip : Epub::XLocationLoadMode::Immediate;
  const bool loaded = epub->load(
      true, result.readerSettings.hasSafeModeOverride || result.readerSettings.readerSettings.embeddedStyle == 0,
      xLocationLoadMode, true);
  if (loaded && !skipXLocations) epub->ensureOptimizerImageIndex();
  loan.end();
  if (loaded && openingFeedback.showIfPending(renderer)) openingPopupShown = true;
  // The reader applies its settings on entry; failed opens return to the original UI.
  renderer.setOrientation(previousOrientation);
  if (loaded) {
    result.epub = std::move(epub);
    result.failure = Epub::OpenFailure::None;
    return result;
  }

  LOG_ERR("READER", "Failed to load epub");
  result.failure = epub->getLastLoadFailure();
  return result;
}

void ReaderActivity::queueEpubOpenAlert(const Epub::OpenFailure failure) {
  const bool outOfMemory = failure == Epub::OpenFailure::OutOfMemory;
  const char* title = outOfMemory ? tr(STR_MEMORY_ERROR) : tr(STR_INDEX_FAILED);
  const char* body = outOfMemory ? tr(STR_EPUB_OPEN_MEMORY_BODY) : tr(STR_EPUB_OPEN_FAILED_BODY);
  if (failure == Epub::OpenFailure::ProtectedUnavailable) body = tr(STR_BOOK_KEY_REQUIRED);
  if (failure == Epub::OpenFailure::LoanExpired) body = tr(STR_BOOK_LOAN_EXPIRED);
  if (failure == Epub::OpenFailure::LoanClockUnavailable) body = tr(STR_BOOK_LOAN_CLOCK);
  snprintf(APP_STATE.pendingAlertTitle, sizeof(APP_STATE.pendingAlertTitle), "%s", title);
  snprintf(APP_STATE.pendingAlertBody, sizeof(APP_STATE.pendingAlertBody), "%s", body);
  APP_STATE.pendingAlertGoHomeOnBack.store(false, std::memory_order_relaxed);
  APP_STATE.hasPendingAlert.store(true, std::memory_order_release);
}

std::unique_ptr<Xtc> ReaderActivity::loadXtc(const std::string& path) {
  if (!Storage.exists(path.c_str())) {
    LOG_ERR("READER", "File does not exist: %s", path.c_str());
    return nullptr;
  }

  auto xtc = makeUniqueNoThrow<Xtc>(path, "/.crosspoint");
  if (!xtc) {
    LOG_ERR("READER", "Failed to allocate XTC object");
    return nullptr;
  }
  if (xtc->load()) {
    return xtc;
  }

  LOG_ERR("READER", "Failed to load XTC");
  return nullptr;
}

std::unique_ptr<Txt> ReaderActivity::loadTxt(const std::string& path) {
  if (!Storage.exists(path.c_str())) {
    LOG_ERR("READER", "File does not exist: %s", path.c_str());
    return nullptr;
  }

  auto txt = makeUniqueNoThrow<Txt>(path, "/.crosspoint");
  if (!txt) {
    LOG_ERR("READER", "Failed to allocate TXT object");
    return nullptr;
  }
  if (txt->load()) {
    return txt;
  }

  LOG_ERR("READER", "Failed to load TXT");
  return nullptr;
}

void ReaderActivity::goToLibrary(const std::string& fromBookPath) {
  // If coming from a book, start in that book's folder; otherwise start from root
  auto initialPath = fromBookPath.empty() ? "/" : FsHelpers::extractFolderPath(fromBookPath);
  activityManager.goToFileBrowser(std::move(initialPath));
}

void ReaderActivity::onGoToEpubReader(std::unique_ptr<Epub> epub,
                                      EpubReaderActivity::BookReaderSettingsData readerSettings) {
  const auto epubPath = epub->getPath();
  currentBookPath = epubPath;
  activityManager.replaceActivity(std::make_unique<EpubReaderActivity>(
      renderer, mappedInput, std::move(epub), std::move(readerSettings), initialRefreshCountdown(),
      cleanImageBaseOnEntry, shouldSkipRecentBookUpdate(epubPath), openingFeedback));
}

void ReaderActivity::onGoToBmpViewer(const std::string& path) {
  activityManager.replaceActivity(std::make_unique<BmpViewerActivity>(renderer, mappedInput, path));
}

void ReaderActivity::onGoToXtcReader(std::unique_ptr<Xtc> xtc) {
  const auto xtcPath = xtc->getPath();
  currentBookPath = xtcPath;
  openingFeedback.finish();
  activityManager.replaceActivity(std::make_unique<XtcReaderActivity>(
      renderer, mappedInput, std::move(xtc), initialRefreshCountdown(), shouldSkipRecentBookUpdate(xtcPath),
      openingFeedback));
}

void ReaderActivity::onGoToTxtReader(std::unique_ptr<Txt> txt) {
  const auto txtPath = txt->getPath();
  currentBookPath = txtPath;
  if (Storage.exists((txt->getCachePath() + "/index.bin").c_str())) {
    openingFeedback.finish();
  }
  activityManager.replaceActivity(std::make_unique<TxtReaderActivity>(
      renderer, mappedInput, std::move(txt), initialRefreshCountdown(), shouldSkipRecentBookUpdate(txtPath),
      openingFeedback));
}

void ReaderActivity::onEnter() {
  Activity::onEnter();

  if (suppressInitialBackRelease) {
    mappedInput.suppressNextBackRelease();
  }

  if (initialBookPath.empty()) {
    goToLibrary();  // Start from root when entering via Browse
    return;
  }

  // Quick Resume already shows the book page. A loading notice would blank it.
  if (!keepWakeFrame) openingFeedback.start();

  if (isImagePreviewFile(initialBookPath)) {
    GUI.drawPopup(renderer, tr(STR_LOADING));
    onGoToBmpViewer(initialBookPath);
    return;
  }

  currentBookPath = initialBookPath;
  if (isXtcFile(initialBookPath)) {
    auto xtc = loadXtc(initialBookPath);
    if (!xtc) {
      onGoBack();
      return;
    }
    onGoToXtcReader(std::move(xtc));
  } else if (isTxtFile(initialBookPath)) {
    auto txt = loadTxt(initialBookPath);
    if (!txt) {
      onGoBack();
      return;
    }
    onGoToTxtReader(std::move(txt));
  } else {
    auto result = loadEpub(initialBookPath);
    if (!result.epub) {
      queueEpubOpenAlert(result.failure);
      onGoBack();
      return;
    }
    onGoToEpubReader(std::move(result.epub), std::move(result.readerSettings));
  }
}

void ReaderActivity::onGoBack() { finish(); }
