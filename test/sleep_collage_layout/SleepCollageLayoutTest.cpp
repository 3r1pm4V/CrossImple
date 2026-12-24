#include <gtest/gtest.h>

#include <cmath>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "SleepCollageLayout.h"

namespace {

using namespace SleepCollageLayout;

TEST(SleepCollageLayoutTest, ConstantsMatchUniformDiagonalWallSpec) {
  EXPECT_EQ(kScreenW, 480);
  EXPECT_EQ(kScreenH, 800);
  EXPECT_EQ(kBgCacheVersion, 10);
  EXPECT_EQ(kWallCardW, 124);
  EXPECT_EQ(kWallCardH, 186);
  EXPECT_FLOAT_EQ(kWallTiltDeg, 30.0f);
  EXPECT_EQ(kWallMatPad, 2);
}

TEST(SleepCollageLayoutTest, PlacementsAreUniform30DegAndAvoidAdjacentDuplicates) {
  const auto placements = buildBgPlacements(8, 12345u);
  EXPECT_GE(placements.size(), 20u);

  std::map<std::pair<int, int>, size_t> grid;
  bool hasCenterHeroSlot = false;
  for (const auto& p : placements) {
    EXPECT_EQ(p.cardW, kWallCardW);
    EXPECT_EQ(p.cardH, kWallCardH);
    EXPECT_FLOAT_EQ(p.angleDeg, 30.0f);
    EXPECT_LT(p.coverIndex, 8u);
    if (p.isCenterHeroSlot) {
      hasCenterHeroSlot = true;
      EXPECT_EQ(p.cx, kScreenW / 2);
      EXPECT_EQ(p.cy, kScreenH / 2);
    }
    grid[{p.row, p.col}] = p.coverIndex;
  }
  EXPECT_TRUE(hasCenterHeroSlot);

  for (const auto& [rc, idx] : grid) {
    auto leftIt = grid.find({rc.first, rc.second - 1});
    if (leftIt != grid.end()) EXPECT_NE(idx, leftIt->second);
    auto upIt = grid.find({rc.first - 1, rc.second});
    if (upIt != grid.end()) EXPECT_NE(idx, upIt->second);
  }
}

TEST(SleepCollageLayoutTest, PlacementsHandleFewOrZeroCoversSafely) {
  EXPECT_TRUE(buildBgPlacements(0, 1u).empty());

  const auto single = buildBgPlacements(1, 99u);
  EXPECT_FALSE(single.empty());
  for (const auto& p : single) {
    EXPECT_EQ(p.coverIndex, 0u);
  }

  const auto two = buildBgPlacements(2, 77u);
  std::map<std::pair<int, int>, size_t> grid;
  for (const auto& p : two) grid[{p.row, p.col}] = p.coverIndex;
  for (const auto& [rc, idx] : grid) {
    auto leftIt = grid.find({rc.first, rc.second - 1});
    if (leftIt != grid.end()) EXPECT_NE(idx, leftIt->second);
  }
}

TEST(SleepCollageLayoutTest, WallSpansFullHeightAndWidth) {
  const auto placements = buildBgPlacements(8, 12345u);
  int minCx = kScreenW, maxCx = 0;
  int minCy = kScreenH, maxCy = 0;
  for (const auto& p : placements) {
    if (p.cx < minCx) minCx = p.cx;
    if (p.cx > maxCx) maxCx = p.cx;
    if (p.cy < minCy) minCy = p.cy;
    if (p.cy > maxCy) maxCy = p.cy;
  }
  EXPECT_LE(minCx, 40);
  EXPECT_GE(maxCx, kScreenW - 40);
  EXPECT_LE(minCy, 40);
  EXPECT_GE(maxCy, kScreenH - 40);
}

TEST(SleepCollageLayoutTest, FitAspectPreservingWorks) {
  int w = 0, h = 0;
  fitAspectPreserving(300, 450, kWallCardW, kWallCardH, w, h);
  EXPECT_LE(w, kWallCardW);
  EXPECT_LE(h, kWallCardH);
  EXPECT_NEAR(static_cast<double>(w) / h, 300.0 / 450.0, 0.02);

  fitAspectPreserving(800, 400, kWallCardW, kWallCardH, w, h);
  EXPECT_EQ(w, kWallCardW);
  EXPECT_EQ(h, kWallCardW / 2);

  fitAspectPreserving(400, 400, kWallCardW, kWallCardH, w, h);
  EXPECT_EQ(w, kWallCardW);
  EXPECT_EQ(h, kWallCardW);
}

TEST(SleepCollageLayoutTest, LibraryHashChangesWhenBookListChanges) {
  const std::vector<std::string> a = {"/books/a.epub", "/books/b.epub"};
  const std::vector<std::string> b = {"/books/b.epub", "/books/a.epub"};
  const std::vector<std::string> c = {"/books/a.epub", "/books/b.epub", "/books/c.epub"};
  EXPECT_EQ(computeLibraryHash(a), computeLibraryHash(b));
  EXPECT_NE(computeLibraryHash(a), computeLibraryHash(c));
}

}  // namespace
