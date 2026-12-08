/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#include <android/bitmap.h>
#include <cassert>
#include <fbjni/NativeRunnable.h>
#include <fbjni/fbjni.h>
#include <folly/ScopeGuard.h>
#include <react/renderer/components/text/SkiaImagePixels.h>
#include <react/jni/ReadableNativeArray.h>
#include <react/renderer/components/image/ImageShadowNode.h>
#include <react/renderer/components/text/SkiaSurface.h>
#include "SkiaGpuRaster.h"
#ifdef REACT_NATIVE_SKIA_GPU
#include <android/hardware_buffer_jni.h>
#include <dlfcn.h>
#include <react/renderer/components/text/platform/skia/android/SkiaHardwareBufferWatch.h>
#endif

namespace facebook::react {
class RasterCancellation : public jni::JavaClass<RasterCancellation> {
 public:
  static constexpr auto kJavaDescriptor = "Ljava/lang/Runnable;";
};
class SemanticsCollector : public jni::JavaClass<SemanticsCollector> {
 public:
  static constexpr auto kJavaDescriptor = "Lcom/facebook/react/fabric/SkiaAccessibility;";
};
class SkiaHitFrame : public jni::HybridClass<SkiaHitFrame> {
 public:
  static constexpr auto kJavaDescriptor = "Lcom/facebook/react/fabric/SkiaRaster$HitFrame;";
  explicit SkiaHitFrame(skia::HitFrameHandle value) : handle(std::move(value)) {}
  const skia::HitFrameHandle handle;
};
class SkiaRenderFrame : public jni::HybridClass<SkiaRenderFrame> {
 public:
  static constexpr auto kJavaDescriptor = "Lcom/facebook/react/fabric/SkiaRaster$RenderFrame;";
  explicit SkiaRenderFrame(skia::FrameHandle value) : handle(std::move(value)) {}
  const skia::FrameHandle handle;
};
class SkiaDecodedBitmap : public jni::HybridClass<SkiaDecodedBitmap> {
 public:
  static constexpr auto kJavaDescriptor = "Lcom/facebook/react/fabric/SkiaRaster$DecodedBitmap;";
  std::weak_ptr<const skia::DecodedImage> pixels;
};
// A detached host explicitly shrinks its lease. HybridData also releases it
// if an unattached host and its LRU become unreachable together.
class SkiaTileReservation : public jni::HybridClass<SkiaTileReservation> {
 public:
  static constexpr auto kJavaDescriptor = "Lcom/facebook/react/fabric/SkiaRaster$TileReservation;";
  ~SkiaTileReservation() {
    if (!bytes_) return;
#ifdef REACT_NATIVE_SKIA_GPU
    skia::releaseHardwareTileCache(this, bytes_);
#else
    skia::resizeCachedTileBytes(bytes_, 0);
#endif
  }

  jint limitForStagedTile(jint bytes) const {
    return static_cast<jint>(std::min<size_t>(INT32_MAX, skia::stagedTileCacheLimit(bytes_, bytes)));
  }

  void restageCachedTile(jint bytes) {
    assert(bytes >= 0 && bytes <= bytes_);
    skia::restageCachedTile(bytes);
    bytes_ -= bytes;
  }

  void finishAdmission(jint next, jint tileBytes) {
    skia::finishStagedTileCacheAdmission(bytes_, next, tileBytes);
    bytes_ = next;
  }

 private:
  jint bytes_{};
};
class SkiaRaster : public jni::JavaClass<SkiaRaster> {
 public:
  static constexpr auto kJavaDescriptor = "Lcom/facebook/react/fabric/SkiaRaster;";
  static void attach(jni::alias_ref<SkiaRaster> self, jint id)
  {
    auto host = std::make_shared<jni::global_ref<SkiaRaster>>(jni::make_global(self));
    skia::attach(
        id,
        [host, id] {
          static auto invalidate = javaClassStatic()->getMethod<void(jint)>("invalidate");
          invalidate(*host, id);
        },
        [host, id](const ShadowView &view, uint64_t request) -> skia::CancelImage {
          const auto &props = static_cast<const ImageProps &>(*view.props);
          auto sources = folly::dynamic::array();
          for (const auto &source : props.sources)
            sources.push_back(source.toDynamic());
          static auto load =
              javaClassStatic()
                  ->getMethod<RasterCancellation(jint, jint, jlong, ReadableNativeArray::jhybridobject, jint, jint)>(
                      "load");
          const auto &metrics = view.layoutMetrics;
          auto local = load(
              *host,
              id,
              view.tag,
              static_cast<jlong>(request),
              ReadableNativeArray::newObjectCxxArgs(std::move(sources)).get(),
              static_cast<jint>(std::round(metrics.frame.size.width * metrics.pointScaleFactor)),
              static_cast<jint>(std::round(metrics.frame.size.height * metrics.pointScaleFactor)));
          auto cancel = std::make_shared<jni::global_ref<RasterCancellation>>(jni::make_global(local));
          return [cancel] {
            static auto run = RasterCancellation::javaClassStatic()->getMethod<void()>("run");
            run(*cancel);
          };
        });
  }
  static jni::local_ref<SkiaDecodedBitmap::jhybridobject> createDecodedBitmap(jni::alias_ref<jclass>)
  {
    return SkiaDecodedBitmap::newObjectCxxArgs();
  }
  static jni::local_ref<SkiaTileReservation::jhybridobject> createTileReservation(jni::alias_ref<jclass>)
  {
    return SkiaTileReservation::newObjectCxxArgs();
  }
  static jboolean tryReserveGpuTileBytes(jni::alias_ref<jclass>, jint bytes)
  {
    return bytes > 0 && skia::tryReserveRasterBytes(bytes);
  }
  static void releaseGpuTileBytes(jni::alias_ref<jclass>, jint bytes)
  {
    skia::releaseRasterBytes(bytes);
  }
  static void trimRasterCaches(jni::alias_ref<jclass>, jint surface)
  {
    skia::trimRasterCaches(surface);
  }
  static void changeStagedTileBytes(jni::alias_ref<jclass>, jlong delta)
  {
    skia::changeStagedTileBytes(delta);
  }
  static void stageReservedGpuTile(jni::alias_ref<jclass>, jint bytes) {
    skia::stageReservedGpuTile(bytes);
  }

  static jint stagedTileCacheLimit(
      jni::alias_ref<jclass>, jni::alias_ref<SkiaTileReservation::jhybridobject> reservation, jint bytes) {
    return reservation->cthis()->limitForStagedTile(bytes);
  }

  static void restageCachedTile(
      jni::alias_ref<jclass>, jni::alias_ref<SkiaTileReservation::jhybridobject> reservation, jint bytes) {
    reservation->cthis()->restageCachedTile(bytes);
  }

  static void finishTileAdmission(
      jni::alias_ref<jclass>, jni::alias_ref<SkiaTileReservation::jhybridobject> reservation,
      jint next, jint tileBytes) {
    reservation->cthis()->finishAdmission(next, tileBytes);
  }
  static jboolean reuse(
      jni::alias_ref<jclass>,
      jint id,
      jint tag,
      jlong request,
      jni::alias_ref<jni::JString> uri,
      jni::alias_ref<SkiaDecodedBitmap::jhybridobject> entry)
  {
    return skia::tryReuseImage(id, tag, request, entry ? entry->cthis()->pixels.lock() : nullptr, uri->toStdString());
  }
  static void changeImageConversionBytes(jni::alias_ref<jclass>, jlong delta)
  {
    if (delta > 0)
      skia::retainCPURasterBytes(delta, skia::CPURasterUse::ImageConversion);
    else
      skia::releaseCPURasterBytes(-delta, skia::CPURasterUse::ImageConversion);
  }
  static void complete(
      jni::alias_ref<jclass>,
      jint id,
      jint tag,
      jlong request,
      jni::alias_ref<jni::JString> uri,
      jni::alias_ref<jobject> bitmap,
      jni::alias_ref<SkiaDecodedBitmap::jhybridobject> entry)
  {
    auto env = jni::Environment::current();
    AndroidBitmapInfo info{};
    void *pixels = nullptr;
    if (bitmap && AndroidBitmap_getInfo(env, bitmap.get(), &info) == ANDROID_BITMAP_RESULT_SUCCESS &&
        (info.format == ANDROID_BITMAP_FORMAT_RGBA_8888 || info.format == ANDROID_BITMAP_FORMAT_RGB_565) &&
        AndroidBitmap_lockPixels(env, bitmap.get(), &pixels) == ANDROID_BITMAP_RESULT_SUCCESS) {
      auto unlock = folly::makeGuard([&] { AndroidBitmap_unlockPixels(env, bitmap.get()); });
      auto format = info.format == ANDROID_BITMAP_FORMAT_RGB_565 ? skia::ImagePixelFormat::RGB565
                                                                 : skia::ImagePixelFormat::PremultipliedRGBA;
      entry->cthis()->pixels =
          skia::completeImage(id, tag, request, pixels, info.width, info.height, info.stride, uri->toStdString(), format);
    } else {
      if (entry)
        entry->cthis()->pixels.reset();
      skia::completeImage(id, tag, request, nullptr, 0, 0, 0);
    }
  }
  static jlong createGpu(jni::alias_ref<jclass>)
  {
    return reinterpret_cast<jlong>(skia::createGpuRaster());
  }
  static jboolean ensureGpuContext(jni::alias_ref<jclass>, jlong raster)
  {
    return skia::ensureGpuContext(reinterpret_cast<skia::GpuRaster *>(raster));
  }
  static void trimGpuRasterCache(jni::alias_ref<jclass>)
  {
    skia::trimGpuRasterCache();
  }
  static void releaseGpu(jni::alias_ref<jclass>, jlong raster)
  {
    skia::releaseGpuRaster(reinterpret_cast<skia::GpuRaster *>(raster));
  }
  static jboolean gpuNode(
      jni::alias_ref<jclass>,
      jlong raster,
      jni::alias_ref<jobject> buffer,
      jint surface,
      jint tag,
      jint revision,
      jint w,
      jint h,
      jfloat scale,
      jint left,
      jint top)
  {
    return skia::drawHardwareBuffer(
        reinterpret_cast<skia::GpuRaster *>(raster),
        jni::Environment::current(),
        buffer.get(),
        surface,
        tag,
        revision,
        w,
        h,
        scale,
        left,
        top);
  }
  static jboolean rasterNode(
      jni::alias_ref<jclass>,
      jint id,
      jint tag,
      jint revision,
      jni::alias_ref<jobject> bitmap,
      jfloat scale,
      jint left,
      jint top)
  {
    auto env = jni::Environment::current();
    AndroidBitmapInfo info{};
    void *pixels = nullptr;
    if (AndroidBitmap_getInfo(env, bitmap.get(), &info) != ANDROID_BITMAP_RESULT_SUCCESS ||
        info.format != ANDROID_BITMAP_FORMAT_RGBA_8888 ||
        AndroidBitmap_lockPixels(env, bitmap.get(), &pixels) != ANDROID_BITMAP_RESULT_SUCCESS)
      return false;
    bool moving = skia::rasterNode(id, tag, revision, pixels, info.width, info.height, info.stride, scale, left, top);
    AndroidBitmap_unlockPixels(env, bitmap.get());
    return moving;
  }
  static jboolean gpuFrame(
      jni::alias_ref<jclass>,
      jlong raster,
      jni::alias_ref<jobject> buffer,
      jint surface,
      jint tag,
      jint revision,
      jint w,
      jint h,
      jfloat scale,
      jint left,
      jint top,
      jni::alias_ref<SkiaRenderFrame::jhybridobject> frame)
  {
    if (!frame)
      return false;
    return skia::drawHardwareBuffer(
        reinterpret_cast<skia::GpuRaster *>(raster),
        jni::Environment::current(),
        buffer.get(),
        surface,
        tag,
        revision,
        w,
        h,
        scale,
        left,
        top,
        frame->cthis()->handle);
  }

#ifdef REACT_NATIVE_SKIA_GPU
  static AHardwareBuffer* hardwareBuffer(jobject buffer) {
    using FromJava = AHardwareBuffer* (*)(JNIEnv*, jobject);
    static const auto fromJava = reinterpret_cast<FromJava>(
        dlsym(RTLD_DEFAULT, "AHardwareBuffer_fromHardwareBuffer"));
    return buffer && fromJava
        ? fromJava(jni::Environment::current(), buffer)
        : nullptr;
  }
#endif

  static jlong openCpuTileWatch(jni::alias_ref<jclass>)
  {
#ifdef REACT_NATIVE_SKIA_GPU
    return skia::openBitmapWatch();
#else
    return 0;
#endif
  }

  static jint enrollCpuTileWatches(
      jni::alias_ref<jclass>,
      jni::alias_ref<jni::JArrayClass<jobject>> bitmaps,
      jni::alias_ref<jlongArray> tokens,
      jint count)
  {
#ifdef REACT_NATIVE_SKIA_GPU
    constexpr size_t limit = skia::maxBitmapWatchBatch;
    if (count <= 0 || count > limit || !tokens || !bitmaps || count > bitmaps->size() || count > tokens->size())
      return 0;
    auto *env = jni::Environment::current();
    std::array<jlong, limit> ids;
    env->GetLongArrayRegion(tokens.get(), 0, count, ids.data());
    std::array<skia::BitmapWatchTarget, limit> targets{};
    std::array<jni::local_ref<jobject>, limit> refs;
    auto unlock = folly::makeGuard([&] {
      for (int i = 0; i < count; ++i) {
        if (targets[i].pixels)
          AndroidBitmap_unlockPixels(env, refs[i].get());
      }
    });
    for (int i = 0; i < count; ++i) {
      refs[i] = bitmaps->getElement(i);
      AndroidBitmapInfo info{};
      void *pixels = nullptr;
      if (refs[i] && AndroidBitmap_getInfo(env, refs[i].get(), &info) == ANDROID_BITMAP_RESULT_SUCCESS &&
          AndroidBitmap_lockPixels(env, refs[i].get(), &pixels) == ANDROID_BITMAP_RESULT_SUCCESS) {
        targets[i] = {static_cast<uint64_t>(ids[i]), pixels, static_cast<size_t>(info.stride) * info.height};
      }
    }
    return static_cast<jint>(skia::enrollBitmapWatches(targets.data(), count));
#else
    return 0;
#endif
  }

  static void discardCpuTileWatch(jni::alias_ref<jclass>, jlong token)
  {
#ifdef REACT_NATIVE_SKIA_GPU
    skia::discardBitmapWatch(token);
#endif
  }

  static jlong watchGpuTiles(
      jni::alias_ref<jclass>, jni::alias_ref<jni::JArrayClass<jobject>> buffers) {
#ifdef REACT_NATIVE_SKIA_GPU
    std::array<AHardwareBuffer*, 16> native{};
    if (buffers && buffers->size() <= native.size()) {
      for (size_t i = 0; i < buffers->size(); ++i) {
        native[i] = hardwareBuffer(buffers->getElement(i).get());
        if (!native[i]) return 0;
      }
      return skia::prepareHardwareBufferWatches(native.data(), buffers->size());
    }
#endif
    return 0;
  }

  static void setGpuTileCacheOwner(
      jni::alias_ref<jclass>, jlong token,
      jni::alias_ref<SkiaTileReservation::jhybridobject> owner, jint surface, jint bytes) {
#ifdef REACT_NATIVE_SKIA_GPU
    skia::setHardwareBufferCacheOwner(token, owner ? owner->cthis() : nullptr, surface, bytes);
#endif
  }

  static void retireGpuTile(jni::alias_ref<jclass>, jlong token, jint surface, jint bytes) {
#ifdef REACT_NATIVE_SKIA_GPU
    skia::retireStagedHardwareTile(token, surface, bytes);
#endif
  }

  static jlong cpuTileRetryRoom(
      jni::alias_ref<jclass>, jint surface, jlong room, jint prepared, jint needed, jboolean collect) {
#ifdef REACT_NATIVE_SKIA_GPU
    auto available = [&]() -> jlong {
      auto held = static_cast<jlong>(skia::surfaceInFlightHardwareBufferBytes(surface));
      auto usage = skia::rasterWorkingSet();
      usage.platformReservationBytes -= std::min<uint64_t>(usage.platformReservationBytes, prepared);
      return std::min<jlong>(room - held, usage.availableBytes());
    };
    auto remaining = available();
    if (collect && remaining < needed && skia::inFlightHardwareBufferBytes()) {
      skia::collectHardwareBufferWatches();
      remaining = available();
    }
    return std::max<jlong>(0, remaining);
#else
    return 0;
#endif
  }

  static jlong inFlightTileBytes(jni::alias_ref<jclass>, jint surface, jlong room, jint needed) {
#ifdef REACT_NATIVE_SKIA_GPU
    auto held = skia::surfaceInFlightHardwareBufferBytes(surface);
    if (held && static_cast<jlong>(held) > room - needed) {
      skia::collectHardwareBufferWatches();
      held = skia::surfaceInFlightHardwareBufferBytes(surface);
    }
    return held;
#else
    return 0;
#endif
  }

  static jboolean gpuFrames(
      jni::alias_ref<jclass>,
      jlong raster,
      jint surface,
      jint host,
      jfloat scale,
      jni::alias_ref<jni::JArrayClass<jobject>> buffers,
      jni::alias_ref<jni::JArrayInt> geometry,
      jni::alias_ref<SkiaRenderFrame::jhybridobject> frame) {
    if (!buffers || !geometry || !frame)
      return false;
    const auto count = buffers->size();
    if (!count || geometry->size() / 6 != count || geometry->size() % 6 != 0)
      return false;
    std::vector<jni::local_ref<jobject>> owners;
    std::vector<skia::GpuTile> tiles;
    owners.reserve(count);
    tiles.reserve(count);
    for (size_t i = 0; i < count; ++i) {
      jint values[6];
      geometry->getRegion(i * 6, 6, values);
      owners.push_back(buffers->getElement(i));
      tiles.push_back(
          {owners.back().get(),
           values[0],
           values[1],
           values[2],
           values[3],
           values[4],
           values[5]});
    }
    return skia::drawHardwareBuffers(
        reinterpret_cast<skia::GpuRaster*>(raster),
        jni::Environment::current(),
        surface,
        host,
        scale,
        frame->cthis()->handle,
        tiles);
  }

  static jboolean prepareFrameImages(
      jni::alias_ref<jclass>, jint surface, jint tag, jint revision, jni::alias_ref<SkiaRenderFrame::jhybridobject> frame)
  {
    if (!frame)
      return false;
    return skia::prepareFrameImages(surface, tag, revision, frame->cthis()->handle,
        [](std::function<void()> prepare) {
          static auto schedule = javaClassStatic()->getStaticMethod<void(jni::JRunnable::javaobject)>(
              "scheduleImagePreparation");
          schedule(javaClassStatic(), jni::JNativeRunnable::newObjectCxxArgs(std::move(prepare)).get());
        });
  }

  static jboolean rasterHardwareFrame(
      jni::alias_ref<jclass>,
      jint id,
      jint tag,
      jint revision,
      jni::alias_ref<jobject> buffer,
      jfloat scale,
      jint left,
      jint top,
      jni::alias_ref<SkiaRenderFrame::jhybridobject> frame) {
#ifdef REACT_NATIVE_SKIA_GPU
    using Describe = void (*)(const AHardwareBuffer*, AHardwareBuffer_Desc*);
    using Lock = int (*)(AHardwareBuffer*, uint64_t, int32_t, const ARect*, void**);
    using Unlock = int (*)(AHardwareBuffer*, int32_t*);
    static const auto describe = reinterpret_cast<Describe>(
        dlsym(RTLD_DEFAULT, "AHardwareBuffer_describe"));
    static const auto lock = reinterpret_cast<Lock>(
        dlsym(RTLD_DEFAULT, "AHardwareBuffer_lock"));
    static const auto unlock = reinterpret_cast<Unlock>(
        dlsym(RTLD_DEFAULT, "AHardwareBuffer_unlock"));
    auto* target = hardwareBuffer(buffer.get());
    if (!frame || !target || !describe || !lock || !unlock) return false;

    AHardwareBuffer_Desc info{};
    describe(target, &info);
    if (info.format != AHARDWAREBUFFER_FORMAT_R8G8B8A8_UNORM ||
        info.layers != 1 || !info.width || !info.height ||
        info.width > INT32_MAX || info.height > INT32_MAX ||
        info.stride < info.width || info.stride > INT32_MAX / 4) {
      return false;
    }
    void* pixels = nullptr;
    if (lock(target, AHARDWAREBUFFER_USAGE_CPU_WRITE_OFTEN, -1, nullptr, &pixels)) {
      return false;
    }
    bool synced = false;
    bool painted;
    {
      // A null fence makes unlock wait for writes before the bitmap can be published.
      auto release = folly::makeGuard([&] { synced = unlock(target, nullptr) == 0; });
      painted = skia::rasterNode(
          id, tag, revision, pixels, info.width, info.height,
          info.stride * 4, scale, left, top, frame->cthis()->handle);
    }
    return painted && synced;
#else
    return false;
#endif
  }

  static jboolean rasterFrame(
      jni::alias_ref<jclass>,
      jint id,
      jint tag,
      jint revision,
      jni::alias_ref<jobject> bitmap,
      jfloat scale,
      jint left,
      jint top,
      jni::alias_ref<SkiaRenderFrame::jhybridobject> frame)
  {
    if (!frame || !bitmap)
      return false;
    auto env = jni::Environment::current();
    AndroidBitmapInfo info{};
    void *pixels = nullptr;
    if (AndroidBitmap_getInfo(env, bitmap.get(), &info) != ANDROID_BITMAP_RESULT_SUCCESS ||
        info.format != ANDROID_BITMAP_FORMAT_RGBA_8888 ||
        AndroidBitmap_lockPixels(env, bitmap.get(), &pixels) != ANDROID_BITMAP_RESULT_SUCCESS)
      return false;
    const bool painted = skia::rasterNode(
        id, tag, revision, pixels, info.width, info.height, info.stride, scale, left, top, frame->cthis()->handle);
    AndroidBitmap_unlockPixels(env, bitmap.get());
    return painted;
  }

  static void acknowledgeNativeMount(jni::alias_ref<jclass>, jint surface, jlong ticket)
  {
    skia::acknowledgeNativeMount(surface, ticket);
  }

  static jint
  frameStatus(jni::alias_ref<jclass>, jint id, jint host, jni::alias_ref<SkiaRenderFrame::jhybridobject> frame)
  {
    return static_cast<jint>(skia::frameStatus(id, host, frame ? frame->cthis()->handle : nullptr));
  }

  static jboolean sameFrameScene(
      jni::alias_ref<jclass>,
      jni::alias_ref<SkiaRenderFrame::jhybridobject> first,
      jni::alias_ref<SkiaRenderFrame::jhybridobject> second)
  {
    return skia::sameFrameScene(first ? first->cthis()->handle : nullptr, second ? second->cthis()->handle : nullptr);
  }

  static jni::local_ref<jni::JArrayInt> gesturePath(
      jni::alias_ref<jclass>,
      jint id,
      jint host,
      jfloat x,
      jfloat y,
      jfloat density,
      jni::alias_ref<SkiaHitFrame::jhybridobject> selected)
  {
    auto path = skia::gesturePath(id, host, {x, y}, density, selected ? selected->cthis()->handle : nullptr);
    auto array = jni::JArrayInt::newArray(path.size());
    if (!path.empty())
      array->setRegion(0, path.size(), path.data());
    return array;
  }

  static jni::local_ref<jni::JArrayInt> embeddedTouchTarget(
      jni::alias_ref<jclass>,
      jint id,
      jint host,
      jfloat x,
      jfloat y,
      jfloat density,
      jni::alias_ref<SkiaHitFrame::jhybridobject> selected)
  {
    auto path = skia::embeddedTouchTarget(id, host, {x, y}, density, selected ? selected->cthis()->handle : nullptr);
    auto array = jni::JArrayInt::newArray(path.size());
    if (!path.empty())
      array->setRegion(0, path.size(), path.data());
    return array;
  }

  static jboolean sameTouchTarget(
      jni::alias_ref<jclass>,
      jint id,
      jint host,
      jfloat x,
      jfloat y,
      jfloat density,
      jni::alias_ref<SkiaHitFrame::jhybridobject> first,
      jni::alias_ref<SkiaHitFrame::jhybridobject> second)
  {
    return skia::sameTouchTarget(id, host, {x, y}, density, first->cthis()->handle, second->cthis()->handle);
  }

  static jint touch(
      jni::alias_ref<jclass>,
      jint id,
      jint host,
      jint phase,
      jfloat x,
      jfloat y,
      jfloat screenX,
      jfloat screenY,
      jdouble time,
      jni::alias_ref<SkiaHitFrame::jhybridobject> selected)
  {
    return static_cast<jint>(skia::touch(
        id,
        host,
        static_cast<skia::TouchPhase>(phase),
        {x, y},
        {screenX, screenY},
        time,
        true,
        selected ? selected->cthis()->handle : nullptr));
  }
  static jni::local_ref<jni::JArrayInt> geometry(jni::alias_ref<jclass>, jint id, jfloat density)
  {
    auto geometry = skia::platformGeometry(id, density);
    auto result = jni::JArrayInt::newArray(geometry.size());
    if (!geometry.empty())
      result->setRegion(0, geometry.size(), geometry.data());
    return result;
  }

  static jni::local_ref<jni::JArrayInt> frame(
      jni::alias_ref<jclass>,
      jint id,
      jint host,
      jfloat density,
      jni::alias_ref<jni::JArrayClass<SkiaHitFrame::jhybridobject>> recorded)
  {
    skia::HitFrameHandle hitFrame;
    std::vector<int32_t> geometry;
    auto entries = skia::frame(id, host, density, geometry, hitFrame);
    auto previous = recorded->getElement(0);
    if (!hitFrame) {
      recorded->setElement(0, nullptr);
    } else if (!previous || previous->cthis()->handle != hitFrame) {
      recorded->setElement(0, SkiaHitFrame::newObjectCxxArgs(std::move(hitFrame)).get());
    }
    if (entries.empty())
      return jni::JArrayInt::newArray(0);
    // Keep the draw indices relative to index zero. The last word marks the
    // boundary between draw commands and embedded-view geometry.
    const jint drawEnd = static_cast<jint>(entries.size());
    const jint end = drawEnd + static_cast<jint>(geometry.size());
    auto array = jni::JArrayInt::newArray(end + 1);
    array->setRegion(0, drawEnd, entries.data());
    if (!geometry.empty())
      array->setRegion(drawEnd, geometry.size(), geometry.data());
    array->setRegion(end, 1, &drawEnd);
    return array;
  }

  static jni::local_ref<jni::JArrayInt> captureFrame(
      jni::alias_ref<jclass>,
      jint id,
      jint host,
      jfloat density,
      jni::alias_ref<jni::JArrayClass<SkiaHitFrame::jhybridobject>> hit,
      jni::alias_ref<jni::JArrayClass<SkiaRenderFrame::jhybridobject>> render)
  {
    skia::HitFrameHandle hitFrame;
    skia::FrameHandle renderFrame;
    std::vector<int32_t> geometry;
    auto entries = skia::frame(id, host, density, geometry, hitFrame, renderFrame);
    auto previous = hit->getElement(0);
    if (!hitFrame)
      hit->setElement(0, nullptr);
    else if (!previous || previous->cthis()->handle != hitFrame)
      hit->setElement(0, SkiaHitFrame::newObjectCxxArgs(std::move(hitFrame)).get());
    // Render identity is never inferred from the reusable hit wrapper.
    auto previousRender = render->getElement(0);
    if (!renderFrame)
      render->setElement(0, nullptr);
    else if (!previousRender || previousRender->cthis()->handle != renderFrame)
      render->setElement(0, SkiaRenderFrame::newObjectCxxArgs(std::move(renderFrame)).get());
    if (entries.empty())
      return jni::JArrayInt::newArray(0);
    const jint drawEnd = static_cast<jint>(entries.size());
    const jint end = drawEnd + static_cast<jint>(geometry.size());
    auto array = jni::JArrayInt::newArray(end + 1);
    array->setRegion(0, drawEnd, entries.data());
    if (!geometry.empty())
      array->setRegion(drawEnd, geometry.size(), geometry.data());
    array->setRegion(end, 1, &drawEnd);
    return array;
  }

  static jboolean isCurrentRasterRevision(jni::alias_ref<jclass>, jint surface, jint tag, jint revision)
  {
    return skia::isCurrentRasterRevision(surface, tag, revision);
  }

  static jboolean hasVirtualNode(jni::alias_ref<jclass>, jint surface, jint tag)
  {
    return skia::virtualProps(surface, tag) != nullptr;
  }

  static jboolean
  animated(jni::alias_ref<jclass>, jint surface, jint tag, jfloat alpha, jni::alias_ref<jni::JArrayFloat> transform)
  {
    float matrix[16];
    if (transform)
      transform->getRegion(0, 16, matrix);
    return skia::updateAnimated(surface, tag, alpha, transform ? matrix : nullptr);
  }

  static jboolean portal(jni::alias_ref<jclass>, jint id, jint tag, jboolean redirected)
  {
    return skia::setPortal(id, tag, redirected);
  }

  static void semantics(jni::alias_ref<jclass>, jint surface, jint host, jni::alias_ref<SemanticsCollector> collector)
  {
    static auto add = SemanticsCollector::javaClassStatic()
                          ->getMethod<void(
                              jint,
                              jfloat,
                              jfloat,
                              jfloat,
                              jfloat,
                              jni::alias_ref<jni::JString>,
                              jni::alias_ref<jni::JString>,
                              jint, jint, jfloat, jfloat, jfloat, jfloat)>("add");
    for (const auto &n : skia::semantics(surface, host, true)) {
      auto origin = n.bounds.origin;
      add(collector,
          n.tag,
          origin.x,
          origin.y,
          origin.x + n.bounds.size.width,
          origin.y + n.bounds.size.height,
          jni::make_jstring(n.label),
          jni::make_jstring(n.role),
          n.flags,
          n.nativeParent,
          n.parentBounds.origin.x,
          n.parentBounds.origin.y,
          n.parentBounds.getMaxX(),
          n.parentBounds.getMaxY());
    }
  }
  static jboolean semanticAction(jni::alias_ref<jclass>, jint surface, jint tag, jint action)
  {
    return skia::performSemanticAction(surface, tag, action);
  }

  static jboolean isAvailable(jni::alias_ref<jclass>)
  {
    return skia::available();
  }

  static void registerNatives()
  {
    javaClassStatic()->registerNatives({
        makeNativeMethod("createGpu", SkiaRaster::createGpu),
        makeNativeMethod("ensureGpuContext", SkiaRaster::ensureGpuContext),
        makeNativeMethod("trimGpuRasterCache", SkiaRaster::trimGpuRasterCache),
        makeNativeMethod("releaseGpu", SkiaRaster::releaseGpu),
        makeNativeMethod("gpuNode", SkiaRaster::gpuNode),
        makeNativeMethod("prepareFrameImages", SkiaRaster::prepareFrameImages),
        makeNativeMethod("openCpuTileWatch", SkiaRaster::openCpuTileWatch),
        makeNativeMethod("enrollCpuTileWatches", SkiaRaster::enrollCpuTileWatches),
        makeNativeMethod("discardCpuTileWatch", SkiaRaster::discardCpuTileWatch),
        makeNativeMethod("watchGpuTiles", SkiaRaster::watchGpuTiles),
        makeNativeMethod("setGpuTileCacheOwner", SkiaRaster::setGpuTileCacheOwner),
        makeNativeMethod("retireGpuTile", SkiaRaster::retireGpuTile),
        makeNativeMethod("cpuTileRetryRoom", SkiaRaster::cpuTileRetryRoom),
        makeNativeMethod("inFlightTileBytes", SkiaRaster::inFlightTileBytes),
        makeNativeMethod("gpuFrames", SkiaRaster::gpuFrames),
        makeNativeMethod("gpuFrame", SkiaRaster::gpuFrame),
        makeNativeMethod("captureFrame", SkiaRaster::captureFrame),
        makeNativeMethod("acknowledgeNativeMount", SkiaRaster::acknowledgeNativeMount),
        makeNativeMethod("frameStatus", SkiaRaster::frameStatus),
        makeNativeMethod("sameFrameScene", SkiaRaster::sameFrameScene),
        makeNativeMethod("rasterHardwareFrame", SkiaRaster::rasterHardwareFrame),
        makeNativeMethod(
            "rasterFrame",
            "(IIILandroid/graphics/Bitmap;FIILcom/facebook/react/fabric/SkiaRaster$RenderFrame;)Z",
            SkiaRaster::rasterFrame),
        makeNativeMethod("isAvailable", SkiaRaster::isAvailable),
        makeNativeMethod("semantics", SkiaRaster::semantics),
        makeNativeMethod("semanticAction", SkiaRaster::semanticAction),
        makeNativeMethod("attach", SkiaRaster::attach),
        makeNativeMethod("createTileReservation", SkiaRaster::createTileReservation),
        makeNativeMethod("tryReserveGpuTileBytes", SkiaRaster::tryReserveGpuTileBytes),
        makeNativeMethod("releaseGpuTileBytes", SkiaRaster::releaseGpuTileBytes),
        makeNativeMethod("trimRasterCaches", SkiaRaster::trimRasterCaches),
        makeNativeMethod("changeStagedTileBytes", SkiaRaster::changeStagedTileBytes),
        makeNativeMethod("stageReservedGpuTile", SkiaRaster::stageReservedGpuTile),
        makeNativeMethod("stagedTileCacheLimit", SkiaRaster::stagedTileCacheLimit),
        makeNativeMethod("restageCachedTile", SkiaRaster::restageCachedTile),
        makeNativeMethod("finishTileAdmission", SkiaRaster::finishTileAdmission),
        makeNativeMethod("changeImageConversionBytes", SkiaRaster::changeImageConversionBytes),
        makeNativeMethod("createDecodedBitmap", SkiaRaster::createDecodedBitmap),
        makeNativeMethod("reuse", SkiaRaster::reuse),
        makeNativeMethod(
            "complete",
            "(IIJLjava/lang/String;Landroid/graphics/Bitmap;Lcom/facebook/react/fabric/SkiaRaster$DecodedBitmap;)V",
            SkiaRaster::complete),
        makeNativeMethod("rasterNode", "(IIILandroid/graphics/Bitmap;FII)Z", SkiaRaster::rasterNode),
        makeNativeMethod("portal", SkiaRaster::portal),
        makeNativeMethod("frame", SkiaRaster::frame),
        makeNativeMethod("isCurrentRasterRevision", SkiaRaster::isCurrentRasterRevision),
        makeNativeMethod("hasVirtualNode", SkiaRaster::hasVirtualNode),
        makeNativeMethod("animated", SkiaRaster::animated),
        makeNativeMethod("geometry", SkiaRaster::geometry),
        makeNativeMethod("embeddedTouchTarget", SkiaRaster::embeddedTouchTarget),
        makeNativeMethod("gesturePath", SkiaRaster::gesturePath),
        makeNativeMethod("sameTouchTarget", SkiaRaster::sameTouchTarget),
        makeNativeMethod("touchInFrame", SkiaRaster::touch),
    });
  }
};
} // namespace facebook::react
