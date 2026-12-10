/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTViewComponentView.h>
#import <UIKit/UIKit.h>

NS_ASSUME_NONNULL_BEGIN

@class RCTVirtualListComponentView;

static const NSInteger RCTVirtualListSlotUnsetIndex = -99;
static const NSInteger RCTVirtualListSlotInvalidItemIndex = -1;
static const NSInteger RCTVirtualListSlotHeaderIndex = -1;
static const NSInteger RCTVirtualListSlotFooterIndex = -2;
static const CGFloat RCTVirtualListSlotUnmeasuredHeight = -1.0;

/**
 * A recycled item slot managed by RCTVirtualListComponentView.
 *
 * Fabric lays out each slot independently at (0, 0, listWidth, itemHeight) using
 * absolute positioning, while RCTVirtualListComponentView positions visible slots
 * inside its UIScrollView via CALayer position updates and hides offscreen slots.
 */
@interface RCTVirtualListSlotComponentView : RCTViewComponentView

@property (nonatomic, readonly) NSInteger slotIndex;
@property (nonatomic, readonly) NSInteger itemIndex;
@property (nonatomic, readonly) CGFloat measuredSlotHeight;
@property (nonatomic, assign) BOOL isSlotVisible;
@property (nonatomic, assign) CGFloat virtualY;
@property (nonatomic, weak, nullable) RCTVirtualListComponentView *listView;

- (void)applyVirtualPosition;

@end

NS_ASSUME_NONNULL_END
