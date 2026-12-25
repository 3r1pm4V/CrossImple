#include "FilenameFontSystem.h"

#include <FontFileTypes.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>
#include <Utf8.h>
#include <strings.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "CrossPointSettings.h"
#include "fontIds.h"

FilenameFontSystem filenameFontSystem;

void FilenameFontSystem::invalidateForPath(const char* path) {
  if (!path) return;
  static constexpr const char* dirs[] = {FONT_DIR, "/.fonts", "/fonts"};
  for (const char* dir : dirs) {
    const size_t length = std::strlen(dir);
    if (strncasecmp(path, dir, length) == 0 && (path[length] == '/' || path[length] == '\0')) {
      invalidate();
      return;
    }
  }
}

#if CROSSINK_SCALABLE_FONTS
namespace {
constexpr size_t MaxFamilies = 64;
constexpr const char* ExtraFontDirs[] = {"/.fonts", "/fonts"};
constexpr uint8_t MinReaderPoints = 8;
constexpr uint8_t MaxReaderPoints = 44;
struct ScanScratch {
  char directory[128];
  char path[256];
  char name[128];
  HalScalableFont::Info info;
};
bool validFamilyName(const char* name) {
  return name && name[0] && std::strlen(name) < 64 && !std::strchr(name, '/') && !std::strchr(name, '\\') &&
         std::strcmp(name, ".") != 0 && std::strcmp(name, "..") != 0;
}
}  // namespace

FontLoadError FilenameFontSystem::scanFamilyInDir(const char* baseDir, const char* name, SdCardFontFamilyInfo& family) {
  if (!validFamilyName(name)) return FontLoadError::InvalidFamily;
  // Cold-path scratch (~600 bytes) is too large for the render-task stack. One
  // fallible allocation is reused across every entry in the selected directory.
  auto scratch = makeUniqueNoThrow<ScanScratch>();
  if (!scratch) {
    LOG_ERR("FNFONT", "Cannot allocate font scan scratch");
    return FontLoadError::Memory;
  }
  std::snprintf(scratch->directory, sizeof(scratch->directory), "%s/%s", baseDir, name);
  HalFile dir = Storage.open(scratch->directory);
  if (!dir || !dir.isDirectory()) {
    const auto error = dir.allocationFailed() ? FontLoadError::Memory : FontLoadError::Read;
    dir.close();
    return error;
  }
  family.name = name;
  family.files.reserve(2);
  bool failed = false;
  bool candidate = false;
  FontLoadError error = FontLoadError::NoFont;
  while (true) {
    HalFile entry = dir.openNextFile();
    if (!entry) {
      if (dir.allocationFailed() || entry.allocationFailed()) {
        failed = true;
        error = FontLoadError::Memory;
      }
      entry.close();
      break;
    }
    const bool directory = entry.isDirectory();
    const size_t nameLength = entry.getName(scratch->name, sizeof(scratch->name));
    entry.close();
    const size_t length = std::strlen(scratch->name);
    if (directory || nameLength >= sizeof(scratch->name) - 1 || length < 5 || !fontfiles::isScalable(scratch->name))
      continue;
    // macOS resource-fork sidecars are metadata, not font candidates.
    if (std::strncmp(scratch->name, "._", 2) == 0) continue;
    candidate = true;
    const int written = std::snprintf(scratch->path, sizeof(scratch->path), "%s/%s", scratch->directory, scratch->name);
    if (written < 0 || static_cast<size_t>(written) >= sizeof(scratch->path)) {
      if (!failed) error = FontLoadError::InvalidFamily;
      continue;
    }
    uint8_t style = 0;
    // SdFat cannot reopen the same path while the selected face streams it.
    if (regular_ && regularPath_ == scratch->path) {
      style = 0;
    } else if (bold_ && boldPath_ == scratch->path) {
      style = 1;
    } else {
      FontLoadError fileError;
      if (!HalScalableFont::inspectFile(scratch->path, scratch->info, nullptr, HalScalableFont::MaxFilenameFileBytes,
                                        &fileError)) {
        if (fileError == FontLoadError::Memory || fileError == FontLoadError::Read) {
          failed = true;
          if (error != FontLoadError::Memory) error = fileError;
        } else if (!failed) {
          error = fileError;
        }
        continue;
      }
      if (scratch->info.variable) {
        if (!failed) error = FontLoadError::Unsupported;
        continue;
      }
      style = scratch->info.style;
    }
    if (style > 1) {
      if (!failed) error = FontLoadError::InvalidFamily;
      continue;  // regular/bold only; no italic-only families
    }
    if (family.findFile(0, style)) {
      LOG_ERR("FNFONT", "Duplicate style %u in %s", unsigned(style), name);
      failed = true;
      if (error != FontLoadError::Memory && error != FontLoadError::Read) error = FontLoadError::InvalidFamily;
      break;
    }
    family.files.push_back({scratch->path, 0, style});
  }
  if (FsHelpers::directoryIterationFailed(dir)) {
    failed = true;
    if (error != FontLoadError::Memory) error = FontLoadError::Read;
  }
  dir.close();
  if (failed) LOG_ERR("FNFONT", "Cannot scan filename font %s", name);
  if (!failed && family.findFile(0, 0)) return FontLoadError::None;
  return error != FontLoadError::NoFont ? error : candidate ? FontLoadError::InvalidFamily : FontLoadError::NoFont;
}

FontLoadError FilenameFontSystem::scanFamily(const char* name, SdCardFontFamilyInfo& family) {
  const FontLoadError err = scanFamilyInDir(FONT_DIR, name, family);
  if (err != FontLoadError::Read) return err;
  for (const char* extraDir : ExtraFontDirs) {
    SdCardFontFamilyInfo extraFamily;
    const FontLoadError extraErr = scanFamilyInDir(extraDir, name, extraFamily);
    if (extraErr == FontLoadError::None || extraErr == FontLoadError::Memory) {
      family = std::move(extraFamily);
      return extraErr;
    }
  }
  return err;
}

bool FilenameFontSystem::discover(std::vector<Family>& families) {
  families.clear();
  lastError_ = FontLoadError::None;
  ScalableFontAccess access;
  families.reserve(MaxFamilies + 1);  // The picker prepends its None option.
  char name[64] = {};
  bool failed = false;
  HalFile root = Storage.open(FONT_DIR);
  if (!root) {
    if (root.allocationFailed()) {
      lastError_ = FontLoadError::Memory;
      root.close();
      return false;
    }
    root.close();
  } else {
    if (!root.isDirectory()) {
      lastError_ = FontLoadError::Read;
      root.close();
      return false;
    }
    while (true) {
      HalFile entry = root.openNextFile();
      if (!entry) {
        failed = root.allocationFailed() || entry.allocationFailed();
        if (failed) lastError_ = FontLoadError::Memory;
        entry.close();
        break;
      }
      const bool directory = entry.isDirectory();
      const size_t length = entry.getName(name, sizeof(name));
      entry.close();
      if (!directory || length >= sizeof(name) - 1 || !validFamilyName(name)) continue;
      if (families.size() == MaxFamilies) {
        LOG_ERR("FNFONT", "Too many filename font families (limit=%u)", unsigned(MaxFamilies));
        failed = true;
        lastError_ = FontLoadError::Read;
        break;
      }
      SdCardFontFamilyInfo family;
      const auto error = scanFamilyInDir(FONT_DIR, name, family);
      if (error != FontLoadError::NoFont) families.push_back({name, error});
    }
    failed = failed || FsHelpers::directoryIterationFailed(root);
    root.close();
    if (failed) {
      if (lastError_ == FontLoadError::None) lastError_ = FontLoadError::Read;
      LOG_ERR("FNFONT", "Cannot discover filename fonts");
      families.clear();
      return false;
    }
  }

  for (const char* extraDir : ExtraFontDirs) {
    if (!Storage.exists(extraDir)) continue;
    HalFile extraRoot = Storage.open(extraDir);
    if (!extraRoot || !extraRoot.isDirectory()) {
      extraRoot.close();
      continue;
    }
    while (families.size() < MaxFamilies) {
      HalFile entry = extraRoot.openNextFile();
      if (!entry) {
        entry.close();
        break;
      }
      const bool directory = entry.isDirectory();
      const size_t length = entry.getName(name, sizeof(name));
      entry.close();
      if (!directory || length >= sizeof(name) - 1 || !validFamilyName(name)) continue;
      if (std::any_of(families.begin(), families.end(), [&](const Family& f) { return f.name == name; })) continue;
      SdCardFontFamilyInfo family;
      const auto error = scanFamilyInDir(extraDir, name, family);
      if (error == FontLoadError::None) {
        families.push_back({name, FontLoadError::None});
      }
    }
    extraRoot.close();
  }

  std::sort(families.begin(), families.end(), [](const Family& a, const Family& b) { return a.name < b.name; });
  return true;
}
#endif

void FilenameFontSystem::release(GfxRenderer& renderer) {
#if CROSSINK_SCALABLE_FONTS
  ScalableFontAccess access;
  renderer.clearFilenameFallbacks();  // unregister borrowed font pointers first
  miniCache_.attachedToRenderer = false;
  bold_.reset();
  regular_.reset();
  regularPath_.clear();
  boldPath_.clear();
  attemptedFamily_[0] = '\0';
  lastError_ = FontLoadError::None;
#endif
  invalidate();
}

#if CROSSINK_SCALABLE_FONTS
bool FilenameFontSystem::loadMiniCacheFromSd() {
  if (miniCache_.loadedFromDisk) return true;
  miniCache_.loadedFromDisk = true;
  FsFile f;
  if (!Storage.openFileForRead("FNFONT", "/.crosspoint/cjk_cache.bin", f)) return false;
  uint32_t magic = 0;
  uint16_t count = 0;
  uint32_t bmpBytes = 0;
  if (f.read(&magic, 4) != 4 || f.read(&count, 2) != 2 || f.read(&bmpBytes, 4) != 4 || magic != 0x434A4B31U ||
      count == 0 || count > 256 || bmpBytes > 65536) {
    f.close();
    return false;
  }
  miniCache_.codepoints.resize(count);
  miniCache_.glyphs.resize(count);
  miniCache_.bitmap.resize(bmpBytes);
  const bool ok =
      f.read(miniCache_.codepoints.data(), count * sizeof(uint32_t)) == static_cast<int>(count * sizeof(uint32_t)) &&
      f.read(miniCache_.glyphs.data(), count * sizeof(EpdGlyph)) == static_cast<int>(count * sizeof(EpdGlyph)) &&
      (bmpBytes == 0 || f.read(miniCache_.bitmap.data(), bmpBytes) == static_cast<int>(bmpBytes));
  f.close();
  if (!ok) {
    miniCache_.codepoints.clear();
    miniCache_.glyphs.clear();
    miniCache_.bitmap.clear();
    return false;
  }
  miniCache_.intervals.resize(count);
  for (uint16_t i = 0; i < count; ++i) {
    miniCache_.intervals[i] = {miniCache_.codepoints[i], miniCache_.codepoints[i], i};
  }
  return true;
}

void FilenameFontSystem::saveMiniCacheToSd() const {
  if (miniCache_.codepoints.empty()) return;
  Storage.mkdir("/.crosspoint");
  FsFile f;
  if (!Storage.openFileForWrite("FNFONT", "/.crosspoint/cjk_cache.bin", f)) return;
  const uint32_t magic = 0x434A4B31U;
  const uint16_t count = static_cast<uint16_t>(miniCache_.codepoints.size());
  const uint32_t bmpBytes = static_cast<uint32_t>(miniCache_.bitmap.size());
  f.write(&magic, 4);
  f.write(&count, 2);
  f.write(&bmpBytes, 4);
  f.write(miniCache_.codepoints.data(), count * sizeof(uint32_t));
  f.write(miniCache_.glyphs.data(), count * sizeof(EpdGlyph));
  if (bmpBytes > 0) f.write(miniCache_.bitmap.data(), bmpBytes);
  f.close();
}

bool FilenameFontSystem::attachMiniCache(GfxRenderer& renderer) {
  if (miniCache_.codepoints.empty()) return false;
  if (miniCache_.attachedToRenderer) return true;
  miniCache_.fontData = EpdFontData{};
  miniCache_.fontData.bitmap = miniCache_.bitmap.data();
  miniCache_.fontData.glyph = miniCache_.glyphs.data();
  miniCache_.fontData.intervals = miniCache_.intervals.data();
  miniCache_.fontData.intervalCount = static_cast<uint32_t>(miniCache_.intervals.size());
  miniCache_.fontData.advanceY = 20;
  miniCache_.fontData.ascender = 16;
  miniCache_.fontData.descender = -4;
  miniCache_.fontData.is2Bit = true;
  miniCache_.font = std::make_unique<EpdFont>(&miniCache_.fontData);
  renderer.setFilenameFallback(UI_12_FONT_ID, -103, miniCache_.font.get(), nullptr);
  renderer.setFilenameFallback(PLAYPEN_12_FONT_ID, -104, miniCache_.font.get(), nullptr);
  miniCache_.attachedToRenderer = true;
  return true;
}
#endif

bool FilenameFontSystem::ensureLoadedIfHasCjk(GfxRenderer& renderer, const char* utf8Text) {
#if CROSSINK_SCALABLE_FONTS
  if (!utf8Text || utf8Text[0] == '\0') return false;
  std::vector<uint32_t> needed;
  const unsigned char* p = reinterpret_cast<const unsigned char*>(utf8Text);
  while (*p) {
    const uint32_t cp = utf8NextCodepoint(&p);
    if (cp == 0) break;
    if (cp >= 0x2E80U) {
      if (std::find(needed.begin(), needed.end(), cp) == needed.end()) {
        needed.push_back(cp);
      }
    }
  }
  if (needed.empty()) return false;
  if (regular_) return true;

  loadMiniCacheFromSd();
  bool allCached = !miniCache_.codepoints.empty();
  if (allCached) {
    for (const uint32_t cp : needed) {
      if (!std::binary_search(miniCache_.codepoints.begin(), miniCache_.codepoints.end(), cp)) {
        allCached = false;
        break;
      }
    }
  }
  if (allCached) {
    return attachMiniCache(renderer);
  }

  if (miniCache_.attachedToRenderer) {
    renderer.clearFilenameFallbacks();
    miniCache_.attachedToRenderer = false;
  }
  if (!ensureLoaded(renderer) || !regular_) return false;

  const EpdFont* f12 = regular_->atSize(12);
  if (!f12 || !f12->data || !f12->data->dynamicGlyphHandler || !f12->data->bitmapHandler) return true;

  bool added = false;
  for (const uint32_t cp : needed) {
    if (std::binary_search(miniCache_.codepoints.begin(), miniCache_.codepoints.end(), cp)) continue;
    if (miniCache_.codepoints.size() >= 256) break;
    const EpdGlyph* g = f12->data->dynamicGlyphHandler(f12->data->glyphMissCtx, cp);
    if (!g) continue;
    const uint8_t* bmp = f12->data->bitmapHandler(f12->data->glyphMissCtx, g);
    if (!bmp && g->dataLength > 0) continue;

    EpdGlyph copy = *g;
    copy.dataOffset = static_cast<uint32_t>(miniCache_.bitmap.size());
    if (g->dataLength > 0) {
      miniCache_.bitmap.insert(miniCache_.bitmap.end(), bmp, bmp + g->dataLength);
    }
    const auto it = std::lower_bound(miniCache_.codepoints.begin(), miniCache_.codepoints.end(), cp);
    const size_t pos = static_cast<size_t>(it - miniCache_.codepoints.begin());
    miniCache_.codepoints.insert(it, cp);
    miniCache_.glyphs.insert(miniCache_.glyphs.begin() + static_cast<std::ptrdiff_t>(pos), copy);
    added = true;
  }
  if (added) {
    miniCache_.intervals.resize(miniCache_.codepoints.size());
    for (size_t i = 0; i < miniCache_.codepoints.size(); ++i) {
      miniCache_.intervals[i] = {miniCache_.codepoints[i], miniCache_.codepoints[i], static_cast<uint32_t>(i)};
    }
    saveMiniCacheToSd();
  }
  return true;
#else
  (void)renderer;
  (void)utf8Text;
  return false;
#endif
}

bool FilenameFontSystem::ensureLoaded(GfxRenderer& renderer) {
#if CROSSINK_SCALABLE_FONTS
  ScalableFontAccess access;
  const char* wanted = SETTINGS.filenameFallbackFont;
  if (suspensionCount_) return !wanted[0];
  const bool dirty = dirty_.exchange(false, std::memory_order_acq_rel);
  if (!dirty && std::strcmp(attemptedFamily_, wanted) == 0) return !wanted[0] || regular_ != nullptr;
  release(renderer);
  dirty_.store(false, std::memory_order_release);
  std::strncpy(attemptedFamily_, wanted, sizeof(attemptedFamily_) - 1);
  if (!wanted[0]) return true;
  SdCardFontFamilyInfo family;
  lastError_ = scanFamily(wanted, family);
  if (lastError_ != FontLoadError::None) {
    LOG_ERR("FNFONT", "Filename font %s unavailable; using built-in glyphs", wanted);
    return false;
  }
  const auto regularFile = family.findFile(0, 0);
  const auto boldFile = family.findFile(0, 1);
  size_t regularBytes = 0;
  if (!HalScalableFont::fileSize(regularFile->path.c_str(), regularBytes, HalScalableFont::MaxFilenameFileBytes,
                                 &lastError_))
    return false;
  // Owned once until selection changes or storage/network work releases it.
  // Font bytes, descriptors and rendering scratch use the existing bounded PSRAM path.
  freeink::font::FtFont::RenderOptions options;
  options.hinting = freeink::font::FtFont::HintingMode::Auto;
  options.stemDarkening = true;
  regular_ = makeUniqueNoThrow<HalScalableFont>();
  if (!regular_ || !regular_->openFile(regularFile->path.c_str(), HalScalableFont::MaxFilenameFileBytes, options,
                                       HalScalableFont::FileMode::Filename, boldFile ? 1 : 0)) {
    const auto error = regular_ ? regular_->lastLoadError() : FontLoadError::Memory;
    LOG_ERR("FNFONT", "Cannot open regular face in %s", wanted);
    release(renderer);
    lastError_ = error;
    dirty_.store(false, std::memory_order_release);
    std::strncpy(attemptedFamily_, wanted, sizeof(attemptedFamily_) - 1);
    return false;
  }
  regularPath_ = regularFile->path;
  if (boldFile) {
    bold_ = makeUniqueNoThrow<HalScalableFont>();
    if (!bold_ || !bold_->openFile(boldFile->path.c_str(), HalScalableFont::MaxFilenameFileBytes, options,
                                   HalScalableFont::FileMode::Filename)) {
      LOG_ERR("FNFONT", "Cannot open bold face in %s; using regular", wanted);
      bold_.reset();
    } else {
      boldPath_ = boldFile->path;
    }
  }
  static constexpr int primaryIds[] = {SMALL_FONT_ID, UI_10_FONT_ID, UI_12_FONT_ID, PLAYPEN_10_FONT_ID,
                                       PLAYPEN_12_FONT_ID};
  static constexpr uint8_t sizes[] = {8, 10, 12, 10, 12};
  for (size_t i = 0; i < 5; ++i) {
    const auto regular = regular_->atSize(sizes[i]);
    const auto bold = bold_ ? bold_->atSize(sizes[i]) : nullptr;
    if (!renderer.setFilenameFallback(primaryIds[i], -101 - static_cast<int>(i), regular, bold)) {
      const auto error = regular ? FontLoadError::Read : FontLoadError::Memory;
      LOG_ERR("FNFONT", "Cannot prepare filename font UI sizes");
      release(renderer);
      lastError_ = error;
      return false;
    }
  }
  for (uint8_t pt = MinReaderPoints; pt <= MaxReaderPoints; ++pt) {
    const auto regular = regular_->atSize(pt);
    if (!regular) continue;
    const auto bold = bold_ ? bold_->atSize(pt) : nullptr;
    renderer.setReaderFallbackSize(pt, regular, bold ? bold : regular);
  }
  LOG_INF("FNFONT", "Loaded filename fallback %s (%s)", wanted, bold_ ? "regular/bold" : "regular");
#endif
  return true;
}

void FilenameFontSystem::suspend(GfxRenderer& renderer) {
#if CROSSINK_SCALABLE_FONTS
  ScalableFontAccess access;
  ++suspensionCount_;
  release(renderer);
#endif
}

void FilenameFontSystem::resume() {
#if CROSSINK_SCALABLE_FONTS
  ScalableFontAccess access;
  if (suspensionCount_) --suspensionCount_;
  invalidate();
#endif
}

uint32_t FilenameFontSystem::fingerprint() const {
#if CROSSINK_SCALABLE_FONTS
  return (regular_ ? regular_->fingerprint() : 0) ^ (bold_ ? bold_->fingerprint() * 16777619u : 0);
#else
  return 0;
#endif
}
