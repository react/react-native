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

static void testFenwickOffsetAndScrollToOffsetAccuracy() {
  VirtualListLayoutEngine engine;
  engine.setEstimatedItemHeight(100.0);
  engine.setViewportHeight(400.0);
  engine.setContentInsets(20.0, 30.0);
  engine.setItemCount(20);
  engine.setSlotCount(10);

  // Measure a mix of tall, short, and 0-height items so average estimate
  // shifts.
  engine.recordMeasuredHeight(0, 150.0);
  engine.recordMeasuredHeight(1, 0.0);
  engine.recordMeasuredHeight(2, 50.0);
  engine.recordMeasuredHeight(5, 300.0);
  // Measured positive: 150 + 50 + 300 = 500 across 3 items -> est = 500/3.
  // Measured zero: 1 item (idx 1).
  // Unmeasured: 16 items.
  const double est = 500.0 / 3.0;
  assertNear(engine.getEstimatedItemHeight(), est);
  assertNear(
      engine.computeEstimatedContentHeight(), 20.0 + 30.0 + 500.0 + 16.0 * est);

  // Scroll to every index and verify computeEstimatedScrollOffset matches naive
  // sum.
  double expected = 20.0;
  for (int32_t i = 0; i < 15; ++i) {
    engine.scrollToIndex(i);
    if (i > 0) {
      assertNear(engine.computeEstimatedScrollOffset(), expected);
    }
    expected += engine.getItemHeight(i);
  }

  // Verify scrollToOffset lands on exact item + offset via O(log n) binary
  // lift. Item 0: [20, 170), Item 1: [170, 170), Item 2: [170, 220), Item 3:
  // [220, 220+est).
  engine.scrollToOffset(195.0);
  assert(engine.getAnchorIndex() == 2);
  assertNear(engine.getAnchorOffset(), 25.0);
  assertNear(engine.computeEstimatedScrollOffset(), 195.0);

  // Re-measure item 0 from 150 -> 250 and confirm BIT delta update is exact.
  engine.recordMeasuredHeight(0, 250.0);
  const double est2 = 600.0 / 3.0; // 200.0
  assertNear(engine.getEstimatedItemHeight(), est2);
  // Item 0: 250, Item 1: 0, Item 2: 50, Item 3: 200, Item 4: 200, Item 5: 300.
  engine.scrollToIndex(6);
  assertNear(
      engine.computeEstimatedScrollOffset(),
      20.0 + 250.0 + 0.0 + 50.0 + 200.0 + 200.0 + 300.0);
}

static void testItemKeysPreserveHeightsAndMaintainAnchorOnPrependAndDelete() {
  VirtualListLayoutEngine engine;
  engine.setEstimatedItemHeight(100.0);
  engine.setViewportHeight(300.0);
  engine.setPrefetchDistance(100.0);
  engine.setSlotCount(10);

  std::vector<std::string> keys;
  for (int i = 0; i < 30; ++i) {
    keys.push_back("post-" + std::to_string(i));
  }
  engine.setItemKeys(keys);

  // Measure several items with distinct heights.
  engine.recordMeasuredHeight(10, 240.0); // post-10
  engine.recordMeasuredHeight(11, 180.0); // post-11
  engine.recordMeasuredHeight(12, 90.0); // post-12

  // Scroll to post-10 with offset 45px.
  engine.scrollToIndex(10);
  engine.scrollBy(45.0);
  assert(engine.getAnchorIndex() == 10);
  assertNear(engine.getAnchorOffset(), 45.0);

  // Prepend 5 new items at the top of the feed.
  std::vector<std::string> prepended;
  for (int i = 0; i < 5; ++i) {
    prepended.push_back("new-" + std::to_string(i));
  }
  prepended.insert(prepended.end(), keys.begin(), keys.end());
  engine.setItemKeys(prepended);

  // Anchor must follow "post-10" -> index 15, keeping exact 45px offset!
  assert(engine.getAnchorIndex() == 15);
  assertNear(engine.getAnchorOffset(), 45.0);
  // Measured heights must follow their keys!
  assertNear(engine.getItemHeight(15), 240.0); // post-10
  assertNear(engine.getItemHeight(16), 180.0); // post-11
  assertNear(engine.getItemHeight(17), 90.0); // post-12

  // Delete 3 items above the anchor (new-0..new-2).
  std::vector<std::string> afterDelete(prepended.begin() + 3, prepended.end());
  engine.setItemKeys(afterDelete);
  assert(engine.getAnchorIndex() == 12); // post-10 shifted 15 -> 12
  assertNear(engine.getAnchorOffset(), 45.0);
  assertNear(engine.getItemHeight(12), 240.0);
}

static void testLargeListLogarithmicPerformance() {
  VirtualListLayoutEngine engine;
  engine.setEstimatedItemHeight(80.0);
  engine.setViewportHeight(800.0);
  engine.setPrefetchDistance(400.0);
  engine.setItemCount(100000);
  engine.setSlotCount(24);

  engine.scrollToIndex(50000);
  assert(engine.getAnchorIndex() == 50000);
  assertNear(engine.computeEstimatedScrollOffset(), 50000.0 * 80.0);

  VirtualListLayoutEngine::LayoutPlan plan;
  for (int step = 0; step < 500; ++step) {
    engine.scrollBy(37.5);
    engine.recordMeasuredHeight(
        engine.getAnchorIndex(), 60.0 + (step % 7) * 20.0);
    engine.computeLayout(plan);
  }
  assert(plan.firstVisibleIndex >= 50000);
}

static void testAsyncPrefetchPromotedToSyncWhenScrolledIntoView() {
  VirtualListLayoutEngine engine;
  engine.setEstimatedItemHeight(100.0);
  engine.setViewportHeight(300.0);
  engine.setPrefetchDistance(200.0);
  engine.setItemCount(50);
  engine.setSlotCount(12);

  // Only items 0..2 are bound initially; 3..4 are in prefetch range.
  for (int i = 0; i < 3; ++i) {
    engine.onSlotBound(i, i);
  }

  VirtualListLayoutEngine::LayoutPlan plan;
  engine.computeLayout(plan);
  assert(!plan.hasUrgentBinds);
  // Items 3 and 4 should be requested as non-urgent prefetch.
  assert(plan.bindRequests.size() == 2);
  for (const auto& req : plan.bindRequests) {
    assert(!req.urgent);
  }

  // Before JS commits those async prefetch binds, fling so items 3..5 become
  // visible.
  engine.scrollBy(300.0);
  engine.computeLayout(plan);
  // Items 3 and 4 MUST be promoted to urgent binds (along with item 5).
  assert(plan.hasUrgentBinds);
  int urgentCount = 0;
  for (const auto& req : plan.bindRequests) {
    if (req.urgent && req.itemIndex >= 3 && req.itemIndex <= 5) {
      urgentCount++;
    }
  }
  assert(urgentCount == 3);
}

static void testTypedSlotRecyclingPrefersMatchingItemType() {
  VirtualListLayoutEngine engine;
  engine.setEstimatedItemHeight(100.0);
  engine.setViewportHeight(200.0);
  engine.setPrefetchDistance(0.0);
  engine.setItemCount(20);
  engine.setSlotCount(4);

  // Alternate item types: even = type 0, odd = type 1.
  std::vector<int32_t> types(20);
  for (int i = 0; i < 20; ++i) {
    types[i] = i % 2;
  }
  engine.setItemTypes(types);

  // Prebind slots 0..3 to items 0..3 (slot 0: type 0, slot 1: type 1, slot 2:
  // type 0, slot 3: type 1).
  for (int s = 0; s < 4; ++s) {
    engine.onSlotBound(s, s);
  }

  VirtualListLayoutEngine::LayoutPlan plan;
  engine.computeLayout(plan);

  // Jump far down so items 10 (type 0) and 11 (type 1) are visible.
  engine.scrollToIndex(10);
  engine.computeLayout(plan);
  assert(plan.bindRequests.size() == 2);
  for (const auto& req : plan.bindRequests) {
    // Even item must land in an even slot (type 0), odd item in an odd slot
    // (type 1).
    assert((req.slotIndex % 2) == (req.itemIndex % 2));
  }
}

static void testVelocityScaledPrefetchAndScrollToIndexViewPosition() {
  VirtualListLayoutEngine engine;
  engine.setEstimatedItemHeight(100.0);
  engine.setViewportHeight(300.0);
  engine.setPrefetchDistance(100.0);
  engine.setItemCount(100);
  engine.setSlotCount(24);

  // Scroll to index 20 centered (viewPosition = 0.5 -> item top at
  // (300-100)*0.5 = 100).
  engine.scrollToIndex(20, 0.5, 0.0);
  VirtualListLayoutEngine::LayoutPlan plan;
  engine.computeLayout(plan);
  for (const auto& req : plan.bindRequests) {
    engine.onSlotBound(req.slotIndex, req.itemIndex);
  }
  engine.computeLayout(plan);
  bool found20 = false;
  for (const auto& p : plan.placements) {
    if (p.itemIndex == 20 && p.visible) {
      found20 = true;
      assertNear(p.y, 100.0);
    }
  }
  assert(found20);

  // With strong forward velocity (2400/s -> +1080 boost), prefetch streams 1
  // item per active scroll frame (no multi-item mount stalls) and reaches well
  // beyond the static 100 prefetch over consecutive frames.
  engine.setScrollVelocity(2400.0);
  int32_t maxRequested = -1;
  for (int frame = 0; frame < 6; ++frame) {
    engine.computeLayout(plan);
    for (const auto& req : plan.bindRequests) {
      maxRequested = std::max(maxRequested, req.itemIndex);
      engine.onSlotBound(req.slotIndex, req.itemIndex);
    }
  }
  assert(maxRequested >= 27);
}

static void testStickyHeaderPinsAndPushesOutSmoothly() {
  VirtualListLayoutEngine engine;
  engine.setEstimatedItemHeight(100.0);
  engine.setViewportHeight(400.0);
  engine.setPrefetchDistance(100.0);
  engine.setItemCount(30);
  engine.setSlotCount(12);
  engine.setStickyHeaderIndices({0, 5});

  for (int i = 0; i < 12; ++i) {
    engine.onSlotBound(i, i);
  }

  // Scroll down 250px -> item 0 is scrolled past; sticky header 0 pins at y =
  // 0.
  engine.scrollBy(250.0);
  VirtualListLayoutEngine::LayoutPlan plan;
  engine.computeLayout(plan);
  assert(plan.activeStickyIndex == 0);
  bool foundSticky0 = false;
  for (const auto& p : plan.placements) {
    if (p.itemIndex == 0) {
      foundSticky0 = true;
      assert(p.sticky && p.visible);
      assertNear(p.y, 0.0);
    }
  }
  assert(foundSticky0);

  // Scroll to 440px -> next sticky header (5) is at top = 60 (< 100), so header
  // 0 is pushed up to y = 60 - 100 = -40!
  engine.scrollToOffset(440.0);
  engine.computeLayout(plan);
  assert(plan.activeStickyIndex == 0);
  for (const auto& p : plan.placements) {
    if (p.itemIndex == 0) {
      assert(p.sticky && p.visible);
      assertNear(p.y, -40.0);
    }
  }

  // Scroll to 550px -> header 5 is now the active sticky header at y = 0.
  engine.scrollToOffset(550.0);
  engine.computeLayout(plan);
  assert(plan.activeStickyIndex == 5);
  for (const auto& p : plan.placements) {
    if (p.itemIndex == 5) {
      assert(p.sticky && p.visible);
      assertNear(p.y, 0.0);
    }
  }
}

static void testInitialMountChildrenBeforeParentKeys() {
  // Reproduces iOS Fabric initial mount order: child slot views are inserted
  // and report `onSlotBound(s, s)` BEFORE the parent's `updateProps` delivers
  // `itemKeys` / `slotCount` / `viewportHeight`. Pre-bound slots must be
  // preserved and rendered visibly with zero redundant bindRequests.
  VirtualListLayoutEngine engine;
  engine.setSlotCount(24);
  engine.setEstimatedItemHeight(240.0);
  engine.setPrefetchDistance(600.0);

  // Step 1: Child slots mount while parent still has itemCount == 0.
  for (int i = 0; i < 24; ++i) {
    engine.onSlotBound(i, i);
  }

  // Step 2: Parent receives props (itemKeys, contentInsetTop, viewportHeight).
  std::vector<std::string> keys;
  keys.reserve(100);
  for (int i = 0; i < 100; ++i) {
    keys.push_back("post-" + std::to_string(i));
  }
  engine.setItemKeys(keys);
  engine.setContentInsets(100.0, 0.0);
  engine.setViewportHeight(900.0);

  VirtualListLayoutEngine::LayoutPlan plan;
  engine.computeLayout(plan);

  assert(plan.bindRequests.empty());
  assert(plan.firstVisibleIndex == 0);
  assert(plan.lastVisibleIndex >= 3);
  int visibleCount = 0;
  for (const auto& p : plan.placements) {
    if (p.visible) {
      visibleCount++;
    }
  }
  assert(visibleCount >= 4);
}

static void testInitialMountWithSlotCountGrowthBeforeKeys() {
  // Reproduces large-screen iOS mount (e.g., iPhone 15 Pro Max where adaptive
  // slotCount grows from default 24 -> 28 after initial child slot mounts).
  VirtualListLayoutEngine engine;
  engine.setSlotCount(24);
  engine.setEstimatedItemHeight(240.0);
  engine.setPrefetchDistance(600.0);

  for (int i = 0; i < 24; ++i) {
    engine.onSlotBound(i, i);
  }

  engine.setSlotCount(28);
  std::vector<std::string> keys;
  keys.reserve(100);
  for (int i = 0; i < 100; ++i) {
    keys.push_back("k-" + std::to_string(i));
  }
  engine.setItemKeys(keys);
  for (int i = 24; i < 28; ++i) {
    engine.onSlotBound(i, i);
  }
  engine.setViewportHeight(932.0);

  VirtualListLayoutEngine::LayoutPlan plan;
  engine.computeLayout(plan);
  assert(plan.bindRequests.empty());
  assert(plan.firstVisibleIndex == 0);
  int visibleCount = 0;
  for (const auto& p : plan.placements) {
    if (p.visible) {
      visibleCount++;
    }
  }
  assert(visibleCount >= 4);
}

static void testEmptyToPopulatedAndBackToEmpty() {
  VirtualListLayoutEngine engine;
  engine.setSlotCount(8);
  engine.setEstimatedItemHeight(100.0);
  engine.setViewportHeight(400.0);
  engine.setPrefetchDistance(100.0);

  // Start empty -> populate 20 items -> shrink to 0 -> repopulate 15 items.
  engine.setItemCount(0);
  VirtualListLayoutEngine::LayoutPlan plan;
  engine.computeLayout(plan);
  assert(plan.placements.empty());

  std::vector<std::string> keys20;
  for (int i = 0; i < 20; ++i) {
    keys20.push_back("a-" + std::to_string(i));
  }
  engine.setItemKeys(keys20);
  for (int i = 0; i < 8; ++i) {
    engine.onSlotBound(i, i);
  }
  engine.scrollBy(500.0);
  engine.computeLayout(plan);
  assert(plan.firstVisibleIndex >= 4);

  // Clear to empty via setItemCount(0) + empty keys.
  engine.setItemKeys({});
  engine.setItemCount(0);
  engine.computeLayout(plan);
  assert(plan.placements.empty());
  assert(engine.getAnchorIndex() == 0);

  // Repopulate 15 new items and verify layout recovers cleanly at top.
  std::vector<std::string> keys15;
  for (int i = 0; i < 15; ++i) {
    keys15.push_back("b-" + std::to_string(i));
  }
  engine.setItemKeys(keys15);
  for (int i = 0; i < 8; ++i) {
    engine.onSlotBound(i, i);
  }
  engine.computeLayout(plan);
  assert(plan.firstVisibleIndex == 0);
  assert(plan.lastVisibleIndex >= 3);
  assertNear(plan.estimatedContentHeight, 1500.0);
}

static void testOffscreenResizeDoesNotJumpVisibleViewport() {
  VirtualListLayoutEngine engine;
  engine.setSlotCount(12);
  engine.setEstimatedItemHeight(100.0);
  engine.setViewportHeight(300.0);
  engine.setPrefetchDistance(200.0);
  engine.setItemCount(40);
  for (int i = 0; i < 12; ++i) {
    engine.onSlotBound(i, i);
  }

  engine.scrollToIndex(10);
  VirtualListLayoutEngine::LayoutPlan plan;
  engine.computeLayout(plan);
  for (const auto& req : plan.bindRequests) {
    engine.onSlotBound(req.slotIndex, req.itemIndex);
  }
  engine.computeLayout(plan);
  double y10Before = -999.0;
  for (const auto& p : plan.placements) {
    if (p.itemIndex == 10 && p.visible) {
      y10Before = p.y;
    }
  }
  assertNear(y10Before, 0.0);

  // Item 2 (far above anchor 10) grows from 100 -> 260: anchor 10 must stay
  // pinned at y = 0 (zero visible jump), while estimatedScrollOffset updates.
  engine.recordMeasuredHeight(2, 260.0);
  engine.computeLayout(plan);
  double y10After = -999.0;
  for (const auto& p : plan.placements) {
    if (p.itemIndex == 10 && p.visible) {
      y10After = p.y;
    }
  }
  assertNear(y10After, 0.0);
  assert(plan.estimatedScrollOffset > 1000.0);
}

static void testDirectionReversalKeepBehindBackBuffer() {
  VirtualListLayoutEngine engine;
  engine.setSlotCount(14);
  engine.setEstimatedItemHeight(100.0);
  engine.setViewportHeight(300.0);
  engine.setPrefetchDistance(200.0);
  engine.setItemCount(50);

  for (int i = 0; i < 14; ++i) {
    engine.onSlotBound(i, i);
  }

  // Scroll forward steadily so items 0..3 scroll off the top, while items 4..6
  // are visible and items 0..3 sit inside the KEEP_BEHIND (4-item) back-buffer.
  engine.setScrollVelocity(600.0);
  VirtualListLayoutEngine::LayoutPlan plan;
  for (int step = 0; step < 4; ++step) {
    engine.scrollBy(100.0);
    engine.computeLayout(plan);
    for (const auto& req : plan.bindRequests) {
      engine.onSlotBound(req.slotIndex, req.itemIndex);
    }
  }

  // Reverse scroll by 200px (revealing items 2 and 3): because KEEP_BEHIND
  // protected them from recycling, reversing must need ZERO urgent binds!
  engine.setScrollVelocity(-400.0);
  engine.scrollBy(-200.0);
  engine.computeLayout(plan);
  assert(!plan.hasUrgentBinds);
  bool found2 = false;
  bool found3 = false;
  for (const auto& p : plan.placements) {
    if (p.itemIndex == 2 && p.visible) {
      found2 = true;
    }
    if (p.itemIndex == 3 && p.visible) {
      found3 = true;
    }
  }
  assert(found2 && found3);
}

int main() {
  testInitialLayoutAndPreboundSlots();
  testScrollAndSlotRecyclingWithUrgentAndPrefetchBinds();
  testAnchorStabilityWhenOffscreenItemResizes();
  testZeroHeightItemsDoNotCorruptEstimate();
  testTopAndBottomClamping();
  testShortListSmallerThanViewportPinsToTop();
  testFenwickOffsetAndScrollToOffsetAccuracy();
  testItemKeysPreserveHeightsAndMaintainAnchorOnPrependAndDelete();
  testLargeListLogarithmicPerformance();
  testAsyncPrefetchPromotedToSyncWhenScrolledIntoView();
  testTypedSlotRecyclingPrefersMatchingItemType();
  testVelocityScaledPrefetchAndScrollToIndexViewPosition();
  testStickyHeaderPinsAndPushesOutSmoothly();
  testInitialMountChildrenBeforeParentKeys();
  testInitialMountWithSlotCountGrowthBeforeKeys();
  testEmptyToPopulatedAndBackToEmpty();
  testOffscreenResizeDoesNotJumpVisibleViewport();
  testDirectionReversalKeepBehindBackBuffer();
  std::cout << "All VirtualListLayoutEngine tests passed!" << std::endl;
  return 0;
}
