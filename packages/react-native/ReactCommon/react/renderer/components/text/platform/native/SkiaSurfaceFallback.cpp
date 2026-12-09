/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <react/renderer/components/text/SkiaCanvas.h>
#include <react/renderer/components/text/SkiaSurface.h>

namespace facebook::react::skia {

CanvasState CanvasState::record(Size, const std::function<void(Canvas&)>&) {
  return {};
}

void CanvasState::replay(SkCanvas&, const Rect&) const {}

// Fabric also queries the scene while mounting ordinary native surfaces. When
// the backend is omitted these queries delegate all work to the platform.
void notifyFontChange() {}

ImagePixelUsage imagePixelUsage() {
  return {};
}

uint64_t retainedRenderRecordBytes() {
  return 0;
}

const size_t RasterWorkingSet::capacityBytes = 0;

RasterWorkingSet rasterWorkingSet() {
  return {};
}

size_t availableRasterBytes() {
  return 0;
}

bool tryReserveRasterBytes(size_t) {
  return false;
}

void retainCPURasterBytes(size_t, CPURasterUse) {}

void releaseCPURasterBytes(size_t, CPURasterUse) {}

void releaseRasterBytes(size_t) {}
void submitMetalBytes(size_t, MetalWork) {}
void releaseMetalBytes(size_t, MetalWork) {}
void reuseMetalTargetBytes(size_t) {}

void replaceCachedMetalTargetBytes(size_t, size_t) {}

size_t resizeCachedTileBytes(size_t, size_t) {
  return 0;
}

void stageReservedGpuTile(size_t) {}

void restageCachedTile(size_t) {}

size_t stagedTileCacheLimit(size_t, size_t) {
  return 0;
}

void finishStagedTileCacheAdmission(size_t, size_t, size_t) {}

void changeStagedTileBytes(int64_t) {}

void trimRasterCaches(SurfaceId) {}

bool available() {
  return false;
}

void setRenderRecordReplayObserverForTesting(SurfaceId, std::function<void(uint32_t)>) {}
bool contains(SurfaceId) {
  return false;
}

void attach(SurfaceId, std::function<void()>, LoadImage) {}
void attach(SurfaceId, std::function<void()>, LoadImage, ScheduleImagePreparation) {}

void detach(SurfaceId) {}

void setImagePreparationObserverForTesting(SurfaceId, std::function<void()>) {}

bool tryReuseImage(
    SurfaceId,
    Tag,
    uint64_t,
    const DecodedImageHandle&,
    const std::string&) {
  return true;
}

DecodedImageHandle decodeImage(const void*, int, int, size_t, float) {
  return nullptr;
}

DecodedImageHandle completeImage(
    SurfaceId,
    Tag,
    uint64_t,
    const void*,
    int,
    int,
    size_t,
    const std::string&,
    float) {
  return nullptr;
}

DecodedImageHandle completeImage(
    SurfaceId, Tag, uint64_t, const void*, int, int, size_t, const std::string&, ImagePixelFormat) {
  return nullptr;
}

std::vector<Tag> nativeContentHosts(SurfaceId) {
  return {};
}
bool mount(const MountingTransaction&, ShadowViewMutationList&) {
  return false;
}

bool mount(const MountingTransaction&, ShadowViewMutationList&, uint64_t& nativeTicket) {
  nativeTicket = 0;
  return false;
}
bool acknowledgeNativeMount(SurfaceId, uint64_t) {
  return false;
}

bool isSceneNode(const ShadowView&) {
  return false;
}

std::optional<TextMeasurement> measure(
    SurfaceId,
    const AttributedString&,
    const ParagraphAttributes&,
    const LayoutConstraints&,
    LinesMeasurements*) {
  return std::nullopt;
}

std::optional<TextMeasurement> measure(
    SurfaceId,
    const AttributedString&,
    const ParagraphAttributes&,
    const LayoutConstraints&,
    LinesMeasurements*,
    Float) {
  return std::nullopt;
}

std::optional<TextMeasurement> measure(
    SurfaceId,
    const AttributedString&,
    const ParagraphAttributes&,
    const LayoutConstraints&,
    LinesMeasurements*,
    Float,
    ParagraphMeasurement*,
    bool) {
  return std::nullopt;
}

Float baseline(
    SurfaceId,
    const AttributedString&,
    const ParagraphAttributes&,
    const LayoutConstraints&,
    Float,
    ParagraphMeasurement*,
    bool) {
  return 0;
}

uint64_t paragraphLayoutCountForTesting() {
  return 0;
}
Float baseline(
    SurfaceId,
    const AttributedString&,
    const ParagraphAttributes&,
    const LayoutConstraints&,
    Float) {
  return 0;
}
Float baseline(const AttributedString&, const ParagraphAttributes&, Float) {
  return 0;
}

Tag nativeResponderHost(SurfaceId, Tag tag) {
  return tag;
}

ComponentHandle virtualComponentHandle(SurfaceId, Tag) {
  return {};
}
Props::Shared virtualProps(SurfaceId, Tag) {
  return nullptr;
}

bool setVirtualProps(SurfaceId, Tag, Props::Shared) {
  return false;
}

bool setPortal(SurfaceId, Tag, bool) {
  return false;
}

bool scrollTo(SurfaceId, Tag, Point, bool, bool) {
  return false;
}

FrameStatus frameStatus(SurfaceId, Tag, const FrameHandle&) {
  return FrameStatus::Invalid;
}

std::vector<int32_t>
frame(SurfaceId, Tag, HitFrameHandle& hit, FrameHandle& render) {
  hit.reset();
  render.reset();
  return {};
}

bool sameFrameScene(const FrameHandle&, const FrameHandle&) {
  return false;
}

std::vector<int32_t> frame(
    SurfaceId,
    Tag,
    float,
    std::vector<int32_t>& geometry,
    HitFrameHandle& hit,
    FrameHandle& render) {
  geometry.clear();
  hit.reset();
  render.reset();
  return {};
}

bool prepareFrameImages(SurfaceId, Tag, int, const FrameHandle&, const ScheduleImagePreparation&) {
  return false;
}

bool isCurrentRasterRevision(SurfaceId, Tag, int) {
  return false;
}

bool drawNode(SurfaceId, Tag, int, SkCanvas&, const FrameHandle&) {
  return false;
}

bool rasterNode(
    SurfaceId,
    Tag,
    int,
    void*,
    int,
    int,
    size_t,
    float,
    int,
    int,
    const FrameHandle&) {
  return false;
}

bool updateAnimated(SurfaceId, Tag, float, const float*) {
  return false;
}

TouchTarget resolveTouchTarget(SurfaceId, Tag, Point, const HitFrameHandle&) {
  return {};
}

bool canPanFromEmbeddedView(
    SurfaceId,
    Tag,
    Point,
    Point,
    const HitFrameHandle&) {
  return false;
}

bool hasVirtualTouchTarget(SurfaceId, Tag, Point) {
  return false;
}

bool hasVirtualTouchTarget(SurfaceId, Tag, Point, const HitFrameHandle&) {
  return false;
}

std::vector<int32_t>
embeddedTouchTarget(SurfaceId, Tag, Point, float, const HitFrameHandle&) {
  return {};
}

bool sameTouchTarget(
    SurfaceId,
    Tag,
    Point,
    float,
    const HitFrameHandle&,
    const HitFrameHandle&) {
  return false;
}

std::vector<int32_t>
gesturePath(SurfaceId, Tag, Point, float, const HitFrameHandle&) {
  return {};
}

TouchResult touch(
    SurfaceId,
    Tag,
    TouchPhase,
    Point,
    Point,
    double,
    bool,
    const HitFrameHandle&) {
  return TouchResult::Ignored;
}

TouchResult touch(
    SurfaceId,
    Tag,
    TouchPhase,
    Point,
    Point,
    double,
    bool,
    const HitFrameHandle&,
    Point) {
  return TouchResult::Ignored;
}

std::vector<int32_t> frame(
    SurfaceId,
    Tag,
    float,
    std::vector<int32_t>& geometry,
    HitFrameHandle& hitFrame) {
  geometry.clear();
  hitFrame.reset();
  return {};
}

std::vector<int32_t> gesturePath(SurfaceId, Tag, Point, float) {
  return {};
}

TouchResult touch(SurfaceId, Tag, TouchPhase, Point, Point, double, bool) {
  return TouchResult::Ignored;
}

std::vector<int32_t> accessibilityFrame(SurfaceId, Tag) {
  return {};
}

std::vector<int32_t> frame(SurfaceId, Tag, HitFrameHandle& hitFrame) {
  hitFrame.reset();
  return {};
}

std::vector<int32_t> frame(SurfaceId, Tag) {
  return {};
}

std::vector<int32_t>
frame(SurfaceId, Tag, float, std::vector<int32_t>& geometry) {
  geometry.clear();
  return {};
}

std::vector<int32_t> platformGeometry(SurfaceId, float) {
  return {};
}

bool drawNode(SurfaceId, Tag, int, SkCanvas&) {
  return false;
}
bool rasterNode(SurfaceId, Tag, int, void*, int, int, size_t, float, int, int) {
  return false;
}

std::vector<SemanticsNode> semantics(SurfaceId, Tag, bool) {
  return {};
}

bool performSemanticAction(SurfaceId, Tag, int) {
  return false;
}

#ifdef ANDROID
void registerFonts() {}
#endif

} // namespace facebook::react::skia
