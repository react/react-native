/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "ParagraphState.h"

#include <cstddef>
#include <vector>

#include <react/renderer/components/text/stateConversions.h>
#include <react/renderer/core/ConcreteState.h>
#include <react/renderer/debug/debugStringConvertibleUtils.h>
#include <react/renderer/textlayoutmanager/JPreparedLayout.h>

namespace facebook::react {

static_assert(StateDataWithMapBuffer<ParagraphState>);
static_assert(StateDataWithJNIReference<ParagraphState>);

folly::dynamic ParagraphState::getDynamic() const {
  LOG(FATAL) << "ParagraphState may only be serialized to MapBuffer";
}

MapBuffer ParagraphState::getMapBuffer() const {
  return toMapBuffer(*this);
}

jni::local_ref<jobject> ParagraphState::getJNIReference() const {
  auto preparedLayout = measuredLayout.preparedTextLayout.get();
  if (preparedLayout == nullptr ||
      !measuredLayout.preparedTextLayout.hasDivergentReactTags()) {
    return jni::make_local(preparedLayout);
  }

  const auto& fragments = attributedString.getFragments();
  constexpr size_t kInlineTagCapacity = 8;
  int inlineTags[kInlineTagCapacity];
  std::vector<int> heapTags;
  int* tagData = inlineTags;
  if (fragments.size() > kInlineTagCapacity) {
    heapTags.resize(fragments.size());
    tagData = heapTags.data();
  }
  for (size_t i = 0; i < fragments.size(); i++) {
    tagData[i] = fragments[i].parentShadowView.tag;
  }

  auto javaReactTags = jni::JArrayInt::newArray(fragments.size());
  javaReactTags->setRegion(0, static_cast<jsize>(fragments.size()), tagData);

  static auto withReactTags =
      JPreparedLayout::javaClassStatic()
          ->getMethod<JPreparedLayout::javaobject(jintArray)>("withReactTags");

  return withReactTags(preparedLayout, javaReactTags.get());
}

} // namespace facebook::react
