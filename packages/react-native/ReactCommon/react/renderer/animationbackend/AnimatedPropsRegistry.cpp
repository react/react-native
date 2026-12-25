/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "AnimatedPropsRegistry.h"
#include <react/debug/react_native_assert.h>
#include <react/renderer/core/PropsParserContext.h>
#include <algorithm>
#include <cstring>
#include "AnimatedProps.h"

#include <react/renderer/components/view/conversions.h>
#include <react/renderer/core/RawValue.h>

namespace facebook::react {

void mergeAnimatedRawProps(
    folly::dynamic& target,
    const folly::dynamic& source) {
  if (!target.isObject() || !source.isObject()) {
    target = source;
    return;
  }
  for (const auto& [key, value] : source.items()) {
    target[key] = value;
  }
}

std::shared_ptr<const std::vector<std::shared_ptr<const ShadowNode>>>
childrenWithText(
    const ShadowNode& shadowNode,
    const ShadowNodeFragment& fragment,
    const std::string& text) {
  const auto& children =
      fragment.children ? *fragment.children : shadowNode.getChildren();
  const auto rawText =
      std::find_if(children.begin(), children.end(), [](const auto& child) {
        return std::strcmp(child->getComponentName(), "RawText") == 0;
      });
  if (rawText == children.end()) {
    return fragment.children;
  }

  const auto& rawTextNode = **rawText;
  PropsParserContext propsParserContext{
      rawTextNode.getSurfaceId(), *rawTextNode.getContextContainer()};
  auto newProps = rawTextNode.getComponentDescriptor().cloneProps(
      propsParserContext,
      rawTextNode.getProps(),
      RawProps(folly::dynamic::object("text", text)));

  auto newChildren =
      std::make_shared<std::vector<std::shared_ptr<const ShadowNode>>>(
          children);
  (*newChildren)[std::distance(children.begin(), rawText)] =
      rawTextNode.clone({.props = newProps});
  return newChildren;
}

void AnimatedPropsRegistry::update(
    const std::vector<AnimationMutations>& batches) {
  auto lock = std::lock_guard(mutex_);
  for (const auto& mutations : batches) {
    for (const auto& mutation : mutations.batch) {
      const auto& family = mutation.family;
      react_native_assert(family != nullptr);
      auto contextIt = surfaceContexts_.find(family->getSurfaceId());
      if (contextIt == surfaceContexts_.end()) {
        continue;
      }
      auto& surfaceContext = contextIt->second;
      auto& pendingMap = surfaceContext.pendingMap;
      surfaceContext.pendingFamilies.insert(family);
      const auto tag = mutation.tag;
      const auto& animatedProps = mutation.props;
      auto it = pendingMap.find(tag);
      if (it == pendingMap.end()) {
        it = pendingMap.insert_or_assign(tag, std::make_shared<PropsSnapshot>())
                 .first;
      }
      auto& snapshot = it->second;
      if (animatedProps.rawProps) {
        const auto& newRawProps = *animatedProps.rawProps;
        auto& currentRawProps = snapshot->rawProps;

        if (currentRawProps) {
          if (const auto* dynamic = newRawProps.getDynamic()) {
            mergeAnimatedRawProps(*currentRawProps, *dynamic);
          } else {
            mergeAnimatedRawProps(*currentRawProps, newRawProps.toDynamic());
          }
        } else {
          currentRawProps =
              std::make_unique<folly::dynamic>(newRawProps.toDynamic());
        }
      }
      if (animatedProps.text) {
        snapshot->text = animatedProps.text;
      }
      if (!animatedProps.props.empty() && !snapshot->props) {
        snapshot->props = std::make_unique<BaseViewProps>();
      }
      for (const auto& animatedProp : animatedProps.props) {
        snapshot->propNames.insert(animatedProp->propName);
        cloneProp(*snapshot->props, *animatedProp);
      }
    }
  }
}

void AnimatedPropsRegistry::initializeSurface(SurfaceId surfaceId) {
  auto lock = std::lock_guard(mutex_);
  surfaceContexts_.try_emplace(surfaceId);
}

std::pair<std::shared_ptr<const FamilySet>, std::shared_ptr<const SnapshotMap>>
AnimatedPropsRegistry::getMap(SurfaceId surfaceId) {
  auto lock = std::lock_guard(mutex_);
  auto& surfaceContext = surfaceContexts_[surfaceId];
  auto& pendingMap = surfaceContext.pendingMap;
  auto& map = surfaceContext.map;
  auto& pendingFamilies = surfaceContext.pendingFamilies;
  auto& families = surfaceContext.families;

  if (!pendingFamilies.empty()) {
    auto nextFamilies = families ? std::make_shared<FamilySet>(*families)
                                 : std::make_shared<FamilySet>();
    nextFamilies->merge(pendingFamilies);
    pendingFamilies.clear();
    families = std::move(nextFamilies);
  }
  if (!pendingMap.empty()) {
    auto nextMap = map ? std::make_shared<SnapshotMap>(*map)
                       : std::make_shared<SnapshotMap>();
    for (auto& [tag, propsSnapshot] : pendingMap) {
      auto currentIt = nextMap->find(tag);
      if (currentIt == nextMap->end()) {
        nextMap->insert_or_assign(tag, std::move(propsSnapshot));
      } else {
        const auto& currentSnapshot = currentIt->second;
        auto merged = std::make_shared<PropsSnapshot>();
        if (currentSnapshot->rawProps) {
          merged->rawProps =
              std::make_unique<folly::dynamic>(*currentSnapshot->rawProps);
        }
        if (propsSnapshot->rawProps) {
          if (merged->rawProps) {
            mergeAnimatedRawProps(*merged->rawProps, *propsSnapshot->rawProps);
          } else {
            merged->rawProps = std::move(propsSnapshot->rawProps);
          }
        }
        if (propsSnapshot->text) {
          merged->text = std::move(propsSnapshot->text);
        } else {
          merged->text = currentSnapshot->text;
        }
        if (!currentSnapshot->props) {
          merged->props = std::move(propsSnapshot->props);
          merged->propNames = std::move(propsSnapshot->propNames);
        } else {
          merged->props =
              std::make_unique<BaseViewProps>(*currentSnapshot->props);
          merged->propNames = currentSnapshot->propNames;
          for (auto& propName : propsSnapshot->propNames) {
            merged->propNames.insert(propName);
            updateProp(propName, *merged->props, *propsSnapshot);
          }
        }
        currentIt->second = std::move(merged);
      }
    }
    pendingMap.clear();
    map = std::move(nextMap);
  }

  return {families, map};
}

namespace {

struct AnimatedTransform {
  std::optional<Transform> transform;
  std::optional<TransformOrigin> transformOrigin;
  std::optional<folly::dynamic> rawTransform;
  std::optional<folly::dynamic> rawTransformOrigin;

  // Called with the newest snapshot first, so the first value found wins.
  void collect(const PropsSnapshot& snapshot) {
    if (snapshot.props) {
      if (!transform && snapshot.propNames.contains(TRANSFORM)) {
        transform = snapshot.props->transform;
      }
      if (!transformOrigin && snapshot.propNames.contains(TRANSFORM_ORIGIN)) {
        transformOrigin = snapshot.props->transformOrigin;
      }
    }
    if (snapshot.rawProps && snapshot.rawProps->isObject()) {
      if (const auto* value = snapshot.rawProps->get_ptr("transform");
          !rawTransform && value != nullptr) {
        rawTransform = *value;
      }
      if (const auto* value = snapshot.rawProps->get_ptr("transformOrigin");
          !rawTransformOrigin && value != nullptr) {
        rawTransformOrigin = *value;
      }
    }
  }
};

// A null raw value resets the prop to its default, like on commit.
template <typename T>
T parseRawValue(
    const ShadowNode& shadowNode,
    const ContextContainer& contextContainer,
    const folly::dynamic& raw) {
  auto result = T{};
  if (!raw.isNull()) {
    fromRawValue(
        PropsParserContext{shadowNode.getSurfaceId(), contextContainer},
        RawValue(raw),
        result);
  }
  return result;
}

} // namespace

std::optional<Transform> AnimatedPropsRegistry::getTransformOverride(
    const LayoutableShadowNode& shadowNode) const {
  auto animated = AnimatedTransform{};
  {
    auto lock = std::lock_guard(mutex_);
    auto contextIt = surfaceContexts_.find(shadowNode.getSurfaceId());
    if (contextIt == surfaceContexts_.end()) {
      return std::nullopt;
    }
    const auto& surfaceContext = contextIt->second;
    const auto tag = shadowNode.getTag();
    if (auto it = surfaceContext.pendingMap.find(tag);
        it != surfaceContext.pendingMap.end()) {
      animated.collect(*it->second);
    }
    if (surfaceContext.map) {
      if (auto it = surfaceContext.map->find(tag);
          it != surfaceContext.map->end()) {
        animated.collect(*it->second);
      }
    }
  }

  // Raw values can only be parsed with a ContextContainer, which a node may
  // lack (e.g. in tests). Without one, the committed values are used instead.
  const auto contextContainer = shadowNode.getContextContainer();
  if (contextContainer == nullptr) {
    animated.rawTransform.reset();
    animated.rawTransformOrigin.reset();
  }

  if (!animated.transform && !animated.rawTransform &&
      !animated.transformOrigin && !animated.rawTransformOrigin) {
    return std::nullopt;
  }

  // The commit hook applies the raw props first and the typed props over
  // them, so a typed value wins.
  const auto* viewProps =
      dynamic_cast<const BaseViewProps*>(shadowNode.getProps().get());

  auto transform = animated.transform ? std::move(*animated.transform)
      : animated.rawTransform
      ? parseRawValue<Transform>(
            shadowNode, *contextContainer, *animated.rawTransform)
      : viewProps != nullptr ? viewProps->transform
                             : Transform{};
  auto transformOrigin = animated.transformOrigin ? *animated.transformOrigin
      : animated.rawTransformOrigin
      ? parseRawValue<TransformOrigin>(
            shadowNode, *contextContainer, *animated.rawTransformOrigin)
      : viewProps != nullptr ? viewProps->transformOrigin
                             : TransformOrigin{};

  return BaseViewProps::resolveTransform(
      shadowNode.getLayoutMetrics().frame.size, transform, transformOrigin);
}

void AnimatedPropsRegistry::clear(SurfaceId surfaceId) {
  auto lock = std::lock_guard(mutex_);
  if (auto it = surfaceContexts_.find(surfaceId);
      it != surfaceContexts_.end()) {
    auto& surfaceContext = it->second;
    surfaceContext.families.reset();
    surfaceContext.map.reset();
  }
}

namespace {

std::shared_ptr<PropsSnapshot> withReleasedProps(
    const PropsSnapshot& snapshot,
    const folly::dynamic& releasedProps) {
  auto result = std::make_shared<PropsSnapshot>();
  result->rawProps = snapshot.rawProps
      ? std::make_unique<folly::dynamic>(*snapshot.rawProps)
      : std::make_unique<folly::dynamic>(folly::dynamic::object());
  for (const auto& [key, value] : releasedProps.items()) {
    (*result->rawProps)[key] = value;
  }
  // Animated only writes raw props; typed props are kept.
  if (snapshot.props) {
    result->props = std::make_unique<BaseViewProps>(*snapshot.props);
  }
  result->propNames = snapshot.propNames;
  result->text = snapshot.text;
  return result;
}

} // namespace

void AnimatedPropsRegistry::releaseProps(
    const std::shared_ptr<const ShadowNodeFamily>& family,
    const folly::dynamic& props) {
  auto lock = std::lock_guard(mutex_);
  const auto tag = family->getTag();
  auto contextIt = surfaceContexts_.find(family->getSurfaceId());
  if (contextIt == surfaceContexts_.end()) {
    return;
  }
  auto& surfaceContext = contextIt->second;
  auto& releasedPropNames = surfaceContext.releasedPropNames[tag];
  for (const auto& [key, _] : props.items()) {
    releasedPropNames.insert(key.asString());
  }
  bool found = false;
  if (auto it = surfaceContext.pendingMap.find(tag);
      it != surfaceContext.pendingMap.end()) {
    it->second = withReleasedProps(*it->second, props);
    found = true;
  }
  if (surfaceContext.map) {
    if (auto it = surfaceContext.map->find(tag);
        it != surfaceContext.map->end()) {
      auto nextMap = std::make_shared<SnapshotMap>(*surfaceContext.map);
      (*nextMap)[tag] = withReleasedProps(*it->second, props);
      surfaceContext.map = std::move(nextMap);
      found = true;
    }
  }
  if (!found) {
    // The animated values were already committed and dropped; commit React's.
    surfaceContext.pendingMap[tag] = withReleasedProps(PropsSnapshot{}, props);
    surfaceContext.pendingFamilies.insert(family);
  }
}

void AnimatedPropsRegistry::dropReleasedProps(
    std::vector<AnimationMutations>& batches) {
  auto lock = std::lock_guard(mutex_);
  for (auto& mutations : batches) {
    auto& batch = mutations.batch;
    for (auto& mutation : batch) {
      if (!mutation.family || !mutation.props.rawProps) {
        continue;
      }
      auto contextIt = surfaceContexts_.find(mutation.family->getSurfaceId());
      if (contextIt == surfaceContexts_.end()) {
        continue;
      }
      const auto& releasedByTag = contextIt->second.releasedPropNames;
      auto releasedIt = releasedByTag.find(mutation.tag);
      if (releasedIt == releasedByTag.end()) {
        continue;
      }
      const auto& rawProps = *mutation.props.rawProps;
      auto props = rawProps.getDynamic() != nullptr ? *rawProps.getDynamic()
                                                    : rawProps.toDynamic();
      if (!props.isObject()) {
        continue;
      }
      bool dropped = false;
      for (const auto& propName : releasedIt->second) {
        if (props.erase(propName) != 0) {
          dropped = true;
        }
      }
      if (dropped) {
        mutation.props.rawProps = props.empty()
            ? nullptr
            : std::make_unique<RawProps>(std::move(props));
      }
    }
    batch.erase(
        std::remove_if(
            batch.begin(),
            batch.end(),
            [](const AnimationMutation& mutation) {
              return !mutation.props.rawProps && mutation.props.props.empty() &&
                  !mutation.props.text;
            }),
        batch.end());
  }
}

void AnimatedPropsRegistry::onAnimatedNodeDisconnected(
    const std::shared_ptr<const ShadowNodeFamily>& family) {
  auto lock = std::lock_guard(mutex_);
  auto contextIt = surfaceContexts_.find(family->getSurfaceId());
  if (contextIt != surfaceContexts_.end()) {
    contextIt->second.releasedPropNames.erase(family->getTag());
  }
}

void AnimatedPropsRegistry::clearOnSurfaceStop(SurfaceId surfaceId) {
  auto lock = std::lock_guard(mutex_);
  surfaceContexts_.erase(surfaceId);
}

} // namespace facebook::react
