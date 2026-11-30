/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "AnimationFrame.h"
#ifdef RN_SERIALIZABLE_STATE
#include "AnimatedPropsRegistry.h"
#include "AnimatedPropsSerializer.h"
#include "BinaryAnimatedProps.h"

namespace facebook::react {
void AnimationFrame::write(
    Tag tag,
    const std::shared_ptr<const ShadowNodeFamily>& family,
    std::span<const int32_t> values,
    bool hasLayoutUpdates) {
  auto it = cold.find(tag);
  if (it != cold.end() && it->second.family != family) {
    cold.erase(it);
    it = cold.end();
  }
  if (it != cold.end() && it->second.props.rawProps) {
    auto raw = it->second.props.rawProps->toDynamic();
    mergeAnimatedRawProps(raw, decodeBinaryAnimatedProps(values));
    it->second.props.rawProps = std::make_unique<RawProps>(std::move(raw));
    it->second.hasLayoutUpdates |= hasLayoutUpdates;
    return;
  }
  records.write(tag, family, values, hasLayoutUpdates);
}
void AnimationFrame::add(AnimationMutations mutations) {
  asyncFlushSurfaces.merge(mutations.asyncFlushSurfaces);
  for (const auto& mutation : mutations.records) {
    if (auto slot = records.find(mutation.tag);
        slot && slot->family != mutation.family)
      records.removeView(mutation.tag);
    write(
        mutation.tag,
        mutation.family,
        mutation.records,
        mutation.hasLayoutUpdates);
  }
  for (auto& mutation : mutations.batch) {
    if (auto slot = records.find(mutation.tag);
        slot && slot->family != mutation.family)
      records.removeView(mutation.tag);
    auto& props = mutation.props;
    if (!props.rawProps && !props.text && props.props.empty())
      continue;
    auto& target = cold[mutation.tag];
    if (target.family != mutation.family) {
      target = {.tag = mutation.tag, .family = mutation.family};
    }
    if (props.rawProps) {
      auto raw = target.props.rawProps ? target.props.rawProps->toDynamic()
                                       : folly::dynamic::object();
      if (auto slot = records.find(mutation.tag); slot && slot->size) {
        mergeAnimatedRawProps(
            raw, decodeBinaryAnimatedProps(records.records(*slot)));
        target.hasLayoutUpdates |= slot->hasLayoutUpdates;
        records.removeView(mutation.tag);
      }
      mergeAnimatedRawProps(raw, props.rawProps->toDynamic());
      target.props.rawProps = std::make_unique<RawProps>(std::move(raw));
    }
    for (auto& prop : props.props)
      target.props.props.push_back(std::move(prop));
    if (props.text)
      target.props.text = std::move(props.text);
    target.hasLayoutUpdates |= mutation.hasLayoutUpdates;
  }
}
AnimationMutations AnimationFrame::takeMutations() {
  AnimationMutations result;
  result.asyncFlushSurfaces = std::move(asyncFlushSurfaces);
  for (const auto& slot : records.slots) {
    if (!slot.size || !records.writtenThisFrame(slot))
      continue;
    auto values = records.records(slot);
    result.records.push_back(
        {.tag = slot.tag,
         .family = slot.family,
         .records = {values.begin(), values.end()},
         .hasLayoutUpdates = slot.hasLayoutUpdates});
  }
  result.batch.reserve(cold.size());
  for (auto& [tag, mutation] : cold)
    result.batch.push_back(std::move(mutation));
  release();
  return result;
}
void AnimationFrame::reset() {
  records.reset();
  cold.clear();
  cold.rehash(0);
  asyncFlushSurfaces.clear();
  scratch.clear();
}
void AnimationFrame::release() {
  *this = AnimationFrame{};
}
bool AnimationFrame::empty() const {
  return records.empty() && cold.empty();
}
} // namespace facebook::react
#endif
