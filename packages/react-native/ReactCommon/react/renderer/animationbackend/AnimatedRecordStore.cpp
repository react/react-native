/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "AnimatedRecordStore.h"

#ifdef RN_SERIALIZABLE_STATE
#include <react/renderer/core/BinaryPropsWriter.h>

#include <algorithm>
#include <cstring>
#include <limits>
#include <utility>

namespace facebook::react {
namespace {
size_t tokenSize(std::span<const int32_t> records) {
  if (records.empty())
    return 0;
  auto tag = static_cast<BinaryPropTag>(records[0] & 0xff);
  switch (tag) {
    case BinaryPropTag::Null:
    case BinaryPropTag::Bool:
    case BinaryPropTag::Int:
    case BinaryPropTag::Float:
    case BinaryPropTag::Percent:
    case BinaryPropTag::Double:
      break;
    case BinaryPropTag::String:
    case BinaryPropTag::Raw:
    case BinaryPropTag::CompactStruct:
      if (records.size() < 2 || records[1] < 0 ||
          static_cast<size_t>(records[1]) > records.size() - 2)
        return 0;
      break;
    case BinaryPropTag::Array:
    case BinaryPropTag::Map:
    case BinaryPropTag::CompactStructArray:
      if (records.size() < 3 || records[1] < 0 || records[2] < 0 ||
          static_cast<size_t>(records[2]) > records.size() - 3)
        return 0;
      break;
    default:
      return 0;
  }
  auto size = binaryTokenSize(records.data(), 0);
  return size <= records.size() ? size : 0;
}
bool valid(std::span<const int32_t> records) {
  if (records.size() > std::numeric_limits<uint32_t>::max())
    return false;
  while (!records.empty()) {
    auto size = tokenSize(records);
    if (size == 0)
      return false;
    records = records.subspan(size);
  }
  return true;
}
bool sameLayout(std::span<const int32_t> a, std::span<const int32_t> b) {
  if (a.size() != b.size())
    return false;
  while (!a.empty()) {
    auto size = tokenSize(a);
    if (a[0] != b[0] || size != tokenSize(b))
      return false;
    auto tag = static_cast<BinaryPropTag>(a[0] & 0xff);
    if ((tag == BinaryPropTag::String || tag == BinaryPropTag::Array ||
         tag == BinaryPropTag::Map || tag == BinaryPropTag::CompactStruct ||
         tag == BinaryPropTag::CompactStructArray) &&
        a[1] != b[1])
      return false;
    a = a.subspan(size);
    b = b.subspan(size);
  }
  return true;
}
bool contains(std::span<const int32_t> records, int32_t id) {
  while (!records.empty()) {
    if ((records[0] >> 8) == id)
      return true;
    records = records.subspan(tokenSize(records));
  }
  return false;
}
size_t hashTag(int32_t tag) {
  return static_cast<uint32_t>(tag) * uint32_t{2654435761};
}
} // namespace

void AnimatedRecordStore::rebuildIndex(size_t size) {
  index_.assign(size, 0);
  for (uint32_t i = 0; i < slots.size(); ++i) {
    auto bucket = hashTag(slots[i].tag) & (index_.size() - 1);
    while (index_[bucket])
      bucket = (bucket + 1) & (index_.size() - 1);
    index_[bucket] = i + 1;
  }
}

const AnimatedRecordSlot* AnimatedRecordStore::findSlot(int32_t tag) const {
  if (index_.empty())
    return nullptr;
  auto bucket = hashTag(tag) & (index_.size() - 1);
  while (auto entry = index_[bucket]) {
    const auto& slot = slots[entry - 1];
    if (slot.tag == tag)
      return &slot;
    bucket = (bucket + 1) & (index_.size() - 1);
  }
  return nullptr;
}
const AnimatedRecordSlot* AnimatedRecordStore::find(int32_t tag) const {
  auto slot = findSlot(tag);
  return slot && writtenThisFrame(*slot) && slot->size ? slot : nullptr;
}
AnimatedRecordSlot* AnimatedRecordStore::find(int32_t tag) {
  return const_cast<AnimatedRecordSlot*>(std::as_const(*this).find(tag));
}
std::span<const int32_t> AnimatedRecordStore::records(
    const AnimatedRecordSlot& slot) const {
  return std::span<const int32_t>(ints).subspan(slot.offset, slot.size);
}
void AnimatedRecordStore::reserve(size_t viewCount, size_t recordCount) {
  if (viewCount == 0)
    return;
  slots.reserve(viewCount);
  ints.reserve(recordCount);
  size_t indexSize = 8;
  while (indexSize < viewCount * 2)
    indexSize *= 2;
  if (index_.size() < indexSize)
    rebuildIndex(indexSize);
}
void AnimatedRecordStore::write(
    int32_t tag,
    const std::shared_ptr<const ShadowNodeFamily>& family,
    std::span<const int32_t> incoming,
    bool hasLayoutUpdates) {
  if (incoming.empty() || !valid(incoming))
    return;
  auto* slot = next_ < slots.size() && slots[next_].tag == tag
      ? &slots[next_]
      : const_cast<AnimatedRecordSlot*>(findSlot(tag));
  if (!slot) {
    slots.push_back({tag, static_cast<uint32_t>(ints.size()), 0, 0, family});
    if (index_.size() < slots.size() * 2)
      rebuildIndex(std::max(size_t{8}, index_.size() * 2));
    else {
      auto bucket = hashTag(tag) & (index_.size() - 1);
      while (index_[bucket])
        bucket = (bucket + 1) & (index_.size() - 1);
      index_[bucket] = slots.size();
    }
    slot = &slots.back();
  }
  next_ = (static_cast<uint32_t>(slot - slots.data()) + 1) % slots.size();
  const auto previousSize = writtenThisFrame(*slot) ? slot->size : 0;
  auto current = writtenThisFrame(*slot) && slot->family == family
      ? records(*slot)
      : std::span<const int32_t>{};
  if (!writtenThisFrame(*slot) || slot->family != family) {
    if (slot->family != family) {
      slot->family = family;
    }
    slot->hasLayoutUpdates = false;
  }
  slot->frame = frame_;
  slot->hasLayoutUpdates |= hasLayoutUpdates;
  if (sameLayout(records(*slot), incoming)) {
    slot->size = incoming.size();
    deadInts_ = deadInts_ + previousSize - incoming.size();
    std::memcpy(
        ints.data() + slot->offset, incoming.data(), incoming.size_bytes());
    return;
  }
  size_t size = 0;
  for (auto remaining = current; !remaining.empty();) {
    auto count = tokenSize(remaining);
    if (!contains(incoming, remaining[0] >> 8))
      size += count;
    remaining = remaining.subspan(count);
  }
  for (auto remaining = incoming; !remaining.empty();) {
    auto count = tokenSize(remaining);
    if (!contains(remaining.subspan(count), remaining[0] >> 8))
      size += count;
    remaining = remaining.subspan(count);
  }
  if (slot->capacity == 0 && size == incoming.size() &&
      size <= ints.capacity() - ints.size() &&
      ints.size() <= std::numeric_limits<uint32_t>::max() - size) {
    slot->offset = ints.size();
    slot->capacity = slot->size = size;
    ints.resize(ints.size() + size);
    std::memcpy(
        ints.data() + slot->offset, incoming.data(), incoming.size_bytes());
    return;
  }
  scratch_.clear();
  scratch_.reserve(size);
  for (auto remaining = current; !remaining.empty();) {
    auto count = tokenSize(remaining);
    if (!contains(incoming, remaining[0] >> 8))
      scratch_.insert(
          scratch_.end(), remaining.begin(), remaining.begin() + count);
    remaining = remaining.subspan(count);
  }
  for (auto remaining = incoming; !remaining.empty();) {
    auto count = tokenSize(remaining);
    if (!contains(remaining.subspan(count), remaining[0] >> 8))
      scratch_.insert(
          scratch_.end(), remaining.begin(), remaining.begin() + count);
    remaining = remaining.subspan(count);
  }
  if (size > slot->capacity) {
    if (ints.size() > std::numeric_limits<uint32_t>::max() - size)
      return;
    slot->offset = ints.size();
    slot->capacity = size;
    ints.insert(ints.end(), scratch_.begin(), scratch_.end());
    deadInts_ += previousSize;
  } else {
    std::copy(scratch_.begin(), scratch_.end(), ints.begin() + slot->offset);
    deadInts_ = deadInts_ + previousSize - size;
  }
  slot->size = size;
}
void AnimatedRecordStore::remove(int32_t tag, int32_t propId) {
  auto* slot = find(tag);
  if (!slot)
    return;
  auto view = records(*slot);
  size_t kept = 0;
  for (size_t i = 0; i < view.size();) {
    auto count = tokenSize(view.subspan(i));
    if ((view[i] >> 8) != propId) {
      std::memmove(
          ints.data() + slot->offset + kept,
          view.data() + i,
          count * sizeof(int32_t));
      kept += count;
    }
    i += count;
  }
  deadInts_ += slot->size - kept;
  slot->size = kept;
}
size_t AnimatedRecordStore::liveInts() const {
  return ints.size() - deadInts_;
}
void AnimatedRecordStore::boundCapacity() {
  auto live = liveInts();
  if (ints.capacity() > live * 2)
    compact();
  size_t largest = 0;
  for (const auto& slot : slots)
    largest = std::max(largest, size_t(slot.size));
  if (scratch_.capacity() > largest)
    std::vector<int32_t>().swap(scratch_);
}
void AnimatedRecordStore::compact() {
  std::erase_if(slots, [this](const auto& slot) {
    return !writtenThisFrame(slot) || !slot.size;
  });
  if (slots.empty()) {
    release();
    return;
  }
  size_t live = 0;
  for (const auto& slot : slots)
    live += slot.size;
  std::vector<int32_t> compacted;
  compacted.reserve(live);
  for (auto& slot : slots) {
    auto view = records(slot);
    auto offset = compacted.size();
    compacted.insert(compacted.end(), view.begin(), view.end());
    slot.offset = offset;
    slot.capacity = slot.size;
  }
  ints.swap(compacted);
  std::vector<AnimatedRecordSlot>(slots).swap(slots);
  size_t indexSize = 8;
  while (indexSize < slots.size() * 2)
    indexSize *= 2;
  std::vector<uint32_t>().swap(index_);
  rebuildIndex(indexSize);
  next_ = 0;
  deadInts_ = 0;
  std::vector<int32_t>().swap(scratch_);
}
void AnimatedRecordStore::removeView(int32_t tag) {
  if (auto* slot = find(tag)) {
    deadInts_ += slot->size;
    slot->size = 0;
    slot->family.reset();
    slot->hasLayoutUpdates = false;
  }
}
void AnimatedRecordStore::reset() {
  next_ = 0;
  deadInts_ = ints.size();
  ++frame_;
}
void AnimatedRecordStore::finishFrame() {
  auto removed = std::erase_if(slots, [this](const auto& slot) {
    return !writtenThisFrame(slot) || !slot.size;
  });
  if (slots.empty()) {
    release();
    return;
  }
  if (removed) {
    compact();
    return;
  }
  if (slots.capacity() > 2 * slots.size())
    std::vector<AnimatedRecordSlot>(slots).swap(slots);
  if (index_.size() > 4 * slots.size()) {
    size_t size = 8;
    while (size < slots.size() * 2)
      size *= 2;
    std::vector<uint32_t>().swap(index_);
    rebuildIndex(size);
  }
  boundCapacity();
}
void AnimatedRecordStore::release() {
  *this = AnimatedRecordStore{};
}
size_t AnimatedRecordStore::retainedBytes() const {
  return ints.capacity() * sizeof(int32_t) +
      slots.capacity() * sizeof(AnimatedRecordSlot) +
      index_.capacity() * sizeof(uint32_t) +
      scratch_.capacity() * sizeof(int32_t);
}
bool AnimatedRecordStore::empty() const {
  return liveInts() == 0;
}
} // namespace facebook::react
#endif
