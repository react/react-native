/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#if defined(__ANDROID__) || \
    defined(__ENVIRONMENT_IPHONE_OS_VERSION_MIN_REQUIRED__)
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <functional>
#include <future>
#include <limits>
#include <thread>

#include <react/renderer/components/image/ImageShadowNode.h>
#include <react/renderer/components/scrollview/ScrollViewShadowNode.h>
#include <react/renderer/components/view/ViewShadowNode.h>
#include "../SkiaCanvas.h"
#include "../SkiaImageBlur.h"
#include "../SkiaImagePixels.h"
#ifdef __ANDROID__
#include "../platform/skia/android/SkiaHardwareBufferWatch.h"
#include <dlfcn.h>
#endif
#include "SkiaSurfaceTest.h"
#include <bit>

namespace facebook::react {
namespace {

TEST(FabricSurfaceBackendTest, nativeOnlyBuildDelegatesMountingToFabric) {
  if (skia::available()) {
    GTEST_SKIP() << "Requires a native-only build";
  }
  constexpr SurfaceId surface = -8;
  skia::attach(surface, [] {}, {});
  EXPECT_FALSE(skia::contains(surface));
  EXPECT_EQ(skia::virtualComponentHandle(surface, 10), 0);
  EXPECT_EQ(skia::nativeResponderHost(surface, 10), 10);
  ShadowViewMutationList projected;
  EXPECT_FALSE(skia::mount({surface, 1, {}, {}}, projected));
  EXPECT_TRUE(projected.empty());
  EXPECT_FALSE(skia::hasVirtualTouchTarget(surface, surface, {0, 0}));
  skia::detach(surface);
}

using SkiaFrameTest = SkiaSurfaceTest;

TEST_F(SkiaFrameTest, mergedTransactionsPreserveTransientNativeIsland) {
  constexpr SurfaceId surface = -158;
  skia::attach(surface, [] {}, {});
  ShadowView island;
  island.surfaceId = surface;
  island.tag = 42;
  island.componentName = "EmbeddedControl";
  island.componentHandle =
      reinterpret_cast<ComponentHandle>(island.componentName);
  island.props = std::make_shared<ViewProps>();
  island.layoutMetrics.frame.size = {30, 30};
  MountingTransaction batch{
      surface,
      1,
      {ShadowViewMutation::CreateMutation(island),
       ShadowViewMutation::InsertMutation(surface, island, 0)},
      {}};
  MountingTransaction later{
      surface,
      2,
      {ShadowViewMutation::RemoveMutation(surface, island, 0),
       ShadowViewMutation::DeleteMutation(island)},
      {}};
  later.mergeWith({surface, 3, {}, {}});
  later.mergeWith(
      {surface,
       4,
       {ShadowViewMutation::CreateMutation(island),
        ShadowViewMutation::InsertMutation(surface, island, 0)},
       {}});
  batch.mergeWith(std::move(later));
  EXPECT_EQ(batch.getMergedMutationOffsets(), (std::vector<size_t>{2, 4}));
  ShadowViewMutationList projected;
  uint64_t ticket{};
  skia::mount(batch, projected, ticket);
  std::vector<ShadowViewMutation::Type> actual;
  for (const auto& mutation : projected)
    actual.push_back(mutation.type);
  EXPECT_EQ(
      actual,
      (std::vector<ShadowViewMutation::Type>{
          ShadowViewMutation::Create,
          ShadowViewMutation::Insert,
          ShadowViewMutation::Remove,
          ShadowViewMutation::Delete,
          ShadowViewMutation::Create,
          ShadowViewMutation::Insert}));
  skia::HitFrameHandle hit;
  skia::FrameHandle frame;
  skia::frame(surface, surface, hit, frame);
  EXPECT_EQ(
      skia::frameStatus(surface, surface, frame),
      skia::FrameStatus::AwaitingNativeMount);
  EXPECT_TRUE(skia::acknowledgeNativeMount(surface, ticket));
  EXPECT_EQ(
      skia::frameStatus(surface, surface, frame), skia::FrameStatus::Current);
  skia::detach(surface);
}

TEST_F(SkiaFrameTest, publicationWaitsForEveryProjectedNativeBatch) {
  constexpr SurfaceId surface = -157;
  skia::attach(surface, [] {}, {});
  ShadowView island;
  island.surfaceId = surface;
  island.tag = 42;
  island.componentName = "EmbeddedControl";
  island.componentHandle = reinterpret_cast<ComponentHandle>(island.componentName);
  island.props = std::make_shared<ViewProps>();
  island.layoutMetrics.frame.size = {30, 30};
  ShadowViewMutationList projected;
  auto insert = [&] {
    projected.clear();
    uint64_t ticket{};
    skia::mount({surface, 1, {ShadowViewMutation::CreateMutation(island),
                              ShadowViewMutation::InsertMutation(surface, island, 0)}, {}},
                projected, ticket);
    EXPECT_FALSE(projected.empty());
    EXPECT_NE(ticket, 0u);
    return ticket;
  };
  auto capture = [&] {
    skia::HitFrameHandle hit;
    skia::FrameHandle token;
    skia::frame(surface, surface, hit, token);
    return token;
  };
  auto status = [&](const skia::FrameHandle& frame) {
    return skia::frameStatus(surface, surface, frame);
  };
  const auto first = insert();
  auto inserted = capture();
  EXPECT_EQ(status(inserted), skia::FrameStatus::AwaitingNativeMount);
  projected.clear();
  uint64_t second{};
  skia::mount({surface, 2, {ShadowViewMutation::RemoveMutation(surface, island, 0),
                            ShadowViewMutation::DeleteMutation(island)}, {}}, projected, second);
  EXPECT_FALSE(projected.empty());
  EXPECT_NE(first, second);
  EXPECT_EQ(status(inserted), skia::FrameStatus::Stale);
  auto removed = capture();
  uint64_t empty = second;
  projected.clear();
  skia::mount({surface, 3, {}, {}}, projected, empty);
  EXPECT_EQ(empty, 0u);
  EXPECT_TRUE(projected.empty());
  EXPECT_FALSE(skia::acknowledgeNativeMount(surface, second));
  EXPECT_FALSE(skia::acknowledgeNativeMount(surface, second));
  EXPECT_EQ(status(removed), skia::FrameStatus::AwaitingNativeMount);
  EXPECT_TRUE(skia::acknowledgeNativeMount(surface, first));
  EXPECT_EQ(status(removed), skia::FrameStatus::Current);
  EXPECT_EQ(capture(), removed);

  const auto retired = insert();
  skia::detach(surface);
  skia::attach(surface, [] {}, {});
  const auto replacement = insert();
  auto restarted = capture();
  EXPECT_EQ(status(removed), skia::FrameStatus::Retired);
  EXPECT_FALSE(skia::acknowledgeNativeMount(surface, retired));
  EXPECT_EQ(status(restarted), skia::FrameStatus::AwaitingNativeMount);
  EXPECT_TRUE(skia::acknowledgeNativeMount(surface, replacement));
  EXPECT_EQ(status(restarted), skia::FrameStatus::Current);
  skia::detach(surface);
}

#ifdef __ANDROID__
TEST_F(SkiaFrameTest, imageRequestUpdatesKeepOneSceneNodeAndRejectLatePixels) {
  constexpr SurfaceId surface = -93;
  std::vector<uint64_t> started;
  std::vector<uint64_t> cancelled;
  skia::attach(
      surface,
      [] {},
      [&](const ShadowView&, uint64_t request) {
        started.push_back(request);
        return [&, request] { cancelled.push_back(request); };
      });
  auto props = std::make_shared<ImageProps>();
  ImageSource source;
  source.uri = "https://example.com/cover.png";
  props->sources.push_back(source);
  ShadowView image;
  image.surfaceId = surface;
  image.tag = 42;
  image.componentHandle = ImageShadowNode::Handle();
  image.props = props;
  image.eventEmitter =
      std::make_shared<ImageEventEmitter>(nullptr, EventDispatcher::Weak{});
  image.layoutMetrics.frame.size = {32, 32};
  ShadowViewMutationList projected;
  skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(image),
        ShadowViewMutation::InsertMutation(surface, image, 0)},
       {}},
      projected);
  EXPECT_TRUE(projected.empty());

  auto withHeaders = image;
  auto authenticated = std::make_shared<ImageProps>();
  source.headers.emplace_back("X-Image-Variant", "cover");
  authenticated->sources.push_back(source);
  withHeaders.props = authenticated;
  projected.clear();
  skia::mount(
      {surface,
       2,
       {ShadowViewMutation::UpdateMutation(image, withHeaders, surface)},
       {}},
      projected);
  EXPECT_TRUE(projected.empty());
  ASSERT_EQ(started.size(), 2u);
  EXPECT_EQ(cancelled, (std::vector<uint64_t>{started[0]}));
  uint32_t pixel = 0xff00ff00;
  skia::completeImage(
      surface, image.tag, started[1], &pixel, 1, 1, 4, source.uri);
  const auto frame = skia::frame(surface, surface);
  skia::completeImage(surface, image.tag, started[0], nullptr, 0, 0, 0);
  EXPECT_EQ(skia::frame(surface, surface), frame);
  uint32_t sample{};
  ASSERT_TRUE(
      skia::rasterNode(
          surface, image.tag, frame.at(4), &sample, 1, 1, 4, 1, 16, 16));
  EXPECT_EQ(sample, pixel);

  auto multi = withHeaders;
  auto variants = std::make_shared<ImageProps>();
  source.cache = ImageSource::CacheStategy::OnlyIfCached;
  variants->sources = {source, source};
  variants->sources.back().size = {64, 64};
  multi.props = variants;
  skia::mount(
      {surface,
       3,
       {ShadowViewMutation::UpdateMutation(withHeaders, multi, surface)},
       {}},
      projected);
  auto larger = multi;
  larger.layoutMetrics.frame.size = {64, 64};
  skia::mount(
      {surface,
       4,
       {ShadowViewMutation::UpdateMutation(multi, larger, surface)},
       {}},
      projected);
  EXPECT_TRUE(projected.empty());
  EXPECT_EQ(started.size(), 4u);
  EXPECT_EQ(cancelled.size(), 3u);
  skia::detach(surface);
}
TEST_F(SkiaFrameTest, decodedPixelsLiveUntilTheLastImageNodeIsRemoved) {
  constexpr SurfaceId surface = -94;
  std::vector<uint64_t> requests;
  skia::attach(
      surface,
      [] {},
      [&](const ShadowView&, uint64_t request) {
        requests.push_back(request);
        return skia::CancelImage{};
      });
  ImageSource source;
  source.uri = "https://example.com/icon";
  auto props = std::make_shared<ImageProps>();
  props->sources.push_back(source);
  ShadowView first;
  first.surfaceId = surface;
  first.tag = 41;
  first.componentHandle = ImageShadowNode::Handle();
  first.props = props;
  first.eventEmitter =
      std::make_shared<ImageEventEmitter>(nullptr, EventDispatcher::Weak{});
  first.layoutMetrics.frame.size = {1, 1};
  auto second = first;
  second.tag = 42;
  ShadowViewMutationList projected;
  skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(first),
        ShadowViewMutation::InsertMutation(surface, first, 0),
        ShadowViewMutation::CreateMutation(second),
        ShadowViewMutation::InsertMutation(surface, second, 1)},
       {}},
      projected);
  ASSERT_EQ(requests.size(), 2u);
  uint32_t pixel = 0xff00ff00;
  EXPECT_FALSE(
      skia::tryReuseImage(
          surface, first.tag, requests[0], nullptr, source.uri));
  std::weak_ptr<const skia::DecodedImage> cached = skia::completeImage(
      surface, first.tag, requests[0], &pixel, 1, 1, 4, source.uri);
  ASSERT_FALSE(cached.expired());
  ASSERT_TRUE(
      skia::tryReuseImage(
          surface, second.tag, requests[1], cached.lock(), source.uri));
  skia::mount(
      {surface,
       2,
       {ShadowViewMutation::RemoveMutation(surface, first, 0),
        ShadowViewMutation::DeleteMutation(first)},
       {}},
      projected);
  ASSERT_FALSE(cached.expired());
  auto frame = skia::frame(surface, surface);
  uint32_t sample{};
  ASSERT_TRUE(
      skia::rasterNode(
          surface, second.tag, frame.at(4), &sample, 1, 1, 4, 1, 0, 0));
  EXPECT_EQ(pixel, sample);
  EXPECT_TRUE(
      skia::tryReuseImage(
          surface, first.tag, requests[0], nullptr, source.uri));
  skia::detach(surface);
  EXPECT_TRUE(cached.expired());
}
#endif

// Keep image requests real on iOS: the renderer reads their source from state,
// whereas Android reads ImageProps::sources. Neither path needs a native
// loader.
struct ImageScene {
  SurfaceId surface;
  ShadowView image;
  uint64_t request{};
  size_t requestCount{};
  int transaction{1};

  ImageScene(
      SurfaceId id,
      Size size,
      const std::shared_ptr<ImageProps>& props,
      Float density = 1,
      ImageResizeMode mode = ImageResizeMode::Repeat,
      skia::CancelImage cancel = {},
      std::function<void()> invalidate = [] {},
      skia::ScheduleImagePreparation schedule = {})
      : surface(id) {
    ImageSource source;
    source.uri = "https://example.com/repeat-tile.png";
    props->sources = {source};
    props->resizeMode = mode;
    image.surfaceId = surface;
    image.tag = 42;
    image.componentHandle = ImageShadowNode::Handle();
    image.props = props;
    image.eventEmitter =
        std::make_shared<ImageEventEmitter>(nullptr, EventDispatcher::Weak{});
    image.layoutMetrics.frame = {{3, 5}, size};
    image.layoutMetrics.pointScaleFactor = density;
#ifndef __ANDROID__
    image.state = std::make_shared<ImageShadowNode::ConcreteState>(
        std::make_shared<const ImageState>(
            source, ImageRequest(source, nullptr), ImageRequestParams{}),
        ShadowNodeFamily::Weak{});
#endif
    skia::attach(
        surface,
        std::move(invalidate),
        [this, cancel](const ShadowView&, uint64_t token) {
          request = token;
          ++requestCount;
          return cancel;
        },
        std::move(schedule));
    ShadowViewMutationList projected;
    EXPECT_TRUE(
        skia::mount(
            {surface,
             transaction,
             {ShadowViewMutation::CreateMutation(image),
              ShadowViewMutation::InsertMutation(surface, image, 0)},
             {}},
            projected));
    EXPECT_TRUE(projected.empty());
  }

  ~ImageScene() {
    skia::detach(surface);
  }

  bool complete(
      const std::vector<uint32_t>& pixels,
      int width,
      int height,
      float scale = 1) {
    return bool(skia::completeImage(
        surface,
        image.tag,
        request,
        pixels.data(),
        width,
        height,
        width * sizeof(uint32_t),
        "https://example.com/repeat-tile.png",
        scale));
  }

  void update(ShadowView next) {
    ShadowViewMutationList projected;
    EXPECT_TRUE(
        skia::mount(
            {surface,
             ++transaction,
             {ShadowViewMutation::UpdateMutation(image, next, surface)},
             {}},
            projected));
    EXPECT_TRUE(projected.empty());
    image = std::move(next);
  }

  int revision() const {
    const auto entries = skia::frame(surface, surface);
    EXPECT_GE(entries.size(), 5u);
    return entries.size() >= 5 ? entries[4] : 0;
  }

  uint32_t sample(int x, int y) const {
    uint32_t pixel{};
    EXPECT_TRUE(
        skia::rasterNode(
            surface,
            image.tag,
            revision(),
            &pixel,
            1,
            1,
            sizeof(pixel),
            1,
            x,
            y));
    return pixel;
  }
};

TEST_F(SkiaFrameTest, decodedPixelsOwnOnlyPackedRowsFromPaddedInput) {
  const auto baseline = skia::imagePixelUsage();
  ImageScene scene(-163, {1, 2}, std::make_shared<ImageProps>());
  std::array<uint32_t, 3> rows{0xff0000ffu, 0u, 0xff00ff00u};
  ASSERT_TRUE(skia::completeImage(
      scene.surface,
      scene.image.tag,
      scene.request,
      rows.data(),
      1,
      2,
      2 * sizeof(uint32_t),
      ""));
  rows.fill(0);
  EXPECT_EQ(scene.sample(0, 0), 0xff0000ffu);
  EXPECT_EQ(scene.sample(0, 1), 0xff00ff00u);
  EXPECT_EQ(skia::imagePixelUsage().decodedBytes, baseline.decodedBytes + 8);
}

TEST_F(SkiaFrameTest, packedRGB565DecodesIntoOwnedRGBA) {
  const auto baseline = skia::imagePixelUsage();
  ImageScene scene(-163, {1, 2}, std::make_shared<ImageProps>());
  std::array<uint16_t, 3> rows{0xf800u, 0u, 0x07e0u};
  ASSERT_TRUE(skia::completeImage(
      scene.surface, scene.image.tag, scene.request, rows.data(), 1, 2,
      2 * sizeof(uint16_t), "", skia::ImagePixelFormat::RGB565));
  rows.fill(0);
  EXPECT_EQ(scene.sample(0, 0), 0xff0000ffu);
  EXPECT_EQ(scene.sample(0, 1), 0xff00ff00u);
  EXPECT_EQ(skia::imagePixelUsage().decodedBytes, baseline.decodedBytes + 8);
}

TEST_F(SkiaFrameTest, imageRecordSurvivesPlacementAndExpiresWithLocalPaint) {
  const auto before = skia::retainedRenderRecordBytes();
  ImageScene scene(-159, {4, 4}, std::make_shared<ImageProps>());
  ASSERT_TRUE(scene.complete({0xff0000ffu}, 1, 1));
  std::vector<uint32_t> records;
  skia::setRenderRecordReplayObserverForTesting(
      scene.surface, [&](uint32_t id) { records.push_back(id); });
  EXPECT_EQ(scene.sample(0, 0), 0xff0000ffu);
  const auto recorded = skia::retainedRenderRecordBytes();
  EXPECT_GT(recorded, before);
  auto moved = scene.image;
  moved.layoutMetrics.frame.origin = {35, 27};
  scene.update(moved);
  EXPECT_EQ(scene.sample(0, 0), 0xff0000ffu);
  auto labeled = scene.image;
  auto labelProps = std::make_shared<ImageProps>();
  labelProps->sources = static_cast<const ImageProps&>(*labeled.props).sources;
  labelProps->resizeMode = ImageResizeMode::Repeat;
  labelProps->accessible = true;
  labelProps->accessibilityLabel = "Thumbnail";
  labeled.props = labelProps;
  scene.update(labeled);
  const auto semantics = skia::semantics(scene.surface, scene.surface);
  ASSERT_EQ(semantics.size(), 1u);
  EXPECT_EQ(semantics.front().label, "Thumbnail");
  EXPECT_EQ(scene.sample(0, 0), 0xff0000ffu);
  auto faded = std::make_shared<ImageProps>();
  faded->sources = labelProps->sources;
  faded->resizeMode = labelProps->resizeMode;
  faded->opacity = 0.5f;
  ASSERT_TRUE(skia::setVirtualProps(scene.surface, scene.image.tag, faded));
  EXPECT_EQ(scene.sample(0, 0), 0xff0000ffu);
  EXPECT_EQ(skia::retainedRenderRecordBytes(), recorded);
  ASSERT_TRUE(scene.complete({0xff00ff00u}, 1, 1));
  EXPECT_EQ(scene.sample(0, 0), 0xff00ff00u);
  ASSERT_EQ(records.size(), 5u);
  EXPECT_EQ(records[0], records[1]);
  EXPECT_EQ(records[1], records[2]);
  EXPECT_EQ(records[2], records[3]);
  EXPECT_NE(records[3], records[4]);
}

TEST_F(SkiaFrameTest, replayOwnsImageAfterDetachAndRejectsRetiredFrame) {
  const auto baseline = skia::imagePixelUsage();
  const auto beforeRecords = skia::retainedRenderRecordBytes();
  ImageScene scene(-160, {4, 4}, std::make_shared<ImageProps>());
  ASSERT_TRUE(scene.complete({0xff0000ffu}, 1, 1));
  skia::HitFrameHandle hit;
  skia::FrameHandle frame;
  const auto entries = skia::frame(scene.surface, scene.surface, hit, frame);
  std::promise<void> retired;
  auto done = retired.get_future();
  std::thread worker;
  bool concurrent = false;
  skia::setRenderRecordReplayObserverForTesting(scene.surface, [&](uint32_t) {
    const auto replayBytes = skia::retainedRenderRecordBytes();
    EXPECT_GT(replayBytes, beforeRecords);
    worker = std::thread([&, replayBytes] {
      // This takes the scene mutex; detach then releases the image node.
      skia::setRenderRecordReplayObserverForTesting(scene.surface, {});
      skia::detach(scene.surface);
      EXPECT_EQ(skia::imagePixelUsage().decodedBytes, baseline.decodedBytes + 4);
      EXPECT_EQ(skia::retainedRenderRecordBytes(), replayBytes);
      retired.set_value();
    });
    concurrent =
        done.wait_for(std::chrono::seconds(2)) == std::future_status::ready;
  });
  uint32_t pixel{};
  EXPECT_FALSE(skia::rasterNode(
      scene.surface,
      scene.image.tag,
      entries.at(4),
      &pixel,
      1,
      1,
      sizeof(pixel),
      1,
      0,
      0,
      frame));
  if (worker.joinable())
    worker.join();
  EXPECT_TRUE(concurrent);
  EXPECT_EQ(skia::retainedRenderRecordBytes(), beforeRecords);
  EXPECT_EQ(skia::imagePixelUsage().decodedBytes, baseline.decodedBytes);
  EXPECT_EQ(pixel, 0xff0000ffu);
  EXPECT_EQ(
      skia::frameStatus(scene.surface, scene.surface, frame),
      skia::FrameStatus::Retired);
}

// RGBA bytes, sampled away from color boundaries to avoid linear-filter blends.
std::vector<uint32_t> repeatImageQuadrants(int width, int height) {
  const uint32_t colors[] = {0xff0000ff, 0xff00ff00, 0xffff0000, 0xffffffff};
  std::vector<uint32_t> pixels(width * height);
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      pixels[y * width + x] =
          colors[(y >= height / 2 ? 2 : 0) + (x >= width / 2 ? 1 : 0)];
    }
  }
  return pixels;
}

TEST_F(SkiaFrameTest, repeatImageTilesFromTopLeftWithoutUpscaling) {
  ImageScene scene(-111, {20, 20}, std::make_shared<ImageProps>());
  ASSERT_EQ(scene.requestCount, 1u);
  ASSERT_TRUE(scene.complete(repeatImageQuadrants(8, 8), 8, 8));
  EXPECT_EQ(scene.sample(1, 1), 0xff0000ffu);
  // These points also distinguish top-left tiling from a centered tile origin.
  EXPECT_EQ(scene.sample(2, 1), 0xff0000ffu);
  EXPECT_EQ(scene.sample(1, 2), 0xff0000ffu);
  EXPECT_EQ(scene.sample(5, 1), 0xff00ff00u);
  EXPECT_EQ(scene.sample(1, 5), 0xffff0000u);
  EXPECT_EQ(scene.sample(5, 5), 0xffffffffu);
  // The period remains 8 points despite the larger, non-multiple-sized view.
  EXPECT_EQ(scene.sample(9, 1), scene.sample(1, 1));
  EXPECT_EQ(scene.sample(17, 1), scene.sample(1, 1));
  EXPECT_EQ(scene.sample(1, 9), scene.sample(1, 1));
  EXPECT_EQ(scene.sample(17, 17), scene.sample(1, 1));
  EXPECT_EQ(scene.sample(13, 13), 0xffffffffu);
}

TEST_F(SkiaFrameTest, repeatImagePreservesPlatformTileSizingInSmallerViews) {
  ImageScene scene(-112, {8, 12}, std::make_shared<ImageProps>());
  ASSERT_EQ(scene.requestCount, 1u);
  ASSERT_TRUE(scene.complete(repeatImageQuadrants(16, 8), 16, 8));
#ifdef __ANDROID__
  // Width constrains a 16x8 image to an 8x4 tile, not an 8x12 stretch.
  EXPECT_EQ(scene.sample(1, 0), 0xff0000ffu);
  EXPECT_EQ(scene.sample(6, 0), 0xff00ff00u);
  EXPECT_EQ(scene.sample(1, 3), 0xffff0000u);
  EXPECT_EQ(scene.sample(6, 3), 0xffffffffu);
  EXPECT_EQ(scene.sample(1, 4), 0xff0000ffu);
  EXPECT_EQ(scene.sample(1, 8), 0xff0000ffu);
#else
  // UIImage tiling keeps its intrinsic 16x8 point size. The narrow view
  // exposes only the tile's left half, repeating vertically every 8 points.
  EXPECT_EQ(scene.sample(1, 0), 0xff0000ffu);
  EXPECT_EQ(scene.sample(6, 3), 0xff0000ffu);
  EXPECT_EQ(scene.sample(1, 4), 0xffff0000u);
  EXPECT_EQ(scene.sample(6, 7), 0xffff0000u);
  EXPECT_EQ(scene.sample(1, 8), 0xff0000ffu);
  EXPECT_EQ(scene.sample(6, 11), 0xff0000ffu);
  EXPECT_EQ(scene.sample(8, 5), 0u);
  EXPECT_EQ(scene.sample(1, 12), 0u);
#endif
  auto resized = scene.image;
  resized.layoutMetrics.frame.size = {12, 2};
  scene.update(resized);
#ifdef __ANDROID__
  // Height now constrains the same pixels to a 4x2 tile; the period changes.
  EXPECT_EQ(scene.sample(0, 0), 0xff0000ffu);
  EXPECT_EQ(scene.sample(2, 0), 0xff00ff00u);
  EXPECT_EQ(scene.sample(0, 1), 0xffff0000u);
  EXPECT_EQ(scene.sample(2, 1), 0xffffffffu);
  EXPECT_EQ(scene.sample(4, 0), 0xff0000ffu);
  EXPECT_EQ(scene.sample(8, 1), 0xffff0000u);
#else
  // A layout change crops the same intrinsic tile rather than shrinking it.
  EXPECT_EQ(scene.sample(0, 0), 0xff0000ffu);
  EXPECT_EQ(scene.sample(6, 1), 0xff0000ffu);
  EXPECT_EQ(scene.sample(9, 0), 0xff00ff00u);
  EXPECT_EQ(scene.sample(11, 1), 0xff00ff00u);
  EXPECT_EQ(scene.sample(12, 1), 0u);
  EXPECT_EQ(scene.sample(1, 2), 0u);
#endif
  EXPECT_EQ(scene.requestCount, 1u);
}

TEST_F(SkiaFrameTest, repeatImagePreservesTintClippingAndResizeModeChanges) {
  auto props = std::make_shared<ImageProps>();
  props->tintColor = blackColor();
  props->yogaStyle.setOverflow(yoga::Overflow::Hidden);
  props->borderRadii.topLeft = ValueUnit(8, UnitType::Point);
  ImageScene scene(-113, {20, 20}, props);
  auto pixels = repeatImageQuadrants(8, 8);
  for (int y = 0; y < 4; ++y) {
    for (int x = 4; x < 8; ++x) {
      pixels[y * 8 + x] = 0;
    }
  }
  ASSERT_EQ(scene.requestCount, 1u);
  ASSERT_TRUE(scene.complete(pixels, 8, 8));
  EXPECT_EQ(scene.sample(10, 10), 0xff000000u);
  EXPECT_EQ(scene.sample(14, 10), 0u); // Tint preserves the tile's alpha.
  EXPECT_EQ(scene.sample(0, 0), 0u); // Rounded overflow clip remains active.
  EXPECT_EQ(scene.sample(21, 10), 0u);
  const auto oldRevision = scene.revision();
  auto centered = scene.image;
  auto centerProps = std::make_shared<ImageProps>(*props);
  centerProps->resizeMode = ImageResizeMode::Center;
  centerProps->tintColor.reset();
  centered.props = centerProps;
  scene.update(centered);
  EXPECT_NE(scene.revision(), oldRevision);
  uint32_t stale{};
  EXPECT_FALSE(
      skia::rasterNode(
          scene.surface,
          scene.image.tag,
          oldRevision,
          &stale,
          1,
          1,
          4,
          1,
          10,
          10));
  EXPECT_EQ(scene.sample(2, 10), 0u); // Center positions the image at (6, 6).
  EXPECT_EQ(scene.sample(7, 7), 0xff0000ffu);
  EXPECT_EQ(scene.sample(11, 11), 0xffffffffu);
  auto repeated = scene.image;
  auto repeatProps = std::make_shared<ImageProps>(*centerProps);
  repeatProps->resizeMode = ImageResizeMode::Repeat;
  repeated.props = repeatProps;
  scene.update(repeated);
  EXPECT_EQ(scene.sample(2, 10), 0xff0000ffu);
  EXPECT_EQ(scene.sample(0, 0), 0u);
  EXPECT_EQ(scene.sample(21, 10), 0u);
  EXPECT_EQ(scene.requestCount, 1u);
}

TEST_F(SkiaFrameTest, repeatImageUsesLogicalTileSizeAtHighPixelDensity) {
#ifdef __ANDROID__
  constexpr Float density = 2;
  constexpr float decodedScale = 1;
#else
  // UIImage's scale is independent of the screen's pointScaleFactor.
  constexpr Float density = 3;
  constexpr float decodedScale = 2;
#endif
  ImageScene scene(-114, {9, 7}, std::make_shared<ImageProps>(), density);
  ASSERT_EQ(scene.requestCount, 1u);
  ASSERT_TRUE(scene.complete(repeatImageQuadrants(8, 8), 8, 8, decodedScale));
  // Eight decoded pixels represent four layout points on either platform.
  EXPECT_EQ(scene.sample(0, 0), 0xff0000ffu);
  EXPECT_EQ(scene.sample(2, 0), 0xff00ff00u);
  EXPECT_EQ(scene.sample(0, 2), 0xffff0000u);
  EXPECT_EQ(scene.sample(2, 2), 0xffffffffu);
  EXPECT_EQ(scene.sample(4, 0), 0xff0000ffu);
  EXPECT_EQ(scene.sample(8, 0), 0xff0000ffu);
  EXPECT_EQ(scene.sample(4, 4), 0xff0000ffu);
}

TEST_F(SkiaFrameTest, centerImageUsesIntrinsicLogicalSize) {
#ifdef __ANDROID__
  constexpr Float density = 2;
  constexpr float decodedScale = 1;
#else
  constexpr Float density = 3;
  constexpr float decodedScale = 2;
#endif
  ImageScene scene(
      -115,
      {20, 20},
      std::make_shared<ImageProps>(),
      density,
      ImageResizeMode::Center);
  ASSERT_TRUE(scene.complete(repeatImageQuadrants(8, 8), 8, 8, decodedScale));
  EXPECT_EQ(scene.sample(7, 10), 0u);
  EXPECT_EQ(scene.sample(8, 8), 0xff0000ffu);
  EXPECT_EQ(scene.sample(10, 8), 0xff00ff00u);
  EXPECT_EQ(scene.sample(8, 10), 0xffff0000u);
  EXPECT_EQ(scene.sample(10, 10), 0xffffffffu);
  EXPECT_EQ(scene.sample(12, 10), 0u);
}

TEST_F(SkiaFrameTest, noneImageUsesTopLeftLogicalSizeWithoutRepeating) {
#ifdef __ANDROID__
  constexpr Float density = 2;
  constexpr float decodedScale = 1;
#else
  constexpr Float density = 3;
  constexpr float decodedScale = 2;
#endif
  ImageScene scene(
      -116,
      {12, 10},
      std::make_shared<ImageProps>(),
      density,
      ImageResizeMode::None);
  ASSERT_TRUE(scene.complete(repeatImageQuadrants(8, 8), 8, 8, decodedScale));
  EXPECT_EQ(scene.sample(0, 0), 0xff0000ffu);
  EXPECT_EQ(scene.sample(2, 0), 0xff00ff00u);
  EXPECT_EQ(scene.sample(0, 2), 0xffff0000u);
  EXPECT_EQ(scene.sample(2, 2), 0xffffffffu);
  EXPECT_EQ(scene.sample(4, 1), 0u);
  EXPECT_EQ(scene.sample(0, 4), 0u);
  EXPECT_EQ(scene.sample(6, 5), 0u);
}

TEST_F(SkiaFrameTest, intrinsicImageModesPreservePlatformSmallViewBehavior) {
  for (auto mode : {ImageResizeMode::Center, ImageResizeMode::None}) {
    ImageScene scene(
        mode == ImageResizeMode::Center ? -117 : -118,
        {8, 12},
        std::make_shared<ImageProps>(),
        1,
        mode);
    ASSERT_TRUE(scene.complete(repeatImageQuadrants(16, 8), 16, 8));
#ifdef __ANDROID__
    if (mode == ImageResizeMode::Center) {
      EXPECT_EQ(scene.sample(1, 3), 0u);
      EXPECT_EQ(scene.sample(1, 5), 0xff0000ffu);
      EXPECT_EQ(scene.sample(6, 5), 0xff00ff00u);
      EXPECT_EQ(scene.sample(1, 9), 0u);
    } else {
      EXPECT_EQ(scene.sample(1, 1), 0xff0000ffu);
      EXPECT_EQ(scene.sample(6, 1), 0xff00ff00u);
      EXPECT_EQ(scene.sample(1, 3), 0xffff0000u);
      EXPECT_EQ(scene.sample(1, 5), 0u);
    }
#else
    if (mode == ImageResizeMode::Center) {
      EXPECT_EQ(scene.sample(1, 1), 0u);
      EXPECT_EQ(scene.sample(1, 3), 0xff0000ffu);
      EXPECT_EQ(scene.sample(6, 3), 0xff00ff00u);
      EXPECT_EQ(scene.sample(1, 9), 0xffff0000u);
    } else {
      EXPECT_EQ(scene.sample(1, 1), 0xff0000ffu);
      EXPECT_EQ(scene.sample(6, 1), 0xff0000ffu);
      EXPECT_EQ(scene.sample(1, 5), 0xffff0000u);
      EXPECT_EQ(scene.sample(1, 9), 0u);
    }
#endif
    EXPECT_EQ(scene.sample(-1, 5), 0u);
    EXPECT_EQ(scene.sample(9, 5), 0u);
  }
}

TEST_F(SkiaFrameTest, imageModesClipPixelsAndInvalidateOnModeChanges) {
  ImageScene scene(
      -119, {8, 12}, std::make_shared<ImageProps>(), 1, ImageResizeMode::Cover);
  ASSERT_TRUE(scene.complete(repeatImageQuadrants(16, 8), 16, 8));
  for (auto mode :
       {ImageResizeMode::Cover,
        ImageResizeMode::None,
        ImageResizeMode::Center,
        ImageResizeMode::Contain,
        ImageResizeMode::Stretch,
        ImageResizeMode::Repeat}) {
    const auto oldRevision = scene.revision();
    auto next = scene.image;
    auto props = std::make_shared<ImageProps>(
        *std::static_pointer_cast<const ImageProps>(next.props));
    const bool sameMode = props->resizeMode == mode;
    props->resizeMode = mode;
    next.props = props;
    scene.update(next);
    uint32_t stale{};
    EXPECT_EQ(
        skia::rasterNode(
            scene.surface,
            scene.image.tag,
            oldRevision,
            &stale,
            1,
            1,
            4,
            1,
            1,
            1),
        sameMode);
    EXPECT_EQ(scene.sample(-1, 5), 0u);
    EXPECT_EQ(scene.sample(9, 5), 0u);
    EXPECT_EQ(scene.sample(1, -1), 0u);
    EXPECT_EQ(scene.sample(1, 13), 0u);
  }
  EXPECT_EQ(
      scene.requestCount, 1u); // Same source/state; only paint props change.
}

TEST_F(SkiaFrameTest, imageBlurFiltersSourcePixelsWithClampedEdges) {
  auto props = std::make_shared<ImageProps>();
  props->blurRadius = 4;
  ImageScene scene(-121, {9, 1}, props, 1, ImageResizeMode::Stretch);
  std::vector<uint32_t> pixels(9, 0xff000000u);
  pixels[4] = 0xff0000ffu;
  ASSERT_TRUE(scene.complete(pixels, 9, 1));
  // Both platforms use radius 2 here. Two clamped box passes spread the
  // impulse, preserving opaque alpha and rounding each platform's pass.
  const uint32_t red[] = {10, 20, 31, 41, 51, 41, 31, 20, 10};
  for (int x = 0; x < 9; ++x) {
    EXPECT_EQ(scene.sample(x, 0), 0xff000000u | red[x]) << "x=" << x;
  }
  EXPECT_EQ(scene.requestCount, 1u);

  // A genuinely 2D input distinguishes Fresco's H/V quantization from vImage's
  // single quantization per 2D pass. These are direct clamped-sum goldens.
  auto planeProps = std::make_shared<ImageProps>();
  planeProps->blurRadius = 2;
  ImageScene plane(-127, {3, 3}, planeProps, 1, ImageResizeMode::Stretch);
  std::vector<uint32_t> input = {2, 73, 199, 18, 110, 242, 111, 35, 127};
  for (auto& pixel : input)
    pixel |= 0xff000000u;
  ASSERT_TRUE(plane.complete(input, 3, 3));
#ifdef __ANDROID__
  const uint32_t expected[] = {61, 102, 143, 70, 102, 134, 79, 102, 125};
#else
  const uint32_t expected[] = {60, 102, 143, 69, 102, 134, 78, 102, 125};
#endif
  for (int y = 0; y < 3; ++y) {
    for (int x = 0; x < 3; ++x)
      EXPECT_EQ(plane.sample(x, y), 0xff000000u | expected[y * 3 + x]);
  }
}

TEST_F(SkiaFrameTest, imageBlurConvertsPlatformRadiusBeforeResizing) {
  auto props = std::make_shared<ImageProps>();
  props->blurRadius = 4;
#ifdef __ANDROID__
  constexpr Float density = 2;
  constexpr float decodedScale = 1;
  constexpr uint32_t expectedRed = 28; // floor(4 * 2) / 2 = 4.
#else
  constexpr Float density = 3;
  constexpr float decodedScale = 2;
  constexpr uint32_t expectedRed = 36; // UIImage scale gives box width 7.
#endif
  // Stretch keeps the 9x1 decoded source at 9x1 layout points, isolating radius
  // conversion from the intrinsic-size rules of center/none/repeat.
  ImageScene scene(-122, {9, 1}, props, density, ImageResizeMode::Stretch);
  std::vector<uint32_t> pixels(9, 0xff000000u);
  pixels[4] = 0xff0000ffu;
  ASSERT_TRUE(scene.complete(pixels, 9, 1, decodedScale));
  EXPECT_EQ(scene.sample(4, 0), 0xff000000u | expectedRed);
}

void updateImageBlur(ImageScene& scene, Float radius) {
  auto next = scene.image;
  auto props = std::make_shared<ImageProps>(
      *std::static_pointer_cast<const ImageProps>(next.props));
  props->blurRadius = radius;
  next.props = props;
  scene.update(next);
}

TEST_F(SkiaFrameTest, imageBlurCacheDoesNotAccumulateAndTracksRadiusUpdates) {
  auto props = std::make_shared<ImageProps>();
  props->blurRadius = 4;
  ImageScene scene(-123, {9, 1}, props, 1, ImageResizeMode::Stretch);
  std::vector<uint32_t> pixels(9, 0xff000000u);
  pixels[4] = 0xff0000ffu;
  ASSERT_TRUE(scene.complete(pixels, 9, 1));
  const auto blurredRevision = scene.revision();
  for (int draw = 0; draw < 8; ++draw) {
    EXPECT_EQ(scene.sample(4, 0), 0xff000033u);
    EXPECT_EQ(scene.sample(0, 0), 0xff00000au);
    EXPECT_EQ(scene.revision(), blurredRevision);
  }
  auto changeRadius = [&](Float radius) {
    const auto oldRevision = scene.revision();
    updateImageBlur(scene, radius);
    EXPECT_NE(scene.revision(), oldRevision);
    uint32_t stale{};
    EXPECT_FALSE(
        skia::rasterNode(
            scene.surface,
            scene.image.tag,
            oldRevision,
            &stale,
            1,
            1,
            4,
            1,
            4,
            0));
    EXPECT_EQ(scene.requestCount, 1u);
  };
  for (Float radius :
       {Float{0},
        Float{-4},
        std::numeric_limits<Float>::quiet_NaN(),
        std::numeric_limits<Float>::infinity(),
        -std::numeric_limits<Float>::infinity()}) {
    changeRadius(radius);
    EXPECT_EQ(scene.sample(4, 0), 0xff0000ffu);
    EXPECT_EQ(scene.sample(0, 0), 0xff000000u);
  }
  changeRadius(2); // Both platforms now use radius 1, not the cached radius 2.
  EXPECT_EQ(scene.sample(4, 0), 0xff000055u);
  EXPECT_EQ(scene.sample(0, 0), 0xff000000u);
  changeRadius(4);
  EXPECT_EQ(scene.sample(4, 0), 0xff000033u);
  EXPECT_EQ(scene.sample(0, 0), 0xff00000au);
}

TEST_F(SkiaFrameTest, imageBlurDoesNotMutateSharedDecodedPixels) {
  const auto baseline = skia::imagePixelUsage();
  auto blurredProps = std::make_shared<ImageProps>();
  blurredProps->blurRadius = 4;
  ImageScene blurred(-124, {9, 1}, blurredProps, 1, ImageResizeMode::Stretch);
  ImageScene plain(
      -125,
      {9, 1},
      std::make_shared<ImageProps>(),
      1,
      ImageResizeMode::Stretch);
  std::vector<uint32_t> pixels(9, 0xff000000u);
  pixels[4] = 0xff0000ffu;
  auto shared = skia::completeImage(
      blurred.surface,
      blurred.image.tag,
      blurred.request,
      pixels.data(),
      9,
      1,
      9 * sizeof(uint32_t),
      "https://example.com/repeat-tile.png");
  ASSERT_TRUE(shared);
  ASSERT_TRUE(
      skia::tryReuseImage(
          plain.surface,
          plain.image.tag,
          plain.request,
          shared,
          "https://example.com/repeat-tile.png"));
  unsigned computations = 0;
  for (auto id : {blurred.surface, plain.surface})
    skia::setImagePreparationObserverForTesting(id, [&] { ++computations; });
  EXPECT_EQ(blurred.sample(4, 0), 0xff000033u);
  EXPECT_EQ(plain.sample(4, 0), 0xff0000ffu);
  EXPECT_EQ(plain.sample(0, 0), 0xff000000u);
  updateImageBlur(plain, 4);
  EXPECT_EQ(plain.sample(4, 0), 0xff000033u);
  EXPECT_EQ(computations, 1u);
  EXPECT_EQ(skia::imagePixelUsage().decodedBytes, baseline.decodedBytes + 36);
  EXPECT_EQ(skia::imagePixelUsage().derivedBytes, baseline.derivedBytes + 36);
  updateImageBlur(plain, 2);
  EXPECT_EQ(plain.sample(4, 0), 0xff000055u);
  EXPECT_EQ(blurred.sample(4, 0), 0xff000033u);
  EXPECT_EQ(computations, 2u);
  EXPECT_EQ(skia::imagePixelUsage().derivedBytes, baseline.derivedBytes + 72);
  updateImageBlur(blurred, 0);
  EXPECT_EQ(blurred.sample(4, 0), 0xff0000ffu);
  EXPECT_EQ(plain.sample(4, 0), 0xff000055u);
  updateImageBlur(plain, 0);
  EXPECT_EQ(plain.sample(4, 0), 0xff0000ffu);
  EXPECT_EQ(blurred.sample(4, 0), 0xff0000ffu);
  EXPECT_EQ(blurred.requestCount, 1u);
  EXPECT_EQ(plain.requestCount, 1u);
  // Keeping the source alive does not retain an unused derived radius.
  updateImageBlur(plain, 4);
  EXPECT_EQ(plain.sample(4, 0), 0xff000033u);
  EXPECT_EQ(computations, 3u);
  std::weak_ptr<const skia::DecodedImage> lifetime = shared;
  shared.reset();
  skia::detach(blurred.surface);
  EXPECT_FALSE(lifetime.expired());
  skia::detach(plain.surface);
  EXPECT_TRUE(lifetime.expired());
  EXPECT_EQ(skia::imagePixelUsage().decodedBytes, baseline.decodedBytes);
  EXPECT_EQ(skia::imagePixelUsage().derivedBytes, baseline.derivedBytes);
}

TEST_F(SkiaFrameTest, imageBlurRunsBeforeRepeatAndPreservesTintedAlpha) {
  {
    auto props = std::make_shared<ImageProps>();
    props->blurRadius = 4;
    ImageScene scene(-126, {18, 1}, props, 1, ImageResizeMode::Repeat);
    std::vector<uint32_t> pixels(9, 0xff000000u);
    pixels[0] = 0xff0000ffu;
    ASSERT_TRUE(scene.complete(pixels, 9, 1));
    // Clamp the single source image before tiling: the end of a tile must not
    // receive red from the start of its neighbor, as a post-repeat blur would.
    EXPECT_EQ(scene.sample(0, 0), 0xff00007au);
    EXPECT_EQ(scene.sample(8, 0), 0xff000000u);
    EXPECT_EQ(scene.sample(9, 0), 0xff00007au);
    EXPECT_EQ(scene.sample(17, 0), 0xff000000u);
  }
  {
    auto props = std::make_shared<ImageProps>();
    props->blurRadius = 4;
    props->tintColor = blackColor();
    ImageScene scene(-126, {9, 1}, props, 1, ImageResizeMode::Stretch);
    std::vector<uint32_t> pixels(9, 0u);
    pixels[4] =
        0xffffffffu; // Premultiplied opaque white on transparent pixels.
    ASSERT_TRUE(scene.complete(pixels, 9, 1));
    EXPECT_EQ(scene.sample(4, 0), 0x33000000u);
    EXPECT_EQ(scene.sample(0, 0), 0x0a000000u);
    EXPECT_EQ(scene.sample(8, 0), 0x0a000000u);
  }
}

// Never join from the observer: the red implementation invokes it under the
// surface lock. Its worker must be allowed to finish after rasterNode returns.
struct ImagePreparationProbe {
  SurfaceId surface;
  std::thread worker;
  std::promise<void> completed;
  std::future<void> completion{completed.get_future()};
  bool finishedWhilePreparing{};
  unsigned calls{};

  ImagePreparationProbe(SurfaceId id, std::function<void()> action)
      : surface(id) {
    skia::setImagePreparationObserverForTesting(surface, [this, action] {
      ++calls;
      // A broken implementation may invoke the callback more than once; do
      // not replace a joinable thread or set the promise twice in that case.
      if (calls != 1)
        return;
      worker = std::thread([this, action] {
        skia::setImagePreparationObserverForTesting(surface, {});
        action();
        completed.set_value();
      });
      finishedWhilePreparing = completion.wait_for(std::chrono::seconds(2)) ==
          std::future_status::ready;
    });
  }

  void join() {
    if (worker.joinable())
      worker.join();
  }

  ~ImagePreparationProbe() {
    join();
    skia::setImagePreparationObserverForTesting(surface, {});
  }
};

std::vector<uint32_t> preparationImpulse() {
  std::vector<uint32_t> pixels(9, 0xff000000u);
  pixels[4] = 0xff0000ffu;
  return pixels;
}

bool rasterPreparedImage(
    SurfaceId surface,
    Tag tag,
    int revision,
    uint32_t& pixel) {
  return skia::rasterNode(
      surface, tag, revision, &pixel, 1, 1, sizeof(pixel), 1, 4, 0);
}

int imagePreparationFrameRevision(SurfaceId surface, Tag tag) {
  const auto entries = skia::frame(surface, surface);
  for (size_t i = 1; i + 3 < entries.size();
       i += skia::frameEntryWords(entries[i + 2])) {
    if (entries[i + 1] == tag)
      return entries[i + 3];
  }
  ADD_FAILURE() << "No frame entry for tag " << tag;
  return 0;
}

TEST_F(SkiaFrameTest, deferredBlurCoalescesRetriesAndIgnoresRetiredWork) {
  std::vector<std::function<void()>> tasks;
  int invalidations = 0;
  auto props = std::make_shared<ImageProps>();
  props->blurRadius = 4;
  auto schedule = [&](auto task) { tasks.push_back(std::move(task)); };
  ImageScene scene(-260, {9, 1}, props, 1, ImageResizeMode::Stretch, {},
                   [&] { ++invalidations; },
                   schedule);
  ASSERT_TRUE(scene.complete(preparationImpulse(), 9, 1));
  skia::FrameHandle frame;
  skia::HitFrameHandle hits;
  auto entries = skia::frame(scene.surface, scene.surface, hits, frame);
  ASSERT_GE(entries.size(), 5u);
  uint32_t output = 0x12345678;
  auto draw = [&] {
    return skia::rasterNode(scene.surface, scene.image.tag, entries[4],
                            &output, 1, 1, sizeof(output), 1, 4, 0, frame);
  };
  auto prepare = [&] {
    return skia::prepareFrameImages(
        scene.surface, scene.image.tag, entries[4], frame, schedule);
  };
  auto before = invalidations;
  EXPECT_FALSE(draw());
  EXPECT_FALSE(prepare());
  EXPECT_FALSE(draw());
  EXPECT_EQ(invalidations, before);
  EXPECT_EQ(output, 0x12345678u);
  ASSERT_EQ(tasks.size(), 1u);
  tasks.front()();
  tasks.clear();
  EXPECT_EQ(invalidations, before + 1);
  for (int i = 0; i < 2; ++i) {
    output = 0x12345678;
    EXPECT_TRUE(prepare());
    EXPECT_TRUE(draw());
    EXPECT_EQ(output, 0xff000033u);
  }
  EXPECT_TRUE(tasks.empty());
  EXPECT_EQ(invalidations, before + 1);

  skia::trimRasterCaches(scene.surface);
  EXPECT_FALSE(draw());
  EXPECT_EQ(tasks.size(), 1u);
  skia::detach(scene.surface);
  before = invalidations;
  for (auto& task : tasks) {
    task();
  }
  EXPECT_EQ(invalidations, before);
}

TEST_F(SkiaFrameTest, deferredBlurReservesCapacityBeforeDispatch) {
  std::vector<std::function<void()>> tasks;
  std::array<int, 5> invalidations{};
  std::vector<std::unique_ptr<ImageScene>> scenes;
  auto draw = [](ImageScene& scene) {
    skia::FrameHandle frame;
    skia::HitFrameHandle hits;
    auto entries = skia::frame(scene.surface, scene.surface, hits, frame);
    uint32_t output{};
    return skia::rasterNode(scene.surface, scene.image.tag, entries.at(4),
                            &output, 1, 1, sizeof(output), 1, 4, 0, frame);
  };
  for (int i = 0; i < 5; ++i) {
    auto props = std::make_shared<ImageProps>();
    props->blurRadius = 4;
    auto& scene = *scenes.emplace_back(std::make_unique<ImageScene>(
        -270 - i, Size{9, 1}, props, 1, ImageResizeMode::Stretch,
        skia::CancelImage{}, [&, i] { ++invalidations[i]; },
        [&](auto task) { tasks.push_back(std::move(task)); }));
    ASSERT_TRUE(scene.complete(preparationImpulse(), 9, 1));
    EXPECT_FALSE(draw(scene));
  }
  ASSERT_EQ(tasks.size(), 4u);
  auto before = invalidations.back();
  tasks.front()();
  EXPECT_EQ(invalidations.back(), before + 1);
  EXPECT_FALSE(draw(*scenes.back()));
  ASSERT_EQ(tasks.size(), 5u);
  for (size_t i = 1; i < tasks.size(); ++i)
    tasks[i]();
  for (auto& scene : scenes)
    EXPECT_TRUE(draw(*scene));
}

TEST_F(SkiaFrameTest, abandonedPreparationsReturnCapacityBeforeExecutorRuns) {
  std::vector<std::function<void()>> tasks;
  std::vector<std::unique_ptr<ImageScene>> scenes;
  auto prepare = [&](ImageScene& scene) {
    skia::FrameHandle frame;
    skia::HitFrameHandle hits;
    auto entries = skia::frame(scene.surface, scene.surface, hits, frame);
    return skia::prepareFrameImages(
        scene.surface, scene.image.tag, entries.at(4), frame,
        [&](auto task) { tasks.push_back(std::move(task)); });
  };
  for (int i = 0; i < 5; ++i) {
    auto props = std::make_shared<ImageProps>();
    props->blurRadius = 4;
    auto& scene = *scenes.emplace_back(std::make_unique<ImageScene>(
        -290 - i, Size{9, 1}, props, 1, ImageResizeMode::Stretch));
    ASSERT_TRUE(scene.complete(preparationImpulse(), 9, 1));
    EXPECT_FALSE(prepare(scene));
  }
  ASSERT_EQ(tasks.size(), 4u);
  scenes.front().reset();
  EXPECT_FALSE(prepare(*scenes.back()));
  ASSERT_EQ(tasks.size(), 4u);
  tasks.front() = {};
  EXPECT_FALSE(prepare(*scenes.back()));
  ASSERT_EQ(tasks.size(), 5u);
  // The executor retains a copy, so dropping one reference cannot return a slot.
  auto copy = tasks[1];
  tasks[1] = {};
  EXPECT_FALSE(prepare(*scenes[1]));
  ASSERT_EQ(tasks.size(), 5u);
  copy = {};
  EXPECT_FALSE(prepare(*scenes[1]));
  ASSERT_EQ(tasks.size(), 6u);
  for (size_t i = 2; i < tasks.size(); ++i)
    tasks[i]();
  for (size_t i = 1; i < scenes.size(); ++i)
    EXPECT_TRUE(prepare(*scenes[i]));
}

TEST_F(
    SkiaFrameTest,
    imagePreparationAllowsRadiusMutationAndRejectsStaleOutput) {
  auto props = std::make_shared<ImageProps>();
  props->blurRadius = 4;
  ImageScene scene(-131, {9, 1}, props, 1, ImageResizeMode::Stretch);
  ASSERT_TRUE(scene.complete(preparationImpulse(), 9, 1));
  const auto revision = scene.revision();
  const auto tag = scene.image.tag;
  ImagePreparationProbe probe(
      scene.surface, [&] { updateImageBlur(scene, 2); });
  constexpr uint32_t sentinel = 0x12345678u;
  uint32_t output = sentinel;
  const bool painted =
      rasterPreparedImage(scene.surface, tag, revision, output);
  probe.join();
  EXPECT_EQ(probe.calls, 1u);
  EXPECT_TRUE(probe.finishedWhilePreparing);
  EXPECT_FALSE(painted);
  EXPECT_EQ(output, sentinel);
  EXPECT_NE(scene.revision(), revision);
  EXPECT_FALSE(rasterPreparedImage(scene.surface, tag, revision, output));
  EXPECT_EQ(output, sentinel);
  EXPECT_EQ(scene.sample(4, 0), 0xff000055u);
}

TEST_F(SkiaFrameTest, imagePreparationRejectsReplacedPixelsWithinSameRequest) {
  auto props = std::make_shared<ImageProps>();
  props->blurRadius = 4;
  ImageScene scene(-132, {9, 1}, props, 1, ImageResizeMode::Stretch);
  ASSERT_TRUE(scene.complete(preparationImpulse(), 9, 1));
  const auto revision = scene.revision();
  const auto request = scene.request;
  bool completedReplacement = false;
  ImagePreparationProbe probe(scene.surface, [&] {
    completedReplacement =
        scene.complete(std::vector<uint32_t>(9, 0xff00ff00u), 9, 1);
  });
  constexpr uint32_t sentinel = 0x12345678u;
  uint32_t output = sentinel;
  const bool painted =
      rasterPreparedImage(scene.surface, scene.image.tag, revision, output);
  probe.join();
  EXPECT_TRUE(probe.finishedWhilePreparing);
  EXPECT_TRUE(completedReplacement);
  EXPECT_EQ(scene.request, request);
  EXPECT_EQ(scene.requestCount, 1u);
  EXPECT_FALSE(painted);
  EXPECT_EQ(output, sentinel);
  EXPECT_NE(scene.revision(), revision);
  EXPECT_EQ(scene.sample(4, 0), 0xff00ff00u);
}

TEST_F(
    SkiaFrameTest,
    imagePreparationRejectsRecreatedSurfaceWithMatchingRevision) {
  auto props = std::make_shared<ImageProps>();
  props->blurRadius = 4;
  ImageScene scene(-133, {9, 1}, props, 1, ImageResizeMode::Stretch);
  ASSERT_TRUE(scene.complete(preparationImpulse(), 9, 1));
  const auto revision = scene.revision();
  const auto tag = scene.image.tag;
  std::unique_ptr<ImageScene> replacement;
  bool completedReplacement = false;
  ImagePreparationProbe probe(scene.surface, [&] {
    skia::detach(scene.surface);
    auto nextProps = std::make_shared<ImageProps>();
    nextProps->blurRadius = 4;
    replacement = std::make_unique<ImageScene>(
        scene.surface, Size{9, 1}, nextProps, 1, ImageResizeMode::Stretch);
    completedReplacement =
        replacement->complete(std::vector<uint32_t>(9, 0xff00ff00u), 9, 1);
  });
  constexpr uint32_t sentinel = 0x12345678u;
  uint32_t output = sentinel;
  const bool painted =
      rasterPreparedImage(scene.surface, tag, revision, output);
  probe.join();
  EXPECT_TRUE(probe.finishedWhilePreparing);
  EXPECT_TRUE(completedReplacement);
  EXPECT_FALSE(painted);
  EXPECT_EQ(output, sentinel);
  ASSERT_TRUE(replacement);
  EXPECT_EQ(replacement->image.tag, tag);
  EXPECT_EQ(replacement->revision(), revision);
  // A fresh call is allowed to target the new surface with the same public
  // identifiers; only the in-flight call belongs to the retired incarnation.
  EXPECT_EQ(replacement->sample(4, 0), 0xff00ff00u);
}

TEST_F(SkiaFrameTest, imagePreparationRejectsDeletedAndRecreatedImageTag) {
  auto props = std::make_shared<ImageProps>();
  props->blurRadius = 4;
  ImageScene scene(-134, {9, 1}, props, 1, ImageResizeMode::Stretch);
  ASSERT_TRUE(scene.complete(preparationImpulse(), 9, 1));
  const auto revision = scene.revision();
  const auto request = scene.request;
  bool mounted = false, completedReplacement = false;
  ImagePreparationProbe probe(scene.surface, [&] {
    ShadowViewMutationList projected;
    mounted = skia::mount(
        {scene.surface,
         ++scene.transaction,
         {ShadowViewMutation::RemoveMutation(scene.surface, scene.image, 0),
          ShadowViewMutation::DeleteMutation(scene.image),
          ShadowViewMutation::CreateMutation(scene.image),
          ShadowViewMutation::InsertMutation(scene.surface, scene.image, 0)},
         {}},
        projected);
    completedReplacement =
        scene.complete(std::vector<uint32_t>(9, 0xff00ff00u), 9, 1);
  });
  constexpr uint32_t sentinel = 0x12345678u;
  uint32_t output = sentinel;
  const bool painted =
      rasterPreparedImage(scene.surface, scene.image.tag, revision, output);
  probe.join();
  EXPECT_TRUE(probe.finishedWhilePreparing);
  EXPECT_TRUE(mounted);
  EXPECT_TRUE(completedReplacement);
  EXPECT_NE(scene.request, request);
  EXPECT_FALSE(painted);
  EXPECT_EQ(output, sentinel);
  EXPECT_NE(scene.revision(), revision);
  EXPECT_EQ(scene.sample(4, 0), 0xff00ff00u);
}

TEST_F(SkiaFrameTest, trimDuringSiblingBlurStillPaintsTheWholeFilteredLayer) {
  auto props = std::make_shared<ImageProps>();
  props->blurRadius = 4;
  ImageScene scene(-181, {9, 1}, props, 1, ImageResizeMode::Stretch);
  ASSERT_TRUE(scene.complete(preparationImpulse(), 9, 1));
  auto sibling = scene.image;
  sibling.tag = 43;
  sibling.layoutMetrics.frame.origin.x += 12;
  ShadowView group;
  group.surfaceId = scene.surface;
  group.tag = 41;
  group.componentHandle = ViewShadowNode::Handle();
  group.layoutMetrics.frame.size = {32, 16};
  auto filtered = std::make_shared<ViewProps>();
  filtered->filter = {
      {FilterType::DropShadow, DropShadowParams{4, 0, 0, blackColor()}}};
  group.props = filtered;
  ShadowViewMutationList projected;
  ASSERT_TRUE(skia::mount(
      {scene.surface, ++scene.transaction,
       {ShadowViewMutation::RemoveMutation(scene.surface, scene.image, 0),
        ShadowViewMutation::CreateMutation(group),
        ShadowViewMutation::CreateMutation(sibling),
        ShadowViewMutation::InsertMutation(scene.surface, group, 0),
        ShadowViewMutation::InsertMutation(group.tag, scene.image, 0),
        ShadowViewMutation::InsertMutation(group.tag, sibling, 1)}, {}},
      projected));
  const auto pixels = preparationImpulse();
  ASSERT_TRUE(skia::completeImage(
      scene.surface, sibling.tag, scene.request, pixels.data(), 9, 1, 36));
  unsigned calls = 0;
  skia::setImagePreparationObserverForTesting(scene.surface, [&] {
    if (++calls == 2)
      skia::trimRasterCaches(scene.surface);
  });
  std::array<uint32_t, 13> row{};
  auto revision = imagePreparationFrameRevision(scene.surface, group.tag);
  ASSERT_TRUE(skia::rasterNode(
      scene.surface, group.tag, revision, row.data(), row.size(), 1,
      sizeof(row), 1, 7, 5));
  EXPECT_EQ(row.front(), 0xff000033u);
  EXPECT_EQ(row.back(), 0xff000033u);
  EXPECT_EQ(calls, 3u);
}

TEST_F(SkiaFrameTest, filteredImagePreparationReleasesLockAndReusesWarmResult) {
  auto props = std::make_shared<ImageProps>();
  props->blurRadius = 4;
  ImageScene scene(-135, {9, 1}, props, 1, ImageResizeMode::Stretch);
  ASSERT_TRUE(scene.complete(preparationImpulse(), 9, 1));
  ShadowView group;
  group.surfaceId = scene.surface;
  group.tag = 41;
  group.componentHandle = ViewShadowNode::Handle();
  group.layoutMetrics.frame.size = {20, 20};
  auto groupProps = std::make_shared<ViewProps>();
  groupProps->filter = {
      {FilterType::DropShadow, DropShadowParams{4, 0, 0, blackColor()}}};
  group.props = groupProps;
  ShadowViewMutationList projected;
  ASSERT_TRUE(
      skia::mount(
          {scene.surface,
           ++scene.transaction,
           {ShadowViewMutation::RemoveMutation(scene.surface, scene.image, 0),
            ShadowViewMutation::CreateMutation(group),
            ShadowViewMutation::InsertMutation(scene.surface, group, 0),
            ShadowViewMutation::InsertMutation(group.tag, scene.image, 0)},
           {}},
          projected));
  // Query the group's own entry, not ImageScene::revision(), which assumes the
  // Image is the first root entry. The child is painted inside a real filter.
  const auto revision = imagePreparationFrameRevision(scene.surface, group.tag);
  const auto entries = skia::frame(scene.surface, scene.surface);
  ASSERT_GE(entries.size(), 5u);
  EXPECT_NE(entries[3], 0);
  bool queryCompleted = false;
  ImagePreparationProbe probe(scene.surface, [&] {
    queryCompleted = !skia::frame(scene.surface, scene.surface).empty();
  });
  auto rasterGroup = [&](uint32_t& output) {
    return skia::rasterNode(
        scene.surface,
        group.tag,
        revision,
        &output,
        1,
        1,
        sizeof(output),
        1,
        7,
        5);
  };
  uint32_t output = 0x12345678u;
  const bool painted = rasterGroup(output);
  probe.join();
  EXPECT_TRUE(probe.finishedWhilePreparing);
  EXPECT_EQ(probe.calls, 1u);
  EXPECT_TRUE(queryCompleted);
  EXPECT_TRUE(painted);
  EXPECT_EQ(output, 0xff000033u);
  std::atomic<unsigned> warmCalls{0};
  skia::setImagePreparationObserverForTesting(
      scene.surface, [&] { ++warmCalls; });
  output = 0;
  EXPECT_TRUE(rasterGroup(output));
  EXPECT_EQ(output, 0xff000033u);
  EXPECT_TRUE(rasterGroup(output));
  skia::setImagePreparationObserverForTesting(scene.surface, {});
  EXPECT_EQ(warmCalls.load(), 0u);

  // A second cold image in the same layer must be released at teardown even
  // while preparation of the first image is paused outside the scene lock.
  const auto firstRequest = scene.request;
  auto sibling = scene.image;
  sibling.tag = 43;
  sibling.layoutMetrics.frame.origin = {3, 10};
  ASSERT_TRUE(skia::mount(
      {scene.surface,
       ++scene.transaction,
       {ShadowViewMutation::CreateMutation(sibling),
        ShadowViewMutation::InsertMutation(group.tag, sibling, 1)},
       {}},
      projected));
  const auto secondRequest = scene.request;
  ASSERT_NE(firstRequest, secondRequest);
  const auto pixels = preparationImpulse();
  const auto complete = [&](Tag tag, uint64_t request) {
    return skia::completeImage(
        scene.surface, tag, request, pixels.data(), 9, 1, 9 * sizeof(uint32_t));
  };
  ASSERT_TRUE(complete(scene.image.tag, firstRequest));
  std::weak_ptr<const skia::DecodedImage> later =
      complete(sibling.tag, secondRequest);
  ASSERT_FALSE(later.expired());
  const auto nextRevision =
      imagePreparationFrameRevision(scene.surface, group.tag);
  unsigned prepared = 0;
  skia::setImagePreparationObserverForTesting(
      scene.surface, [&] { ++prepared; });
  EXPECT_TRUE(skia::rasterNode(
      scene.surface,
      group.tag,
      nextRevision,
      &output,
      1,
      1,
      sizeof(output),
      1,
      7,
      10));
  EXPECT_EQ(output, 0xff000033u);
  EXPECT_EQ(prepared, 2u);

  ASSERT_TRUE(complete(scene.image.tag, firstRequest));
  later = complete(sibling.tag, secondRequest);
  ASSERT_FALSE(later.expired());
  ImagePreparationProbe retire(scene.surface, [&] {
    skia::detach(scene.surface);
    EXPECT_TRUE(later.expired());
  });
  output = 0x12345678u;
  EXPECT_FALSE(skia::rasterNode(
      scene.surface,
      group.tag,
      imagePreparationFrameRevision(scene.surface, group.tag),
      &output,
      1,
      1,
      sizeof(output),
      1,
      7,
      10));
  retire.join();
  EXPECT_TRUE(retire.finishedWhilePreparing);
  EXPECT_EQ(output, 0x12345678u);
}

TEST_F(
    SkiaFrameTest,
    concurrentImagePreparationComputesOnceWithoutBlockingFrameQueries) {
  auto props = std::make_shared<ImageProps>();
  props->blurRadius = 4;
  ImageScene scene(-136, {9, 1}, props, 1, ImageResizeMode::Stretch);
  auto peerProps = std::make_shared<ImageProps>(*props);
  ImageScene peer(-162, {9, 1}, peerProps, 1, ImageResizeMode::Stretch);
  const auto pixels = preparationImpulse();
  auto source = skia::completeImage(
      scene.surface,
      scene.image.tag,
      scene.request,
      pixels.data(),
      9,
      1,
      9 * sizeof(uint32_t));
  ASSERT_TRUE(source);
  ASSERT_TRUE(skia::tryReuseImage(
      peer.surface, peer.image.tag, peer.request, source, "shared"));
  const auto revision = scene.revision();
  const auto surface = scene.surface;
  const auto tag = scene.image.tag;
  std::atomic<unsigned> calls{0};
  std::promise<void> entered, release, secondStarted, queryDone;
  auto enteredFuture = entered.get_future();
  auto releaseFuture = release.get_future().share();
  auto startedFuture = secondStarted.get_future();
  auto queryFuture = queryDone.get_future();
  skia::setImagePreparationObserverForTesting(surface, [&] {
    if (calls.fetch_add(1) == 0) {
      entered.set_value();
      // The main thread always releases the gate before joining. The fallback
      // also bounds the observer if an unexpected path fails to reach release.
      releaseFuture.wait_for(std::chrono::seconds(8));
    }
  });
  uint32_t firstOutput = 0, secondOutput = 0;
  bool firstPainted = false, secondPainted = false, queried = false;
  std::thread first([&] {
    firstPainted = rasterPreparedImage(surface, tag, revision, firstOutput);
  });
  const bool didEnter = enteredFuture.wait_for(std::chrono::seconds(2)) ==
      std::future_status::ready;
  std::thread second([&] {
    secondStarted.set_value();
    secondPainted = rasterPreparedImage(surface, tag, revision, secondOutput);
  });
  const bool didStartSecond = startedFuture.wait_for(std::chrono::seconds(2)) ==
      std::future_status::ready;
  uint32_t peerOutput{};
  bool peerPainted = false;
  skia::setImagePreparationObserverForTesting(peer.surface, [&] { ++calls; });
  std::thread peerDraw([&] {
    peerPainted = rasterPreparedImage(
        peer.surface, peer.image.tag, peer.revision(), peerOutput);
  });
  // Keep the observer installed until both draws finish: clearing it here
  // would hide a buggy second computation from the callback counter.
  std::thread query([&] {
    queried = !skia::frame(surface, surface).empty();
    queryDone.set_value();
  });
  const bool queriedWhilePreparing =
      queryFuture.wait_for(std::chrono::seconds(2)) ==
      std::future_status::ready;
  release.set_value();
  first.join();
  second.join();
  query.join();
  peerDraw.join();
  skia::setImagePreparationObserverForTesting(peer.surface, {});
  EXPECT_TRUE(peerPainted);
  EXPECT_EQ(peerOutput, 0xff000033u);
  skia::setImagePreparationObserverForTesting(surface, {});
  EXPECT_TRUE(didEnter);
  EXPECT_TRUE(didStartSecond);
  EXPECT_TRUE(queriedWhilePreparing);
  EXPECT_TRUE(queried);
  EXPECT_TRUE(firstPainted);
  EXPECT_TRUE(secondPainted);
  EXPECT_EQ(firstOutput, 0xff000033u);
  EXPECT_EQ(secondOutput, 0xff000033u);
  EXPECT_EQ(calls.load(), 1u);
}

TEST_F(SkiaFrameTest, imageBlurCanStopDuringInitializationAndOutput) {
  constexpr int height = 96;
  constexpr size_t stride = 4;
  std::array<uint8_t, height * stride> input, output;
  input.fill(90);
  for (bool vertical : {false, true}) {
    output.fill(0);
    int checks = 0;
    EXPECT_FALSE(skia::detail::imageBoxBlurPass(
        input.data(),
        stride,
        output.data(),
        1,
        height,
        64,
        true,
        vertical,
        [&] { return ++checks == 2; }));
    EXPECT_EQ(checks, 2);
    // A vertical pass can stop while summing its initial window. A
    // horizontal pass has already produced some rows when it stops.
    EXPECT_EQ(output.front(), vertical ? 0 : 90);
    EXPECT_EQ(output.back(), 0);
    EXPECT_TRUE(skia::detail::imageBoxBlurPass(
        input.data(), stride, output.data(), 1, height, 64, true, vertical));
    EXPECT_EQ(output, input);
  }
}

TEST_F(SkiaFrameTest, blurWorkspaceSelectsPackedOrSingleChannelScratch) {
  using namespace skia::detail;
  EXPECT_EQ(imageBlurWorkspace(1, 1, 2).reservation, 40u);
  auto tight = imageBlurWorkspace(1, 1, 2, 0);
  EXPECT_EQ(tight.channelsPerPass, 1u);
  EXPECT_EQ(tight.reservation, 13u);
  EXPECT_EQ(
      imageBlurWorkspace(3072, 2048, 2, 40 * 1024 * 1024).channelsPerPass, 1u);
  EXPECT_GT(imageBlurWorkspace(3800, 2048, 2, 34 * 1024 * 1024).bandRows, 0);
  EXPECT_EQ(imageBlurWorkspace(1, 8388603, 2).reservation, imageBlurBudget - 8);
  EXPECT_EQ(imageBlurWorkspace(1, 8388604, 2).channelsPerPass, 4u);
  EXPECT_EQ(imageBlurWorkspace(1, 8388604, 2).reservation, imageBlurBudget);
  EXPECT_EQ(imageBlurWorkspace(1, 8388605, 2).channelsPerPass, 1u);
  EXPECT_EQ(
      imageBlurWorkspace(4096, 2048, 2).reservation, 40 * 1024 * 1024u + 32768);
  // The output alone fills the soft budget. Include both band buffers and column sums,
  // or the single scratch plane and its column sums when the halo exceeds the image.
  constexpr size_t output = 4096u * 4096 * 4;
  EXPECT_EQ(imageBlurWorkspace(4096, 4096, 2).reservation, output + 2 * 72 * 4096 * 4 + 4096 * 4 * 8);
  EXPECT_EQ(imageBlurWorkspace(4096, 4096, 65536).reservation, output + 4096 * 4096 + 4096 * 8);
  EXPECT_EQ(imageBlurWorkspace(INT_MAX, INT_MAX, 2).reservation, std::numeric_limits<size_t>::max());
}

TEST_F(SkiaFrameTest, bandedBlurMatchesWholeImageAtSeamsAndClampedEdges) {
  using namespace skia::detail;
  constexpr int width = 19, height = 137, stride = 4 * width + 3;
  std::vector<uint8_t> source(stride * height), packed(width * height * 4),
      banded(packed.size());
  for (size_t i = 0; i < source.size(); ++i)
    source[i] = static_cast<uint8_t>(17 * i + i / 13);
  for (bool separateAxes : {false, true}) {
    for (uint32_t radius : {1u, 7u, 33u, 160u}) {
      ASSERT_TRUE(blurImagePixels(
          source.data(),
          stride,
          packed.data(),
          width,
          height,
          radius,
          separateAxes,
          imageBlurWorkspace(width, height, radius),
          {}));
      ASSERT_TRUE(blurImageBands(
          source.data(),
          stride,
          banded.data(),
          width,
          height,
          radius,
          17,
          separateAxes,
          {}));
      EXPECT_EQ(banded, packed);
    }
  }
  EXPECT_GT(imageBlurWorkspace(6656, 2048, 2).bandRows, 0);
  EXPECT_LT(imageBlurWorkspace(6656, 2048, 2).reservation, imageBlurBudget);
  EXPECT_EQ(imageBlurWorkspace(6656, 2048, 65536).bandRows, 0);
}

TEST_F(SkiaFrameTest, singleChannelBlurMatchesPackedPixelsWithPaddedRows) {
  using skia::detail::imageBoxBlurPass;
  constexpr int width = 11, height = 7, stride = 4 * width + 5;
  std::array<uint8_t, stride * height> source;
  for (size_t i = 0; i < source.size(); ++i)
    source[i] = static_cast<uint8_t>(i * i + 43 * i);
  for (auto radius : {2u, 16u}) {
    for (bool separateAxes : {false, true}) {
      std::array<uint8_t, width * height * 4> scratch{}, packed{},
          interleaved{};
      std::array<uint8_t, width * height> plane{};
      ASSERT_TRUE(imageBoxBlurPass(
          source.data(),
          stride,
          scratch.data(),
          width,
          height,
          radius,
          true,
          !separateAxes));
      ASSERT_TRUE(imageBoxBlurPass(
          scratch.data(),
          width * 4,
          packed.data(),
          width,
          height,
          radius,
          !separateAxes,
          true));
      for (size_t lane = 0; lane < 4; ++lane) {
        ASSERT_TRUE((imageBoxBlurPass<1, 4, 1>(
            source.data() + lane,
            stride,
            plane.data(),
            width,
            height,
            radius,
            true,
            !separateAxes)));
        ASSERT_TRUE((imageBoxBlurPass<1, 1, 4>(
            plane.data(),
            width,
            interleaved.data() + lane,
            width,
            height,
            radius,
            !separateAxes,
            true)));
      }
      EXPECT_EQ(packed, interleaved);
    }
  }
}

void checkBlurBudgetContention(
    int firstWidth,
    int secondWidth,
    bool fitsTogether,
    const std::function<void(const std::future<void>&)>& freeRoom = {}) {
  SCOPED_TRACE(::testing::Message() << firstWidth << " then " << secondWidth);
  auto props = std::make_shared<ImageProps>();
  props->blurRadius = 4;
  ImageScene first(-169, {9, 1}, props, 1, ImageResizeMode::Stretch);
  ImageScene second(
      -170,
      {9, 1},
      std::make_shared<ImageProps>(*props),
      1,
      ImageResizeMode::Stretch);
  constexpr int height = 2048;
  auto complete = [&](ImageScene& scene, int width) {
    return scene.complete(
        std::vector<uint32_t>(width * height, 0xff123456u), width, height);
  };
  ASSERT_TRUE(complete(first, firstWidth));
  ASSERT_TRUE(complete(second, secondWidth));
  std::promise<void> entered, started, resumed, release;
  auto gate = release.get_future().share();
  skia::setImagePreparationObserverForTesting(first.surface, [&] {
    entered.set_value();
    gate.wait_for(std::chrono::seconds(8));
  });
  skia::setImagePreparationObserverForTesting(
      second.surface, [&] { resumed.set_value(); });
  constexpr uint32_t sentinel = 0x12345678u;
  uint32_t output = sentinel;
  const auto revision = first.revision();
  auto a = std::async(std::launch::async, [&] {
    return rasterPreparedImage(
        first.surface, first.image.tag, revision, output);
  });
  EXPECT_EQ(
      entered.get_future().wait_for(std::chrono::seconds(2)),
      std::future_status::ready);
  auto b = std::async(std::launch::async, [&] {
    started.set_value();
    return second.sample(4, 0);
  });
  started.get_future().wait();
  auto resumption = resumed.get_future();
  EXPECT_EQ(
      resumption.wait_for(
          fitsTogether ? std::chrono::milliseconds(2000)
                       : std::chrono::milliseconds(100)),
      fitsTogether ? std::future_status::ready : std::future_status::timeout);
  if (freeRoom) {
    freeRoom(resumption);
    EXPECT_EQ(
        resumption.wait_for(std::chrono::seconds(2)), std::future_status::ready);
  }
  skia::detach(first.surface);
  release.set_value();
  EXPECT_FALSE(a.get());
  EXPECT_EQ(output, sentinel);
  EXPECT_EQ(
      resumption.wait_for(std::chrono::seconds(2)), std::future_status::ready);
  EXPECT_EQ(b.get(), 0xff123456u);
}

TEST_F(SkiaFrameTest, concurrentBlursWaitForBytesAndRecoverAfterRetirement) {
  // Each job is just over half the budget once column sums are included.
  checkBlurBudgetContention(2048, 2048, false);
  // Retained source pixels leave room for single-channel and banded
  // workspaces respectively, so the small blur can stay in progress.
  checkBlurBudgetContention(1, 3072, true);
  checkBlurBudgetContention(1, 3800, true);
  // The larger output plus its retained input already exhaust the target.
  checkBlurBudgetContention(4096, 1, false);
  checkBlurBudgetContention(6656, 1, false);
  {
    // An unrelated surface holds 8 MiB of source and 8 MiB of blurred pixels.
    // Its source alone would still leave room for the 3072-wide banded job.
    auto props = std::make_shared<ImageProps>();
    props->blurRadius = 4;
    ImageScene retained(-174, {1, 1}, props, 1, ImageResizeMode::Stretch);
    const auto before = skia::imagePixelUsage();
    ASSERT_TRUE(retained.complete(
        std::vector<uint32_t>(2048 * 1024, 0xff123456u), 2048, 1024));
    EXPECT_EQ(retained.sample(0, 0), 0xff123456u);
    const auto usage = skia::imagePixelUsage();
    EXPECT_EQ(usage.decodedBytes - before.decodedBytes, 8 * 1024 * 1024u);
    EXPECT_EQ(usage.derivedBytes - before.derivedBytes, 8 * 1024 * 1024u);
    checkBlurBudgetContention(3072, 1, false, [&](const auto&) {
      skia::trimRasterCaches(retained.surface);
    });
    EXPECT_EQ(retained.sample(0, 0), 0xff123456u);
    // Trimming during replay drops the cache reference. The replay itself
    // still owns the derived pixels and releases them on return.
    checkBlurBudgetContention(3072, 1, false, [&](const auto& resumed) {
      skia::setRenderRecordReplayObserverForTesting(retained.surface, [&](uint32_t) {
        skia::trimRasterCaches(retained.surface);
        EXPECT_EQ(skia::imagePixelUsage().derivedBytes, usage.derivedBytes);
        EXPECT_EQ(resumed.wait_for(std::chrono::milliseconds(100)), std::future_status::timeout);
      });
      EXPECT_EQ(retained.sample(0, 0), 0xff123456u);
      skia::setRenderRecordReplayObserverForTesting(retained.surface, {});
    });
  }
  checkBlurBudgetContention(3072, 1, true);
}

TEST_F(SkiaFrameTest, workingSetHeadroomCountsEveryResourceWithoutWrapping) {
  skia::RasterWorkingSet usage{{1, 2}, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096, 8192};
  EXPECT_EQ(usage.availableBytes(), skia::RasterWorkingSet::budgetBytes - 16383);
  usage.cpuRasterBytes += usage.availableBytes();
  EXPECT_EQ(usage.availableBytes(), 0u);
  usage.cpuRasterBytes = std::numeric_limits<uint64_t>::max();
  EXPECT_EQ(usage.availableBytes(), 0u);
}

TEST_F(SkiaFrameTest, tileCacheLeasesShareHeadroomAndReleaseTheirOwnCharge) {
  const auto baseline = skia::rasterWorkingSet();
  const size_t room = baseline.availableBytes();
  ASSERT_GT(room, 32u);
  const size_t first = skia::resizeCachedTileBytes(0, room - 16);
  const size_t second = skia::resizeCachedTileBytes(0, 32);
  EXPECT_EQ(first, room - 16);
  EXPECT_EQ(second, 16u);
  EXPECT_EQ(skia::resizeCachedTileBytes(second, 32), second);
  const auto full = skia::rasterWorkingSet();
  EXPECT_EQ(full.availableBytes(), 0u);
  EXPECT_EQ(full.cachedTileBytes, baseline.cachedTileBytes + room);
  EXPECT_EQ(full.platformReservationBytes, baseline.platformReservationBytes);
  skia::resizeCachedTileBytes(first, 0);
  EXPECT_EQ(skia::availableRasterBytes(), room - second);
  skia::resizeCachedTileBytes(second, 0);
  EXPECT_EQ(skia::rasterWorkingSet().cachedTileBytes, baseline.cachedTileBytes);
}

#ifdef __ANDROID__
TEST_F(SkiaFrameTest, cacheAdmissionCollectsReleasedHardwareTilesAcrossSurfaces) {
  const auto baseline = skia::rasterWorkingSet();
  EXPECT_EQ(skia::prepareHardwareBufferWatches(nullptr, 0), 0u);
  using Allocate = int (*)(const AHardwareBuffer_Desc*, AHardwareBuffer**);
  using Release = void (*)(AHardwareBuffer*);
  auto allocate = reinterpret_cast<Allocate>(
      dlsym(RTLD_DEFAULT, "AHardwareBuffer_allocate"));
  auto release = reinterpret_cast<Release>(
      dlsym(RTLD_DEFAULT, "AHardwareBuffer_release"));
  if (!allocate || !release) {
    return; // The software renderer also runs on older Android versions.
  }

  AHardwareBuffer_Desc desc{};
  desc.width = desc.height = 32;
  desc.layers = 1;
  desc.format = AHARDWAREBUFFER_FORMAT_R8G8B8A8_UNORM;
  desc.usage = AHARDWAREBUFFER_USAGE_GPU_COLOR_OUTPUT | AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE;
  AHardwareBuffer* buffer = nullptr;
  if (allocate(&desc, &buffer) != 0) return;
  std::unique_ptr<AHardwareBuffer, decltype(release)> consumer(buffer, release);
  const auto token = skia::prepareHardwareBufferWatches(&buffer, 1);
  if (!token) {
    EXPECT_EQ(skia::inFlightHardwareBufferBytes(), baseline.inFlightTileBytes);
    return; // Some drivers provide no observable handle for this allocation.
  }

  // A failed second registration of the same buffer must preserve the first watch.
  AHardwareBuffer* partial[] = {buffer, nullptr};
  EXPECT_EQ(skia::prepareHardwareBufferWatches(partial, 2), 0u);
  skia::collectHardwareBufferWatches();

  // Leave one byte free, retire another, and stage a mandatory two-byte tile.
  const auto room = baseline.availableBytes();
  ASSERT_GT(room, 2u);
  ASSERT_TRUE(skia::tryReserveRasterBytes(room - 1));
  skia::stageReservedGpuTile(1);
  skia::retireStagedHardwareTile(token, -179, 1);
  skia::changeStagedTileBytes(2);
  EXPECT_EQ(skia::stagedTileCacheLimit(0, 2), 1u);
  EXPECT_EQ(skia::surfaceInFlightHardwareBufferBytes(-179), 1u);
  consumer.reset();
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(1);
  while (skia::stagedTileCacheLimit(0, 2) < 2 && std::chrono::steady_clock::now() < deadline) {
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  EXPECT_EQ(skia::stagedTileCacheLimit(0, 2), 2u);
  EXPECT_EQ(skia::surfaceInFlightHardwareBufferBytes(-179), 0u);
  skia::changeStagedTileBytes(-2);
  skia::releaseRasterBytes(room - 2);
  EXPECT_EQ(skia::availableRasterBytes(), room);
}
#endif

TEST_F(SkiaFrameTest, stagedTileCanFundOnlyItsOwnCacheAdmission) {
  const size_t room = skia::availableRasterBytes();
  constexpr size_t tile = 256 * 1024;
  ASSERT_GE(room, 2 * tile);
  ASSERT_TRUE(skia::tryReserveRasterBytes(room));
  skia::stageReservedGpuTile(tile);
  EXPECT_EQ(skia::availableRasterBytes(), 0u);
  EXPECT_EQ(skia::stagedTileCacheLimit(0, tile), tile);
  EXPECT_FALSE(skia::tryReserveRasterBytes(1));
  skia::finishStagedTileCacheAdmission(0, tile, tile);
  EXPECT_EQ(skia::availableRasterBytes(), 0u);

  // A second tile can replace the first at the same cache size.
  skia::stageReservedGpuTile(tile);
  skia::finishStagedTileCacheAdmission(tile, tile, tile);
  EXPECT_EQ(skia::availableRasterBytes(), tile);
  const auto beforeEviction = skia::rasterWorkingSet();
  skia::restageCachedTile(tile);
  const auto afterEviction = skia::rasterWorkingSet();
  EXPECT_EQ(afterEviction.cachedTileBytes, beforeEviction.cachedTileBytes - tile);
  EXPECT_EQ(afterEviction.stagedTileBytes, beforeEviction.stagedTileBytes + tile);
  EXPECT_EQ(afterEviction.availableBytes(), beforeEviction.availableBytes());
  skia::changeStagedTileBytes(-static_cast<int64_t>(tile));
  skia::releaseRasterBytes(room - 2 * tile);
  EXPECT_EQ(skia::availableRasterBytes(), room);
}

TEST_F(SkiaFrameTest, rasterAndBlurReservationsShareCapacityAcrossSurfaces) {
  auto props = std::make_shared<ImageProps>();
  props->blurRadius = 4;
  ImageScene first(-175, {9, 1}, props, 1, ImageResizeMode::Stretch);
  ImageScene second(
      -176,
      {9, 1},
      std::make_shared<ImageProps>(*props),
      1,
      ImageResizeMode::Stretch);
  ASSERT_TRUE(first.complete(preparationImpulse(), 9, 1));
  ASSERT_TRUE(second.complete(preparationImpulse(), 9, 1));
  const size_t workspace =
      skia::detail::imageBlurWorkspace(9, 1, 2).reservation;
  const size_t before = skia::availableRasterBytes();
  ASSERT_GT(before, workspace);
  const size_t raster = before - workspace;
  ASSERT_TRUE(skia::tryReserveRasterBytes(raster));

  std::promise<void> entered, release, started, resumed;
  auto gate = release.get_future().share();
  skia::setImagePreparationObserverForTesting(first.surface, [&] {
    entered.set_value();
    gate.wait_for(std::chrono::seconds(8));
  });
  skia::setImagePreparationObserverForTesting(
      second.surface, [&] { resumed.set_value(); });
  auto a = std::async(std::launch::async, [&] { return first.sample(4, 0); });
  EXPECT_EQ(
      entered.get_future().wait_for(std::chrono::seconds(2)),
      std::future_status::ready);
  EXPECT_EQ(skia::availableRasterBytes(), 0u);
  const bool extra = skia::tryReserveRasterBytes(1);
  EXPECT_FALSE(extra);
  if (extra)
    skia::releaseRasterBytes(1);
  auto b = std::async(std::launch::async, [&] {
    started.set_value();
    return second.sample(4, 0);
  });
  started.get_future().wait();
  auto secondEntered = resumed.get_future();
  EXPECT_EQ(
      secondEntered.wait_for(std::chrono::milliseconds(100)),
      std::future_status::timeout);
  skia::releaseRasterBytes(raster);
  EXPECT_EQ(
      secondEntered.wait_for(std::chrono::seconds(2)),
      std::future_status::ready);
  release.set_value();
  EXPECT_EQ(a.get(), 0xff000033u);
  EXPECT_EQ(b.get(), 0xff000033u);
}

TEST_F(SkiaFrameTest, excessBlurDrawsYieldAndRequestOneRedrawPerSurface) {
  auto props = std::make_shared<ImageProps>();
  props->blurRadius = 4;
  std::atomic<unsigned> redraws{0};
  ImageScene scene(
      -167, {9, 1}, props, 1, ImageResizeMode::Stretch, {}, [&] { ++redraws; });
  ASSERT_TRUE(scene.complete(preparationImpulse(), 9, 1));
  std::atomic<unsigned> peerRedraws{0};
  ImageScene peer(
      -168,
      {9, 1},
      std::make_shared<ImageProps>(*props),
      1,
      ImageResizeMode::Stretch,
      {},
      [&] { ++peerRedraws; });
  ASSERT_TRUE(peer.complete(preparationImpulse(), 9, 1));
  const auto peerBaseline = peerRedraws.load();
  const auto revision = scene.revision();
  const auto baseline = redraws.load();
  std::promise<void> entered, release, overflow;
  auto gate = release.get_future().share();
  skia::setImagePreparationObserverForTesting(scene.surface, [&] {
    entered.set_value();
    gate.wait_for(std::chrono::seconds(8));
  });
  std::atomic<unsigned> rejected{0};
  constexpr uint32_t sentinel = 0x12345678u;
  auto draw = [&] {
    uint32_t output = sentinel;
    bool painted =
        rasterPreparedImage(scene.surface, scene.image.tag, revision, output);
    if (!painted && ++rejected == 3)
      overflow.set_value();
    EXPECT_EQ(output, painted ? 0xff000033u : sentinel);
    return painted;
  };
  auto first = std::async(std::launch::async, draw);
  EXPECT_EQ(
      entered.get_future().wait_for(std::chrono::seconds(2)),
      std::future_status::ready);
  std::array<std::future<bool>, 6> others;
  for (auto& task : others)
    task = std::async(std::launch::async, draw);
  EXPECT_EQ(
      overflow.get_future().wait_for(std::chrono::seconds(2)),
      std::future_status::ready);
  uint32_t peerOutput = sentinel;
  EXPECT_FALSE(rasterPreparedImage(
      peer.surface, peer.image.tag, peer.revision(), peerOutput));
  EXPECT_EQ(peerOutput, sentinel);
  EXPECT_EQ(peerRedraws.load(), peerBaseline);
  EXPECT_EQ(redraws.load(), baseline);
  release.set_value();
  EXPECT_TRUE(first.get());
  unsigned painted = 0;
  for (auto& task : others)
    painted += task.get();
  EXPECT_EQ(painted, 3u);
  EXPECT_EQ(redraws.load(), baseline + 1);
  EXPECT_EQ(peerRedraws.load(), peerBaseline + 1);
  EXPECT_EQ(peer.sample(4, 0), 0xff000033u);
  EXPECT_TRUE(draw());
  EXPECT_EQ(redraws.load(), baseline + 1);
}

TEST_F(SkiaFrameTest, saturatedBlurPreparationSkipsRetiredWorkAndRecovers) {
  auto props = std::make_shared<ImageProps>();
  props->blurRadius = 4;
  ImageScene first(-164, {9, 1}, props, 1, ImageResizeMode::Stretch);
  auto nextProps = [&] { return std::make_shared<ImageProps>(*props); };
  ImageScene second(-165, {9, 1}, nextProps(), 1, ImageResizeMode::Stretch);
  ImageScene waiting(-166, {9, 1}, nextProps(), 1, ImageResizeMode::Stretch);
  for (auto* scene : {&first, &second, &waiting})
    ASSERT_TRUE(scene->complete(preparationImpulse(), 9, 1));

  std::promise<void> release, bothEntered, started, unexpectedPreparation;
  auto gate = release.get_future().share();
  std::atomic<int> active{0};
  for (auto* scene : {&first, &second}) {
    skia::setImagePreparationObserverForTesting(scene->surface, [&] {
      if (++active == 2)
        bothEntered.set_value();
      gate.wait_for(std::chrono::seconds(8));
    });
  }
  auto draw = [](ImageScene& scene) { return scene.sample(4, 0); };
  auto a = std::async(std::launch::async, draw, std::ref(first));
  auto b = std::async(std::launch::async, draw, std::ref(second));
  EXPECT_EQ(
      bothEntered.get_future().wait_for(std::chrono::seconds(2)),
      std::future_status::ready);

  constexpr uint32_t sentinel = 0x12345678u;
  uint32_t output = sentinel;
  const auto revision = waiting.revision();
  skia::setImagePreparationObserverForTesting(
      waiting.surface, [&] { unexpectedPreparation.set_value(); });
  auto c = std::async(std::launch::async, [&] {
    started.set_value();
    return rasterPreparedImage(
        waiting.surface, waiting.image.tag, revision, output);
  });
  started.get_future().wait();
  auto unexpected = unexpectedPreparation.get_future();
  EXPECT_EQ(
      unexpected.wait_for(std::chrono::milliseconds(100)),
      std::future_status::timeout);
  skia::detach(waiting.surface);
  EXPECT_EQ(c.wait_for(std::chrono::seconds(2)), std::future_status::ready);
  release.set_value();
  EXPECT_EQ(a.get(), 0xff000033u);
  EXPECT_EQ(b.get(), 0xff000033u);
  EXPECT_FALSE(c.get());
  EXPECT_EQ(
      unexpected.wait_for(std::chrono::seconds(0)),
      std::future_status::timeout);
  EXPECT_EQ(output, sentinel);

  ImageScene replacement(
      waiting.surface, {9, 1}, nextProps(), 1, ImageResizeMode::Stretch);
  ASSERT_TRUE(replacement.complete(preparationImpulse(), 9, 1));
  EXPECT_EQ(replacement.sample(4, 0), 0xff000033u);
}

TEST_F(
    SkiaFrameTest,
    replacementReleasesWaiterOnSharedBlurBeforeProducerFinishes) {
  auto props = std::make_shared<ImageProps>();
  props->blurRadius = 4;
  ImageScene scene(-173, {9, 1}, props, 1, ImageResizeMode::Stretch);
  ASSERT_TRUE(scene.complete(preparationImpulse(), 9, 1));
  std::promise<void> entered, release, started;
  auto gate = release.get_future().share();
  skia::setImagePreparationObserverForTesting(scene.surface, [&] {
    entered.set_value();
    gate.wait_for(std::chrono::seconds(8));
  });
  const auto revision = scene.revision();
  constexpr uint32_t sentinel = 0x12345678u;
  uint32_t first = sentinel, second = sentinel;
  auto draw = [&](uint32_t& output) {
    return rasterPreparedImage(
        scene.surface, scene.image.tag, revision, output);
  };
  auto producer = std::async(std::launch::async, draw, std::ref(first));
  EXPECT_EQ(
      entered.get_future().wait_for(std::chrono::seconds(2)),
      std::future_status::ready);
  auto waiter = std::async(std::launch::async, [&] {
    started.set_value();
    return draw(second);
  });
  started.get_future().wait();
  EXPECT_EQ(
      waiter.wait_for(std::chrono::milliseconds(100)),
      std::future_status::timeout);
  ImageScene replacement(
      scene.surface, {9, 1}, props, 1, ImageResizeMode::Stretch);
  EXPECT_EQ(
      waiter.wait_for(std::chrono::seconds(2)), std::future_status::ready);
  EXPECT_TRUE(replacement.complete(preparationImpulse(), 9, 1));
  EXPECT_EQ(replacement.sample(4, 0), 0xff000033u);
  release.set_value();
  EXPECT_FALSE(waiter.get());
  EXPECT_FALSE(producer.get());
  EXPECT_EQ(first, sentinel);
  EXPECT_EQ(second, sentinel);
}

TEST_F(
    SkiaFrameTest,
    imagePreparationReleasesRetiredSurfaceOutsideRegistryLock) {
  constexpr SurfaceId surface = -137;
  std::thread lookup;
  std::promise<void> lookupDone;
  auto lookupFuture = lookupDone.get_future();
  std::atomic<unsigned> cancelCalls{0};
  bool foundReplacement = false, lookupFinishedDuringCancel = false;
  // Outlive both scenes so that even an early ASSERT (or a missed observer)
  // cannot leave the lookup thread joinable after cancellation at destruction.
  struct JoinLookupOnExit {
    std::thread& thread;
    ~JoinLookupOnExit() {
      if (thread.joinable())
        thread.join();
    }
  } joinLookup{lookup};
  auto cancel = [&] {
    if (cancelCalls.fetch_add(1) != 0)
      return;
    lookup = std::thread([&] {
      foundReplacement = skia::contains(surface);
      lookupDone.set_value();
    });
    // The buggy attach destroys the retired Surface under registryMutex. Do
    // not join here: return on timeout so attach can release that mutex.
    lookupFinishedDuringCancel =
        lookupFuture.wait_for(std::chrono::seconds(2)) ==
        std::future_status::ready;
  };
  auto props = std::make_shared<ImageProps>();
  props->blurRadius = 4;
  ImageScene scene(surface, {9, 1}, props, 1, ImageResizeMode::Stretch, cancel);
  ASSERT_TRUE(scene.complete(preparationImpulse(), 9, 1));
  const auto revision = scene.revision();
  const auto tag = scene.image.tag;
  std::unique_ptr<ImageScene> replacement;
  bool completedReplacement = false;
  ImagePreparationProbe probe(surface, [&] {
    auto nextProps = std::make_shared<ImageProps>();
    nextProps->blurRadius = 4;
    // Deliberately replace the registry slot without detach. This retires the
    // original subscription during attach, while the old blur is in flight.
    replacement = std::make_unique<ImageScene>(
        surface, Size{9, 1}, nextProps, 1, ImageResizeMode::Stretch);
    completedReplacement =
        replacement->complete(std::vector<uint32_t>(9, 0xff00ff00u), 9, 1);
  });
  constexpr uint32_t sentinel = 0x12345678u;
  uint32_t output = sentinel;
  const bool painted = rasterPreparedImage(surface, tag, revision, output);
  probe.join();
  if (lookup.joinable())
    lookup.join();
  EXPECT_EQ(probe.calls, 1u);
  EXPECT_TRUE(probe.finishedWhilePreparing);
  EXPECT_EQ(cancelCalls.load(), 1u);
  EXPECT_TRUE(lookupFinishedDuringCancel);
  EXPECT_TRUE(foundReplacement);
  EXPECT_TRUE(skia::contains(surface));
  EXPECT_TRUE(completedReplacement);
  EXPECT_FALSE(painted);
  EXPECT_EQ(output, sentinel);
  ASSERT_TRUE(replacement);
  EXPECT_EQ(replacement->sample(4, 0), 0xff00ff00u);
}

struct CapturedImageFrame {
  skia::HitFrameHandle hit;
  skia::FrameHandle render;
  std::vector<int32_t> entries;

  explicit CapturedImageFrame(const ImageScene& scene)
      : entries(skia::frame(scene.surface, scene.surface, hit, render)) {}

  int revision() const {
    return entries.size() >= 5 ? entries[4] : 0;
  }
};

TEST_F(SkiaFrameTest, bothRasterEntryPointsRejectUnrepresentableTranslations) {
  ImageScene scene(-161, {4, 4}, std::make_shared<ImageProps>());
  ASSERT_TRUE(scene.complete({0xff00ff00u}, 1, 1));
  CapturedImageFrame frame(scene);
  ASSERT_TRUE(frame.render);
  constexpr int min = std::numeric_limits<int>::min();
  for (bool guarded : {false, true}) {
    uint32_t pixel = 0x12345678u;
    auto raster = [&](int x, int y) {
      if (guarded)
        return skia::rasterNode(
            scene.surface,
            scene.image.tag,
            frame.revision(),
            &pixel,
            1,
            1,
            sizeof(pixel),
            1,
            x,
            y,
            frame.render);
      return skia::rasterNode(
          scene.surface,
          scene.image.tag,
          frame.revision(),
          &pixel,
          1,
          1,
          sizeof(pixel),
          1,
          x,
          y);
    };
    EXPECT_FALSE(raster(min, 0));
    EXPECT_EQ(pixel, 0x12345678u);
    EXPECT_FALSE(raster(0, min));
    EXPECT_EQ(pixel, 0x12345678u);
    EXPECT_TRUE(raster(min + 1, 0));
    EXPECT_EQ(pixel, 0u);
    EXPECT_TRUE(raster(0, 0));
    EXPECT_EQ(pixel, 0xff00ff00u);
  }
}

bool rasterCapturedImage(
    const ImageScene& scene,
    const CapturedImageFrame& frame,
    uint32_t& pixel) {
  return skia::rasterNode(
      scene.surface,
      scene.image.tag,
      frame.revision(),
      &pixel,
      1,
      1,
      sizeof(pixel),
      1,
      4,
      0,
      frame.render);
}

TEST_F(SkiaFrameTest, trimReleasesBlurAndRecordAfterActiveReplay) {
  const auto before = skia::imagePixelUsage();
  const auto records = skia::retainedRenderRecordBytes();
  auto props = std::make_shared<ImageProps>();
  props->blurRadius = 4;
  ImageScene scene(-180, {9, 1}, props, 1, ImageResizeMode::Stretch);
  ASSERT_TRUE(scene.complete(preparationImpulse(), 9, 1));
  CapturedImageFrame frame(scene);
  unsigned preparations = 0;
  skia::setImagePreparationObserverForTesting(
      scene.surface, [&] { ++preparations; });
  skia::setRenderRecordReplayObserverForTesting(scene.surface, [&](uint32_t) {
    skia::trimRasterCaches(scene.surface);
    EXPECT_GT(skia::retainedRenderRecordBytes(), records);
    EXPECT_GT(skia::imagePixelUsage().derivedBytes, before.derivedBytes);
  });
  uint32_t pixel{};
  ASSERT_TRUE(rasterCapturedImage(scene, frame, pixel));
  EXPECT_EQ(pixel, 0xff000033u);
  EXPECT_EQ(skia::retainedRenderRecordBytes(), records);
  EXPECT_EQ(skia::imagePixelUsage().derivedBytes, before.derivedBytes);
  EXPECT_EQ(skia::imagePixelUsage().decodedBytes, before.decodedBytes + 36);
  skia::setRenderRecordReplayObserverForTesting(scene.surface, {});
  for (int i = 0; i < 2; ++i) {
    pixel = 0;
    EXPECT_TRUE(rasterCapturedImage(scene, frame, pixel));
    EXPECT_EQ(pixel, 0xff000033u);
  }
  EXPECT_EQ(preparations, 2u);
  EXPECT_EQ(scene.requestCount, 1u);
}

TEST_F(
    SkiaFrameTest,
    frameIdentityQueriesPreserveCurrentAndRejectInvalidScope) {
  ImageScene scene(
      -141,
      {9, 1},
      std::make_shared<ImageProps>(),
      1,
      ImageResizeMode::Stretch);
  ASSERT_TRUE(scene.complete(std::vector<uint32_t>(9, 0xff00ff00u), 9, 1));
  // An existing sibling host proves scope rejection, rather than merely asking
  // the renderer to draw a nonexistent tag.
  ShadowView other;
  other.surfaceId = scene.surface;
  other.tag = 43;
  other.componentHandle = ViewShadowNode::Handle();
  other.props = std::make_shared<ViewProps>();
  other.layoutMetrics.frame.size = {9, 1};
  ShadowViewMutationList projected;
  ASSERT_TRUE(
      skia::mount(
          {scene.surface,
           ++scene.transaction,
           {ShadowViewMutation::CreateMutation(other),
            ShadowViewMutation::InsertMutation(scene.surface, other, 1)},
           {}},
          projected));
  CapturedImageFrame captured(scene);
  ASSERT_GE(captured.entries.size(), 5u);
  ASSERT_TRUE(captured.render);
  ASSERT_TRUE(captured.hit);
  EXPECT_TRUE(skia::sameFrameScene(captured.render, captured.render));
  EXPECT_FALSE(skia::sameFrameScene(captured.render, {}));
  std::vector<int32_t> embeddedGeometry{123};
  skia::HitFrameHandle densityHit;
  skia::FrameHandle densityFrame;
  const auto densityEntries = skia::frame(
      scene.surface,
      scene.surface,
      2,
      embeddedGeometry,
      densityHit,
      densityFrame);
  EXPECT_EQ(densityEntries, captured.entries);
  EXPECT_TRUE(embeddedGeometry.empty());
  EXPECT_EQ(densityHit, captured.hit);
  EXPECT_EQ(densityFrame, captured.render);
  EXPECT_TRUE(skia::sameFrameScene(captured.render, densityFrame));
  EXPECT_EQ(
      skia::frameStatus(scene.surface, scene.surface, densityFrame),
      skia::FrameStatus::Current);
  for (int i = 0; i < 3; ++i) {
    EXPECT_EQ(
        skia::frameStatus(scene.surface, scene.surface, captured.render),
        skia::FrameStatus::Current);
    EXPECT_FALSE(skia::frame(scene.surface, scene.surface).empty());
  }
  EXPECT_EQ(
      skia::frameStatus(scene.surface, scene.surface, {}),
      skia::FrameStatus::Invalid);
  EXPECT_EQ(
      skia::frameStatus(-150, scene.surface, captured.render),
      skia::FrameStatus::Invalid);
  EXPECT_EQ(
      skia::frameStatus(scene.surface, other.tag, captured.render),
      skia::FrameStatus::Invalid);
  uint32_t output = 0;
  EXPECT_TRUE(rasterCapturedImage(scene, captured, output));
  EXPECT_EQ(output, 0xff00ff00u);
  skia::HitFrameHandle otherHit;
  skia::FrameHandle otherFrame;
  skia::frame(scene.surface, other.tag, otherHit, otherFrame);
  ASSERT_TRUE(otherFrame);
  EXPECT_FALSE(skia::sameFrameScene(captured.render, otherFrame));
  EXPECT_EQ(
      skia::frameStatus(scene.surface, other.tag, otherFrame),
      skia::FrameStatus::Current);
  constexpr uint32_t sentinel = 0x12345678u;
  output = sentinel;
  EXPECT_FALSE(
      skia::rasterNode(
          scene.surface,
          scene.image.tag,
          captured.revision(),
          &output,
          1,
          1,
          sizeof(output),
          1,
          4,
          0,
          otherFrame));
  EXPECT_EQ(output, sentinel);
  // The host participates in hit testing but is not one of its own draw entries.
  auto imageHost = captured;
  skia::frame(scene.surface, scene.image.tag, imageHost.hit, imageHost.render);
  ASSERT_EQ(
      skia::frameStatus(scene.surface, scene.image.tag, imageHost.render),
      skia::FrameStatus::Current);
  EXPECT_FALSE(rasterCapturedImage(scene, imageHost, output));
  EXPECT_EQ(output, sentinel);
  EXPECT_FALSE(
      skia::rasterNode(
          scene.surface,
          999,
          captured.revision(),
          &output,
          1,
          1,
          sizeof(output),
          1,
          4,
          0,
          captured.render));
  EXPECT_EQ(output, sentinel);
  EXPECT_FALSE(
      skia::rasterNode(
          scene.surface,
          scene.image.tag,
          captured.revision(),
          &output,
          1,
          1,
          sizeof(output),
          1,
          4,
          0,
          skia::FrameHandle{}));
  EXPECT_EQ(output, sentinel);
}

TEST_F(
    SkiaFrameTest,
    frameIdentityTracksPixelReplacementWithoutChangingHitGeometry) {
  ImageScene scene(
      -142,
      {9, 1},
      std::make_shared<ImageProps>(),
      1,
      ImageResizeMode::Stretch);
  ASSERT_TRUE(scene.complete(preparationImpulse(), 9, 1));
  CapturedImageFrame before(scene);
  ASSERT_GE(before.entries.size(), 5u);
  ASSERT_TRUE(before.render);
  const auto request = scene.request;
  ASSERT_TRUE(scene.complete(std::vector<uint32_t>(9, 0xff00ff00u), 9, 1));
  EXPECT_EQ(scene.request, request);
  EXPECT_EQ(
      skia::frameStatus(scene.surface, scene.surface, before.render),
      skia::FrameStatus::Stale);
  constexpr uint32_t sentinel = 0x12345678u;
  uint32_t output = sentinel;
  EXPECT_FALSE(rasterCapturedImage(scene, before, output));
  EXPECT_EQ(output, sentinel);
  CapturedImageFrame after(scene);
  ASSERT_GE(after.entries.size(), 5u);
  EXPECT_EQ(after.hit, before.hit);
  EXPECT_EQ(
      skia::frameStatus(scene.surface, scene.surface, after.render),
      skia::FrameStatus::Current);
  EXPECT_TRUE(rasterCapturedImage(scene, after, output));
  EXPECT_EQ(output, 0xff00ff00u);
}

TEST_F(
    SkiaFrameTest,
    frameIdentityRejectsRetiredSurfaceDespiteMatchingRevision) {
  ImageScene scene(
      -143,
      {9, 1},
      std::make_shared<ImageProps>(),
      1,
      ImageResizeMode::Stretch);
  ASSERT_TRUE(scene.complete(preparationImpulse(), 9, 1));
  CapturedImageFrame before(scene);
  ASSERT_GE(before.entries.size(), 5u);
  ASSERT_TRUE(before.render);
  skia::detach(scene.surface);
  EXPECT_EQ(
      skia::frameStatus(scene.surface, scene.surface, before.render),
      skia::FrameStatus::Retired);
  ImageScene replacement(
      scene.surface,
      {9, 1},
      std::make_shared<ImageProps>(),
      1,
      ImageResizeMode::Stretch);
  ASSERT_TRUE(
      replacement.complete(std::vector<uint32_t>(9, 0xff00ff00u), 9, 1));
  CapturedImageFrame after(replacement);
  ASSERT_GE(after.entries.size(), 5u);
  EXPECT_EQ(replacement.image.tag, scene.image.tag);
  EXPECT_EQ(after.revision(), before.revision());
  EXPECT_FALSE(skia::sameFrameScene(before.render, after.render));
  EXPECT_EQ(
      skia::frameStatus(scene.surface, scene.surface, before.render),
      skia::FrameStatus::Retired);
  constexpr uint32_t sentinel = 0x12345678u;
  uint32_t output = sentinel;
  EXPECT_FALSE(rasterCapturedImage(replacement, before, output));
  EXPECT_EQ(output, sentinel);
  EXPECT_EQ(
      skia::frameStatus(replacement.surface, replacement.surface, after.render),
      skia::FrameStatus::Current);
  EXPECT_TRUE(rasterCapturedImage(replacement, after, output));
  EXPECT_EQ(output, 0xff00ff00u);
}

TEST_F(
    SkiaFrameTest,
    frameIdentityTracksAnimatedOpacityWithoutRerasterRevision) {
  ImageScene scene(
      -144,
      {9, 1},
      std::make_shared<ImageProps>(),
      1,
      ImageResizeMode::Stretch);
  ASSERT_TRUE(scene.complete(std::vector<uint32_t>(9, 0xff00ff00u), 9, 1));
  // Establish the stored override first: this case changes its value, rather
  // than relying on ownership establishment when no override existed.
  ASSERT_TRUE(skia::updateAnimated(scene.surface, scene.image.tag, 1, nullptr));
  CapturedImageFrame before(scene);
  ASSERT_GE(before.entries.size(), 5u);
  ASSERT_TRUE(before.render);
  ASSERT_TRUE(
      skia::updateAnimated(scene.surface, scene.image.tag, 0.5f, nullptr));
  EXPECT_EQ(
      skia::frameStatus(scene.surface, scene.surface, before.render),
      skia::FrameStatus::Stale);
  CapturedImageFrame after(scene);
  ASSERT_GE(after.entries.size(), 5u);
  EXPECT_EQ(before.revision(), after.revision());
  // Cache ownership survives composition-only changes; content revision and
  // bounds still require their independent cache checks.
  EXPECT_TRUE(skia::sameFrameScene(before.render, after.render));
  constexpr uint32_t sentinel = 0x12345678u;
  uint32_t output = sentinel;
  EXPECT_FALSE(rasterCapturedImage(scene, before, output));
  EXPECT_EQ(output, sentinel);
  ASSERT_TRUE(
      skia::updateAnimated(scene.surface, scene.image.tag, 0.5f, nullptr));
  EXPECT_EQ(
      skia::frameStatus(scene.surface, scene.surface, after.render),
      skia::FrameStatus::Current);
  // Opacity belongs to composition, not the node-local raster pixels.
  EXPECT_TRUE(rasterCapturedImage(scene, after, output));
  EXPECT_EQ(output, 0xff00ff00u);
}

TEST_F(
    SkiaFrameTest,
    frameIdentityTracksOriginOnlyChangesWithoutRerasterRevision) {
  ImageScene scene(
      -145,
      {9, 1},
      std::make_shared<ImageProps>(),
      1,
      ImageResizeMode::Stretch);
  ASSERT_TRUE(scene.complete(std::vector<uint32_t>(9, 0xff00ff00u), 9, 1));
  CapturedImageFrame before(scene);
  ASSERT_GE(before.entries.size(), 5u);
  ASSERT_TRUE(before.render);
  auto next = scene.image;
  next.layoutMetrics.frame.origin = {11, 17};
  scene.update(next);
  EXPECT_EQ(
      skia::frameStatus(scene.surface, scene.surface, before.render),
      skia::FrameStatus::Stale);
  CapturedImageFrame after(scene);
  ASSERT_GE(after.entries.size(), 5u);
  EXPECT_EQ(before.revision(), after.revision());
  // Cache ownership survives composition-only changes; content revision and
  // bounds still require their independent cache checks.
  EXPECT_TRUE(skia::sameFrameScene(before.render, after.render));
  constexpr uint32_t sentinel = 0x12345678u;
  uint32_t output = sentinel;
  EXPECT_FALSE(rasterCapturedImage(scene, before, output));
  EXPECT_EQ(output, sentinel);
  EXPECT_EQ(
      skia::frameStatus(scene.surface, scene.surface, after.render),
      skia::FrameStatus::Current);
  EXPECT_TRUE(rasterCapturedImage(scene, after, output));
  EXPECT_EQ(output, 0xff00ff00u);
}

TEST_F(SkiaFrameTest, frameIdentityRevalidatesAfterOffLockBlurPreparation) {
  auto props = std::make_shared<ImageProps>();
  props->blurRadius = 4;
  ImageScene scene(-146, {9, 1}, props, 1, ImageResizeMode::Stretch);
  ASSERT_TRUE(scene.complete(preparationImpulse(), 9, 1));
  ASSERT_TRUE(skia::updateAnimated(scene.surface, scene.image.tag, 1, nullptr));
  CapturedImageFrame before(scene);
  ASSERT_GE(before.entries.size(), 5u);
  ASSERT_TRUE(before.render);
  bool updated = false;
  skia::FrameStatus observed = skia::FrameStatus::Invalid;
  // Change composition only while blur preparation is outside the scene lock.
  // Local pixels and raster revision stay unchanged, so node-level revision
  // validation alone cannot reject this frame: the epoch must be revalidated.
  // The worker performs no assertions; observations are read after join.
  ImagePreparationProbe probe(scene.surface, [&] {
    updated =
        skia::updateAnimated(scene.surface, scene.image.tag, 0.5f, nullptr);
    observed = skia::frameStatus(scene.surface, scene.surface, before.render);
  });
  constexpr uint32_t sentinel = 0x12345678u;
  uint32_t output = sentinel;
  const bool painted = rasterCapturedImage(scene, before, output);
  probe.join();
  EXPECT_TRUE(probe.finishedWhilePreparing);
  EXPECT_EQ(probe.calls, 1u);
  EXPECT_TRUE(updated);
  EXPECT_EQ(observed, skia::FrameStatus::Stale);
  EXPECT_FALSE(painted);
  EXPECT_EQ(output, sentinel);
  CapturedImageFrame after(scene);
  ASSERT_GE(after.entries.size(), 5u);
  EXPECT_EQ(after.revision(), before.revision());
  EXPECT_EQ(
      skia::frameStatus(scene.surface, scene.surface, before.render),
      skia::FrameStatus::Stale);
  EXPECT_EQ(
      skia::frameStatus(scene.surface, scene.surface, after.render),
      skia::FrameStatus::Current);
  EXPECT_TRUE(rasterCapturedImage(scene, after, output));
  EXPECT_EQ(output, 0xff000033u);
  EXPECT_EQ(scene.requestCount, 1u);
}

TEST_F(
    SkiaFrameTest,
    frameIdentityTracksUnfilteredScrollWithoutRerasterRevision) {
  ImageScene scene(
      -147,
      {9, 1},
      std::make_shared<ImageProps>(),
      1,
      ImageResizeMode::Stretch);
  ASSERT_TRUE(scene.complete(std::vector<uint32_t>(9, 0xff00ff00u), 9, 1));
  ShadowView scroll;
  scroll.surfaceId = scene.surface;
  scroll.tag = 41;
  scroll.componentHandle = ScrollViewShadowNode::Handle();
  auto scrollProps = std::make_shared<ScrollViewProps>();
  ASSERT_TRUE(scrollProps->filter.empty());
  scroll.props = scrollProps;
  scroll.eventEmitter = std::make_shared<ScrollViewEventEmitter>(
      nullptr, EventDispatcher::Weak{});
  scroll.layoutMetrics.frame.size = {100, 100};
  auto state = std::make_shared<ScrollViewState>();
  state->contentBoundingRect.size = {100, 250};
  scroll.state = std::make_shared<ScrollViewShadowNode::ConcreteState>(
      state, ShadowNodeFamily::Weak{});
  ShadowViewMutationList projected;
  ASSERT_TRUE(
      skia::mount(
          {scene.surface,
           ++scene.transaction,
           {ShadowViewMutation::RemoveMutation(scene.surface, scene.image, 0),
            ShadowViewMutation::CreateMutation(scroll),
            ShadowViewMutation::InsertMutation(scene.surface, scroll, 0),
            ShadowViewMutation::InsertMutation(scroll.tag, scene.image, 0)},
           {}},
          projected));
  ASSERT_TRUE(projected.empty());
  // No filtered ancestors or native children: scrolling patches cached frame
  // offsets rather than clearing draw entries or changing local raster pixels.
  auto indexOf = [](const std::vector<int32_t>& entries, Tag tag) {
    for (size_t i = 1; i + 3 < entries.size();
         i += skia::frameEntryWords(entries[i + 2])) {
      if (entries[i + 1] == tag)
        return i;
    }
    return entries.size();
  };
  CapturedImageFrame before(scene);
  ASSERT_TRUE(before.render);
  const auto beforeImage = indexOf(before.entries, scene.image.tag);
  ASSERT_LT(beforeImage + 3, before.entries.size());
  const auto revision = before.entries[beforeImage + 3];
  auto raster = [&](const skia::FrameHandle& token, uint32_t& output) {
    return skia::rasterNode(
        scene.surface,
        scene.image.tag,
        revision,
        &output,
        1,
        1,
        sizeof(output),
        1,
        4,
        0,
        token);
  };
  uint32_t output = 0;
  EXPECT_TRUE(raster(before.render, output));
  EXPECT_EQ(output, 0xff00ff00u);
  ASSERT_TRUE(skia::scrollTo(scene.surface, scroll.tag, {0, 35}, false, false));
  EXPECT_EQ(
      skia::frameStatus(scene.surface, scene.surface, before.render),
      skia::FrameStatus::Stale);
  constexpr uint32_t sentinel = 0x12345678u;
  output = sentinel;
  EXPECT_FALSE(raster(before.render, output));
  EXPECT_EQ(output, sentinel);
  CapturedImageFrame after(scene);
  ASSERT_TRUE(after.render);
  const auto afterImage = indexOf(after.entries, scene.image.tag);
  ASSERT_LT(afterImage + 3, after.entries.size());
  EXPECT_EQ(after.entries[afterImage + 3], revision);
  const auto scrollIndex = indexOf(after.entries, scroll.tag);
  ASSERT_LT(scrollIndex + 9, after.entries.size());
  float offsetY{};
  std::memcpy(&offsetY, &after.entries[scrollIndex + 9], sizeof(offsetY));
  EXPECT_FLOAT_EQ(offsetY, 35);
  EXPECT_EQ(
      skia::frameStatus(scene.surface, scene.surface, after.render),
      skia::FrameStatus::Current);
  EXPECT_TRUE(raster(after.render, output));
  EXPECT_EQ(output, 0xff00ff00u);
  ASSERT_TRUE(skia::scrollTo(scene.surface, scroll.tag, {0, 35}, false, false));
  EXPECT_EQ(
      skia::frameStatus(scene.surface, scene.surface, after.render),
      skia::FrameStatus::Current);
  EXPECT_FALSE(skia::frame(scene.surface, scene.surface).empty());
  EXPECT_EQ(
      skia::frameStatus(scene.surface, scene.surface, after.render),
      skia::FrameStatus::Current);
  EXPECT_TRUE(raster(after.render, output));
  EXPECT_EQ(output, 0xff00ff00u);
}

TEST_F(SkiaFrameTest, canvasRecordingReplaysAcrossLayoutAndStateUpdates) {
  constexpr SurfaceId surface = -97;
  skia::attach(surface, [] {}, {});
  ShadowView view;
  view.surfaceId = surface;
  view.tag = 48;
  view.componentName = "Drawing";
  view.componentHandle = reinterpret_cast<ComponentHandle>(view.componentName);
  view.props = std::make_shared<ViewProps>();
  view.eventEmitter =
      std::make_shared<TouchEventEmitter>(nullptr, EventDispatcher::Weak{});
  view.layoutMetrics.frame.size = {16, 16};
  using State = ConcreteState<skia::CanvasState>;
  int recordings = 0;
  auto state = [&](bool alternate) {
    auto data = skia::CanvasState::record({8, 8}, [&](skia::Canvas& canvas) {
      EXPECT_TRUE(typeid(canvas) != typeid(skia::Canvas));
      ++recordings;
      canvas.save();
      canvas.translate({2, 0});
      canvas.clipRect({{0, 0}, {4, 8}});
      canvas.fillRect(
          {{0, 0}, {8, 8}}, alternate ? blackColor() : whiteColor());
      canvas.restore();
      EXPECT_TRUE(canvas.fillPath("M0 0 L2 0 L0 2 Z", blackColor()));
      EXPECT_TRUE(canvas.strokePath("M0 7 L8 7", whiteColor(), 1));
      EXPECT_FALSE(canvas.fillPath("M?", blackColor()));
    });
    return std::make_shared<State>(
        std::make_shared<const skia::CanvasState>(std::move(data)),
        ShadowNodeFamily::Weak{});
  };
  const auto before = skia::retainedRenderRecordBytes();
  {
    auto first = state(false);
    const auto recorded = skia::retainedRenderRecordBytes();
    EXPECT_GT(recorded, before);
    auto copy = first->getData();
    first.reset();
    EXPECT_EQ(skia::retainedRenderRecordBytes(), recorded);
    auto second = state(true);
    EXPECT_GT(skia::retainedRenderRecordBytes(), recorded);
  }
  EXPECT_EQ(skia::retainedRenderRecordBytes(), before);
  recordings = 0;
  view.state = state(false);
  ShadowViewMutationList projected;
  skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(view),
        ShadowViewMutation::InsertMutation(surface, view, 0)},
       {}},
      projected);
  EXPECT_TRUE(projected.empty());
  skia::HitFrameHandle hits;
  auto frame = skia::frame(surface, surface, hits);
  EXPECT_EQ(frame.at(3), 1);
  EXPECT_EQ(
      skia::resolveTouchTarget(surface, surface, {6, 5}, hits).tag, view.tag);
  auto sample = [&](const std::vector<int32_t>& entries, int x, int y) {
    uint32_t value{};
    EXPECT_TRUE(skia::rasterNode(
        surface, view.tag, entries.at(4), &value, 1, 1, 4, 1, x, y));
    return value;
  };
  std::vector<uint32_t> records;
  skia::setRenderRecordReplayObserverForTesting(
      surface, [&](uint32_t id) { records.push_back(id); });
  EXPECT_EQ(sample(frame, 6, 6), 0xffffffffu);
  EXPECT_EQ(sample(frame, 12, 6), 0u);
  EXPECT_EQ(sample(frame, 0, 0), 0xff000000u);
  auto label = std::make_shared<ViewProps>();
  label->accessible = true;
  label->accessibilityLabel = "Drawing";
  label->transform.operations.push_back(
      {TransformOperationType::Translate, {32, UnitType::Point}, {}, {}});
  label->opacity = 0.5f;
  ASSERT_TRUE(skia::setVirtualProps(surface, view.tag, label));
  skia::HitFrameHandle movedHits;
  auto relabeled = skia::frame(surface, surface, movedHits);
  EXPECT_EQ(
      skia::resolveTouchTarget(surface, surface, {38, 5}, movedHits).tag,
      view.tag);
  EXPECT_NE(
      skia::resolveTouchTarget(surface, surface, {6, 5}, movedHits).tag,
      view.tag);
  EXPECT_EQ(
      skia::resolveTouchTarget(surface, surface, {6, 5}, hits).tag, view.tag);
  EXPECT_EQ(relabeled.at(4), frame.at(4));
  EXPECT_EQ(sample(relabeled, 6, 6), 0xffffffffu);
  const auto semantics = skia::semantics(surface, surface);
  ASSERT_EQ(semantics.size(), 1u);
  EXPECT_EQ(semantics.front().label, "Drawing");
  ASSERT_EQ(records.size(), 4u);
  EXPECT_TRUE(std::all_of(records.begin(), records.end(), [&](auto id) {
    return id == records.front();
  }));
  view.props = label;
  auto resized = view;
  resized.layoutMetrics.frame.size.width = 32;
  skia::mount(
      {surface,
       2,
       {ShadowViewMutation::UpdateMutation(view, resized, surface)},
       {}},
      projected);
  auto wider = skia::frame(surface, surface);
  EXPECT_EQ(sample(wider, 6, 6), 0u);
  EXPECT_EQ(sample(wider, 12, 6), 0xffffffffu);
  EXPECT_EQ(recordings, 1);
  auto replacement = resized;
  replacement.state = state(true);
  skia::mount(
      {surface,
       3,
       {ShadowViewMutation::UpdateMutation(resized, replacement, surface)},
       {}},
      projected);
  auto updated = skia::frame(surface, surface);
  EXPECT_NE(updated.at(4), wider.at(4));
  EXPECT_EQ(sample(updated, 12, 6), 0xff000000u);
  EXPECT_EQ(recordings, 2);
  ASSERT_EQ(records.size(), 7u);
  EXPECT_NE(records[3], records[4]);
  EXPECT_EQ(records[4], records[5]);
  EXPECT_NE(records[5], records[6]);

  auto outset = replacement;
  outset.layoutMetrics.contentInsets.left = -4;
  ASSERT_TRUE(skia::mount(
      {surface,
       4,
       {ShadowViewMutation::UpdateMutation(replacement, outset, surface)},
       {}},
      projected));
  skia::FrameHandle token;
  updated = skia::frame(surface, surface, hits, token);
  EXPECT_EQ(sample(updated, -3, 0), 0xff000000u);
  std::weak_ptr<const facebook::react::State> source = outset.state;
  replacement.state.reset();
  outset.state.reset();
  skia::setRenderRecordReplayObserverForTesting(surface, [&](uint32_t) {
    skia::detach(surface);
    EXPECT_TRUE(source.expired());
  });
  uint32_t pixel{};
  EXPECT_FALSE(skia::rasterNode(
      surface,
      view.tag,
      updated.at(4),
      &pixel,
      1,
      1,
      sizeof(pixel),
      1,
      -3,
      0,
      token));
  EXPECT_EQ(pixel, 0xff000000u);
}

TEST_F(
    SkiaFrameTest,
    stateOnlyCanvasTransitionUpdatesFilterAndNativeProjection) {
  constexpr SurfaceId surface = -162;
  skia::attach(surface, [] {}, {});
  ShadowView parent;
  parent.surfaceId = surface;
  parent.tag = 10;
  parent.componentName = "Drawing";
  parent.componentHandle =
      reinterpret_cast<ComponentHandle>(parent.componentName);
  parent.layoutMetrics.frame.size = {16, 16};
  auto filter = std::make_shared<ViewProps>();
  filter->filter = {
      {FilterType::DropShadow, DropShadowParams{4, 0, 0, blackColor()}}};
  parent.props = filter;
  auto child = parent;
  child.tag = 11;
  child.componentName = ViewComponentName;
  child.componentHandle = ViewShadowNode::Handle();
  child.layoutMetrics.frame = {{1, 1}, {2, 6}};
  auto fill = std::make_shared<ViewProps>();
  fill->backgroundColor = whiteColor();
  child.props = fill;
  ShadowViewMutationList projected;
  ASSERT_TRUE(skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(parent),
        ShadowViewMutation::CreateMutation(child),
        ShadowViewMutation::InsertMutation(surface, parent, 0),
        ShadowViewMutation::InsertMutation(parent.tag, child, 0)},
       {}},
      projected));
  auto drawing = parent;
  drawing.state = std::make_shared<ConcreteState<skia::CanvasState>>(
      std::make_shared<const skia::CanvasState>(), ShadowNodeFamily::Weak{});
  for (bool enable : {true, false}) {
    projected.clear();
    ASSERT_TRUE(skia::mount(
        {surface,
         enable ? 2 : 3,
         {ShadowViewMutation::UpdateMutation(
             enable ? parent : drawing, enable ? drawing : parent, surface)},
         {}},
        projected));
    ASSERT_EQ(projected.size(), 2u);
    EXPECT_EQ(
        projected.front().type,
        enable ? ShadowViewMutation::Remove : ShadowViewMutation::Create);
    EXPECT_EQ(
        projected.back().type,
        enable ? ShadowViewMutation::Delete : ShadowViewMutation::Insert);
    EXPECT_EQ(
        skia::nativeResponderHost(surface, child.tag),
        enable ? surface : parent.tag);
    auto entries = skia::frame(surface, surface);
    auto childEntry = 1 + skia::frameEntryWords(entries.at(3));
    ASSERT_EQ(entries.at(childEntry + 1), child.tag);
    EXPECT_EQ(entries.at(childEntry + 2) == 0, enable);
    if (enable) {
      uint32_t pixel{};
      ASSERT_TRUE(skia::rasterNode(
          surface,
          parent.tag,
          entries.at(4),
          &pixel,
          1,
          1,
          sizeof(pixel),
          1,
          5,
          3));
      EXPECT_EQ(pixel, 0xff000000u);
    }
  }
  skia::detach(surface);
}

TEST_F(SkiaFrameTest, animatedOpacityIsScopedToTheOwningSurface) {
  constexpr SurfaceId first = -17, second = -18;
  constexpr Tag tag = 42;
  for (auto surface : {first, second}) {
    skia::attach(surface, [] {}, {});
    ShadowView view;
    view.surfaceId = surface;
    view.tag = tag;
    view.componentHandle = ViewShadowNode::Handle();
    view.props = std::make_shared<ViewProps>();
    view.layoutMetrics.frame.size = {32, 32};
    ShadowViewMutationList projected;
    skia::mount(
        {surface,
         1,
         {ShadowViewMutation::CreateMutation(view),
          ShadowViewMutation::InsertMutation(surface, view, 0)},
         {}},
        projected);
  }
  auto opacity = [](SurfaceId surface) {
    const auto entries = skia::frame(surface, surface);
    float alpha;
    std::memcpy(&alpha, &entries.at(8), sizeof(alpha));
    return alpha;
  };
  EXPECT_TRUE(skia::updateAnimated(second, tag, 0.25f, nullptr));
  EXPECT_EQ(opacity(first), 1.0f);
  EXPECT_EQ(opacity(second), 0.25f);
  skia::detach(second);
  EXPECT_FALSE(skia::updateAnimated(second, tag, 0.5f, nullptr));
  EXPECT_EQ(opacity(first), 1.0f);
  skia::detach(first);
}

TEST_F(SkiaFrameTest, repeatedAnimationUpdatesPreserveFilteredRasterVersions) {
  constexpr SurfaceId surface = -98;
  int invalidations = 0;
  skia::attach(surface, [&] { ++invalidations; }, {});
  ShadowView group;
  group.surfaceId = surface;
  group.tag = 41;
  group.componentHandle = ViewShadowNode::Handle();
  group.layoutMetrics.frame.size = {24, 16};
  auto props = std::make_shared<ViewProps>();
  props->filter = {
      {FilterType::DropShadow, DropShadowParams{4, 0, 0, blackColor()}}};
  group.props = props;
  auto child = group;
  child.tag = 42;
  child.layoutMetrics.frame = {{1, 2}, {2, 6}};
  auto fill = std::make_shared<ViewProps>();
  fill->backgroundColor = whiteColor();
  child.props = fill;
  ShadowViewMutationList projected;
  skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(group),
        ShadowViewMutation::CreateMutation(child),
        ShadowViewMutation::InsertMutation(surface, group, 0),
        ShadowViewMutation::InsertMutation(group.tag, child, 0)},
       {}},
      projected);
  auto initial = skia::frame(surface, surface);
  const auto childEntry = 1 + skia::frameEntryWords(initial.at(3));
  const auto childRevision = initial.at(childEntry + 3);
  const auto unchangedOpacity = std::numeric_limits<float>::quiet_NaN();
  std::array<float, 16> matrix{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

  // An empty update is accepted, but does not request another frame.
  invalidations = 0;
  EXPECT_TRUE(
      skia::updateAnimated(surface, child.tag, unchangedOpacity, nullptr));
  EXPECT_EQ(invalidations, 0);
  EXPECT_EQ(skia::frame(surface, surface), initial);

  // The first override is retained even when it equals the declared value.
  EXPECT_TRUE(skia::updateAnimated(surface, child.tag, 1, matrix.data()));
  EXPECT_EQ(invalidations, 1);
  auto established = skia::frame(surface, surface);
  EXPECT_NE(established.at(4), initial.at(4));
  EXPECT_TRUE(skia::updateAnimated(surface, child.tag, 1, matrix.data()));
  EXPECT_EQ(invalidations, 1);
  EXPECT_EQ(skia::frame(surface, surface), established);

  // Changing either channel must invalidate the ancestor, not the child's
  // local pixels. Repeating both channels must leave that new revision intact.
  EXPECT_TRUE(skia::updateAnimated(surface, child.tag, 0.5f, matrix.data()));
  EXPECT_EQ(invalidations, 2);
  auto faded = skia::frame(surface, surface);
  EXPECT_NE(faded.at(4), established.at(4));
  EXPECT_EQ(faded.at(childEntry + 3), childRevision);
  EXPECT_TRUE(skia::updateAnimated(surface, child.tag, 0.5f, nullptr));
  EXPECT_EQ(invalidations, 2);
  EXPECT_EQ(skia::frame(surface, surface), faded);
  uint32_t pixel{};
  EXPECT_TRUE(
      skia::rasterNode(
          surface, group.tag, faded.at(4), &pixel, 1, 1, 4, 1, 1, 4));
  EXPECT_NE(pixel, 0u);

  matrix[12] = 4;
  EXPECT_TRUE(skia::updateAnimated(surface, child.tag, 0.5f, matrix.data()));
  EXPECT_EQ(invalidations, 3);
  auto moved = skia::frame(surface, surface);
  EXPECT_NE(moved.at(4), faded.at(4));
  EXPECT_EQ(moved.at(childEntry + 3), childRevision);
  EXPECT_FALSE(
      skia::rasterNode(
          surface, group.tag, faded.at(4), &pixel, 1, 1, 4, 1, 1, 4));
  EXPECT_TRUE(
      skia::rasterNode(
          surface, group.tag, moved.at(4), &pixel, 1, 1, 4, 1, 1, 4));
  EXPECT_EQ(pixel, 0u);
  EXPECT_TRUE(
      skia::rasterNode(
          surface, group.tag, moved.at(4), &pixel, 1, 1, 4, 1, 5, 4));
  EXPECT_NE(pixel, 0u);
  EXPECT_TRUE(
      skia::updateAnimated(
          surface, child.tag, unchangedOpacity, matrix.data()));
  EXPECT_EQ(invalidations, 3);
  EXPECT_EQ(skia::frame(surface, surface), moved);
  EXPECT_FALSE(skia::updateAnimated(surface, 999, 0.5f, matrix.data()));
  EXPECT_FALSE(
      skia::updateAnimated(surface - 1, child.tag, 0.5f, matrix.data()));
  EXPECT_EQ(invalidations, 3);
  skia::detach(surface);
}

TEST_F(SkiaFrameTest, repeatedVirtualPropsPreserveFilteredRasterVersions) {
  constexpr SurfaceId surface = -99;
  int invalidations = 0;
  skia::attach(surface, [&] { ++invalidations; }, {});
  ShadowView group;
  group.surfaceId = surface;
  group.tag = 41;
  group.componentHandle = ViewShadowNode::Handle();
  group.layoutMetrics.frame.size = {16, 12};
  auto props = std::make_shared<ViewProps>();
  props->filter = {
      {FilterType::DropShadow, DropShadowParams{4, 0, 0, blackColor()}}};
  group.props = props;
  auto child = group;
  child.tag = 42;
  child.layoutMetrics.frame = {{1, 2}, {2, 6}};
  auto fill = std::make_shared<ViewProps>();
  fill->backgroundColor = whiteColor();
  child.props = fill;
  ShadowViewMutationList projected;
  skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(group),
        ShadowViewMutation::CreateMutation(child),
        ShadowViewMutation::InsertMutation(surface, group, 0),
        ShadowViewMutation::InsertMutation(group.tag, child, 0)},
       {}},
      projected);
  auto before = skia::frame(surface, surface);
  invalidations = 0;
  EXPECT_TRUE(skia::setVirtualProps(surface, child.tag, fill));
  EXPECT_TRUE(skia::setVirtualProps(surface, group.tag, props));
  EXPECT_EQ(invalidations, 0);
  EXPECT_EQ(skia::frame(surface, surface), before);

  auto labeled = child;
  auto label = std::make_shared<ViewProps>(*fill);
  label->accessible = true;
  label->accessibilityLabel = "Filtered child";
  labeled.props = label;
  skia::mount(
      {surface,
       2,
       {ShadowViewMutation::UpdateMutation(child, labeled, group.tag)},
       {}},
      projected);
  EXPECT_EQ(skia::frame(surface, surface).at(4), before.at(4));
  auto semantics = skia::semantics(surface, surface);
  ASSERT_EQ(semantics.size(), 1u);
  EXPECT_EQ(semantics.front().label, "Filtered child");

  auto faded = std::make_shared<ViewProps>(*label);
  faded->opacity = 0.5f;
  EXPECT_TRUE(skia::setVirtualProps(surface, child.tag, faded));
  auto fadedFrame = skia::frame(surface, surface);
  EXPECT_NE(fadedFrame.at(4), before.at(4));
  uint32_t translucent{};
  ASSERT_TRUE(skia::rasterNode(
      surface, group.tag, fadedFrame.at(4), &translucent, 1, 1, 4, 1, 1, 4));
  EXPECT_EQ(translucent >> 24, 128u);

  auto groupProps = std::make_shared<ViewProps>(*props);
  groupProps->opacity = 0.5f;
  EXPECT_TRUE(skia::setVirtualProps(surface, group.tag, groupProps));
  EXPECT_EQ(skia::frame(surface, surface).at(4), fadedFrame.at(4));
  invalidations = 0;
  auto replacement = std::make_shared<ViewProps>();
  replacement->backgroundColor = blackColor();
  EXPECT_TRUE(skia::setVirtualProps(surface, child.tag, replacement));
  EXPECT_EQ(invalidations, 1);
  auto after = skia::frame(surface, surface);
  EXPECT_NE(after.at(4), before.at(4));
  uint32_t pixel{};
  EXPECT_TRUE(
      skia::rasterNode(
          surface, group.tag, after.at(4), &pixel, 1, 1, 4, 1, 1, 4));
  EXPECT_EQ(pixel, 0xff000000u);
  EXPECT_TRUE(skia::setVirtualProps(surface, child.tag, replacement));
  EXPECT_EQ(invalidations, 1);
  EXPECT_EQ(skia::frame(surface, surface), after);
  EXPECT_FALSE(skia::setVirtualProps(surface, child.tag, nullptr));
  EXPECT_FALSE(skia::setVirtualProps(surface, 999, replacement));
  EXPECT_EQ(invalidations, 1);
  skia::detach(surface);
}

TEST_F(SkiaFrameTest, dropShadowsFollowPaintedAlphaAndComposeInOrder) {
  constexpr SurfaceId surface = -95;
  skia::attach(surface, [] {}, {});
  ShadowView view;
  view.surfaceId = surface;
  view.tag = 41;
  view.componentHandle = ViewShadowNode::Handle();
  view.layoutMetrics.frame.size = {16, 12};
  auto props = std::make_shared<ViewProps>();
  props->yogaStyle.setBorder(yoga::Edge::Left, yoga::StyleLength::points(2));
  props->borderColors.all = whiteColor();
  props->filter = {
      {FilterType::DropShadow, DropShadowParams{4, 0, 0, blackColor()}},
      {FilterType::DropShadow, DropShadowParams{7, 0, 0, blackColor()}}};
  view.props = props;
  ShadowViewMutationList projected;
  skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(view),
        ShadowViewMutation::InsertMutation(surface, view, 0)},
       {}},
      projected);
  auto frame = skia::frame(surface, surface);
  uint32_t pixels[16]{};
  ASSERT_TRUE(skia::rasterNode(
      surface, view.tag, frame.at(4), pixels, 16, 1, sizeof(pixels), 1, 0, 6));
  EXPECT_EQ(pixels[0], 0xffffffffu);
  EXPECT_EQ(pixels[3], 0u);
  EXPECT_EQ(pixels[4], 0xff000000u);
  EXPECT_EQ(pixels[7], 0xff000000u);
  EXPECT_EQ(pixels[11], 0xff000000u);
  EXPECT_EQ(pixels[15], 0u);
  // A retained tile may only cover the shadow and omit the caster.
  uint32_t tile{};
  ASSERT_TRUE(skia::rasterNode(
      surface, view.tag, frame.at(4), &tile, 1, 1, 4, 1, 11, 6));
  EXPECT_EQ(tile, pixels[11]);
  skia::detach(surface);
}

TEST_F(
    SkiaFrameTest,
    filteredGroupTracksChildPlacementWithoutDuplicatingItsPaint) {
  constexpr SurfaceId surface = -96;
  skia::attach(surface, [] {}, {});
  ShadowView group;
  group.surfaceId = surface;
  group.tag = 41;
  group.componentHandle = ViewShadowNode::Handle();
  group.layoutMetrics.frame.size = {16, 12};
  auto props = std::make_shared<ViewProps>();
  props->filter = {
      {FilterType::DropShadow, DropShadowParams{4, 0, 0, blackColor()}}};
  group.props = props;
  auto child = group;
  child.tag = 42;
  child.layoutMetrics.frame = {{1, 2}, {2, 6}};
  auto fill = std::make_shared<ViewProps>();
  fill->backgroundColor = whiteColor();
  child.props = fill;
  child.eventEmitter =
      std::make_shared<TouchEventEmitter>(nullptr, EventDispatcher::Weak{});
  ShadowViewMutationList projected;
  skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(group),
        ShadowViewMutation::CreateMutation(child),
        ShadowViewMutation::InsertMutation(surface, group, 0),
        ShadowViewMutation::InsertMutation(group.tag, child, 0)},
       {}},
      projected);
  skia::HitFrameHandle hits;
  auto frame = skia::frame(surface, surface, hits);
  const auto childEntry = 1 + skia::frameEntryWords(frame.at(3));
  EXPECT_EQ(frame.at(childEntry + 2), 0);
  EXPECT_EQ(
      skia::resolveTouchTarget(surface, surface, {2, 4}, hits).tag, child.tag);
  std::vector<uint32_t> records;
  skia::setRenderRecordReplayObserverForTesting(
      surface, [&](uint32_t id) { records.push_back(id); });
  auto row = [&](int revision) {
    std::array<uint32_t, 16> pixels{};
    EXPECT_TRUE(skia::rasterNode(
        surface,
        group.tag,
        revision,
        pixels.data(),
        16,
        1,
        sizeof(pixels),
        1,
        0,
        4));
    return pixels;
  };
  auto before = row(frame.at(4));
  EXPECT_EQ(before[1], 0xffffffffu);
  EXPECT_EQ(before[5], 0xff000000u);
  EXPECT_EQ(before[9], 0u);
  auto moved = child;
  moved.layoutMetrics.frame.origin.x = 6;
  skia::mount(
      {surface,
       2,
       {ShadowViewMutation::UpdateMutation(child, moved, group.tag)},
       {}},
      projected);
  auto next = skia::frame(surface, surface);
  EXPECT_NE(next.at(4), frame.at(4));
  auto after = row(next.at(4));
  EXPECT_EQ(after[1], 0u);
  EXPECT_EQ(after[6], 0xffffffffu);
  EXPECT_EQ(after[10], 0xff000000u);
  auto island = moved;
  island.tag = 43;
  island.componentName = "EmbeddedControl";
  island.componentHandle =
      reinterpret_cast<ComponentHandle>(island.componentName);
  skia::mount(
      {surface,
       3,
       {ShadowViewMutation::CreateMutation(island),
        ShadowViewMutation::InsertMutation(group.tag, island, 1)},
       {}},
      projected);
  auto mixed = skia::frame(surface, surface);
  EXPECT_EQ(mixed.at(3), 0);
  EXPECT_NE(mixed.at(childEntry + 2), 0);
  const auto nativeEntry =
      childEntry + skia::frameEntryWords(mixed.at(childEntry + 2));
  EXPECT_EQ(mixed.at(nativeEntry + 1), island.tag);
  EXPECT_EQ(mixed.at(nativeEntry + 2), 2);
  auto repositioned = moved;
  repositioned.layoutMetrics.frame.origin.x = 8;
  skia::mount(
      {surface,
       4,
       {ShadowViewMutation::UpdateMutation(moved, repositioned, group.tag)},
       {}},
      projected);
  auto split = skia::frame(surface, surface);
  EXPECT_EQ(split.at(4), mixed.at(4));
  EXPECT_EQ(split.at(nativeEntry + 1), island.tag);
  skia::mount(
      {surface,
       5,
       {ShadowViewMutation::RemoveMutation(group.tag, island, 1),
        ShadowViewMutation::DeleteMutation(island)},
       {}},
      projected);
  auto restored = skia::frame(surface, surface);
  EXPECT_NE(restored.at(4), next.at(4));
  EXPECT_NE(restored.at(4), mixed.at(4));
  auto finalPixels = row(restored.at(4));
  EXPECT_EQ(finalPixels[6], 0u);
  EXPECT_EQ(finalPixels[8], 0xffffffffu);
  EXPECT_EQ(finalPixels[12], 0xff000000u);
  ASSERT_EQ(records.size(), 3u);
  EXPECT_NE(records[0], records[1]);
  EXPECT_NE(records[1], records[2]);
  skia::detach(surface);
}

TEST_F(SkiaFrameTest, nativeIslandSeparatesSiblingFilterRecords) {
  constexpr SurfaceId surface = -163;
  skia::attach(surface, [] {}, {});
  auto filter = std::make_shared<ViewProps>();
  filter->filter = {
      {FilterType::DropShadow, DropShadowParams{4, 0, 0, blackColor()}}};
  auto fill = std::make_shared<ViewProps>();
  fill->backgroundColor = whiteColor();
  auto view = [&](Tag tag, Float x, Float width, const Props::Shared& props) {
    ShadowView v;
    v.tag = tag;
    v.surfaceId = surface;
    v.componentHandle = ViewShadowNode::Handle();
    v.layoutMetrics.frame = {{x, 0}, {width, 8}};
    v.props = props;
    return v;
  };
  auto outer = view(10, 0, 24, filter);
  auto back = view(11, 0, 12, filter);
  auto front = view(12, 8, 12, filter);
  auto backInk = view(13, 0, 4, fill);
  auto frontInk = view(14, 0, 4, fill);
  backInk.eventEmitter = frontInk.eventEmitter =
      std::make_shared<TouchEventEmitter>(nullptr, EventDispatcher::Weak{});
  auto island = view(15, 2, 10, std::make_shared<ViewProps>());
  island.componentName = "EmbeddedControl";
  island.componentHandle =
      reinterpret_cast<ComponentHandle>(island.componentName);
  ShadowViewMutationList changes, projected;
  auto add = [&](Tag parent, const ShadowView& child, int index) {
    changes.push_back(ShadowViewMutation::CreateMutation(child));
    changes.push_back(ShadowViewMutation::InsertMutation(parent, child, index));
  };
  add(surface, outer, 0);
  add(outer.tag, back, 0);
  add(back.tag, backInk, 0);
  add(outer.tag, island, 1);
  add(outer.tag, front, 2);
  add(front.tag, frontInk, 0);
  ASSERT_TRUE(skia::mount({surface, 1, std::move(changes), {}}, projected));
  std::vector<uint32_t> records;
  skia::setRenderRecordReplayObserverForTesting(
      surface, [&](uint32_t id) { records.push_back(id); });
  auto checkFrame = [&](bool nativeLast, uint32_t backColor) {
    skia::HitFrameHandle hit;
    auto frame = skia::frame(surface, surface, hit);
    std::vector<Tag> draws;
    for (size_t i = 1; i < frame.size();
         i += skia::frameEntryWords(frame.at(i + 2))) {
      const Tag tag = frame.at(i + 1);
      const auto mode = frame.at(i + 2);
      if (mode == 0)
        continue;
      draws.push_back(tag);
      if (tag == island.tag) {
        EXPECT_EQ(mode, 2);
        continue;
      }
      ASSERT_TRUE(tag == back.tag || tag == front.tag);
      ASSERT_EQ(mode, 1);
      std::array<uint32_t, 8> pixels{};
      ASSERT_TRUE(skia::rasterNode(
          surface,
          tag,
          frame.at(i + 3),
          pixels.data(),
          8,
          1,
          sizeof(pixels),
          1,
          0,
          2));
      EXPECT_EQ(pixels[1], tag == back.tag ? backColor : 0xffffffffu);
      EXPECT_EQ(pixels[5], 0xff000000u);
    }
    const std::vector<Tag> expected = nativeLast
        ? std::vector<Tag>{back.tag, front.tag, island.tag}
        : std::vector<Tag>{back.tag, island.tag, front.tag};
    EXPECT_EQ(draws, expected);
    EXPECT_EQ(
        skia::resolveTouchTarget(surface, surface, {1, 2}, hit).tag,
        backInk.tag);
    auto embedded = skia::resolveTouchTarget(surface, surface, {3, 2}, hit);
    EXPECT_EQ(embedded.kind, skia::TouchTargetKind::Embedded);
    EXPECT_EQ(embedded.tag, island.tag);
    EXPECT_EQ(
        skia::resolveTouchTarget(surface, surface, {9, 2}, hit).tag,
        nativeLast ? island.tag : frontInk.tag);
  };
  checkFrame(false, 0xffffffffu);
  auto darker = backInk;
  auto dark = std::make_shared<ViewProps>();
  dark->backgroundColor = blackColor();
  darker.props = dark;
  ASSERT_TRUE(skia::mount(
      {surface,
       2,
       {ShadowViewMutation::UpdateMutation(backInk, darker, back.tag)},
       {}},
      projected));
  checkFrame(false, 0xff000000u);
  ASSERT_TRUE(skia::mount(
      {surface,
       3,
       {ShadowViewMutation::RemoveMutation(outer.tag, island, 1),
        ShadowViewMutation::InsertMutation(outer.tag, island, 2)},
       {}},
      projected));
  checkFrame(true, 0xff000000u);
  ASSERT_EQ(records.size(), 6u);
  EXPECT_NE(records[0], records[2]);
  EXPECT_EQ(records[1], records[3]);
  EXPECT_EQ(records[2], records[4]);
  EXPECT_EQ(records[3], records[5]);
  skia::detach(surface);
}

TEST_F(SkiaFrameTest, nativeHolderTransitionExpiresFilteredPagePixels) {
  constexpr SurfaceId surface = -161;
  skia::attach(surface, [] {}, {});
  ShadowView holder;
  holder.surfaceId = surface;
  holder.tag = 10;
  holder.componentName = "NativeHolder";
  holder.componentHandle =
      reinterpret_cast<ComponentHandle>(holder.componentName);
  holder.traits.set(ShadowNodeTraits::Trait::HostsChildrenSeparately);
  holder.props = std::make_shared<ViewProps>();
  holder.layoutMetrics.frame.size = {16, 16};

  ShadowView page;
  page.surfaceId = surface;
  page.tag = 11;
  page.componentHandle = ViewShadowNode::Handle();
  page.layoutMetrics.frame.size = {16, 16};
  auto filter = std::make_shared<ViewProps>();
  filter->filter = {
      {FilterType::DropShadow, DropShadowParams{4, 0, 0, blackColor()}}};
  page.props = filter;
  auto child = page;
  child.tag = 12;
  child.layoutMetrics.frame = {{1, 1}, {2, 6}};
  auto fill = std::make_shared<ViewProps>();
  fill->backgroundColor = whiteColor();
  child.props = fill;
  ShadowViewMutationList projected;
  ASSERT_TRUE(skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(holder),
        ShadowViewMutation::CreateMutation(page),
        ShadowViewMutation::CreateMutation(child),
        ShadowViewMutation::InsertMutation(surface, page, 0),
        ShadowViewMutation::InsertMutation(surface, holder, 1),
        ShadowViewMutation::InsertMutation(page.tag, child, 0)},
       {}},
      projected));
  auto frame = skia::frame(surface, surface);
  ASSERT_EQ(frame.at(2), page.tag);
  const auto revision = frame.at(4);
  uint32_t pixel{};
  auto sample = [&](int paintRevision) {
    return skia::rasterNode(
        surface, page.tag, paintRevision, &pixel, 1, 1, sizeof(pixel), 1, 5, 3);
  };
  ASSERT_TRUE(sample(revision));
  EXPECT_EQ(pixel, 0xff000000u);

  ASSERT_TRUE(skia::mount(
      {surface,
       2,
       {ShadowViewMutation::RemoveMutation(surface, page, 0),
        ShadowViewMutation::InsertMutation(holder.tag, page, 0)},
       {}},
      projected));
  EXPECT_EQ(skia::virtualComponentHandle(surface, page.tag), 0);
  pixel = 0x12345678;
  EXPECT_FALSE(sample(revision));
  EXPECT_EQ(pixel, 0x12345678u);

  ASSERT_TRUE(skia::mount(
      {surface,
       3,
       {ShadowViewMutation::RemoveMutation(holder.tag, page, 0),
        ShadowViewMutation::InsertMutation(surface, page, 0)},
       {}},
      projected));
  frame = skia::frame(surface, surface);
  ASSERT_EQ(frame.at(2), page.tag);
  EXPECT_NE(frame.at(4), revision);
  EXPECT_FALSE(sample(revision));
  ASSERT_TRUE(sample(frame.at(4)));
  EXPECT_EQ(pixel, 0xff000000u);
  skia::detach(surface);
}

TEST_F(SkiaFrameTest, shadowPaintBoundsPreserveTheFollowingSibling) {
  constexpr SurfaceId surface = -89;
  skia::attach(surface, [] {}, {});
  ShadowView card;
  card.surfaceId = surface;
  card.tag = 41;
  card.componentHandle = ViewShadowNode::Handle();
  auto props = std::make_shared<ViewProps>();
  props->backgroundColor = whiteColor();
  props->shadowColor = blackColor();
  props->shadowOpacity = 1;
  props->shadowRadius = 4;
  props->shadowOffset = {0, 4};
  card.props = props;
  card.layoutMetrics.frame.size = {32, 32};
  auto sibling = card;
  sibling.tag = 42;
  sibling.props = std::make_shared<ViewProps>();
  ShadowViewMutationList projected;
  skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(card),
        ShadowViewMutation::InsertMutation(surface, card, 0),
        ShadowViewMutation::CreateMutation(sibling),
        ShadowViewMutation::InsertMutation(surface, sibling, 1)},
       {}},
      projected);
  skia::HitFrameHandle hits;
  const auto frame = skia::frame(surface, surface, hits);
  ASSERT_TRUE(hits);
  ASSERT_GT(frame.size(), 4);
  const auto next = 1 + skia::frameEntryWords(frame.at(3));
  EXPECT_EQ(frame.at(2), card.tag);
  EXPECT_EQ(frame.at(next + 1), sibling.tag);
  EXPECT_EQ(frame.at(3), skia::RasterWithPaintBounds);
  uint32_t pixels[32]{};
  ASSERT_TRUE(
      skia::rasterNode(
          surface, card.tag, frame.at(4), pixels, 32, 1, 128, 1, 0, 34));
  EXPECT_NE(pixels[16], 0u);
#ifdef __ANDROID__
  auto raised = card;
  auto elevatedProps = std::make_shared<ViewProps>();
  elevatedProps->backgroundColor = whiteColor();
  elevatedProps->elevation = 8;
  elevatedProps->borderRadii.topLeft = ValueUnit(50, UnitType::Percent);
  raised.layoutMetrics.frame.size = {32, 16};
  raised.props = elevatedProps;
  skia::mount(
      {surface,
       2,
       {ShadowViewMutation::UpdateMutation(card, raised, surface)},
       {}},
      projected);
  const auto elevated = skia::frame(surface, surface);
  EXPECT_EQ(elevated.at(2), sibling.tag);
  const auto raisedIndex = 1 + skia::frameEntryWords(elevated.at(3));
  EXPECT_EQ(elevated.at(raisedIndex + 1), card.tag);
  const auto flags = elevated.at(raisedIndex + 2);
  ASSERT_TRUE(flags & skia::ElevatedOutline);
  ASSERT_TRUE(flags & skia::EllipticalCorners);
  EXPECT_EQ(elevated.at(raisedIndex), raisedIndex + skia::frameEntryWords(flags));
  EXPECT_EQ(elevated.at(raisedIndex + 10), std::bit_cast<int32_t>(16.f));
  EXPECT_EQ(elevated.at(raisedIndex + 25), std::bit_cast<int32_t>(8.f));
  auto lowered = raised;
  lowered.props = sibling.props;
  skia::mount(
      {surface,
       3,
       {ShadowViewMutation::UpdateMutation(raised, lowered, surface)},
       {}},
      projected);
  const auto flat = skia::frame(surface, surface);
  EXPECT_EQ(flat.at(2), card.tag);
  EXPECT_EQ(flat.at(2 + skia::frameEntryWords(flat.at(3))), sibling.tag);
#endif
  skia::detach(surface);
}

TEST_F(SkiaFrameTest, rasterRevisionTracksLocalContentAcrossTagReuse) {
  constexpr SurfaceId surface = -9;
  skia::attach(surface, [] {}, {});
  ShadowView view;
  view.surfaceId = surface;
  view.tag = 10;
  view.componentHandle = ViewShadowNode::Handle();
  view.layoutMetrics.frame.size = {16, 16};
  view.props = std::make_shared<ViewProps>();
  ShadowViewMutationList projected;
  auto mount = [&](int transaction, ShadowViewMutationList changes) {
    skia::mount({surface, transaction, std::move(changes), {}}, projected);
  };
  auto revision = [&] { return skia::frame(surface, surface).at(4); };
  uint32_t pixels[16 * 16];
  auto raster = [&](int version) {
    return skia::rasterNode(
        surface, view.tag, version, pixels, 16, 16, 64, 1, 0, 0);
  };

  mount(
      1,
      {ShadowViewMutation::CreateMutation(view),
       ShadowViewMutation::InsertMutation(surface, view, 0)});
  int original = revision();
  EXPECT_TRUE(raster(original));
  auto moved = view;
  moved.layoutMetrics.frame.origin.y = 30;
  mount(2, {ShadowViewMutation::UpdateMutation(view, moved, surface)});
  EXPECT_EQ(revision(), original);
  auto resized = moved;
  resized.layoutMetrics.frame.size.width = 12;
  mount(3, {ShadowViewMutation::UpdateMutation(moved, resized, surface)});
  EXPECT_NE(revision(), original);
  EXPECT_FALSE(raster(original));
  mount(
      4,
      {ShadowViewMutation::RemoveMutation(surface, resized, 0),
       ShadowViewMutation::DeleteMutation(resized),
       ShadowViewMutation::CreateMutation(view),
       ShadowViewMutation::InsertMutation(surface, view, 0)});
  EXPECT_FALSE(raster(original));
  EXPECT_TRUE(raster(revision()));
  skia::detach(surface);
}

#ifdef __ANDROID__
TEST_F(SkiaFrameTest, transformingEmbeddedAncestorPreservesNativeParent) {
  constexpr SurfaceId surface = -164;
  skia::attach(surface, [] {}, {});
  ShadowView parent;
  parent.surfaceId = surface;
  parent.tag = 10;
  parent.componentHandle = ViewShadowNode::Handle();
  parent.props = std::make_shared<ViewProps>();
  parent.layoutMetrics.frame = {{20, 30}, {100, 100}};
  auto child = parent;
  child.tag = 20;
  child.componentName = "EmbeddedControl";
  child.componentHandle =
      reinterpret_cast<ComponentHandle>(child.componentName);
  child.layoutMetrics.frame = {{7, 8}, {30, 40}};
  ShadowViewMutationList projected;
  skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(parent),
        ShadowViewMutation::CreateMutation(child),
        ShadowViewMutation::InsertMutation(surface, parent, 0),
        ShadowViewMutation::InsertMutation(parent.tag, child, 0)},
       {}},
      projected);
  ASSERT_FALSE(projected.empty());
  const auto& inserted = projected.back();
  EXPECT_EQ(inserted.type, ShadowViewMutation::Insert);
  EXPECT_EQ(inserted.parentTag, parent.tag);
  EXPECT_EQ(inserted.newChildShadowView.tag, child.tag);
  EXPECT_EQ(inserted.newChildShadowView.layoutMetrics, child.layoutMetrics);

  auto translated = parent;
  auto props = std::make_shared<ViewProps>();
  props->transform.operations.push_back(
      {TransformOperationType::Translate, {12, UnitType::Point}, {}, {}});
  translated.props = props;
  projected.clear();
  skia::mount(
      {surface,
       2,
       {ShadowViewMutation::UpdateMutation(parent, translated, surface)},
       {}},
      projected);
  ASSERT_EQ(projected.size(), 1u);
  EXPECT_EQ(projected.front().type, ShadowViewMutation::Update);
  EXPECT_EQ(projected.front().newChildShadowView.props, translated.props);
  EXPECT_TRUE(skia::updateAnimated(surface, parent.tag, 0.25f, nullptr));
  skia::detach(surface);
}
#endif

TEST_F(SkiaFrameTest, embeddedClipPreservesBothCornerAxes) {
  constexpr SurfaceId surface = -5;
  skia::attach(surface, [] {}, {});
  ShadowView parent;
  parent.surfaceId = surface;
  parent.tag = 10;
  parent.componentHandle = ScrollViewShadowNode::Handle();
  parent.layoutMetrics.frame.size = {100, 48};
  auto props = std::make_shared<ScrollViewProps>();
  props->yogaStyle.setOverflow(yoga::Overflow::Hidden);
  props->borderRadii.topLeft = ValueUnit(50, UnitType::Percent);
  props->borderRadii.bottomRight = ValueUnit(25, UnitType::Percent);
  parent.props = props;
  auto child = parent;
  child.tag = 20;
  child.componentName = "EmbeddedControl";
  child.componentHandle = reinterpret_cast<ComponentHandle>(child.componentName);
  child.props = std::make_shared<ViewProps>();
  ShadowViewMutationList projected;
  skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(parent),
        ShadowViewMutation::CreateMutation(child),
        ShadowViewMutation::InsertMutation(surface, parent, 0),
        ShadowViewMutation::InsertMutation(parent.tag, child, 0)},
       {}},
      projected);
  const auto geometry = skia::platformGeometry(surface, 2);
  skia::detach(surface);
  const std::vector<int32_t> expected{
      child.tag, 0, 0, -1, 0, 200, 96, 1, 0, 0, 200, 96, 100, 48, 0, 0, 50, 24, 0, 0};
  EXPECT_EQ(geometry, expected);
}

TEST_F(SkiaFrameTest, animatedScrollPositionsEmbeddedControlAtDrawOffset) {
  constexpr SurfaceId surface = -5;
  skia::attach(surface, [] {}, {});
  ShadowView scroll;
  scroll.surfaceId = surface;
  scroll.tag = 10;
  scroll.componentHandle = ScrollViewShadowNode::Handle();
  scroll.props = std::make_shared<ScrollViewProps>();
  scroll.eventEmitter = std::make_shared<ScrollViewEventEmitter>(
      nullptr, EventDispatcher::Weak{});
  scroll.layoutMetrics.frame.size = {100, 100};
  auto state = std::make_shared<ScrollViewState>();
  state->contentBoundingRect.size = {100, 250};
  scroll.state = std::make_shared<ScrollViewShadowNode::ConcreteState>(
      state, ShadowNodeFamily::Weak{});

  ShadowView control;
  control.surfaceId = surface;
  control.tag = 20;
  control.componentName = "EmbeddedControl";
  control.componentHandle =
      reinterpret_cast<ComponentHandle>(control.componentName);
  control.props = std::make_shared<ViewProps>();
  control.layoutMetrics.frame = {{0, 0}, {80, 75}};
  ShadowViewMutationList projected;
  skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(scroll),
        ShadowViewMutation::CreateMutation(control),
        ShadowViewMutation::InsertMutation(surface, scroll, 0),
        ShadowViewMutation::InsertMutation(scroll.tag, control, 0)},
       {}},
      projected);

  constexpr float density = 2;
  auto previous = skia::platformGeometry(surface, density);
  EXPECT_TRUE(skia::scrollTo(surface, scroll.tag, {0, 55}, false, true));
  std::this_thread::sleep_for(std::chrono::milliseconds(20));
  std::vector<int32_t> geometry;
  const auto draw = skia::frame(surface, surface, density, geometry);
  ASSERT_GE(draw.size(), 24u);
  ASSERT_GE(geometry.size(), 8u);
  ASSERT_GE(previous.size(), 8u);
  ASSERT_EQ(draw[2], scroll.tag);
  ASSERT_EQ(geometry[0], control.tag);
  float offset;
  std::memcpy(&offset, &draw[10], sizeof(offset));
  // A native hit leaves the synthetic gesture path empty. The exposed strip
  // immediately below the control belongs to the scene's scroll view.
  const float bottom = control.layoutMetrics.frame.size.height - offset;
  auto inside = skia::gesturePath(surface, surface, {10, bottom - 1}, density);
  auto below = skia::gesturePath(surface, surface, {10, bottom + 1}, density);
  EXPECT_TRUE(inside.empty());
  ASSERT_FALSE(below.empty());
  EXPECT_EQ(below.front(), scroll.tag);
  EXPECT_GT(offset, 0);
  EXPECT_NE(geometry[2], previous[2]);
  EXPECT_EQ(geometry[2], std::round(-offset * density));
  EXPECT_EQ(previous[3], -1);
  EXPECT_EQ(geometry[3], 0);
  EXPECT_EQ(geometry[4], std::round(offset * density));

#ifdef __ANDROID__
  // Mounting an unrelated scene node after scrolling must leave native layout
  // alone.
  EXPECT_TRUE(skia::scrollTo(surface, scroll.tag, {0, 35}, false, false));
  skia::frame(surface, surface, density, geometry);
  ASSERT_GE(geometry.size(), 8u);
  EXPECT_EQ(geometry[2], -70);
  ShadowView sibling;
  sibling.surfaceId = surface;
  sibling.tag = 30;
  sibling.componentHandle = ViewShadowNode::Handle();
  sibling.props = std::make_shared<ViewProps>();
  sibling.layoutMetrics.frame.size = {10, 10};
  projected.clear();
  skia::mount(
      {surface,
       2,
       {ShadowViewMutation::CreateMutation(sibling),
        ShadowViewMutation::InsertMutation(surface, sibling, 1)},
       {}},
      projected);
  EXPECT_TRUE(projected.empty());

  EXPECT_TRUE(skia::scrollTo(surface, scroll.tag, {0, 45}, false, false));
  auto styled = control;
  styled.props = std::make_shared<ViewProps>();
  projected.clear();
  skia::mount(
      {surface,
       3,
       {ShadowViewMutation::UpdateMutation(control, styled, scroll.tag)},
       {}},
      projected);
  ASSERT_EQ(projected.size(), 1u);
  EXPECT_EQ(projected[0].newChildShadowView.props, styled.props);
  EXPECT_EQ(
      projected[0].oldChildShadowView.layoutMetrics,
      projected[0].newChildShadowView.layoutMetrics);

  auto moved = styled;
  moved.layoutMetrics.frame = {{8, 12}, {81, 64}};
  projected.clear();
  skia::mount(
      {surface,
       4,
       {ShadowViewMutation::UpdateMutation(styled, moved, scroll.tag)},
       {}},
      projected);
  ASSERT_EQ(projected.size(), 1u);
  const auto& frame = projected[0].newChildShadowView.layoutMetrics.frame;
  EXPECT_EQ(frame.origin.x, 8);
  EXPECT_EQ(frame.origin.y, -33);
  EXPECT_EQ(frame.size.height, 64);

  // A custom native container can host its children outside the Skia surface.
  // Its children must continue receiving their projected native layout.
  auto container = control;
  container.tag = 40;
  projected.clear();
  skia::mount(
      {surface,
       5,
       {ShadowViewMutation::CreateMutation(container),
        ShadowViewMutation::RemoveMutation(surface, scroll, 0),
        ShadowViewMutation::InsertMutation(surface, container, 0),
        ShadowViewMutation::InsertMutation(container.tag, scroll, 0)},
       {}},
      projected);
  EXPECT_TRUE(skia::scrollTo(surface, scroll.tag, {0, 55}, false, false));
  // A scroll changes the native projection even when the next Fabric commit
  // only updates a virtual sibling.
  auto styledSibling = sibling;
  styledSibling.props = std::make_shared<ViewProps>();
  projected.clear();
  skia::mount(
      {surface,
       6,
       {ShadowViewMutation::UpdateMutation(sibling, styledSibling, surface)},
       {}},
      projected);
  ASSERT_EQ(projected.size(), 1u);
  EXPECT_EQ(projected[0].newChildShadowView.tag, control.tag);
  EXPECT_EQ(projected[0].newChildShadowView.layoutMetrics.frame.origin.y, -43);

  // With the control in a sibling branch it stays fixed as the list scrolls.
  projected.clear();
  skia::mount(
      {surface,
       7,
       {ShadowViewMutation::RemoveMutation(scroll.tag, moved, 0),
        ShadowViewMutation::InsertMutation(surface, moved, 2)},
       {}},
      projected);
  EXPECT_TRUE(skia::scrollTo(surface, scroll.tag, {0, 65}, false, false));
  projected.clear();
  skia::mount(
      {surface,
       8,
       {ShadowViewMutation::UpdateMutation(styledSibling, sibling, surface)},
       {}},
      projected);
  EXPECT_TRUE(projected.empty());
  geometry = skia::platformGeometry(surface, density);
  ASSERT_EQ(geometry.size(), 16u);
  EXPECT_EQ(geometry[8], moved.tag);
  EXPECT_EQ(geometry[10], 24);

  // Restoring the same control must use the latest offset and resume updates.
  projected.clear();
  skia::mount(
      {surface,
       9,
       {ShadowViewMutation::RemoveMutation(surface, moved, 2),
        ShadowViewMutation::InsertMutation(scroll.tag, moved, 0)},
       {}},
      projected);
  EXPECT_TRUE(skia::scrollTo(surface, scroll.tag, {0, 75}, false, false));
  projected.clear();
  skia::mount(
      {surface,
       10,
       {ShadowViewMutation::UpdateMutation(sibling, styledSibling, surface)},
       {}},
      projected);
  ASSERT_EQ(projected.size(), 1u);
  EXPECT_EQ(projected[0].oldChildShadowView.layoutMetrics.frame.origin.y, -53);
  EXPECT_EQ(projected[0].newChildShadowView.layoutMetrics.frame.origin.y, -63);
#endif
  skia::detach(surface);
}

TEST_F(SkiaFrameTest, declaredNativeHolderOwnsItsScrollViewUntilReparented) {
  auto surface = -21;
  skia::attach(surface, [] {}, {});
  ShadowView holder;
  holder.surfaceId = surface;
  holder.tag = 10;
  holder.componentName = "TestNativeWindow";
  holder.traits.set(ShadowNodeTraits::Trait::HostsChildrenSeparately);
  holder.componentHandle =
      reinterpret_cast<ComponentHandle>(holder.componentName);
  holder.props = std::make_shared<ViewProps>();
  holder.layoutMetrics.frame.size = {100, 100};

  auto scroll = holder;
  scroll.tag = 20;
  scroll.traits.unset(ShadowNodeTraits::Trait::HostsChildrenSeparately);
  scroll.componentHandle = ScrollViewShadowNode::Handle();
  scroll.componentName = ScrollViewComponentName;
  scroll.props = std::make_shared<ScrollViewProps>();
  auto content = holder;
  content.tag = 25;
  content.traits.unset(ShadowNodeTraits::Trait::HostsChildrenSeparately);
  content.componentName = ViewComponentName;
  content.componentHandle = ViewShadowNode::Handle();
  content.layoutMetrics.frame.size = {100, 500};

  auto child = content;
  child.tag = 30;
  ShadowViewMutationList projected;
  skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(holder),
        ShadowViewMutation::CreateMutation(scroll),
        ShadowViewMutation::CreateMutation(content),
        ShadowViewMutation::CreateMutation(child),
        ShadowViewMutation::InsertMutation(surface, holder, 0),
        ShadowViewMutation::InsertMutation(holder.tag, scroll, 0),
        ShadowViewMutation::InsertMutation(scroll.tag, content, 0),
        ShadowViewMutation::InsertMutation(content.tag, child, 0)},
       {}},
      projected);
  bool nativeContent = false;
  for (const auto& mutation : projected) {
    if (mutation.type == ShadowViewMutation::Insert &&
        mutation.parentTag == scroll.tag &&
        mutation.newChildShadowView.tag == content.tag) {
      nativeContent = true;
    }
  }
  EXPECT_TRUE(nativeContent);
  EXPECT_EQ(skia::virtualComponentHandle(surface, content.tag), 0);
  EXPECT_TRUE(skia::setPortal(surface, content.tag, false));
  EXPECT_EQ(skia::nativeResponderHost(surface, scroll.tag), scroll.tag);
  EXPECT_EQ(skia::nativeResponderHost(surface, child.tag), content.tag);
  EXPECT_EQ(skia::frame(surface, content.tag).at(2), child.tag);
#ifndef __ANDROID__
  EXPECT_EQ(skia::nativeContentHosts(surface), std::vector<Tag>{content.tag});
#endif
  EXPECT_FALSE(skia::scrollTo(surface, scroll.tag, {0, 60}, false, false));
  EXPECT_FALSE(skia::scrollTo(surface, scroll.tag, {}, true, true));
  projected.clear();
  skia::mount(
      {surface,
       2,
       {ShadowViewMutation::RemoveMutation(scroll.tag, content, 0),
        ShadowViewMutation::InsertMutation(surface, content, 0)},
       {}},
      projected);
  EXPECT_EQ(skia::nativeResponderHost(surface, child.tag), surface);
  EXPECT_EQ(skia::frame(surface, surface).at(2), content.tag);
  EXPECT_EQ(
      skia::virtualComponentHandle(surface, content.tag),
      content.componentHandle);
  EXPECT_FALSE(skia::setPortal(surface, content.tag, true));
  EXPECT_TRUE(skia::nativeContentHosts(surface).empty());
  skia::detach(surface);
}

TEST_F(SkiaFrameTest, redirectedPageOwnsItsEmbeddedGeometry) {
  constexpr SurfaceId surface = -6;
  skia::attach(surface, [] {}, {});
  ShadowView pager;
  pager.tag = 10;
  pager.surfaceId = surface;
  pager.componentName = "RNCViewPager";
  pager.componentHandle =
      reinterpret_cast<ComponentHandle>(pager.componentName);
  pager.props = std::make_shared<ViewProps>();
  pager.layoutMetrics.frame = {{20, 30}, {100, 100}};

  ShadowView page = pager;
  page.tag = 15;
  page.componentName = ViewComponentName;
  page.componentHandle = ViewShadowNode::Handle();
  page.layoutMetrics.frame = {{40, 50}, {100, 100}};
  ShadowView control = pager;
  control.tag = 20;
  control.componentName = "EmbeddedControl";
  control.componentHandle =
      reinterpret_cast<ComponentHandle>(control.componentName);
  control.layoutMetrics.frame = {{5, 10}, {30, 30}};

  ShadowViewMutationList projected;
  skia::mount(
      {surface,
       1,
       {ShadowViewMutation::CreateMutation(pager),
        ShadowViewMutation::CreateMutation(page),
        ShadowViewMutation::CreateMutation(control),
        ShadowViewMutation::InsertMutation(surface, pager, 0),
        ShadowViewMutation::InsertMutation(pager.tag, page, 0),
        ShadowViewMutation::InsertMutation(page.tag, control, 0)},
       {}},
      projected);
  std::vector<int32_t> rootGeometry;
  std::vector<int32_t> pageGeometry;
  EXPECT_TRUE(skia::setPortal(surface, page.tag, true));
  skia::frame(surface, surface, 2, rootGeometry);
  skia::frame(surface, page.tag, 2, pageGeometry);
  ASSERT_EQ(rootGeometry.size(), 8u);
  EXPECT_EQ(rootGeometry[0], pager.tag);
  ASSERT_EQ(pageGeometry.size(), 8u);
  EXPECT_EQ(pageGeometry[0], control.tag);
  EXPECT_EQ(pageGeometry[1], 10);
  EXPECT_EQ(pageGeometry[2], 20);

  // Move the only embedded leaf out of the page, then back into it.
  for (bool restore : {false, true}) {
    const Tag from = restore ? surface : page.tag;
    const Tag to = restore ? page.tag : surface;
    projected.clear();
    skia::mount(
        {surface,
         restore ? 3 : 2,
         {ShadowViewMutation::RemoveMutation(from, control, restore ? 1 : 0),
          ShadowViewMutation::InsertMutation(to, control, restore ? 0 : 1)},
         {}},
        projected);
    skia::setPortal(surface, page.tag, true);
    rootGeometry.clear();
    pageGeometry.clear();
    skia::frame(surface, surface, 2, rootGeometry);
    skia::frame(surface, page.tag, 2, pageGeometry);
    ASSERT_EQ(rootGeometry.size(), restore ? 8u : 16u);
    EXPECT_EQ(rootGeometry[0], pager.tag);
    ASSERT_EQ(pageGeometry.size(), restore ? 8u : 0u);
    const auto& geometry = restore ? pageGeometry : rootGeometry;
    const size_t offset = restore ? 0 : 8;
    EXPECT_EQ(geometry[offset], control.tag);
    EXPECT_EQ(geometry[offset + 1], 10);
    EXPECT_EQ(geometry[offset + 2], 20);
  }
  skia::detach(surface);
}

} // namespace
} // namespace facebook::react
#endif
