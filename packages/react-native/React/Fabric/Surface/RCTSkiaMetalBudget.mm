/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#import "RCTSkiaMetalBudget.h"

#ifdef RCT_SKIA_METAL
#include <react/renderer/components/text/SkiaRasterLedger.h>

#include <algorithm>
#include <mutex>
#include <optional>

using facebook::react::skia::MetalWork;

// Only surfaces holding Metal resources participate in the split. A lone
// surface can borrow the full process budget; existing work always retires normally.
namespace {
std::mutex metalBudgetMutex;
size_t chargedSurfaces{};
}

@implementation RCTSkiaMetalSurfaceBudget {
  size_t _bytes;
}
- (size_t)surfaceRoomLocked
{
  size_t share = facebook::react::skia::RasterWorkingSet::budgetBytes / (chargedSurfaces + (_bytes == 0));
  return share - std::min(share, _bytes);
}

- (size_t)surfaceRoom
{
  std::lock_guard lock(metalBudgetMutex);
  return [self surfaceRoomLocked];
}

- (BOOL)holdsOnlyBytes:(size_t)bytes
{
  std::lock_guard lock(metalBudgetMutex);
  return _bytes == bytes;
}

- (BOOL)reserve:(size_t)bytes
{
  std::lock_guard lock(metalBudgetMutex);
  if (bytes > [self surfaceRoomLocked] || !facebook::react::skia::tryReserveRasterBytes(bytes))
    return NO;
  if (!_bytes)
    ++chargedSurfaces;
  _bytes += bytes;
  return YES;
}

- (void)releaseBytes:(size_t)bytes work:(std::optional<MetalWork>)work
{
  std::lock_guard lock(metalBudgetMutex);
  if (work)
    facebook::react::skia::releaseMetalBytes(bytes, *work);
  else
    facebook::react::skia::releaseRasterBytes(bytes);
  _bytes -= bytes;
  if (!_bytes)
    --chargedSurfaces;
}
@end

// Presentation handlers retain the charge alone. Retaining the drawable here
// would keep the layer's buffer alive through its own handler.
@implementation RCTSkiaMetalReservation {
  RCTSkiaMetalSurfaceBudget *_budget;
  std::optional<MetalWork> _work;
}
@synthesize bytes = _bytes;
- (instancetype)initWithBytes:(size_t)bytes budget:(RCTSkiaMetalSurfaceBudget *)budget
{
  if ((self = [super init])) {
    if (![budget reserve:bytes])
      return nil;
    _budget = budget;
    _bytes = bytes;
  }
  return self;
}

- (BOOL)resizeToBytes:(size_t)bytes
{
  NSAssert(!_work, @"In-flight resource sizes are final");
  if (bytes > _bytes && ![_budget reserve:bytes - _bytes])
    return NO;
  if (bytes < _bytes)
    [_budget releaseBytes:_bytes - bytes work:std::nullopt];
  _bytes = bytes;
  return YES;
}

- (void)beginWork:(MetalWork)work
{
  NSAssert(!_work, @"Resource already submitted");
  facebook::react::skia::submitMetalBytes(_bytes, work);
  _work = work;
}

- (void)beginPresentation
{
  [self beginWork:MetalWork::Drawable];
}

- (void)beginTargetFlush
{
  [self beginWork:MetalWork::Target];
}

- (void)reuseCompletedTarget
{
  NSAssert(_work == MetalWork::Target, @"Only a submitted target can be reused");
  facebook::react::skia::reuseMetalTargetBytes(_bytes);
  _work.reset();
}

- (void)relinquish
{
  if (_bytes) {
    [_budget releaseBytes:_bytes work:_work];
    _bytes = 0;
  }
}

- (void)dealloc
{
  [self relinquish];
}
@end
#endif
