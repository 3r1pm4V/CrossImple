#include "SleepCollage.h"

#include <Bitmap.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>
#include <Txt.h>
#include <Xtc.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

#include "CrossPointSettings.h"
#include "RecentBooksStore.h"
#include "SleepCollageLayout.h"
#include "SleepCoverAssets.h"
#include "components/themes/SketchDraw.h"
#include "fontIds.h"
#include "util/ScreenshotUtil.h"
#include "util/TaskWatchdog.h"

namespace {
constexpr int kMaxScanBooks = 256;
constexpr int kMaxScanDirs = 64;
constexpr int kMaxCoverRowBytes = 4096;
constexpr int kFixedOne = 1024;
constexpr float kDegToRad = 0.01745329f;
constexpr uint8_t kBayer4[4][4] = {
    {0, 8, 2, 10},
    {12, 4, 14, 6},
    {3, 11, 1, 9},
    {15, 7, 13, 5},
};

bool isBookFile(const std::string& path) {
  return FsHelpers::hasEpubExtension(path) || FsHelpers::hasXtcExtension(path) || FsHelpers::hasTxtExtension(path) ||
         FsHelpers::hasMarkdownExtension(path);
}

void collectBookPaths(const std::string& currentBookPath, std::vector<std::string>& out) {
  char resolvedBooks[32]{};
  const char* rootPath = "/";
  if (FsHelpers::resolveRootDirectoryIgnoreCase("/books", resolvedBooks, sizeof(resolvedBooks)) &&
      Storage.exists(resolvedBooks)) {
    rootPath = resolvedBooks;
  }
  std::vector<std::string> dirStack;
  dirStack.push_back(rootPath);
  int dirsVisited = 0;
  char name[256];

  while (!dirStack.empty() && dirsVisited < kMaxScanDirs && static_cast<int>(out.size()) < kMaxScanBooks) {
    std::string dirPath = std::move(dirStack.back());
    dirStack.pop_back();
    ++dirsVisited;

    auto dir = Storage.open(dirPath.c_str());
    if (!dir || !dir.isDirectory()) continue;

    for (auto entry = dir.openNextFile(); entry && static_cast<int>(out.size()) < kMaxScanBooks;
         entry = dir.openNextFile()) {
      resetTaskWatchdogIfSubscribed();
      if (!entry.getName(name, sizeof(name)) || name[0] == '.' || name[0] == '\0') {
        entry.close();
        continue;
      }
      std::string full = (dirPath == "/") ? (std::string("/") + name) : (dirPath + "/" + name);
      if (entry.isDirectory()) {
        entry.close();
        if (dirsVisited + static_cast<int>(dirStack.size()) < kMaxScanDirs) {
          dirStack.push_back(std::move(full));
        }
        continue;
      }
      entry.close();
      if (full != currentBookPath && isBookFile(full)) {
        out.push_back(std::move(full));
      }
    }
    dir.close();
  }
}

std::string resolveExistingThumb(const std::string& bookPath) {
  auto existing = SleepCoverAssets::reusableCoverPathFor(bookPath);
  if (!existing.empty() && Storage.exists(existing.c_str())) {
    return existing;
  }
  if (FsHelpers::hasEpubExtension(bookPath)) {
    Epub epub(bookPath, "/.crosspoint");
    const auto thumb = epub.getThumbBmpPath(160, 240);
    if (!thumb.empty() && Storage.exists(thumb.c_str())) return thumb;
  } else if (FsHelpers::hasXtcExtension(bookPath)) {
    Xtc xtc(bookPath, "/.crosspoint");
    const auto thumb = xtc.getThumbBmpPath(160, 240);
    if (!thumb.empty() && Storage.exists(thumb.c_str())) return thumb;
  }
  return {};
}

std::string resolveOrExtractThumb(const std::string& bookPath, const GfxRenderer& renderer) {
  auto existing = resolveExistingThumb(bookPath);
  if (!existing.empty()) return existing;

  if (FsHelpers::hasEpubExtension(bookPath)) {
    Epub epub(bookPath, "/.crosspoint");
    // Fast path: parse only content.opf for coverItemHref without building full book.bin/spine.
    if (epub.generateThumbBmpFromSource(160, 240, &renderer, SETTINGS.getReaderFontId())) {
      return epub.getThumbBmpPath(160, 240);
    }
    return {};
  }

  if (FsHelpers::hasXtcExtension(bookPath)) {
    Xtc xtc(bookPath, "/.crosspoint");
    if (!xtc.load()) return {};
    if (xtc.generateThumbBmp(160, 240)) return xtc.getThumbBmpPath(160, 240);
    return {};
  }

  if (FsHelpers::hasTxtExtension(bookPath) || FsHelpers::hasMarkdownExtension(bookPath)) {
    Txt txt(bookPath, "/.crosspoint");
    if (txt.generateCoverBmp(ImageToneProfile::Legacy, true)) {
      bool srcBmp = false;
      return txt.getCoverBmpPath(ImageToneProfile::Legacy, &srcBmp, true);
    }
    return {};
  }
  return {};
}

// Decodes one cover BMP from raw 8-bit luminance (single Atkinson dither + gentle 3x3 unsharp).
bool decodeCoverTo1Bit(const std::string& coverPath, const int maxW, const int maxH, const int contrastPct,
                       const int lumBias, int& outW, int& outH, int& outStride, std::unique_ptr<uint8_t[]>& outBuf) {
  auto file = Storage.open(coverPath.c_str());
  if (!file || file.isDirectory()) return false;

  // dithering=false so readRowGray() yields raw 8-bit luminance without double-dithering.
  Bitmap bitmap(file, false, ImageToneProfile::Legacy);
  if (bitmap.parseHeaders() != BmpReaderError::Ok || bitmap.getRowBytes() > kMaxCoverRowBytes ||
      bitmap.getWidth() <= 0 || bitmap.getHeight() <= 0) {
    file.close();
    return false;
  }

  const int srcW = bitmap.getWidth();
  const int srcH = bitmap.getHeight();
  const float scale = std::min(static_cast<float>(maxW) / srcW, static_cast<float>(maxH) / srcH);
  outW = std::max(1, static_cast<int>(std::lround(srcW * scale)));
  outH = std::max(1, static_cast<int>(std::lround(srcH * scale)));
  outStride = (outW + 7) / 8;

  auto raw = makeUniqueNoThrow<uint8_t[]>(bitmap.getRowBytes());
  auto grayRow = makeUniqueNoThrow<uint8_t[]>(srcW);
  auto sum = makeUniqueNoThrow<uint32_t[]>(outW);
  auto cnt = makeUniqueNoThrow<uint16_t[]>(outW);
  auto err0 = makeUniqueNoThrow<int16_t[]>(outW + 4);
  auto err1 = makeUniqueNoThrow<int16_t[]>(outW + 4);
  auto err2 = makeUniqueNoThrow<int16_t[]>(outW + 4);
  auto lumPrev = makeUniqueNoThrow<uint8_t[]>(outW);
  auto lumCur = makeUniqueNoThrow<uint8_t[]>(outW);
  auto lumNext = makeUniqueNoThrow<uint8_t[]>(outW);
  outBuf = makeUniqueNoThrow<uint8_t[]>(static_cast<size_t>(outStride) * outH);
  if (!raw || !grayRow || !sum || !cnt || !err0 || !err1 || !err2 || !lumPrev || !lumCur || !lumNext || !outBuf) {
    outBuf.reset();
    file.close();
    return false;
  }

  std::fill_n(sum.get(), outW, 0);
  std::fill_n(cnt.get(), outW, 0);
  std::fill_n(err0.get(), outW + 4, 0);
  std::fill_n(err1.get(), outW + 4, 0);
  std::fill_n(err2.get(), outW + 4, 0);
  std::fill_n(outBuf.get(), static_cast<size_t>(outStride) * outH, 0);

  int lastEmittedLocalY = -1;
  bool hasCur = false;
  int curTy = 0;

  const auto ditherSharpenedRow = [&](const int ty, const uint8_t* prevR, const uint8_t* curR, const uint8_t* nextR) {
    // readRowGray() already returns display-order rows (0 = top).
    uint8_t* dstRow = outBuf.get() + static_cast<size_t>(ty) * outStride;
    for (int dx = 0; dx < outW; ++dx) {
      const int xm = std::max(0, dx - 1);
      const int xp = std::min(outW - 1, dx + 1);
      const int avg3x3 = (prevR[xm] + prevR[dx] + prevR[xp] + curR[xm] + curR[dx] + curR[xp] + nextR[xm] +
                          nextR[dx] + nextR[xp] + 4) /
                         9;
      int diff = static_cast<int>(curR[dx]) - avg3x3;
      if (diff >= -8 && diff <= 8) diff = 0;
      const int sharpened = std::clamp(static_cast<int>(curR[dx]) + (diff * 3) / 8, 0, 255);

      const int adj = std::clamp(sharpened + err0[dx + 2], 0, 255);
      const bool black = adj < 128;
      if (black) dstRow[dx >> 3] |= static_cast<uint8_t>(0x80u >> (dx & 7));
      const int err = (adj - (black ? 0 : 255)) >> 3;
      err0[dx + 3] += err;
      err0[dx + 4] += err;
      err1[dx + 1] += err;
      err1[dx + 2] += err;
      err1[dx + 3] += err;
      err2[dx + 2] += err;
    }
    lastEmittedLocalY = ty;
    std::swap(err0, err1);
    std::swap(err1, err2);
    std::fill_n(err2.get(), outW + 4, 0);
  };

  const auto emitRow = [&](const int ty) {
    for (int dx = 0; dx < outW; ++dx) {
      const uint32_t c = cnt[dx] > 0 ? cnt[dx] : 1;
      const int baseLum = static_cast<int>(sum[dx] / c);
      lumNext[dx] = static_cast<uint8_t>(std::clamp(((baseLum - 128) * contrastPct) / 100 + 128 + lumBias, 0, 255));
    }
    std::fill_n(sum.get(), outW, 0);
    std::fill_n(cnt.get(), outW, 0);

    if (!hasCur) {
      std::copy_n(lumNext.get(), outW, lumCur.get());
      std::copy_n(lumNext.get(), outW, lumPrev.get());
      hasCur = true;
      curTy = ty;
    } else {
      ditherSharpenedRow(curTy, lumPrev.get(), lumCur.get(), lumNext.get());
      std::swap(lumPrev, lumCur);
      std::swap(lumCur, lumNext);
      curTy = ty;
    }
  };

  int activeTy = 0;
  for (int sy = 0; sy < srcH; ++sy) {
    if ((sy & 31) == 0) resetTaskWatchdogIfSubscribed();
    if (bitmap.readRowGray(sy, grayRow.get(), raw.get()) != BmpReaderError::Ok) {
      outBuf.reset();
      file.close();
      return false;
    }
    const int ty = std::min(outH - 1, sy * outH / srcH);
    if (ty != activeTy) {
      emitRow(activeTy);
      for (int gapTy = activeTy + 1; gapTy < ty; ++gapTy) {
        if (lastEmittedLocalY >= 0) {
          std::memcpy(outBuf.get() + static_cast<size_t>(gapTy) * outStride,
                      outBuf.get() + static_cast<size_t>(lastEmittedLocalY) * outStride, outStride);
        }
      }
      activeTy = ty;
    }
    for (int sx = 0; sx < srcW; ++sx) {
      const int dx = std::min(outW - 1, sx * outW / srcW);
      sum[dx] += grayRow[sx];
      cnt[dx]++;
    }
  }
  emitRow(activeTy);
  if (hasCur) {
    ditherSharpenedRow(curTy, lumPrev.get(), lumCur.get(), lumCur.get());
  }
  for (int gapTy = activeTy + 1; gapTy < outH; ++gapTy) {
    if (lastEmittedLocalY >= 0) {
      std::memcpy(outBuf.get() + static_cast<size_t>(gapTy) * outStride,
                  outBuf.get() + static_cast<size_t>(lastEmittedLocalY) * outStride, outStride);
    }
  }
  file.close();
  return true;
}

void fillRotatedTileWhite(const GfxRenderer& renderer, const int cx, const int cy, const int w, const int h,
                          const int matPad, const float angleRad) {
  const int scrW = renderer.getScreenWidth();
  const int scrH = renderer.getScreenHeight();
  const int totalW = w + matPad * 2;
  const int totalH = h + matPad * 2;
  const int cosQ10 = static_cast<int>(std::cos(angleRad) * kFixedOne);
  const int sinQ10 = static_cast<int>(std::sin(angleRad) * kFixedOne);
  const int extX = (totalW * std::abs(cosQ10) + totalH * std::abs(sinQ10)) / (2 * kFixedOne) + 4;
  const int extY = (totalH * std::abs(cosQ10) + totalW * std::abs(sinQ10)) / (2 * kFixedOne) + 4;
  const int left = std::max(0, cx - extX);
  const int right = std::min(scrW, cx + extX);
  const int top = std::max(0, cy - extY);
  const int bottom = std::min(scrH, cy + extY);
  for (int py = top; py < bottom; ++py) {
    const int dy = py - cy;
    int u = (left - cx) * cosQ10 + dy * sinQ10 + (totalW * kFixedOne) / 2;
    int v = -(left - cx) * sinQ10 + dy * cosQ10 + (totalH * kFixedOne) / 2;
    for (int px = left; px < right; ++px, u += cosQ10, v -= sinQ10) {
      const int pu = u >> 10;
      const int pv = v >> 10;
      if (pu >= 0 && pu < totalW && pv >= 0 && pv < totalH) {
        renderer.drawPixel(px, py, false);
      }
    }
  }
}

void cleanupOldCollageCaches(const char* keepCachePath) {
  auto dir = Storage.open("/.crosspoint");
  if (!dir || !dir.isDirectory()) return;
  char name[128];
  std::vector<std::string> toDelete;
  for (auto entry = dir.openNextFile(); entry; entry = dir.openNextFile()) {
    if (!entry.isDirectory() && entry.getName(name, sizeof(name)) &&
        std::strncmp(name, "collage_bg", 10) == 0) {
      std::string full = std::string("/.crosspoint/") + name;
      if (full != keepCachePath) {
        toDelete.push_back(std::move(full));
      }
    }
    entry.close();
    resetTaskWatchdogIfSubscribed();
  }
  dir.close();
  for (const auto& p : toDelete) {
    Storage.remove(p.c_str());
    resetTaskWatchdogIfSubscribed();
  }
}

struct CollageState {
  uint32_t magic = 0x434F4C32u;
  uint16_t version = SleepCollageLayout::kBgCacheVersion;
  uint16_t width = 0;
  uint16_t height = 0;
  uint16_t totalBg = 0;
  uint32_t libraryHash = 0;
};

constexpr char kCollageStatePath[] = "/.crosspoint/collage_state.bin";

bool loadCollageState(CollageState& out) {
  auto f = Storage.open(kCollageStatePath);
  if (!f || f.isDirectory()) return false;
  const bool ok = f.read(reinterpret_cast<uint8_t*>(&out), sizeof(out)) == sizeof(out) && out.magic == 0x434F4C32u;
  f.close();
  return ok;
}

void saveCollageState(const CollageState& state) {
  auto f = Storage.open(kCollageStatePath, O_WRONLY | O_CREAT | O_TRUNC);
  if (!f) return;
  f.write(reinterpret_cast<const uint8_t*>(&state), sizeof(state));
  f.close();
}

void blitRotatedCard(const GfxRenderer& renderer, const uint8_t* bits, const int w, const int h, const int stride,
                     const int cx, const int cy, const float angleRad, const int matPad, const int shadowDx,
                     const int shadowDy, const int shadowInk, const int borderInk) {
  const int scrW = renderer.getScreenWidth();
  const int scrH = renderer.getScreenHeight();
  const int totalW = w + matPad * 2;
  const int totalH = h + matPad * 2;
  const int cosQ10 = static_cast<int>(std::cos(angleRad) * kFixedOne);
  const int sinQ10 = static_cast<int>(std::sin(angleRad) * kFixedOne);
  const int absCos = std::abs(cosQ10);
  const int absSin = std::abs(sinQ10);
  const int extX = (totalW * absCos + totalH * absSin) / (2 * kFixedOne) + 4;
  const int extY = (totalH * absCos + totalW * absSin) / (2 * kFixedOne) + 4;
  const int left = std::max(0, cx - extX);
  const int right = std::min(scrW, cx + extX + shadowDx + 2);
  const int top = std::max(0, cy - extY);
  const int bottom = std::min(scrH, cy + extY + shadowDy + 2);
  if (left >= right || top >= bottom) return;

  // Drop shadow (if enabled)
  if (shadowInk > 0 && (shadowDx != 0 || shadowDy != 0)) {
    for (int py = top; py < bottom; ++py) {
      if ((py & 63) == 0) resetTaskWatchdogIfSubscribed();
      const int dy = py - (cy + shadowDy);
      int u = (left - (cx + shadowDx)) * cosQ10 + dy * sinQ10 + (totalW * kFixedOne) / 2;
      int v = -(left - (cx + shadowDx)) * sinQ10 + dy * cosQ10 + (totalH * kFixedOne) / 2;
      for (int px = left; px < right; ++px, u += cosQ10, v -= sinQ10) {
        const int pu = u >> 10;
        const int pv = v >> 10;
        if (pu >= 0 && pu < totalW && pv >= 0 && pv < totalH && kBayer4[py & 3][px & 3] < shadowInk) {
          renderer.drawPixel(px, py, true);
        }
      }
    }
  }

  // White mat + crisp border + opaque 1-bit cover body
  for (int py = top; py < bottom; ++py) {
    if ((py & 63) == 0) resetTaskWatchdogIfSubscribed();
    const int dy = py - cy;
    int u = (left - cx) * cosQ10 + dy * sinQ10 + (totalW * kFixedOne) / 2;
    int v = -(left - cx) * sinQ10 + dy * cosQ10 + (totalH * kFixedOne) / 2;
    for (int px = left; px < right; ++px, u += cosQ10, v -= sinQ10) {
      const int pu = u >> 10;
      const int pv = v >> 10;
      if (pu < 0 || pu >= totalW || pv < 0 || pv >= totalH) continue;
      const bool onOuterBorder = (pu == 0 || pv == 0 || pu == totalW - 1 || pv == totalH - 1);
      if (onOuterBorder) {
        renderer.drawPixel(px, py, kBayer4[py & 3][px & 3] < borderInk);
        continue;
      }
      const int iu = pu - matPad;
      const int iv = pv - matPad;
      if (iu < 0 || iu >= w || iv < 0 || iv >= h) {
        renderer.drawPixel(px, py, false);  // crisp white mat
      } else {
        const bool black = (bits[iv * stride + (iu >> 3)] & (0x80u >> (iu & 7))) != 0;
        renderer.drawPixel(px, py, black);
      }
    }
  }
}

void drawTypographicHeroFallback(const GfxRenderer& renderer, const int cx, const int cy, const int w, const int h,
                                 const std::string& title, const std::string& author) {
  constexpr int kMat = SleepCollageLayout::kWallMatPad;
  const int totalW = w + kMat * 2;
  const int totalH = h + kMat * 2;
  const int x0 = cx - totalW / 2;
  const int y0 = cy - totalH / 2;

  renderer.fillRect(x0, y0, totalW, totalH, false);
  SketchDraw::drawSketchRoundedRect(renderer, x0, y0, totalW, totalH, 0, 1, true, 5);
  SketchDraw::drawSketchRoundedRect(renderer, x0 + kMat, y0 + kMat, w, h, 0, 2, true, 7);

  const int innerX = x0 + kMat + 8;
  const int innerW = w - 16;
  const int titleFont = renderer.filenameFontId(PLAYPEN_12_FONT_ID);
  const int authorFont = renderer.filenameFontId(PLAYPEN_10_FONT_ID);

  const auto titleLines =
      renderer.wrappedText(titleFont, title.empty() ? "CrossImple" : title.c_str(), innerW, 4, EpdFontFamily::BOLD);
  int ty = y0 + kMat + 16;
  for (const auto& line : titleLines) {
    const int lw = renderer.getTextWidth(titleFont, line.c_str(), EpdFontFamily::BOLD);
    renderer.drawText(titleFont, innerX + std::max(0, (innerW - lw) / 2), ty, line.c_str(), true, EpdFontFamily::BOLD);
    ty += renderer.getLineHeight(titleFont) + 2;
  }

  if (!author.empty()) {
    const int divY = std::min(y0 + totalH - kMat - 42, ty + 8);
    SketchDraw::drawSketchLine(renderer, innerX + 12, divY, innerX + innerW - 12, divY, 2, true, 11);
    const auto authorLines = renderer.wrappedText(authorFont, author.c_str(), innerW, 2);
    int ay = divY + 8;
    for (const auto& line : authorLines) {
      const int lw = renderer.getTextWidth(authorFont, line.c_str());
      renderer.drawText(authorFont, innerX + std::max(0, (innerW - lw) / 2), ay, line.c_str(), true);
      ay += renderer.getLineHeight(authorFont) + 2;
    }
  }
}
}  // namespace

namespace SleepCollage {

bool render(const GfxRenderer& renderer, const std::string& currentBookPath, const std::string& bookTitle,
            const std::string& bookAuthor, const std::string& heroCoverPath) {
  if (currentBookPath.empty()) return false;

  const uint32_t buildStartMs = millis();
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  const int panelH = renderer.getDisplayHeight();
  const bool usePsramCanvas = psramHeapAvailable();

  HeapByteBuffer psramCanvas;
  const size_t canvasBytes = static_cast<size_t>(renderer.getDisplayWidthBytes()) * panelH;
  if (usePsramCanvas) {
    psramCanvas = makePsramByteBufferNoThrow(canvasBytes);
    if (!psramCanvas) {
      LOG_ERR("SLP", "Collage OOM allocating %u-byte PSRAM canvas", static_cast<unsigned>(canvasBytes));
      return false;
    }
    renderer.beginStripTarget(psramCanvas.get(), 0, panelH);
  }
  renderer.clearScreen(0xFF);

  // Skip SD directory scan on repeated sleeps within the same session (T3).
  static bool sSessionVerified = false;
  static uint32_t sSessionHash = 0;
  static uint16_t sSessionW = 0;
  static uint16_t sSessionH = 0;
  static uint16_t sSessionTotalBg = 0;

  std::vector<std::string> libraryBooks;
  uint32_t libraryHash = 0;
  int totalBg = 0;
  if (sSessionVerified && sSessionW == width && sSessionH == height) {
    libraryHash = sSessionHash;
    totalBg = sSessionTotalBg;
  } else {
    collectBookPaths(std::string(), libraryBooks);
    libraryHash = SleepCollageLayout::computeLibraryHash(libraryBooks);
  }

  char bgCachePath[80];
  std::snprintf(bgCachePath, sizeof(bgCachePath), "/.crosspoint/collage_bg%d_%dx%d_%08x.bmp",
                SleepCollageLayout::kBgCacheVersion, width, height, static_cast<unsigned>(libraryHash));

  bool bgFromCache = false;
  if (Storage.exists(bgCachePath)) {
    auto bgFile = Storage.open(bgCachePath);
    if (bgFile) {
      Bitmap bgBmp(bgFile);
      if (bgBmp.parseHeaders() == BmpReaderError::Ok && bgBmp.is1Bit() && bgBmp.getWidth() == width &&
          bgBmp.getHeight() == height && renderer.drawBitmap(bgBmp, 0, 0, width, height)) {
        bgFromCache = true;
      }
      bgFile.close();
    }
  }

  if (!bgFromCache) {
    if (libraryBooks.empty()) {
      collectBookPaths(std::string(), libraryBooks);
      libraryHash = SleepCollageLayout::computeLibraryHash(libraryBooks);
      std::snprintf(bgCachePath, sizeof(bgCachePath), "/.crosspoint/collage_bg%d_%dx%d_%08x.bmp",
                    SleepCollageLayout::kBgCacheVersion, width, height, static_cast<unsigned>(libraryHash));
    }
    uint32_t rng = libraryHash;
    for (int i = static_cast<int>(libraryBooks.size()) - 1; i > 0; --i) {
      const int j = static_cast<int>(SleepCollageLayout::xorshift32(rng) % static_cast<uint32_t>(i + 1));
      std::swap(libraryBooks[i], libraryBooks[j]);
    }

    const int targetUnique = usePsramCanvas ? 32 : 12;
    std::vector<std::string> bgCovers;
    bgCovers.reserve(targetUnique);
    for (const auto& bookPath : libraryBooks) {
      resetTaskWatchdogIfSubscribed();
      if (static_cast<int>(bgCovers.size()) >= targetUnique) break;
      auto thumb = resolveExistingThumb(bookPath);
      if (!thumb.empty()) bgCovers.push_back(std::move(thumb));
    }
    if (static_cast<int>(bgCovers.size()) < targetUnique) {
      for (const auto& bookPath : libraryBooks) {
        resetTaskWatchdogIfSubscribed();
        if (static_cast<int>(bgCovers.size()) >= targetUnique) break;
        if (!resolveExistingThumb(bookPath).empty()) continue;
        auto thumb = resolveOrExtractThumb(bookPath, renderer);
        if (!thumb.empty()) bgCovers.push_back(std::move(thumb));
      }
    }
    libraryBooks.clear();
    libraryBooks.shrink_to_fit();

    if (!bgCovers.empty()) {
      auto placements = SleepCollageLayout::buildBgPlacements(bgCovers.size(), rng, width, height);
      // T5: Group placements by coverIndex so each cover decodes once and frees immediately (~3 KB peak).
      std::sort(placements.begin(), placements.end(),
                [](const SleepCollageLayout::BgPlacement& a, const SleepCollageLayout::BgPlacement& b) {
                  return a.coverIndex < b.coverIndex;
                });

      totalBg = 0;
      size_t idx = 0;
      while (idx < placements.size()) {
        const size_t covIdx = placements[idx].coverIndex;
        size_t endIdx = idx;
        while (endIdx < placements.size() && placements[endIdx].coverIndex == covIdx) ++endIdx;

        int cw = 0, ch = 0, cstride = 0;
        std::unique_ptr<uint8_t[]> cardBits;
        const bool decoded = decodeCoverTo1Bit(bgCovers[covIdx], placements[idx].cardW, placements[idx].cardH, 108, 12,
                                               cw, ch, cstride, cardBits);
        if (decoded) {
          for (size_t k = idx; k < endIdx; ++k) {
            resetTaskWatchdogIfSubscribed();
            const auto& p = placements[k];
            if (p.isCenterHeroSlot) continue;  // T1: keep center slot clear for currently reading cover
            blitRotatedCard(renderer, cardBits.get(), cw, ch, cstride, p.cx, p.cy, p.angleDeg * kDegToRad,
                            SleepCollageLayout::kWallMatPad, SleepCollageLayout::kWallShadowDx,
                            SleepCollageLayout::kWallShadowDy, SleepCollageLayout::kWallShadowInk,
                            SleepCollageLayout::kWallBorderInk);
            ++totalBg;
          }
        }
        idx = endIdx;
      }
    }

    if (!bgCovers.empty()) {
      Storage.mkdir("/.crosspoint");
      const uint8_t* bgPixels = usePsramCanvas ? psramCanvas.get() : renderer.getFrameBuffer();
      if (bgPixels) {
        constexpr char kTmpCachePath[] = "/.crosspoint/collage_bg.tmp";
        Storage.remove(kTmpCachePath);
        if (ScreenshotUtil::saveFramebufferAsBmp(kTmpCachePath, bgPixels, renderer.getDisplayWidth(), panelH)) {
          Storage.remove(bgCachePath);
          if (Storage.rename(kTmpCachePath, bgCachePath)) {
            cleanupOldCollageCaches(bgCachePath);
            CollageState st;
            st.width = static_cast<uint16_t>(width);
            st.height = static_cast<uint16_t>(height);
            st.totalBg = static_cast<uint16_t>(totalBg);
            st.libraryHash = libraryHash;
            saveCollageState(st);
          } else {
            Storage.remove(kTmpCachePath);
          }
        }
      }
    }
  } else {
    if (totalBg == 0) {
      CollageState st;
      if (loadCollageState(st) && st.version == SleepCollageLayout::kBgCacheVersion && st.width == width &&
          st.height == height && st.libraryHash == libraryHash) {
        totalBg = st.totalBg;
      }
    }
    libraryBooks.clear();
    libraryBooks.shrink_to_fit();
  }

  sSessionVerified = true;
  sSessionHash = libraryHash;
  sSessionW = static_cast<uint16_t>(width);
  sSessionH = static_cast<uint16_t>(height);
  sSessionTotalBg = static_cast<uint16_t>(totalBg);

  // T1 + T2: Clear center tile cleanly, then draw currently reading cover (or typographic fallback).
  const int heroCX = width / 2;
  const int heroCY = height / 2;
  fillRotatedTileWhite(renderer, heroCX, heroCY, SleepCollageLayout::kWallCardW, SleepCollageLayout::kWallCardH,
                       SleepCollageLayout::kWallMatPad, SleepCollageLayout::kWallTiltDeg * kDegToRad);
  int heroW = SleepCollageLayout::kWallCardW;
  int heroH = SleepCollageLayout::kWallCardH;
  int heroStride = 0;
  std::unique_ptr<uint8_t[]> heroBits;
  bool heroImageOk = !heroCoverPath.empty() &&
                     decodeCoverTo1Bit(heroCoverPath, SleepCollageLayout::kWallCardW, SleepCollageLayout::kWallCardH,
                                       108, 12, heroW, heroH, heroStride, heroBits);

  if (heroImageOk) {
    blitRotatedCard(renderer, heroBits.get(), heroW, heroH, heroStride, heroCX, heroCY,
                    SleepCollageLayout::kWallTiltDeg * kDegToRad, SleepCollageLayout::kWallMatPad,
                    SleepCollageLayout::kWallShadowDx, SleepCollageLayout::kWallShadowDy,
                    SleepCollageLayout::kWallShadowInk, SleepCollageLayout::kWallBorderInk);
    heroBits.reset();
  } else {
    drawTypographicHeroFallback(renderer, heroCX, heroCY, SleepCollageLayout::kWallCardW,
                                SleepCollageLayout::kWallCardH, bookTitle, bookAuthor);
  }

  if (usePsramCanvas) {
    renderer.endStripTarget();
    uint8_t* fb = renderer.getFrameBuffer();
    if (!fb) return false;
    std::memcpy(fb, psramCanvas.get(), canvasBytes);
  }

  LOG_INF("SLP", "Collage built in %lu ms (bg=%d, psram=%d)", static_cast<unsigned long>(millis() - buildStartMs),
          totalBg, usePsramCanvas ? 1 : 0);
  return true;
}

}  // namespace SleepCollage
