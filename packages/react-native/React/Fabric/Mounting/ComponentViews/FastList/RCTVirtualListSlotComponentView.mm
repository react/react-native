/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTVirtualListSlotComponentView.h"

#import <react/renderer/components/FBReactNativeSpec/ComponentDescriptors.h>
#import <react/renderer/components/FBReactNativeSpec/EventEmitters.h>
#import <react/renderer/components/FBReactNativeSpec/Props.h>
#import <react/renderer/components/FBReactNativeSpec/RCTComponentViewHelpers.h>

#import "RCTFabricComponentsPlugins.h"
#import "RCTVirtualListComponentView.h"

using namespace facebook::react;

static const CGFloat kOffscreenVirtualY = -100000.0;

@implementation RCTVirtualListSlotComponentView {
  BOOL _pendingBindingUpdate;
  BOOL _pendingLayoutUpdate;
}

- (instancetype)initWithFrame:(CGRect)frame
{
  if (self = [super initWithFrame:frame]) {
    _props = RNVirtualListSlotShadowNode::defaultSharedProps();
    _slotIndex = RCTVirtualListSlotUnsetIndex;
    _itemIndex = RCTVirtualListSlotInvalidItemIndex;
    _measuredSlotHeight = RCTVirtualListSlotUnmeasuredHeight;
    _isSlotVisible = NO;
    _virtualY = kOffscreenVirtualY;
    _pendingBindingUpdate = NO;
    _pendingLayoutUpdate = NO;
    self.hidden = YES;
  }
  return self;
}

#pragma mark - RCTComponentViewProtocol

+ (ComponentDescriptorProvider)componentDescriptorProvider
{
  return concreteComponentDescriptorProvider<RNVirtualListSlotComponentDescriptor>();
}

- (void)updateProps:(const Props::Shared &)props oldProps:(const Props::Shared &)oldProps
{
  const auto &newConcreteProps = static_cast<const RNVirtualListSlotProps &>(*props);

  NSInteger nextSlotIndex = static_cast<NSInteger>(newConcreteProps.slotIndex);
  NSInteger nextItemIndex = static_cast<NSInteger>(newConcreteProps.itemIndex);

  if (nextSlotIndex != _slotIndex || nextItemIndex != _itemIndex) {
    if (nextItemIndex != _itemIndex) {
      _measuredSlotHeight = RCTVirtualListSlotUnmeasuredHeight;
    }
    _slotIndex = nextSlotIndex;
    _itemIndex = nextItemIndex;
    _pendingBindingUpdate = YES;
  }

  [super updateProps:props oldProps:oldProps];
}

- (void)updateLayoutMetrics:(const LayoutMetrics &)layoutMetrics
           oldLayoutMetrics:(const LayoutMetrics &)oldLayoutMetrics
{
  [super updateLayoutMetrics:layoutMetrics oldLayoutMetrics:oldLayoutMetrics];

  CGFloat newHeight = static_cast<CGFloat>(layoutMetrics.frame.size.height);
  if (_measuredSlotHeight < 0.0 || fabs(newHeight - _measuredSlotHeight) > 0.01) {
    _measuredSlotHeight = newHeight;
    _pendingLayoutUpdate = YES;
  }

  [self applyVirtualPosition];
}

- (void)finalizeUpdates:(RNComponentViewUpdateMask)updateMask
{
  [super finalizeUpdates:updateMask];

  CGFloat layoutHeight = static_cast<CGFloat>(_layoutMetrics.frame.size.height);
  if (layoutHeight >= 0.0 && (_measuredSlotHeight < 0.0 || fabs(layoutHeight - _measuredSlotHeight) > 0.01)) {
    _measuredSlotHeight = layoutHeight;
    _pendingLayoutUpdate = YES;
  }

  [self applyVirtualPosition];

  BOOL bindingChanged = _pendingBindingUpdate;
  BOOL layoutChanged = _pendingLayoutUpdate;
  _pendingBindingUpdate = NO;
  _pendingLayoutUpdate = NO;

  RCTVirtualListComponentView *listView = _listView;
  if (listView != nil) {
    if (bindingChanged) {
      [listView onSlotBindingUpdated:self slotIndex:_slotIndex itemIndex:_itemIndex];
    }
    if ((layoutChanged || bindingChanged) && _measuredSlotHeight >= 0.0) {
      [listView onSlotMeasured:self slotIndex:_slotIndex itemIndex:_itemIndex height:_measuredSlotHeight];
    }
  }
}

- (void)setVirtualY:(CGFloat)virtualY
{
  if (fabs(_virtualY - virtualY) > 0.01) {
    _virtualY = virtualY;
    [self applyVirtualPosition];
  }
}

- (void)setIsSlotVisible:(BOOL)isSlotVisible
{
  _isSlotVisible = isSlotVisible;
  BOOL shouldHide = !isSlotVisible;
  if (self.hidden != shouldHide) {
    self.hidden = shouldHide;
  }
}

- (void)applyVirtualPosition
{
  CGRect bounds = self.layer.bounds;
  CGPoint anchor = self.layer.anchorPoint;
  CGFloat targetX = static_cast<CGFloat>(_layoutMetrics.frame.origin.x) + bounds.size.width * anchor.x;
  CGFloat targetY = _virtualY + bounds.size.height * anchor.y;
  CGPoint currentPos = self.layer.position;
  if (fabs(currentPos.x - targetX) > 0.01 || fabs(currentPos.y - targetY) > 0.01) {
    self.layer.position = CGPointMake(targetX, targetY);
  }
}

- (void)prepareForRecycle
{
  [super prepareForRecycle];
  _slotIndex = RCTVirtualListSlotUnsetIndex;
  _itemIndex = RCTVirtualListSlotInvalidItemIndex;
  _measuredSlotHeight = RCTVirtualListSlotUnmeasuredHeight;
  _isSlotVisible = NO;
  _virtualY = kOffscreenVirtualY;
  _pendingBindingUpdate = NO;
  _pendingLayoutUpdate = NO;
  _listView = nil;
  self.hidden = YES;
}

@end

Class<RCTComponentViewProtocol> RCTVirtualListSlotCls(void)
{
  return RCTVirtualListSlotComponentView.class;
}
