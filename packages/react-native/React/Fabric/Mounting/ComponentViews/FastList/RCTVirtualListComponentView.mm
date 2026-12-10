/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTVirtualListComponentView.h"

#import <QuartzCore/QuartzCore.h>
#import <React/RCTAssert.h>
#import <React/RCTConstants.h>
#import <React/RCTScrollEvent.h>
#import <React/RCTSurfaceTouchHandler+Internal.h>
#import <React/RCTUtils.h>
#import <jsi/jsi.h>
#import <react/featureflags/ReactNativeFeatureFlags.h>
#import <react/renderer/components/FBReactNativeSpec/ComponentDescriptors.h>
#import <react/renderer/components/FBReactNativeSpec/EventEmitters.h>
#import <react/renderer/components/FBReactNativeSpec/Props.h>
#import <react/renderer/components/FBReactNativeSpec/RCTComponentViewHelpers.h>
#import <react/renderer/components/scrollview/ScrollEvent.h>

#import <algorithm>
#import <cmath>
#import <unordered_map>
#import <vector>

#import "RCTFabricComponentsPlugins.h"
#import "RCTVirtualListSlotComponentView.h"

using namespace facebook;
using namespace facebook::react;

static NSString *const kVirtualListOnScrollEvent = @"onScroll";
static NSString *const kVirtualListOnScrollEndEvent = @"onScrollEnded";

static const NSInteger kInvalidIndex = -1;
static const NSInteger kInvalidType = -1;
static const NSInteger kDefaultPoolSize = 44;
static const CGFloat kInvalidHeight = -1.0;
static const CGFloat kMinEstimatePt = 44.0;
static const CGFloat kMaxEstimatePt = 900.0;
static const NSInteger kPrefetchAhead = 18;
static const NSInteger kPrefetchAheadFast = 28;
static const NSInteger kKeepBehind = 6;
static const NSInteger kKeepBehindFast = 5;
static const CGFloat kFastFlingVelocityPtS = 1.2; // UIScrollView velocity is pt/ms (~1200 pt/s)
static const CGFloat kBlurFlingVelocityPtS = 2.8; // ~2800 pt/s
static const NSInteger kPrefetchBatchSize = 2;
static const NSInteger kMaxPendingAsyncBinds = 2;
static const CGFloat kOffscreenVirtualY = -100000.0;
static const NSTimeInterval kJsScrollMinIntervalSec = 0.032;

static void
RCTVirtualListSendScrollEventForNativeAnimations(UIScrollView *scrollView, NSInteger tag, NSString *eventName)
{
  if (ReactNativeFeatureFlags::cxxNativeAnimatedEnabled()) {
    return;
  }
  static uint16_t coalescingKey = 0;
  RCTScrollEvent *scrollEvent = [[RCTScrollEvent alloc] initWithEventName:eventName
                                                                 reactTag:@(tag)
                                                  scrollViewContentOffset:scrollView.contentOffset
                                                   scrollViewContentInset:scrollView.contentInset
                                                    scrollViewContentSize:scrollView.contentSize
                                                          scrollViewFrame:scrollView.frame
                                                      scrollViewZoomScale:scrollView.zoomScale
                                                                 userData:nil
                                                            coalescingKey:coalescingKey];
  NSDictionary *userInfo = @{@"event" : scrollEvent};
  [[NSNotificationCenter defaultCenter] postNotificationName:RCTNotifyEventDispatcherObserversOfEvent_DEPRECATED
                                                      object:nil
                                                    userInfo:userInfo];
}

@interface RCTVirtualListScrollView : UIScrollView
@end

@implementation RCTVirtualListScrollView

- (BOOL)touchesShouldCancelInContentView:(__unused UIView *)view
{
  return self.isScrollEnabled;
}

@end

@interface RCTVirtualListComponentView () <UIScrollViewDelegate, RCTRNVirtualListViewProtocol>
@end

@implementation RCTVirtualListComponentView {
  NSInteger _itemCount;
  NSInteger _poolSize;
  CGFloat _contentPaddingTop;
  CGFloat _contentPaddingBottom;
  BOOL _hasHeader;
  BOOL _hasFooter;
  BOOL _hasJsScrollListener;
  NSTimeInterval _scrollEventThrottleSec;

  // Per-item measured heights in points (-1 = unmeasured yet; 0 is a valid measured height).
  std::vector<CGFloat> _measuredHeights;
  double _measuredSum;
  NSInteger _measuredCount;
  NSInteger _measuredPositiveCount;
  CGFloat _estimatedItemHeight;

  // Slot pool tracking.
  NSMutableArray<id> *_slots; // RCTVirtualListSlotComponentView or NSNull
  std::vector<NSInteger> _slotBoundItem;
  std::vector<NSInteger> _slotMountedItem;
  std::vector<BOOL> _slotPendingBind;
  std::vector<NSInteger> _slotLastType;
  std::vector<int> _itemTypes;
  std::unordered_map<NSInteger, NSInteger> _itemToSlot;
  __weak RCTVirtualListSlotComponentView *_headerSlot;
  __weak RCTVirtualListSlotComponentView *_footerSlot;
  CGFloat _headerHeight;
  CGFloat _footerHeight;

  // Anchor-based viewport position (invariant to height changes above the viewport).
  NSInteger _anchorIndex;
  CGFloat _anchorTop;
  CGFloat _lastClampedOffsetY;
  NSInteger _lastScrollDir; // +1 down, -1 up
  NSInteger _lastVisibleFirst;
  NSInteger _lastVisibleLast;
  NSInteger _lastNotifiedVisibleFirst;
  NSInteger _lastNotifiedVisibleLast;
  BOOL _initializedTopOffset;

  // Re-entrancy & throttling state.
  BOOL _isAdjustingContentOffset;
  BOOL _isInSyncBind;
  NSTimeInterval _lastJsScrollEventTime;
  CGPoint _lastVelocity;
}

- (instancetype)initWithFrame:(CGRect)frame
{
  if (self = [super initWithFrame:frame]) {
    _props = RNVirtualListShadowNode::defaultSharedProps();
    _itemCount = 0;
    _poolSize = kDefaultPoolSize;
    _contentPaddingTop = 0.0;
    _contentPaddingBottom = 0.0;
    _hasHeader = NO;
    _hasFooter = NO;
    _hasJsScrollListener = NO;
    _scrollEventThrottleSec = 0.001;
    _measuredSum = 0.0;
    _measuredCount = 0;
    _measuredPositiveCount = 0;
    _estimatedItemHeight = 200.0;
    _headerHeight = 0.0;
    _footerHeight = 0.0;
    _anchorIndex = 0;
    _anchorTop = 0.0;
    _lastClampedOffsetY = 0.0;
    _lastScrollDir = 1;
    _lastVisibleFirst = 0;
    _lastVisibleLast = -1;
    _lastNotifiedVisibleFirst = -1;
    _lastNotifiedVisibleLast = -1;
    _initializedTopOffset = NO;
    _isAdjustingContentOffset = NO;
    _isInSyncBind = NO;
    _lastJsScrollEventTime = 0.0;
    _lastVelocity = CGPointZero;

    [self _allocateSlotStorage:kDefaultPoolSize];

    _scrollView = [[RCTVirtualListScrollView alloc] initWithFrame:self.bounds];
    _scrollView.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    _scrollView.delegate = self;
    _scrollView.alwaysBounceVertical = YES;
    _scrollView.alwaysBounceHorizontal = NO;
    _scrollView.showsHorizontalScrollIndicator = NO;
    _scrollView.showsVerticalScrollIndicator = YES;
    _scrollView.delaysContentTouches = NO;
    _scrollView.contentInsetAdjustmentBehavior = UIScrollViewContentInsetAdjustmentNever;
    _scrollView.clipsToBounds = YES;
    [self addSubview:_scrollView];
  }
  return self;
}

- (void)dealloc
{
  _scrollView.delegate = nil;
}

- (void)_allocateSlotStorage:(NSInteger)size
{
  NSInteger oldSize = _slots ? (NSInteger)_slots.count : 0;
  NSMutableArray<id> *newSlots = [NSMutableArray arrayWithCapacity:(NSUInteger)size];
  std::vector<NSInteger> newBound((size_t)size, kInvalidIndex);
  std::vector<NSInteger> newMounted((size_t)size, kInvalidIndex);
  std::vector<BOOL> newPending((size_t)size, NO);
  std::vector<NSInteger> newTypes((size_t)size, kInvalidType);

  NSInteger copy = std::min(oldSize, size);
  for (NSInteger i = 0; i < copy; i++) {
    [newSlots addObject:_slots[(NSUInteger)i]];
    newBound[(size_t)i] = _slotBoundItem[(size_t)i];
    newMounted[(size_t)i] = _slotMountedItem[(size_t)i];
    newPending[(size_t)i] = _slotPendingBind[(size_t)i];
    newTypes[(size_t)i] = _slotLastType[(size_t)i];
  }
  for (NSInteger i = copy; i < size; i++) {
    [newSlots addObject:[NSNull null]];
  }

  _slots = newSlots;
  _slotBoundItem = std::move(newBound);
  _slotMountedItem = std::move(newMounted);
  _slotPendingBind = std::move(newPending);
  _slotLastType = std::move(newTypes);
  _poolSize = size;
}

- (NSInteger)_itemTypeAtIndex:(NSInteger)index
{
  if (index < 0 || (size_t)index >= _itemTypes.size()) {
    return kInvalidType;
  }
  return static_cast<NSInteger>(_itemTypes[(size_t)index]);
}

- (nullable RCTVirtualListSlotComponentView *)_slotAtIndex:(NSInteger)index
{
  if (index < 0 || index >= _poolSize) {
    return nil;
  }
  id obj = _slots[(NSUInteger)index];
  return (obj == [NSNull null]) ? nil : (RCTVirtualListSlotComponentView *)obj;
}

- (NSInteger)_slotForItem:(NSInteger)itemIndex
{
  auto it = _itemToSlot.find(itemIndex);
  return (it != _itemToSlot.end()) ? it->second : kInvalidIndex;
}

#pragma mark - RCTComponentViewProtocol

+ (ComponentDescriptorProvider)componentDescriptorProvider
{
  return concreteComponentDescriptorProvider<RNVirtualListComponentDescriptor>();
}

- (void)updateProps:(const Props::Shared &)props oldProps:(const Props::Shared &)oldProps
{
  const auto &oldConcreteProps = static_cast<const RNVirtualListProps &>(*_props);
  const auto &newConcreteProps = static_cast<const RNVirtualListProps &>(*props);

  BOOL needsRelayout = NO;

  if (newConcreteProps.poolSize != oldConcreteProps.poolSize) {
    NSInteger clamped = std::clamp<NSInteger>(newConcreteProps.poolSize, 8, 64);
    if (clamped != _poolSize) {
      [self _allocateSlotStorage:clamped];
    }
  }

  if (newConcreteProps.estimatedItemSize != oldConcreteProps.estimatedItemSize && newConcreteProps.estimatedItemSize > 0 &&
      _measuredCount == 0) {
    _estimatedItemHeight =
        std::clamp<CGFloat>(static_cast<CGFloat>(newConcreteProps.estimatedItemSize), kMinEstimatePt, kMaxEstimatePt);
    needsRelayout = YES;
  }

  if (newConcreteProps.contentPaddingTop != oldConcreteProps.contentPaddingTop) {
    CGFloat nextTop = std::max<CGFloat>(0.0, static_cast<CGFloat>(newConcreteProps.contentPaddingTop));
    if (fabs(nextTop - _contentPaddingTop) > 0.01) {
      CGFloat delta = nextTop - _contentPaddingTop;
      _contentPaddingTop = nextTop;
      if (!_initializedTopOffset || (_anchorIndex == 0 && _lastClampedOffsetY <= 1.0)) {
        _anchorTop += delta;
      }
      needsRelayout = YES;
    }
  }

  if (newConcreteProps.contentPaddingBottom != oldConcreteProps.contentPaddingBottom) {
    CGFloat nextBottom = std::max<CGFloat>(0.0, static_cast<CGFloat>(newConcreteProps.contentPaddingBottom));
    if (fabs(nextBottom - _contentPaddingBottom) > 0.01) {
      _contentPaddingBottom = nextBottom;
      needsRelayout = YES;
    }
  }

  if (newConcreteProps.showsVerticalScrollIndicator != oldConcreteProps.showsVerticalScrollIndicator) {
    _scrollView.showsVerticalScrollIndicator = newConcreteProps.showsVerticalScrollIndicator;
  }

  if (newConcreteProps.scrollEnabled != oldConcreteProps.scrollEnabled) {
    _scrollView.scrollEnabled = newConcreteProps.scrollEnabled;
  }

  if (newConcreteProps.hasHeader != oldConcreteProps.hasHeader) {
    _hasHeader = newConcreteProps.hasHeader;
    if (!_hasHeader) {
      _headerHeight = 0.0;
    }
    needsRelayout = YES;
  }

  if (newConcreteProps.hasFooter != oldConcreteProps.hasFooter) {
    _hasFooter = newConcreteProps.hasFooter;
    if (!_hasFooter) {
      _footerHeight = 0.0;
    }
    needsRelayout = YES;
  }

  _hasJsScrollListener = newConcreteProps.hasJsScrollListener;
  _scrollEventThrottleSec = std::max<double>(0.0, static_cast<double>(newConcreteProps.scrollEventThrottle) / 1000.0);

  if (newConcreteProps.itemTypes != oldConcreteProps.itemTypes) {
    _itemTypes = newConcreteProps.itemTypes;
    for (NSInteger s = 0; s < _poolSize; s++) {
      NSInteger bound = _slotBoundItem[(size_t)s];
      if (bound >= 0 && (size_t)bound < _itemTypes.size()) {
        _slotLastType[(size_t)s] = static_cast<NSInteger>(_itemTypes[(size_t)bound]);
      }
    }
  }

  if (newConcreteProps.itemCount != oldConcreteProps.itemCount) {
    [self _setItemCount:std::max<NSInteger>(0, newConcreteProps.itemCount)];
    needsRelayout = YES;
  }

  [super updateProps:props oldProps:oldProps];

  if (needsRelayout && _scrollView.bounds.size.height > 0.0) {
    [self _updateScrollViewContentSize];
    [self _layoutSlotsAndFillWithAllowSyncBind:NO];
  }
}

- (void)updateLayoutMetrics:(const LayoutMetrics &)layoutMetrics
           oldLayoutMetrics:(const LayoutMetrics &)oldLayoutMetrics
{
  [super updateLayoutMetrics:layoutMetrics oldLayoutMetrics:oldLayoutMetrics];

  CGRect bounds = self.bounds;
  if (!CGRectEqualToRect(_scrollView.frame, bounds)) {
    _scrollView.frame = bounds;
  }

  if (bounds.size.height > 0.0) {
    if (!_initializedTopOffset) {
      _initializedTopOffset = YES;
      _anchorIndex = 0;
      _anchorTop = _contentPaddingTop + _headerHeight;
      _lastClampedOffsetY = 0.0;
    }
    [self _updateScrollViewContentSize];
    [self _layoutSlotsAndFillWithAllowSyncBind:NO];
  }
}

- (void)mountChildComponentView:(UIView<RCTComponentViewProtocol> *)childComponentView index:(NSInteger)index
{
  if ([childComponentView isKindOfClass:[RCTVirtualListSlotComponentView class]]) {
    RCTVirtualListSlotComponentView *slot = (RCTVirtualListSlotComponentView *)childComponentView;
    slot.listView = self;
    [_scrollView addSubview:slot];
    [self _registerSlot:slot];
    if (_scrollView.bounds.size.height > 0.0 && !_isInSyncBind) {
      [self _updateScrollViewContentSize];
      [self _positionVisibleSlotsOnly];
    }
  } else {
    // Non-slot children (e.g., PullToRefreshView, ListEmptyComponent).
    [_scrollView addSubview:childComponentView];
  }
}

- (void)unmountChildComponentView:(UIView<RCTComponentViewProtocol> *)childComponentView index:(NSInteger)index
{
  if ([childComponentView isKindOfClass:[RCTVirtualListSlotComponentView class]]) {
    RCTVirtualListSlotComponentView *slot = (RCTVirtualListSlotComponentView *)childComponentView;
    [self _unregisterSlot:slot];
    slot.listView = nil;
  }
  [childComponentView removeFromSuperview];
}

- (void)prepareForRecycle
{
  [super prepareForRecycle];
  _itemCount = 0;
  _measuredHeights.clear();
  _itemTypes.clear();
  _measuredSum = 0.0;
  _measuredCount = 0;
  _measuredPositiveCount = 0;
  _estimatedItemHeight = 200.0;
  _itemToSlot.clear();
  _headerSlot = nil;
  _footerSlot = nil;
  _headerHeight = 0.0;
  _footerHeight = 0.0;
  _anchorIndex = 0;
  _anchorTop = 0.0;
  _lastClampedOffsetY = 0.0;
  _lastScrollDir = 1;
  _lastVisibleFirst = 0;
  _lastVisibleLast = -1;
  _lastNotifiedVisibleFirst = -1;
  _lastNotifiedVisibleLast = -1;
  _initializedTopOffset = NO;
  _isAdjustingContentOffset = NO;
  _isInSyncBind = NO;
  _lastJsScrollEventTime = 0.0;
  _lastVelocity = CGPointZero;
  [self _allocateSlotStorage:kDefaultPoolSize];
  _isAdjustingContentOffset = YES;
  _scrollView.contentOffset = CGPointZero;
  _scrollView.contentSize = CGSizeZero;
  _isAdjustingContentOffset = NO;
}

#pragma mark - Native Commands

- (void)handleCommand:(const NSString *)commandName args:(const NSArray *)args
{
  RCTRNVirtualListHandleCommand(self, commandName, args);
}

- (void)scrollToOffset:(float)offset animated:(BOOL)animated
{
  CGFloat maxScrollY = std::max<CGFloat>(0.0, _scrollView.contentSize.height - _scrollView.bounds.size.height);
  CGFloat targetY = std::clamp<CGFloat>(static_cast<CGFloat>(offset), 0.0, maxScrollY);
  [_scrollView setContentOffset:CGPointMake(0.0, targetY) animated:animated];
}

- (void)scrollToIndex:(NSInteger)index
         viewPosition:(float)viewPosition
           viewOffset:(float)viewOffset
             animated:(BOOL)animated
{
  if (_itemCount <= 0) {
    return;
  }
  NSInteger targetIdx = std::clamp<NSInteger>(index, 0, _itemCount - 1);
  CGFloat viewportH = _scrollView.bounds.size.height;
  CGFloat itemH = [self _itemHeightAtIndex:targetIdx];
  CGFloat desiredTop = (viewportH - itemH) * static_cast<CGFloat>(viewPosition) + static_cast<CGFloat>(viewOffset) +
      (targetIdx == 0 ? _contentPaddingTop : 0.0);

  if (!animated) {
    _anchorIndex = targetIdx;
    _anchorTop = desiredTop;
    [self _normalizeAnchor];
    [self _clampAnchor];
    [self _updateScrollViewContentSize];
    CGFloat approxY = [self _computeApproxScrollY];
    CGFloat maxScrollY = std::max<CGFloat>(0.0, _scrollView.contentSize.height - viewportH);
    CGFloat clampedY = std::clamp<CGFloat>(approxY, 0.0, maxScrollY);
    _isAdjustingContentOffset = YES;
    _scrollView.contentOffset = CGPointMake(0.0, clampedY);
    _lastClampedOffsetY = clampedY;
    _isAdjustingContentOffset = NO;
    [self _layoutSlotsAndFillWithAllowSyncBind:YES];
    [self _emitScrollEventWithForce:YES];
  } else {
    CGFloat targetOffset = [self _computeApproxOffsetOfIndex:targetIdx] - desiredTop;
    CGFloat maxScrollY = std::max<CGFloat>(0.0, _scrollView.contentSize.height - viewportH);
    CGFloat clampedY = std::clamp<CGFloat>(targetOffset, 0.0, maxScrollY);
    [_scrollView setContentOffset:CGPointMake(0.0, clampedY) animated:YES];
  }
}

- (void)flashScrollIndicators
{
  [_scrollView flashScrollIndicators];
}

#pragma mark - Slot Registration & Callbacks

- (void)_setItemCount:(NSInteger)safeCount
{
  if (safeCount == _itemCount) {
    return;
  }
  std::vector<CGFloat> newHeights((size_t)safeCount, kInvalidHeight);
  NSInteger copyLen = std::min<NSInteger>((NSInteger)_measuredHeights.size(), safeCount);
  for (NSInteger i = 0; i < copyLen; i++) {
    newHeights[(size_t)i] = _measuredHeights[(size_t)i];
  }
  _measuredHeights = std::move(newHeights);
  _itemCount = safeCount;

  double sum = 0.0;
  NSInteger cnt = 0;
  NSInteger posCnt = 0;
  for (NSInteger i = 0; i < safeCount; i++) {
    CGFloat h = _measuredHeights[(size_t)i];
    if (h >= 0.0) {
      cnt++;
      if (h > 0.0) {
        sum += h;
        posCnt++;
      }
    }
  }
  _measuredSum = sum;
  _measuredCount = cnt;
  _measuredPositiveCount = posCnt;
  if (posCnt > 0) {
    _estimatedItemHeight = std::clamp<CGFloat>(static_cast<CGFloat>(sum / posCnt), kMinEstimatePt, kMaxEstimatePt);
  }

  if (_itemCount == 0) {
    _anchorIndex = 0;
    _anchorTop = _contentPaddingTop + _headerHeight;
    _lastClampedOffsetY = 0.0;
  } else if (_anchorIndex >= _itemCount) {
    _anchorIndex = _itemCount - 1;
    _anchorTop = 0.0;
  }

  // Re-sync any slots that were mounted via downwardMutations before RNVirtualList received itemCount.
  for (NSInteger s = 0; s < _poolSize; s++) {
    RCTVirtualListSlotComponentView *slot = [self _slotAtIndex:s];
    if (slot == nil) {
      continue;
    }
    NSInteger itemIdx = slot.itemIndex;
    if (itemIdx >= 0 && itemIdx < _itemCount) {
      _slotMountedItem[(size_t)s] = itemIdx;
      if (_slotBoundItem[(size_t)s] == kInvalidIndex) {
        _slotBoundItem[(size_t)s] = itemIdx;
        _itemToSlot[itemIdx] = s;
      }
      if (slot.measuredSlotHeight >= 0.0) {
        [self _recordMeasuredHeight:slot.measuredSlotHeight forItem:itemIdx];
      }
    }
  }
}

- (void)_registerSlot:(RCTVirtualListSlotComponentView *)slot
{
  NSInteger sIdx = slot.slotIndex;
  if (sIdx == RCTVirtualListSlotHeaderIndex) {
    _headerSlot = slot;
    _headerHeight = std::max<CGFloat>(0.0, slot.measuredSlotHeight);
  } else if (sIdx == RCTVirtualListSlotFooterIndex) {
    _footerSlot = slot;
    _footerHeight = std::max<CGFloat>(0.0, slot.measuredSlotHeight);
  } else if (sIdx >= 0 && sIdx < 64) {
    if (sIdx >= _poolSize) {
      [self _allocateSlotStorage:sIdx + 1];
    }
    _slots[(NSUInteger)sIdx] = slot;
    NSInteger itemIdx = slot.itemIndex;
    if (itemIdx >= 0) {
      _slotMountedItem[(size_t)sIdx] = itemIdx;
      if (_slotBoundItem[(size_t)sIdx] == kInvalidIndex) {
        _slotBoundItem[(size_t)sIdx] = itemIdx;
        _itemToSlot[itemIdx] = sIdx;
      }
      if (itemIdx < _itemCount && slot.measuredSlotHeight >= 0.0) {
        [self _recordMeasuredHeight:slot.measuredSlotHeight forItem:itemIdx];
      }
    }
  }
}

- (void)_unregisterSlot:(RCTVirtualListSlotComponentView *)slot
{
  NSInteger sIdx = slot.slotIndex;
  if (sIdx == RCTVirtualListSlotHeaderIndex) {
    if (_headerSlot == slot) {
      _headerSlot = nil;
    }
  } else if (sIdx == RCTVirtualListSlotFooterIndex) {
    if (_footerSlot == slot) {
      _footerSlot = nil;
    }
  } else if (sIdx >= 0 && sIdx < _poolSize) {
    if (_slots[(NSUInteger)sIdx] == slot) {
      NSInteger bound = _slotBoundItem[(size_t)sIdx];
      auto it = _itemToSlot.find(bound);
      if (bound >= 0 && it != _itemToSlot.end() && it->second == sIdx) {
        _itemToSlot.erase(it);
      }
      _slots[(NSUInteger)sIdx] = [NSNull null];
      _slotBoundItem[(size_t)sIdx] = kInvalidIndex;
      _slotMountedItem[(size_t)sIdx] = kInvalidIndex;
      _slotPendingBind[(size_t)sIdx] = NO;
    }
  }
}

- (void)onSlotBindingUpdated:(RCTVirtualListSlotComponentView *)slot
                   slotIndex:(NSInteger)slotIndex
                   itemIndex:(NSInteger)itemIndex
{
  if (slotIndex == RCTVirtualListSlotHeaderIndex) {
    _headerSlot = slot;
    _headerHeight = std::max<CGFloat>(0.0, slot.measuredSlotHeight);
  } else if (slotIndex == RCTVirtualListSlotFooterIndex) {
    _footerSlot = slot;
    _footerHeight = std::max<CGFloat>(0.0, slot.measuredSlotHeight);
  } else if (slotIndex >= 0 && slotIndex < _poolSize) {
    _slots[(NSUInteger)slotIndex] = slot;
    _slotMountedItem[(size_t)slotIndex] = itemIndex;
    if (itemIndex >= 0 && itemIndex < _itemCount) {
      if (_slotBoundItem[(size_t)slotIndex] == itemIndex) {
        _slotPendingBind[(size_t)slotIndex] = NO;
      } else if (_slotBoundItem[(size_t)slotIndex] == kInvalidIndex) {
        _slotBoundItem[(size_t)slotIndex] = itemIndex;
        _slotPendingBind[(size_t)slotIndex] = NO;
        _itemToSlot[itemIndex] = slotIndex;
      }
    } else {
      _slotPendingBind[(size_t)slotIndex] = NO;
    }

    if (_scrollView.bounds.size.height > 0.0) {
      if (itemIndex >= _lastVisibleFirst && itemIndex <= _lastVisibleLast) {
        [self _positionVisibleSlotsOnly];
      }
      if (!_isInSyncBind) {
        [self _maybePrefetchAsync];
      }
    }
  }
}

- (void)onSlotMeasured:(RCTVirtualListSlotComponentView *)slot
             slotIndex:(NSInteger)slotIndex
             itemIndex:(NSInteger)itemIndex
                height:(CGFloat)newHeight
{
  BOOL heightChanged = NO;
  BOOL affectsVisible = NO;
  if (slotIndex == RCTVirtualListSlotHeaderIndex) {
    CGFloat delta = newHeight - _headerHeight;
    _headerHeight = newHeight;
    if (_anchorIndex == 0 && _lastClampedOffsetY <= 1.0 && fabs(delta) > 0.01) {
      _anchorTop = _contentPaddingTop + _headerHeight;
    }
    heightChanged = fabs(delta) > 0.01;
    affectsVisible = YES;
  } else if (slotIndex == RCTVirtualListSlotFooterIndex) {
    heightChanged = fabs(newHeight - _footerHeight) > 0.01;
    _footerHeight = newHeight;
    affectsVisible = YES;
  } else if (slotIndex >= 0 && slotIndex < _poolSize && itemIndex >= 0 && itemIndex < _itemCount && newHeight >= 0.0) {
    CGFloat oldH = [self _itemHeightAtIndex:itemIndex];
    BOOL changed = [self _recordMeasuredHeight:newHeight forItem:itemIndex];
    if (changed) {
      if (_lastScrollDir < 0 && itemIndex == _anchorIndex && _anchorTop < 0.0) {
        _anchorTop -= (newHeight - oldH);
        [self _normalizeAnchor];
        [self _clampAnchor];
      }
    }
    heightChanged = changed;
    affectsVisible =
        (itemIndex >= _lastVisibleFirst && itemIndex <= _lastVisibleLast) || _lastVisibleLast < _anchorIndex;
  }

  if (_scrollView.bounds.size.height > 0.0) {
    [self _updateScrollViewContentSize];
    if (affectsVisible) {
      auto [visFirst, visLast] = [self _computeVisibleRange];
      if (visFirst < _lastVisibleFirst || visLast > _lastVisibleLast) {
        [self _layoutSlotsAndFillWithAllowSyncBind:YES];
      } else if (heightChanged) {
        [self _layoutSlotsAndFillWithAllowSyncBind:NO];
      } else {
        [self _positionVisibleSlotsOnly];
      }
    }
  }
}

- (BOOL)_recordMeasuredHeight:(CGFloat)heightPt forItem:(NSInteger)itemIndex
{
  if (itemIndex < 0 || itemIndex >= _itemCount || heightPt < 0.0) {
    return NO;
  }
  CGFloat prev = _measuredHeights[(size_t)itemIndex];
  if (prev >= 0.0 && fabs(prev - heightPt) < 0.25) {
    return NO;
  }
  if (prev < 0.0) {
    _measuredCount++;
    if (heightPt > 0.0) {
      _measuredSum += heightPt;
      _measuredPositiveCount++;
    }
  } else {
    if (prev > 0.0) {
      _measuredSum -= prev;
      _measuredPositiveCount--;
    }
    if (heightPt > 0.0) {
      _measuredSum += heightPt;
      _measuredPositiveCount++;
    }
  }
  _measuredHeights[(size_t)itemIndex] = heightPt;
  if (_measuredPositiveCount > 0) {
    _estimatedItemHeight =
        std::clamp<CGFloat>(static_cast<CGFloat>(_measuredSum / _measuredPositiveCount), kMinEstimatePt, kMaxEstimatePt);
  }
  return YES;
}

- (CGFloat)_itemHeightAtIndex:(NSInteger)index
{
  if (index < 0 || index >= _itemCount) {
    return _estimatedItemHeight;
  }
  CGFloat h = _measuredHeights[(size_t)index];
  return (h >= 0.0) ? h : _estimatedItemHeight;
}

#pragma mark - Anchor Layout & Virtualization

- (void)_normalizeAnchor
{
  if (_itemCount <= 0) {
    _anchorIndex = 0;
    _anchorTop = _contentPaddingTop + _headerHeight;
    return;
  }
  while (_anchorIndex < _itemCount - 1) {
    CGFloat h = [self _itemHeightAtIndex:_anchorIndex];
    if (_anchorTop + h <= 0.0) {
      _anchorTop += h;
      _anchorIndex++;
    } else {
      break;
    }
  }
  while (_anchorIndex > 0 && _anchorTop > 0.0) {
    _anchorIndex--;
    _anchorTop -= [self _itemHeightAtIndex:_anchorIndex];
  }
}

- (void)_clampAnchor
{
  CGFloat viewportH = _scrollView.bounds.size.height;
  if (_itemCount <= 0 || viewportH <= 0.0) {
    return;
  }

  CGFloat topOrigin = _contentPaddingTop + _headerHeight;
  if (_anchorIndex == 0 && _anchorTop > topOrigin) {
    _anchorTop = topOrigin;
    return;
  }

  CGFloat y = _anchorTop;
  NSInteger idx = _anchorIndex;
  while (idx < _itemCount && y < viewportH) {
    y += [self _itemHeightAtIndex:idx];
    idx++;
  }
  if (idx == _itemCount) {
    CGFloat totalBottom = y + _footerHeight + _contentPaddingBottom;
    if (totalBottom < viewportH) {
      CGFloat shiftDown = viewportH - totalBottom;
      _anchorTop += shiftDown;
      [self _normalizeAnchor];
      if (_anchorIndex == 0 && _anchorTop > topOrigin) {
        _anchorTop = topOrigin;
      }
    }
  }
}

- (BOOL)_isAtBottom
{
  CGFloat viewportH = _scrollView.bounds.size.height;
  if (_itemCount <= 0 || viewportH <= 0.0) {
    return YES;
  }
  CGFloat y = _anchorTop;
  NSInteger idx = _anchorIndex;
  while (idx < _itemCount && y < viewportH) {
    y += [self _itemHeightAtIndex:idx];
    idx++;
  }
  if (idx < _itemCount) {
    return NO;
  }
  return (y + _footerHeight + _contentPaddingBottom) <= viewportH + 0.5;
}

- (std::pair<NSInteger, NSInteger>)_computeVisibleRange
{
  CGFloat viewportH = _scrollView.bounds.size.height;
  CGFloat y = _anchorTop;
  NSInteger idx = _anchorIndex;
  NSInteger first = idx;
  while (idx < _itemCount - 1 && y + [self _itemHeightAtIndex:idx] < viewportH) {
    y += [self _itemHeightAtIndex:idx];
    idx++;
  }
  return {
      std::clamp<NSInteger>(first, 0, _itemCount - 1),
      std::clamp<NSInteger>(idx, 0, _itemCount - 1),
  };
}

- (void)_layoutSlotsAndFillWithAllowSyncBind:(BOOL)allowSyncBind
{
  CGFloat viewportH = _scrollView.bounds.size.height;
  if (_itemCount <= 0 || viewportH <= 0.0) {
    [self _hideAllItemSlots];
    return;
  }

  auto [visFirst, visLast] = [self _computeVisibleRange];
  _lastVisibleFirst = visFirst;
  _lastVisibleLast = visLast;

  std::vector<std::pair<NSInteger, NSInteger>> missingSlots;
  for (NSInteger idx = visFirst; idx <= visLast; idx++) {
    NSInteger existingSlot = [self _slotForItem:idx];
    BOOL isMounted =
        (existingSlot >= 0 && existingSlot < _poolSize && _slotBoundItem[(size_t)existingSlot] == idx &&
         _slotMountedItem[(size_t)existingSlot] == idx);
    if (!isMounted) {
      NSInteger targetSlot = kInvalidIndex;
      if (existingSlot >= 0 && existingSlot < _poolSize && _slotBoundItem[(size_t)existingSlot] == idx) {
        targetSlot = existingSlot;
      } else {
        targetSlot = [self _allocateSlotForItem:idx visFirst:visFirst visLast:visLast];
      }
      if (targetSlot >= 0) {
        missingSlots.emplace_back(targetSlot, idx);
      }
    }
  }

  if (!missingSlots.empty()) {
    BOOL shouldSync = allowSyncBind && !_isInSyncBind && self.window != nil;
    if (shouldSync) {
      size_t maxSyncPerPass =
          (fabs(_lastVelocity.y) > kBlurFlingVelocityPtS) ? 2 : missingSlots.size();
      std::vector<std::pair<NSInteger, NSInteger>> syncBatch(
          missingSlots.begin(), missingSlots.begin() + std::min(missingSlots.size(), maxSyncPerPass));
      for (const auto &pair : syncBatch) {
        if (pair.first >= 0 && pair.first < _poolSize) {
          _slotPendingBind[(size_t)pair.first] = YES;
        }
      }
      _isInSyncBind = YES;
      [self _dispatchBindSlots:syncBatch visibleFirst:visFirst visibleLast:visLast synchronous:YES];
      _isInSyncBind = NO;

      if (missingSlots.size() > maxSyncPerPass) {
        std::vector<std::pair<NSInteger, NSInteger>> asyncOverflow(
            missingSlots.begin() + maxSyncPerPass, missingSlots.end());
        for (const auto &pair : asyncOverflow) {
          if (pair.first >= 0 && pair.first < _poolSize) {
            _slotPendingBind[(size_t)pair.first] = YES;
          }
        }
        [self _dispatchBindSlots:asyncOverflow visibleFirst:visFirst visibleLast:visLast synchronous:NO];
      }
    } else {
      for (const auto &pair : missingSlots) {
        if (pair.first >= 0 && pair.first < _poolSize) {
          _slotPendingBind[(size_t)pair.first] = YES;
        }
      }
      [self _dispatchBindSlots:missingSlots visibleFirst:visFirst visibleLast:visLast synchronous:NO];
    }
  }

  [self _positionVisibleSlotsOnly];
  [self _maybePrefetchAsync];
  if (_lastVisibleFirst != _lastNotifiedVisibleFirst || _lastVisibleLast != _lastNotifiedVisibleLast) {
    [self _dispatchBindSlots:{} visibleFirst:_lastVisibleFirst visibleLast:_lastVisibleLast synchronous:NO];
  }
}

- (void)_positionVisibleSlotsOnly
{
  CGFloat viewportH = _scrollView.bounds.size.height;
  if (_itemCount <= 0 || viewportH <= 0.0) {
    [self _hideAllItemSlots];
    return;
  }

  CGFloat baseY = _lastClampedOffsetY;

  for (NSInteger s = 0; s < _poolSize; s++) {
    RCTVirtualListSlotComponentView *slot = [self _slotAtIndex:s];
    if (slot != nil) {
      slot.isSlotVisible = NO;
    }
  }

  // Position header if visible at top.
  RCTVirtualListSlotComponentView *hSlot = _headerSlot;
  if (hSlot != nil) {
    if (_hasHeader && _anchorIndex == 0 && _anchorTop > 0.0) {
      CGFloat headerViewportY = _anchorTop - _headerHeight;
      BOOL vis = (headerViewportY + _headerHeight > 0.0 && headerViewportY < viewportH);
      hSlot.isSlotVisible = vis;
      hSlot.virtualY = vis ? (baseY + headerViewportY) : kOffscreenVirtualY;
    } else {
      hSlot.isSlotVisible = NO;
      hSlot.virtualY = kOffscreenVirtualY;
    }
  }

  CGFloat y = _anchorTop;
  NSInteger idx = _anchorIndex;
  while (idx < _itemCount && y < viewportH) {
    CGFloat itemH = [self _itemHeightAtIndex:idx];
    NSInteger sIdx = [self _slotForItem:idx];
    if (sIdx >= 0 && sIdx < _poolSize && _slotMountedItem[(size_t)sIdx] == idx) {
      RCTVirtualListSlotComponentView *slot = [self _slotAtIndex:sIdx];
      if (slot != nil) {
        slot.virtualY = baseY + y;
        slot.isSlotVisible = YES;
      }
    }
    y += itemH;
    idx++;
  }

  // Position footer if visible after the last item.
  RCTVirtualListSlotComponentView *fSlot = _footerSlot;
  if (fSlot != nil) {
    if (_hasFooter && idx == _itemCount && y < viewportH) {
      fSlot.virtualY = baseY + y;
      fSlot.isSlotVisible = YES;
    } else {
      fSlot.isSlotVisible = NO;
      fSlot.virtualY = kOffscreenVirtualY;
    }
  }

  for (NSInteger s = 0; s < _poolSize; s++) {
    RCTVirtualListSlotComponentView *slot = [self _slotAtIndex:s];
    if (slot != nil && !slot.isSlotVisible) {
      slot.virtualY = kOffscreenVirtualY;
    }
  }
}

- (void)_hideAllItemSlots
{
  for (NSInteger s = 0; s < _poolSize; s++) {
    RCTVirtualListSlotComponentView *slot = [self _slotAtIndex:s];
    if (slot != nil) {
      slot.isSlotVisible = NO;
      slot.virtualY = kOffscreenVirtualY;
    }
  }
}

#pragma mark - Directional Async Prefetch & Slot Pool Eviction

- (NSInteger)_countPendingAsyncBinds
{
  NSInteger count = 0;
  for (NSInteger s = 0; s < _poolSize; s++) {
    if (_slotPendingBind[(size_t)s]) {
      count++;
    }
  }
  return count;
}

- (NSInteger)_countReadyAheadWithVisFirst:(NSInteger)visFirst visLast:(NSInteger)visLast
{
  NSInteger ready = 0;
  if (_lastScrollDir >= 0) {
    NSInteger end = std::min<NSInteger>(_itemCount - 1, visLast + 16);
    for (NSInteger idx = visLast + 1; idx <= end; idx++) {
      NSInteger s = [self _slotForItem:idx];
      if (s >= 0 && s < _poolSize && _slotMountedItem[(size_t)s] == idx) {
        ready++;
      } else {
        break;
      }
    }
  } else {
    NSInteger start = std::max<NSInteger>(0, visFirst - 16);
    for (NSInteger idx = visFirst - 1; idx >= start; idx--) {
      NSInteger s = [self _slotForItem:idx];
      if (s >= 0 && s < _poolSize && _slotMountedItem[(size_t)s] == idx) {
        ready++;
      } else {
        break;
      }
    }
  }
  return ready;
}

- (void)_maybePrefetchAsync
{
  if (_itemCount <= 0 || _isInSyncBind) {
    return;
  }
  auto [visFirst, visLast] = [self _computeVisibleRange];
  NSInteger pendingNow = [self _countPendingAsyncBinds];
  NSInteger readyAhead = [self _countReadyAheadWithVisFirst:visFirst visLast:visLast];
  BOOL isFastFling = fabs(_lastVelocity.y) > kFastFlingVelocityPtS;
  NSInteger maxPending = (readyAhead < 4) ? 6 : ((isFastFling || readyAhead < 8) ? 4 : kMaxPendingAsyncBinds);
  if (pendingNow >= maxPending) {
    return;
  }
  NSInteger desiredBatch = (readyAhead < 5 || isFastFling) ? 2 : kPrefetchBatchSize;
  NSInteger batchLimit = std::min<NSInteger>(desiredBatch, maxPending - pendingNow);
  if (batchLimit <= 0) {
    return;
  }

  std::vector<std::pair<NSInteger, NSInteger>> prefetchBatch;
  prefetchBatch.reserve((size_t)batchLimit);

  NSInteger targetAhead = isFastFling ? kPrefetchAheadFast : kPrefetchAhead;
  NSInteger keepBehind = isFastFling ? kKeepBehindFast : kKeepBehind;
  NSInteger aheadCount =
      std::min<NSInteger>(targetAhead, std::max<NSInteger>(4, _poolSize - (visLast - visFirst + 1) - keepBehind));

  if (_lastScrollDir >= 0) {
    NSInteger end = std::min<NSInteger>(_itemCount - 1, visLast + aheadCount);
    for (NSInteger idx = visLast + 1; idx <= end && (NSInteger)prefetchBatch.size() < batchLimit; idx++) {
      if ([self _slotForItem:idx] == kInvalidIndex) {
        NSInteger slot = [self _allocateSlotForItem:idx visFirst:visFirst visLast:visLast];
        if (slot >= 0) {
          _slotPendingBind[(size_t)slot] = YES;
          prefetchBatch.emplace_back(slot, idx);
        }
      }
    }
    if (prefetchBatch.empty()) {
      NSInteger start = std::max<NSInteger>(0, visFirst - kKeepBehind);
      for (NSInteger idx = visFirst - 1; idx >= start && (NSInteger)prefetchBatch.size() < batchLimit; idx--) {
        if ([self _slotForItem:idx] == kInvalidIndex) {
          NSInteger slot = [self _allocateSlotForItem:idx visFirst:visFirst visLast:visLast];
          if (slot >= 0) {
            _slotPendingBind[(size_t)slot] = YES;
            prefetchBatch.emplace_back(slot, idx);
          }
        }
      }
    }
  } else {
    NSInteger start = std::max<NSInteger>(0, visFirst - aheadCount);
    for (NSInteger idx = visFirst - 1; idx >= start && (NSInteger)prefetchBatch.size() < batchLimit; idx--) {
      if ([self _slotForItem:idx] == kInvalidIndex) {
        NSInteger slot = [self _allocateSlotForItem:idx visFirst:visFirst visLast:visLast];
        if (slot >= 0) {
          _slotPendingBind[(size_t)slot] = YES;
          prefetchBatch.emplace_back(slot, idx);
        }
      }
    }
    if (prefetchBatch.empty()) {
      NSInteger end = std::min<NSInteger>(_itemCount - 1, visLast + kKeepBehind);
      for (NSInteger idx = visLast + 1; idx <= end && (NSInteger)prefetchBatch.size() < batchLimit; idx++) {
        if ([self _slotForItem:idx] == kInvalidIndex) {
          NSInteger slot = [self _allocateSlotForItem:idx visFirst:visFirst visLast:visLast];
          if (slot >= 0) {
            _slotPendingBind[(size_t)slot] = YES;
            prefetchBatch.emplace_back(slot, idx);
          }
        }
      }
    }
  }

  if (!prefetchBatch.empty()) {
    [self _dispatchBindSlots:prefetchBatch visibleFirst:visFirst visibleLast:visLast synchronous:NO];
  }
}

- (NSInteger)_allocateSlotForItem:(NSInteger)itemIndex visFirst:(NSInteger)visFirst visLast:(NSInteger)visLast
{
  NSInteger wantedType = [self _itemTypeAtIndex:itemIndex];
  // 1. Prefer an unused slot.
  for (NSInteger s = 0; s < _poolSize; s++) {
    if (_slotBoundItem[(size_t)s] == kInvalidIndex) {
      [self _bindSlotMapping:s toItem:itemIndex];
      return s;
    }
  }

  // 2. Evict an offscreen slot with strict priority:
  //    (a) Never cannibalize prefetched slots AHEAD of scroll direction when behind slots exist.
  //    (b) Avoid evicting in-flight async binds.
  //    (c) Among behind-direction slots past kKeepBehind, prefer matching structural itemType.
  //    (d) Tie-break by distance from viewport.
  NSInteger bestSlot = kInvalidIndex;
  NSInteger bestScore = NSIntegerMin;
  for (NSInteger s = 0; s < _poolSize; s++) {
    NSInteger bound = _slotBoundItem[(size_t)s];
    if (bound >= visFirst && bound <= visLast) {
      continue;
    }
    NSInteger dist = (bound < visFirst) ? (visFirst - bound) : (bound - visLast);
    BOOL isBehindDir = (_lastScrollDir >= 0 && bound < visFirst) || (_lastScrollDir < 0 && bound > visLast);
    BOOL typeMatch = (wantedType != kInvalidType && _slotLastType[(size_t)s] == wantedType);
    NSInteger score = dist * 2;
    if (isBehindDir) {
      score += 100000;
    }
    if (_slotPendingBind[(size_t)s]) {
      score -= 50000;
    }
    if (typeMatch && isBehindDir && dist > kKeepBehind) {
      score += 10000;
    }
    if (score > bestScore) {
      bestScore = score;
      bestSlot = s;
    }
  }
  if (bestSlot >= 0) {
    [self _bindSlotMapping:bestSlot toItem:itemIndex];
  }
  return bestSlot;
}

- (void)_bindSlotMapping:(NSInteger)slotIndex toItem:(NSInteger)newItemIndex
{
  NSInteger oldItem = _slotBoundItem[(size_t)slotIndex];
  auto it = _itemToSlot.find(oldItem);
  if (oldItem >= 0 && it != _itemToSlot.end() && it->second == slotIndex) {
    _itemToSlot.erase(it);
  }
  _slotBoundItem[(size_t)slotIndex] = newItemIndex;
  _slotPendingBind[(size_t)slotIndex] = NO;
  NSInteger t = [self _itemTypeAtIndex:newItemIndex];
  if (t != kInvalidType) {
    _slotLastType[(size_t)slotIndex] = t;
  }
  _itemToSlot[newItemIndex] = slotIndex;
}

- (void)_dispatchBindSlots:(const std::vector<std::pair<NSInteger, NSInteger>> &)assignments
              visibleFirst:(NSInteger)visibleFirst
               visibleLast:(NSInteger)visibleLast
               synchronous:(BOOL)synchronous
{
  if (!_eventEmitter || (synchronous && assignments.empty())) {
    return;
  }
  _lastNotifiedVisibleFirst = visibleFirst;
  _lastNotifiedVisibleLast = visibleLast;

  auto &emitter = static_cast<const RNVirtualListEventEmitter &>(*_eventEmitter);

  if (synchronous) {
    std::vector<int> slotIndices;
    std::vector<int> itemIndices;
    slotIndices.reserve(assignments.size());
    itemIndices.reserve(assignments.size());
    for (const auto &pair : assignments) {
      slotIndices.push_back(static_cast<int>(pair.first));
      itemIndices.push_back(static_cast<int>(pair.second));
    }
    int visF = static_cast<int>(visibleFirst);
    int visL = static_cast<int>(visibleLast);

    emitter.experimental_flushSync([&emitter,
                                    slotIndices = std::move(slotIndices),
                                    itemIndices = std::move(itemIndices),
                                    visF,
                                    visL]() {
      emitter.dispatchEvent(
          "bindSlots",
          [slotIndices, itemIndices, visF, visL](jsi::Runtime &runtime) {
            auto payload = jsi::Object(runtime);
            auto slotsArr = jsi::Array(runtime, slotIndices.size());
            auto itemsArr = jsi::Array(runtime, itemIndices.size());
            for (size_t i = 0; i < slotIndices.size(); i++) {
              slotsArr.setValueAtIndex(runtime, i, slotIndices[i]);
              itemsArr.setValueAtIndex(runtime, i, itemIndices[i]);
            }
            payload.setProperty(runtime, "slotIndices", std::move(slotsArr));
            payload.setProperty(runtime, "itemIndices", std::move(itemsArr));
            payload.setProperty(runtime, "visibleFirst", visF);
            payload.setProperty(runtime, "visibleLast", visL);
            payload.setProperty(runtime, "synchronous", true);
            return payload;
          },
          RawEvent::Category::Discrete);
    });
  } else {
    RNVirtualListEventEmitter::OnBindSlots event{};
    event.slotIndices.reserve(assignments.size());
    event.itemIndices.reserve(assignments.size());
    for (const auto &pair : assignments) {
      event.slotIndices.push_back(static_cast<int>(pair.first));
      event.itemIndices.push_back(static_cast<int>(pair.second));
    }
    event.visibleFirst = static_cast<int>(visibleFirst);
    event.visibleLast = static_cast<int>(visibleLast);
    event.synchronous = false;
    emitter.onBindSlots(event);
  }
}

#pragma mark - Content Size & Scroll Offset Sync

- (CGFloat)_computeTotalEstimatedContentHeight
{
  NSInteger unmeasured = std::max<NSInteger>(0, _itemCount - _measuredCount);
  double itemsTotal = _measuredSum + static_cast<double>(unmeasured) * static_cast<double>(_estimatedItemHeight);
  return static_cast<CGFloat>(_contentPaddingTop + _headerHeight + itemsTotal + _footerHeight + _contentPaddingBottom);
}

- (CGFloat)_computeApproxOffsetOfIndex:(NSInteger)index
{
  CGFloat sum = _contentPaddingTop + _headerHeight;
  NSInteger clamped = std::clamp<NSInteger>(index, 0, _itemCount);
  for (NSInteger i = 0; i < clamped; i++) {
    sum += [self _itemHeightAtIndex:i];
  }
  return sum;
}

- (CGFloat)_computeApproxScrollY
{
  return std::max<CGFloat>(0.0, [self _computeApproxOffsetOfIndex:_anchorIndex] - _anchorTop);
}

- (void)_updateScrollViewContentSize
{
  CGFloat width = _scrollView.bounds.size.width;
  if (width <= 0.0) {
    return;
  }
  CGFloat totalH = [self _computeTotalEstimatedContentHeight];
  if (fabs(_scrollView.contentSize.height - totalH) > 1.0 || fabs(_scrollView.contentSize.width - width) > 0.5) {
    _isAdjustingContentOffset = YES;
    _scrollView.contentSize = CGSizeMake(width, totalH);
    _isAdjustingContentOffset = NO;
  }
}

- (void)_reconcileScrollViewOffsetIfNeeded:(BOOL)forceWhenIdle
{
  CGFloat viewportH = _scrollView.bounds.size.height;
  if (viewportH <= 0.0 || _itemCount <= 0) {
    return;
  }

  [self _updateScrollViewContentSize];

  CGFloat rawOffsetY = _scrollView.contentOffset.y;
  CGFloat maxScrollY = std::max<CGFloat>(0.0, _scrollView.contentSize.height - viewportH);

  // Never interfere while rubber-band bouncing past top or bottom.
  if (rawOffsetY < -0.5 || rawOffsetY > maxScrollY + 0.5) {
    return;
  }

  CGFloat approxY = std::clamp<CGFloat>([self _computeApproxScrollY], 0.0, maxScrollY);
  CGFloat topOrigin = _contentPaddingTop + _headerHeight;
  BOOL atTrueTop = (_anchorIndex == 0 && _anchorTop >= topOrigin - 0.5);
  BOOL atTrueBottom = [self _isAtBottom];

  BOOL needsSync = NO;
  CGFloat targetY = approxY;

  if (atTrueTop && rawOffsetY > 0.5) {
    targetY = 0.0;
    needsSync = YES;
  } else if (atTrueBottom && rawOffsetY < maxScrollY - 0.5) {
    targetY = maxScrollY;
    needsSync = YES;
  } else if (!atTrueTop && rawOffsetY < viewportH && approxY - rawOffsetY > 40.0) {
    // Approaching top edge with more items still above anchor — shift bounds silently so fling doesn't hit 0 early.
    targetY = approxY;
    needsSync = YES;
  } else if (!atTrueBottom && (maxScrollY - rawOffsetY) < viewportH && rawOffsetY - approxY > 40.0) {
    // Approaching bottom edge with more items still below anchor.
    targetY = approxY;
    needsSync = YES;
  } else if (forceWhenIdle && fabs(approxY - rawOffsetY) > 1.0) {
    targetY = approxY;
    needsSync = YES;
  }

  if (needsSync) {
    _isAdjustingContentOffset = YES;
    // Update bounds.origin.y directly so active UIScrollView deceleration/pan momentum is preserved.
    CGRect b = _scrollView.bounds;
    b.origin.y = targetY;
    _scrollView.bounds = b;
    _lastClampedOffsetY = targetY;
    _isAdjustingContentOffset = NO;
    [self _positionVisibleSlotsOnly];
  }
}

#pragma mark - Touch Cancellation

- (void)_cancelTouchesInSurface
{
  UIView *ancestorView = self.superview;
  while (ancestorView != nil) {
    for (UIGestureRecognizer *gestureRecognizer in ancestorView.gestureRecognizers) {
      if ([gestureRecognizer isKindOfClass:[RCTSurfaceTouchHandler class]]) {
        [(RCTSurfaceTouchHandler *)gestureRecognizer cancelTouchesInView:self];
        return;
      }
    }
    ancestorView = ancestorView.superview;
  }
}

#pragma mark - Scroll Events

- (RNVirtualListEventEmitter::OnScroll)_buildScrollEventMetrics
{
  RNVirtualListEventEmitter::OnScroll metrics{};
  UIEdgeInsets inset = _scrollView.contentInset;
  metrics.contentInset = {
      .bottom = inset.bottom,
      .left = inset.left,
      .right = inset.right,
      .top = inset.top,
  };
  CGPoint offset = _scrollView.contentOffset;
  metrics.contentOffset = {
      .x = offset.x,
      .y = offset.y,
  };
  CGSize contentSize = _scrollView.contentSize;
  metrics.contentSize = {
      .height = contentSize.height,
      .width = contentSize.width,
  };
  CGSize frameSize = _scrollView.bounds.size;
  metrics.layoutMeasurement = {
      .height = frameSize.height,
      .width = frameSize.width,
  };
  metrics.velocity = {
      .x = _lastVelocity.x,
      .y = _lastVelocity.y,
  };
  metrics.zoomScale = _scrollView.zoomScale;
  return metrics;
}

- (void)_emitScrollEventWithForce:(BOOL)force
{
  // Always notify UI-thread NativeAnimated at full 120Hz.
  RCTVirtualListSendScrollEventForNativeAnimations(_scrollView, self.tag, kVirtualListOnScrollEvent);

  if (!_eventEmitter) {
    return;
  }

  BOOL shouldNotifyCxxAnimated = ReactNativeFeatureFlags::cxxNativeAnimatedEnabled();
  if (!_hasJsScrollListener && !shouldNotifyCxxAnimated) {
    return;
  }

  NSTimeInterval now = CACurrentMediaTime();
  NSTimeInterval jsThrottle = std::max<NSTimeInterval>(_scrollEventThrottleSec, kJsScrollMinIntervalSec);
  if (!force && !shouldNotifyCxxAnimated && (now - _lastJsScrollEventTime) < jsThrottle) {
    return;
  }
  _lastJsScrollEventTime = now;

  // Dispatch ScrollEvent (EventPayload with extractValue) so C++ NativeAnimated drives
  // Animated.event({useNativeDriver: true}) on the UI thread at 120Hz with zero JS roundtrips,
  // while dispatchUniqueEvent coalesces events before JS delivery.
  auto scrollEvent = std::make_shared<facebook::react::ScrollEvent>();
  UIEdgeInsets inset = _scrollView.contentInset;
  scrollEvent->contentInset = {inset.top, inset.left, inset.bottom, inset.right};
  CGPoint offset = _scrollView.contentOffset;
  scrollEvent->contentOffset = {offset.x, offset.y};
  CGSize contentSize = _scrollView.contentSize;
  scrollEvent->contentSize = {contentSize.width, contentSize.height};
  CGSize frameSize = _scrollView.bounds.size;
  scrollEvent->containerSize = {frameSize.width, frameSize.height};
  scrollEvent->zoomScale = _scrollView.zoomScale;
  scrollEvent->timestamp = static_cast<Float>(now);
  _eventEmitter->dispatchUniqueEvent("scroll", std::move(scrollEvent));
}

#pragma mark - UIScrollViewDelegate

- (void)scrollViewDidScroll:(UIScrollView *)scrollView
{
  if (_isAdjustingContentOffset || _itemCount <= 0) {
    return;
  }

  CGFloat viewportH = scrollView.bounds.size.height;
  if (viewportH <= 0.0) {
    return;
  }

  CGFloat maxScrollY = std::max<CGFloat>(0.0, scrollView.contentSize.height - viewportH);
  CGFloat rawOffsetY = scrollView.contentOffset.y;
  CGFloat clampedOffsetY = std::clamp<CGFloat>(rawOffsetY, 0.0, maxScrollY);
  CGFloat dy = clampedOffsetY - _lastClampedOffsetY;
  _lastClampedOffsetY = clampedOffsetY;

  if (fabs(dy) > 0.001) {
    _lastScrollDir = (dy > 0.0) ? 1 : -1;
    _anchorTop -= dy;
    [self _normalizeAnchor];
    [self _clampAnchor];
    [self _layoutSlotsAndFillWithAllowSyncBind:YES];
    [self _reconcileScrollViewOffsetIfNeeded:NO];
  }

  [self _emitScrollEventWithForce:NO];
}

- (void)scrollViewWillBeginDragging:(UIScrollView *)scrollView
{
  [self _cancelTouchesInSurface];

  if (_eventEmitter) {
    auto m = [self _buildScrollEventMetrics];
    RNVirtualListEventEmitter::OnScrollBeginDrag ev{
        .contentInset = {m.contentInset.bottom, m.contentInset.left, m.contentInset.right, m.contentInset.top},
        .contentOffset = {m.contentOffset.x, m.contentOffset.y},
        .contentSize = {m.contentSize.height, m.contentSize.width},
        .layoutMeasurement = {m.layoutMeasurement.height, m.layoutMeasurement.width},
        .velocity = {m.velocity.x, m.velocity.y},
        .zoomScale = m.zoomScale,
    };
    static_cast<const RNVirtualListEventEmitter &>(*_eventEmitter).onScrollBeginDrag(ev);
  }
}

- (void)scrollViewWillEndDragging:(UIScrollView *)scrollView
                     withVelocity:(CGPoint)velocity
              targetContentOffset:(inout CGPoint *)targetContentOffset
{
  _lastVelocity = velocity;
  if (fabs(velocity.y) > 0.1) {
    _lastScrollDir = (velocity.y > 0.0) ? 1 : -1;
    [self _maybePrefetchAsync];
  }

  if (_eventEmitter) {
    auto m = [self _buildScrollEventMetrics];
    RNVirtualListEventEmitter::OnScrollEndDrag ev{
        .contentInset = {m.contentInset.bottom, m.contentInset.left, m.contentInset.right, m.contentInset.top},
        .contentOffset = {m.contentOffset.x, m.contentOffset.y},
        .contentSize = {m.contentSize.height, m.contentSize.width},
        .layoutMeasurement = {m.layoutMeasurement.height, m.layoutMeasurement.width},
        .velocity = {velocity.x, velocity.y},
        .zoomScale = m.zoomScale,
    };
    static_cast<const RNVirtualListEventEmitter &>(*_eventEmitter).onScrollEndDrag(ev);
  }
}

- (void)scrollViewDidEndDragging:(UIScrollView *)scrollView willDecelerate:(BOOL)decelerate
{
  if (!decelerate) {
    _lastVelocity = CGPointZero;
    [self _reconcileScrollViewOffsetIfNeeded:YES];
    RCTVirtualListSendScrollEventForNativeAnimations(_scrollView, self.tag, kVirtualListOnScrollEndEvent);
  }
}

- (void)scrollViewWillBeginDecelerating:(UIScrollView *)scrollView
{
  if (_eventEmitter) {
    auto m = [self _buildScrollEventMetrics];
    RNVirtualListEventEmitter::OnMomentumScrollBegin ev{
        .contentInset = {m.contentInset.bottom, m.contentInset.left, m.contentInset.right, m.contentInset.top},
        .contentOffset = {m.contentOffset.x, m.contentOffset.y},
        .contentSize = {m.contentSize.height, m.contentSize.width},
        .layoutMeasurement = {m.layoutMeasurement.height, m.layoutMeasurement.width},
        .velocity = {m.velocity.x, m.velocity.y},
        .zoomScale = m.zoomScale,
    };
    static_cast<const RNVirtualListEventEmitter &>(*_eventEmitter).onMomentumScrollBegin(ev);
  }
}

- (void)scrollViewDidEndDecelerating:(UIScrollView *)scrollView
{
  _lastVelocity = CGPointZero;
  [self _reconcileScrollViewOffsetIfNeeded:YES];
  RCTVirtualListSendScrollEventForNativeAnimations(_scrollView, self.tag, kVirtualListOnScrollEndEvent);

  if (_eventEmitter) {
    auto m = [self _buildScrollEventMetrics];
    RNVirtualListEventEmitter::OnMomentumScrollEnd ev{
        .contentInset = {m.contentInset.bottom, m.contentInset.left, m.contentInset.right, m.contentInset.top},
        .contentOffset = {m.contentOffset.x, m.contentOffset.y},
        .contentSize = {m.contentSize.height, m.contentSize.width},
        .layoutMeasurement = {m.layoutMeasurement.height, m.layoutMeasurement.width},
        .velocity = {0.0, 0.0},
        .zoomScale = m.zoomScale,
    };
    static_cast<const RNVirtualListEventEmitter &>(*_eventEmitter).onMomentumScrollEnd(ev);
  }
}

- (void)scrollViewDidEndScrollingAnimation:(UIScrollView *)scrollView
{
  _lastVelocity = CGPointZero;
  [self _reconcileScrollViewOffsetIfNeeded:YES];
  RCTVirtualListSendScrollEventForNativeAnimations(_scrollView, self.tag, kVirtualListOnScrollEndEvent);
  [self _emitScrollEventWithForce:YES];
}

@end

Class<RCTComponentViewProtocol> RCTVirtualListCls(void)
{
  return RCTVirtualListComponentView.class;
}
