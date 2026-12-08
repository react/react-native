/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "SkiaGpuRaster.h"

#ifdef REACT_NATIVE_SKIA_GPU
#include <EGL/egl.h>
#include <GLES3/gl3.h>

// Extension declarations depend on the core GL types.
#include <EGL/eglext.h>
#include <GLES2/gl2ext.h>
#include <android/hardware_buffer_jni.h>
#include <cxxreact/TraceSection.h>
#include <dlfcn.h>

#include <algorithm>
#include <chrono>
#include <memory>

#include <react/renderer/components/text/SkiaRasterCharge.h>
#include <react/renderer/components/text/SkiaSurface.h>
// The prebuilt Skia library uses its release ABI in every app configuration.
#define SK_RELEASE 1
#include "include/core/SkCanvas.h"
#include "include/core/SkColorSpace.h"
#include "include/gpu/ganesh/GrBackendSurface.h"
#include "include/gpu/ganesh/GrDirectContext.h"
#include "include/gpu/ganesh/SkSurfaceGanesh.h"
#include "include/gpu/ganesh/gl/GrGLBackendSurface.h"
#include "include/gpu/ganesh/gl/GrGLDirectContext.h"
#include "include/gpu/ganesh/gl/GrGLTypes.h"
#endif

namespace facebook::react::skia {
#ifdef REACT_NATIVE_SKIA_GPU
namespace {
// A custom native component may have its own EGL context on the UI thread.
struct RestoreCurrent {
  EGLDisplay working;
  EGLDisplay previous = eglGetCurrentDisplay();
  EGLContext context = eglGetCurrentContext();
  EGLSurface read = eglGetCurrentSurface(EGL_READ);
  EGLSurface draw = eglGetCurrentSurface(EGL_DRAW);
  EGLenum api = eglQueryAPI();

  ~RestoreCurrent() {
    eglBindAPI(api);
    eglMakeCurrent(
        previous == EGL_NO_DISPLAY ? working : previous, draw, read, context);
  }
};
} // namespace

struct GpuContext {
  EGLDisplay display = EGL_NO_DISPLAY;
  EGLContext context = EGL_NO_CONTEXT;
  EGLSurface pbuffer = EGL_NO_SURFACE;
  sk_sp<GrDirectContext> skia;
  size_t cacheBytes = 0;
  bool lost = false;
  std::chrono::steady_clock::time_point nextRebuild{};
  std::chrono::seconds rebuildDelay{1};
  using FromJava = AHardwareBuffer* (*)(JNIEnv*, jobject);
  FromJava fromJava = reinterpret_cast<FromJava>(
      dlsym(RTLD_DEFAULT, "AHardwareBuffer_fromHardwareBuffer"));
  PFNEGLGETNATIVECLIENTBUFFERANDROIDPROC clientBuffer =
      reinterpret_cast<PFNEGLGETNATIVECLIENTBUFFERANDROIDPROC>(
          eglGetProcAddress("eglGetNativeClientBufferANDROID"));
  PFNEGLCREATEIMAGEKHRPROC createImage =
      reinterpret_cast<PFNEGLCREATEIMAGEKHRPROC>(
          eglGetProcAddress("eglCreateImageKHR"));
  PFNEGLDESTROYIMAGEKHRPROC destroyImage =
      reinterpret_cast<PFNEGLDESTROYIMAGEKHRPROC>(
          eglGetProcAddress("eglDestroyImageKHR"));
  PFNGLEGLIMAGETARGETTEXTURE2DOESPROC bindImage =
      reinterpret_cast<PFNGLEGLIMAGETARGETTEXTURE2DOESPROC>(
          eglGetProcAddress("glEGLImageTargetTexture2DOES"));

  void updateCacheBytes() {
    size_t bytes = 0;
    skia->getResourceCacheUsage(nullptr, &bytes);
    detail::updateGaneshCacheBytes(cacheBytes, bytes);
    cacheBytes = bytes;
  }

  bool makeCurrent() const {
    return eglBindAPI(EGL_OPENGL_ES_API) &&
        eglMakeCurrent(display, pbuffer, pbuffer, context);
  }

  bool bindForRaster() {
    if (makeCurrent())
      return true;
    const EGLint error = eglGetError();
    lost = error == EGL_CONTEXT_LOST || error == EGL_BAD_CONTEXT ||
        error == EGL_BAD_SURFACE;
    return false;
  }

  ~GpuContext() {
    if (display == EGL_NO_DISPLAY)
      return;
    {
      RestoreCurrent restore{display};
      if (skia && (lost || !makeCurrent()))
        skia->abandonContext();
      skia.reset();
      detail::updateGaneshCacheBytes(cacheBytes, 0);
    }
    if (pbuffer != EGL_NO_SURFACE)
      eglDestroySurface(display, pbuffer);
    if (context != EGL_NO_CONTEXT)
      eglDestroyContext(display, context);
    eglTerminate(display);
  }
};

struct GpuRaster {
  std::shared_ptr<GpuContext> context;
};

static std::shared_ptr<GpuContext> createContext() {
  auto r = std::make_shared<GpuContext>();
  if (!r->fromJava || !r->clientBuffer || !r->createImage || !r->destroyImage ||
      !r->bindImage)
    return nullptr;
  auto display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
  if (display == EGL_NO_DISPLAY || !eglInitialize(display, nullptr, nullptr))
    return nullptr;
  r->display = display;
  RestoreCurrent restore{display};
  EGLConfig config;
  EGLint count = 0;
  const EGLint format[] = {
      EGL_SURFACE_TYPE,
      EGL_PBUFFER_BIT,
      EGL_RENDERABLE_TYPE,
      EGL_OPENGL_ES3_BIT_KHR,
      EGL_NONE};
  if (!eglChooseConfig(display, format, &config, 1, &count) || count == 0 ||
      !eglBindAPI(EGL_OPENGL_ES_API))
    return nullptr;
  const EGLint version[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
  const EGLint size[] = {EGL_WIDTH, 1, EGL_HEIGHT, 1, EGL_NONE};
  r->context = eglCreateContext(display, config, EGL_NO_CONTEXT, version);
  r->pbuffer = eglCreatePbufferSurface(display, config, size);
  if (r->context == EGL_NO_CONTEXT || r->pbuffer == EGL_NO_SURFACE ||
      !r->makeCurrent())
    return nullptr;
  r->skia = GrDirectContexts::MakeGL();
  if (!r->skia)
    return nullptr;
  r->updateCacheBytes();
  return r;
}

static thread_local std::weak_ptr<GpuContext> sharedContext;

static std::shared_ptr<GpuContext> acquireContext(
    const std::shared_ptr<GpuContext>& previous = {}) {
  // All surfaces painted by the same UI thread can use one Ganesh resource
  // cache. The last surface releases the context, even if the thread lives on.
  auto context = sharedContext.lock();
  if (context && !context->lost)
    return context;
  // A replacement can lose its last owner before another surface adopts it.
  // Share the surviving owner's retry deadline with newly mounted surfaces.
  if (!context && previous) {
    sharedContext = previous;
    context = previous;
  }
  if (context && std::chrono::steady_clock::now() < context->nextRebuild)
    return nullptr;
  auto replacement = createContext();
  if (replacement) {
    sharedContext = replacement;
    if (context)
      context->rebuildDelay = std::chrono::seconds{1};
  } else if (context) {
    context->nextRebuild =
        std::chrono::steady_clock::now() + context->rebuildDelay;
    context->rebuildDelay =
        std::min(context->rebuildDelay * 2, std::chrono::seconds{60});
  }
  return replacement;
}

void trimGpuRasterCache() {
  auto context = sharedContext.lock();
  if (!context || context->lost)
    return;
  RestoreCurrent restore{context->display};
  if (context->bindForRaster() && !context->skia->abandoned()) {
    context->skia->checkAsyncWorkCompletion();
    context->skia->freeGpuResources();
    context->updateCacheBytes();
  }
}

GpuRaster* createGpuRaster() {
  auto context = acquireContext();
  return context ? new GpuRaster{std::move(context)} : nullptr;
}

bool ensureGpuContext(GpuRaster* raster) {
  if (!raster)
    return false;
  if (!raster->context->lost)
    return true;
  auto replacement = acquireContext(raster->context);
  if (!replacement)
    return false;
  raster->context = std::move(replacement);
  return true;
}

void releaseGpuRaster(GpuRaster* raster) {
  delete raster;
}

namespace {
// The framebuffer belongs to the caller until Ganesh finishes submitting all
// commands recorded against it, including a clear followed by a failed draw.
struct BufferTarget {
  EGLImageKHR image = EGL_NO_IMAGE_KHR;
  GLuint texture = 0;
  GLuint framebuffer = 0;
  sk_sp<SkSurface> gpu;

  bool bind(GpuContext* r, JNIEnv* env, jobject buffer, int width, int height) {
    auto native = r->fromJava(env, buffer);
    if (!native)
      return false;
    auto client = r->clientBuffer(native);
    if (!client)
      return false;
    image = r->createImage(
        r->display, EGL_NO_CONTEXT, EGL_NATIVE_BUFFER_ANDROID, client, nullptr);
    if (image == EGL_NO_IMAGE_KHR)
      return false;
    glGenTextures(1, &texture);
    if (!texture) return false;
    glBindTexture(GL_TEXTURE_2D, texture);
    r->bindImage(GL_TEXTURE_2D, image);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glGenFramebuffers(1, &framebuffer);
    if (!framebuffer) return false;
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glFramebufferTexture2D(
        GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    r->skia->resetContext();
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
      return false;
    GrGLFramebufferInfo info{framebuffer, GL_RGBA8};
    auto target = GrBackendRenderTargets::MakeGL(width, height, 0, 0, info);
    gpu = SkSurfaces::WrapBackendRenderTarget(
        r->skia.get(),
        target,
        kTopLeft_GrSurfaceOrigin,
        kRGBA_8888_SkColorType,
        SkColorSpace::MakeSRGB(),
        nullptr);
    return gpu != nullptr;
  }

  void release(GpuContext* r) {
    gpu.reset();
    if (framebuffer)
      glDeleteFramebuffers(1, &framebuffer);
    if (texture)
      glDeleteTextures(1, &texture);
    if (image != EGL_NO_IMAGE_KHR)
      r->destroyImage(r->display, image);
  }
};

struct Submission {
  GpuContext* context;
  std::span<BufferTarget> targets;
  bool pending = false;

  bool finish() {
    if (!pending)
      return false;
    pending = false;
    TraceSection section("Fabric Skia flushAndSubmit sync CPU");
    return context->skia->flushAndSubmit(GrSyncCpu::kYes).fSuccess;
  }

  ~Submission() {
    if (pending)
      finish();
    for (auto& target : targets)
      target.release(context);
    if (context->skia->abandoned())
      context->lost = true;
    else
      context->skia->resetContext();
    context->updateCacheBytes();
  }
};

bool drawBuffers(
    GpuRaster* raster,
    JNIEnv* env,
    int surface,
    float scale,
    const FrameHandle* frame,
    std::span<const GpuTile> tiles,
    std::span<BufferTarget> targets) {
  if (!ensureGpuContext(raster) || (frame && !*frame) || tiles.empty())
    return false;
  auto* r = raster->context.get();
  RestoreCurrent restore{r->display};
  if (!r->bindForRaster())
    return false;
  Submission submission{r, targets};
  for (size_t i = 0; i < tiles.size(); ++i) {
    const auto& tile = tiles[i];
    if (!tile.buffer || tile.width <= 0 || tile.height <= 0 ||
        !validRasterOrigin(tile.left, tile.top) ||
        !targets[i].bind(r, env, tile.buffer, tile.width, tile.height))
      return false;
    auto& canvas = *targets[i].gpu->getCanvas();
    submission.pending = true;
    canvas.clear(SK_ColorTRANSPARENT);
    canvas.translate(-tile.left, -tile.top);
    canvas.scale(scale, scale);
    bool painted = frame
        ? drawNode(surface, tile.tag, tile.revision, canvas, *frame)
        : drawNode(surface, tile.tag, tile.revision, canvas);
    if (!painted)
      return false;
  }
  return submission.finish();
}
} // namespace

bool drawHardwareBuffers(
    GpuRaster* raster,
    JNIEnv* env,
    int surface,
    int host,
    float scale,
    const FrameHandle& frame,
    std::span<const GpuTile> tiles) {
  if (frameStatus(surface, host, frame) != FrameStatus::Current)
    return false;
  std::vector<BufferTarget> targets(tiles.size());
  return drawBuffers(raster, env, surface, scale, &frame, tiles, targets) &&
      frameStatus(surface, host, frame) == FrameStatus::Current;
}

bool drawHardwareBuffer(
    GpuRaster* raster,
    JNIEnv* env,
    jobject buffer,
    int surface,
    int tag,
    int revision,
    int width,
    int height,
    float scale,
    int left,
    int top) {
  GpuTile tile{buffer, tag, revision, width, height, left, top};
  BufferTarget target;
  return drawBuffers(
      raster, env, surface, scale, nullptr, {&tile, 1}, {&target, 1});
}

bool drawHardwareBuffer(
    GpuRaster* raster,
    JNIEnv* env,
    jobject buffer,
    int surface,
    int tag,
    int revision,
    int width,
    int height,
    float scale,
    int left,
    int top,
    const FrameHandle& frame) {
  GpuTile tile{buffer, tag, revision, width, height, left, top};
  BufferTarget target;
  return drawBuffers(
      raster, env, surface, scale, &frame, {&tile, 1}, {&target, 1});
}
#else
bool drawHardwareBuffers(
    GpuRaster*,
    JNIEnv*,
    int,
    int,
    float,
    const FrameHandle&,
    std::span<const GpuTile>) {
  return false;
}
void trimGpuRasterCache() {}
GpuRaster* createGpuRaster() {
  return nullptr;
}
bool ensureGpuContext(GpuRaster*) {
  return false;
}
void releaseGpuRaster(GpuRaster*) {}
bool drawHardwareBuffer(
    GpuRaster*,
    JNIEnv*,
    jobject,
    int,
    int,
    int,
    int,
    int,
    float,
    int,
    int) {
  return false;
}
bool drawHardwareBuffer(
    GpuRaster*,
    JNIEnv*,
    jobject,
    int,
    int,
    int,
    int,
    int,
    float,
    int,
    int,
    const FrameHandle&) {
  return false;
}
#endif
} // namespace facebook::react::skia
