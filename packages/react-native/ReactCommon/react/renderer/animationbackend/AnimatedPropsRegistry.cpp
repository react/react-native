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
#include "AnimationFrame.h"
#include "BinaryAnimatedProps.h"
#endif

namespace facebook::react {

#ifdef RN_SERIALIZABLE_STATE
namespace {
void reservePendingRecords(
    AnimatedRecordStore& store,
    SurfaceId surfaceId,
    const std::vector<AnimationMutations>& batches) {
  if (!store.empty())
    return;
  size_t views = 0;
  size_t ints = 0;
  for (const auto& mutations : batches)
    for (const auto& mutation : mutations.records)
      if (mutation.family->getSurfaceId() == surfaceId) {
        ++views;
        ints += mutation.records.size();
      }
  store.reserve(views, ints);
}
void reservePendingRecords(
    AnimatedRecordStore& store,
    SurfaceId surfaceId,
    const AnimationFrame& frame) {
  if (!store.empty())
    return;
  size_t views = 0;
  size_t ints = 0;
  for (const auto& slot : frame.records.slots)
    if (frame.records.writtenThisFrame(slot) && slot.size &&
        slot.family->getSurfaceId() == surfaceId) {
      ++views;
      ints += slot.size;
    }
  store.reserve(views, ints);
}
} // namespace
#endif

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
#ifdef RN_SERIALIZABLE_STATE
  const bool binary = useBinaryAnimatedProps();
  auto now = binary ? std::chrono::steady_clock::now()
                    : std::chrono::steady_clock::time_point{};
  if (binary)
    for (auto& [surfaceId, context] : surfaceContexts_)
      reservePendingRecords(context.pendingRecords, surfaceId, batches);
#endif
  for (const auto& mutations : batches) {
#ifdef RN_SERIALIZABLE_STATE
    if (binary) {
      const AnimatedProps noProps;
      for (const auto& mutation : mutations.records) {
        auto contextIt = surfaceContexts_.find(mutation.family->getSurfaceId());
        if (contextIt != surfaceContexts_.end())
          updateRecords(
              contextIt->second,
              mutation.tag,
              mutation.family,
              noProps,
              mutation.records,
              now);
      }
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
#ifdef RN_SERIALIZABLE_STATE
      if (binary) {
        updateRecords(
            surfaceContext, mutation.tag, family, mutation.props, {}, now);
        continue;
      }
#endif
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
#ifdef RN_SERIALIZABLE_STATE
  if (binary) {
    for (auto& [surfaceId, context] : surfaceContexts_) {
      context.pendingRecords.finishFrame();
    }
  }
#endif
}

void AnimatedPropsRegistry::initializeSurface(SurfaceId surfaceId) {
  auto lock = std::lock_guard(mutex_);
  surfaceContexts_.try_emplace(surfaceId);
}

namespace {
std::shared_ptr<PropsSnapshot> copySnapshot(const PropsSnapshot& source) {
  auto copy = std::make_shared<PropsSnapshot>();
  if (source.props)
    copy->props = std::make_unique<BaseViewProps>(*source.props);
  copy->propNames = source.propNames;
  if (source.rawProps)
    copy->rawProps = std::make_unique<folly::dynamic>(*source.rawProps);
  copy->text = source.text;
  return copy;
}
void mergeSnapshot(PropsSnapshot& target, PropsSnapshot& source) {
  if (source.rawProps) {
    if (target.rawProps)
      mergeAnimatedRawProps(*target.rawProps, *source.rawProps);
    else
      target.rawProps = std::move(source.rawProps);
  }
  if (source.text)
    target.text = std::move(source.text);
  if (!target.props) {
    target.props = std::move(source.props);
    target.propNames = std::move(source.propNames);
  } else {
    for (auto name : source.propNames) {
      target.propNames.insert(name);
      updateProp(name, *target.props, source);
    }
  }
}
} // namespace

std::pair<std::shared_ptr<const FamilySet>, std::shared_ptr<const SnapshotMap>>
AnimatedPropsRegistry::getMap(SurfaceId surfaceId) {
  auto lock = std::lock_guard(mutex_);
  auto& context = surfaceContexts_[surfaceId];
  auto& pendingMap = context.pendingMap;
  auto& map = context.map;
  auto& pendingFamilies = context.pendingFamilies;
  auto& families = context.families;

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
        auto merged = copySnapshot(*currentIt->second);
        mergeSnapshot(*merged, *propsSnapshot);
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
#ifdef RN_SERIALIZABLE_STATE
    surfaceContext.committedRecords.reset();
#endif
  }
}

void AnimatedPropsRegistry::clearOnSurfaceStop(SurfaceId surfaceId) {
  auto lock = std::lock_guard(mutex_);
  surfaceContexts_.erase(surfaceId);
}

#ifdef RN_SERIALIZABLE_STATE
namespace {
void removeRecordsForRaw(
    AnimatedRecordStore& store,
    Tag tag,
    const folly::dynamic& raw) {
  for (const auto& [name, value] : raw.items()) {
    const auto& ids = binaryAnimatedPropIds();
    auto it = ids.find(name.getString());
    if (it != ids.end())
      store.remove(tag, static_cast<int32_t>(it->second));
  }
}
void removeRawForRecords(
    folly::dynamic& raw,
    std::span<const int32_t> records) {
  for (size_t i = 0; i < records.size();
       i += binaryTokenSize(records.data(), i)) {
    auto name = viewPropName(records[i] >> 8).name;
    raw.erase(folly::StringPiece(name.data(), name.size()));
  }
}
} // namespace
void AnimatedPropsRegistry::updateRecords(
    SurfaceContext& context,
    Tag tag,
    const std::shared_ptr<const ShadowNodeFamily>& family,
    const AnimatedProps& props,
    std::span<const int32_t> records,
    std::chrono::steady_clock::time_point now) {
  context.idleDeadline = now + std::chrono::seconds(1);
  if (auto slot = context.pendingRecords.find(tag);
      slot && slot->family != family)
    context.pendingRecords.removeView(tag);
  auto cold = context.pendingMap.find(tag);
  if (cold != context.pendingMap.end() &&
      context.pendingMapFamilies.at(tag) != family) {
    context.pendingMap.erase(cold);
    cold = context.pendingMap.end();
  }
  if (!records.empty()) {
    context.pendingRecords.write(tag, family, records);
    if (cold != context.pendingMap.end() && cold->second->rawProps)
      removeRawForRecords(*cold->second->rawProps, records);
  }
  if (!props.rawProps && !props.text && props.props.empty())
    return;
  if (cold == context.pendingMap.end()) {
    cold = context.pendingMap.emplace(tag, std::make_shared<PropsSnapshot>())
               .first;
    context.pendingMapFamilies.insert_or_assign(tag, family);
  }
  auto& snapshot = *cold->second;
  if (props.rawProps) {
    auto raw = props.rawProps->toDynamic();
    removeRecordsForRaw(context.pendingRecords, tag, raw);
    if (snapshot.rawProps)
      mergeAnimatedRawProps(*snapshot.rawProps, raw);
    else
      snapshot.rawProps = std::make_unique<folly::dynamic>(std::move(raw));
  }
  if (props.text)
    snapshot.text = props.text;
  if (!props.props.empty() && !snapshot.props)
    snapshot.props = std::make_unique<BaseViewProps>();
  for (const auto& prop : props.props) {
    snapshot.propNames.insert(prop->propName);
    cloneProp(*snapshot.props, *prop);
  }
}
void AnimatedPropsRegistry::update(const AnimationFrame& frame) {
  auto lock = std::lock_guard(mutex_);
  auto now = std::chrono::steady_clock::now();
  const AnimatedProps emptyProps;
  for (auto& [surfaceId, context] : surfaceContexts_)
    reservePendingRecords(context.pendingRecords, surfaceId, frame);
  for (const auto& slot : frame.records.slots) {
    if (!frame.records.writtenThisFrame(slot) || !slot.size)
      continue;
    auto it = surfaceContexts_.find(slot.family->getSurfaceId());
    if (it != surfaceContexts_.end())
      updateRecords(
          it->second,
          slot.tag,
          slot.family,
          emptyProps,
          frame.records.records(slot),
          now);
  }
  for (const auto& [tag, mutation] : frame.cold) {
    auto it = surfaceContexts_.find(mutation.family->getSurfaceId());
    if (it != surfaceContexts_.end())
      updateRecords(it->second, tag, mutation.family, mutation.props, {}, now);
  }
  for (auto& [surfaceId, context] : surfaceContexts_)
    context.pendingRecords.finishFrame();
}
std::shared_ptr<const RecordSurfaceSnapshot>
AnimatedPropsRegistry::snapshotForReplay(SurfaceId surfaceId) {
  auto lock = std::lock_guard(mutex_);
  auto it = surfaceContexts_.find(surfaceId);
  if (it == surfaceContexts_.end())
    return nullptr;
  auto& context = it->second;
  if (context.pendingMap.empty() && context.pendingRecords.empty())
    return context.committedRecords;
  context.pendingRecords.finishFrame();
  std::shared_ptr<RecordSurfaceSnapshot> next;
  if (context.committedRecords) {
    next = context.committedRecords.use_count() == 1
        ? std::move(context.committedRecords)
        : std::make_shared<RecordSurfaceSnapshot>(*context.committedRecords);
  }
  if (!next)
    next = std::make_shared<RecordSurfaceSnapshot>();
  for (auto& [tag, pending] : context.pendingMap) {
    if (auto old = next->records.find(tag);
        old && old->family != context.pendingMapFamilies.at(tag))
      next->records.removeView(tag);
    if (pending->rawProps)
      removeRecordsForRaw(next->records, tag, *pending->rawProps);
  }
  for (const auto& slot : context.pendingRecords.slots) {
    if (!slot.size)
      continue;
    if (auto cold = next->map.find(slot.tag); cold != next->map.end()) {
      if (next->mapFamilies.at(slot.tag) != slot.family) {
        next->map.erase(cold);
        next->mapFamilies.erase(slot.tag);
      } else if (cold->second->rawProps) {
        auto snapshot = copySnapshot(*cold->second);
        removeRawForRecords(
            *snapshot->rawProps, context.pendingRecords.records(slot));
        cold->second = std::move(snapshot);
      }
    }
  }
  if (next->records.empty()) {
    std::swap(context.pendingRecords, next->records);
  } else {
    for (const auto& slot : context.pendingRecords.slots)
      if (slot.size)
        next->records.write(
            slot.tag, slot.family, context.pendingRecords.records(slot));
  }
  context.pendingRecords.release();
  for (auto& [tag, pending] : context.pendingMap) {
    const auto& family = context.pendingMapFamilies.at(tag);
    auto current = next->map.find(tag);
    if (current == next->map.end() || next->mapFamilies.at(tag) != family) {
      next->map.insert_or_assign(tag, std::move(pending));
      next->mapFamilies.insert_or_assign(tag, family);
    } else {
      auto snapshot = copySnapshot(*current->second);
      mergeSnapshot(*snapshot, *pending);
      current->second = std::move(snapshot);
    }
  }
  context.pendingMap.clear();
  context.pendingMapFamilies.clear();
  next->records.finishFrame();
  size_t familyCount = 0;
  bool sameFamilies = true;
  for (const auto& slot : next->records.slots) {
    if (!slot.size)
      continue;
    ++familyCount;
    sameFamilies &= next->families.contains(slot.family);
  }
  for (const auto& [tag, family] : next->mapFamilies) {
    auto slot = next->records.find(tag);
    if (!slot || slot->family != family)
      ++familyCount;
    sameFamilies &= next->families.contains(family);
  }
  if (!sameFamilies || next->families.size() != familyCount) {
    FamilySet families;
    families.reserve(familyCount);
    for (const auto& slot : next->records.slots)
      if (slot.size)
        families.insert(slot.family);
    for (const auto& [tag, family] : next->mapFamilies)
      families.insert(family);
    next->families = std::move(families);
  }
  context.committedRecords = std::move(next);
  return context.committedRecords;
}
bool AnimatedPropsRegistry::advanceFrame(
    std::chrono::steady_clock::time_point now) {
  auto lock = std::lock_guard(mutex_);
  bool retained = false;
  for (auto& [surfaceId, context] : surfaceContexts_) {
    if (context.idleDeadline == std::chrono::steady_clock::time_point{})
      continue;
    if (now < context.idleDeadline) {
      retained = true;
      continue;
    }
    context.idleDeadline = {};
    context.pendingRecords.compact();
    if (context.committedRecords && context.committedRecords.use_count() == 1) {
      auto& snapshot = *context.committedRecords;
      snapshot.records.compact();
    }
  }
  return retained;
}
void AnimatedPropsRegistry::animationsStopped() {
  advanceFrame(std::chrono::steady_clock::time_point::max());
}
#endif

} // namespace facebook::react
