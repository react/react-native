/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import <React/RCTViewComponentView.h>

NS_ASSUME_NONNULL_BEGIN

@protocol RCTVirtualListSlotDelegate <NSObject>
- (void)virtualListSlotDidUpdateBinding:(UIView *)slotView
                              slotIndex:(NSInteger)slotIndex
                         boundItemIndex:(NSInteger)boundItemIndex;
- (void)virtualListSlotDidMeasureHeight:(UIView *)slotView
                              slotIndex:(NSInteger)slotIndex
                         boundItemIndex:(NSInteger)boundItemIndex
                                 height:(CGFloat)height;
@end

@interface RCTVirtualListSlotComponentView : RCTViewComponentView

@property (nonatomic, readonly) NSInteger slotIndex;
@property (nonatomic, readonly) NSInteger boundItemIndex;
@property (nonatomic, readonly) CGFloat measuredItemHeight;
@property (nonatomic, weak, nullable) id<RCTVirtualListSlotDelegate> slotDelegate;

- (void)updateShadowStateOffsetY:(CGFloat)offsetY;

@end

NS_ASSUME_NONNULL_END
