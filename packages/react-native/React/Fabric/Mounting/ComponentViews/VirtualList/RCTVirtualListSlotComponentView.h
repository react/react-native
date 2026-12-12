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
- (void)virtualListSlotDidMeasureSize:(UIView *)slotView
                            slotIndex:(NSInteger)slotIndex
                       boundItemIndex:(NSInteger)boundItemIndex
                                 size:(CGFloat)size;
@end

@interface RCTVirtualListSlotComponentView : RCTViewComponentView

@property (nonatomic, readonly) NSInteger slotIndex;
@property (nonatomic, readonly) NSInteger boundItemIndex;
@property (nonatomic, readonly) BOOL horizontal;
@property (nonatomic, readonly) CGFloat measuredItemSize;
@property (nonatomic, weak, nullable) id<RCTVirtualListSlotDelegate> slotDelegate;

- (CGFloat)adoptCurrentLayoutSizeIfUnmeasured;
- (void)updateShadowStateOffsetX:(CGFloat)offsetX offsetY:(CGFloat)offsetY;

@end

NS_ASSUME_NONNULL_END
