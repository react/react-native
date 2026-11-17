/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#ifdef RN_SERIALIZABLE_STATE
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace facebook::react {
class ShadowNodeFamily;

struct AnimatedRecordSlot {
  int32_t tag;
  uint32_t offset;
  uint32_t size;
  uint32_t capacity;
  std::shared_ptr<const ShadowNodeFamily> family;
  bool hasLayoutUpdates{false};
  uint64_t frame{0};
};

class AnimatedRecordStore {
 public:
  std::vector<int32_t> ints;
  std::vector<AnimatedRecordSlot> slots;

  void reserve(size_t viewCount, size_t recordCount);
  void write(
      int32_t tag,
      const std::shared_ptr<const ShadowNodeFamily> &family,
      std::span<const int32_t> records,
      bool hasLayoutUpdates = false);
  AnimatedRecordSlot *find(int32_t tag);
  const AnimatedRecordSlot *find(int32_t tag) const;
  std::span<const int32_t> records(const AnimatedRecordSlot &slot) const;
  void remove(int32_t tag, int32_t propId);
  void removeView(int32_t tag);
  bool writtenThisFrame(const AnimatedRecordSlot &slot) const
  {
    return slot.frame == frame_;
  }
  void reset();
  void release();
  void finishFrame();
  void compact();
  size_t retainedBytes() const;
  size_t liveInts() const;
  bool empty() const;

 private:
  std::vector<uint32_t> index_;
  std::vector<int32_t> scratch_;
  uint32_t next_{0};
  uint64_t frame_{0};
  uint32_t deadInts_{0};
  const AnimatedRecordSlot *findSlot(int32_t tag) const;

  void rebuildIndex(size_t size);
  void boundCapacity();
};
} // namespace facebook::react
#endif
