/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#ifdef _WIN32
#include <folly/portability/Unistd.h>
#include <folly/portability/Windows.h>
#endif

#include <gtest/gtest.h>
#include <react/renderer/animated/NativeAnimatedNodesManager.h>

namespace facebook::react {

class AnimationTestsBase : public testing::Test {
 public:
  AnimationTestsBase() = default;

 protected:
  void initNodesManager() noexcept
  {
    nodesManager_.reset();
    resetCommitTracking();
    nodesManager_ = std::make_shared<NativeAnimatedNodesManager>(
        [this](Tag reactTag, const folly::dynamic &changedProps) {
          lastUpdatedNodeTagDirect = reactTag;
          lastCommittedPropsDirect = changedProps;
          directUpdateCount++;
        },
        [this](const std::unordered_map<Tag, folly::dynamic> &nodesProps) {
          if (!nodesProps.empty()) {
            lastUpdatedNodeTag = nodesProps.begin()->first;
            lastCommittedProps = nodesProps.begin()->second;
            fabricCommitCount++;
          }
        },
        nullptr);
    NativeAnimatedNodesManager::isOnRenderThread_ = true;
  }

  void initDirectOnlyNodesManager() noexcept
  {
    nodesManager_.reset();
    resetCommitTracking();
    nodesManager_ = std::make_shared<NativeAnimatedNodesManager>(
        [this](Tag reactTag, const folly::dynamic &changedProps) {
          lastUpdatedNodeTagDirect = reactTag;
          lastCommittedPropsDirect = changedProps;
          directUpdateCount++;
        },
        nullptr,
        nullptr);
    NativeAnimatedNodesManager::isOnRenderThread_ = true;
  }

  void initSharedBackendNodesManager() noexcept
  {
    nodesManager_.reset();
    resetCommitTracking();
    nodesManager_ = std::make_shared<NativeAnimatedNodesManager>(std::shared_ptr<UIManagerAnimationBackend>{});
    NativeAnimatedNodesManager::isOnRenderThread_ = true;
  }

  AnimationMutations takeBackendMutations()
  {
    AnimatedPropsBuilder propsBuilder;
    return nodesManager_->onAnimationFrameForBackend(propsBuilder, AnimationTimestamp{0}, false);
  }

  // Clears what the two commit callbacks recorded, so a test can assert on one
  // frame in isolation. `lastCommittedProps` / `lastUpdatedNodeTag` carry what
  // reached the Fabric commit callback; the `...Direct` pair carries what
  // reached direct manipulation.
  void resetCommitTracking() noexcept
  {
    lastCommittedProps = folly::dynamic::object();
    lastUpdatedNodeTag = {};
    lastCommittedPropsDirect = folly::dynamic::object();
    lastUpdatedNodeTagDirect = {};
    fabricCommitCount = 0;
    directUpdateCount = 0;
  }

  static bool hasProp(const folly::dynamic &props, const char *name) noexcept
  {
    return props.isObject() && props.find(name) != props.items().end();
  }

  bool nodeNeedsUpdate(Tag nodeTag) const
  {
    return nodesManager_->updatedNodeTags_.contains(nodeTag);
  }

  void runAnimationFrame(double timestamp)
  {
    nodesManager_->onAnimationFrame(timestamp);
  }

  std::shared_ptr<NativeAnimatedNodesManager> nodesManager_;

  // Fabric commit path (NativeAnimatedNodesManager::fabricCommitCallback_).
  folly::dynamic lastCommittedProps{folly::dynamic::object()};
  Tag lastUpdatedNodeTag{};
  int fabricCommitCount{0};

  // Direct manipulation path
  // (NativeAnimatedNodesManager::directManipulationCallback_).
  folly::dynamic lastCommittedPropsDirect{folly::dynamic::object()};
  Tag lastUpdatedNodeTagDirect{};
  int directUpdateCount{0};
};

} // namespace facebook::react
