/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTVirtualListComponentView.h"
#import "RCTVirtualListSlotComponentView.h"

#import <react/renderer/components/FBReactNativeSpec/ComponentDescriptors.h>
#import <react/renderer/components/FBReactNativeSpec/EventEmitters.h>
#import <react/renderer/components/FBReactNativeSpec/Props.h>
#import <react/renderer/components/FBReactNativeSpec/RCTComponentViewHelpers.h>
#import <react/renderer/components/virtuallist/RNVirtualListComponentDescriptor.h>
#import <react/renderer/components/virtuallist/RNVirtualListShadowNode.h>
#import <react/renderer/components/virtuallist/VirtualListLayoutEngine.h>

#import "RCTFabricComponentsPlugins.h"

using namespace facebook::react;

@interface RCTVirtualListComponentView () <
    UIScrollViewDelegate,
    RCTVirtualListSlotDelegate,
    RCTRNVirtualListViewProtocol>
@end

@implementation RCTVirtualListComponentView {
  UIScrollView *_scrollView;
  VirtualListLayoutEngine _engine;
  VirtualListLayoutEngine::LayoutPlan _plan;
  NSMutableDictionary<NSNumber *, RCTVirtualListSlotComponentView *> *_slotViews;
  RNVirtualListShadowNode::ConcreteState::Shared _state;
  CGFloat _lastContentOffsetY;
  CGFloat _lastStateContentOffsetY;
  CFTimeInterval _lastStateUpdateTime;
  BOOL _suppressScrollEvent;
  BOOL _inLayoutPass;
  NSInteger _lastEndReachedItemCount;
}

- (instancetype)initWithFrame:(CGRect)frame
{
  if (self = [super initWithFrame:frame]) {
    static const auto defaultProps = std::make_shared<const RNVirtualListProps>();
    _props = defaultProps;

    _slotViews = [NSMutableDictionary new];
    _lastContentOffsetY = 0.0;
    _lastStateContentOffsetY = NAN;
    _lastStateUpdateTime = 0.0;
    _lastEndReachedItemCount = -1;

    _scrollView = [[UIScrollView alloc] initWithFrame:self.bounds];
    _scrollView.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    _scrollView.delegate = self;
    _scrollView.showsVerticalScrollIndicator = YES;
    _scrollView.showsHorizontalScrollIndicator = NO;
    _scrollView.alwaysBounceVertical = YES;
    [self addSubview:_scrollView];

    _engine.setSlotCount(defaultProps->slotCount);
    _engine.setEstimatedItemHeight(defaultProps->estimatedItemHeight);
    _engine.setPrefetchDistance(defaultProps->prefetchDistance);
  }
  return self;
}

- (void)layoutSubviews
{
  [super layoutSubviews];
  if (!CGRectEqualToRect(_scrollView.frame, self.bounds)) {
    _scrollView.frame = self.bounds;
  }
  const CGFloat viewportHeight = self.bounds.size.height;
  if (viewportHeight > 0.0 && fabs(viewportHeight - _engine.getViewportHeight()) >= 0.5) {
    _engine.setViewportHeight(viewportHeight);
    [self layoutSlotsAllowSyncBind:NO];
  }
}

- (void)mountChildComponentView:(UIView<RCTComponentViewProtocol> *)childComponentView index:(NSInteger)index
{
  [_scrollView addSubview:childComponentView];
  if ([childComponentView isKindOfClass:[RCTVirtualListSlotComponentView class]]) {
    RCTVirtualListSlotComponentView *slot = (RCTVirtualListSlotComponentView *)childComponentView;
    slot.slotDelegate = self;
    if (slot.slotIndex >= 0) {
      _slotViews[@(slot.slotIndex)] = slot;
      if (slot.boundItemIndex >= 0) {
        _engine.onSlotBound(static_cast<int32_t>(slot.slotIndex), static_cast<int32_t>(slot.boundItemIndex));
      }
    }
    [self layoutSlotsAllowSyncBind:NO];
  }
}

- (void)unmountChildComponentView:(UIView<RCTComponentViewProtocol> *)childComponentView index:(NSInteger)index
{
  if ([childComponentView isKindOfClass:[RCTVirtualListSlotComponentView class]]) {
    RCTVirtualListSlotComponentView *slot = (RCTVirtualListSlotComponentView *)childComponentView;
    slot.slotDelegate = nil;
    if (slot.slotIndex >= 0) {
      [_slotViews removeObjectForKey:@(slot.slotIndex)];
    }
  }
  [childComponentView removeFromSuperview];
}

- (void)updateState:(const State::Shared &)state oldState:(const State::Shared &)oldState
{
  _state = std::static_pointer_cast<const RNVirtualListShadowNode::ConcreteState>(state);
}

- (void)updateProps:(const Props::Shared &)props oldProps:(const Props::Shared &)oldProps
{
  const auto &oldViewProps = static_cast<const RNVirtualListProps &>(*_props);
  const auto &newViewProps = static_cast<const RNVirtualListProps &>(*props);

  BOOL needsLayout = NO;
  if (oldViewProps.itemKeys != newViewProps.itemKeys) {
    _engine.setItemKeys(newViewProps.itemKeys);
    if (static_cast<NSInteger>(_engine.getItemCount()) != _lastEndReachedItemCount) {
      _lastEndReachedItemCount = -1;
    }
    needsLayout = YES;
  }
  if (oldViewProps.itemCount != newViewProps.itemCount) {
    if (newViewProps.itemKeys.empty()) {
      _engine.setItemCount(newViewProps.itemCount);
    }
    if (newViewProps.itemCount != _lastEndReachedItemCount) {
      _lastEndReachedItemCount = -1;
    }
    needsLayout = YES;
  }
  if (oldViewProps.slotCount != newViewProps.slotCount) {
    _engine.setSlotCount(newViewProps.slotCount);
    needsLayout = YES;
  }
  if (oldViewProps.estimatedItemHeight != newViewProps.estimatedItemHeight) {
    _engine.setEstimatedItemHeight(newViewProps.estimatedItemHeight);
    needsLayout = YES;
  }
  if (oldViewProps.prefetchDistance != newViewProps.prefetchDistance) {
    _engine.setPrefetchDistance(newViewProps.prefetchDistance);
    needsLayout = YES;
  }
  if (oldViewProps.contentInsetTop != newViewProps.contentInsetTop ||
      oldViewProps.contentInsetBottom != newViewProps.contentInsetBottom) {
    _engine.setContentInsets(newViewProps.contentInsetTop, newViewProps.contentInsetBottom);
    needsLayout = YES;
  }
  if (oldViewProps.showsVerticalScrollIndicator != newViewProps.showsVerticalScrollIndicator) {
    _scrollView.showsVerticalScrollIndicator = newViewProps.showsVerticalScrollIndicator;
  }

  [super updateProps:props oldProps:oldProps];

  if (needsLayout) {
    [self layoutSlotsAllowSyncBind:NO];
  }
}

#pragma mark - RCTVirtualListSlotDelegate

- (void)virtualListSlotDidUpdateBinding:(UIView *)slotView
                              slotIndex:(NSInteger)slotIndex
                         boundItemIndex:(NSInteger)boundItemIndex
{
  if (slotIndex < 0) {
    return;
  }
  _slotViews[@(slotIndex)] = (RCTVirtualListSlotComponentView *)slotView;
  _engine.onSlotBound(static_cast<int32_t>(slotIndex), static_cast<int32_t>(boundItemIndex));
  if (!_inLayoutPass) {
    [self layoutSlotsAllowSyncBind:NO];
  }
}

- (void)virtualListSlotDidMeasureHeight:(UIView *)slotView
                              slotIndex:(NSInteger)slotIndex
                         boundItemIndex:(NSInteger)boundItemIndex
                                 height:(CGFloat)height
{
  if (boundItemIndex < 0 || height < 0.0) {
    return;
  }
  if (_engine.recordMeasuredHeight(static_cast<int32_t>(boundItemIndex), height) && !_inLayoutPass) {
    [self layoutSlotsAllowSyncBind:NO];
  }
}

#pragma mark - UIScrollViewDelegate

- (void)scrollViewDidScroll:(UIScrollView *)scrollView
{
  if (_suppressScrollEvent) {
    return;
  }
  const CGFloat currentY = scrollView.contentOffset.y;
  const CGFloat deltaY = currentY - _lastContentOffsetY;
  _lastContentOffsetY = currentY;

  if (fabs(deltaY) > 0.0) {
    _engine.scrollBy(deltaY);
    [self layoutSlotsAllowSyncBind:YES];
    [self updateShadowScrollOffsetForce:NO];
    [self emitScrollEvent];
  }
}

- (void)scrollViewDidEndDragging:(UIScrollView *)scrollView willDecelerate:(BOOL)decelerate
{
  if (!decelerate) {
    [self updateShadowScrollOffsetForce:YES];
  }
}

- (void)scrollViewDidEndDecelerating:(UIScrollView *)scrollView
{
  [self updateShadowScrollOffsetForce:YES];
}

#pragma mark - Commands

- (void)handleCommand:(const NSString *)commandName args:(const NSArray *)args
{
  RCTRNVirtualListHandleCommand(self, commandName, args);
}

- (void)scrollToIndex:(NSInteger)index animated:(BOOL)animated
{
  _engine.scrollToIndex(static_cast<int32_t>(index));
  [self layoutSlotsAllowSyncBind:!animated];
  [self syncScrollViewContentOffsetAnimated:animated];
  [self updateShadowScrollOffsetForce:YES];
  [self emitScrollEvent];
}

- (void)scrollToOffset:(double)offset animated:(BOOL)animated
{
  _engine.scrollToOffset(offset);
  [self layoutSlotsAllowSyncBind:!animated];
  [self syncScrollViewContentOffsetAnimated:animated];
  [self updateShadowScrollOffsetForce:YES];
  [self emitScrollEvent];
}

#pragma mark - Layout & Events

- (void)updateShadowScrollOffsetForce:(BOOL)force
{
  if (!_state) {
    return;
  }
  const CGFloat offsetY = _scrollView.contentOffset.y;
  if (!isnan(_lastStateContentOffsetY) && fabs(offsetY - _lastStateContentOffsetY) < 0.5) {
    return;
  }
  const CFTimeInterval now = CACurrentMediaTime();
  if (!force && now - _lastStateUpdateTime < 0.1) {
    return;
  }
  _lastStateContentOffsetY = offsetY;
  _lastStateUpdateTime = now;
  const Point nextOffset{0.0f, static_cast<Float>(offsetY)};
  _state->updateState([nextOffset](const RNVirtualListShadowNode::ConcreteState::Data &oldData) {
    auto next = oldData;
    next.contentOffset = nextOffset;
    return std::make_shared<const RNVirtualListShadowNode::ConcreteState::Data>(next);
  });
}

- (void)syncScrollViewContentOffsetAnimated:(BOOL)animated
{
  const CGFloat targetY = MAX(0.0, _plan.estimatedScrollOffset);
  _suppressScrollEvent = YES;
  _lastContentOffsetY = targetY;
  [_scrollView setContentOffset:CGPointMake(0.0, targetY) animated:animated];
  _suppressScrollEvent = NO;
}

- (void)layoutSlotsAllowSyncBind:(BOOL)allowSyncBind
{
  if (_inLayoutPass || self.bounds.size.height <= 0.0 || _engine.getItemCount() == 0) {
    return;
  }
  _inLayoutPass = YES;

  _engine.computeLayout(_plan);

  const CGFloat contentHeight = MAX(self.bounds.size.height, _plan.estimatedContentHeight);
  if (fabs(_scrollView.contentSize.height - contentHeight) >= 1.0 ||
      fabs(_scrollView.contentSize.width - self.bounds.size.width) >= 1.0) {
    _suppressScrollEvent = YES;
    _scrollView.contentSize = CGSizeMake(self.bounds.size.width, contentHeight);
    _suppressScrollEvent = NO;
  }

  const CGFloat viewportOriginY = _scrollView.contentOffset.y;
  for (const auto &placement : _plan.placements) {
    RCTVirtualListSlotComponentView *slot = _slotViews[@(placement.slotIndex)];
    if (!slot) {
      continue;
    }
    const CGFloat targetY = viewportOriginY + placement.y;
    CGRect frame = slot.frame;
    frame.origin.y = targetY;
    slot.frame = frame;
    slot.hidden = !placement.visible;
    const CGFloat stateOffsetY = (placement.y <= -50000.0) ? -10000.0 : targetY;
    [slot updateShadowStateOffsetY:stateOffsetY];
  }

  if (!_plan.bindRequests.empty()) {
    const BOOL canSync = _plan.hasUrgentBinds && allowSyncBind && self.window != nil;
    if (canSync) {
      [self emitBindSlotsEventSynchronous:YES onlyUrgent:YES excludeUrgent:NO];
      [self emitBindSlotsEventSynchronous:NO onlyUrgent:NO excludeUrgent:YES];
    } else {
      [self emitBindSlotsEventSynchronous:NO onlyUrgent:NO excludeUrgent:NO];
    }
  }

  const int32_t itemCount = _engine.getItemCount();
  if (_plan.lastVisibleIndex >= 0 && itemCount > 0 && _plan.lastVisibleIndex >= itemCount - 3 &&
      _lastEndReachedItemCount != itemCount) {
    _lastEndReachedItemCount = itemCount;
    const double distanceFromEnd =
        MAX(0.0, _plan.estimatedContentHeight - (_plan.estimatedScrollOffset + self.bounds.size.height));
    if (_eventEmitter) {
      static_cast<const RNVirtualListEventEmitter &>(*_eventEmitter).onEndReached({.distanceFromEnd = distanceFromEnd});
    }
  }

  _inLayoutPass = NO;
}

- (void)emitBindSlotsEventSynchronous:(BOOL)synchronous onlyUrgent:(BOOL)onlyUrgent excludeUrgent:(BOOL)excludeUrgent
{
  if (!_eventEmitter) {
    return;
  }
  const auto &emitter = static_cast<const RNVirtualListEventEmitter &>(*_eventEmitter);
  RNVirtualListEventEmitter::OnBindSlots event{};
  event.synchronous = synchronous;
  event.slotIndices.reserve(_plan.bindRequests.size());
  event.itemIndices.reserve(_plan.bindRequests.size());
  for (const auto &req : _plan.bindRequests) {
    if (onlyUrgent && !req.urgent) {
      continue;
    }
    if (excludeUrgent && req.urgent) {
      continue;
    }
    event.slotIndices.push_back(req.slotIndex);
    event.itemIndices.push_back(req.itemIndex);
  }
  if (event.slotIndices.empty()) {
    return;
  }
  if (synchronous) {
    emitter.experimental_flushSync([&emitter, event = std::move(event)]() {
      emitter.dispatchEvent(
          "bindSlots",
          [event](jsi::Runtime &runtime) {
            auto payload = jsi::Object(runtime);
            auto slotIndices = jsi::Array(runtime, event.slotIndices.size());
            auto itemIndices = jsi::Array(runtime, event.itemIndices.size());
            for (size_t i = 0; i < event.slotIndices.size(); ++i) {
              slotIndices.setValueAtIndex(runtime, i, event.slotIndices[i]);
              itemIndices.setValueAtIndex(runtime, i, event.itemIndices[i]);
            }
            payload.setProperty(runtime, "slotIndices", slotIndices);
            payload.setProperty(runtime, "itemIndices", itemIndices);
            payload.setProperty(runtime, "synchronous", true);
            return payload;
          },
          RawEvent::Category::Discrete);
    });
  } else {
    emitter.onBindSlots(std::move(event));
  }
}

- (void)emitScrollEvent
{
  if (!_eventEmitter) {
    return;
  }
  static_cast<const RNVirtualListEventEmitter &>(*_eventEmitter)
      .onScroll({
          .contentOffset = {.x = 0.0, .y = _plan.estimatedScrollOffset},
          .contentSize = {.width = self.bounds.size.width, .height = _plan.estimatedContentHeight},
          .layoutMeasurement = {.width = self.bounds.size.width, .height = self.bounds.size.height},
      });
}

+ (ComponentDescriptorProvider)componentDescriptorProvider
{
  return concreteComponentDescriptorProvider<RNVirtualListComponentDescriptor>();
}

@end

Class<RCTComponentViewProtocol> RNVirtualListCls(void)
{
  return RCTVirtualListComponentView.class;
}
