/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <react/renderer/components/virtuallist/VirtualListLayoutEngine.h>

#include <cassert>
#include <cmath>
#include <iostream>

using facebook::react::VirtualListLayoutEngine;

static void assertNear(double a, double b, double eps = 0.01) {
  if (std::abs(a - b) > eps) {
    std::cerr << "Expected " << a << " ~= " << b << std::endl;
    std::abort();
  }
}

static void testInitialLayoutAndPreboundSlots() {
  VirtualListLayoutEngine engine;
  engine.setEstimatedItemHeight(100.0);
  engine.setViewportHeight(350.0);
  engine.setPrefetchDistance(200.0);
  engine.setItemCount(100);
  engine.setSlotCount(12);

  // Simulate JS initial pre-binding of slots 0..11 to items 0..11.
  for (int i = 0; i < 12; ++i) {
    engine.onSlotBound(i, i);
  }

  VirtualListLayoutEngine::LayoutPlan plan;
  engine.computeLayout(plan);

  assert(plan.anchorIndex == 0);
  assertNear(plan.anchorOffset, 0.0);
  assert(plan.firstVisibleIndex == 0);
  assert(plan.lastVisibleIndex == 3);
  assert(plan.bindRequests.empty());
  assert(!plan.hasUrgentBinds);

  // Verify item 0..3 are visible at y = 0, 100, 200, 300.
  int visibleCount = 0;
  for (const auto& p : plan.placements) {
    if (p.visible) {
      visibleCount++;
      assertNear(p.y, p.itemIndex * 100.0);
    }
  }
  assert(visibleCount == 4);
}

static void testScrollAndSlotRecyclingWithUrgentAndPrefetchBinds() {
  VirtualListLayoutEngine engine;
  engine.setEstimatedItemHeight(100.0);
  engine.setViewportHeight(300.0);
  engine.setPrefetchDistance(100.0);
  engine.setItemCount(100);
  engine.setSlotCount(8);

  for (int i = 0; i < 8; ++i) {
    engine.onSlotBound(i, i);
  }

  VirtualListLayoutEngine::LayoutPlan plan;
  engine.computeLayout(plan);
  assert(plan.bindRequests.empty());

  // Jump scroll down by 2050px -> anchorIndex = 20, anchorOffset = 50.
  const double applied = engine.scrollBy(2050.0);
  assertNear(applied, 2050.0);
  assert(engine.getAnchorIndex() == 20);
  assertNear(engine.getAnchorOffset(), 50.0);

  engine.computeLayout(plan);
  assert(plan.firstVisibleIndex == 20);
  assert(plan.lastVisibleIndex == 23);
  assert(plan.hasUrgentBinds);

  // Visible items 20..23 must all have urgent bind requests.
  int urgentCount = 0;
  for (const auto& req : plan.bindRequests) {
    if (req.urgent) {
      urgentCount++;
      assert(req.itemIndex >= 20 && req.itemIndex <= 23);
    }
  }
  assert(urgentCount == 4);

  // Simulate JS committing all requested binds, then recompute layout.
  for (const auto& req : plan.bindRequests) {
    engine.onSlotBound(req.slotIndex, req.itemIndex);
  }
  engine.computeLayout(plan);
  assert(plan.bindRequests.empty());
  assert(!plan.hasUrgentBinds);

  int visiblePlaced = 0;
  for (const auto& p : plan.placements) {
    if (p.visible) {
      visiblePlaced++;
      assertNear(p.y, (p.itemIndex - 20) * 100.0 - 50.0);
    }
  }
  assert(visiblePlaced == 4);
}

static void testAnchorStabilityWhenOffscreenItemResizes() {
  VirtualListLayoutEngine engine;
  engine.setEstimatedItemHeight(100.0);
  engine.setViewportHeight(300.0);
  engine.setPrefetchDistance(100.0);
  engine.setItemCount(50);
  engine.setSlotCount(10);

  engine.scrollToIndex(10);
  assert(engine.getAnchorIndex() == 10);
  assertNear(engine.getAnchorOffset(), 0.0);

  // Measure an offscreen item ABOVE the anchor with a wildly different height.
  engine.recordMeasuredHeight(2, 500.0);
  // Anchor item and its viewport offset must NOT jump!
  assert(engine.getAnchorIndex() == 10);
  assertNear(engine.getAnchorOffset(), 0.0);
}

static void testZeroHeightItemsDoNotCorruptEstimate() {
  VirtualListLayoutEngine engine;
  engine.setEstimatedItemHeight(120.0);
  engine.setViewportHeight(400.0);
  engine.setItemCount(10);
  engine.setSlotCount(10);

  // Item 0 collapses to 0px (e.g., empty header / dismissed banner).
  assert(engine.recordMeasuredHeight(0, 0.0));
  assertNear(engine.getItemHeight(0), 0.0);
  // Estimate should remain 120.0 (not 0.0).
  assertNear(engine.getEstimatedItemHeight(), 120.0);

  // Item 1 measures at 200px -> estimate becomes 200.0, item 0 stays 0.0.
  assert(engine.recordMeasuredHeight(1, 200.0));
  assertNear(engine.getItemHeight(0), 0.0);
  assertNear(engine.getItemHeight(1), 200.0);
  assertNear(engine.getEstimatedItemHeight(), 200.0);
}

static void testTopAndBottomClamping() {
  VirtualListLayoutEngine engine;
  engine.setEstimatedItemHeight(100.0);
  engine.setViewportHeight(350.0);
  engine.setItemCount(10); // total 1000px, max scroll offset = 650px
  engine.setSlotCount(10);

  // Cannot scroll above top.
  assertNear(engine.scrollBy(-500.0), 0.0);
  assert(engine.getAnchorIndex() == 0);
  assertNear(engine.getAnchorOffset(), 0.0);

  // Scroll way past bottom -> clamps to 650px (anchorIndex=6, anchorOffset=50).
  const double down = engine.scrollBy(5000.0);
  assertNear(down, 650.0);
  assert(engine.getAnchorIndex() == 6);
  assertNear(engine.getAnchorOffset(), 50.0);

  // Scrolling further down yields 0 delta.
  assertNear(engine.scrollBy(100.0), 0.0);
}

static void testShortListSmallerThanViewportPinsToTop() {
  VirtualListLayoutEngine engine;
  engine.setEstimatedItemHeight(100.0);
  engine.setViewportHeight(800.0);
  engine.setItemCount(3); // 300px < 800px
  engine.setSlotCount(10);

  assertNear(engine.scrollBy(200.0), 0.0);
  assert(engine.getAnchorIndex() == 0);
  assertNear(engine.getAnchorOffset(), 0.0);
}

int main() {
  testInitialLayoutAndPreboundSlots();
  testScrollAndSlotRecyclingWithUrgentAndPrefetchBinds();
  testAnchorStabilityWhenOffscreenItemResizes();
  testZeroHeightItemsDoNotCorruptEstimate();
  testTopAndBottomClamping();
  testShortListSmallerThanViewportPinsToTop();
  std::cout << "All VirtualListLayoutEngine tests passed!" << std::endl;
  return 0;
}
