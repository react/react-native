/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "ViewShadowNode.h"
#include <react/renderer/components/view/HostPlatformViewTraitsInitializer.h>
#include <react/renderer/components/view/primitives.h>

namespace facebook::react {

// NOLINTNEXTLINE(facebook-hte-CArray,modernize-avoid-c-arrays)
const char ViewComponentName[] = "View";

ViewShadowNode::ViewShadowNode(
    const ShadowNodeFragment& fragment,
    const ShadowNodeFamily::Shared& family,
    ShadowNodeTraits traits)
    : ConcreteViewShadowNode(fragment, family, traits) {
  updateViewTraits(getConcreteProps(), traits_);
}

ViewShadowNode::ViewShadowNode(
    const ShadowNode& sourceShadowNode,
    const ShadowNodeFragment& fragment)
    : ConcreteViewShadowNode(sourceShadowNode, fragment) {
  if (fragment.props) {
    updateViewTraits(getConcreteProps(), traits_);
  }
}

void updateViewTraits(
    const ViewProps& viewProps,
    ShadowNodeTraits& traits) noexcept {
  auto hasBorder = [&]() {
    for (auto edge : yoga::ordinals<yoga::Edge>()) {
      if (viewProps.yogaStyle.border(edge).isDefined()) {
        return true;
      }
    }
    return viewProps.borderBlockWidth.isDefined() ||
        viewProps.borderBlockStartWidth.isDefined() ||
        viewProps.borderBlockEndWidth.isDefined() ||
        viewProps.borderInlineWidth.isDefined() ||
        viewProps.borderInlineStartWidth.isDefined() ||
        viewProps.borderInlineEndWidth.isDefined();
  };

  bool formsStackingContext = !viewProps.collapsable ||
      viewProps.pointerEvents == PointerEventsMode::BoxOnly ||
      viewProps.pointerEvents == PointerEventsMode::None ||
      !viewProps.nativeId.empty() || viewProps.accessible ||
      viewProps.opacity != 1.0 || viewProps.transform != Transform{} ||
      (viewProps.zIndex.has_value() &&
       viewProps.yogaStyle.positionType() != yoga::PositionType::Static) ||
      viewProps.yogaStyle.display() == yoga::Display::None ||
      viewProps.getClipsContentToBounds() || viewProps.events.bits.any() ||
      isColorMeaningful(viewProps.shadowColor) ||
      viewProps.accessibilityElementsHidden ||
      viewProps.accessibilityViewIsModal ||
      viewProps.accessibilityLiveRegion != AccessibilityLiveRegion::None ||
      viewProps.importantForAccessibility != ImportantForAccessibility::Auto ||
      viewProps.removeClippedSubviews || viewProps.cursor != Cursor::Auto ||
      viewProps.onSafeAreaInsetsChange || !viewProps.filter.empty() ||
      viewProps.mixBlendMode != BlendMode::Normal ||
      viewProps.isolation == Isolation::Isolate ||
      HostPlatformViewTraitsInitializer::formsStackingContext(viewProps) ||
      !viewProps.accessibilityOrder.empty() ||
      !viewProps.accessibilityLabel.empty() ||
      (!viewProps.accessibilityRole.empty() &&
       viewProps.accessibilityRole != "none") ||
      viewProps.role.value_or(Role::None) != Role::None ||
      (viewProps.accessibilityState.has_value() &&
       viewProps.accessibilityState->isMeaningful()) ||
      !viewProps.accessibilityActions.empty() ||
      viewProps.onAccessibilityEscape || viewProps.onAccessibilityMagicTap ||
      viewProps.accessibilityShowsLargeContentViewer ||
      viewProps.accessibilityIgnoresInvertColors;

  bool formsView = formsStackingContext ||
      isColorMeaningful(viewProps.backgroundColor) || hasBorder() ||
      !viewProps.testId.empty() || !viewProps.boxShadow.empty() ||
      !viewProps.backgroundImage.empty() ||
      HostPlatformViewTraitsInitializer::formsView(viewProps) ||
      viewProps.outlineWidth > 0;

  if (formsView) {
    traits.set(ShadowNodeTraits::Trait::FormsView);
  } else {
    traits.unset(ShadowNodeTraits::Trait::FormsView);
  }

  if (formsStackingContext) {
    traits.set(ShadowNodeTraits::Trait::FormsStackingContext);
  } else {
    traits.unset(ShadowNodeTraits::Trait::FormsStackingContext);
  }

  if (!viewProps.collapsableChildren) {
    traits.set(ShadowNodeTraits::Trait::ChildrenFormStackingContext);
  } else {
    traits.unset(ShadowNodeTraits::Trait::ChildrenFormStackingContext);
  }
}

} // namespace facebook::react
