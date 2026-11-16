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
#ifdef RN_SERIALIZABLE_STATE
#include "BinaryAnimatedProps.h"
#endif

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
#ifdef RN_SERIALIZABLE_STATE
    for (const auto& mutation : mutations.records) {
      auto contextIt = surfaceContexts_.find(mutation.family->getSurfaceId());
      if (contextIt == surfaceContexts_.end()) {
        continue;
      }
      auto& context = contextIt->second;
      context.pendingFamilies.insert(mutation.family);
      auto& pending = context.pendingMap[mutation.tag];
      if (!pending) {
        pending = std::make_shared<PropsSnapshot>();
      }
      if (pending->rawProps) {
        removeRawAnimatedProps(*pending->rawProps, mutation.records);
      }
      mergeBinaryAnimatedProps(pending->records, mutation.records);
    }
#endif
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
#ifdef RN_SERIALIZABLE_STATE
      if (animatedProps.rawProps && !snapshot->records.empty()) {
        removeBinaryAnimatedProps(
            snapshot->records, animatedProps.rawProps->toDynamic());
      }
#endif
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
  auto& [pendingMap, map, pendingFamilies, families] =
      surfaceContexts_[surfaceId];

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
#ifdef RN_SERIALIZABLE_STATE
        merged->records = currentSnapshot->records;
        if (merged->rawProps) {
          removeRawAnimatedProps(*merged->rawProps, propsSnapshot->records);
        }
        mergeBinaryAnimatedProps(merged->records, propsSnapshot->records);
        if (propsSnapshot->rawProps) {
          removeBinaryAnimatedProps(merged->records, *propsSnapshot->rawProps);
        }
#endif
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

void AnimatedPropsRegistry::clear(SurfaceId surfaceId) {
  auto lock = std::lock_guard(mutex_);
  if (auto it = surfaceContexts_.find(surfaceId);
      it != surfaceContexts_.end()) {
    auto& surfaceContext = it->second;
    surfaceContext.families.reset();
    surfaceContext.map.reset();
  }
}

void AnimatedPropsRegistry::clearOnSurfaceStop(SurfaceId surfaceId) {
  auto lock = std::lock_guard(mutex_);
  surfaceContexts_.erase(surfaceId);
}

} // namespace facebook::react
