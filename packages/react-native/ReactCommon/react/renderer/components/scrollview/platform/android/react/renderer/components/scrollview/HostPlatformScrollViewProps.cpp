/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "HostPlatformScrollViewProps.h"

#include <typeinfo>

#include <react/renderer/components/scrollview/conversions.h>
#include <react/renderer/components/view/DynamicPropsSink.h>
#include <react/renderer/core/BinaryPropsWriter.h>
#include <react/renderer/core/graphicsConversions.h>
#include <react/renderer/debug/debugStringConvertibleUtils.h>

#include <react/renderer/core/propsConversions.h>

namespace facebook::react {

HostPlatformScrollViewProps::HostPlatformScrollViewProps(
    const PropsParserContext& context,
    const HostPlatformScrollViewProps& sourceProps,
    const RawProps& rawProps)
    : BaseScrollViewProps(context, sourceProps, rawProps),
      sendMomentumEvents(convertRawProp(
          context,
          rawProps,
          "sendMomentumEvents",
          sourceProps.sendMomentumEvents,
          false)),
      nestedScrollEnabled(convertRawProp(
          context,
          rawProps,
          "nestedScrollEnabled",
          sourceProps.nestedScrollEnabled,
          false)),
      fadingEdgeLength(convertRawProp(
          context,
          rawProps,
          "fadingEdgeLength",
          sourceProps.fadingEdgeLength,
          nullptr)),
      overScrollMode(convertRawProp(
          context,
          rawProps,
          "overScrollMode",
          sourceProps.overScrollMode,
          "auto")),
      endFillColor(convertRawProp(
          context,
          rawProps,
          "endFillColor",
          sourceProps.endFillColor,
          clearColor())),
      scrollsChildToFocus(convertRawProp(
          context,
          rawProps,
          "scrollsChildToFocus",
          sourceProps.scrollsChildToFocus,
          true)) {}

void HostPlatformScrollViewProps::setProp(
    const PropsParserContext& context,
    RawPropsPropNameHash hash,
    const char* propName,
    const RawValue& value) {
  // All Props structs setProp methods must always, unconditionally,
  // call all super::setProp methods, since multiple structs may
  // reuse the same values.
  BaseScrollViewProps::setProp(context, hash, propName, value);

  static auto defaults = HostPlatformScrollViewProps{};

  switch (hash) {
    RAW_SET_PROP_SWITCH_CASE_BASIC(sendMomentumEvents);
    RAW_SET_PROP_SWITCH_CASE_BASIC(nestedScrollEnabled);
    RAW_SET_PROP_SWITCH_CASE_BASIC(fadingEdgeLength);
    RAW_SET_PROP_SWITCH_CASE_BASIC(overScrollMode);
    RAW_SET_PROP_SWITCH_CASE_BASIC(endFillColor);
    RAW_SET_PROP_SWITCH_CASE_BASIC(scrollsChildToFocus);
  }
}

#pragma mark - DebugStringConvertible

#if RN_DEBUG_STRING_CONVERTIBLE
SharedDebugStringConvertibleList HostPlatformScrollViewProps::getDebugProps()
    const {
  auto defaultScrollViewProps = HostPlatformScrollViewProps{};

  return BaseScrollViewProps::getDebugProps() +
      SharedDebugStringConvertibleList{
          debugStringConvertibleItem(
              "sendMomentumEvents",
              sendMomentumEvents,
              defaultScrollViewProps.sendMomentumEvents),
          debugStringConvertibleItem(
              "nestedScrollEnabled",
              nestedScrollEnabled,
              defaultScrollViewProps.nestedScrollEnabled),
          debugStringConvertibleItem(
              "overScrollMode",
              overScrollMode,
              defaultScrollViewProps.overScrollMode),
          debugStringConvertibleItem(
              "endFillColor",
              endFillColor,
              defaultScrollViewProps.endFillColor),
          debugStringConvertibleItem(
              "scrollsChildToFocus",
              scrollsChildToFocus,
              defaultScrollViewProps.scrollsChildToFocus)};
}
#endif

static constexpr const BinaryStructDescriptor& binaryStructDescriptor(
    std::type_identity<ScrollViewMaintainVisibleContentPosition>) {
  return maintainVisibleContentPositionLayout;
}

template <typename Sink>
static void writeFields(
    Sink& sink,
    const ScrollViewMaintainVisibleContentPosition& value) {
  sink.set(
      MaintainVisibleContentPositionField::MinIndexForVisible,
      value.minIndexForVisible);
  if (value.autoscrollToTopThreshold.has_value()) {
    sink.set(
        MaintainVisibleContentPositionField::AutoscrollToTopThreshold,
        *value.autoscrollToTopThreshold);
  }
}

ComponentName HostPlatformScrollViewProps::getDiffPropsImplementationTarget()
    const {
  return "ScrollView";
}

static const HostPlatformScrollViewProps* scrollViewPropsOrDefaults(
    const Props* props) {
  static const auto defaultProps = HostPlatformScrollViewProps();
  return props == nullptr
      ? &defaultProps
      : static_cast<const HostPlatformScrollViewProps*>(props);
}

folly::dynamic HostPlatformScrollViewProps::getDiffProps(
    const Props* prevProps) const {
  const auto* oldProps = scrollViewPropsOrDefaults(prevProps);
  folly::dynamic result = ViewProps::getDiffProps(oldProps);
  DynamicPropsSink sink{result};
  diffProps(sink, *oldProps);
  return result;
}

bool HostPlatformScrollViewProps::getBinaryDiffProps(
    BinaryPropsWriter& writer,
    const Props* prevProps) const {
  const auto* oldProps = scrollViewPropsOrDefaults(prevProps);
  ViewProps::writeViewBinaryDiffProps(writer, oldProps);
  diffProps(writer, *oldProps);
  // A subclass that does not write its own records sends its props as a map.
  return typeid(*this) == typeid(HostPlatformScrollViewProps);
}

template <typename Sink>
void HostPlatformScrollViewProps::diffProps(
    Sink& sink,
    const HostPlatformScrollViewProps& oldProps) const {
  if (alwaysBounceHorizontal != oldProps.alwaysBounceHorizontal) {
    sink.set(ScrollViewPropId::AlwaysBounceHorizontal, alwaysBounceHorizontal);
  }

  if (alwaysBounceVertical != oldProps.alwaysBounceVertical) {
    sink.set(ScrollViewPropId::AlwaysBounceVertical, alwaysBounceVertical);
  }

  if (bounces != oldProps.bounces) {
    sink.set(ScrollViewPropId::Bounces, bounces);
  }

  if (bouncesZoom != oldProps.bouncesZoom) {
    sink.set(ScrollViewPropId::BouncesZoom, bouncesZoom);
  }

  if (canCancelContentTouches != oldProps.canCancelContentTouches) {
    sink.set(
        ScrollViewPropId::CanCancelContentTouches, canCancelContentTouches);
  }

  if (centerContent != oldProps.centerContent) {
    sink.set(ScrollViewPropId::CenterContent, centerContent);
  }

  if (automaticallyAdjustContentInsets !=
      oldProps.automaticallyAdjustContentInsets) {
    sink.set(
        ScrollViewPropId::AutomaticallyAdjustContentInsets,
        automaticallyAdjustContentInsets);
  }

  if (automaticallyAdjustsScrollIndicatorInsets !=
      oldProps.automaticallyAdjustsScrollIndicatorInsets) {
    sink.set(
        ScrollViewPropId::AutomaticallyAdjustsScrollIndicatorInsets,
        automaticallyAdjustsScrollIndicatorInsets);
  }

  if (automaticallyAdjustKeyboardInsets !=
      oldProps.automaticallyAdjustKeyboardInsets) {
    sink.set(
        ScrollViewPropId::AutomaticallyAdjustKeyboardInsets,
        automaticallyAdjustKeyboardInsets);
  }

  if (decelerationRate != oldProps.decelerationRate) {
    sink.set(ScrollViewPropId::DecelerationRate, decelerationRate);
  }

  if (endDraggingSensitivityMultiplier !=
      oldProps.endDraggingSensitivityMultiplier) {
    sink.set(
        ScrollViewPropId::EndDraggingSensitivityMultiplier,
        endDraggingSensitivityMultiplier);
  }

  if (directionalLockEnabled != oldProps.directionalLockEnabled) {
    sink.set(ScrollViewPropId::DirectionalLockEnabled, directionalLockEnabled);
  }

  if (indicatorStyle != oldProps.indicatorStyle) {
    sink.setEnum(ScrollViewPropId::IndicatorStyle, indicatorStyle);
  }

  if (keyboardDismissMode != oldProps.keyboardDismissMode) {
    sink.setEnum(ScrollViewPropId::KeyboardDismissMode, keyboardDismissMode);
  }

  if (maintainVisibleContentPosition !=
      oldProps.maintainVisibleContentPosition) {
    sink.set(
        ScrollViewPropId::MaintainVisibleContentPosition,
        maintainVisibleContentPosition);
  }

  if (maximumZoomScale != oldProps.maximumZoomScale) {
    sink.set(ScrollViewPropId::MaximumZoomScale, maximumZoomScale);
  }

  if (minimumZoomScale != oldProps.minimumZoomScale) {
    sink.set(ScrollViewPropId::MinimumZoomScale, minimumZoomScale);
  }

  if (scrollEnabled != oldProps.scrollEnabled) {
    sink.set(ScrollViewPropId::ScrollEnabled, scrollEnabled);
  }

  if (pagingEnabled != oldProps.pagingEnabled) {
    sink.set(ScrollViewPropId::PagingEnabled, pagingEnabled);
  }

  if (pinchGestureEnabled != oldProps.pinchGestureEnabled) {
    sink.set(ScrollViewPropId::PinchGestureEnabled, pinchGestureEnabled);
  }

  if (scrollsToTop != oldProps.scrollsToTop) {
    sink.set(ScrollViewPropId::ScrollsToTop, scrollsToTop);
  }

  if (showsHorizontalScrollIndicator !=
      oldProps.showsHorizontalScrollIndicator) {
    sink.set(
        ScrollViewPropId::ShowsHorizontalScrollIndicator,
        showsHorizontalScrollIndicator);
  }

  if (showsVerticalScrollIndicator != oldProps.showsVerticalScrollIndicator) {
    sink.set(
        ScrollViewPropId::ShowsVerticalScrollIndicator,
        showsVerticalScrollIndicator);
  }

  if (persistentScrollbar != oldProps.persistentScrollbar) {
    sink.set(ScrollViewPropId::PersistentScrollbar, persistentScrollbar);
  }

  if (horizontal != oldProps.horizontal) {
    sink.set(ScrollViewPropId::Horizontal, horizontal);
  }

  if (scrollEventThrottle != oldProps.scrollEventThrottle) {
    sink.set(ScrollViewPropId::ScrollEventThrottle, scrollEventThrottle);
  }

  if (zoomScale != oldProps.zoomScale) {
    sink.set(ScrollViewPropId::ZoomScale, zoomScale);
  }

  if (contentInset != oldProps.contentInset) {
    sink.set(ScrollViewPropId::ContentInset, contentInset);
  }

  if (contentOffset != oldProps.contentOffset) {
    sink.set(ScrollViewPropId::ContentOffset, contentOffset);
  }

  if (scrollIndicatorInsets != oldProps.scrollIndicatorInsets) {
    sink.set(ScrollViewPropId::ScrollIndicatorInsets, scrollIndicatorInsets);
  }

  if (snapToInterval != oldProps.snapToInterval) {
    sink.set(ScrollViewPropId::SnapToInterval, snapToInterval);
  }

  if (snapToAlignment != oldProps.snapToAlignment) {
    sink.setEnum(ScrollViewPropId::SnapToAlignment, snapToAlignment);
  }

  if (disableIntervalMomentum != oldProps.disableIntervalMomentum) {
    sink.set(
        ScrollViewPropId::DisableIntervalMomentum, disableIntervalMomentum);
  }

  if (snapToOffsets != oldProps.snapToOffsets) {
    sink.set(ScrollViewPropId::SnapToOffsets, snapToOffsets);
  }

  if (snapToStart != oldProps.snapToStart) {
    sink.set(ScrollViewPropId::SnapToStart, snapToStart);
  }

  if (snapToEnd != oldProps.snapToEnd) {
    sink.set(ScrollViewPropId::SnapToEnd, snapToEnd);
  }

  if (contentInsetAdjustmentBehavior !=
      oldProps.contentInsetAdjustmentBehavior) {
    sink.setEnum(
        ScrollViewPropId::ContentInsetAdjustmentBehavior,
        contentInsetAdjustmentBehavior);
  }

  if (scrollToOverflowEnabled != oldProps.scrollToOverflowEnabled) {
    sink.set(
        ScrollViewPropId::ScrollToOverflowEnabled, scrollToOverflowEnabled);
  }

  if (isInvertedVirtualizedList != oldProps.isInvertedVirtualizedList) {
    sink.set(
        ScrollViewPropId::IsInvertedVirtualizedList, isInvertedVirtualizedList);
  }

  if (sendMomentumEvents != oldProps.sendMomentumEvents) {
    sink.set(ScrollViewPropId::SendMomentumEvents, sendMomentumEvents);
  }

  if (nestedScrollEnabled != oldProps.nestedScrollEnabled) {
    sink.set(ScrollViewPropId::NestedScrollEnabled, nestedScrollEnabled);
  }

  if (fadingEdgeLength != oldProps.fadingEdgeLength) {
    sink.set(ScrollViewPropId::FadingEdgeLength, fadingEdgeLength);
  }

  if (overScrollMode != oldProps.overScrollMode) {
    sink.set(ScrollViewPropId::OverScrollMode, overScrollMode);
  }

  if (endFillColor != oldProps.endFillColor) {
    sink.set(ScrollViewPropId::EndFillColor, *endFillColor);
  }

  if (scrollsChildToFocus != oldProps.scrollsChildToFocus) {
    sink.set(ScrollViewPropId::ScrollsChildToFocus, scrollsChildToFocus);
  }
}

} // namespace facebook::react
