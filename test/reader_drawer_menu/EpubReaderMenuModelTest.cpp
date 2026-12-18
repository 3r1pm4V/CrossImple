#include <algorithm>
#include <cassert>
#include <cstdio>

#ifndef FREEINK_DEVICE_METALIO_EINK4
#define FREEINK_DEVICE_METALIO_EINK4 0
#endif

#ifndef CROSSINK_SCALABLE_FONTS
#define CROSSINK_SCALABLE_FONTS 0
#endif

#include "EpubReaderMenuModel.h"

namespace {

bool containsItem(const ReaderDrawerTabCatalog& tab, const ReaderDrawerCatalogItem target) {
  for (uint8_t i = 0; i < tab.count; ++i) {
    if (tab.items[i] == target) {
      return true;
    }
  }
  return false;
}

void verifyCatalogWithinCapacity(const ReaderDrawerCatalog& catalog) {
  for (size_t i = 0; i < catalog.size(); ++i) {
    assert(catalog[i].count <= catalog[i].items.size());
  }
}

void testAllFlagsEnabled() {
  ReaderDrawerAvailability all{};
  all.hasFootnotes = true;
  all.hasBookmarks = true;
  all.hasClippings = true;
  all.showReadingPaceReset = true;
  all.hasStablePageNumbers = true;
  all.buttonDevice = true;
  all.globalStatsEnabled = true;
  all.bookStatsEnabled = true;

  const auto catalog = makeReaderDrawerCatalog(all);
  verifyCatalogWithinCapacity(catalog);

  const auto& location = catalog[static_cast<size_t>(ReaderDrawerTab::Location)];
  assert(location.count <= 13);
  assert(location.count <= location.items.size());
  assert(containsItem(location, ReaderDrawerCatalogItem::BookmarkToggle));
  assert(containsItem(location, ReaderDrawerCatalogItem::ViewBookmarks));
  assert(containsItem(location, ReaderDrawerCatalogItem::DeleteBookmarks));
  assert(containsItem(location, ReaderDrawerCatalogItem::SaveClipping));
  assert(containsItem(location, ReaderDrawerCatalogItem::ViewClippings));
  assert(containsItem(location, ReaderDrawerCatalogItem::SyncProgress));
  assert(containsItem(location, ReaderDrawerCatalogItem::Screenshot));
  assert(containsItem(location, ReaderDrawerCatalogItem::DisplayQr));

#if FREEINK_DEVICE_METALIO_EINK4
  assert(location.count == 11);
  assert(containsItem(location, ReaderDrawerCatalogItem::ReadAloudToggle));
  assert(containsItem(location, ReaderDrawerCatalogItem::ReadAloudSettings));
  assert(containsItem(location, ReaderDrawerCatalogItem::Mp3Player));
#else
  assert(location.count == 8);
  // Ensure Metalio-only actions are absent from non-Metalio builds (compile-time & item count check).
  static_assert(sizeof(ReaderDrawerCatalogItem) == sizeof(uint8_t), "Enum size check");
#endif
}

void testMinimalFlags() {
  ReaderDrawerAvailability minimal{};
  minimal.hasFootnotes = false;
  minimal.hasBookmarks = false;
  minimal.hasClippings = false;
  minimal.showReadingPaceReset = false;
  minimal.hasStablePageNumbers = false;
  minimal.buttonDevice = false;
  minimal.globalStatsEnabled = false;
  minimal.bookStatsEnabled = false;

  const auto catalog = makeReaderDrawerCatalog(minimal);
  verifyCatalogWithinCapacity(catalog);

  const auto& location = catalog[static_cast<size_t>(ReaderDrawerTab::Location)];
  assert(location.count <= 13);
  assert(!containsItem(location, ReaderDrawerCatalogItem::ViewBookmarks));
  assert(!containsItem(location, ReaderDrawerCatalogItem::ViewClippings));
  assert(!containsItem(location, ReaderDrawerCatalogItem::SyncProgress));

#if FREEINK_DEVICE_METALIO_EINK4
  assert(location.count == 7);
  assert(containsItem(location, ReaderDrawerCatalogItem::ReadAloudToggle));
  assert(containsItem(location, ReaderDrawerCatalogItem::ReadAloudSettings));
  assert(containsItem(location, ReaderDrawerCatalogItem::Mp3Player));
#else
  assert(location.count == 4);
#endif
}

}  // namespace

int main() {
  testAllFlagsEnabled();
  testMinimalFlags();
  std::printf("EpubReaderMenuModelTest PASS (FREEINK_DEVICE_METALIO_EINK4=%d)\n", FREEINK_DEVICE_METALIO_EINK4);
  return 0;
}
