/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#include "SkiaRasterLedger.h"

#include <react/renderer/textlayoutmanager/TextMeasureCache.h>

#include <react/renderer/attributedstring/AttributedString.h>
#include <react/renderer/attributedstring/ParagraphAttributes.h>
#include <react/renderer/components/view/AccessibilityPrimitives.h>
#include <react/renderer/core/LayoutConstraints.h>
#include <react/renderer/mounting/MountingTransaction.h>
#include <array>
#include <functional>
#include <limits>

class SkCanvas;

namespace facebook::react::skia {
constexpr int RasterWithPaintBounds = 4;
constexpr int ElevatedOutline = 8;
constexpr int EllipticalCorners = 16;
constexpr int frameEntryMode(int flags)
{
  return flags & ~(ElevatedOutline | EllipticalCorners);
}
// Optional fields follow the 23-word header: elevation, paint bounds, then vertical radii.
constexpr int frameEntryWords(int mode)
{
  const int baseMode = frameEntryMode(mode);
  return 23 + ((mode & ElevatedOutline) ? 2 : 0) +
      (baseMode == RasterWithPaintBounds ? 4 : 0) + ((mode & EllipticalCorners) ? 4 : 0);
}
bool available();
// Called by the platform after its font catalog changes.
void notifyFontChange();

// Register before starting Fabric so measurement and mounting select the same
// backend.
using CancelImage = std::function<void()>;
using LoadImage = std::function<CancelImage(const ShadowView &, uint64_t)>;
void attach(SurfaceId id, std::function<void()> invalidate, LoadImage loadImage);
// With a background executor, frame-aware draws return false on a cold image.
// Completion invalidates the surface so the host can retry the current frame.
using ScheduleImagePreparation = std::function<void(std::function<void()>)>;
void attach(SurfaceId id, std::function<void()> invalidate, LoadImage loadImage, ScheduleImagePreparation schedule);
// Drop rebuildable drawing resources without invalidating the published frame.
void trimRasterCaches(SurfaceId id);

enum class ImagePixelFormat;
struct DecodedImage;
using DecodedImageHandle = std::shared_ptr<const DecodedImage>;
DecodedImageHandle decodeImage(const void *rgba, int width, int height, size_t stride, float scale);
// Returns true when the image was reused or the request has already retired.
bool tryReuseImage(SurfaceId id, Tag tag, uint64_t request, const DecodedImageHandle &image, const std::string &uri);
// The host owns the premultiplied RGBA buffer for the duration of this call.
// scale preserves UIImage pixels-per-point for intrinsic repeat tile sizing.
// Android repeat uses the mounted node's display density instead.
DecodedImageHandle completeImage(
    SurfaceId id,
    Tag tag,
    uint64_t request,
    const void *rgba,
    int width,
    int height,
    size_t stride,
    const std::string &uri = {},
    float scale = 1);
// Android may deliver a packed source bitmap directly.
DecodedImageHandle completeImage(
    SurfaceId id,
    Tag tag,
    uint64_t request,
    const void *pixels,
    int width,
    int height,
    size_t stride,
    const std::string &uri,
    ImagePixelFormat format);
void detach(SurfaceId id);
// Internal test seam. Observes actual image preparation, not cache hits.
// Install before a cold draw; production hosts leave this empty.
void setImagePreparationObserverForTesting(SurfaceId id, std::function<void()> observer);
// Receives the immutable picture ID before replay, outside the scene lock.
void setRenderRecordReplayObserverForTesting(SurfaceId id, std::function<void(uint32_t)> observer);
bool contains(SurfaceId id);
std::vector<int32_t> platformGeometry(SurfaceId id, float density);
bool scrollTo(SurfaceId id, Tag tag, Point position, bool end, bool animated);
ComponentHandle virtualComponentHandle(SurfaceId id, Tag tag);
Props::Shared virtualProps(SurfaceId id, Tag tag);
bool setVirtualProps(SurfaceId id, Tag tag, Props::Shared props);
Tag nativeResponderHost(SurfaceId id, Tag tag);
bool isSceneNode(const ShadowView &view);
std::vector<Tag> nativeContentHosts(SurfaceId id);
bool mount(const MountingTransaction &transaction, ShadowViewMutationList &platformMutations);
// A nonzero ticket belongs to the projected native instructions of this mount.
// Acknowledge only after all instructions have successfully executed.
bool mount(const MountingTransaction &transaction, ShadowViewMutationList &platformMutations, uint64_t &nativeTicket);
bool acknowledgeNativeMount(SurfaceId id, uint64_t ticket);
std::optional<TextMeasurement> measure(
    SurfaceId id,
    const AttributedString &text,
    const ParagraphAttributes &attributes,
    const LayoutConstraints &constraints,
    LinesMeasurements *lines = nullptr);
std::optional<TextMeasurement> measure(
    SurfaceId id, const AttributedString &text, const ParagraphAttributes &attributes,
    const LayoutConstraints &constraints, LinesMeasurements *lines, Float density);
struct MeasuredParagraph;
using ParagraphMeasurement = std::shared_ptr<const MeasuredParagraph>;
std::optional<TextMeasurement> measure(
    SurfaceId id,
    const AttributedString& text,
    const ParagraphAttributes& attributes,
    const LayoutConstraints& constraints,
    LinesMeasurements* lines,
    Float density,
    ParagraphMeasurement* measurement,
    bool prepareLines);
Float baseline(
    SurfaceId id,
    const AttributedString& text,
    const ParagraphAttributes& attributes,
    const LayoutConstraints& constraints,
    Float density,
    ParagraphMeasurement* measurement,
    bool prepareLines);
Float baseline(SurfaceId id, const AttributedString &text, const ParagraphAttributes &attributes,
               const LayoutConstraints &constraints, Float density);
// Counts completed SkParagraph layouts on the calling thread.
uint64_t paragraphLayoutCountForTesting();
Float baseline(const AttributedString &text, const ParagraphAttributes &attributes, Float width);
// A handle retains the geometry recorded for one host. The caller drops it
// when input can no longer refer to that frame.
struct RecordedHitFrame;
using HitFrameHandle = std::shared_ptr<const RecordedHitFrame>;
// Render identity is separate from reusable hit geometry. Current means the
// captured scene is still current, not that pixels were submitted/presented.
struct RecordedFrame;
using FrameHandle = std::shared_ptr<const RecordedFrame>;
enum class FrameStatus { Invalid, Retired, Stale, Current, AwaitingNativeMount };
FrameStatus frameStatus(SurfaceId id, Tag host, const FrameHandle &frame);
// Cache ownership only, not content equality or current-generation validation.
bool sameFrameScene(const FrameHandle &first, const FrameHandle &second);
std::vector<int32_t> frame(
    SurfaceId id,
    Tag host,
    float density,
    std::vector<int32_t> &embeddedGeometry,
    HitFrameHandle &hitFrame,
    FrameHandle &renderFrame);
std::vector<int32_t> frame(SurfaceId id, Tag host, HitFrameHandle &hitFrame, FrameHandle &renderFrame);
enum class TouchTargetKind { None, Virtual, Embedded, Retired };
struct TouchTarget {
  TouchTargetKind kind{TouchTargetKind::None};
  Tag tag{};
  Point localPoint{};
  Size size{};
  // Row-major homogeneous transform in layout points, before display scaling.
  std::array<float, 9> pageToLocal{};
};
TouchTarget resolveTouchTarget(SurfaceId id, Tag host, Point page, const HitFrameHandle &frame);
bool canPanFromEmbeddedView(SurfaceId id, Tag host, Point start, Point translation, const HitFrameHandle &frame);
bool hasVirtualTouchTarget(SurfaceId id, Tag host, Point page);
bool hasVirtualTouchTarget(SurfaceId id, Tag host, Point page, const HitFrameHandle &frame);
std::vector<int32_t> frame(SurfaceId id, Tag host, HitFrameHandle &hitFrame);
std::vector<int32_t>
embeddedTouchTarget(SurfaceId id, Tag host, Point page, float density, const HitFrameHandle &frame);
bool sameTouchTarget(
    SurfaceId id,
    Tag host,
    Point page,
    float density,
    const HitFrameHandle &first,
    const HitFrameHandle &second);
std::vector<int32_t> gesturePath(SurfaceId id, Tag host, Point page, float density, const HitFrameHandle &hitFrame);
std::vector<int32_t>
frame(SurfaceId id, Tag host, float density, std::vector<int32_t> &embeddedGeometry, HitFrameHandle &hitFrame);
std::vector<int32_t> gesturePath(SurfaceId id, Tag host, Point page, float density);
std::vector<int32_t> accessibilityFrame(SurfaceId id, Tag host);
std::vector<int32_t> frame(SurfaceId id, Tag host);
std::vector<int32_t> frame(SurfaceId id, Tag host, float density, std::vector<int32_t> &embeddedGeometry);
#ifdef ANDROID
void registerFonts();
#endif
struct SemanticsNode {
  Tag tag;
  Rect bounds;
  std::string label, role;
  int flags;
  std::string hint, identifier;
  AccessibilityTraits traits;
  Tag nativeParent{};
  Rect parentBounds{};
};
enum SemanticFlag {
  Text = 1,
  Clickable = 2,
  Disabled = 4,
  Selected = 8,
  Checkable = 16,
  Checked = 32,
  ScrollForward = 64,
  ScrollBackward = 128,
  NonFocusableText = 256,
  NativeChild = 512
};
std::vector<SemanticsNode> semantics(SurfaceId id, Tag host, bool includeNativeChildren = false);
bool performSemanticAction(SurfaceId id, Tag tag, int action);
bool setPortal(SurfaceId id, Tag tag, bool redirected);
bool updateAnimated(SurfaceId id, Tag tag, float opacity, const float *matrix);
bool isCurrentRasterRevision(SurfaceId id, Tag tag, int revision);
// Draw local content into a caller-owned canvas, preserving its transform and clip.
bool drawNode(SurfaceId id, Tag tag, int revision, SkCanvas &canvas);
// Raster origins are negated to translate the destination canvas.
constexpr bool validRasterOrigin(int left, int top)
{
  constexpr int min = std::numeric_limits<int>::min();
  return left != min && top != min;
}
bool rasterNode(
    SurfaceId id,
    Tag tag,
    int revision,
    void *rgba,
    int width,
    int height,
    size_t rowBytes,
    float scale,
    int left,
    int top);
// Opt-in guarded draws reject a token captured from another scene generation.
// Legacy overloads remain until platform hosts adopt frame-level publication.
// A host that can replay the published visuals may defer this node's cold
// images before requesting any CPU or GPU target for the replacement.
bool prepareFrameImages(SurfaceId id, Tag tag, int revision, const FrameHandle &frame,
                        const ScheduleImagePreparation &schedule);
bool drawNode(SurfaceId id, Tag tag, int revision, SkCanvas &canvas, const FrameHandle &frame);
bool rasterNode(
    SurfaceId id,
    Tag tag,
    int revision,
    void *rgba,
    int width,
    int height,
    size_t rowBytes,
    float scale,
    int left,
    int top,
    const FrameHandle &frame);
enum class TouchPhase { Start, Move, End, Cancel };
enum class TouchResult { Ignored, Handled, Scrolled, EmbeddedScrollCandidate };
TouchResult touch(
    SurfaceId id,
    Tag host,
    TouchPhase phase,
    Point page,
    Point screen,
    double milliseconds,
    bool observeEmbeddedScroll = false);
TouchResult touch(
    SurfaceId id,
    Tag host,
    TouchPhase phase,
    Point page,
    Point screen,
    double milliseconds,
    bool observeEmbeddedScroll,
    const HitFrameHandle &hitFrame);
// Hit testing uses host coordinates; events report the touch in the React root.
TouchResult touch(
    SurfaceId id,
    Tag host,
    TouchPhase phase,
    Point hostPoint,
    Point screen,
    double milliseconds,
    bool observeEmbeddedScroll,
    const HitFrameHandle &hitFrame,
    Point eventPage);
} // namespace facebook::react::skia
