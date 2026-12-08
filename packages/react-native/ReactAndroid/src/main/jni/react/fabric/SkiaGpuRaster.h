/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#include <jni.h>
#include <react/renderer/components/text/SkiaSurface.h>
#include <span>

namespace facebook::react::skia {
struct GpuRaster;
struct GpuTile {
  jobject buffer;
  int tag, revision, width, height, left, top;
};
bool drawHardwareBuffers(
    GpuRaster* raster,
    JNIEnv* env,
    int surface,
    int host,
    float scale,
    const FrameHandle& frame,
    std::span<const GpuTile> tiles);
GpuRaster *createGpuRaster();
bool ensureGpuContext(GpuRaster *raster);
void trimGpuRasterCache();
void releaseGpuRaster(GpuRaster *raster);
bool drawHardwareBuffer(
    GpuRaster *raster,
    JNIEnv *env,
    jobject buffer,
    int surface,
    int tag,
    int revision,
    int width,
    int height,
    float scale,
    int left,
    int top);
// Guarded draws reject a null token rather than selecting the legacy path.
bool drawHardwareBuffer(
    GpuRaster *raster,
    JNIEnv *env,
    jobject buffer,
    int surface,
    int tag,
    int revision,
    int width,
    int height,
    float scale,
    int left,
    int top,
    const FrameHandle &frame);
} // namespace facebook::react::skia
