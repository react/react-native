/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>
#include <react/renderer/core/ReactPrimitives.h>
#include <atomic>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <utility>

namespace facebook::react::skia {
template <typename Scene>
class SceneRegistry {
 public:
  std::shared_ptr<Scene> find(SurfaceId id) const {
    std::lock_guard lock(mutex_);
    auto it = scenes_.find(id);
    return it == scenes_.end() ? nullptr : it->second;
  }

  bool owns(SurfaceId id, const std::weak_ptr<Scene>& owner) const {
    std::lock_guard lock(mutex_);
    auto it = scenes_.find(id);
    return it != scenes_.end() && !owner.owner_before(it->second) &&
        !it->second.owner_before(owner);
  }

  // Collect references under the registry lock. Invoke host callbacks afterwards.
  template <typename Visit>
  void forEach(Visit visit) const {
    std::lock_guard lock(mutex_);
    for (const auto& entry : scenes_)
      visit(entry.second);
  }

  // Hand the old scene to the caller so finalizers can reenter the registry.
  std::shared_ptr<Scene> replace(SurfaceId id, std::shared_ptr<Scene> next) {
    std::lock_guard lock(mutex_);
    auto it = scenes_.find(id);
    if (it == scenes_.end()) {
      if (next) scenes_.emplace(id, std::move(next));
      return {};
    }
    auto retired = std::exchange(it->second, std::move(next));
    retired->attached.store(false, std::memory_order_release);
    if (!it->second) scenes_.erase(it);
    return retired;
  }

 private:
  mutable std::mutex mutex_;
  std::unordered_map<SurfaceId, std::shared_ptr<Scene>> scenes_;
};
} // namespace facebook::react::skia
