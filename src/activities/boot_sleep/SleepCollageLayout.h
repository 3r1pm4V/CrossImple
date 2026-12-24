#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace SleepCollageLayout {

// Screen & cache version constants
constexpr int kScreenW = 480;
constexpr int kScreenH = 800;
constexpr int kBgCacheVersion = 10;

// Uniform 30-degree staggered diagonal wall (all covers equal size, angle, and sharpness)
constexpr int kWallCardW = 124;
constexpr int kWallCardH = 186;
constexpr int kWallMatPad = 2;
constexpr int kWallStepU = 132;
constexpr int kWallStepV = 194;
constexpr float kWallTiltDeg = 30.0f;
constexpr int kWallShadowDx = 0;
constexpr int kWallShadowDy = 0;
constexpr int kWallShadowInk = 0;
constexpr int kWallBorderInk = 16;

struct BgPlacement {
  int row = 0;
  int col = 0;
  int cx = 0;
  int cy = 0;
  int cardW = 0;
  int cardH = 0;
  float angleDeg = kWallTiltDeg;
  bool isCenterHeroSlot = false;
  size_t coverIndex = 0;
};

inline uint32_t fnv1a32(const std::string& s, uint32_t seed = 2166136261u) {
  uint32_t h = seed;
  for (const unsigned char c : s) {
    h ^= c;
    h *= 16777619u;
  }
  return h ? h : 0x9E3779B9u;
}

inline uint32_t xorshift32(uint32_t& state) {
  if (state == 0) state = 0x9E3779B9u;
  state ^= state << 13;
  state ^= state >> 17;
  state ^= state << 5;
  return state;
}

inline uint32_t computeLibraryHash(std::vector<std::string> paths) {
  std::sort(paths.begin(), paths.end());
  uint32_t h = 2166136261u;
  for (const auto& p : paths) {
    h = fnv1a32(p, h);
    h ^= 0xFFu;
    h *= 16777619u;
  }
  return h ? h : 0x9E3779B9u;
}

inline void fitAspectPreserving(const int srcW, const int srcH, const int maxW, const int maxH, int& outW, int& outH) {
  if (srcW <= 0 || srcH <= 0 || maxW <= 0 || maxH <= 0) {
    outW = std::max(1, maxW);
    outH = std::max(1, maxH);
    return;
  }
  const float scale = std::min(static_cast<float>(maxW) / static_cast<float>(srcW),
                               static_cast<float>(maxH) / static_cast<float>(srcH));
  outW = std::max(1, static_cast<int>(std::lround(static_cast<float>(srcW) * scale)));
  outH = std::max(1, static_cast<int>(std::lround(static_cast<float>(srcH) * scale)));
}

inline std::vector<BgPlacement> buildBgPlacements(const size_t uniqueCoverCount, uint32_t seed,
                                                  const int screenW = kScreenW, const int screenH = kScreenH) {
  std::vector<BgPlacement> out;
  if (uniqueCoverCount == 0) return out;

  constexpr float kDegToRad = 3.14159265f / 180.0f;
  const float rad = kWallTiltDeg * kDegToRad;
  const float cosA = std::cos(rad);
  const float sinA = std::sin(rad);
  const int totalW = kWallCardW + kWallMatPad * 2;
  const int totalH = kWallCardH + kWallMatPad * 2;
  const int extX = static_cast<int>(std::ceil((totalW * std::abs(cosA) + totalH * std::abs(sinA)) * 0.5f)) + 2;
  const int extY = static_cast<int>(std::ceil((totalH * std::abs(cosA) + totalW * std::abs(sinA)) * 0.5f)) + 2;

  const int centerX = screenW / 2;
  const int centerY = screenH / 2;

  constexpr int kMinR = -4;
  constexpr int kMaxR = 4;
  constexpr int kMinC = -5;
  constexpr int kMaxC = 5;
  constexpr int kRows = kMaxR - kMinR + 1;
  constexpr int kCols = kMaxC - kMinC + 1;
  std::vector<size_t> gridAssigned(static_cast<size_t>(kRows * kCols), 0);

  for (int r = kMinR; r <= kMaxR; ++r) {
    for (int c = kMinC; c <= kMaxC; ++c) {
      const int ri = r - kMinR;
      const int ci = c - kMinC;
      const int idx = ri * kCols + ci;
      const size_t leftIdx = (ci > 0) ? gridAssigned[idx - 1] : uniqueCoverCount;
      const size_t upIdx = (ri > 0) ? gridAssigned[idx - kCols] : uniqueCoverCount;

      size_t chosen = static_cast<size_t>(xorshift32(seed) % static_cast<uint32_t>(uniqueCoverCount));
      if (uniqueCoverCount >= 2 && (chosen == leftIdx || chosen == upIdx)) {
        const size_t start = chosen;
        for (size_t step = 1; step < uniqueCoverCount; ++step) {
          const size_t cand = (start + step) % uniqueCoverCount;
          if (cand != leftIdx && cand != upIdx) {
            chosen = cand;
            break;
          }
          if (uniqueCoverCount == 2 && cand != leftIdx) {
            chosen = cand;
          }
        }
      }
      gridAssigned[idx] = chosen;

      const float u = static_cast<float>(c * kWallStepU + ((r & 1) ? kWallStepU / 2 : 0));
      const float v = static_cast<float>(r * kWallStepV);
      const int cx = centerX + static_cast<int>(std::lround(u * cosA - v * sinA));
      const int cy = centerY + static_cast<int>(std::lround(u * sinA + v * cosA));

      if (cx + extX < 0 || cx - extX >= screenW || cy + extY < 0 || cy - extY >= screenH) {
        continue;
      }

      BgPlacement p;
      p.row = r;
      p.col = c;
      p.cx = cx;
      p.cy = cy;
      p.cardW = kWallCardW;
      p.cardH = kWallCardH;
      p.angleDeg = kWallTiltDeg;
      p.isCenterHeroSlot = (r == 0 && c == 0);
      p.coverIndex = chosen;
      out.push_back(p);
    }
  }
  return out;
}

}  // namespace SleepCollageLayout
