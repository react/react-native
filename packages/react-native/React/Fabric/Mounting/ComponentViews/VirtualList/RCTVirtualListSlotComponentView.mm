/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTVirtualListSlotComponentView.h"

#import <react/renderer/components/FBReactNativeSpec/Props.h>
#import <react/renderer/components/virtuallist/RNVirtualListSlotComponentDescriptor.h>
#import <react/renderer/components/virtuallist/RNVirtualListSlotShadowNode.h>

#import "RCTFabricComponentsPlugins.h"

using namespace facebook::react;

static constexpr CGFloat kUnmeasuredSlotSize = -1.0;

@implementation RCTVirtualListSlotComponentView {
  NSInteger _slotIndex;
  NSInteger _boundItemIndex;
  BOOL _horizontal;
  CGFloat _measuredItemSize;
  RNVirtualListSlotShadowNode::ConcreteState::Shared _state;
  CGFloat _lastStateOffsetX;
  CGFloat _lastStateOffsetY;
}

- (instancetype)initWithFrame:(CGRect)frame
{
  if (self = [super initWithFrame:frame]) {
    static const auto defaultProps = std::make_shared<const RNVirtualListSlotProps>();
    _props = defaultProps;
    _slotIndex = -1;
    _boundItemIndex = -1;
    _horizontal = NO;
    _measuredItemSize = kUnmeasuredSlotSize;
    _lastStateOffsetX = NAN;
    _lastStateOffsetY = NAN;
  }
  return self;
}

- (NSInteger)slotIndex
{
  return _slotIndex;
}

- (NSInteger)boundItemIndex
{
  return _boundItemIndex;
}

- (BOOL)horizontal
{
  return _horizontal;
}

- (CGFloat)measuredItemSize
{
  return _measuredItemSize;
}

- (CGFloat)adoptCurrentLayoutSizeIfUnmeasured
{
  if (_measuredItemSize >= 0.0) {
    return kUnmeasuredSlotSize;
  }
  const CGFloat existing = _horizontal ? self.bounds.size.width : self.bounds.size.height;
  if (existing > 0.0) {
    _measuredItemSize = existing;
    return existing;
  }
  return kUnmeasuredSlotSize;
}

- (void)updateProps:(const Props::Shared &)props oldProps:(const Props::Shared &)oldProps
{
  const auto &newProps = static_cast<const RNVirtualListSlotProps &>(*props);
  const BOOL bindingChanged = (_boundItemIndex != newProps.boundItemIndex);
  const BOOL axisChanged = (_horizontal != (newProps.horizontal ? YES : NO));
  const BOOL changed = (_slotIndex != newProps.slotIndex) || bindingChanged;
  _slotIndex = newProps.slotIndex;
  _boundItemIndex = newProps.boundItemIndex;
  _horizontal = newProps.horizontal ? YES : NO;
  if (bindingChanged || axisChanged) {
    _measuredItemSize = kUnmeasuredSlotSize;
  }

  [super updateProps:props oldProps:oldProps];

  if (changed && _slotIndex >= 0) {
    [_slotDelegate virtualListSlotDidUpdateBinding:self slotIndex:_slotIndex boundItemIndex:_boundItemIndex];
  }
}

- (void)updateLayoutMetrics:(const LayoutMetrics &)layoutMetrics
           oldLayoutMetrics:(const LayoutMetrics &)oldLayoutMetrics
{
  // Preserve parent-controlled main-axis origin via `center` (transform-safe
  // for inverted lists) while applying Yoga's measured bounds.
  const CGFloat prevOriginX = self.center.x - self.bounds.size.width * 0.5;
  const CGFloat prevOriginY = self.center.y - self.bounds.size.height * 0.5;
  [super updateLayoutMetrics:layoutMetrics oldLayoutMetrics:oldLayoutMetrics];
  const CGSize newBoundsSize = self.bounds.size;
  if (_horizontal) {
    self.center = CGPointMake(prevOriginX + newBoundsSize.width * 0.5, newBoundsSize.height * 0.5);
  } else {
    self.center = CGPointMake(newBoundsSize.width * 0.5, prevOriginY + newBoundsSize.height * 0.5);
  }

  const CGFloat newSize = _horizontal ? layoutMetrics.frame.size.width : layoutMetrics.frame.size.height;
  if (fabs(newSize - _measuredItemSize) >= 0.5) {
    _measuredItemSize = newSize;
    if (_boundItemIndex >= 0) {
      [_slotDelegate virtualListSlotDidMeasureSize:self
                                         slotIndex:_slotIndex
                                    boundItemIndex:_boundItemIndex
                                              size:newSize];
    }
  }
}

- (void)updateState:(const State::Shared &)state oldState:(const State::Shared &)oldState
{
  _state = std::static_pointer_cast<const RNVirtualListSlotShadowNode::ConcreteState>(state);
}

- (void)updateShadowStateOffsetX:(CGFloat)offsetX offsetY:(CGFloat)offsetY
{
  if (!_state) {
    return;
  }
  const BOOL xSame = !isnan(_lastStateOffsetX) && fabs(offsetX - _lastStateOffsetX) < 0.5;
  const BOOL ySame = !isnan(_lastStateOffsetY) && fabs(offsetY - _lastStateOffsetY) < 0.5;
  if (xSame && ySame) {
    return;
  }
  _lastStateOffsetX = offsetX;
  _lastStateOffsetY = offsetY;
  const Float targetX = static_cast<Float>(offsetX);
  const Float targetY = static_cast<Float>(offsetY);
  _state->updateState([targetX, targetY](const RNVirtualListSlotShadowNode::ConcreteState::Data &oldData) {
    auto next = oldData;
    next.offsetX = targetX;
    next.offsetY = targetY;
    return std::make_shared<const RNVirtualListSlotShadowNode::ConcreteState::Data>(next);
  });
}

- (void)prepareForRecycle
{
  [super prepareForRecycle];
  _slotIndex = -1;
  _boundItemIndex = -1;
  _horizontal = NO;
  _measuredItemSize = kUnmeasuredSlotSize;
  _state.reset();
  _lastStateOffsetX = NAN;
  _lastStateOffsetY = NAN;
  self.layer.zPosition = 0.0;
  _slotDelegate = nil;
}

+ (ComponentDescriptorProvider)componentDescriptorProvider
{
  return concreteComponentDescriptorProvider<RNVirtualListSlotComponentDescriptor>();
}

@end

Class<RCTComponentViewProtocol> RNVirtualListSlotCls(void)
{
  return RCTVirtualListSlotComponentView.class;
}
