/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <memory>

#include <gtest/gtest.h>

#include <react/renderer/imagemanager/ImageResponseObserver.h>
#include <react/renderer/imagemanager/ImageResponseObserverCoordinator.h>

using namespace facebook::react;

namespace {

class CountingObserver : public ImageResponseObserver {
 public:
  void didReceiveProgress(
      float /*progress*/,
      int64_t /*loaded*/,
      int64_t /*total*/) const override {
    ++progressCount;
  }
  void didReceiveImage(const ImageResponse& /*imageResponse*/) const override {
    ++imageCount;
  }
  void didReceiveFailure(const ImageLoadError& /*error*/) const override {
    ++failureCount;
  }

  mutable int progressCount{0};
  mutable int imageCount{0};
  mutable int failureCount{0};
};

} // namespace

TEST(ImageResponseObserverCoordinatorTest, reportsProgressWhileLoading) {
  const ImageResponseObserverCoordinator coordinator{{}, {}};
  const auto observer = std::make_shared<CountingObserver>();
  coordinator.addObserver(observer);

  coordinator.nativeImageResponseProgress(0.5f, 50, 100);

  EXPECT_EQ(observer->progressCount, 1);
}

TEST(ImageResponseObserverCoordinatorTest, ignoresProgressAfterCompletion) {
  const ImageResponseObserverCoordinator coordinator{{}, {}};
  const auto observer = std::make_shared<CountingObserver>();
  coordinator.addObserver(observer);
  coordinator.nativeImageResponseComplete(ImageResponse{nullptr, nullptr});

  coordinator.nativeImageResponseProgress(1.0f, 100, 100);

  EXPECT_EQ(observer->imageCount, 1);
  EXPECT_EQ(observer->progressCount, 0);
}

TEST(ImageResponseObserverCoordinatorTest, ignoresProgressAfterFailure) {
  const ImageResponseObserverCoordinator coordinator{{}, {}};
  const auto observer = std::make_shared<CountingObserver>();
  coordinator.addObserver(observer);
  coordinator.nativeImageResponseFailed(ImageLoadError{nullptr});

  coordinator.nativeImageResponseProgress(1.0f, 100, 100);

  EXPECT_EQ(observer->failureCount, 1);
  EXPECT_EQ(observer->progressCount, 0);
}
