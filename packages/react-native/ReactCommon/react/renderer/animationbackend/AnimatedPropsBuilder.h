/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#include <React/Graphics.h>
#include <React/View.h>
#include <optional>
#include <string>
#include <utility>
#include "AnimatedProps.h"
#include "AnimationMutation.h"

namespace facebook::react {

struct AnimatedPropsBuilder {
  std::vector<std::unique_ptr<AnimatedPropBase>> props;
  std::unique_ptr<RawProps> rawProps;
  std::optional<std::string> text;
#ifdef RN_SERIALIZABLE_STATE
  std::vector<int32_t> records;
  bool recordsHaveLayoutUpdates{false};
#endif

  template <typename T>
  void set(PropName name, const T& value) {
    props.push_back(std::make_unique<AnimatedProp<T>>(name, value));
  }

  void setOpacity(Float value);
  void setWidth(yoga::Style::SizeLength value);
  void setHeight(yoga::Style::SizeLength value);
  void setBorderRadii(CascadedBorderRadii& value);
  void setBorderWidth(CascadedRectangleEdges<yoga::StyleLength>& value);
  void setBorderColor(CascadedBorderColors& value);
  void setMargin(CascadedRectangleEdges<yoga::StyleLength>& value);
  void setPadding(CascadedRectangleEdges<yoga::StyleLength>& value);
  void setPosition(CascadedRectangleEdges<yoga::StyleLength>& value);
  void setFlex(yoga::FloatOptional value);
  void setTransform(const Transform& t);
  void setTransformOrigin(const TransformOrigin& value);
  void setBackgroundColor(SharedColor value);
  void setShadowColor(SharedColor value);
  void setShadowOpacity(Float value);
  void setShadowRadius(Float value);
  void setShadowOffset(Size value);
  void setFilter(const std::vector<FilterFunction>& value);
  void setOutlineColor(SharedColor value);
  void setOutlineOffset(Float value);
  void setOutlineStyle(OutlineStyle value);
  void setOutlineWidth(Float value);
  void setAlignContent(yoga::Align value);
  void setAlignItems(yoga::Align value);
  void setAlignSelf(yoga::Align value);
  void setAspectRatio(yoga::FloatOptional value);
  void setBoxSizing(yoga::BoxSizing value);
  void setDisplay(yoga::Display value);
  void setFlexBasis(yoga::Style::SizeLength value);
  void setFlexDirection(yoga::FlexDirection value);
  void setRowGap(yoga::Style::Length value);
  void setColumnGap(yoga::Style::Length value);
  void setFlexGrow(yoga::FloatOptional value);
  void setFlexShrink(yoga::FloatOptional value);
  void setFlexWrap(yoga::Wrap value);
  void setJustifyContent(yoga::Justify value);
  void setMaxHeight(yoga::Style::SizeLength value);
  void setMaxWidth(yoga::Style::SizeLength value);
  void setMinHeight(yoga::Style::SizeLength value);
  void setMinWidth(yoga::Style::SizeLength value);
  void setOverflow(yoga::Overflow value);
  void setPositionType(yoga::PositionType value);
  void setZIndex(std::optional<int> value);
  void setDirection(yoga::Direction value);
  void setBorderCurves(CascadedBorderCurves& value);
  void setBorderStyles(CascadedBorderStyles& value);
  void setPointerEvents(PointerEventsMode value);
  void setIsolation(Isolation value);
  void setCursor(Cursor value);
  void setBoxShadow(const std::vector<BoxShadow>& value);
  void setMixBlendMode(BlendMode value);
  void setBackfaceVisibility(BackfaceVisibility value);
  void setText(std::string value);
  void storeDynamic(folly::dynamic& d);
  void storeJSI(jsi::Runtime& runtime, jsi::Value& value);
  AnimatedProps get();
  void addMutation(
      AnimationMutations& mutations,
      Tag tag,
      std::shared_ptr<const ShadowNodeFamily> family,
      bool hasLayoutUpdates = false);
};

} // namespace facebook::react
