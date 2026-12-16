/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/UmbrellaGuard.h>

#include <atomic>
#include <cstdint>
#include <memory>

#include <React/Utils.h>

namespace facebook::react {

enum class ColorScheme : uint8_t { Light, Dark };

enum class MediaFeature : uint8_t {
  ColorScheme = 1 << 0,
};

/*
 * A bitmask of `MediaFeature` flags.
 */
using MediaFeatureSet = uint8_t;

struct MediaFeatures {
  ColorScheme colorScheme{ColorScheme::Light};

  bool operator==(const MediaFeatures &other) const = default;

  MediaFeatureSet differences(const MediaFeatures &other) const noexcept
  {
    MediaFeatureSet result = 0;
    if (colorScheme != other.colorScheme) {
      result |= static_cast<MediaFeatureSet>(MediaFeature::ColorScheme);
    }
    return result;
  }
};

/*
 * Thread-safe store holding instance-global media features shared across
 * surfaces.
 */
class MediaFeaturesStore final {
 public:
  MediaFeatures get() const noexcept
  {
    return features_.load();
  }

  void set(MediaFeatures features) noexcept
  {
    features_.store(features);
  }

 private:
  std::atomic<MediaFeatures> features_{MediaFeatures{}};
  static_assert(std::atomic<MediaFeatures>::is_always_lock_free);
};

inline constexpr const char *kMediaFeaturesStoreKey = "MediaFeaturesStore";

inline MediaFeatures getMediaFeatures(const ContextContainer *contextContainer)
{
  if (contextContainer != nullptr) {
    if (auto store = contextContainer->find<std::shared_ptr<MediaFeaturesStore>>(kMediaFeaturesStoreKey)) {
      return (*store)->get();
    }
  }
  return {};
}

} // namespace facebook::react
