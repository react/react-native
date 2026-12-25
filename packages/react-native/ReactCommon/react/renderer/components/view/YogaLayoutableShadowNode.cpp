/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "YogaLayoutableShadowNode.h"
#include <cxxreact/TraceSection.h>
#include <logger/react_native_log.h>
#include <react/debug/flags.h>
#include <react/debug/react_native_assert.h>
#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/renderer/components/view/LayoutConformanceShadowNode.h>
#include <react/renderer/components/view/ViewProps.h>
#include <react/renderer/components/view/conversions.h>
#include <react/renderer/core/ComponentDescriptor.h>
#include <react/renderer/core/LayoutConstraints.h>
#include <react/renderer/core/LayoutContext.h>
#include <react/renderer/debug/DebugStringConvertibleItem.h>
#include <react/utils/FloatComparison.h>
#include <yoga/Yoga.h>
#include <algorithm>
#include <limits>
#include <memory>

namespace facebook::react {

static int FabricDefaultYogaLog(
    const YGConfigConstRef /*unused*/,
    const YGNodeConstRef /*unused*/,
    YGLogLevel level,
    const char* format,
    va_list args) {
  va_list args_copy;
  va_copy(args_copy, args);

  // Adding 1 to add space for terminating null character.
  int size_s = vsnprintf(nullptr, 0, format, args);
  auto size = static_cast<size_t>(size_s);
  std::vector<char> buffer(size);

  vsnprintf(buffer.data(), size, format, args_copy);
  switch (level) {
    case YGLogLevelError:
      react_native_log_error(buffer.data());
      break;
    case YGLogLevelFatal:
      react_native_log_fatal(buffer.data());
      break;
    case YGLogLevelWarn:
      react_native_log_warn(buffer.data());
      break;
    case YGLogLevelInfo:
    case YGLogLevelDebug:
    case YGLogLevelVerbose:
    default:
      react_native_log_info(buffer.data());
  }

  return size_s;
}

constinit thread_local LayoutContext threadLocalLayoutContext;

YogaLayoutableShadowNode::YogaLayoutableShadowNode(
    const ShadowNodeFragment& fragment,
    const ShadowNodeFamily::Shared& family,
    ShadowNodeTraits traits)
    : LayoutableShadowNode(fragment, family, traits),
      yogaConfig_(FabricDefaultYogaLog),
      yogaNode_(&initializeYogaConfig(yogaConfig_)) {
  YGNodeSetContext(&yogaNode_, this);

  if (getTraits().check(ShadowNodeTraits::Trait::MeasurableYogaNode)) {
    react_native_assert(
        getTraits().check(ShadowNodeTraits::Trait::LeafYogaNode));

    YGNodeSetMeasureFunc(&yogaNode_, yogaNodeMeasureCallbackConnector);
  }

  if (getTraits().check(ShadowNodeTraits::Trait::BaselineYogaNode)) {
    YGNodeSetBaselineFunc(
        &yogaNode_,
        YogaLayoutableShadowNode::yogaNodeBaselineCallbackConnector);
  }

  updateYogaProps();
  updateYogaChildren();

  ensureConsistency();
}

YogaLayoutableShadowNode::YogaLayoutableShadowNode(
    const ShadowNode& sourceShadowNode,
    const ShadowNodeFragment& fragment)
    : LayoutableShadowNode(sourceShadowNode, fragment),
      yogaConfig_(FabricDefaultYogaLog),
      yogaNode_(
          static_cast<const YogaLayoutableShadowNode&>(sourceShadowNode)
              .yogaNode_) {
  // Note, cloned `yoga::Node` instance (copied using copy-constructor)
  // inherits dirty flag, measure function, and other properties being set
  // originally in the `YogaLayoutableShadowNode` constructor above.
  react_native_assert(
      YGNodeIsDirty(
          &static_cast<const YogaLayoutableShadowNode&>(sourceShadowNode)
               .yogaNode_) == YGNodeIsDirty(&yogaNode_) &&
      "Yoga node must inherit dirty flag.");
  if (!getTraits().check(ShadowNodeTraits::Trait::LeafYogaNode) &&
      !fragment.children) {
    // Children unchanged: copy the filtered list directly from the source,
    // skipping per-child dynamic_pointer_cast. When fragment.children is set,
    // updateYogaChildren() below rebuilds the vector from the new children
    // list — populating it here would be immediately discarded.
    yogaLayoutableChildren_ =
        static_cast<const YogaLayoutableShadowNode&>(sourceShadowNode)
            .yogaLayoutableChildren_;
  }

  YGConfigConstRef previousConfig =
      &static_cast<const YogaLayoutableShadowNode&>(sourceShadowNode)
           .yogaConfig_;

  // An unowned source can be appended and laid out again after this clone is
  // committed (React does this when it shows a hidden subtree again), so it
  // must not keep owning the children it now shares with this clone.
  auto& sourceYogaNode =
      static_cast<const YogaLayoutableShadowNode&>(sourceShadowNode).yogaNode_;
  if (YGNodeGetOwner(&sourceYogaNode) == nullptr) {
    updateYogaChildrenOwnersIfNeeded(sourceYogaNode);
  }

  YGNodeSetContext(&yogaNode_, this);
  yogaNode_.setOwner(nullptr);
  YGNodeSetConfig(
      &yogaNode_, &initializeYogaConfig(yogaConfig_, previousConfig));
  updateYogaChildrenOwnersIfNeeded(yogaNode_);

  // We do not need to reconfigure this subtree before the next layout pass if
  // the previous node with the same props and children has already been
  // configured.
  if (!fragment.props && !fragment.children) {
    yogaTreeHasBeenConfigured_ =
        static_cast<const YogaLayoutableShadowNode&>(sourceShadowNode)
            .yogaTreeHasBeenConfigured_;
  }

  const auto& sourceYogaLayoutableShadowNode =
      static_cast<const YogaLayoutableShadowNode&>(sourceShadowNode);
  paintOutset_ = sourceYogaLayoutableShadowNode.paintOutset_;

  if (fragment.props) {
    updateYogaProps();

    // Box shadows, outlines and transforms do not affect the Yoga style, so
    // the node must be dirtied for its ancestors to recompute
    // `paintsWithinBounds` in the next layout.
    if (ReactNativeFeatureFlags::enableClipChildrenWhenPaintFitsAndroid() &&
        !YGNodeIsDirty(&yogaNode_) &&
        (ownPaintOutset() != sourceYogaLayoutableShadowNode.ownPaintOutset() ||
         hasTransform() != sourceYogaLayoutableShadowNode.hasTransform())) {
      yogaNode_.setDirty(true);
    }
  }

  if (fragment.children) {
    updateYogaChildren();
  }

  ensureConsistency();
}

void YogaLayoutableShadowNode::completeClone(
    const ShadowNode& /*sourceShadowNode*/,
    const ShadowNodeFragment& fragment) {
  if (getTraits().check(ShadowNodeTraits::Trait::MeasurableYogaNode) &&
      // New children means we must always dirty to visit. Otherwise, ask the
      // Node if the new revision invalidates measurement.
      (fragment.children ||
       shouldNewRevisionDirtyMeasurement(*this, fragment))) {
    yogaNode_.setDirty(true);
  }
}

void YogaLayoutableShadowNode::dirtyLayout() {
  yogaNode_.setDirty(true);
}

bool YogaLayoutableShadowNode::getIsLayoutClean() const {
  return !YGNodeIsDirty(&yogaNode_);
}

#pragma mark - Mutating Methods

void YogaLayoutableShadowNode::enableMeasurement() {
  ensureUnsealed();

  YGNodeSetMeasureFunc(
      &yogaNode_, YogaLayoutableShadowNode::yogaNodeMeasureCallbackConnector);
}

void YogaLayoutableShadowNode::appendYogaChild(
    const YogaLayoutableShadowNode::Shared& childNode) {
  // The caller must check this before calling this method.
  react_native_assert(
      !getTraits().check(ShadowNodeTraits::Trait::LeafYogaNode));

  ensureYogaChildrenLookFine();

  yogaLayoutableChildren_.push_back(childNode);
  yogaNode_.insertChild(&childNode->yogaNode_, YGNodeGetChildCount(&yogaNode_));

  ensureYogaChildrenLookFine();
}

void YogaLayoutableShadowNode::adoptYogaChild(size_t index) {
  ensureUnsealed();
  ensureYogaChildrenLookFine();

  // The caller must check this before calling this method.
  react_native_assert(
      !getTraits().check(ShadowNodeTraits::Trait::LeafYogaNode));

  auto& childNode =
      dynamic_cast<const YogaLayoutableShadowNode&>(*getChildren().at(index));

  if (YGNodeGetOwner(&childNode.yogaNode_) == nullptr) {
    // The child node is not owned.
    childNode.yogaNode_.setOwner(&yogaNode_);
    // At this point the child yoga node must be already inserted by the caller.
    // react_native_assert(layoutableChildNode.yogaNode_.isDirty());
  } else {
    // The child is owned by some other node, we need to clone that.
    // TODO: At this point, React has wrong reference to the node. (T138668036)
    auto clonedChildNode = childNode.clone({});

    // Replace the child node with a newly cloned one in the children list.
    replaceChild(childNode, clonedChildNode, index);
  }

  ensureYogaChildrenLookFine();
}

void YogaLayoutableShadowNode::appendChild(
    const std::shared_ptr<const ShadowNode>& childNode) {
  ensureUnsealed();
  ensureConsistency();

  // Calling the base class (`ShadowNode`) method.
  LayoutableShadowNode::appendChild(childNode);

  if (getTraits().check(ShadowNodeTraits::Trait::LeafYogaNode)) {
    // This node is a declared leaf.
    return;
  }

  if (auto yogaLayoutableChild =
          std::dynamic_pointer_cast<const YogaLayoutableShadowNode>(
              childNode)) {
    // Here we don't have information about the previous structure of the node
    // (if it that existed before), so we don't have anything to compare the
    // Yoga node with (like a previous version of this node). Therefore we must
    // dirty the node.
    yogaNode_.setDirty(true);

    // Appending the Yoga node.
    appendYogaChild(yogaLayoutableChild);

    ensureYogaChildrenLookFine();
    ensureYogaChildrenAlignment();

    // Adopting the Yoga node.
    adoptYogaChild(getChildren().size() - 1);

    ensureConsistency();
  }
}

void YogaLayoutableShadowNode::replaceChild(
    const ShadowNode& oldChild,
    const std::shared_ptr<const ShadowNode>& newChild,
    size_t suggestedIndex) {
  LayoutableShadowNode::replaceChild(oldChild, newChild, suggestedIndex);

  ensureUnsealed();
  ensureYogaChildrenLookFine();

  auto layoutableOldChild =
      dynamic_cast<const YogaLayoutableShadowNode*>(&oldChild);
  auto layoutableNewChild =
      std::dynamic_pointer_cast<const YogaLayoutableShadowNode>(newChild);

  if (layoutableOldChild == nullptr && layoutableNewChild == nullptr) {
    // No need to mutate yogaLayoutableChildren_
    return;
  }

  bool suggestedIndexAccurate =
      suggestedIndex < yogaLayoutableChildren_.size() &&
      yogaLayoutableChildren_[suggestedIndex].get() == layoutableOldChild;

  auto oldChildIter = suggestedIndexAccurate
      ? yogaLayoutableChildren_.begin() + suggestedIndex
      : std::find_if(
            yogaLayoutableChildren_.begin(),
            yogaLayoutableChildren_.end(),
            [&](const YogaLayoutableShadowNode::Shared& layoutableChild) {
              return layoutableChild.get() == layoutableOldChild;
            });
  auto oldChildIndex = oldChildIter - yogaLayoutableChildren_.begin();

  if (oldChildIter == yogaLayoutableChildren_.end()) {
    // oldChild does not exist as part of our node
    return;
  }

  if (layoutableNewChild) {
    // Both children are layoutable, replace the old one with the new one
    react_native_assert(
        YGNodeGetOwner(&layoutableNewChild->yogaNode_) == nullptr);
    layoutableNewChild->yogaNode_.setOwner(&yogaNode_);
    yogaNode_.replaceChild(&layoutableNewChild->yogaNode_, oldChildIndex);
    *oldChildIter = layoutableNewChild;
  } else {
    // Layoutable child replaced with non layoutable child. Remove the
    // previous child from the layoutable children list.
    yogaNode_.removeChild(oldChildIndex);
    yogaLayoutableChildren_.erase(oldChildIter);
  }

  ensureYogaChildrenLookFine();
}

bool YogaLayoutableShadowNode::doesOwn(
    const YogaLayoutableShadowNode& child) const {
  return YGNodeGetOwner(&child.yogaNode_) == &yogaNode_;
}

bool YogaLayoutableShadowNode::shouldNewRevisionDirtyMeasurement(
    const ShadowNode& /*sourceShadowNode*/,
    const ShadowNodeFragment& /*fragment*/) const {
  return true;
}

// Detects the ABA scenario where a freshly-allocated `yogaNode_` happens
// to land at the same address a previous parent occupied. After such a
// realloc, any Yoga child whose owner pointer still equals `&yogaNode_`
// is a stale match — yoga would mistake it for "owned by us" and skip the
// clone-on-write check. We rewrite those spurious owner pointers to a
// recognisable sentinel so the next `YGNodeGetOwner(child) == this` check
// correctly returns false and yoga clones the child as it would for any
// foreign tree.
//
// No-op in the common case: right after a clone, children's owner
// pointers still reference the source node, not us.
/*static*/ void YogaLayoutableShadowNode::updateYogaChildrenOwnersIfNeeded(
    yoga::Node& yogaNode) {
  // Magic constant intentionally recognisable in debuggers when the address
  // pops up. `reinterpret_cast` is not constexpr, so this is a runtime-
  // initialised function-local static.
  // NOLINTBEGIN(cppcoreguidelines-pro-type-reinterpret-cast)
  static auto* const kDetachedYogaNodeOwnerSentinel =
      reinterpret_cast<yoga::Node*>(0xBADC0FFEE0DDF000ULL);
  // NOLINTEND(cppcoreguidelines-pro-type-reinterpret-cast)
  for (auto& childYogaNode : yogaNode.getChildren()) {
    if (YGNodeGetOwner(childYogaNode) == &yogaNode) {
      childYogaNode->setOwner(kDetachedYogaNodeOwnerSentinel);
    }
  }
}

// Every clone gets its own Yoga config, and `setConfig()` re-aligns the
// layout's `configVersion` with it, so that field says nothing about whether
// two nodes carry the same layout. Everything else has to match.
static bool hasSameLayoutResults(
    const yoga::Node& yogaNode,
    const yoga::Node& otherYogaNode) {
  auto layout = yogaNode.getLayout();
  layout.configVersion = otherYogaNode.getLayout().configVersion;
  return layout == otherYogaNode.getLayout();
}

void YogaLayoutableShadowNode::updateYogaChildren() {
  if (getTraits().check(ShadowNodeTraits::Trait::LeafYogaNode)) {
    return;
  }

  ensureUnsealed();

  bool isClean = !YGNodeIsDirty(&yogaNode_) &&
      getChildren().size() == YGNodeGetChildCount(&yogaNode_);

  // A `display: none` node is laid out with zero size whatever its children
  // are, so its children can't make its layout stale. Yoga never cleans the
  // descendants of a hidden node either, so a child that was created or
  // changed while the node was hidden stays dirty until the node is shown.
  // Comparing children here would dirty the hidden node, and every ancestor
  // up to the root, on every commit that clones it. Showing the node again
  // changes its style, which dirties it in `updateYogaProps`.
  bool isHidden = yogaNode_.style().display() == yoga::Display::None;

  auto oldYogaChildren = isClean && !isHidden ? yogaNode_.getChildren()
                                              : std::vector<yoga::Node*>{};

  yogaNode_.setChildren({});
  yogaLayoutableChildren_.clear();
  yogaLayoutableChildren_.reserve(getChildren().size());

  for (size_t i = 0; i < getChildren().size(); i++) {
    if (auto yogaLayoutableChild =
            std::dynamic_pointer_cast<const YogaLayoutableShadowNode>(
                getChildren()[i])) {
      appendYogaChild(yogaLayoutableChild);
      adoptYogaChild(i);

      if (isClean && !isHidden) {
        auto yogaChildIndex = yogaLayoutableChildren_.size() - 1;
        auto& oldYogaChildNode = *oldYogaChildren.at(yogaChildIndex);
        auto& newYogaChildNode =
            yogaLayoutableChildren_.at(yogaChildIndex)->yogaNode_;

        // A clean child styled the same can still carry another layout, e.g. a
        // revision zeroed out under a `display: none` clone of this node.
        isClean = isClean && !newYogaChildNode.isDirty() &&
            (newYogaChildNode.style() == oldYogaChildNode.style()) &&
            hasSameLayoutResults(newYogaChildNode, oldYogaChildNode);
      }
    }
  }

  react_native_assert(
      yogaLayoutableChildren_.size() == YGNodeGetChildCount(&yogaNode_));

  yogaNode_.setDirty(!isClean);
}

void YogaLayoutableShadowNode::updateYogaProps() {
  ensureUnsealed();

  auto& props = static_cast<const YogaStylableProps&>(*props_);
  auto styleResult = applyAliasedProps(props.yogaStyle, props);

  // Resetting `dirty` flag only if `yogaStyle` portion of `Props` was
  // changed.
  if (!YGNodeIsDirty(&yogaNode_) && (styleResult != yogaNode_.style())) {
    yogaNode_.setDirty(true);
  }

  yogaNode_.setStyle(styleResult);
  // A style rebuilt from the props lacks what `configureYogaTree` applies to
  // it, such as the left and right swap in RTL, so the node needs configuring
  // again.
  yogaTreeHasBeenConfigured_ = false;
  if (getTraits().check(ShadowNodeTraits::ViewKind)) {
    auto& viewProps = static_cast<const ViewProps&>(*props_);
    // https://developer.mozilla.org/en-US/docs/Web/CSS/Containing_block#identifying_the_containing_block
    bool alwaysFormsContainingBlock =
        viewProps.transform != Transform::Identity() ||
        !viewProps.filter.empty();
    YGNodeSetAlwaysFormsContainingBlock(&yogaNode_, alwaysFormsContainingBlock);
  }

  switch (YGNodeStyleGetOverflow(&yogaNode_)) {
    case YGOverflowVisible:
      ShadowNode::traits_.unset(ShadowNodeTraits::Trait::FormsContentClip);
      break;
    case YGOverflowHidden:
    case YGOverflowScroll:
    case YGOverflowClip:
      ShadowNode::traits_.set(ShadowNodeTraits::Trait::FormsContentClip);
      break;
  }

  if (YGNodeStyleGetDisplay(&yogaNode_) == YGDisplayContents) {
    ShadowNode::traits_.set(ShadowNodeTraits::ForceFlattenView);
  } else {
    ShadowNode::traits_.unset(ShadowNodeTraits::ForceFlattenView);
  }
}

namespace {

constexpr Float kUnknownPaintOutset = std::numeric_limits<Float>::infinity();

// Painting that reaches less than this far outside a frame still counts as
// inside it, to absorb floating point error.
constexpr Float kPaintOutsetTolerance = 0.001;

EdgeInsets unknownPaintOutset() {
  return EdgeInsets{
      kUnknownPaintOutset,
      kUnknownPaintOutset,
      kUnknownPaintOutset,
      kUnknownPaintOutset};
}

void growPaintOutset(
    EdgeInsets& outset,
    Float left,
    Float top,
    Float right,
    Float bottom) {
  outset.left = std::max(outset.left, left);
  outset.top = std::max(outset.top, top);
  outset.right = std::max(outset.right, right);
  outset.bottom = std::max(outset.bottom, bottom);
}

bool isPaintOutsetEmpty(const EdgeInsets& outset) {
  // Written so that NaN counts as not empty.
  return outset.left <= kPaintOutsetTolerance &&
      outset.top <= kPaintOutsetTolerance &&
      outset.right <= kPaintOutsetTolerance &&
      outset.bottom <= kPaintOutsetTolerance;
}

} // namespace

bool YogaLayoutableShadowNode::hasTransform() const {
  return getTraits().check(ShadowNodeTraits::Trait::ViewKind) &&
      static_cast<const ViewProps&>(*props_).transform != Transform::Identity();
}

EdgeInsets YogaLayoutableShadowNode::ownPaintOutset() const {
  if (!getTraits().check(ShadowNodeTraits::Trait::PaintDescribedByProps) ||
      !getTraits().check(ShadowNodeTraits::Trait::ViewKind)) {
    return unknownPaintOutset();
  }

  const auto& viewProps = static_cast<const ViewProps&>(*props_);
  auto outset = EdgeInsets{};

  for (const auto& boxShadow : viewProps.boxShadow) {
    if (boxShadow.inset) {
      continue;
    }
    // Android draws the shadow with a blur sigma of half the blur radius,
    // which fades out within about three sigmas.
    auto extent = boxShadow.spreadDistance +
        Float{1.5} * std::max(boxShadow.blurRadius, Float{0});
    growPaintOutset(
        outset,
        extent - boxShadow.offsetX,
        extent - boxShadow.offsetY,
        extent + boxShadow.offsetX,
        extent + boxShadow.offsetY);
  }

  if (viewProps.outlineWidth > 0) {
    auto extent = viewProps.outlineWidth + viewProps.outlineOffset;
    growPaintOutset(outset, extent, extent, extent, extent);
  }

  for (const auto& filterFunction : viewProps.filter) {
    if (filterFunction.type == FilterType::Blur ||
        filterFunction.type == FilterType::DropShadow) {
      return unknownPaintOutset();
    }
  }

#ifdef ANDROID
  // The parent draws the elevation shadow around the view.
  auto hasBorderlessRipple = [](const std::optional<NativeDrawable>& drawable) {
    return drawable.has_value() &&
        drawable->kind == NativeDrawable::Kind::Ripple &&
        drawable->ripple.borderless;
  };
  if (viewProps.elevation != 0 ||
      hasBorderlessRipple(viewProps.nativeBackground) ||
      hasBorderlessRipple(viewProps.nativeForeground)) {
    return unknownPaintOutset();
  }
#endif

  return outset;
}

void YogaLayoutableShadowNode::updatePaintsWithinBounds() {
  if (!ReactNativeFeatureFlags::enableClipChildrenWhenPaintFitsAndroid()) {
    return;
  }

  auto paintOutset =
      mayPaintOutsideOwnFrame() ? unknownPaintOutset() : ownPaintOutset();

  // Children painting outside the node are cut by the node's own clip.
  if (!getTraits().check(ShadowNodeTraits::Trait::FormsContentClip)) {
    const auto& size = layoutMetrics_.frame.size;
    for (auto childYogaNode : yogaNode_.getChildren()) {
      auto& childNode = shadowNodeFromContext(childYogaNode);
      const auto& childLayoutMetrics = childNode.getLayoutMetrics();
      if (childLayoutMetrics.displayType == DisplayType::None) {
        continue;
      }
      // A transform moves the child's painting by an amount not tracked here.
      if (childNode.hasTransform()) {
        paintOutset = unknownPaintOutset();
        break;
      }
      const auto& childFrame = childLayoutMetrics.frame;
      const auto& childPaintOutset = childNode.paintOutset_;
      growPaintOutset(
          paintOutset,
          childPaintOutset.left - childFrame.origin.x,
          childPaintOutset.top - childFrame.origin.y,
          childFrame.origin.x + childFrame.size.width + childPaintOutset.right -
              size.width,
          childFrame.origin.y + childFrame.size.height +
              childPaintOutset.bottom - size.height);
    }
  }

  paintOutset_ = paintOutset;
  layoutMetrics_.paintsWithinBounds = isPaintOutsetEmpty(paintOutset);
}

/*static*/ yoga::Style YogaLayoutableShadowNode::applyAliasedProps(
    const yoga::Style& baseStyle,
    const YogaStylableProps& props) {
  yoga::Style result{baseStyle};

  // Aliases with precedence
  if (props.insetInlineEnd.isDefined()) {
    result.setPosition(yoga::Edge::End, props.insetInlineEnd);
  }
  if (props.insetInlineStart.isDefined()) {
    result.setPosition(yoga::Edge::Start, props.insetInlineStart);
  }
  if (props.marginInline.isDefined()) {
    result.setMargin(yoga::Edge::Horizontal, props.marginInline);
  }
  if (props.marginInlineStart.isDefined()) {
    result.setMargin(yoga::Edge::Start, props.marginInlineStart);
  }
  if (props.marginInlineEnd.isDefined()) {
    result.setMargin(yoga::Edge::End, props.marginInlineEnd);
  }
  if (props.marginBlock.isDefined()) {
    result.setMargin(yoga::Edge::Vertical, props.marginBlock);
  }
  if (props.paddingInline.isDefined()) {
    result.setPadding(yoga::Edge::Horizontal, props.paddingInline);
  }
  if (props.paddingInlineStart.isDefined()) {
    result.setPadding(yoga::Edge::Start, props.paddingInlineStart);
  }
  if (props.paddingInlineEnd.isDefined()) {
    result.setPadding(yoga::Edge::End, props.paddingInlineEnd);
  }
  if (props.paddingBlock.isDefined()) {
    result.setPadding(yoga::Edge::Vertical, props.paddingBlock);
  }
  // Yoga has no block-start or block-end edge. Setting the physical edges
  // makes these win over `paddingTop` and `paddingBottom`, as Yoga's `Start`
  // and `End` win over `Left` and `Right`.
  if (props.paddingBlockStart.isDefined()) {
    result.setPadding(yoga::Edge::Top, props.paddingBlockStart);
  }
  if (props.paddingBlockEnd.isDefined()) {
    result.setPadding(yoga::Edge::Bottom, props.paddingBlockEnd);
  }
  if (props.borderBlockWidth.isDefined()) {
    result.setBorder(yoga::Edge::Vertical, props.borderBlockWidth);
  }
  if (props.borderInlineWidth.isDefined()) {
    result.setBorder(yoga::Edge::Horizontal, props.borderInlineWidth);
  }
  if (props.borderInlineStartWidth.isDefined()) {
    result.setBorder(yoga::Edge::Start, props.borderInlineStartWidth);
  }
  if (props.borderInlineEndWidth.isDefined()) {
    result.setBorder(yoga::Edge::End, props.borderInlineEndWidth);
  }

  // Aliases without precedence
  if (result.position(yoga::Edge::Bottom).isUndefined()) {
    result.setPosition(yoga::Edge::Bottom, props.insetBlockEnd);
  }
  if (result.position(yoga::Edge::Top).isUndefined()) {
    result.setPosition(yoga::Edge::Top, props.insetBlockStart);
  }
  if (result.margin(yoga::Edge::Top).isUndefined()) {
    result.setMargin(yoga::Edge::Top, props.marginBlockStart);
  }
  if (result.margin(yoga::Edge::Bottom).isUndefined()) {
    result.setMargin(yoga::Edge::Bottom, props.marginBlockEnd);
  }
  if (result.border(yoga::Edge::Top).isUndefined()) {
    result.setBorder(yoga::Edge::Top, props.borderBlockStartWidth);
  }
  if (result.border(yoga::Edge::Bottom).isUndefined()) {
    result.setBorder(yoga::Edge::Bottom, props.borderBlockEndWidth);
  }

  return result;
}

void YogaLayoutableShadowNode::configureYogaTree(
    float pointScaleFactor,
    Float fontSizeMultiplier,
    YGErrata defaultErrata,
    bool swapLeftAndRight) {
  ensureUnsealed();

  // Set state on our own Yoga node
  YGErrata errata = resolveErrata(defaultErrata);
  YGConfigSetErrata(&yogaConfig_, errata);
  YGConfigSetPointScaleFactor(&yogaConfig_, pointScaleFactor);

  // A measurable node's measurement depends on `fontSizeMultiplier`, but unlike
  // `pointScaleFactor` it is not part of the Yoga config, so a change does not
  // invalidate Yoga's layout cache. Dirty the node when it changes to force
  // re-measurement. We propagate up to the root so an unchanged, still-cached
  // ancestor isn't skipped by `calculateLayoutInternal` before reaching us. An
  // owner that is already dirty stops it; the child loop below covers that.
  if (getTraits().check(ShadowNodeTraits::Trait::MeasurableYogaNode) &&
      !floatEquality(
          getLayoutMetrics().fontSizeMultiplier, fontSizeMultiplier)) {
    yogaNode_.markDirtyAndPropagate();
  }

  // TODO: `swapLeftAndRight` modified backing props and cannot be undone
  if (swapLeftAndRight) {
    swapStyleLeftAndRight();
  }

  yogaTreeHasBeenConfigured_ = true;

  // Recursively propagate the configuration to child nodes. If a child was
  // already configured as part of a previous ShadowTree generation, we only
  // need to reconfigure it if the context values passed to the Node have
  // changed.
  for (size_t i = 0; i < yogaLayoutableChildren_.size(); i++) {
    const auto& child = *yogaLayoutableChildren_[i];
    auto childLayoutMetrics = child.getLayoutMetrics();
    auto childErrata = YGConfigGetErrata(&child.yogaConfig_);

    if (child.yogaTreeHasBeenConfigured_ &&
        childLayoutMetrics.pointScaleFactor == pointScaleFactor &&
        floatEquality(
            childLayoutMetrics.fontSizeMultiplier, fontSizeMultiplier) &&
        childLayoutMetrics.wasLeftAndRightSwapped == swapLeftAndRight &&
        childErrata == child.resolveErrata(errata)) {
      continue;
    }

    if (doesOwn(child)) {
      auto& mutableChild = const_cast<YogaLayoutableShadowNode&>(child);
      mutableChild.configureYogaTree(
          pointScaleFactor,
          fontSizeMultiplier,
          child.resolveErrata(errata),
          swapLeftAndRight);
    } else {
      cloneChildInPlace(i).configureYogaTree(
          pointScaleFactor, fontSizeMultiplier, errata, swapLeftAndRight);
    }

    // An in-place clone can come back dirty without dirtying this node, from
    // `setSize()` in a descriptor's `adopt()` or from `completeClone()`.
    // Apply the rule of `updateYogaChildren()` so Yoga doesn't skip it.
    const auto& updatedYogaNode = yogaLayoutableChildren_[i]->yogaNode_;
    if (updatedYogaNode.isDirty() && !yogaNode_.isDirty() &&
        yogaNode_.style().display() != yoga::Display::None) {
      yogaNode_.setDirty(true);
    }
  }
}

YGErrata YogaLayoutableShadowNode::resolveErrata(YGErrata defaultErrata) const {
  // This runs for every child on every layout, and almost no node is a
  // LayoutConformance node, so a failing `dynamic_cast` would be the common
  // case. The class is final and its component name is defined once, in
  // LayoutConformanceShadowNode.cpp, so comparing component handles is
  // equivalent.
  if (getComponentHandle() == LayoutConformanceShadowNode::Handle()) {
    const auto& layoutConformanceNode =
        static_cast<const LayoutConformanceShadowNode&>(*this);
    switch (layoutConformanceNode.getConcreteProps().mode) {
      case LayoutConformance::Strict: {
        auto errata = YGErrataNone;
        // Automatic minimum sizing follows CSS Flexbox §4.5, but its probe
        // invokes measure callbacks with `AtMost 0`, which can expose bugs in
        // platform measurement overrides. Keep it opt-in independently of
        // strict conformance and percentage-height resolution.
        if (!ReactNativeFeatureFlags::enableFlexboxAutoMinSizeInStrictMode()) {
          errata |= YGErrataMinSizeUndefinedInsteadOfAuto;
        }
        if (!ReactNativeFeatureFlags::
                enablePercentHeightAgainstDefiniteOwnerInStrictMode()) {
          errata |= YGErrataPercentHeightAgainstIndefiniteOwner;
        }
        if (!ReactNativeFeatureFlags::
                enableFlexItemPercentMinMaxAgainstContainerInStrictMode()) {
          errata |= YGErrataFlexItemPercentMinMaxAgainstContainerOwner;
        }
        return errata;
      }
      case LayoutConformance::Compatibility:
        return YGErrataAll;
    }
  }

  return defaultErrata;
}

YogaLayoutableShadowNode& YogaLayoutableShadowNode::cloneChildInPlace(
    size_t layoutableChildIndex) {
  ensureUnsealed();

  const auto& childNode = *yogaLayoutableChildren_[layoutableChildIndex];

  // TODO: Why does this not use `ShadowNodeFragment::statePlaceholder()` like
  // `adoptYogaChild()`?
  auto clonedChildNode = childNode.clone(
      {.props = ShadowNodeFragment::propsPlaceholder(),
       .children = ShadowNodeFragment::childrenPlaceholder(),
       .state = childNode.getState()});

  replaceChild(childNode, clonedChildNode, layoutableChildIndex);
  return static_cast<YogaLayoutableShadowNode&>(*clonedChildNode);
}

void YogaLayoutableShadowNode::setSize(Size size) const {
  ensureUnsealed();

  auto width = yoga::StyleSizeLength::points(size.width);
  auto height = yoga::StyleSizeLength::points(size.height);

  // Component descriptors call this from `adopt`, which runs on every clone.
  // Dirtying the node when nothing changed would make every commit that clones
  // it re-run layout over the whole tree.
  const auto& currentStyle = yogaNode_.style();
  if (width == currentStyle.dimension(yoga::Dimension::Width) &&
      height == currentStyle.dimension(yoga::Dimension::Height)) {
    return;
  }

  auto style = currentStyle;
  style.setDimension(yoga::Dimension::Width, width);
  style.setDimension(yoga::Dimension::Height, height);
  yogaNode_.setStyle(style);
  yogaNode_.setDirty(true);
}

void YogaLayoutableShadowNode::setPadding(RectangleEdges<Float> padding) const {
  ensureUnsealed();

  auto style = yogaNode_.style();

  auto leftPadding = yoga::StyleLength::points(padding.left);
  auto topPadding = yoga::StyleLength::points(padding.top);
  auto rightPadding = yoga::StyleLength::points(padding.right);
  auto bottomPadding = yoga::StyleLength::points(padding.bottom);

  if (leftPadding != style.padding(yoga::Edge::Left) ||
      topPadding != style.padding(yoga::Edge::Top) ||
      rightPadding != style.padding(yoga::Edge::Right) ||
      bottomPadding != style.padding(yoga::Edge::Bottom)) {
    style.setPadding(yoga::Edge::Top, yoga::StyleLength::points(padding.top));
    style.setPadding(yoga::Edge::Left, yoga::StyleLength::points(padding.left));
    style.setPadding(
        yoga::Edge::Right, yoga::StyleLength::points(padding.right));
    style.setPadding(
        yoga::Edge::Bottom, yoga::StyleLength::points(padding.bottom));
    yogaNode_.setStyle(style);
    yogaNode_.setDirty(true);
  }
}

void YogaLayoutableShadowNode::setPositionType(
    YGPositionType positionType) const {
  ensureUnsealed();

  const auto& currentStyle = yogaNode_.style();
  if (currentStyle.positionType() == yoga::scopedEnum(positionType)) {
    return;
  }

  auto style = currentStyle;
  style.setPositionType(yoga::scopedEnum(positionType));
  yogaNode_.setStyle(style);
  yogaNode_.setDirty(true);
}

void YogaLayoutableShadowNode::layoutTree(
    LayoutContext layoutContext,
    LayoutConstraints layoutConstraints) {
  ensureUnsealed();

  TraceSection s1("YogaLayoutableShadowNode::layoutTree");

  bool swapLeftAndRight = layoutContext.swapLeftAndRightInRTL &&
      layoutConstraints.layoutDirection == LayoutDirection::RightToLeft;

  {
    TraceSection s2("YogaLayoutableShadowNode::configureYogaTree");
    configureYogaTree(
        layoutContext.pointScaleFactor,
        layoutContext.fontSizeMultiplier,
        YGErrataAll /*defaultErrata*/,
        swapLeftAndRight);
  }

  auto minimumSize = layoutConstraints.minimumSize;
  auto maximumSize = layoutConstraints.maximumSize;

  // The caller must ensure that layout constraints make sense.
  // Values cannot be NaN.
  react_native_assert(!std::isnan(minimumSize.width));
  react_native_assert(!std::isnan(minimumSize.height));
  react_native_assert(!std::isnan(maximumSize.width));
  react_native_assert(!std::isnan(maximumSize.height));
  // Values cannot be negative.
  react_native_assert(minimumSize.width >= 0);
  react_native_assert(minimumSize.height >= 0);
  react_native_assert(maximumSize.width >= 0);
  react_native_assert(maximumSize.height >= 0);
  // Minimum size cannot be infinity.
  react_native_assert(!std::isinf(minimumSize.width));
  react_native_assert(!std::isinf(minimumSize.height));

  // Yoga C++ API (and `YGNodeCalculateLayout` function particularly)
  // does not allow to specify sizing modes (see
  // https://www.w3.org/TR/css-sizing-3/#auto-box-sizes) explicitly. Instead,
  // it infers these from styles associated with the root node. To pass the
  // actual layout constraints to Yoga we represent them as
  // `(min/max)(Height/Width)` style properties. Also, we pass `ownerWidth` &
  // `ownerHeight` to allow proper calculation of relative (e.g. specified in
  // percents) style values.

  auto& yogaStyle = yogaNode_.style();

  auto ownerWidth = yogaFloatFromFloat(maximumSize.width);
  auto ownerHeight = yogaFloatFromFloat(maximumSize.height);

  yogaStyle.setMaxDimension(
      yoga::Dimension::Width, yoga::StyleSizeLength::points(maximumSize.width));

  yogaStyle.setMaxDimension(
      yoga::Dimension::Height,
      yoga::StyleSizeLength::points(maximumSize.height));

  yogaStyle.setMinDimension(
      yoga::Dimension::Width, yoga::StyleSizeLength::points(minimumSize.width));

  yogaStyle.setMinDimension(
      yoga::Dimension::Height,
      yoga::StyleSizeLength::points(minimumSize.height));

  auto direction =
      yogaDirectionFromLayoutDirection(layoutConstraints.layoutDirection);

  threadLocalLayoutContext = layoutContext;

  {
    TraceSection s3("YogaLayoutableShadowNode::YGNodeCalculateLayout");
    YGNodeCalculateLayout(&yogaNode_, ownerWidth, ownerHeight, direction);
  }

  // Update layout metrics for root node. Updated for children in
  // YogaLayoutableShadowNode::layout
  if (yogaNode_.getHasNewLayout()) {
    auto layoutMetrics = layoutMetricsFromYogaNode(yogaNode_);
    layoutMetrics.pointScaleFactor = layoutContext.pointScaleFactor;
    layoutMetrics.fontSizeMultiplier = layoutContext.fontSizeMultiplier;
    layoutMetrics.wasLeftAndRightSwapped = swapLeftAndRight;
    setLayoutMetrics(layoutMetrics);
    yogaNode_.setHasNewLayout(false);
  }

  layout(layoutContext);
}

static EdgeInsets calculateOverflowInset(
    Rect contentFrame,
    Rect contentBounds) {
  auto size = contentFrame.size;
  auto overflowInset = EdgeInsets{};
  overflowInset.left = std::min(contentBounds.getMinX(), Float{0.0});
  overflowInset.top = std::min(contentBounds.getMinY(), Float{0.0});
  overflowInset.right =
      -std::max(contentBounds.getMaxX() - size.width, Float{0.0});
  overflowInset.bottom =
      -std::max(contentBounds.getMaxY() - size.height, Float{0.0});
  return overflowInset;
}

void YogaLayoutableShadowNode::layout(LayoutContext layoutContext) {
  // Reading data from a dirtied node does not make sense.
  react_native_assert(!YGNodeIsDirty(&yogaNode_));

  for (auto childYogaNode : yogaNode_.getChildren()) {
    auto& childNode = shadowNodeFromContext(childYogaNode);

    // Verifying that the Yoga node belongs to the ShadowNode.
    react_native_assert(&childNode.yogaNode_ == childYogaNode);

    if (childYogaNode->getHasNewLayout()) {
      childYogaNode->setHasNewLayout(false);

      // Reading data from a dirtied node does not make sense.
      react_native_assert(!childYogaNode->isDirty());

      // We must copy layout metrics from Yoga node only once (when the parent
      // node exclusively ownes the child node).
      react_native_assert(YGNodeGetOwner(childYogaNode) == &yogaNode_);

      // `setLayoutMetrics` below enforces the seal when the metrics change.
      // Identical metrics on a node shared with a sealed tree are a no-op,
      // not a mutation.

      auto newLayoutMetrics = layoutMetricsFromYogaNode(*childYogaNode);
      newLayoutMetrics.pointScaleFactor = layoutContext.pointScaleFactor;
      newLayoutMetrics.fontSizeMultiplier = layoutContext.fontSizeMultiplier;
      // Store the swap that `configureYogaTree` applied, which comes from the
      // root, not this node's direction. Otherwise a `direction` override never
      // matches the skip check there and is configured again on every pass.
      newLayoutMetrics.wasLeftAndRightSwapped =
          layoutMetrics_.wasLeftAndRightSwapped;

      // Child node's layout has changed. When a node is added to
      // `affectedNodes`, onLayout event is called on the component. Comparing
      // `newLayoutMetrics.frame` with `childNode.getLayoutMetrics().frame` to
      // detect if layout has not changed is not advised, please refer to
      // D22999891 for details.
      if (layoutContext.affectedNodes != nullptr) {
        layoutContext.affectedNodes->push_back(&childNode);
      }

      childNode.setLayoutMetrics(newLayoutMetrics);
      // Unknown until the child's `layout` computes it, which a subclass that
      // overrides `layout` may not do.
      childNode.paintOutset_ = unknownPaintOutset();

      if (newLayoutMetrics.displayType != DisplayType::None) {
        childNode.layout(layoutContext);
      }
    }
  }

  if (YGNodeStyleGetOverflow(&yogaNode_) == YGOverflowVisible) {
    // Note that the parent node's overflow layout is NOT affected by its
    // transform matrix. That transform matrix is applied on the parent node
    // as well as all of its child nodes, which won't cause changes on the
    // overflowInset values. A special note on the scale transform -- the
    // scaled layout may look like it's causing overflowInset changes, but
    // it's purely cosmetic and will be handled by pixel density conversion
    // logic later when render the view. The actual overflowInset value is not
    // changed as if the transform is not happening here.
    auto contentBounds = getContentBounds();
    layoutMetrics_.overflowInset =
        calculateOverflowInset(layoutMetrics_.frame, contentBounds);
  } else {
    layoutMetrics_.overflowInset = {};
  }

  updatePaintsWithinBounds();
}

Rect YogaLayoutableShadowNode::getContentBounds() const {
  auto contentBounds = Rect{};

  for (auto childYogaNode : yogaNode_.getChildren()) {
    auto& childNode = shadowNodeFromContext(childYogaNode);

    // Verifying that the Yoga node belongs to the ShadowNode.
    react_native_assert(&childNode.yogaNode_ == childYogaNode);

    auto layoutMetricsWithOverflowInset = childNode.getLayoutMetrics();
    if (layoutMetricsWithOverflowInset.displayType != DisplayType::None) {
      auto hitSlop = childNode.getTraits().check(ShadowNodeTraits::ViewKind)
          ? static_cast<const ViewProps&>(*childNode.getProps()).hitSlop
          : EdgeInsets{};

      // The contentBounds should always union with existing child node layout
      // + overflowInset. The transform may in a deferred animation and not
      // applied yet.
      contentBounds.unionInPlace(insetBy(
          layoutMetricsWithOverflowInset.frame,
          layoutMetricsWithOverflowInset.overflowInset));
      contentBounds.unionInPlace(
          outsetBy(layoutMetricsWithOverflowInset.frame, hitSlop));

      auto childTransform = childNode.getTransform();
      if (childTransform != Transform::Identity()) {
        // The child node's transform matrix will affect the parent node's
        // contentBounds. We need to union with child node's after transform
        // layout here.
        contentBounds.unionInPlace(insetBy(
            layoutMetricsWithOverflowInset.frame * childTransform,
            layoutMetricsWithOverflowInset.overflowInset * childTransform));
        contentBounds.unionInPlace(outsetBy(
            layoutMetricsWithOverflowInset.frame * childTransform, hitSlop));
      }
    }
  }

  return contentBounds;
}

#pragma mark - Yoga Connectors

YGNodeRef YogaLayoutableShadowNode::yogaNodeCloneCallbackConnector(
    YGNodeConstRef /*oldYogaNode*/,
    YGNodeConstRef parentYogaNode,
    size_t childIndex) {
  TraceSection s("YogaLayoutableShadowNode::yogaNodeCloneCallbackConnector");

  auto& parentNode = shadowNodeFromContext(parentYogaNode);
  return &parentNode.cloneChildInPlace(childIndex).yogaNode_;
}

YGSize YogaLayoutableShadowNode::yogaNodeMeasureCallbackConnector(
    YGNodeConstRef yogaNode,
    float width,
    YGMeasureMode widthMode,
    float height,
    YGMeasureMode heightMode) {
  TraceSection s("YogaLayoutableShadowNode::yogaNodeMeasureCallbackConnector");

  auto& shadowNode = shadowNodeFromContext(yogaNode);
  // Measuring may write to the node, so it must not be a committed one.
  shadowNode.ensureUnsealed();

  auto minimumSize = Size{.width = 0, .height = 0};
  auto maximumSize = Size{
      .width = std::numeric_limits<Float>::infinity(),
      .height = std::numeric_limits<Float>::infinity()};

  switch (widthMode) {
    case YGMeasureModeUndefined:
      break;
    case YGMeasureModeExactly:
      minimumSize.width = floatFromYogaFloat(width);
      maximumSize.width = floatFromYogaFloat(width);
      break;
    case YGMeasureModeAtMost:
      maximumSize.width = floatFromYogaFloat(width);
      break;
  }

  switch (heightMode) {
    case YGMeasureModeUndefined:
      break;
    case YGMeasureModeExactly:
      minimumSize.height = floatFromYogaFloat(height);
      maximumSize.height = floatFromYogaFloat(height);
      break;
    case YGMeasureModeAtMost:
      maximumSize.height = floatFromYogaFloat(height);
      break;
  }

  auto size = shadowNode.measureContent(
      threadLocalLayoutContext,
      {.minimumSize = minimumSize, .maximumSize = maximumSize});

#ifdef REACT_NATIVE_DEBUG
  bool widthInBounds = size.width + kDefaultEpsilon >= minimumSize.width &&
      size.width - kDefaultEpsilon <= maximumSize.width;
  bool heightInBounds = size.height + kDefaultEpsilon >= minimumSize.height &&
      size.height - kDefaultEpsilon <= maximumSize.height;

  if (!widthInBounds || !heightInBounds) {
    LOG(ERROR) << shadowNode.getComponentDescriptor().getComponentName()
               << " returned an invalid measurement. Min: ["
               << minimumSize.width << "," << minimumSize.height << "] Max: ["
               << maximumSize.width << "," << maximumSize.height
               << "] Actual: [" << size.width << "," << size.height << "]";
  }
#endif

  return YGSize{
      yogaFloatFromFloat(size.width), yogaFloatFromFloat(size.height)};
}

float YogaLayoutableShadowNode::yogaNodeBaselineCallbackConnector(
    YGNodeConstRef yogaNode,
    float width,
    float height) {
  TraceSection s("YogaLayoutableShadowNode::yogaNodeBaselineCallbackConnector");

  auto& shadowNode = shadowNodeFromContext(yogaNode);
  auto baseline = shadowNode.baseline(
      threadLocalLayoutContext,
      {.width = floatFromYogaFloat(width),
       .height = floatFromYogaFloat(height)});

  return yogaFloatFromFloat(baseline);
}

YogaLayoutableShadowNode& YogaLayoutableShadowNode::shadowNodeFromContext(
    YGNodeConstRef yogaNode) {
  // The context is only set by the constructors of this class, to `this`.
  return *static_cast<YogaLayoutableShadowNode*>(YGNodeGetContext(yogaNode));
}

yoga::Config& YogaLayoutableShadowNode::initializeYogaConfig(
    yoga::Config& config,
    YGConfigConstRef previousConfig) {
  YGConfigSetCloneNodeFunc(
      &config, YogaLayoutableShadowNode::yogaNodeCloneCallbackConnector);
  if (previousConfig != nullptr) {
    YGConfigSetPointScaleFactor(
        &config, YGConfigGetPointScaleFactor(previousConfig));
    YGConfigSetErrata(&config, YGConfigGetErrata(previousConfig));
  }

  if (ReactNativeFeatureFlags::fixYogaFlexBasisFitContentInMainAxis()) {
    YGConfigSetExperimentalFeatureEnabled(
        &config, YGExperimentalFeatureFixFlexBasisFitContent, true);
  }

  return config;
}

#pragma mark - RTL left and right swapping

void YogaLayoutableShadowNode::swapStyleLeftAndRight() {
  ensureUnsealed();

  swapLeftAndRightInYogaStyleProps();
  swapLeftAndRightInViewProps();
}

void YogaLayoutableShadowNode::swapLeftAndRightInYogaStyleProps() {
  auto yogaStyle = yogaNode_.style();

  // Swap Yoga node values, position, padding and margin.

  if (yogaStyle.position(yoga::Edge::Left).isDefined()) {
    yogaStyle.setPosition(
        yoga::Edge::Start, yogaStyle.position(yoga::Edge::Left));
    yogaStyle.setPosition(yoga::Edge::Left, yoga::StyleLength::undefined());
  }

  if (yogaStyle.position(yoga::Edge::Right).isDefined()) {
    yogaStyle.setPosition(
        yoga::Edge::End, yogaStyle.position(yoga::Edge::Right));
    yogaStyle.setPosition(yoga::Edge::Right, yoga::StyleLength::undefined());
  }

  if (yogaStyle.padding(yoga::Edge::Left).isDefined()) {
    yogaStyle.setPadding(
        yoga::Edge::Start, yogaStyle.padding(yoga::Edge::Left));
    yogaStyle.setPadding(yoga::Edge::Left, yoga::StyleLength::undefined());
  }

  if (yogaStyle.padding(yoga::Edge::Right).isDefined()) {
    yogaStyle.setPadding(yoga::Edge::End, yogaStyle.padding(yoga::Edge::Right));
    yogaStyle.setPadding(yoga::Edge::Right, yoga::StyleLength::undefined());
  }

  if (yogaStyle.margin(yoga::Edge::Left).isDefined()) {
    yogaStyle.setMargin(yoga::Edge::Start, yogaStyle.margin(yoga::Edge::Left));
    yogaStyle.setMargin(yoga::Edge::Left, yoga::StyleLength::undefined());
  }

  if (yogaStyle.margin(yoga::Edge::Right).isDefined()) {
    yogaStyle.setMargin(yoga::Edge::End, yogaStyle.margin(yoga::Edge::Right));
    yogaStyle.setMargin(yoga::Edge::Right, yoga::StyleLength::undefined());
  }

  if (yogaStyle.border(yoga::Edge::Left).isDefined()) {
    yogaStyle.setBorder(yoga::Edge::Start, yogaStyle.border(yoga::Edge::Left));
    yogaStyle.setBorder(yoga::Edge::Left, yoga::StyleLength::undefined());
  }

  if (yogaStyle.border(yoga::Edge::Right).isDefined()) {
    yogaStyle.setBorder(yoga::Edge::End, yogaStyle.border(yoga::Edge::Right));
    yogaStyle.setBorder(yoga::Edge::Right, yoga::StyleLength::undefined());
  }

  yogaNode_.setStyle(yogaStyle);
}

void YogaLayoutableShadowNode::swapLeftAndRightInViewProps() {
  if (getTraits().check(ShadowNodeTraits::ViewKind)) {
    // TODO: Do not mutate props directly.
    auto& props =
        const_cast<ViewProps&>(static_cast<const ViewProps&>(*props_));

    // Swap border node values, borderRadii, borderColors and borderStyles.
    if (props.borderRadii.topLeft.has_value()) {
      props.borderRadii.topStart = props.borderRadii.topLeft;
      props.borderRadii.topLeft.reset();
    }

    if (props.borderRadii.bottomLeft.has_value()) {
      props.borderRadii.bottomStart = props.borderRadii.bottomLeft;
      props.borderRadii.bottomLeft.reset();
    }

    if (props.borderRadii.topRight.has_value()) {
      props.borderRadii.topEnd = props.borderRadii.topRight;
      props.borderRadii.topRight.reset();
    }

    if (props.borderRadii.bottomRight.has_value()) {
      props.borderRadii.bottomEnd = props.borderRadii.bottomRight;
      props.borderRadii.bottomRight.reset();
    }

    if (props.borderColors.left.has_value()) {
      props.borderColors.start = props.borderColors.left;
      props.borderColors.left.reset();
    }

    if (props.borderColors.right.has_value()) {
      props.borderColors.end = props.borderColors.right;
      props.borderColors.right.reset();
    }

    if (props.borderStyles.left.has_value()) {
      props.borderStyles.start = props.borderStyles.left;
      props.borderStyles.left.reset();
    }

    if (props.borderStyles.right.has_value()) {
      props.borderStyles.end = props.borderStyles.right;
      props.borderStyles.right.reset();
    }
  }
}

#pragma mark - Consistency Ensuring Helpers

void YogaLayoutableShadowNode::ensureConsistency() const {
  ensureYogaChildrenLookFine();
  ensureYogaChildrenAlignment();
}

void YogaLayoutableShadowNode::ensureYogaChildrenLookFine() const {
#if defined(REACT_NATIVE_DEBUG)
  // Checking that the shapes of Yoga node children object look fine.
  // This is the only heuristic that might produce false-positive results
  // (really broken dangled nodes might look fine). This is useful as an early
  // signal that something went wrong.
  auto& yogaChildren = yogaNode_.getChildren();

  for (const auto& yogaChild : yogaChildren) {
    react_native_assert(yogaChild->getContext());
    react_native_assert(yogaChild->getChildren().size() < 16384);
    if (!yogaChild->getChildren().empty()) {
      react_native_assert(!yogaChild->hasMeasureFunc());
    }
  }
#endif
}

void YogaLayoutableShadowNode::ensureYogaChildrenAlignment() const {
#if defined(REACT_NATIVE_DEBUG)
  // If the node is not a leaf node, checking that:
  // - All children are `YogaLayoutableShadowNode` subclasses.
  // - All Yoga children are owned/connected to corresponding children of
  //   this node.

  auto& yogaChildren = yogaNode_.getChildren();
  auto& children = yogaLayoutableChildren_;

  if (getTraits().check(ShadowNodeTraits::Trait::LeafYogaNode)) {
    react_native_assert(yogaChildren.empty());
    return;
  }

  react_native_assert(yogaChildren.size() == children.size());

  for (size_t i = 0; i < children.size(); i++) {
    auto& yogaChild = yogaChildren.at(i);
    auto& child = children.at(i);
    react_native_assert(
        yogaChild->getContext() ==
        dynamic_cast<const YogaLayoutableShadowNode*>(child.get()));
  }
#endif
}

} // namespace facebook::react
