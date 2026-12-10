/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTViewComponentView.h>
#import <UIKit/UIKit.h>

NS_ASSUME_NONNULL_BEGIN

@class RCTVirtualListSlotComponentView;

/**
 * High-performance native virtualizing list container for iOS Fabric.
 *
 * Mirrors RecyclerView / UITableView anchor-based layout on top of native UIScrollView:
 * - Scrolls at 120Hz ProMotion across the full itemCount using measured heights + running
 *   average, so fast flings never hit a wall at the end of rendered cells.
 * - Prefetches items ahead of the scroll direction asynchronously on the JS thread so most
 *   frames require zero UI-thread JS work.
 * - Falls back to same-frame synchronous binding (EventEmitter::experimental_flushSync ->
 *   AppleEventBeat CoreAnimation display-phase flush) whenever a fast fling catches up to an
 *   unmounted visible item, eliminating blank frames.
 * - Positions recycled RCTVirtualListSlotComponentView children inside UIScrollView via pure
 *   CALayer position updates and hides offscreen slots.
 */
@interface RCTVirtualListComponentView : RCTViewComponentView

@property (nonatomic, strong, readonly) UIScrollView *scrollView;

- (void)onSlotBindingUpdated:(RCTVirtualListSlotComponentView *)slot
                   slotIndex:(NSInteger)slotIndex
                   itemIndex:(NSInteger)itemIndex;

- (void)onSlotMeasured:(RCTVirtualListSlotComponentView *)slot
             slotIndex:(NSInteger)slotIndex
             itemIndex:(NSInteger)itemIndex
                height:(CGFloat)newHeight;

@end

NS_ASSUME_NONNULL_END
