/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "JVirtualListLayoutEngine.h"

#include <algorithm>
#include <cmath>

namespace facebook::react {

facebook::jni::local_ref<JVirtualListLayoutEngine::jhybriddata>
JVirtualListLayoutEngine::initHybrid(
    facebook::jni::alias_ref<jclass> /*unused*/) {
  return makeCxxInstance();
}

void JVirtualListLayoutEngine::setItemCount(jint count) {
  engine_.setItemCount(count);
}

void JVirtualListLayoutEngine::setItemKeys(
    facebook::jni::alias_ref<facebook::jni::JArrayClass<facebook::jni::JString>>
        keys) {
  if (!keys) {
    engine_.setItemKeys({});
    return;
  }
  const size_t size = keys->size();
  std::vector<std::string> vec;
  vec.reserve(size);
  for (size_t i = 0; i < size; ++i) {
    auto elem = keys->getElement(i);
    vec.push_back(elem ? elem->toStdString() : std::string{});
  }
  engine_.setItemKeys(std::move(vec));
}

void JVirtualListLayoutEngine::setItemTypes(
    facebook::jni::alias_ref<facebook::jni::JArrayInt> types) {
  if (!types) {
    engine_.setItemTypes({});
    return;
  }
  const size_t size = types->size();
  std::vector<int32_t> vec(size);
  if (size > 0) {
    auto region = types->pin();
    const jint* src = region.get();
    for (size_t i = 0; i < size; ++i) {
      vec[i] = src[i];
    }
  }
  engine_.setItemTypes(std::move(vec));
}

void JVirtualListLayoutEngine::setStickyHeaderIndices(
    facebook::jni::alias_ref<facebook::jni::JArrayInt> indices) {
  if (!indices) {
    engine_.setStickyHeaderIndices({});
    return;
  }
  const size_t size = indices->size();
  std::vector<int32_t> vec(size);
  if (size > 0) {
    auto region = indices->pin();
    const jint* src = region.get();
    for (size_t i = 0; i < size; ++i) {
      vec[i] = src[i];
    }
  }
  engine_.setStickyHeaderIndices(std::move(vec));
}

void JVirtualListLayoutEngine::setSlotCount(jint count) {
  engine_.setSlotCount(count);
}

void JVirtualListLayoutEngine::setViewportHeight(jdouble height) {
  engine_.setViewportHeight(height);
}

void JVirtualListLayoutEngine::setEstimatedItemHeight(jdouble height) {
  engine_.setEstimatedItemHeight(height);
}

void JVirtualListLayoutEngine::setPrefetchDistance(jdouble distance) {
  engine_.setPrefetchDistance(distance);
}

void JVirtualListLayoutEngine::setContentInsets(jdouble top, jdouble bottom) {
  engine_.setContentInsets(top, bottom);
}

void JVirtualListLayoutEngine::setScrollVelocity(jdouble velocityPerSec) {
  engine_.setScrollVelocity(velocityPerSec);
}

void JVirtualListLayoutEngine::onSlotBound(
    jint slotIndex,
    jint boundItemIndex) {
  engine_.onSlotBound(slotIndex, boundItemIndex);
}

jboolean JVirtualListLayoutEngine::recordMeasuredHeight(
    jint itemIndex,
    jdouble height) {
  return engine_.recordMeasuredHeight(itemIndex, height) ? JNI_TRUE : JNI_FALSE;
}

jdouble JVirtualListLayoutEngine::scrollBy(jdouble deltaY) {
  return engine_.scrollBy(deltaY);
}

void JVirtualListLayoutEngine::scrollToIndex(
    jint index,
    jdouble viewPosition,
    jdouble viewOffset) {
  engine_.scrollToIndex(index, viewPosition, viewOffset);
}

void JVirtualListLayoutEngine::scrollToOffset(jdouble offset) {
  engine_.scrollToOffset(offset);
}

jlong JVirtualListLayoutEngine::computeLayout(
    facebook::jni::alias_ref<facebook::jni::JArrayInt> outPlacements,
    facebook::jni::alias_ref<facebook::jni::JArrayInt> outBinds,
    facebook::jni::alias_ref<facebook::jni::JArrayDouble> outMeta) {
  engine_.computeLayout(plan_);

  const size_t placementCap = outPlacements->size() / 5;
  const size_t placementCount = std::min(plan_.placements.size(), placementCap);
  if (placementCount > 0) {
    auto region = outPlacements->pin();
    jint* dst = region.get();
    for (size_t i = 0; i < placementCount; ++i) {
      const auto& p = plan_.placements[i];
      const size_t off = i * 5;
      dst[off] = p.slotIndex;
      dst[off + 1] = p.itemIndex;
      dst[off + 2] = static_cast<jint>(std::llround(p.y));
      dst[off + 3] = p.visible ? 1 : 0;
      dst[off + 4] = p.sticky ? 1 : 0;
    }
  }

  const size_t bindCap = outBinds->size() / 3;
  const size_t bindCount = std::min(plan_.bindRequests.size(), bindCap);
  if (bindCount > 0) {
    auto region = outBinds->pin();
    jint* dst = region.get();
    for (size_t i = 0; i < bindCount; ++i) {
      const auto& b = plan_.bindRequests[i];
      const size_t off = i * 3;
      dst[off] = b.slotIndex;
      dst[off + 1] = b.itemIndex;
      dst[off + 2] = b.urgent ? 1 : 0;
    }
  }

  if (outMeta->size() >= 8) {
    auto region = outMeta->pin();
    jdouble* meta = region.get();
    meta[0] = plan_.estimatedScrollOffset;
    meta[1] = plan_.estimatedContentHeight;
    meta[2] = static_cast<jdouble>(plan_.firstVisibleIndex);
    meta[3] = static_cast<jdouble>(plan_.lastVisibleIndex);
    meta[4] = plan_.hasUrgentBinds ? 1.0 : 0.0;
    meta[5] = plan_.maxScrollOffset;
    meta[6] = plan_.canScrollBackward ? 1.0 : 0.0;
    meta[7] = plan_.canScrollForward ? 1.0 : 0.0;
  }

  return (static_cast<jlong>(placementCount) << 32) |
      (static_cast<jlong>(bindCount) & 0xFFFFFFFFL);
}

void JVirtualListLayoutEngine::registerNatives() {
  registerHybrid({
      makeNativeMethod("initHybrid", JVirtualListLayoutEngine::initHybrid),
      makeNativeMethod("setItemCount", JVirtualListLayoutEngine::setItemCount),
      makeNativeMethod("setItemKeys", JVirtualListLayoutEngine::setItemKeys),
      makeNativeMethod("setItemTypes", JVirtualListLayoutEngine::setItemTypes),
      makeNativeMethod(
          "setStickyHeaderIndices",
          JVirtualListLayoutEngine::setStickyHeaderIndices),
      makeNativeMethod("setSlotCount", JVirtualListLayoutEngine::setSlotCount),
      makeNativeMethod(
          "setViewportHeight", JVirtualListLayoutEngine::setViewportHeight),
      makeNativeMethod(
          "setEstimatedItemHeight",
          JVirtualListLayoutEngine::setEstimatedItemHeight),
      makeNativeMethod(
          "setPrefetchDistance", JVirtualListLayoutEngine::setPrefetchDistance),
      makeNativeMethod(
          "setContentInsets", JVirtualListLayoutEngine::setContentInsets),
      makeNativeMethod(
          "setScrollVelocity", JVirtualListLayoutEngine::setScrollVelocity),
      makeNativeMethod("onSlotBound", JVirtualListLayoutEngine::onSlotBound),
      makeNativeMethod(
          "recordMeasuredHeight",
          JVirtualListLayoutEngine::recordMeasuredHeight),
      makeNativeMethod("scrollBy", JVirtualListLayoutEngine::scrollBy),
      makeNativeMethod(
          "scrollToIndex", JVirtualListLayoutEngine::scrollToIndex),
      makeNativeMethod(
          "scrollToOffset", JVirtualListLayoutEngine::scrollToOffset),
      makeNativeMethod(
          "computeLayout", JVirtualListLayoutEngine::computeLayout),
  });
}

} // namespace facebook::react
