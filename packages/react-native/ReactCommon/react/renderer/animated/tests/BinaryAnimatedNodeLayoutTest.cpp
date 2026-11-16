/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <react/renderer/animated/nodes/PropsAnimatedNode.h>
#include <react/renderer/animated/nodes/StyleAnimatedNode.h>
#include <react/renderer/animated/nodes/TransformAnimatedNode.h>

namespace facebook::react {
namespace {

// Layout captured from main before adding binary prop state.
class MainAnimatedNode {
 public:
  virtual ~MainAnimatedNode() = default;
  int activeIncomingNodes = 0;
  int bfsColor = 0;

 protected:
  Tag tag_{0};
  NativeAnimatedNodesManager* manager_;
  AnimatedNodeType type_;
  std::unordered_set<Tag> children_{};

 private:
  folly::dynamic config_;
};

struct MainPropsAnimatedNode : public MainAnimatedNode {
  std::mutex propsMutex_;
  folly::dynamic props_;
  bool layoutStyleUpdated_{false};
  Tag connectedViewTag_{animated::undefinedAnimatedNodeIdentifier};
  ShadowNodeFamily::Weak shadowNodeFamily_;
  SurfaceId connectedRootTag_{animated::undefinedAnimatedNodeIdentifier};
};

struct MainStyleAnimatedNode : public MainAnimatedNode {
  bool layoutStyleUpdated_{};
};

class MainTransformAnimatedNode : public MainAnimatedNode {};

static_assert(sizeof(PropsAnimatedNode) == sizeof(MainPropsAnimatedNode));
static_assert(sizeof(StyleAnimatedNode) == sizeof(MainStyleAnimatedNode));
static_assert(
    sizeof(TransformAnimatedNode) == sizeof(MainTransformAnimatedNode));

TEST(BinaryAnimatedNodeLayoutTest, MatchesMain) {
  EXPECT_EQ(sizeof(PropsAnimatedNode), sizeof(MainPropsAnimatedNode));
  EXPECT_EQ(sizeof(StyleAnimatedNode), sizeof(MainStyleAnimatedNode));
  EXPECT_EQ(sizeof(TransformAnimatedNode), sizeof(MainTransformAnimatedNode));
}

} // namespace
} // namespace facebook::react
