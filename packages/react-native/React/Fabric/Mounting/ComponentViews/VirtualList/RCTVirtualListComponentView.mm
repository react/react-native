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
namespace jsi = facebook::jsi;

static constexpr CGFloat kBlurFlingVelocityPtPerSec = 2500.0;
static constexpr size_t kMaxBlurSyncBinds = 2;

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
  BOOL _horizontal;
  CGFloat _lastContentOffset;
  CFTimeInterval _lastScrollTimestamp;
  CGFloat _currentVelocityPtPerSec;
  CGFloat _lastStateContentOffset;
  CFTimeInterval _lastStateUpdateTime;
  BOOL _suppressScrollEvent;
  BOOL _inLayoutPass;
  CGFloat _endReachedThreshold;
  CGFloat _startReachedThreshold;
  NSInteger _lastEndReachedItemCount;
  BOOL _startReachedArmed;
  NSInteger _lastFirstVisibleIndex;
  NSInteger _lastLastVisibleIndex;
}

- (instancetype)initWithFrame:(CGRect)frame
{
  if (self = [super initWithFrame:frame]) {
    static const auto defaultProps = std::make_shared<const RNVirtualListProps>();
    _props = defaultProps;

    _slotViews = [NSMutableDictionary new];
    _horizontal = NO;
    _lastContentOffset = 0.0;
    _lastScrollTimestamp = 0.0;
    _currentVelocityPtPerSec = 0.0;
    _lastStateContentOffset = NAN;
    _lastStateUpdateTime = 0.0;
    _endReachedThreshold = 0.5;
    _startReachedThreshold = 0.5;
    _lastEndReachedItemCount = -1;
    _startReachedArmed = NO;
    _lastFirstVisibleIndex = -1;
    _lastLastVisibleIndex = -1;

    _scrollView = [[UIScrollView alloc] initWithFrame:self.bounds];
    _scrollView.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    _scrollView.contentInsetAdjustmentBehavior = UIScrollViewContentInsetAdjustmentNever;
    _scrollView.delegate = self;
    _scrollView.showsVerticalScrollIndicator = YES;
    _scrollView.showsHorizontalScrollIndicator = YES;
    _scrollView.alwaysBounceVertical = YES;
    _scrollView.alwaysBounceHorizontal = NO;
    [self addSubview:_scrollView];

    _engine.setSlotCount(defaultProps->slotCount);
    _engine.setEstimatedItemHeight(defaultProps->estimatedItemHeight);
    _engine.setPrefetchDistance(defaultProps->prefetchDistance);
  }
  return self;
}

- (CGFloat)viewportSize
{
  return _horizontal ? self.bounds.size.width : self.bounds.size.height;
}

- (CGFloat)currentScrollOffset
{
  return _horizontal ? _scrollView.contentOffset.x : _scrollView.contentOffset.y;
}

- (void)updateLayoutMetrics:(const LayoutMetrics &)layoutMetrics
           oldLayoutMetrics:(const LayoutMetrics &)oldLayoutMetrics
{
  [super updateLayoutMetrics:layoutMetrics oldLayoutMetrics:oldLayoutMetrics];
  if (!CGRectEqualToRect(_scrollView.frame, self.bounds)) {
    _scrollView.frame = self.bounds;
  }
  const CGFloat vp = [self viewportSize];
  if (vp > 0.0 && fabs(vp - _engine.getViewportHeight()) >= 0.5) {
    _engine.setViewportHeight(vp);
    [self layoutSlotsAllowSyncBind:NO];
  }
}

- (void)layoutSubviews
{
  [super layoutSubviews];
  if (!CGRectEqualToRect(_scrollView.frame, self.bounds)) {
    _scrollView.frame = self.bounds;
  }
  const CGFloat vp = [self viewportSize];
  if (vp > 0.0 && fabs(vp - _engine.getViewportHeight()) >= 0.5) {
    _engine.setViewportHeight(vp);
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
        if (slot.measuredItemSize >= 0.0) {
          _engine.recordMeasuredHeight(static_cast<int32_t>(slot.boundItemIndex), slot.measuredItemSize);
        }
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
  BOOL resyncMountedSlots = NO;
  const int32_t prevItemCount = _engine.getItemCount();

  // Apply slotCount and itemTypes before itemKeys/itemCount so pre-mounted
  // child slots (inserted before parent updateProps on iOS Fabric) have full
  // capacity and type info when adopted.
  if (oldViewProps.slotCount != newViewProps.slotCount) {
    _engine.setSlotCount(newViewProps.slotCount);
    needsLayout = YES;
    resyncMountedSlots = YES;
  }
  if (oldViewProps.itemTypes != newViewProps.itemTypes) {
    _engine.setItemTypes(newViewProps.itemTypes);
  }
  if (oldViewProps.itemKeys != newViewProps.itemKeys) {
    _engine.setItemKeys(newViewProps.itemKeys);
    if (static_cast<NSInteger>(_engine.getItemCount()) != _lastEndReachedItemCount) {
      _lastEndReachedItemCount = -1;
    }
    needsLayout = YES;
    if (prevItemCount == 0 && _engine.getItemCount() > 0) {
      resyncMountedSlots = YES;
    }
  }
  if (oldViewProps.itemCount != newViewProps.itemCount) {
    if (newViewProps.itemKeys.empty()) {
      _engine.setItemCount(newViewProps.itemCount);
    }
    if (newViewProps.itemCount != _lastEndReachedItemCount) {
      _lastEndReachedItemCount = -1;
    }
    needsLayout = YES;
    if (prevItemCount == 0 && _engine.getItemCount() > 0) {
      resyncMountedSlots = YES;
    }
  }
  if (oldViewProps.stickyHeaderIndices != newViewProps.stickyHeaderIndices) {
    _engine.setStickyHeaderIndices(newViewProps.stickyHeaderIndices);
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
  if (oldViewProps.horizontal != newViewProps.horizontal) {
    _horizontal = newViewProps.horizontal ? YES : NO;
    _scrollView.alwaysBounceVertical = !_horizontal;
    _scrollView.alwaysBounceHorizontal = _horizontal;
    const CGFloat vp = [self viewportSize];
    if (vp > 0.0) {
      _engine.setViewportHeight(vp);
    }
    needsLayout = YES;
  }
  if (oldViewProps.scrollEnabled != newViewProps.scrollEnabled) {
    _scrollView.scrollEnabled = newViewProps.scrollEnabled;
  }
  if (oldViewProps.showsVerticalScrollIndicator != newViewProps.showsVerticalScrollIndicator) {
    _scrollView.showsVerticalScrollIndicator = newViewProps.showsVerticalScrollIndicator;
  }
  if (oldViewProps.showsHorizontalScrollIndicator != newViewProps.showsHorizontalScrollIndicator) {
    _scrollView.showsHorizontalScrollIndicator = newViewProps.showsHorizontalScrollIndicator;
  }
  if (oldViewProps.endReachedThreshold != newViewProps.endReachedThreshold) {
    _endReachedThreshold = MAX(0.0, newViewProps.endReachedThreshold);
  }
  if (oldViewProps.startReachedThreshold != newViewProps.startReachedThreshold) {
    _startReachedThreshold = MAX(0.0, newViewProps.startReachedThreshold);
  }

  [super updateProps:props oldProps:oldProps];

  if (resyncMountedSlots && _engine.getItemCount() > 0) {
    for (RCTVirtualListSlotComponentView *slot in _slotViews.allValues) {
      if (slot.slotIndex >= 0 && slot.boundItemIndex >= 0) {
        _engine.onSlotBound(static_cast<int32_t>(slot.slotIndex), static_cast<int32_t>(slot.boundItemIndex));
        if (slot.measuredItemSize >= 0.0) {
          _engine.recordMeasuredHeight(static_cast<int32_t>(slot.boundItemIndex), slot.measuredItemSize);
        }
      }
    }
  }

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

- (void)virtualListSlotDidMeasureSize:(UIView *)slotView
                            slotIndex:(NSInteger)slotIndex
                       boundItemIndex:(NSInteger)boundItemIndex
                                 size:(CGFloat)size
{
  if (boundItemIndex < 0 || size < 0.0) {
    return;
  }
  if (_engine.recordMeasuredHeight(static_cast<int32_t>(boundItemIndex), size) && !_inLayoutPass) {
    [self layoutSlotsAllowSyncBind:NO];
  }
}

#pragma mark - UIScrollViewDelegate

- (void)scrollViewWillBeginDragging:(UIScrollView *)scrollView
{
  [self emitScrollLifecycleEvent:@"scrollBeginDrag"];
}

- (void)scrollViewWillEndDragging:(UIScrollView *)scrollView
                     withVelocity:(CGPoint)velocity
              targetContentOffset:(inout CGPoint *)targetContentOffset
{
  // Kick off directional velocity-scaled prefetch immediately on fling release.
  const CGFloat velPtPerSec = (_horizontal ? velocity.x : velocity.y) * 1000.0;
  _currentVelocityPtPerSec = velPtPerSec;
  _engine.setScrollVelocity(velPtPerSec);
  if (fabs(velPtPerSec) > 50.0) {
    [self layoutSlotsAllowSyncBind:NO];
  }
}

- (void)scrollViewDidScroll:(UIScrollView *)scrollView
{
  if (_suppressScrollEvent) {
    return;
  }
  const CGFloat currentPos = [self currentScrollOffset];
  const CGFloat delta = currentPos - _lastContentOffset;
  _lastContentOffset = currentPos;

  const CFTimeInterval now = CACurrentMediaTime();
  if (_lastScrollTimestamp > 0.0) {
    const CFTimeInterval dt = MAX(0.004, now - _lastScrollTimestamp);
    _currentVelocityPtPerSec = delta / dt;
    _engine.setScrollVelocity(_currentVelocityPtPerSec);
  }
  _lastScrollTimestamp = now;

  if (fabs(delta) > 0.0) {
    _engine.scrollBy(delta);
    [self layoutSlotsAllowSyncBind:YES];
    [self emitScrollEvent];
  }
}

- (void)scrollViewDidEndDragging:(UIScrollView *)scrollView willDecelerate:(BOOL)decelerate
{
  [self emitScrollLifecycleEvent:@"scrollEndDrag"];
  if (!decelerate) {
    _currentVelocityPtPerSec = 0.0;
    _lastScrollTimestamp = 0.0;
    _engine.setScrollVelocity(0.0);
    [self layoutSlotsAllowSyncBind:NO];
    [self updateShadowScrollOffsetForce:YES];
  }
}

- (void)scrollViewWillBeginDecelerating:(UIScrollView *)scrollView
{
  [self emitScrollLifecycleEvent:@"momentumScrollBegin"];
}

- (void)scrollViewDidEndDecelerating:(UIScrollView *)scrollView
{
  _currentVelocityPtPerSec = 0.0;
  _lastScrollTimestamp = 0.0;
  _engine.setScrollVelocity(0.0);
  [self layoutSlotsAllowSyncBind:NO];
  [self updateShadowScrollOffsetForce:YES];
  [self emitScrollLifecycleEvent:@"momentumScrollEnd"];
}

#pragma mark - Commands

- (void)handleCommand:(const NSString *)commandName args:(const NSArray *)args
{
  RCTRNVirtualListHandleCommand(self, commandName, args);
}

- (void)scrollToIndex:(NSInteger)index
         viewPosition:(double)viewPosition
           viewOffset:(double)viewOffset
             animated:(BOOL)animated
{
  _currentVelocityPtPerSec = 0.0;
  _engine.setScrollVelocity(0.0);
  _engine.scrollToIndex(static_cast<int32_t>(index), viewPosition, viewOffset);
  [self layoutSlotsAllowSyncBind:!animated];
  [self syncScrollViewContentOffsetAnimated:animated];
  [self updateShadowScrollOffsetForce:YES];
  [self emitScrollEvent];
}

- (void)scrollToOffset:(double)offset animated:(BOOL)animated
{
  _currentVelocityPtPerSec = 0.0;
  _engine.setScrollVelocity(0.0);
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
  const CGFloat offset = [self currentScrollOffset];
  if (!isnan(_lastStateContentOffset) && fabs(offset - _lastStateContentOffset) < 0.5) {
    return;
  }
  const CFTimeInterval now = CACurrentMediaTime();
  if (!force && now - _lastStateUpdateTime < 0.1) {
    return;
  }
  _lastStateContentOffset = offset;
  _lastStateUpdateTime = now;
  const facebook::react::Point nextOffset{
      _horizontal ? static_cast<Float>(offset) : 0.0f,
      _horizontal ? 0.0f : static_cast<Float>(offset),
  };
  _state->updateState([nextOffset](const RNVirtualListShadowNode::ConcreteState::Data &oldData) {
    auto next = oldData;
    next.contentOffset = nextOffset;
    return std::make_shared<const RNVirtualListShadowNode::ConcreteState::Data>(next);
  });
}

- (void)syncScrollViewContentOffsetAnimated:(BOOL)animated
{
  const CGFloat target = MAX(0.0, _plan.estimatedScrollOffset);
  _suppressScrollEvent = YES;
  _lastContentOffset = target;
  const CGPoint targetPoint = _horizontal ? CGPointMake(target, 0.0) : CGPointMake(0.0, target);
  [_scrollView setContentOffset:targetPoint animated:animated];
  _suppressScrollEvent = NO;
}

- (void)layoutSlotsAllowSyncBind:(BOOL)allowSyncBind
{
  const CGFloat vp = [self viewportSize];
  if (_inLayoutPass || vp <= 0.0 || _engine.getItemCount() == 0) {
    return;
  }
  _inLayoutPass = YES;

  // Adopt existing laid-out sizes for recycled slots whose new item matched
  // the previous item's exact dimensions (so Fabric omitted updateLayoutMetrics).
  for (RCTVirtualListSlotComponentView *slot in _slotViews.allValues) {
    if (slot.boundItemIndex >= 0 && slot.measuredItemSize < 0.0) {
      const CGFloat adopted = [slot adoptCurrentLayoutSizeIfUnmeasured];
      if (adopted >= 0.0) {
        _engine.recordMeasuredHeight(static_cast<int32_t>(slot.boundItemIndex), adopted);
      }
    }
  }

  _engine.computeLayout(_plan);

  const CGFloat contentSizeMain = MAX(vp, _plan.estimatedContentHeight);
  const CGSize desiredContentSize = _horizontal ? CGSizeMake(contentSizeMain, self.bounds.size.height)
                                                : CGSizeMake(self.bounds.size.width, contentSizeMain);
  if (fabs(_scrollView.contentSize.height - desiredContentSize.height) >= 1.0 ||
      fabs(_scrollView.contentSize.width - desiredContentSize.width) >= 1.0) {
    _suppressScrollEvent = YES;
    _scrollView.contentSize = desiredContentSize;
    _suppressScrollEvent = NO;
  }

  const BOOL isActivelyScrolling = _scrollView.isDragging || _scrollView.isDecelerating;
  const CGFloat viewportOrigin = [self currentScrollOffset];
  for (const auto &placement : _plan.placements) {
    RCTVirtualListSlotComponentView *slot = _slotViews[@(placement.slotIndex)];
    if (!slot) {
      continue;
    }
    const CGFloat targetPos = viewportOrigin + placement.y;
    if (placement.visible) {
      const CGSize size = slot.bounds.size;
      // Position via `center` rather than `frame` so inverted slots (which carry
      // a scaleY(-1)/scaleX(-1) layer transform) remain valid in UIKit.
      const CGPoint nextCenter = _horizontal ? CGPointMake(targetPos + size.width * 0.5, size.height * 0.5)
                                             : CGPointMake(size.width * 0.5, targetPos + size.height * 0.5);
      if (!CGPointEqualToPoint(slot.center, nextCenter)) {
        slot.center = nextCenter;
      }
      if (slot.hidden) {
        slot.hidden = NO;
      }
      slot.layer.zPosition = placement.sticky ? 10.0 : 0.0;
    } else {
      if (!slot.hidden) {
        slot.hidden = YES;
      }
      slot.layer.zPosition = 0.0;
    }
    if (!isActivelyScrolling) {
      const CGFloat stateOffset = (!placement.visible || placement.y <= -50000.0) ? -10000.0 : targetPos;
      if (_horizontal) {
        [slot updateShadowStateOffsetX:stateOffset offsetY:0.0];
      } else {
        [slot updateShadowStateOffsetX:0.0 offsetY:stateOffset];
      }
    }
  }

  if (!_plan.bindRequests.empty()) {
    const BOOL canSync = _plan.hasUrgentBinds && allowSyncBind && self.window != nil;
    if (canSync) {
      const size_t maxSync =
          (fabs(_currentVelocityPtPerSec) > kBlurFlingVelocityPtPerSec) ? kMaxBlurSyncBinds : _plan.bindRequests.size();
      [self emitBindSlotsEventSynchronous:YES maxUrgent:maxSync skipFirstUrgent:0];
      [self emitBindSlotsEventSynchronous:NO maxUrgent:0 skipFirstUrgent:maxSync];
    } else {
      [self emitBindSlotsEventSynchronous:NO maxUrgent:0 skipFirstUrgent:0];
    }
  }

  if (_plan.firstVisibleIndex != _lastFirstVisibleIndex || _plan.lastVisibleIndex != _lastLastVisibleIndex) {
    _lastFirstVisibleIndex = _plan.firstVisibleIndex;
    _lastLastVisibleIndex = _plan.lastVisibleIndex;
    if (_eventEmitter) {
      static_cast<const RNVirtualListEventEmitter &>(*_eventEmitter)
          .onVisibleRangeChange({
              .firstVisibleIndex = _plan.firstVisibleIndex,
              .lastVisibleIndex = _plan.lastVisibleIndex,
          });
    }
  }

  const int32_t itemCount = _engine.getItemCount();
  const double distanceFromEnd = MAX(0.0, _plan.estimatedContentHeight - (_plan.estimatedScrollOffset + vp));
  if (itemCount > 0 && distanceFromEnd <= vp * _endReachedThreshold && _lastEndReachedItemCount != itemCount) {
    _lastEndReachedItemCount = itemCount;
    if (_eventEmitter) {
      static_cast<const RNVirtualListEventEmitter &>(*_eventEmitter).onEndReached({.distanceFromEnd = distanceFromEnd});
    }
  }

  const double distanceFromStart = MAX(0.0, _plan.estimatedScrollOffset);
  if (distanceFromStart > vp * _startReachedThreshold) {
    _startReachedArmed = YES;
  } else if (_startReachedArmed && itemCount > 0) {
    _startReachedArmed = NO;
    if (_eventEmitter) {
      static_cast<const RNVirtualListEventEmitter &>(*_eventEmitter)
          .onStartReached({.distanceFromStart = distanceFromStart});
    }
  }

  _inLayoutPass = NO;
}

- (void)emitBindSlotsEventSynchronous:(BOOL)synchronous
                            maxUrgent:(size_t)maxUrgent
                      skipFirstUrgent:(size_t)skipFirstUrgent
{
  if (!_eventEmitter) {
    return;
  }
  const auto &emitter = static_cast<const RNVirtualListEventEmitter &>(*_eventEmitter);
  RNVirtualListEventEmitter::OnBindSlots event{};
  event.synchronous = synchronous;
  event.slotIndices.reserve(_plan.bindRequests.size());
  event.itemIndices.reserve(_plan.bindRequests.size());

  size_t urgentSeen = 0;
  for (const auto &req : _plan.bindRequests) {
    if (synchronous) {
      if (!req.urgent || urgentSeen >= maxUrgent) {
        continue;
      }
      urgentSeen++;
    } else if (skipFirstUrgent > 0 && req.urgent && urgentSeen < skipFirstUrgent) {
      urgentSeen++;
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

- (RNVirtualListEventEmitter::OnScroll)buildScrollPayload
{
  const double scrollX = _horizontal ? _plan.estimatedScrollOffset : 0.0;
  const double scrollY = _horizontal ? 0.0 : _plan.estimatedScrollOffset;
  const double contentW = _horizontal ? _plan.estimatedContentHeight : self.bounds.size.width;
  const double contentH = _horizontal ? self.bounds.size.height : _plan.estimatedContentHeight;
  return {
      .contentOffset = {.x = scrollX, .y = scrollY},
      .contentSize = {.width = contentW, .height = contentH},
      .layoutMeasurement = {.width = self.bounds.size.width, .height = self.bounds.size.height},
  };
}

- (void)emitScrollEvent
{
  if (!_eventEmitter) {
    return;
  }
  static_cast<const RNVirtualListEventEmitter &>(*_eventEmitter).onScroll([self buildScrollPayload]);
}

- (void)emitScrollLifecycleEvent:(NSString *)eventName
{
  if (!_eventEmitter) {
    return;
  }
  const auto &emitter = static_cast<const RNVirtualListEventEmitter &>(*_eventEmitter);
  const auto payload = [self buildScrollPayload];
  if ([eventName isEqualToString:@"scrollBeginDrag"]) {
    emitter.onScrollBeginDrag({
        .contentOffset = {payload.contentOffset.x, payload.contentOffset.y},
        .contentSize = {payload.contentSize.width, payload.contentSize.height},
        .layoutMeasurement = {payload.layoutMeasurement.width, payload.layoutMeasurement.height},
    });
  } else if ([eventName isEqualToString:@"scrollEndDrag"]) {
    emitter.onScrollEndDrag({
        .contentOffset = {payload.contentOffset.x, payload.contentOffset.y},
        .contentSize = {payload.contentSize.width, payload.contentSize.height},
        .layoutMeasurement = {payload.layoutMeasurement.width, payload.layoutMeasurement.height},
    });
  } else if ([eventName isEqualToString:@"momentumScrollBegin"]) {
    emitter.onMomentumScrollBegin({
        .contentOffset = {payload.contentOffset.x, payload.contentOffset.y},
        .contentSize = {payload.contentSize.width, payload.contentSize.height},
        .layoutMeasurement = {payload.layoutMeasurement.width, payload.layoutMeasurement.height},
    });
  } else if ([eventName isEqualToString:@"momentumScrollEnd"]) {
    emitter.onMomentumScrollEnd({
        .contentOffset = {payload.contentOffset.x, payload.contentOffset.y},
        .contentSize = {payload.contentSize.width, payload.contentSize.height},
        .layoutMeasurement = {payload.layoutMeasurement.width, payload.layoutMeasurement.height},
    });
  }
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
