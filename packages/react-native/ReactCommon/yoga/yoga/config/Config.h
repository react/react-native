/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <bitset>

#include <yoga/Yoga.h>
#include <yoga/enums/Errata.h>
#include <yoga/enums/ExperimentalFeature.h>
#include <yoga/enums/LogLevel.h>

// Tag struct used to form the opaque YGConfigRef for the public C API
struct YGConfig {};

namespace facebook::yoga {

class Config;
class Node;

using ExperimentalFeatureSet = std::bitset<ordinalCount<ExperimentalFeature>()>;

// Whether moving a node from an old to new config should dirty previously
// calculated layout results.
bool configUpdateInvalidatesLayout(
    const Config& oldConfig,
    const Config& newConfig);

class YG_EXPORT Config : public ::YGConfig {
 public:
  explicit constexpr Config(YGLogger logger) : logger_{logger} {}

  void setUseWebDefaults(bool useWebDefaults);
  bool useWebDefaults() const {
    return useWebDefaults_;
  }

  void setExperimentalFeatureEnabled(ExperimentalFeature feature, bool enabled);
  bool isExperimentalFeatureEnabled(ExperimentalFeature feature) const {
    return experimentalFeatures_.test(static_cast<size_t>(feature));
  }

  bool useWebFlexBasis() const {
    return experimentalFeatures_.test(
        static_cast<size_t>(ExperimentalFeature::WebFlexBasis));
  }

  ExperimentalFeatureSet getEnabledExperiments() const;

  void setErrata(Errata errata);
  void addErrata(Errata errata);
  void removeErrata(Errata errata);
  Errata getErrata() const {
    return errata_;
  }
  bool hasErrata(Errata errata) const {
    return (errata_ & errata) != Errata::None;
  }

  void setPointScaleFactor(float pointScaleFactor);
  float getPointScaleFactor() const {
    return pointScaleFactor_;
  }

  void setContext(void* context);
  void* getContext() const;

  uint32_t getVersion() const noexcept {
    return version_;
  }

  void setLogger(YGLogger logger);
  void log(
      const yoga::Node* node,
      LogLevel logLevel,
      const char* format,
      va_list args) const;

  void setCloneNodeCallback(YGCloneNodeFunc cloneNode);
  YGNodeRef
  cloneNode(YGNodeConstRef node, YGNodeConstRef owner, size_t childIndex) const;

#if defined(_WIN32)
  static const Config& getDefault();
#else
  static constexpr const Config& getDefault() {
    return defaultConfig_;
  }
#endif

 private:
#if !defined(_WIN32)
  // NOLINTNEXTLINE(facebook-hte-NonPodStaticDeclaration)
  static constinit const Config defaultConfig_;
#endif

  YGCloneNodeFunc cloneNodeCallback_{nullptr};
  YGLogger logger_{};

  bool useWebDefaults_ : 1 = false;

  uint32_t version_ = 0;
  ExperimentalFeatureSet experimentalFeatures_{};
  Errata errata_ = Errata::MinSizeUndefinedInsteadOfAuto |
      Errata::FlexFirstPassUsesRunningTotals |
      Errata::FitContentRowKeepsMaxContentWidth |
      Errata::FlexFromClampedFlexBasis |
      Errata::PercentHeightAgainstIndefiniteOwner |
      Errata::ContentSizedPercentWidthUnresolved |
      Errata::FlexItemPercentMinMaxAgainstContainerOwner |
      Errata::FlexAspectRatioUsesBorderBox |
      Errata::FlexAspectRatioOverridesCrossSize |
      Errata::FlexFactorSumBelowOneIgnored;
  float pointScaleFactor_ = 1.0f;
  void* context_ = nullptr;
};

#if !defined(_WIN32)
inline constexpr Config Config::defaultConfig_{nullptr};
#endif

inline Config* resolveRef(const YGConfigRef ref) {
  return static_cast<Config*>(ref);
}

inline const Config* resolveRef(const YGConfigConstRef ref) {
  return static_cast<const Config*>(ref);
}

} // namespace facebook::yoga
