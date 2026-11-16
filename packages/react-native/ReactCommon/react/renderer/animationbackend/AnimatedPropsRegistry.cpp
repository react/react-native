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
      auto& surfaceContext = contextIt->second;
      surfaceContext.pendingFamilies.insert(mutation.family);
      if (auto it = surfaceContext.pendingMap.find(mutation.tag);
          it != surfaceContext.pendingMap.end() && it->second->rawProps)
        removeRawAnimatedProps(*it->second->rawProps, mutation.records);
      mergeBinaryAnimatedProps(
          surfaceContext.pendingRecords[mutation.tag], mutation.records);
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
        it = pendingMap.insert_or_assign(tag, std::make_unique<PropsSnapshot>())
                 .first;
      }
      auto& snapshot = it->second;
#ifdef RN_SERIALIZABLE_STATE
      if (auto records = surfaceContext.pendingRecords.find(tag);
          records != surfaceContext.pendingRecords.end() &&
          animatedProps.rawProps)
        removeBinaryAnimatedProps(
            records->second, animatedProps.rawProps->toDynamic());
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

namespace {
std::shared_ptr<PropsSnapshot> copySnapshot(const PropsSnapshot& source) {
  return std::make_shared<PropsSnapshot>(PropsSnapshot{
      .props = source.props ? std::make_unique<BaseViewProps>(*source.props)
                            : nullptr,
      .propNames = source.propNames,
      .rawProps = source.rawProps
          ? std::make_unique<folly::dynamic>(*source.rawProps)
          : nullptr,
      .text = source.text});
}
} // namespace

std::shared_ptr<const SurfaceSnapshot> AnimatedPropsRegistry::getMap(
    SurfaceId surfaceId) {
  auto lock = std::lock_guard(mutex_);
  auto it = surfaceContexts_.find(surfaceId);
  if (it == surfaceContexts_.end()) {
    return nullptr;
  }
  auto& context = it->second;
  if (context.pendingMap.empty()
#ifdef RN_SERIALIZABLE_STATE
      && context.pendingRecords.empty()
#endif
  ) {
    return context.committed;
  }

  auto next = context.committed
      ? std::make_shared<SurfaceSnapshot>(*context.committed)
      : std::make_shared<SurfaceSnapshot>();
  next->families.insert(
      context.pendingFamilies.begin(), context.pendingFamilies.end());
#ifdef RN_SERIALIZABLE_STATE
  for (auto& [tag, records] : context.pendingRecords) {
    if (auto current = next->map.find(tag);
        current != next->map.end() && current->second->rawProps) {
      auto snapshot = copySnapshot(*current->second);
      removeRawAnimatedProps(*snapshot->rawProps, records);
      current->second = std::move(snapshot);
    }
    mergeBinaryAnimatedProps(next->records[tag], records);
  }
#endif
  for (auto& [tag, pending] : context.pendingMap) {
#ifdef RN_SERIALIZABLE_STATE
    if (auto records = next->records.find(tag);
        records != next->records.end() && pending->rawProps)
      removeBinaryAnimatedProps(records->second, *pending->rawProps);
#endif
    auto currentIt = next->map.find(tag);
    if (currentIt == next->map.end()) {
      next->map.emplace(tag, std::move(pending));
      continue;
    }
    auto snapshot = copySnapshot(*currentIt->second);
    if (pending->rawProps) {
      if (snapshot->rawProps) {
        mergeAnimatedRawProps(*snapshot->rawProps, *pending->rawProps);
      } else {
        snapshot->rawProps = std::move(pending->rawProps);
      }
    }
    if (pending->text) {
      snapshot->text = std::move(pending->text);
    }
    if (!snapshot->props) {
      snapshot->props = std::move(pending->props);
      snapshot->propNames = std::move(pending->propNames);
    } else {
      for (const auto& propName : pending->propNames) {
        snapshot->propNames.insert(propName);
        updateProp(propName, *snapshot->props, *pending);
      }
    }
    currentIt->second = std::move(snapshot);
  }
  context.pendingMap.clear();
  context.pendingFamilies.clear();
#ifdef RN_SERIALIZABLE_STATE
  context.pendingRecords.clear();
#endif
  context.committed = std::move(next);
  return context.committed;
}

void AnimatedPropsRegistry::clear(SurfaceId surfaceId) {
  auto lock = std::lock_guard(mutex_);
  if (auto it = surfaceContexts_.find(surfaceId);
      it != surfaceContexts_.end()) {
    it->second.committed.reset();
  }
}

void AnimatedPropsRegistry::clearOnSurfaceStop(SurfaceId surfaceId) {
  auto lock = std::lock_guard(mutex_);
  surfaceContexts_.erase(surfaceId);
}

} // namespace facebook::react
