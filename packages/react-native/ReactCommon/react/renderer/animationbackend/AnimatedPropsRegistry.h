/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#include <React/Debug.h>
#include <React/RendererCore.h>
#include <React/View.h>
#include <folly/dynamic.h>
#include <react/renderer/uimanager/UIManager.h>
#include <react/renderer/uimanager/UIManagerCommitHook.h>
#include <string>
#include <unordered_set>
#include "AnimatedProps.h"
#include "AnimationMutation.h"

namespace facebook::react {

struct PropsSnapshot {
  std::unique_ptr<BaseViewProps> props;
  std::unordered_set<PropName> propNames;
  std::unique_ptr<folly::dynamic> rawProps;
  std::optional<std::string> text;
};

using FamilySet = std::unordered_set<std::shared_ptr<const ShadowNodeFamily>>;
using PendingSnapshotMap = std::unordered_map<Tag, std::shared_ptr<PropsSnapshot>>;
using SnapshotMap = std::unordered_map<Tag, std::shared_ptr<const PropsSnapshot>>;

struct SurfaceContext {
  PendingSnapshotMap pendingMap;
  std::shared_ptr<const SnapshotMap> map;
  FamilySet pendingFamilies;
  std::shared_ptr<const FamilySet> families;
  // Kept until the node that drove them disconnects.
  std::unordered_map<Tag, std::unordered_set<std::string>> releasedPropNames;
};

/*
 * Merges raw animated props per key, like the props merged by the animation
 * drivers. A null value is kept, so it still resets the prop on commit.
 */
void mergeAnimatedRawProps(folly::dynamic &target, const folly::dynamic &source);

/*
 * The children to clone `shadowNode` with so that its first RawText child shows
 * `text`. React can replace a RawText, so it is looked up on every clone.
 */
std::shared_ptr<const std::vector<std::shared_ptr<const ShadowNode>>>
childrenWithText(const ShadowNode &shadowNode, const ShadowNodeFragment &fragment, const std::string &text);

/*
 * Holds the latest animated props of each view until they are committed (see
 * `AnimationBackendCommitHook`). As a `TransformOverrideProvider`, it gives
 * layout queries the animated `transform` of a view, which is applied to the
 * mounted view without a commit.
 */
class AnimatedPropsRegistry final : public LayoutableShadowNode::TransformOverrideProvider {
 public:
  void update(const std::vector<AnimationMutations> &batches);
  void initializeSurface(SurfaceId surfaceId);
  void clear(SurfaceId surfaceId);
  void clearOnSurfaceStop(SurfaceId surfaceId);
  // Replaces animated props no longer driven with React's values (null resets).
  void releaseProps(const std::shared_ptr<const ShadowNodeFamily> &family, const folly::dynamic &props);
  // Drops released props from updates computed before the release.
  void dropReleasedProps(std::vector<AnimationMutations> &batches);
  void onAnimatedNodeDisconnected(const std::shared_ptr<const ShadowNodeFamily> &family);
  std::pair<std::shared_ptr<const FamilySet>, std::shared_ptr<const SnapshotMap>> getMap(SurfaceId surfaceId);

  /*
   * Returns the transform of `shadowNode` with its animated `transform` and
   * `transformOrigin` (pending or applied) in place of the committed ones, or
   * `std::nullopt` when neither is animated. Unlike `getMap`, it leaves the
   * pending updates in place.
   */
  std::optional<Transform> getTransformOverride(const LayoutableShadowNode &shadowNode) const override;

 private:
  std::unordered_map<SurfaceId, SurfaceContext> surfaceContexts_;
  mutable std::mutex mutex_;
};

inline void updateProp(const PropName propName, BaseViewProps &viewProps, const PropsSnapshot &snapshot)
{
  react_native_assert(snapshot.propNames.contains(propName));
  if (!snapshot.props) {
    return;
  }
  switch (propName) {
    case OPACITY:
      viewProps.opacity = snapshot.props->opacity;
      break;

    case WIDTH:
      viewProps.yogaStyle.setDimension(
          yoga::Dimension::Width, snapshot.props->yogaStyle.dimension(yoga::Dimension::Width));
      break;

    case HEIGHT: {
      auto d = snapshot.props->yogaStyle.dimension(yoga::Dimension::Height);
      viewProps.yogaStyle.setDimension(yoga::Dimension::Height, d);
      break;
    }

    case TRANSFORM:
      viewProps.transform = snapshot.props->transform;
      break;

    case TRANSFORM_ORIGIN:
      viewProps.transformOrigin = snapshot.props->transformOrigin;
      break;

    case BORDER_RADII:
      viewProps.borderRadii = snapshot.props->borderRadii;
      break;

    case FLEX:
      viewProps.yogaStyle.setFlex(snapshot.props->yogaStyle.flex());
      break;

    case BACKGROUND_COLOR:
      viewProps.backgroundColor = snapshot.props->backgroundColor;
      break;

    case SHADOW_COLOR:
      viewProps.shadowColor = snapshot.props->shadowColor;
      break;

    case SHADOW_OFFSET:
      viewProps.shadowOffset = snapshot.props->shadowOffset;
      break;

    case SHADOW_OPACITY:
      viewProps.shadowOpacity = snapshot.props->shadowOpacity;
      break;

    case SHADOW_RADIUS:
      viewProps.shadowRadius = snapshot.props->shadowRadius;
      break;

    case MARGIN:
      viewProps.yogaStyle.setMargin(yoga::Edge::Left, snapshot.props->yogaStyle.margin(yoga::Edge::Left));
      viewProps.yogaStyle.setMargin(yoga::Edge::Right, snapshot.props->yogaStyle.margin(yoga::Edge::Right));
      viewProps.yogaStyle.setMargin(yoga::Edge::Top, snapshot.props->yogaStyle.margin(yoga::Edge::Top));
      viewProps.yogaStyle.setMargin(yoga::Edge::Bottom, snapshot.props->yogaStyle.margin(yoga::Edge::Bottom));
      viewProps.yogaStyle.setMargin(yoga::Edge::Start, snapshot.props->yogaStyle.margin(yoga::Edge::Start));
      viewProps.yogaStyle.setMargin(yoga::Edge::End, snapshot.props->yogaStyle.margin(yoga::Edge::End));
      viewProps.yogaStyle.setMargin(yoga::Edge::Horizontal, snapshot.props->yogaStyle.margin(yoga::Edge::Horizontal));
      viewProps.yogaStyle.setMargin(yoga::Edge::Vertical, snapshot.props->yogaStyle.margin(yoga::Edge::Vertical));
      break;

    case PADDING:
      viewProps.yogaStyle.setPadding(yoga::Edge::Left, snapshot.props->yogaStyle.padding(yoga::Edge::Left));
      viewProps.yogaStyle.setPadding(yoga::Edge::Right, snapshot.props->yogaStyle.padding(yoga::Edge::Right));
      viewProps.yogaStyle.setPadding(yoga::Edge::Top, snapshot.props->yogaStyle.padding(yoga::Edge::Top));
      viewProps.yogaStyle.setPadding(yoga::Edge::Bottom, snapshot.props->yogaStyle.padding(yoga::Edge::Bottom));
      viewProps.yogaStyle.setPadding(yoga::Edge::Start, snapshot.props->yogaStyle.padding(yoga::Edge::Start));
      viewProps.yogaStyle.setPadding(yoga::Edge::End, snapshot.props->yogaStyle.padding(yoga::Edge::End));
      viewProps.yogaStyle.setPadding(yoga::Edge::Horizontal, snapshot.props->yogaStyle.padding(yoga::Edge::Horizontal));
      viewProps.yogaStyle.setPadding(yoga::Edge::Vertical, snapshot.props->yogaStyle.padding(yoga::Edge::Vertical));
      break;

    case POSITION:
      viewProps.yogaStyle.setPosition(yoga::Edge::Left, snapshot.props->yogaStyle.position(yoga::Edge::Left));
      viewProps.yogaStyle.setPosition(yoga::Edge::Right, snapshot.props->yogaStyle.position(yoga::Edge::Right));
      viewProps.yogaStyle.setPosition(yoga::Edge::Top, snapshot.props->yogaStyle.position(yoga::Edge::Top));
      viewProps.yogaStyle.setPosition(yoga::Edge::Bottom, snapshot.props->yogaStyle.position(yoga::Edge::Bottom));
      viewProps.yogaStyle.setPosition(yoga::Edge::Start, snapshot.props->yogaStyle.position(yoga::Edge::Start));
      viewProps.yogaStyle.setPosition(yoga::Edge::End, snapshot.props->yogaStyle.position(yoga::Edge::End));
      viewProps.yogaStyle.setPosition(
          yoga::Edge::Horizontal, snapshot.props->yogaStyle.position(yoga::Edge::Horizontal));
      viewProps.yogaStyle.setPosition(yoga::Edge::Vertical, snapshot.props->yogaStyle.position(yoga::Edge::Vertical));
      break;

    case BORDER_WIDTH:
      viewProps.yogaStyle.setBorder(yoga::Edge::Left, snapshot.props->yogaStyle.border(yoga::Edge::Left));
      viewProps.yogaStyle.setBorder(yoga::Edge::Right, snapshot.props->yogaStyle.border(yoga::Edge::Right));
      viewProps.yogaStyle.setBorder(yoga::Edge::Top, snapshot.props->yogaStyle.border(yoga::Edge::Top));
      viewProps.yogaStyle.setBorder(yoga::Edge::Bottom, snapshot.props->yogaStyle.border(yoga::Edge::Bottom));
      viewProps.yogaStyle.setBorder(yoga::Edge::Start, snapshot.props->yogaStyle.border(yoga::Edge::Start));
      viewProps.yogaStyle.setBorder(yoga::Edge::End, snapshot.props->yogaStyle.border(yoga::Edge::End));
      viewProps.yogaStyle.setBorder(yoga::Edge::Horizontal, snapshot.props->yogaStyle.border(yoga::Edge::Horizontal));
      viewProps.yogaStyle.setBorder(yoga::Edge::Vertical, snapshot.props->yogaStyle.border(yoga::Edge::Vertical));
      break;

    case BORDER_COLOR:
      viewProps.borderColors = snapshot.props->borderColors;
      break;

    case FILTER:
      viewProps.filter = snapshot.props->filter;
      break;

    case OUTLINE_COLOR:
      viewProps.outlineColor = snapshot.props->outlineColor;
      break;

    case OUTLINE_OFFSET:
      viewProps.outlineOffset = snapshot.props->outlineOffset;
      break;

    case OUTLINE_STYLE:
      viewProps.outlineStyle = snapshot.props->outlineStyle;
      break;

    case OUTLINE_WIDTH:
      viewProps.outlineWidth = snapshot.props->outlineWidth;
      break;

    case ALIGN_CONTENT:
      viewProps.yogaStyle.setAlignContent(snapshot.props->yogaStyle.alignContent());
      break;

    case ALIGN_ITEMS:
      viewProps.yogaStyle.setAlignItems(snapshot.props->yogaStyle.alignItems());
      break;

    case ALIGN_SELF:
      viewProps.yogaStyle.setAlignSelf(snapshot.props->yogaStyle.alignSelf());
      break;

    case ASPECT_RATIO:
      viewProps.yogaStyle.setAspectRatio(snapshot.props->yogaStyle.aspectRatio());
      break;

    case BOX_SIZING:
      viewProps.yogaStyle.setBoxSizing(snapshot.props->yogaStyle.boxSizing());
      break;

    case DISPLAY:
      viewProps.yogaStyle.setDisplay(snapshot.props->yogaStyle.display());
      break;

    case FLEX_BASIS:
      viewProps.yogaStyle.setFlexBasis(snapshot.props->yogaStyle.flexBasis());
      break;

    case FLEX_DIRECTION:
      viewProps.yogaStyle.setFlexDirection(snapshot.props->yogaStyle.flexDirection());
      break;

    case ROW_GAP:
      viewProps.yogaStyle.setGap(yoga::Gutter::Row, snapshot.props->yogaStyle.gap(yoga::Gutter::Row));
      break;

    case COLUMN_GAP:
      viewProps.yogaStyle.setGap(yoga::Gutter::Column, snapshot.props->yogaStyle.gap(yoga::Gutter::Column));
      break;

    case FLEX_GROW:
      viewProps.yogaStyle.setFlexGrow(snapshot.props->yogaStyle.flexGrow());
      break;

    case FLEX_SHRINK:
      viewProps.yogaStyle.setFlexShrink(snapshot.props->yogaStyle.flexShrink());
      break;

    case FLEX_WRAP:
      viewProps.yogaStyle.setFlexWrap(snapshot.props->yogaStyle.flexWrap());
      break;

    case JUSTIFY_CONTENT:
      viewProps.yogaStyle.setJustifyContent(snapshot.props->yogaStyle.justifyContent());
      break;

    case MAX_HEIGHT:
      viewProps.yogaStyle.setMaxDimension(
          yoga::Dimension::Height, snapshot.props->yogaStyle.maxDimension(yoga::Dimension::Height));
      break;

    case MAX_WIDTH:
      viewProps.yogaStyle.setMaxDimension(
          yoga::Dimension::Width, snapshot.props->yogaStyle.maxDimension(yoga::Dimension::Width));
      break;

    case MIN_HEIGHT:
      viewProps.yogaStyle.setMinDimension(
          yoga::Dimension::Height, snapshot.props->yogaStyle.minDimension(yoga::Dimension::Height));
      break;

    case MIN_WIDTH:
      viewProps.yogaStyle.setMinDimension(
          yoga::Dimension::Width, snapshot.props->yogaStyle.minDimension(yoga::Dimension::Width));
      break;

    case STYLE_OVERFLOW:
      viewProps.yogaStyle.setOverflow(snapshot.props->yogaStyle.overflow());
      break;

    case POSITION_TYPE:
      viewProps.yogaStyle.setPositionType(snapshot.props->yogaStyle.positionType());
      break;

    case Z_INDEX:
      viewProps.zIndex = snapshot.props->zIndex;
      break;

    case DIRECTION:
      viewProps.yogaStyle.setDirection(snapshot.props->yogaStyle.direction());
      break;

    case BORDER_CURVES:
      viewProps.borderCurves = snapshot.props->borderCurves;
      break;

    case BORDER_STYLES:
      viewProps.borderStyles = snapshot.props->borderStyles;
      break;

    case POINTER_EVENTS:
      viewProps.pointerEvents = snapshot.props->pointerEvents;
      break;

    case ISOLATION:
      viewProps.isolation = snapshot.props->isolation;
      break;

    case CURSOR:
      viewProps.cursor = snapshot.props->cursor;
      break;

    case BOX_SHADOW:
      viewProps.boxShadow = snapshot.props->boxShadow;
      break;

    case MIX_BLEND_MODE:
      viewProps.mixBlendMode = snapshot.props->mixBlendMode;
      break;

    case BACKFACE_VISIBILITY:
      viewProps.backfaceVisibility = snapshot.props->backfaceVisibility;
      break;

    default:
      throw std::runtime_error("Unknown property name");
  }
}

} // namespace facebook::react
