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

static constexpr CGFloat kUnmeasuredSlotHeight = -1.0;

@implementation RCTVirtualListSlotComponentView {
  NSInteger _slotIndex;
  NSInteger _boundItemIndex;
  CGFloat _measuredItemHeight;
  RNVirtualListSlotShadowNode::ConcreteState::Shared _state;
  CGFloat _lastStateOffsetY;
}

- (instancetype)initWithFrame:(CGRect)frame
{
  if (self = [super initWithFrame:frame]) {
    static const auto defaultProps = std::make_shared<const RNVirtualListSlotProps>();
    _props = defaultProps;
    _slotIndex = -1;
    _boundItemIndex = -1;
    _measuredItemHeight = kUnmeasuredSlotHeight;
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

- (CGFloat)measuredItemHeight
{
  return _measuredItemHeight;
}

- (void)updateProps:(const Props::Shared &)props oldProps:(const Props::Shared &)oldProps
{
  const auto &newProps = static_cast<const RNVirtualListSlotProps &>(*props);
  const BOOL bindingChanged = (_boundItemIndex != newProps.boundItemIndex);
  const BOOL changed = (_slotIndex != newProps.slotIndex) || bindingChanged;
  _slotIndex = newProps.slotIndex;
  _boundItemIndex = newProps.boundItemIndex;
  if (bindingChanged) {
    _measuredItemHeight = kUnmeasuredSlotHeight;
  }

  [super updateProps:props oldProps:oldProps];

  if (changed && _slotIndex >= 0) {
    [_slotDelegate virtualListSlotDidUpdateBinding:self slotIndex:_slotIndex boundItemIndex:_boundItemIndex];
  }
}

- (void)updateLayoutMetrics:(const LayoutMetrics &)layoutMetrics
           oldLayoutMetrics:(const LayoutMetrics &)oldLayoutMetrics
{
  // Preserve parent-controlled y origin while applying Yoga's measured width/height.
  const CGFloat currentY = self.frame.origin.y;
  [super updateLayoutMetrics:layoutMetrics oldLayoutMetrics:oldLayoutMetrics];
  CGRect frame = self.frame;
  if (frame.origin.y != currentY) {
    frame.origin.y = currentY;
    self.frame = frame;
  }

  const CGFloat newHeight = layoutMetrics.frame.size.height;
  if (fabs(newHeight - _measuredItemHeight) >= 0.5) {
    _measuredItemHeight = newHeight;
    if (_boundItemIndex >= 0) {
      [_slotDelegate virtualListSlotDidMeasureHeight:self
                                           slotIndex:_slotIndex
                                      boundItemIndex:_boundItemIndex
                                              height:newHeight];
    }
  }
}

- (void)updateState:(const State::Shared &)state oldState:(const State::Shared &)oldState
{
  _state = std::static_pointer_cast<const RNVirtualListSlotShadowNode::ConcreteState>(state);
}

- (void)updateShadowStateOffsetY:(CGFloat)offsetY
{
  if (!_state) {
    return;
  }
  if (!isnan(_lastStateOffsetY) && fabs(offsetY - _lastStateOffsetY) < 0.5) {
    return;
  }
  _lastStateOffsetY = offsetY;
  const Float targetY = static_cast<Float>(offsetY);
  _state->updateState([targetY](const RNVirtualListSlotShadowNode::ConcreteState::Data &oldData) {
    auto next = oldData;
    next.offsetY = targetY;
    return std::make_shared<const RNVirtualListSlotShadowNode::ConcreteState::Data>(next);
  });
}

- (void)prepareForRecycle
{
  [super prepareForRecycle];
  _slotIndex = -1;
  _boundItemIndex = -1;
  _measuredItemHeight = kUnmeasuredSlotHeight;
  _state.reset();
  _lastStateOffsetY = NAN;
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
