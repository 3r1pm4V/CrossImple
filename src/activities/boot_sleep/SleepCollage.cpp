#include "SleepCollage.h"

#include <Bitmap.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <string_view>
#include <utility>

#include "RecentBooksStore.h"
#include "SleepCoverAssets.h"
#include "util/ScreenshotUtil.h"
#include "util/TaskWatchdog.h"

namespace {
constexpr char kCacheRoot[] = "/.crosspoint";
constexpr int kMaxCovers = 15;
constexpr int kSwirlCount = 64;
constexpr int kSampleWidth = 80;
constexpr int kSampleHeight = 112;
constexpr int kSampleStride = kSampleWidth / 4;
constexpr int kSampleBytes = kSampleStride * kSampleHeight;
constexpr int kMaxCoverRowBytes = 4096;
constexpr int kFixedOne = 1024;
constexpr uint8_t kDither[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

std::string_view parentDirectory(const std::string_view path) {
  const auto slash = path.find_last_of('/');
  return slash == std::string_view::npos ? std::string_view{} : path.substr(0, slash);
}

std::string findCoverInCache(const std::string& directory) {
  auto dir = Storage.open(directory.c_str());
  if (!dir || !dir.isDirectory()) return {};
  std::string fullCover;
  char name[96];
  for (int i = 0; i < 96; ++i) {
    auto entry = dir.openNextFile();
    if (!entry) break;
    if (entry.isDirectory() || !entry.getName(name, sizeof(name)) || !FsHelpers::hasBmpExtension(name)) continue;
    const std::string_view filename(name);
    if (filename.starts_with("thumb_")) {
      return directory + "/" + name;
    } else if (fullCover.empty() && (filename == "cover.bmp" || filename.starts_with("cover_"))) {
      fullCover = directory + "/" + name;
    }
  }
  return fullCover;
}

using Covers = std::array<std::string, kMaxCovers>;

int collectCovers(Covers& covers) {
  int count = 0;
  const auto add = [&](std::string path) {
    if (count >= kMaxCovers) return;
    if (path.empty()) return;
    const auto directory = parentDirectory(path);
    const auto duplicate = std::any_of(covers.begin(), covers.begin() + count, [&](const std::string& cover) {
      return path == cover || (directory.starts_with("/.crosspoint/") && directory == parentDirectory(cover));
    });
    if (!duplicate) covers[count++] = std::move(path);
  };

  for (const auto& book : RECENT_BOOKS.getBooks()) {
    if (count == kMaxCovers) return count;
    if (!book.coverBmpPath.empty() && Storage.exists(book.coverBmpPath.c_str())) {
      add(book.coverBmpPath);
    } else {
      auto reusable = SleepCoverAssets::reusableCoverPathFor(book.path);
      if (!reusable.empty()) {
        if (Storage.exists(reusable.c_str())) {
          add(std::move(reusable));
        } else {
          add(findCoverInCache(std::string(parentDirectory(reusable))));
        }
      }
    }
  }

  auto root = Storage.open(kCacheRoot);
  if (!root || !root.isDirectory()) return count;
  char name[64];
  // Bound the directory walk even on cards with years of cached books.
  for (int i = 0; i < 128 && count < kMaxCovers; ++i) {
    resetTaskWatchdogIfSubscribed();
    auto entry = root.openNextFile();
    if (!entry) break;
    if (!entry.isDirectory() || !entry.getName(name, sizeof(name))) continue;
    const std::string_view folder(name);
    if (!folder.starts_with("epub_") && !folder.starts_with("xtc_") && !folder.starts_with("txt_")) continue;
    const auto directory = std::string(kCacheRoot) + "/" + name;
    entry.close();
    add(findCoverInCache(directory));
  }
  return count;
}

uint8_t sampleAt(const uint8_t* row, const int x) { return (row[x / 4] >> (6 - 2 * (x % 4))) & 3; }

bool sampleCover(const std::string& path, uint8_t* sample, int& outSrcW, int& outSrcH) {
  auto file = Storage.open(path.c_str());
  if (!file || file.isDirectory()) return false;
  Bitmap bitmap(file);
  if (bitmap.parseHeaders() != BmpReaderError::Ok || bitmap.getRowBytes() > kMaxCoverRowBytes ||
      bitmap.getWidth() <= 0 || bitmap.getHeight() <= 0) {
    return false;
  }
  outSrcW = bitmap.getWidth();
  outSrcH = bitmap.getHeight();
  auto raw = makeUniqueNoThrow<uint8_t[]>(bitmap.getRowBytes());
  auto row = makeUniqueNoThrow<uint8_t[]>((bitmap.getWidth() + 3) / 4);
  if (!raw || !row) return false;

  int sampledRow = 0;
  for (int y = 0; sampledRow < kSampleHeight; ++y) {
    if ((y & 31) == 0) resetTaskWatchdogIfSubscribed();
    if (bitmap.readNextRow(row.get(), raw.get()) != BmpReaderError::Ok) return false;
    while (sampledRow < kSampleHeight && sampledRow * bitmap.getHeight() / kSampleHeight == y) {
      const int topDownRow = bitmap.isTopDown() ? sampledRow : kSampleHeight - 1 - sampledRow;
      auto* output = sample + topDownRow * kSampleStride;
      for (int x = 0; x < kSampleWidth; x += 4) {
        uint8_t packed = 0;
        for (int bit = 0; bit < 4; ++bit) {
          packed = (packed << 2) | sampleAt(row.get(), (x + bit) * bitmap.getWidth() / kSampleWidth);
        }
        output[x / 4] = packed;
      }
      ++sampledRow;
    }
  }
  return true;
}

struct CollageSlot {
  int cx = 0;
  int cy = 0;
  int w = 0;
  int cosQ10 = kFixedOne;
  int sinQ10 = 0;
};

bool insideRounded(const int u, const int v, const int w, const int h, const int radius) {
  if (u < 0 || v < 0 || u >= w || v >= h) return false;
  const int r = std::min(radius, std::min(w, h) / 2);
  const int cx = std::max(r - u, u - (w - 1 - r));
  const int cy = std::max(r - v, v - (h - 1 - r));
  return cx <= 0 || cy <= 0 || cx * cx + cy * cy <= r * r;
}

bool onRoundedBorder(const int u, const int v, const int w, const int h, const int radius) {
  if (u < 1 || v < 1 || u >= w - 1 || v >= h - 1) return true;
  const int r = std::min(radius, std::min(w, h) / 2);
  const int cx = std::max(r - u, u - (w - 1 - r));
  const int cy = std::max(r - v, v - (h - 1 - r));
  return cx > 0 && cy > 0 && cx * cx + cy * cy >= (r - 1) * (r - 1);
}

void drawTiltedCard(const GfxRenderer& renderer, const uint8_t* sample, const CollageSlot& s, const int cardH,
                    const int radius) {
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  const int absCos = std::abs(s.cosQ10);
  const int absSin = std::abs(s.sinQ10);
  const int extentX = (s.w * absCos + cardH * absSin) / (2 * kFixedOne) + 4;
  const int extentY = (cardH * absCos + s.w * absSin) / (2 * kFixedOne) + 4;
  const int left = std::max(0, s.cx - extentX);
  const int right = std::min(width, s.cx + extentX + 4);
  const int top = std::max(0, s.cy - extentY);
  const int bottom = std::min(height, s.cy + extentY + 6);
  if (left >= right || top >= bottom) return;

  // Soft drop shadow first (offset +2, +4).
  for (int y = top; y < bottom; ++y) {
    const int dy = y - (s.cy + 4);
    int u = (left - (s.cx + 2)) * s.cosQ10 + dy * s.sinQ10 + (s.w * kFixedOne) / 2;
    int v = -(left - (s.cx + 2)) * s.sinQ10 + dy * s.cosQ10 + (cardH * kFixedOne) / 2;
    for (int x = left; x < right; ++x, u += s.cosQ10, v -= s.sinQ10) {
      const int pu = u / kFixedOne;
      const int pv = v / kFixedOne;
      if (insideRounded(pu, pv, s.w, cardH, radius) && kDither[y & 3][x & 3] < 4) {
        renderer.drawPixel(x, y, true);
      }
    }
  }

  // Card body: soft washed-out 1-bit dither + subtle rounded outline.
  for (int y = top; y < bottom; ++y) {
    if ((y & 63) == 0) resetTaskWatchdogIfSubscribed();
    const int dy = y - s.cy;
    int u = (left - s.cx) * s.cosQ10 + dy * s.sinQ10 + (s.w * kFixedOne) / 2;
    int v = -(left - s.cx) * s.sinQ10 + dy * s.cosQ10 + (cardH * kFixedOne) / 2;
    for (int x = left; x < right; ++x, u += s.cosQ10, v -= s.sinQ10) {
      const int pu = u / kFixedOne;
      const int pv = v / kFixedOne;
      if (!insideRounded(pu, pv, s.w, cardH, radius)) continue;
      const auto* row = sample + (pv * kSampleHeight / cardH) * kSampleStride;
      const int ink = onRoundedBorder(pu, pv, s.w, cardH, radius) ? 6
                                                                   : 1 + (3 - sampleAt(row, pu * kSampleWidth / s.w)) * 3;
      renderer.drawPixel(x, y, kDither[y & 3][x & 3] < ink);
    }
  }
}

bool drawCachedBackground(const GfxRenderer& renderer, const std::string& path) {
  auto file = Storage.open(path.c_str());
  if (!file) return false;
  Bitmap bitmap(file);
  return bitmap.parseHeaders() == BmpReaderError::Ok && bitmap.is1Bit() &&
         bitmap.getWidth() == renderer.getScreenWidth() && bitmap.getHeight() == renderer.getScreenHeight() &&
         renderer.drawBitmap(bitmap, 0, 0, bitmap.getWidth(), bitmap.getHeight());
}
}  // namespace

namespace SleepCollage {
void drawBackground(const GfxRenderer& renderer, const uint16_t libraryBookCount) {
  const auto path = std::string(kCacheRoot) + "/sleep_collage_v3_" + std::to_string(renderer.getScreenWidth()) + "x" +
                    std::to_string(renderer.getScreenHeight()) + ".bmp";
  const auto countPath = path + ".count";
  const uint16_t counts[] = {libraryBookCount, static_cast<uint16_t>(RECENT_BOOKS.getCount())};
  renderer.clearScreen();
  {
    auto file = Storage.open(countPath.c_str());
    uint16_t cachedCounts[2]{};
    const bool match = file && file.read(cachedCounts, sizeof(cachedCounts)) == sizeof(cachedCounts) &&
                       cachedCounts[0] == counts[0] && cachedCounts[1] == counts[1];
    file.close();
    if (match && drawCachedBackground(renderer, path)) return;
  }
  renderer.clearScreen();
  auto covers = makeUniqueNoThrow<Covers>();
  if (!covers) {
    LOG_ERR("SLP", "Could not allocate collage cover paths");
    return;
  }
  const int count = collectCovers(*covers);
  if (count == 0) return;

  // Up to 33,600 bytes of packed samples, needed only while rebuilding the background.
  int capacity = count;
  auto samples = makePsramByteBufferNoThrow(capacity * kSampleBytes);
  while (!samples && capacity > 0) {
    samples = makeHeapByteBufferNoThrow(capacity * kSampleBytes);
    if (!samples) capacity /= 2;
  }
  if (!samples) {
    LOG_ERR("SLP", "Could not allocate %d bytes for a collage cover sample", kSampleBytes);
    return;
  }

  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  const int cardH = height * 24 / 100;
  const int radius = std::max(5, width * 10 / 684);

  int cardW[kMaxCovers]{};
  int validCount = 0;
  for (int i = 0; i < count && validCount < capacity; ++i) {
    resetTaskWatchdogIfSubscribed();
    int srcW = 0;
    int srcH = 0;
    if (!sampleCover((*covers)[i], samples.get() + validCount * kSampleBytes, srcW, srcH)) continue;
    cardW[validCount++] = std::clamp(cardH * srcW / srcH, cardH * 45 / 100, cardH * 95 / 100);
  }
  covers.reset();
  if (validCount == 0) return;

  // Build 64-card spiral/vortex placements (outer-to-inner) around center (width/2, height*43/100).
  const int swirlCenterX = width / 2;
  const int swirlCenterY = height * 43 / 100;
  const int minRadius = std::min(width, height) * 14 / 100;
  const int maxRadius = std::max(width, height) * 72 / 100;
  for (int i = 0; i < kSwirlCount; ++i) {
    resetTaskWatchdogIfSubscribed();
    // Draw outer cards first (i=0) so inner swirl cards overlap naturally.
    // sqrt(t) keeps area density uniform out to the screen corners.
    const float t = static_cast<float>(kSwirlCount - 1 - i) / static_cast<float>(kSwirlCount - 1);
    const float r = minRadius + (maxRadius - minRadius) * std::sqrt(t);
    const float theta = i * 2.399963f;  // Golden-angle spiral (~137.5 deg) for even coverage
    const float phi = theta + 1.570796f + ((i % 3) - 1) * 0.14f;
    const int coverIdx = i % validCount;
    const CollageSlot slot{swirlCenterX + static_cast<int>(r * std::cos(theta)),
                           swirlCenterY + static_cast<int>(r * std::sin(theta)), cardW[coverIdx],
                           static_cast<int>(std::cos(phi) * kFixedOne), static_cast<int>(std::sin(phi) * kFixedOne)};
    drawTiltedCard(renderer, samples.get() + coverIdx * kSampleBytes, slot, cardH, radius);
  }
  samples.reset();
  if (capacity < count) return;  // Retry with the full cover set on the next rebuild.

  // Invalidate before rewriting so an interrupted write never validates an old BMP.
  if (Storage.exists(countPath.c_str()) && !Storage.remove(countPath.c_str())) {
    LOG_ERR("SLP", "Could not invalidate collage cache");
    return;
  }
  if (!ScreenshotUtil::saveFramebufferAsBmp(path.c_str(), renderer.getFrameBuffer(), renderer.getDisplayWidth(),
                                            renderer.getDisplayHeight())) {
    LOG_ERR("SLP", "Could not save collage background");
    return;
  }
  HalFile file;
  if (!Storage.openFileForWrite("SLP", countPath, file)) return;
  const bool written =
      file.write(reinterpret_cast<const uint8_t*>(counts), sizeof(counts)) == sizeof(counts) && file.sync();
  file.close();
  if (!written) {
    LOG_ERR("SLP", "Could not save collage cache counts");
    Storage.remove(countPath.c_str());
  }
}

bool drawHero(const GfxRenderer& renderer, const std::string& coverPath, const int centerX, const int centerY,
              const int maxWidth, const int maxHeight) {
  if (coverPath.empty() || maxWidth <= 0 || maxHeight <= 0) return false;
  auto file = Storage.open(coverPath.c_str());
  if (!file || file.isDirectory()) {
    LOG_ERR("COLLAGE", "Cannot open hero cover: %s", coverPath.c_str());
    file.close();
    return false;
  }
  Bitmap bitmap(file, true, ImageToneProfile::Legacy);
  if (bitmap.parseHeaders() != BmpReaderError::Ok || bitmap.getRowBytes() > kMaxCoverRowBytes ||
      bitmap.getWidth() <= 0 || bitmap.getHeight() <= 0) {
    LOG_ERR("COLLAGE", "Invalid hero cover: %s", coverPath.c_str());
    file.close();
    return false;
  }
  const int srcW = bitmap.getWidth();
  const int srcH = bitmap.getHeight();
  const float scale =
      std::min({1.0f, static_cast<float>(maxWidth) / srcW, static_cast<float>(maxHeight) / srcH});
  const int width = std::max(1, static_cast<int>(std::lround(srcW * scale)));
  const int height = std::max(1, static_cast<int>(std::lround(srcH * scale)));
  const int x = centerX - width / 2;
  const int y = centerY - height / 2;

  auto raw = makeUniqueNoThrow<uint8_t[]>(bitmap.getRowBytes());
  auto row = makeUniqueNoThrow<uint8_t[]>((srcW + 3) / 4);
  auto sum = makeUniqueNoThrow<uint16_t[]>(width);
  auto cnt = makeUniqueNoThrow<uint16_t[]>(width);
  auto errCurr = makeUniqueNoThrow<int16_t[]>(width + 2);
  auto errNext = makeUniqueNoThrow<int16_t[]>(width + 2);
  if (!raw || !row || !sum || !cnt || !errCurr || !errNext) {
    LOG_ERR("COLLAGE", "OOM allocating hero cover scratch");
    file.close();
    return false;
  }
  std::fill_n(sum.get(), width, 0);
  std::fill_n(cnt.get(), width, 0);
  std::fill_n(errCurr.get(), width + 2, 0);
  std::fill_n(errNext.get(), width + 2, 0);

  // Thin white card mat + crisp 1px frame + subtle 2px shadow around the active book cover.
  renderer.fillRect(x - 2, y - 2, width + 8, height + 8, true);
  renderer.fillRect(x - 4, y - 4, width + 8, height + 8, false);
  renderer.drawRect(x - 4, y - 4, width + 8, height + 8, 1, true);
  renderer.drawRect(x - 1, y - 1, width + 2, height + 2);

  // Box-average source pixels per target pixel so downscaled 1-bit/2-bit covers
  // preserve brightness instead of OR-ing dark pixels into solid black.
  const auto emitRow = [&](const int ty) {
    const int screenY = y + (bitmap.isTopDown() ? ty : height - 1 - ty);
    for (int dx = 0; dx < width; ++dx) {
      const int c = cnt[dx] > 0 ? cnt[dx] : 1;
      const int lum = std::clamp(static_cast<int>((sum[dx] * 255U) / (c * 3U)) + errCurr[dx + 1], 0, 255);
      const bool black = lum < 128;
      if (black) renderer.drawPixel(x + dx, screenY, true);
      const int err = lum - (black ? 0 : 255);
      errCurr[dx + 2] += static_cast<int16_t>((err * 7) / 16);
      errNext[dx] += static_cast<int16_t>((err * 3) / 16);
      errNext[dx + 1] += static_cast<int16_t>((err * 5) / 16);
      errNext[dx + 2] += static_cast<int16_t>(err / 16);
    }
    std::fill_n(sum.get(), width, 0);
    std::fill_n(cnt.get(), width, 0);
    std::swap(errCurr, errNext);
    std::fill_n(errNext.get(), width + 2, 0);
  };

  int activeTy = 0;
  for (int sy = 0; sy < srcH; ++sy) {
    if ((sy & 31) == 0) resetTaskWatchdogIfSubscribed();
    if (bitmap.readNextRow(row.get(), raw.get()) != BmpReaderError::Ok) {
      file.close();
      return false;
    }
    const int ty = std::min(height - 1, sy * height / srcH);
    if (ty != activeTy) {
      emitRow(activeTy);
      activeTy = ty;
    }
    for (int sx = 0; sx < srcW; ++sx) {
      const int dx = std::min(width - 1, sx * width / srcW);
      sum[dx] += sampleAt(row.get(), sx);
      cnt[dx]++;
    }
  }
  emitRow(activeTy);
  file.close();
  return true;
}
}  // namespace SleepCollage
