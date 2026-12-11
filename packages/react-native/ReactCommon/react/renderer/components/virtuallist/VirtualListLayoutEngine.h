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

  struct SlotPlacement {
    int32_t slotIndex{-1};
    int32_t itemIndex{-1};
    double y{0.0};
    double height{0.0};
    bool visible{false};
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
    int32_t firstVisibleIndex{-1};
    int32_t lastVisibleIndex{-1};
    bool hasUrgentBinds{false};

    void clear()
    {
      placements.clear();
      bindRequests.clear();
      anchorIndex = 0;
      anchorOffset = 0.0;
      estimatedScrollOffset = 0.0;
      estimatedContentHeight = 0.0;
      firstVisibleIndex = -1;
      lastVisibleIndex = -1;
      hasUrgentBinds = false;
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

    if (count < prevCount) {
      // Recompute running average when items are truncated.
      recomputeMeasuredStats();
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
    if (prev > 0.0) {
      measuredPositiveSum_ -= prev;
      measuredPositiveCount_--;
    }
    measuredHeights_[static_cast<size_t>(itemIndex)] = height;
    if (height > 0.0) {
      measuredPositiveSum_ += height;
      measuredPositiveCount_++;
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

  void scrollToIndex(int32_t index)
  {
    if (itemCount_ == 0) {
      anchorIndex_ = 0;
      anchorOffset_ = -contentInsetTop_;
      return;
    }
    const int32_t clamped = std::clamp<int32_t>(index, 0, itemCount_ - 1);
    anchorIndex_ = clamped;
    anchorOffset_ = (clamped == 0) ? -contentInsetTop_ : 0.0;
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
    double cursor = contentInsetTop_;
    int32_t idx = 0;
    while (idx < itemCount_ - 1) {
      const double h = getItemHeight(idx);
      if (cursor + h > target) {
        break;
      }
      cursor += h;
      idx++;
    }
    anchorIndex_ = idx;
    anchorOffset_ = target - cursor;
    normalizeAnchor();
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

    if (itemCount_ == 0 || slotCount_ == 0 || viewportHeight_ <= 0.0) {
      return;
    }

    // 1. Collect desired items covering [ -prefetchDistance_, viewportHeight_ + prefetchDistance_ ].
    struct DesiredItem {
      int32_t itemIndex;
      double top;
      double height;
      bool visible;
    };

    std::vector<DesiredItem> forwardItems;
    double y = -anchorOffset_;
    int32_t idx = anchorIndex_;
    const double bottomLimit = viewportHeight_ + prefetchDistance_;
    while (idx < itemCount_ && y < bottomLimit) {
      const double h = getItemHeight(idx);
      const bool vis = (y + h > 0.0) && (y < viewportHeight_);
      if (vis) {
        if (out.firstVisibleIndex == -1) {
          out.firstVisibleIndex = idx;
        }
        out.lastVisibleIndex = idx;
      }
      forwardItems.push_back({idx, y, h, vis});
      y += h;
      idx++;
    }

    std::vector<DesiredItem> backwardItems;
    double backY = -anchorOffset_;
    int32_t backIdx = anchorIndex_ - 1;
    const double topLimit = -prefetchDistance_;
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
      backwardItems.push_back({backIdx, backY, h, vis});
      backIdx--;
    }

    // Combine in order: visible items first (so visible items ALWAYS win slot
    // allocation before prefetch items!), then forward prefetch, then backward
    // prefetch.
    std::vector<DesiredItem> ordered;
    ordered.reserve(forwardItems.size() + backwardItems.size());
    for (const auto &item : forwardItems) {
      if (item.visible) {
        ordered.push_back(item);
      }
    }
    for (const auto &item : backwardItems) {
      if (item.visible) {
        ordered.push_back(item);
      }
    }
    for (const auto &item : forwardItems) {
      if (!item.visible) {
        ordered.push_back(item);
      }
    }
    for (const auto &item : backwardItems) {
      if (!item.visible) {
        ordered.push_back(item);
      }
    }

    const int32_t fillStart = backwardItems.empty() ? anchorIndex_ : backwardItems.back().itemIndex;
    const int32_t fillEnd = forwardItems.empty() ? anchorIndex_ : forwardItems.back().itemIndex;
    const int32_t visCenter =
        out.firstVisibleIndex >= 0 ? (out.firstVisibleIndex + out.lastVisibleIndex) / 2 : anchorIndex_;

    std::vector<bool> slotActive(static_cast<size_t>(slotCount_), false);
    out.placements.reserve(static_cast<size_t>(slotCount_));

    for (const auto &desired : ordered) {
      int32_t slot = -1;
      auto it = itemToSlot_.find(desired.itemIndex);
      if (it != itemToSlot_.end()) {
        slot = it->second;
      } else {
        slot = acquireSlot(fillStart, fillEnd, visCenter, slotActive);
        if (slot < 0) {
          continue;
        }
        assignSlot(slot, desired.itemIndex);
        out.bindRequests.push_back({slot, desired.itemIndex, desired.visible});
        if (desired.visible) {
          out.hasUrgentBinds = true;
        }
      }

      slotActive[static_cast<size_t>(slot)] = true;
      const bool boundReady = (slotToItem_[slot] == desired.itemIndex);
      const bool shouldShow = boundReady && desired.visible;
      out.placements.push_back(
          {slot, desired.itemIndex, boundReady ? desired.top : kOffscreenY, desired.height, shouldShow});
    }

    // Mark all inactive slots as hidden and parked far offscreen so Fabric
    // UpdateLayout visibility resets can never flash them inside the viewport.
    for (int32_t s = 0; s < slotCount_; ++s) {
      if (!slotActive[static_cast<size_t>(s)]) {
        out.placements.push_back({s, slotToItem_[s], kOffscreenY, 0.0, false});
      }
    }
  }

  double computeEstimatedContentHeight() const
  {
    if (itemCount_ == 0) {
      return contentInsetTop_ + contentInsetBottom_;
    }
    const double est = getEstimatedItemHeight();
    const int32_t unmeasured = itemCount_ - measuredZeroCount() - measuredPositiveCount_;
    return contentInsetTop_ + contentInsetBottom_ + measuredPositiveSum_ +
        static_cast<double>(std::max<int32_t>(0, unmeasured)) * est;
  }

  double computeEstimatedScrollOffset() const
  {
    if (itemCount_ == 0) {
      return 0.0;
    }
    double offset = contentInsetTop_;
    for (int32_t i = 0; i < anchorIndex_; ++i) {
      offset += getItemHeight(i);
    }
    return std::max(0.0, offset + anchorOffset_);
  }

 private:
  int32_t measuredZeroCount() const
  {
    int32_t zeros = 0;
    for (double h : measuredHeights_) {
      if (h == 0.0) {
        zeros++;
      }
    }
    return zeros;
  }

  void recomputeMeasuredStats()
  {
    measuredPositiveSum_ = 0.0;
    measuredPositiveCount_ = 0;
    for (double h : measuredHeights_) {
      if (h > 0.0) {
        measuredPositiveSum_ += h;
        measuredPositiveCount_++;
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
    itemToSlot_[itemIndex] = slot;
  }

  int32_t acquireSlot(int32_t fillStart, int32_t fillEnd, int32_t visCenter, const std::vector<bool> &slotActive)
  {
    // 1. Prefer any completely free slot.
    for (int32_t s = 0; s < slotCount_; ++s) {
      if (!slotActive[static_cast<size_t>(s)] && slotTargetItem_[s] == -1) {
        return s;
      }
    }
    // 2. Recycle the furthest offscreen inactive slot.
    int32_t bestSlot = -1;
    int64_t bestScore = -1;
    for (int32_t s = 0; s < slotCount_; ++s) {
      if (slotActive[static_cast<size_t>(s)]) {
        continue;
      }
      const int32_t target = slotTargetItem_[s];
      if (target >= fillStart && target <= fillEnd) {
        continue;
      }
      const int64_t dist = std::abs(static_cast<int64_t>(target) - visCenter);
      const int64_t score = (slotPendingBind_[s] ? 0 : 100000) + dist;
      if (score > bestScore) {
        bestScore = score;
        bestSlot = s;
      }
    }
    return bestSlot;
  }

  void normalizeAnchor()
  {
    if (itemCount_ == 0) {
      anchorIndex_ = 0;
      anchorOffset_ = -contentInsetTop_;
      return;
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

    // Clamp top boundary.
    if (anchorIndex_ == 0 && anchorOffset_ < -contentInsetTop_) {
      anchorOffset_ = -contentInsetTop_;
      return;
    }

    if (viewportHeight_ <= 0.0) {
      return;
    }

    // Compute exact bottom-most valid (maxAnchorIndex, maxAnchorOffset) by
    // walking backward from the last item up to `viewportHeight_ - contentInsetBottom_`.
    double remaining = viewportHeight_ - contentInsetBottom_;
    int32_t bottomIdx = itemCount_ - 1;
    while (bottomIdx >= 0) {
      const double h = getItemHeight(bottomIdx);
      if (h >= remaining) {
        break;
      }
      remaining -= h;
      if (bottomIdx == 0) {
        // Total content fits inside the viewport: pin to top.
        anchorIndex_ = 0;
        anchorOffset_ = -contentInsetTop_;
        return;
      }
      bottomIdx--;
    }

    const double maxAnchorOffset = getItemHeight(bottomIdx) - remaining;
    if (anchorIndex_ > bottomIdx || (anchorIndex_ == bottomIdx && anchorOffset_ > maxAnchorOffset)) {
      anchorIndex_ = bottomIdx;
      anchorOffset_ = maxAnchorOffset;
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
  double measuredPositiveSum_{0.0};
  int32_t measuredPositiveCount_{0};

  int32_t anchorIndex_{0};
  double anchorOffset_{0.0};

  std::vector<int32_t> slotToItem_;
  std::vector<int32_t> slotTargetItem_;
  std::vector<bool> slotPendingBind_;
  std::unordered_map<int32_t, int32_t> itemToSlot_;
};

} // namespace facebook::react
