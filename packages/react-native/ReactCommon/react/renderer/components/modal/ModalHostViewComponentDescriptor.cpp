/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "ModalHostViewComponentDescriptor.h"

#ifdef ANDROID
#include <react/fabric/JFabricUIManager.h>
#endif

namespace facebook::react {

#ifdef ANDROID
State::Shared ModalHostViewComponentDescriptor::createInitialState(
    const Props::Shared& props,
    const ShadowNodeFamily::Shared& family) const {
  // For Android, we need to get the initial size of the modal window to
  // correctly position the modal on the first rendering, accounting for
  // translucency props and edge-to-edge mode.

  int surfaceId = family->getSurfaceId();
  const auto& modalProps = static_cast<const ModalHostViewProps&>(*props);

  auto fabricUIManager =
      contextContainer_->at<jni::alias_ref<jobject>>("FabricUIManager");

  static auto getEncodedScreenSizeWithoutVerticalInsets =
      JFabricUIManager::javaClassStatic()
          ->getMethod<jlong(jint, jboolean, jboolean)>(
              "getEncodedScreenSizeWithoutVerticalInsets");

  auto result = getEncodedScreenSizeWithoutVerticalInsets(
      fabricUIManager,
      surfaceId,
      static_cast<jboolean>(modalProps.statusBarTranslucent),
      static_cast<jboolean>(modalProps.navigationBarTranslucent));

  // Inspired from yogaMeasureToSize from conversions.h
  int32_t wBits = 0xFFFFFFFF & (result >> 32);
  int32_t hBits = 0xFFFFFFFF & result;

  auto* measuredWidth = reinterpret_cast<float*>(&wBits);
  auto* measuredHeight = reinterpret_cast<float*>(&hBits);

  return std::make_shared<ModalHostViewShadowNode::ConcreteState>(
      std::make_shared<const ModalHostViewState>(ModalHostViewState(
          Size{.width = *measuredWidth, .height = *measuredHeight})),
      family);
}
#endif // ANDROID

} // namespace facebook::react
