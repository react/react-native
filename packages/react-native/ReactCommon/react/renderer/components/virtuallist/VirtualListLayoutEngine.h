/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace facebook::react {

/**
 * Platform-independent anchor-relative layout and slot-pool engine for
 * RNVirtualList.
 *
 * Coordinates are expressed in caller-chosen linear units (physical pixels on
 * Android, logical points on iOS). All layout positions are computed relative
 * to (anchorIndex_, anchorOffset_), so measuring or resizing items offscreen or
 * above the viewport never causes scroll jumps.
 */
class VirtualListLayoutEngine final {
 public:
  static constexpr double kUnmeasuredHeight = -1.0;
  static constexpr double kOffscreenY = -100000.0;
  static constexpr int32_t kDefaultItemType = 0;
  static constexpr int32_t kKeepBehindItems = 6;
  static constexpr int32_t kMaxNewPrefetchPerFrameScrolling = 8;
  static constexpr int32_t kMaxNewPrefetchPerFrameIdle = 12;

  struct SlotPlacement {
    int32_t slotIndex{-1};
    int32_t itemIndex{-1};
    double y{0.0};
    double height{0.0};
    bool visible{false};
    bool sticky{false};
  };

  struct BindRequest {
    int32_t slotIndex{-1};
    int32_t itemIndex{-1};
    bool urgent{false};
  };

  struct LayoutPlan {
    std::vector<SlotPlacement> placements;
    std::vector<BindRequest> bindRequests;
    int32_t anchorIndex{0};
    double anchorOffset{0.0};
    double estimatedScrollOffset{0.0};
    double estimatedContentHeight{0.0};
    double maxScrollOffset{0.0};
    int32_t firstVisibleIndex{-1};
    int32_t lastVisibleIndex{-1};
    int32_t activeStickyIndex{-1};
    bool hasUrgentBinds{false};
    bool canScrollBackward{false};
    bool canScrollForward{false};

    void clear()
    {
      placements.clear();
      bindRequests.clear();
      anchorIndex = 0;
      anchorOffset = 0.0;
      estimatedScrollOffset = 0.0;
      estimatedContentHeight = 0.0;
      maxScrollOffset = 0.0;
      firstVisibleIndex = -1;
      lastVisibleIndex = -1;
      activeStickyIndex = -1;
      hasUrgentBinds = false;
      canScrollBackward = false;
      canScrollForward = false;
    }
  };

  void setItemCount(int32_t count)
  {
    count = std::max<int32_t>(0, count);
    if (count == itemCount_) {
      return;
    }
    const int32_t prevCount = itemCount_;
    itemCount_ = count;
    measuredHeights_.resize(static_cast<size_t>(count), kUnmeasuredHeight);
    if (!itemKeys_.empty()) {
      itemKeys_.resize(static_cast<size_t>(count));
    }

    if (count < prevCount) {
      // Drop any slot assignments pointing past the new end.
      for (int32_t s = 0; s < slotCount_; ++s) {
        if (slotTargetItem_[s] >= count) {
          unassignSlot(s);
        }
        if (slotToItem_[s] >= count) {
          slotToItem_[s] = -1;
        }
      }
      if (count == 0) {
        anchorIndex_ = 0;
        anchorOffset_ = -contentInsetTop_;
      } else if (anchorIndex_ >= count) {
        anchorIndex_ = count - 1;
        anchorOffset_ = 0.0;
      }
    }
    rebuildFenwick();
    clampAnchor();
  }

  /**
   * Updates the ordered item keys (e.g. from `keyExtractor`). Preserves
   * measured heights across insertions/deletions/reorders via `keyedHeights_`
   * and keeps the anchor pinned to the same item key (maintainVisibleContentPosition).
   *
   * Passing an empty vector clears key tracking without changing `itemCount_`.
   */
  void setItemKeys(std::vector<std::string> keys)
  {
    if (keys.empty()) {
      itemKeys_.clear();
      return;
    }
    if (keys == itemKeys_ && static_cast<int32_t>(keys.size()) == itemCount_) {
      return;
    }

    const bool hadPreviousKeys = !itemKeys_.empty();
    std::string prevAnchorKey;
    if (anchorIndex_ >= 0 && static_cast<size_t>(anchorIndex_) < itemKeys_.size()) {
      prevAnchorKey = itemKeys_[static_cast<size_t>(anchorIndex_)];
    }

    std::vector<std::string> prevSlotTargetKeys(static_cast<size_t>(slotCount_));
    std::vector<std::string> prevSlotBoundKeys(static_cast<size_t>(slotCount_));
    for (int32_t s = 0; s < slotCount_; ++s) {
      const int32_t target = slotTargetItem_[s];
      if (target >= 0 && static_cast<size_t>(target) < itemKeys_.size()) {
        prevSlotTargetKeys[static_cast<size_t>(s)] = itemKeys_[static_cast<size_t>(target)];
      }
      const int32_t bound = slotToItem_[s];
      if (bound >= 0 && static_cast<size_t>(bound) < itemKeys_.size()) {
        prevSlotBoundKeys[static_cast<size_t>(s)] = itemKeys_[static_cast<size_t>(bound)];
      }
    }

    // Snapshot any measured heights we had under the previous keys before replacing.
    for (size_t i = 0; i < itemKeys_.size() && i < measuredHeights_.size(); ++i) {
      if (!itemKeys_[i].empty() && measuredHeights_[i] >= 0.0) {
        keyedHeights_[itemKeys_[i]] = measuredHeights_[i];
      }
    }

    const int32_t nextCount = static_cast<int32_t>(keys.size());
    std::unordered_map<std::string, int32_t> newKeyToIndex;
    newKeyToIndex.reserve(keys.size());
    for (int32_t i = 0; i < nextCount; ++i) {
      if (!keys[static_cast<size_t>(i)].empty()) {
        newKeyToIndex.emplace(keys[static_cast<size_t>(i)], i);
      }
    }

    itemKeys_ = std::move(keys);
    itemCount_ = nextCount;
    measuredHeights_.assign(static_cast<size_t>(nextCount), kUnmeasuredHeight);
    for (int32_t i = 0; i < nextCount; ++i) {
      const std::string &k = itemKeys_[static_cast<size_t>(i)];
      if (!k.empty()) {
        auto it = keyedHeights_.find(k);
        if (it != keyedHeights_.end()) {
          measuredHeights_[static_cast<size_t>(i)] = it->second;
        }
      }
    }

    // Maintain visible content position: keep anchor locked to the same key.
    if (nextCount == 0) {
      anchorIndex_ = 0;
      anchorOffset_ = -contentInsetTop_;
    } else if (!prevAnchorKey.empty()) {
      auto it = newKeyToIndex.find(prevAnchorKey);
      if (it != newKeyToIndex.end()) {
        anchorIndex_ = it->second;
      } else if (anchorIndex_ >= nextCount) {
        anchorIndex_ = nextCount - 1;
        anchorOffset_ = 0.0;
      }
    } else if (anchorIndex_ >= nextCount) {
      anchorIndex_ = nextCount - 1;
      anchorOffset_ = 0.0;
    }

    // Reconcile slot assignments:
    // - On subsequent key updates (`hadPreviousKeys`), unassign any slot whose
    //   index no longer points to the same item key so it adopts JS's remapped
    //   `boundItemIndex` via `onSlotBound` or gets rebound cleanly.
    // - On initial mount (`!hadPreviousKeys`, e.g., iOS Fabric inserting child
    //   slots before the parent's `updateProps` delivers `itemKeys`), preserve
    //   and adopt valid pre-bound `slotToItem_` entries instead of wiping them.
    for (int32_t s = 0; s < slotCount_; ++s) {
      if (hadPreviousKeys) {
        const int32_t target = slotTargetItem_[s];
        if (target >= 0) {
          const bool sameItemAtIndex = target < nextCount && !prevSlotTargetKeys[static_cast<size_t>(s)].empty() &&
              itemKeys_[static_cast<size_t>(target)] == prevSlotTargetKeys[static_cast<size_t>(s)];
          if (!sameItemAtIndex) {
            unassignSlot(s);
          }
        }
        const int32_t bound = slotToItem_[s];
        if (bound >= 0) {
          const bool sameBoundAtIndex = bound < nextCount && !prevSlotBoundKeys[static_cast<size_t>(s)].empty() &&
              itemKeys_[static_cast<size_t>(bound)] == prevSlotBoundKeys[static_cast<size_t>(s)];
          if (!sameBoundAtIndex) {
            slotToItem_[s] = -1;
          }
        }
      } else {
        const int32_t bound = slotToItem_[s];
        if (bound >= nextCount) {
          slotToItem_[s] = -1;
          if (slotTargetItem_[s] >= nextCount) {
            unassignSlot(s);
          }
        } else if (bound >= 0) {
          slotLastType_[s] = getItemType(bound);
          if (slotTargetItem_[s] == -1 && itemToSlot_.find(bound) == itemToSlot_.end()) {
            slotTargetItem_[s] = bound;
            slotPendingBind_[s] = false;
            itemToSlot_[bound] = s;
          }
        }
      }
    }

    rebuildFenwick();
    clampAnchor();
  }

  void setSlotCount(int32_t count)
  {
    count = std::max<int32_t>(0, count);
    if (count == slotCount_) {
      return;
    }
    if (count < slotCount_) {
      for (int32_t s = count; s < slotCount_; ++s) {
        unassignSlot(s);
      }
    }
    slotCount_ = count;
    slotToItem_.resize(static_cast<size_t>(count), -1);
    slotTargetItem_.resize(static_cast<size_t>(count), -1);
    slotPendingBind_.resize(static_cast<size_t>(count), false);
    slotLastType_.resize(static_cast<size_t>(count), -1);
  }

  /**
   * Sets compact per-item type IDs (e.g. from `getItemType`) so recycled slots
   * prefer matching item shapes and avoid unnecessary subtree diffs.
   */
  void setItemTypes(std::vector<int32_t> types)
  {
    itemTypes_ = std::move(types);
  }

  /**
   * Sets sorted indices of items that should stick to the leading viewport edge
   * while scrolling past them.
   */
  void setStickyHeaderIndices(std::vector<int32_t> indices)
  {
    std::sort(indices.begin(), indices.end());
    indices.erase(std::unique(indices.begin(), indices.end()), indices.end());
    stickyHeaderIndices_ = std::move(indices);
  }

  /**
   * Updates signed scroll velocity (in engine linear units per second; > 0
   * scrolling toward larger indices, < 0 scrolling toward 0) to drive
   * directional velocity-scaled prefetch and back-buffer retention.
   */
  void setScrollVelocity(double velocityPerSec)
  {
    scrollVelocity_ = std::isfinite(velocityPerSec) ? velocityPerSec : 0.0;
  }

  double getScrollVelocity() const
  {
    return scrollVelocity_;
  }

  int32_t getItemType(int32_t index) const
  {
    if (index >= 0 && static_cast<size_t>(index) < itemTypes_.size()) {
      return itemTypes_[static_cast<size_t>(index)];
    }
    return kDefaultItemType;
  }

  void setViewportHeight(double height)
  {
    viewportHeight_ = std::max(0.0, height);
    clampAnchor();
  }

  void setEstimatedItemHeight(double height)
  {
    if (height > 0.0) {
      defaultEstimatedHeight_ = height;
    }
  }

  void setPrefetchDistance(double distance)
  {
    prefetchDistance_ = std::max(0.0, distance);
  }

  void setContentInsets(double top, double bottom)
  {
    const double prevTop = contentInsetTop_;
    contentInsetTop_ = std::max(0.0, top);
    contentInsetBottom_ = std::max(0.0, bottom);
    if (anchorIndex_ == 0 && std::abs(anchorOffset_ + prevTop) < 0.5) {
      anchorOffset_ = -contentInsetTop_;
    }
    clampAnchor();
  }

  int32_t getItemCount() const
  {
    return itemCount_;
  }

  int32_t getSlotCount() const
  {
    return slotCount_;
  }

  double getViewportHeight() const
  {
    return viewportHeight_;
  }

  int32_t getAnchorIndex() const
  {
    return anchorIndex_;
  }

  double getAnchorOffset() const
  {
    return anchorOffset_;
  }

  double getEstimatedItemHeight() const
  {
    if (measuredPositiveCount_ > 0) {
      return measuredPositiveSum_ / static_cast<double>(measuredPositiveCount_);
    }
    return defaultEstimatedHeight_;
  }

  double getItemHeight(int32_t index) const
  {
    if (index < 0 || index >= itemCount_) {
      return getEstimatedItemHeight();
    }
    const double h = measuredHeights_[static_cast<size_t>(index)];
    return h >= 0.0 ? h : getEstimatedItemHeight();
  }

  /**
   * Called when Fabric commits `boundItemIndex` on a slot view.
   */
  void onSlotBound(int32_t slotIndex, int32_t boundItemIndex)
  {
    if (slotIndex < 0 || slotIndex >= slotCount_) {
      return;
    }
    slotToItem_[slotIndex] = boundItemIndex;
    if (boundItemIndex >= 0 && boundItemIndex < itemCount_) {
      slotLastType_[slotIndex] = getItemType(boundItemIndex);
    }
    if (slotTargetItem_[slotIndex] == boundItemIndex) {
      slotPendingBind_[slotIndex] = false;
    } else if (slotTargetItem_[slotIndex] == -1 && boundItemIndex >= 0 && boundItemIndex < itemCount_) {
      // Adopt initial JS pre-binding when the engine has not assigned this slot
      // yet and no other slot already owns `boundItemIndex`.
      if (itemToSlot_.find(boundItemIndex) == itemToSlot_.end()) {
        slotTargetItem_[slotIndex] = boundItemIndex;
        slotPendingBind_[slotIndex] = false;
        itemToSlot_[boundItemIndex] = slotIndex;
      }
    }
  }

  /**
   * Records a measured height (`>= 0.0`, including `0.0` for collapsed items).
   * Returns true if the recorded height changed materially.
   */
  bool recordMeasuredHeight(int32_t itemIndex, double height)
  {
    if (itemIndex < 0 || itemIndex >= itemCount_ || height < 0.0) {
      return false;
    }
    const double prev = measuredHeights_[static_cast<size_t>(itemIndex)];
    if (prev >= 0.0 && std::abs(prev - height) < 0.5) {
      return false;
    }
    const double prevVal = prev >= 0.0 ? prev : 0.0;
    const int32_t deltaCount = prev >= 0.0 ? 0 : 1;
    bitAdd(itemIndex, height - prevVal, deltaCount);

    if (prev > 0.0) {
      measuredPositiveSum_ -= prev;
      measuredPositiveCount_--;
    } else if (prev == 0.0) {
      measuredZeroCount_--;
    }
    measuredHeights_[static_cast<size_t>(itemIndex)] = height;
    if (height > 0.0) {
      measuredPositiveSum_ += height;
      measuredPositiveCount_++;
    } else {
      measuredZeroCount_++;
    }
    if (static_cast<size_t>(itemIndex) < itemKeys_.size() && !itemKeys_[static_cast<size_t>(itemIndex)].empty()) {
      keyedHeights_[itemKeys_[static_cast<size_t>(itemIndex)]] = height;
    }
    if (itemIndex == anchorIndex_) {
      normalizeAnchor();
    }
    clampAnchor();
    return true;
  }

  /**
   * Scrolls by `deltaY` (> 0 scrolls down toward larger indices, < 0 scrolls
   * up toward index 0). Returns the actual applied delta after clamping.
   */
  double scrollBy(double deltaY)
  {
    if (itemCount_ == 0 || viewportHeight_ <= 0.0 || deltaY == 0.0) {
      return 0.0;
    }
    const double beforeOffset = computeEstimatedScrollOffset();
    anchorOffset_ += deltaY;
    normalizeAnchor();
    clampAnchor();
    const double afterOffset = computeEstimatedScrollOffset();
    return afterOffset - beforeOffset;
  }

  void scrollToIndex(int32_t index, double viewPosition = 0.0, double viewOffset = 0.0)
  {
    if (itemCount_ == 0) {
      anchorIndex_ = 0;
      anchorOffset_ = -contentInsetTop_;
      return;
    }
    const int32_t clamped = std::clamp<int32_t>(index, 0, itemCount_ - 1);
    const double clampedViewPos = std::clamp(viewPosition, 0.0, 1.0);
    anchorIndex_ = clamped;
    if (clamped == 0 && clampedViewPos == 0.0 && viewOffset == 0.0) {
      anchorOffset_ = -contentInsetTop_;
    } else {
      const double desiredTopInViewport = clampedViewPos * (viewportHeight_ - getItemHeight(clamped)) + viewOffset;
      anchorOffset_ = -desiredTopInViewport;
    }
    clampAnchor();
  }

  void scrollToOffset(double offset)
  {
    if (itemCount_ == 0) {
      anchorIndex_ = 0;
      anchorOffset_ = -contentInsetTop_;
      return;
    }
    const double target = std::max(0.0, offset);
    seekContentOffset(target - contentInsetTop_);
    clampAnchor();
  }

  /**
   * Computes exact slot placements and bind requests for the current viewport
   * and prefetch window.
   */
  void computeLayout(LayoutPlan &out)
  {
    out.clear();
    out.anchorIndex = anchorIndex_;
    out.anchorOffset = anchorOffset_;
    out.estimatedContentHeight = computeEstimatedContentHeight();
    out.estimatedScrollOffset = computeEstimatedScrollOffset();
    out.maxScrollOffset = std::max(0.0, out.estimatedContentHeight - viewportHeight_);
    out.canScrollBackward = out.estimatedScrollOffset > 0.5;
    out.canScrollForward = (out.maxScrollOffset - out.estimatedScrollOffset) > 0.5;

    if (itemCount_ == 0 || slotCount_ == 0 || viewportHeight_ <= 0.0) {
      return;
    }

    // 1. Collect desired items covering directional velocity-scaled prefetch
    //    windows ahead of and behind the viewport.
    const double velocityBoost = std::min(viewportHeight_ * 4.0, std::abs(scrollVelocity_) * 0.45);
    const double forwardPrefetch = prefetchDistance_ + (scrollVelocity_ >= 0.0 ? velocityBoost : 0.0);
    const double backwardPrefetch = prefetchDistance_ + (scrollVelocity_ < 0.0 ? velocityBoost : 0.0);

    struct DesiredItem {
      int32_t itemIndex;
      double top;
      double height;
      bool visible;
      bool sticky;
    };

    std::vector<DesiredItem> forwardItems;
    double y = -anchorOffset_;
    int32_t idx = anchorIndex_;
    const double bottomLimit = viewportHeight_ + forwardPrefetch;
    while (idx < itemCount_ && y < bottomLimit) {
      const double h = getItemHeight(idx);
      const bool vis = (y + h > 0.0) && (y < viewportHeight_);
      if (vis) {
        if (out.firstVisibleIndex == -1) {
          out.firstVisibleIndex = idx;
        }
        out.lastVisibleIndex = idx;
      }
      forwardItems.push_back({idx, y, h, vis, false});
      y += h;
      idx++;
    }

    std::vector<DesiredItem> backwardItems;
    double backY = -anchorOffset_;
    int32_t backIdx = anchorIndex_ - 1;
    const double topLimit = -backwardPrefetch;
    while (backIdx >= 0 && backY > topLimit) {
      const double h = getItemHeight(backIdx);
      backY -= h;
      const bool vis = (backY + h > 0.0) && (backY < viewportHeight_);
      if (vis) {
        if (out.firstVisibleIndex == -1 || backIdx < out.firstVisibleIndex) {
          out.firstVisibleIndex = backIdx;
        }
        if (backIdx > out.lastVisibleIndex) {
          out.lastVisibleIndex = backIdx;
        }
      }
      backwardItems.push_back({backIdx, backY, h, vis, false});
      backIdx--;
    }

    // Resolve active sticky header (if any) pinned to leading edge y = 0,
    // smoothly pushed out by the next sticky header entering from below.
    int32_t activeStickyIdx = -1;
    double activeStickyY = 0.0;
    double activeStickyH = 0.0;
    if (!stickyHeaderIndices_.empty()) {
      auto upper = std::upper_bound(stickyHeaderIndices_.begin(), stickyHeaderIndices_.end(), anchorIndex_);
      if (upper != stickyHeaderIndices_.begin()) {
        const int32_t cand = *std::prev(upper);
        const bool scrolledPast = (cand < anchorIndex_) || (cand == anchorIndex_ && anchorOffset_ > 0.0);
        if (cand >= 0 && cand < itemCount_ && scrolledPast) {
          activeStickyIdx = cand;
          activeStickyH = getItemHeight(cand);
          activeStickyY = 0.0;
          if (upper != stickyHeaderIndices_.end()) {
            const int32_t nextSticky = *upper;
            for (const auto &item : forwardItems) {
              if (item.itemIndex == nextSticky) {
                if (item.top < activeStickyH) {
                  activeStickyY = item.top - activeStickyH;
                }
                break;
              }
            }
          }
          out.activeStickyIndex = activeStickyIdx;
        }
      }
    }

    // Combine in strict priority order: active sticky header -> visible items
    // -> forward prefetch -> backward prefetch.
    std::vector<DesiredItem> ordered;
    ordered.reserve(forwardItems.size() + backwardItems.size() + 1);
    if (activeStickyIdx >= 0) {
      ordered.push_back({activeStickyIdx, activeStickyY, activeStickyH, true, true});
    }
    for (const auto &item : forwardItems) {
      if (item.visible && item.itemIndex != activeStickyIdx) {
        ordered.push_back(item);
      }
    }
    for (const auto &item : backwardItems) {
      if (item.visible && item.itemIndex != activeStickyIdx) {
        ordered.push_back(item);
      }
    }
    for (const auto &item : forwardItems) {
      if (!item.visible && item.itemIndex != activeStickyIdx) {
        ordered.push_back(item);
      }
    }
    for (const auto &item : backwardItems) {
      if (!item.visible && item.itemIndex != activeStickyIdx) {
        ordered.push_back(item);
      }
    }

    const int32_t visStart = out.firstVisibleIndex >= 0 ? out.firstVisibleIndex : anchorIndex_;
    const int32_t visEnd = out.lastVisibleIndex >= 0 ? out.lastVisibleIndex : anchorIndex_;
    const int32_t fillStart = backwardItems.empty() ? anchorIndex_ : backwardItems.back().itemIndex;
    const int32_t fillEnd = forwardItems.empty() ? anchorIndex_ : forwardItems.back().itemIndex;
    // Protect a small KEEP_BEHIND back-buffer so reversing scroll direction
    // hits warm slots immediately.
    const int32_t keepStart =
        std::min(fillStart, std::max<int32_t>(0, visStart - (scrollVelocity_ >= 0.0 ? kKeepBehindItems : 0)));
    const int32_t keepEnd =
        std::max(fillEnd, std::min<int32_t>(itemCount_ - 1, visEnd + (scrollVelocity_ < 0.0 ? kKeepBehindItems : 0)));
    const int32_t visCenter = (visStart + visEnd) / 2;

    std::vector<bool> slotActive(static_cast<size_t>(slotCount_), false);
    out.placements.reserve(static_cast<size_t>(slotCount_));
    const int32_t maxNewPrefetch =
        (std::abs(scrollVelocity_) > 1.0) ? kMaxNewPrefetchPerFrameScrolling : kMaxNewPrefetchPerFrameIdle;
    int32_t newPrefetchAcquired = 0;

    for (const auto &desired : ordered) {
      int32_t slot = -1;
      auto it = itemToSlot_.find(desired.itemIndex);
      if (it != itemToSlot_.end()) {
        slot = it->second;
        // If an item was previously assigned asynchronously for prefetch and
        // has now scrolled into the visible viewport before JS committed it,
        // promote it to an urgent synchronous bind so it does not blank.
        if (desired.visible && slotToItem_[slot] != desired.itemIndex) {
          out.bindRequests.push_back({slot, desired.itemIndex, true});
          out.hasUrgentBinds = true;
        }
      } else {
        // Cap new offscreen prefetch slots to 1 per active scroll frame so each
        // Fabric commit mounts at most 1 item on the UI thread (no multi-item
        // mount stalls) while still streaming up to 60-90 items/sec.
        if (!desired.visible && newPrefetchAcquired >= maxNewPrefetch) {
          continue;
        }
        const int32_t wantedType = getItemType(desired.itemIndex);
        slot = acquireSlot(wantedType, keepStart, keepEnd, visStart, visEnd, activeStickyIdx, visCenter, slotActive);
        if (slot < 0) {
          continue;
        }
        assignSlot(slot, desired.itemIndex);
        if (!desired.visible) {
          newPrefetchAcquired++;
        }
        out.bindRequests.push_back({slot, desired.itemIndex, desired.visible});
        if (desired.visible) {
          out.hasUrgentBinds = true;
        }
      }

      slotActive[static_cast<size_t>(slot)] = true;
      const bool boundReady = (slotToItem_[slot] == desired.itemIndex);
      const bool shouldShow = boundReady && desired.visible;
      out.placements.push_back(
          {slot,
           desired.itemIndex,
           boundReady ? desired.top : kOffscreenY,
           desired.height,
           shouldShow,
           desired.sticky});
    }

    // Mark all inactive slots as hidden and parked far offscreen so Fabric
    // UpdateLayout visibility resets can never flash them inside the viewport.
    for (int32_t s = 0; s < slotCount_; ++s) {
      if (!slotActive[static_cast<size_t>(s)]) {
        out.placements.push_back({s, slotToItem_[s], kOffscreenY, 0.0, false, false});
      }
    }
  }

  double computeEstimatedContentHeight() const
  {
    if (itemCount_ == 0) {
      return contentInsetTop_ + contentInsetBottom_;
    }
    const double est = getEstimatedItemHeight();
    const int32_t unmeasured = itemCount_ - measuredZeroCount_ - measuredPositiveCount_;
    return contentInsetTop_ + contentInsetBottom_ + measuredPositiveSum_ +
        static_cast<double>(std::max<int32_t>(0, unmeasured)) * est;
  }

  double computeEstimatedScrollOffset() const
  {
    if (itemCount_ == 0) {
      return 0.0;
    }
    return std::max(0.0, contentInsetTop_ + prefixHeight(anchorIndex_) + anchorOffset_);
  }

 private:
  void bitAdd(int32_t index, double deltaSum, int32_t deltaCount)
  {
    for (size_t i = static_cast<size_t>(index) + 1; i < bitSum_.size(); i += (i & -i)) {
      bitSum_[i] += deltaSum;
      bitCount_[i] += deltaCount;
    }
  }

  void bitQuery(int32_t count, double &outSum, int32_t &outCount) const
  {
    double sum = 0.0;
    int32_t cnt = 0;
    for (size_t i = static_cast<size_t>(count); i > 0; i -= (i & -i)) {
      sum += bitSum_[i];
      cnt += bitCount_[i];
    }
    outSum = sum;
    outCount = cnt;
  }

  /**
   * Returns exact prefix height of items `[0, count)` in O(log n), combining
   * measured heights with the current dynamic `getEstimatedItemHeight()` for
   * unmeasured items.
   */
  double prefixHeight(int32_t count) const
  {
    if (count <= 0 || itemCount_ == 0) {
      return 0.0;
    }
    const int32_t clamped = std::min(count, itemCount_);
    double sum = 0.0;
    int32_t cnt = 0;
    bitQuery(clamped, sum, cnt);
    return sum + static_cast<double>(clamped - cnt) * getEstimatedItemHeight();
  }

  /**
   * Sets `(anchorIndex_, anchorOffset_)` to match `contentOffset` (measured
   * from top of item 0, excluding `contentInsetTop_`) in O(log n) using
   * binary lifting over the Fenwick tree.
   */
  void seekContentOffset(double contentTarget)
  {
    if (itemCount_ == 0) {
      anchorIndex_ = 0;
      anchorOffset_ = -contentInsetTop_;
      return;
    }
    if (contentTarget < 0.0) {
      anchorIndex_ = 0;
      anchorOffset_ = contentTarget;
      return;
    }
    const double est = getEstimatedItemHeight();
    int32_t pos = 0;
    double accSum = 0.0;
    int32_t accCnt = 0;
    int32_t bit = 1;
    while ((bit << 1) <= itemCount_) {
      bit <<= 1;
    }
    for (; bit > 0; bit >>= 1) {
      const int32_t nextPos = pos + bit;
      if (nextPos < itemCount_) {
        const double candSum = accSum + bitSum_[static_cast<size_t>(nextPos)];
        const int32_t candCnt = accCnt + bitCount_[static_cast<size_t>(nextPos)];
        const double candHeight = candSum + static_cast<double>(nextPos - candCnt) * est;
        if (candHeight <= contentTarget) {
          pos = nextPos;
          accSum = candSum;
          accCnt = candCnt;
        }
      }
    }
    const double baseHeight = accSum + static_cast<double>(pos - accCnt) * est;
    anchorIndex_ = pos;
    anchorOffset_ = contentTarget - baseHeight;
  }

  void rebuildFenwick()
  {
    const size_t n = static_cast<size_t>(itemCount_);
    bitSum_.assign(n + 1, 0.0);
    bitCount_.assign(n + 1, 0);
    measuredPositiveSum_ = 0.0;
    measuredPositiveCount_ = 0;
    measuredZeroCount_ = 0;
    for (size_t i = 0; i < n; ++i) {
      const double h = measuredHeights_[i];
      if (h >= 0.0) {
        bitSum_[i + 1] += h;
        bitCount_[i + 1] += 1;
        if (h > 0.0) {
          measuredPositiveSum_ += h;
          measuredPositiveCount_++;
        } else {
          measuredZeroCount_++;
        }
      }
      const size_t parent = (i + 1) + ((i + 1) & -(i + 1));
      if (parent <= n) {
        bitSum_[parent] += bitSum_[i + 1];
        bitCount_[parent] += bitCount_[i + 1];
      }
    }
  }

  void unassignSlot(int32_t slot)
  {
    const int32_t prevItem = slotTargetItem_[slot];
    if (prevItem >= 0) {
      auto it = itemToSlot_.find(prevItem);
      if (it != itemToSlot_.end() && it->second == slot) {
        itemToSlot_.erase(it);
      }
    }
    slotTargetItem_[slot] = -1;
    slotPendingBind_[slot] = false;
  }

  void assignSlot(int32_t slot, int32_t itemIndex)
  {
    unassignSlot(slot);
    slotTargetItem_[slot] = itemIndex;
    slotPendingBind_[slot] = (slotToItem_[slot] != itemIndex);
    slotLastType_[slot] = getItemType(itemIndex);
    itemToSlot_[itemIndex] = slot;
  }

  int32_t acquireSlot(
      int32_t wantedType,
      int32_t keepStart,
      int32_t keepEnd,
      int32_t visStart,
      int32_t visEnd,
      int32_t activeStickyIdx,
      int32_t visCenter,
      const std::vector<bool> &slotActive)
  {
    // 1. Prefer a completely free slot matching `wantedType`, else any free slot.
    int32_t firstFree = -1;
    for (int32_t s = 0; s < slotCount_; ++s) {
      if (!slotActive[static_cast<size_t>(s)] && slotTargetItem_[s] == -1) {
        if (slotLastType_[s] == wantedType) {
          return s;
        }
        if (firstFree < 0) {
          firstFree = s;
        }
      }
    }
    if (firstFree >= 0) {
      return firstFree;
    }

    // 2. Recycle the best inactive slot outside the protected keep/back-buffer
    //    window, strongly preferring matching item types and committed slots.
    auto pickBest = [&](int32_t guardStart, int32_t guardEnd) -> int32_t {
      int32_t bestSlot = -1;
      int64_t bestScore = -1;
      for (int32_t s = 0; s < slotCount_; ++s) {
        if (slotActive[static_cast<size_t>(s)]) {
          continue;
        }
        const int32_t target = slotTargetItem_[s];
        if (target == activeStickyIdx || (target >= guardStart && target <= guardEnd)) {
          continue;
        }
        const int64_t dist = std::abs(static_cast<int64_t>(target) - visCenter);
        const int64_t typeBonus = (slotLastType_[s] == wantedType) ? 1000000 : 0;
        const int64_t readyBonus = slotPendingBind_[s] ? 0 : 100000;
        const int64_t score = typeBonus + readyBonus + dist;
        if (score > bestScore) {
          bestScore = score;
          bestSlot = s;
        }
      }
      return bestSlot;
    };

    const int32_t outsideKeep = pickBest(keepStart, keepEnd);
    if (outsideKeep >= 0) {
      return outsideKeep;
    }
    // 3. Fallback when pool is tight: recycle any offscreen slot outside the
    //    visible viewport so visible items always win.
    return pickBest(visStart, visEnd);
  }

  void normalizeAnchor()
  {
    if (itemCount_ == 0) {
      anchorIndex_ = 0;
      anchorOffset_ = -contentInsetTop_;
      return;
    }
    // For very large single-step jumps, seek in O(log n) instead of stepping
    // item by item.
    if (viewportHeight_ > 0.0 && std::abs(anchorOffset_) > viewportHeight_ * 2.0) {
      seekContentOffset(prefixHeight(anchorIndex_) + anchorOffset_);
    }
    // Advance forward while anchorOffset_ exceeds current anchor item height.
    while (anchorIndex_ < itemCount_ - 1) {
      const double h = getItemHeight(anchorIndex_);
      if (anchorOffset_ < h) {
        break;
      }
      anchorOffset_ -= h;
      anchorIndex_++;
    }
    // Walk backward while anchorOffset_ is negative.
    while (anchorIndex_ > 0 && anchorOffset_ < 0.0) {
      anchorIndex_--;
      anchorOffset_ += getItemHeight(anchorIndex_);
    }
  }

  void clampAnchor()
  {
    if (itemCount_ == 0) {
      anchorIndex_ = 0;
      anchorOffset_ = -contentInsetTop_;
      return;
    }
    normalizeAnchor();

    if (viewportHeight_ <= 0.0) {
      if (anchorIndex_ == 0 && anchorOffset_ < -contentInsetTop_) {
        anchorOffset_ = -contentInsetTop_;
      }
      return;
    }

    const double totalContentHeight = computeEstimatedContentHeight();
    if (totalContentHeight <= viewportHeight_) {
      // Total content fits inside the viewport: pin to top.
      anchorIndex_ = 0;
      anchorOffset_ = -contentInsetTop_;
      return;
    }

    // Clamp top boundary.
    if (anchorIndex_ == 0 && anchorOffset_ < -contentInsetTop_) {
      anchorOffset_ = -contentInsetTop_;
      return;
    }

    // O(log n) bottom boundary clamp using the Fenwick tree.
    const double maxScrollOffset = totalContentHeight - viewportHeight_;
    const double currentScrollOffset = contentInsetTop_ + prefixHeight(anchorIndex_) + anchorOffset_;
    if (currentScrollOffset > maxScrollOffset) {
      seekContentOffset(maxScrollOffset - contentInsetTop_);
      normalizeAnchor();
    }
  }

  int32_t itemCount_{0};
  int32_t slotCount_{0};
  double viewportHeight_{0.0};
  double defaultEstimatedHeight_{100.0};
  double prefetchDistance_{400.0};
  double contentInsetTop_{0.0};
  double contentInsetBottom_{0.0};

  std::vector<double> measuredHeights_;
  std::vector<double> bitSum_;
  std::vector<int32_t> bitCount_;
  double measuredPositiveSum_{0.0};
  int32_t measuredPositiveCount_{0};
  int32_t measuredZeroCount_{0};

  std::vector<std::string> itemKeys_;
  std::unordered_map<std::string, double> keyedHeights_;
  std::vector<int32_t> itemTypes_;
  std::vector<int32_t> stickyHeaderIndices_;
  double scrollVelocity_{0.0};

  int32_t anchorIndex_{0};
  double anchorOffset_{0.0};

  std::vector<int32_t> slotToItem_;
  std::vector<int32_t> slotTargetItem_;
  std::vector<bool> slotPendingBind_;
  std::vector<int32_t> slotLastType_;
  std::unordered_map<int32_t, int32_t> itemToSlot_;
};

} // namespace facebook::react
