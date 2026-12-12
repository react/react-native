/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <fbjni/fbjni.h>
#include <react/renderer/components/virtuallist/VirtualListLayoutEngine.h>

namespace facebook::react {

class JVirtualListLayoutEngine : public facebook::jni::HybridClass<JVirtualListLayoutEngine> {
 public:
  static constexpr auto kJavaDescriptor = "Lcom/facebook/react/views/virtuallist/VirtualListLayoutEngine;";

  static facebook::jni::local_ref<jhybriddata> initHybrid(facebook::jni::alias_ref<jclass> /*unused*/);

  static void registerNatives();

 private:
  friend HybridBase;

  void setItemCount(jint count);
  void setItemKeys(facebook::jni::alias_ref<facebook::jni::JArrayClass<facebook::jni::JString>> keys);
  void setItemTypes(facebook::jni::alias_ref<facebook::jni::JArrayInt> types);
  void setStickyHeaderIndices(facebook::jni::alias_ref<facebook::jni::JArrayInt> indices);
  void setSlotCount(jint count);
  void setViewportHeight(jdouble height);
  void setEstimatedItemHeight(jdouble height);
  void setPrefetchDistance(jdouble distance);
  void setContentInsets(jdouble top, jdouble bottom);
  void setScrollVelocity(jdouble velocityPerSec);
  void onSlotBound(jint slotIndex, jint boundItemIndex);
  jboolean recordMeasuredHeight(jint itemIndex, jdouble height);
  jdouble scrollBy(jdouble deltaY);
  void scrollToIndex(jint index, jdouble viewPosition, jdouble viewOffset);
  void scrollToOffset(jdouble offset);
  jlong computeLayout(
      facebook::jni::alias_ref<facebook::jni::JArrayInt> outPlacements,
      facebook::jni::alias_ref<facebook::jni::JArrayInt> outBinds,
      facebook::jni::alias_ref<facebook::jni::JArrayDouble> outMeta);

  VirtualListLayoutEngine engine_;
  VirtualListLayoutEngine::LayoutPlan plan_;
};

} // namespace facebook::react
