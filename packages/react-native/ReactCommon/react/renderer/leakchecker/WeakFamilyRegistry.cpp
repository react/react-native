/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "WeakFamilyRegistry.h"

namespace facebook::react {

void WeakFamilyRegistry::add(
    const ShadowNodeFamily::Shared& shadowNodeFamily) const {
  std::scoped_lock lock(familiesMutex_);
  auto& families = families_[shadowNodeFamily->getSurfaceId()];
  // A surface can live as long as the app, and an expired entry still holds
  // the memory of its family, so drop expired entries before growing.
  if (families.size() == families.capacity()) {
    std::erase_if(families, [](const ShadowNodeFamily::Weak& family) {
      return family.expired();
    });
    if (families.size() > families.capacity() * 3 / 4) {
      families.reserve(families.capacity() * 2);
    }
  }
  families.push_back(shadowNodeFamily);
}

void WeakFamilyRegistry::removeFamiliesWithSurfaceId(
    SurfaceId surfaceId) const {
  std::scoped_lock lock(familiesMutex_);
  families_.erase(surfaceId);
}

WeakFamilyRegistry::WeakFamilies WeakFamilyRegistry::weakFamiliesForSurfaceId(
    SurfaceId surfaceId) const {
  std::scoped_lock lock(familiesMutex_);
  if (families_.find(surfaceId) != families_.end()) {
    return families_[surfaceId];
  }
  return {};
}

} // namespace facebook::react
