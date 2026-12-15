/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <react/renderer/graphics/CornerShape.h>
#include <limits>

namespace facebook::react::cornerShape {

TEST(CornerShape, scalesAllRadiiTogether) {
  EXPECT_DOUBLE_EQ(
      radiusScale({100, 100}, {80, 80, 80, 80, 10, 10, 0, 0}, {1, 1, 1, 1}),
      0.625);
}

TEST(CornerShape, constrainsOppositeConcaveCorners) {
  Radii radii{80, 80, 0, 0, 80, 80, 0, 0};
  EXPECT_DOUBLE_EQ(radiusScale({100, 100}, radii, {1, 1, 1, 1}), 1);
  EXPECT_NEAR(
      radiusScale({100, 100}, radii, {-1, 1, -1, 1}),
      100 / (80 * std::sqrt(2.)),
      1e-6);
  EXPECT_DOUBLE_EQ(
      radiusScale({100, 100}, radii, {-INFINITY, 1, -INFINITY, 1}), 0.625);
}

TEST(CornerShape, handlesDegenerateBoundsAndZeroRadii) {
  EXPECT_TRUE(contour({0, 100}, {}, {}).empty());
  auto points = contour({100, 50}, {}, {2, 0, -1, -INFINITY});
  ASSERT_EQ(points.size(), 4);
  EXPECT_EQ(points[0].x, 0);
  EXPECT_EQ(points[0].y, 0);
  EXPECT_EQ(points[2].x, 100);
  EXPECT_EQ(points[2].y, 50);
}

TEST(CornerShape, offsetsBevelAlongItsNormal) {
  std::vector<Point> points;
  corner({20, 20}, {3, 3}, 0, [&](Point point) { points.push_back(point); });
  ASSERT_EQ(points.size(), 2);
  for (auto point : points) {
    EXPECT_NEAR(point.x + point.y + 6, 20 + 3 * std::sqrt(2.), 1e-6);
  }
}

// https://drafts.csswg.org/css-borders-4/#border-aligned-corner-clip-out-path
TEST(CornerShape, outsetScoopExtendsTangentsToTargetEdges) {
  std::vector<Point> points;
  corner({20, 20}, {-3, -5}, -1, [&](Point p) { points.push_back(p); });
  ASSERT_GE(points.size(), 5);
  EXPECT_DOUBLE_EQ(points.front().x, 18);
  EXPECT_DOUBLE_EQ(points.front().y, 0);
  EXPECT_DOUBLE_EQ(points[1].y, 5);
  EXPECT_DOUBLE_EQ(points[points.size() - 2].x, 3);
  EXPECT_DOUBLE_EQ(points.back().x, 0);
  EXPECT_DOUBLE_EQ(points.back().y, 22);
}

TEST(CornerShape, outsetBevelAndRoundMeetBothTargetEdges) {
  for (double k : {0., 1., 2.}) {
    std::vector<Point> points;
    corner({20, 20}, {-5, -5}, k, [&](Point p) { points.push_back(p); });
    ASSERT_GE(points.size(), 2);
    const double extent = k == 0 ? 30 - 5 * std::sqrt(2.) : 25;
    EXPECT_NEAR(points.front().x, extent, 1e-6);
    EXPECT_NEAR(points.front().y, 0, 1e-6);
    EXPECT_NEAR(points.back().x, 0, 1e-6);
    EXPECT_NEAR(points.back().y, extent, 1e-6);
  }
}

TEST(CornerShape, shallowConcaveOutsetHasFiniteTangents) {
  std::vector<Point> points;
  corner({20, 30}, {-4, -8}, -0.5, [&](Point p) { points.push_back(p); });
  ASSERT_GE(points.size(), 5);
  EXPECT_DOUBLE_EQ(points.front().y, 0);
  EXPECT_DOUBLE_EQ(points.back().x, 0);
  for (size_t i = 1; i < points.size(); ++i) {
    EXPECT_LE(points[i].x, points[i - 1].x);
    EXPECT_GE(points[i].y, points[i - 1].y);
  }
}

TEST(CornerShape, largeOutsetStopsAtIntersectingMiters) {
  for (double k : {-1., -2., -std::numeric_limits<double>::infinity()}) {
    std::vector<Point> points;
    corner({20, 20}, {-30, -30}, k, [&](Point p) { points.push_back(p); });
    ASSERT_EQ(points.size(), 3);
    EXPECT_DOUBLE_EQ(points[0].y, 0);
    EXPECT_DOUBLE_EQ(points[1].x, 20);
    EXPECT_DOUBLE_EQ(points[1].y, 20);
    EXPECT_DOUBLE_EQ(points[2].x, 0);
  }
}

// https://drafts.csswg.org/css-borders-4/#outset-adjusted-border-radius
TEST(CornerShape, largeSpreadUsesOriginalBoxCoverage) {
  // A 100 x 100 box with 10px radii and 20px spread has 20% coverage.
  const auto points = contour({140, 140}, {10, 10}, {1}, {-20, -20, -20, -20});
  ASSERT_FALSE(points.empty());
  EXPECT_NEAR(points.front().y, 10 + 20 * (1 - 0.125 * (1 - 0.008)), 1e-5);
}

TEST(CornerShape, halfCornerMatchesCssInterpolationSpace) {
  EXPECT_DOUBLE_EQ(halfCorner(-INFINITY), 0);
  EXPECT_NEAR(halfCorner(-1), 1 - std::sqrt(0.5), 1e-12);
  EXPECT_DOUBLE_EQ(halfCorner(0), 0.5);
  EXPECT_NEAR(halfCorner(1), std::sqrt(0.5), 1e-12);
  EXPECT_NEAR(halfCorner(2), std::pow(0.5, 0.25), 1e-12);
  EXPECT_DOUBLE_EQ(halfCorner(INFINITY), 1);
}

TEST(CornerShape, insetDiamondClipsAtTheIntersectionOfTheBevels) {
  const auto path =
      contour({80, 80}, {50, 50, 50, 50, 50, 50, 50, 50}, {}, {10, 10, 10, 10});
  // Offset each diagonal by 10 along its normal. The inner diamond no
  // longer touches the edges of the padding box.
  const double tip = 10 * (std::sqrt(2.) - 1);
  ASSERT_EQ(path.size(), 4);
  for (auto p : path) {
    EXPECT_NEAR(std::abs(p.x - 40) + std::abs(p.y - 40), 40 - tip, 1e-6);
  }
}

TEST(CornerShape, overlappingNotchesLeaveNoInnerContour) {
  EXPECT_TRUE(contour(
                  {30, 30},
                  {20, 20, 20, 20, 20, 20, 20, 20},
                  {-INFINITY, -INFINITY, -INFINITY, -INFINITY},
                  {10, 10, 10, 10})
                  .empty());
}

TEST(CornerShape, adjacentScoopsMeetInsideTheTopEdge) {
  const auto path =
      contour({80, 100}, {50, 50, 50, 50}, {-1, -1}, {10, 10, 10, 10});
  ASSERT_FALSE(path.empty());
  const auto top = std::min_element(
      path.begin(), path.end(), [](Point a, Point b) { return a.y < b.y; });
  EXPECT_NEAR(top->x, 40, 1e-6);
  EXPECT_NEAR(top->y, std::sqrt(60. * 60 - 50. * 50) - 10, 0.1);
}

static double area(const std::vector<Point>& path) {
  double area = 0;
  for (size_t i = 0; i < path.size(); ++i) {
    const auto a = path[i];
    const auto b = path[(i + 1) % path.size()];
    area += a.x * b.y - a.y * b.x;
  }
  return area / 2;
}

TEST(CornerShape, threeOverlappingNotchesPreserveUncutCorner) {
  const auto path = contour(
      {30, 30},
      {20, 20, 20, 20, 20, 20, 0, 0},
      {-INFINITY, -INFINITY, -INFINITY, 1},
      {10, 10, 10, 10});
  ASSERT_FALSE(path.empty());
  EXPECT_NEAR(area(path), 100, 1e-6);
}

TEST(CornerShape, consumedBevelEmitsOnlyTheOrigin) {
  for (double inset : {40., 60.}) {
    std::vector<Point> points;
    corner({20, 20}, {inset, inset}, 0, [&](Point p) { points.push_back(p); });
    ASSERT_EQ(points.size(), 1);
    EXPECT_EQ(points.front().x, 0);
    EXPECT_EQ(points.front().y, 0);
  }
}

TEST(CornerShape, insetsCanConsumeTheEntireCorner) {
  const Radii r{20, 20, 20, 20, 20, 20, 20, 20};
  const auto bevel = contour({20, 20}, r, {}, {40, 40, 40, 40});
  const auto scoop = contour({20, 20}, r, {-1, -1, -1, -1}, {50, 50, 50, 50});
  const auto notch = contour({70, 95}, {20, 20}, {-INFINITY}, {30, 5, 0, 0});
  EXPECT_NEAR(area(bevel), 400, 1e-6);
  EXPECT_NEAR(area(scoop), 400, 1e-6);
  EXPECT_NEAR(area(notch), 6650, 1e-6);
}

TEST(CornerShape, bevelIntersectsOppositePaddingEdges) {
  const auto path = contour({60, 60}, {100, 100}, {}, {20, 20, 20, 20});
  // The bevel is displaced by 20 along its normal, even when its
  // intercepts lie beyond both opposite sides of the padding box.
  const double side = 60 - 20 * std::sqrt(2.);
  ASSERT_EQ(path.size(), 3);
  EXPECT_NEAR(area(path), side * side / 2, 1e-6);
  for (auto p : path)
    EXPECT_GE(p.x + p.y, 120 - side - 1e-6);
}

TEST(CornerShape, oppositeNotchesLeaveTwoSeparateSquares) {
  const auto path = contour(
      {30, 30},
      {20, 20, 0, 0, 20, 20},
      {-INFINITY, 1, -INFINITY, 1},
      {10, 10, 10, 10});
  ASSERT_EQ(path.size(), 9);
  ASSERT_LT(path[4].x, 0);
  EXPECT_NEAR(area({path.begin(), path.begin() + 4}), 100, 1e-6);
  EXPECT_NEAR(area({path.begin() + 5, path.end()}), 100, 1e-6);
  for (auto p : path) {
    if (p.x >= 0) {
      EXPECT_TRUE((p.x <= 10 && p.y >= 20) || (p.x >= 20 && p.y <= 10));
    }
  }
}

TEST(CornerShape, overlappingScoopsExcludeTheCenter) {
  const auto path = contour(
      {80, 80},
      {70.71f, 70.71f, 0, 0, 70.71f, 70.71f},
      {-1, 1, -1, 1},
      {10, 10, 10, 10});
  const auto split =
      std::find_if(path.begin(), path.end(), [](Point p) { return p.x < 0; });
  ASSERT_NE(split, path.end());
  EXPECT_GT(area({path.begin(), split}), 0);
  EXPECT_GT(area({split + 1, path.end()}), 0);
  for (auto p : path) {
    if (p.x >= 0) {
      EXPECT_TRUE((p.x < 40 && p.y > 40) || (p.x > 40 && p.y < 40));
    }
  }
}

} // namespace facebook::react::cornerShape
