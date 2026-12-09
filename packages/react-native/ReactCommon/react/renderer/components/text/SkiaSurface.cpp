/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#if defined(__ANDROID__) || \
    defined(__ENVIRONMENT_IPHONE_OS_VERSION_MIN_REQUIRED__)
#include "SkiaRasterCharge.h"
#include "SkiaSurface.h"
#include "SkiaCanvas.h"
#include "SkiaImagePixels.h"
#include <cassert>

#include <folly/ScopeGuard.h>
#include <glog/logging.h>
#include <react/renderer/components/image/ImageShadowNode.h>
#include <react/renderer/components/scrollview/ScrollContentViewShadowNode.h>
#include <react/renderer/components/scrollview/ScrollViewShadowNode.h>
#include <react/renderer/components/text/ParagraphShadowNode.h>
#include <react/renderer/components/view/TouchEventEmitter.h>
#include <react/renderer/components/view/ViewProps.h>
#include <react/renderer/components/view/ViewShadowNode.h>
// Match the release ABI of the Skia archives even in a debug RN build.
#define SK_RELEASE 1
#define SK_GANESH 1
#define SK_DISABLE_LEGACY_SHAPER_FACTORY 1
#include "include/core/SkCanvas.h"
#include "include/core/SkImage.h"
#include "include/core/SkPaint.h"
#include "include/core/SkDrawable.h"
#include "include/core/SkRRect.h"
#include "include/core/SkSurface.h"
#include "include/effects/SkImageFilters.h"
#include "platform/skia/SkiaColor.h"
#include "platform/skia/SkiaFrameBuilder.h"
#include "platform/skia/SkiaEmbeddedGeometry.h"
#include "platform/skia/SkiaSemantics.h"
#include "platform/skia/SkiaSceneRegistry.h"
#include "platform/skia/SkiaViewGeometry.h"
#include "platform/skia/SkiaViewPaint.h"
#include "platform/skia/SkiaTouchInput.h"
#include "modules/skparagraph/include/Paragraph.h"
#include "modules/skunicode/include/SkUnicode.h"
#include <atomic>
#include <chrono>
#include <mutex>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace facebook::react::skia {
namespace {
namespace para = ::skia::textlayout;
std::atomic<uint64_t> nextRequest{1};
SceneRegistry<Surface> registry;
std::mutex imagePreparationMutex;

// Two computations plus two additional callers, including callers waiting on
// the same image. An overflow stores only a redraw bit on the owning surface.
unsigned admittedImagePreparations{};
bool hasImagePreparationRetries{};

bool admitImagePreparation(Surface& surface) {
  std::lock_guard lock(imagePreparationMutex);
  if (!surface.attached.load(std::memory_order_acquire))
    return false;
  if (admittedImagePreparations == maxImagePreparations) {
    surface.needsImagePreparationRetry = true;
    hasImagePreparationRetries = true;
    return false;
  }
  ++admittedImagePreparations;
  return true;
}

void finishImagePreparation() {
  std::vector<std::weak_ptr<Surface>> retries;
  {
    std::lock_guard lock(imagePreparationMutex);
    --admittedImagePreparations;
    if (!std::exchange(hasImagePreparationRetries, false))
      return;
    registry.forEach([&](const auto& scene) {
      if (std::exchange(scene->needsImagePreparationRetry, false))
        retries.push_back(scene);
    });
  }
  for (const auto& retry : retries) {
    if (auto scene = retry.lock();
        scene && scene->attached.load(std::memory_order_acquire))
      scene->invalidate();
  }
}

} // namespace

// Copies of an executor callback share one slot until the work runs or the
// executor discards its last copy, including callbacks for retired scenes.
struct QueuedImagePreparation {
  std::atomic<bool> queued{false};

  ~QueuedImagePreparation() {
    if (queued.load())
      finishImagePreparation();
  }
};

namespace {
const ImageState& imageState(const ShadowView& view) {
  return static_cast<const ImageShadowNode::ConcreteState&>(*view.state)
      .getData();
}

bool imageRequestChanged(
    const ShadowView& previous,
    const ShadowView& current) {
#ifdef __ANDROID__
  if (!isImage(previous))
    return true;
  const auto& before = static_cast<const ImageProps&>(*previous.props).sources;
  const auto& after = static_cast<const ImageProps&>(*current.props).sources;
  if (after.size() > 1 &&
      (previous.layoutMetrics.frame.size != current.layoutMetrics.frame.size ||
       previous.layoutMetrics.pointScaleFactor !=
           current.layoutMetrics.pointScaleFactor))
    return true;
  if (previous.props == current.props)
    return false;
  return !std::ranges::equal(before, after, [](const auto& a, const auto& b) {
    return a.toDynamic() == b.toDynamic();
  });
#else
  return previous.state != current.state;
#endif
}

// Geometry and opacity are applied by the host, or baked into a filtered
// ancestor when the child is painted inline.
bool localPropsChanged(const ShadowView& before, const ShadowView& after) {
  if (before.props == after.props)
    return false;
  if (before.componentHandle != after.componentHandle || !isSceneNode(after))
    return true;
  const auto* previous = dynamic_cast<const ViewProps*>(before.props.get());
  const auto* next = dynamic_cast<const ViewProps*>(after.props.get());
  if (!previous || !next)
    return true;
  if (isImage(after)) {
    auto a = dynamic_cast<const ImageProps*>(previous);
    auto b = dynamic_cast<const ImageProps*>(next);
    if (!a || !b || a->resizeMode != b->resizeMode ||
        a->blurRadius != b->blurRadius || a->tintColor != b->tintColor)
      return true;
  }
  // A filtered scroll layer records its children at the current offset.
  if (isScroll(after) &&
      horizontalScrollAxis(*previous) != horizontalScrollAxis(*next))
    return true;
  return previous->backgroundColor != next->backgroundColor ||
      previous->shadowColor != next->shadowColor ||
      previous->shadowOffset != next->shadowOffset ||
      previous->shadowOpacity != next->shadowOpacity ||
      previous->shadowRadius != next->shadowRadius ||
      previous->filter != next->filter ||
      previous->getClipsContentToBounds() != next->getClipsContentToBounds() ||
      previous->resolveBorderMetrics(after.layoutMetrics) !=
          next->resolveBorderMetrics(after.layoutMetrics);
}

bool placementChanged(const ShadowView& before, const ShadowView& after) {
  if (before.layoutMetrics.frame.origin != after.layoutMetrics.frame.origin ||
      before.traits.get() != after.traits.get() ||
      before.componentName != after.componentName)
    return true;
  if (before.props == after.props)
    return false;
  const auto* previous = dynamic_cast<const ViewProps*>(before.props.get());
  const auto* next = dynamic_cast<const ViewProps*>(after.props.get());
  return !previous || !next ||
#ifdef __ANDROID__
      previous->elevation != next->elevation ||
#endif
      previous->opacity != next->opacity ||
      previous->transform != next->transform ||
      previous->transformOrigin != next->transformOrigin;
}

bool hasImageRequest(const ShadowView& view) {
#ifdef __ANDROID__
  const auto& sources = static_cast<const ImageProps&>(*view.props).sources;
  return !sources.empty() &&
      (sources.size() == 1 ||
       (view.layoutMetrics.frame.size.width > 0 &&
        view.layoutMetrics.frame.size.height > 0));
#else
  return view.state && !imageState(view).getImageSource().uri.empty();
#endif
}

// Called under the scene lock on the render path. Font registration may
// originate under a platform font lock, so its callback only requests a frame.
void refreshParagraphs(Surface& surface) {
  const auto fonts = fontGeneration();
  if (surface.fonts == fonts)
    return;
  surface.fonts = fonts;
  for (auto& [tag, node] : surface.nodes) {
    if (node.view.componentHandle != ParagraphShadowNode::Handle())
      continue;
    node.paragraph.reset();
    node.invalidatePaint(++surface.rasterRevision);
    invalidateFilterLayers(surface, node.parent);
  }
  surface.invalidateFrames();
}

void adoptMeasuredParagraph(Surface& surface, HitNode& node) {
  if (node.view.componentHandle != ParagraphShadowNode::Handle() || !node.view.state)
    return;
  const auto& metrics = node.view.layoutMetrics;
  const auto width = metrics.getContentFrame().size.width;
  if (node.paragraph && node.paragraph->width == width)
    return;
  const auto& state =
      static_cast<const ParagraphShadowNode::ConcreteState&>(*node.view.state)
          .getData();
  const auto cached = state.skiaMeasurement
      ? state.skiaMeasurement
      : std::atomic_load(&surface.lastMeasurement);
  if (!cached || cached->owner.lock().get() != &surface ||
      cached->fonts != fontGeneration() || cached->width != width ||
      cached->direction != metrics.layoutDirection ||
      cached->density != metrics.pointScaleFactor)
    return;
  if (cached->attributes.equalsForTextCache(state.paragraphAttributes) &&
      areAttributedStringsEquivalentDisplayWise(cached->text, state.attributedString))
    node.paragraph = cached->prepared;
}

sk_sp<SkImageFilter> contentFilter(const ShadowView& view) {
  const auto* props = dynamic_cast<const ViewProps*>(view.props.get());
  if (!props || props->filter.empty() || !isSceneNode(view))
    return nullptr;
  sk_sp<SkImageFilter> input;
  for (const auto& function : props->filter) {
    if (function.type == FilterType::DropShadow) {
      const auto& shadow = std::get<DropShadowParams>(function.parameters);
      input = SkImageFilters::DropShadow(
          shadow.offsetX,
          shadow.offsetY,
          shadow.standardDeviation,
          shadow.standardDeviation,
          toSkColor(shadow.color, SK_ColorBLACK),
          std::move(input));
    } else if (function.type == FilterType::Blur) {
      const auto sigma = std::get<Float>(function.parameters);
      input = SkImageFilters::Blur(sigma, sigma, std::move(input));
    } else {
      return nullptr;
    }
  }
  return input;
}

void updateContentFilter(Surface& surface, Node& node, const ShadowView& view) {
  if (node.contentFilter)
    --surface.filterCount;
  node.contentFilter = contentFilter(view);
  if (node.contentFilter)
    ++surface.filterCount;
}

uint32_t imageBlurRadius(const Node& node, const ImageProps& props) {
  if (!std::isfinite(props.blurRadius) || props.blurRadius <= 0)
    return 0;
#ifdef __ANDROID__
  const auto density = node.view.layoutMetrics.pointScaleFactor;
  const float pixels =
      props.blurRadius * (std::isfinite(density) && density > 0 ? density : 1);
  const double radius = std::floor(std::floor(pixels) / 2);
#else
  const double pixels =
      static_cast<double>(props.blurRadius) * node.image->scale;
  constexpr double pi = 3.14159265358979323846;
  const double boxWidth =
      std::floor((pixels * 3 * std::sqrt(2 * pi) / 4 + 0.5) / 2);
  // RCTImageBlurUtils makes the width odd; integer division gives its radius.
  const double radius = std::floor(boxWidth / 2);
#endif
  // Do not perform undefined float-to-integer conversions for malformed props.
  // Fresco's native radius limit is 65536; larger values are unsupported here.
  return std::isfinite(radius) && radius > 0 && radius <= 65536
      ? static_cast<uint32_t>(radius)
      : 0;
}

sk_sp<SkImage> imagePixels(const Node& node, const ImageProps& props) {
  const auto radius = imageBlurRadius(node, props);
  if (radius == 0)
    return node.image->pixels;
  // withCurrentNode prepares the entire painted layer before entering paint.
  // Never compute or wait for another draw's job while holding the scene lock.
  assert(
      node.imageBlur && node.imageBlur->source == node.image &&
      node.imageBlur->radius == radius &&
      node.imageBlur->ready.load(std::memory_order_acquire));
  return node.imageBlur->pixels;
}

void paint(Surface& surface, Tag tag, SkCanvas& canvas) {
  auto& node = surface.nodes.at(tag);
  const auto& v = node.view;
  SkAutoCanvasRestore restore(&canvas, true);
  if (v.props) {
    const auto& frame = v.layoutMetrics.frame;
    const auto* props = dynamic_cast<const ViewProps*>(v.props.get());
    if (!props || v.layoutMetrics.displayType == DisplayType::None)
      return;

    auto rect = SkRect::MakeWH(frame.size.width, frame.size.height);
    paintViewDecoration(canvas, rect, *props, v.layoutMetrics, isImage(v), node.sceneNode);
    if (const auto* recording = canvasState(v)) {
      recording->getData().replay(canvas, v.layoutMetrics.getContentFrame());
    }
    if (node.image && !rect.isEmpty()) {
      const auto& imageProps = static_cast<const ImageProps&>(*v.props);
      const auto image = imagePixels(node, imageProps);
#ifdef __ANDROID__
      const auto density = v.layoutMetrics.pointScaleFactor;
      const float intrinsicScale =
          std::isfinite(density) && density > 0 ? 1.f / density : 1.f;
#else
      // UIImage scale, not display density, defines its intrinsic point size.
      const float intrinsicScale = 1.f / node.image->scale;
#endif
      paintImage(canvas, rect, image, imageProps, intrinsicScale);
    }
    if (v.componentHandle == ParagraphShadowNode::Handle() && v.state) {
      auto content = v.layoutMetrics.getContentFrame();
      paragraphLayout(node).paint(&canvas, content.origin.x, content.origin.y);
    }
  }
}

// Keep only the path to the next image. A wide layer can contain many cold
// images, but a draw retains only the one job it is currently preparing.
class ImagePreparationWalk {
 public:
  explicit ImagePreparationWalk(Tag root) : root_(root), next_(root) {}

  std::shared_ptr<ImageBlurCache> next(Surface& surface) {
    while (next_ || !parents_.empty()) {
      if (!next_) {
        auto& [parent, index] = parents_.back();
        const auto& children = surface.nodes.at(parent).paintChildren();
        if (index >= children.size()) {
          parents_.pop_back();
          continue;
        }
        next_ = children[index++];
      }
      const Tag tag = *next_;
      next_.reset();
      auto& node = surface.nodes.at(tag);
      const auto& view = node.view;
      const auto* props = dynamic_cast<const ViewProps*>(view.props.get());
      if (!props || view.layoutMetrics.displayType == DisplayType::None ||
          (tag != root_ && node.animatedOpacity.value_or(props->opacity) <= 0))
        continue;
      if ((tag != root_ || node.hasFilterLayer()) &&
          !node.paintChildren().empty())
        parents_.emplace_back(tag, 0);

      const auto size = view.layoutMetrics.frame.size;
      if (!isImage(view) || !node.image || !(size.width > 0 && size.height > 0))
        continue;
      const auto radius =
          imageBlurRadius(node, static_cast<const ImageProps&>(*props));
      if (radius == 0) {
        node.imageBlur.reset();
        continue;
      }
      if (!node.imageBlur || node.imageBlur->source != node.image ||
          node.imageBlur->radius != radius)
        node.imageBlur = acquireBlur(node.image, radius);
      if (!node.imageBlur->ready.load(std::memory_order_acquire))
        return node.imageBlur;
    }
    return {};
  }

 private:
  Tag root_;
  std::optional<Tag> next_;
  std::vector<std::pair<Tag, size_t>> parents_;
};

void paintLayer(
    Surface& surface,
    Tag tag,
    SkCanvas& canvas,
    bool insideLayer = false) {
  const auto& node = surface.nodes.at(tag);
  const auto& view = node.view;
  const auto* props = dynamic_cast<const ViewProps*>(view.props.get());
  if (!props || view.layoutMetrics.displayType == DisplayType::None)
    return;
  const bool filtered = node.hasFilterLayer();
  if (!filtered && !insideLayer) {
    paint(surface, tag, canvas);
    return;
  }
  SkAutoCanvasRestore restore(&canvas, true);
  auto size = view.layoutMetrics.frame.size;
  auto bounds = SkRect::MakeWH(size.width, size.height);
  if (filtered) {
    canvas.clipRRect(roundedClip(bounds, *props, view.layoutMetrics), true);
    SkPaint layer;
    layer.setImageFilter(node.contentFilter);
    canvas.saveLayer(nullptr, &layer);
    canvas.clipRRect(roundedClip(bounds, *props, view.layoutMetrics), true);
  }
  paint(surface, tag, canvas);
  if (node.children.empty())
    return;
  if (!filtered && (isScroll(view) || clipsContent(*props)))
    canvas.clipRRect(roundedClip(bounds, *props, view.layoutMetrics), true);
  if (isScroll(view)) {
    const auto offset = scrollOffset(node);
    canvas.translate(-offset.x, -offset.y);
  }
  for (auto child : node.paintChildren()) {
    const auto& entry = surface.nodes.at(child);
    const auto* childProps =
        dynamic_cast<const ViewProps*>(entry.view.props.get());
    if (!childProps)
      continue;
    const auto alpha = entry.animatedOpacity.value_or(childProps->opacity);
    if (alpha <= 0)
      continue;
    SkAutoCanvasRestore childScope(&canvas, true);
    canvas.concat(localMatrix(entry.view, entry.animatedMatrix));
    if (alpha < 1)
      canvas.saveLayerAlphaf(nullptr, alpha);
    paintLayer(surface, child, canvas, true);
  }
}

} // namespace

TouchTarget resolveTouchTarget(
    SurfaceId id,
    Tag host,
    Point page,
    const HitFrameHandle& frame) {
  auto surface = registry.find(id);
  if (!surface || !frame)
    return {};
  std::lock_guard lock(surface->mutex);
  const auto hit = hitInHost(*surface, host, page, nullptr, 1, frame);
  if (hit.retired)
    return {TouchTargetKind::Retired};
  if (hit.emitter)
    return {TouchTargetKind::Virtual, hit.tag};
  if (!hit.embedded)
    return {};
  TouchTarget target{TouchTargetKind::Embedded, hit.tag};
  const auto local = hit.pageToLocal.mapPoint(SkPoint::Make(page.x, page.y));
  target.localPoint = {local.x(), local.y()};
  target.size = frame->nodes->at(hit.tag).view.layoutMetrics.frame.size;
  hit.pageToLocal.get9(target.pageToLocal.data());
  return target;
}

bool canPanFromEmbeddedView(
    SurfaceId id,
    Tag host,
    Point start,
    Point translation,
    const HitFrameHandle& frame) {
  auto surface = registry.find(id);
  if (!surface)
    return false;
  std::lock_guard lock(surface->mutex);
  auto hit = hitInHost(*surface, host, start, nullptr, 1, frame);
  if (!hit.embedded || !hit.scrollTag)
    return false;
  bool canPan = false;
  visitScrollChain(*surface, hit.scrollTag, host, [&](Tag, const Node& node) {
    const bool horizontal = isHorizontal(node);
    const auto distance = horizontal ? translation.x : translation.y;
    const auto crossDistance = horizontal ? translation.y : translation.x;
    canPan = std::abs(distance) > std::abs(crossDistance) &&
        (distance < 0 ? node.offset < maxOffset(node) : node.offset > 0);
    return canPan;
  });
  return canPan;
}

bool hasVirtualTouchTarget(SurfaceId id, Tag host, Point page) {
  return hasVirtualTouchTarget(id, host, page, {});
}

bool hasVirtualTouchTarget(
    SurfaceId id,
    Tag host,
    Point page,
    const HitFrameHandle& frame) {
  auto surface = registry.find(id);
  if (!surface)
    return false;
  std::lock_guard lock(surface->mutex);
  auto hit = hitInHost(*surface, host, page, nullptr, 1, frame);
  return hit.retired || hit.emitter != nullptr;
}

bool sameTouchTarget(
    SurfaceId id,
    Tag host,
    Point page,
    float density,
    const HitFrameHandle& first,
    const HitFrameHandle& second) {
  auto surface = registry.find(id);
  if (!surface || !first || !second || density <= 0)
    return false;
  std::lock_guard lock(surface->mutex);
  std::vector<int32_t> beforePath;
  const auto before =
      hitInHost(*surface, host, page, first == second ? nullptr : &beforePath, density, first);
  if (!before.emitter && !before.embedded && !before.retired)
    return false;
  if (first == second)
    return true;
  std::vector<int32_t> afterPath;
  const auto after =
      hitInHost(*surface, host, page, &afterPath, density, second);
  // A retired target still owns the visible pixels. Consume its press until
  // the replacement is presented, even if Fabric reused its tag.
  if (before.retired || after.retired)
    return before.retired && after.retired;
  return before.embedded == after.embedded &&
      (!before.embedded || before.pageToLocal == after.pageToLocal) &&
      before.emitter == after.emitter && before.tag == after.tag &&
      before.scrollTag == after.scrollTag && beforePath == afterPath;
}

std::vector<int32_t> embeddedTouchTarget(
    SurfaceId id,
    Tag host,
    Point page,
    float density,
    const HitFrameHandle& frame) {
  if (density <= 0)
    return {};
  const auto target = resolveTouchTarget(id, host, page, frame);
  if (target.kind != TouchTargetKind::Embedded)
    return {};
  SkMatrix matrix;
  matrix.set9(target.pageToLocal.data());
  std::vector<int32_t> record;
  appendGestureTarget(&record, target.tag, target.size, matrix, density);
  return record;
}

std::vector<int32_t>
gesturePath(SurfaceId id, Tag host, Point page, float density) {
  return gesturePath(id, host, page, density, {});
}

std::vector<int32_t> gesturePath(
    SurfaceId id,
    Tag host,
    Point page,
    float density,
    const HitFrameHandle& hitFrame) {
  auto s = registry.find(id);
  if (!s || density <= 0)
    return {};
  std::lock_guard lock(s->mutex);
  std::vector<int32_t> path;
  hitInHost(*s, host, page, &path, density, hitFrame);
  return path;
}

void trimRasterCaches(SurfaceId id) {
  auto surface = registry.find(id);
  if (!surface)
    return;
  std::lock_guard lock(surface->mutex);
  for (auto& [tag, node] : surface->nodes) {
    node.renderRecord.reset();
    if (node.imageBlur && node.imageBlur->ready.load(std::memory_order_acquire))
      node.imageBlur.reset();
  }
}

bool available() {
  return true;
}

void notifyFontChange() {
  advanceFontGeneration();
  std::vector<std::shared_ptr<Surface>> scenes;
  registry.forEach([&](const auto& scene) { scenes.push_back(scene); });
  for (const auto& scene : scenes) {
    if (scene->attached.load(std::memory_order_acquire))
      scene->invalidate();
  }
}

static void replaceSurface(SurfaceId id, std::shared_ptr<Surface> next) {
  auto retired = registry.replace(id, std::move(next));
  if (!retired)
    return;
  detail::notifyBlurWaiters();
  PendingTouchCancel cancellation;
  {
    std::lock_guard lock(retired->mutex);
    cancellation = std::move(retired->pendingTouchCancel);
    retired->active = {};
  }
  cancellation.dispatch();
}

void attach(SurfaceId id, std::function<void()> invalidate, LoadImage load) {
  attach(id, std::move(invalidate), std::move(load), {});
}

void attach(
    SurfaceId id,
    std::function<void()> invalidate,
    LoadImage load,
    ScheduleImagePreparation schedule) {
  auto surface =
      std::make_shared<Surface>(std::move(invalidate), std::move(load));
  surface->scheduleImagePreparation = std::move(schedule);
  surface->nodes.try_emplace(id);
  replaceSurface(id, std::move(surface));
}
void setImagePreparationObserverForTesting(
    SurfaceId id,
    std::function<void()> observer) {
  auto surface = registry.find(id);
  if (!surface)
    return;
  std::lock_guard lock(surface->mutex);
  surface->imagePreparationObserver = std::move(observer);
}

void setRenderRecordReplayObserverForTesting(
    SurfaceId id,
    std::function<void(uint32_t)> observer) {
  if (auto surface = registry.find(id)) {
    std::lock_guard lock(surface->mutex);
    surface->replayObserver = std::move(observer);
  }
}

void detach(SurfaceId id) {
  replaceSurface(id, {});
}

bool contains(SurfaceId id) {
  return bool(registry.find(id));
}

static std::shared_ptr<const MeasuredParagraph> measureParagraph(
    SurfaceId id,
    const AttributedString& text,
    const ParagraphAttributes& attributes,
    const LayoutConstraints& constraints,
    Float density,
    bool needLines,
    ParagraphMeasurement* slot) {
  auto surface = registry.find(id);
  if (!surface)
    return {};
  const auto width = constraints.maximumSize.width;
  const auto generation = fontGeneration();
  auto cached = slot ? std::atomic_load(slot)
                     : std::atomic_load(&surface->lastMeasurement);
  if (cached && cached->owner.lock() == surface &&
      cached->fonts == generation && cached->width == width &&
      cached->direction == constraints.layoutDirection &&
      cached->density == density &&
      cached->attributes.equalsForTextCache(attributes) &&
      (!needLines || cached->lines) &&
      (slot ? areAttributedStringsEquivalentDisplayWise(cached->text, text)
            : areAttributedStringsEquivalentLayoutWise(cached->text, text)))
    return cached;

  const std::weak_ptr<Surface> owner = surface;
  surface.reset();
  auto paragraph = layoutParagraph(text, width, attributes, ParagraphCache::Isolated);
  auto measured = std::make_shared<MeasuredParagraph>();
  measured->owner = owner;
  // Keep only layout inputs. A cached measurement must not own a Fabric
  // fragment's state, props or event emitter.
  for (const auto& fragment : text.getFragments()) {
    AttributedString::Fragment key;
    key.string = fragment.string;
    key.textAttributes = fragment.textAttributes;
    if (fragment.isAttachment())
      key.parentShadowView.layoutMetrics =
          fragment.parentShadowView.layoutMetrics;
    measured->text.appendFragment(std::move(key));
  }
  measured->attributes = attributes;
  measured->width = width;
  measured->direction = constraints.layoutDirection;
  measured->density = density;
  measured->fonts = generation;
  measured->baseline = paragraph->getAlphabeticBaseline();
  if (needLines) {
    auto* lines = &measured->lines.emplace();
    std::vector<para::LineMetrics> metrics;
    paragraph->getLineMetrics(metrics);
    const auto string = text.getString();
    // SkParagraph reports line boundaries in UTF-16, while RN stores UTF-8.
    std::vector<size_t> byteOffsets;
    SkUnicode::extractUtfConversionMapping(
        SkSpan<const char>(string.data(), string.size()),
        [&](size_t offset) { byteOffsets.push_back(offset); },
        [](size_t) {});
    lines->clear();
    lines->reserve(metrics.size());
    Float top = 0;
    for (const auto& line : metrics) {
      const auto start = byteOffsets.at(line.fStartIndex);
      const auto end = byteOffsets.at(line.fEndIncludingNewline);
      Float capHeight = 0, xHeight = 0;
      for (const auto& entry : line.fLineMetrics) {
        capHeight = std::max(
            capHeight,
            static_cast<Float>(entry.second.font_metrics.fCapHeight));
        xHeight = std::max(
            xHeight, static_cast<Float>(entry.second.font_metrics.fXHeight));
      }
      const auto height = static_cast<Float>(line.fHeight);
      const auto ascent = static_cast<Float>(line.fBaseline) - top;
      lines->emplace_back(
          string.substr(start, end - start),
          Rect{
              {static_cast<Float>(line.fLeft), top},
              {static_cast<Float>(line.fWidth), height}},
          height - ascent,
          capHeight,
          ascent,
          xHeight);
      top += height;
    }
  }
  auto& result = measured->measurement;
  result.size = {
      std::ceil(paragraph->getMaxIntrinsicWidth()),
      std::ceil(paragraph->getHeight())};
  // Keep attachment indices stable when a line limit truncates the paragraph.
  auto boxes = paragraph->getRectsForPlaceholders();
  for (const auto& fragment : text.getFragments()) {
    if (!fragment.isAttachment())
      continue;
    size_t index = result.attachments.size();
    if (index < boxes.size() && !boxes[index].rect.isEmpty()) {
      auto rect = boxes[index].rect;
      result.attachments.push_back(
          {{{rect.left(), rect.top()}, {rect.width(), rect.height()}}, false});
    } else {
      result.attachments.push_back({{}, true});
    }
  }
  measured->prepared = std::make_shared<PreparedParagraph>(width);
  measured->prepared->layout = std::move(paragraph);
  measured->prepared->shapedWith = generation;
  std::shared_ptr<const MeasuredParagraph> ready = std::move(measured);
  if (slot)
    std::atomic_store(slot, ready);
  else if (auto live = owner.lock())
    std::atomic_store(&live->lastMeasurement, ready);
  return ready;
}

std::optional<TextMeasurement> measure(
    SurfaceId id,
    const AttributedString& text,
    const ParagraphAttributes& attributes,
    const LayoutConstraints& constraints,
    LinesMeasurements* lines,
    Float density,
    ParagraphMeasurement* measurement,
    bool prepareLines) {
  auto measured = measureParagraph(
      id,
      text,
      attributes,
      constraints,
      density,
      prepareLines || lines,
      measurement);
  if (!measured)
    return std::nullopt;
  if (lines)
    *lines = *measured->lines;
  auto result = measured->measurement;
  result.size = constraints.clamp(result.size);
  return result;
}

std::optional<TextMeasurement> measure(
    SurfaceId id,
    const AttributedString& text,
    const ParagraphAttributes& attributes,
    const LayoutConstraints& constraints,
    LinesMeasurements* lines,
    Float density) {
  return measure(
      id, text, attributes, constraints, lines, density, nullptr, false);
}

Float baseline(
    SurfaceId id,
    const AttributedString& text,
    const ParagraphAttributes& attributes,
    const LayoutConstraints& constraints,
    Float density,
    ParagraphMeasurement* measurement,
    bool prepareLines) {
  auto measured = measureParagraph(
      id, text, attributes, constraints, density, prepareLines, measurement);
  return measured ? measured->baseline
                  : baseline(text, attributes, constraints.maximumSize.width);
}

std::optional<TextMeasurement> measure(
    SurfaceId id,
    const AttributedString& text,
    const ParagraphAttributes& attributes,
    const LayoutConstraints& constraints,
    LinesMeasurements* lines) {
  return measure(id, text, attributes, constraints, lines, 1);
}

Float baseline(
    SurfaceId id,
    const AttributedString& text,
    const ParagraphAttributes& attributes,
    const LayoutConstraints& constraints,
    Float density) {
  return baseline(id, text, attributes, constraints, density, nullptr, false);
}

Float baseline(
    const AttributedString& text,
    const ParagraphAttributes& attributes,
    Float width) {
  return layoutParagraph(text, width, attributes)->getAlphabeticBaseline();
}

static bool finishImage(
    SurfaceId id,
    Tag tag,
    uint64_t request,
    const DecodedImageHandle& image,
    const std::string& uri,
    bool reportFailure) {
  auto surface = registry.find(id);
  if (!surface)
    return true;
  {
    std::lock_guard lock(surface->mutex);
    auto it = surface->nodes.find(tag);
    if (it == surface->nodes.end() || it->second.request != request)
      return true;
    if (!image && !reportFailure)
      return false;
    auto& node = it->second;
    surface->invalidateFrames();
    if (node.image != image)
      node.imageBlur.reset();
    node.image = image;
    invalidateFilterLayers(*surface, node.parent);
    node.invalidatePaint(++surface->rasterRevision);
    const auto& emitter =
        static_cast<const ImageEventEmitter&>(*node.view.eventEmitter);
    if (image) {
      auto source = uri.empty() && node.view.state
          ? imageState(node.view).getImageSource()
          : ImageSource{};
      if (!uri.empty())
        source.uri = uri;
      source.size = {
          static_cast<Float>(image->pixels->width()),
          static_cast<Float>(image->pixels->height())};
      source.scale = 1;
      emitter.onLoad(source);
    } else {
      emitter.onError(ImageErrorInfo{.error = "Image could not be loaded"});
    }
    emitter.onLoadEnd();
  }
  surface->invalidate();
  return true;
}

bool tryReuseImage(
    SurfaceId id,
    Tag tag,
    uint64_t request,
    const DecodedImageHandle& image,
    const std::string& uri) {
  return finishImage(id, tag, request, image, uri, false);
}

DecodedImageHandle decodeImage(const void* rgba, int width, int height, size_t stride, float scale) {
  return detail::decodePixels(rgba, width, height, stride, scale, ImagePixelFormat::PremultipliedRGBA);
}

DecodedImageHandle completeImage(
    SurfaceId id, Tag tag, uint64_t request, const void* pixels, int width, int height,
    size_t stride, const std::string& uri, ImagePixelFormat format) {
  auto image = detail::decodePixels(pixels, width, height, stride, 1.f, format);
  finishImage(id, tag, request, image, uri, true);
  return image;
}

DecodedImageHandle completeImage(
    SurfaceId id,
    Tag tag,
    uint64_t request,
    const void* rgba,
    int width,
    int height,
    size_t stride,
    const std::string& uri,
    float scale) {
  auto image = decodeImage(rgba, width, height, stride, scale);
  finishImage(id, tag, request, image, uri, true);
  return image;
}

Tag nativeResponderHost(SurfaceId id, Tag tag) {
  auto surface = registry.find(id);
  if (!surface)
    return tag;
  std::lock_guard lock(surface->mutex);
  const auto& hosts = surface->platformTree.virtualHosts;
  auto host = hosts.find(tag);
  return host == hosts.end() ? tag : host->second;
}

bool isSceneNode(const ShadowView& view) {
  return view.componentHandle == ViewShadowNode::Handle() ||
      view.componentHandle == ScrollContentViewShadowNode::Handle() ||
      view.componentHandle == ParagraphShadowNode::Handle() || isScroll(view) ||
      isImage(view) || canvasState(view);
}

ComponentHandle virtualComponentHandle(SurfaceId id, Tag tag) {
  auto surface = registry.find(id);
  if (!surface)
    return {};
  std::lock_guard lock(surface->mutex);
  if (!surface->platformTree.virtualHosts.count(tag))
    return {};
  return surface->nodes.at(tag).view.componentHandle;
}

Props::Shared virtualProps(SurfaceId id, Tag tag) {
  auto surface = registry.find(id);
  if (!surface)
    return {};
  std::lock_guard lock(surface->mutex);
  auto node = surface->nodes.find(tag);
  if (node == surface->nodes.end() ||
      !surface->platformTree.virtualHosts.count(tag))
    return {};
  return node->second.view.props;
}

bool setVirtualProps(SurfaceId id, Tag tag, Props::Shared props) {
  auto surface = registry.find(id);
  if (!surface || !props)
    return false;
  {
    std::lock_guard lock(surface->mutex);
    auto node = surface->nodes.find(tag);
    if (node == surface->nodes.end() ||
        !surface->platformTree.virtualHosts.count(tag))
      return false;
    // Fabric props are immutable. Reapplying the same instance cannot change
    // local paint, native projection, or a filtered ancestor's pixels.
    if (node->second.view.props == props)
      return true;
    if (isScroll(node->second.view))
      surface->needsProjection = true;
    auto previous = node->second.view;
    node->second.view.props = std::move(props);
    updateContentFilter(*surface, node->second, node->second.view);
    const bool localPaint = localPropsChanged(previous, node->second.view);
    if (localPaint || placementChanged(previous, node->second.view))
      invalidateFilterLayers(*surface, node->second.parent);
    if (localPaint)
      node->second.invalidatePaint(++surface->rasterRevision);
    surface->invalidateFrames();
  }
  surface->invalidate();
  return true;
}

std::vector<int32_t> platformGeometry(SurfaceId id, float density) {
  std::vector<int32_t> result;
  if (auto s = registry.find(id)) {
    std::lock_guard lock(s->mutex);
    appendHostGeometry(s->nodes, id, id, density, true, result);
  }
  return result;
}

bool scrollTo(SurfaceId id, Tag tag, Point position, bool end, bool animated) {
  auto s = registry.find(id);
  if (!s)
    return false;
  ScrollNotifications notifications;
  {
    std::lock_guard lock(s->mutex);
    auto it = s->nodes.find(tag);
    if (it == s->nodes.end() || !isScroll(it->second.view) ||
        !s->platformTree.virtualHosts.count(tag))
      return false;
    auto& n = it->second;
    stopMomentum(*s, notifications);
    auto requested = isHorizontal(n) ? position.x : position.y;
    auto target =
        end ? maxOffset(n) : std::clamp(requested, Float{0}, maxOffset(n));
    s->animatedScrollTag = 0;
    if (animated && n.offset != target) {
      s->animatedScrollTag = tag;
      s->targetOffset = target;
      s->lastAnimationFrame = FrameClock::now();
    } else if (n.offset != target) {
      setScrollOffset(*s, n, target);
      notifications.add(n, 0, &ScrollViewEventEmitter::onScroll);
    }
  }
  notifications.dispatch();
  s->invalidate();
  return true;
}

std::vector<Tag> nativeContentHosts(SurfaceId id) {
  auto surface = registry.find(id);
  if (!surface)
    return {};
  std::lock_guard lock(surface->mutex);
  return surface->platformTree.contentHosts;
}

static bool mountTransaction(
    const MountingTransaction& transaction,
    ShadowViewMutationList& platformMutations,
    uint64_t* nativeTicket) {
  const auto initialSize = platformMutations.size();
  auto surface = registry.find(transaction.getSurfaceId());
  if (!surface)
    return false;
  ScrollNotifications notifications;
  PendingTouchCancel cancellation;
  std::vector<std::function<void()>> starts;
  std::vector<std::shared_ptr<ImageSubscription>> retired;
  {
    std::lock_guard lock(surface->mutex);
    const auto& mutations = transaction.getMutations();
    const auto& offsets = transaction.getMergedMutationOffsets();
    // Emit each commit's native changes under one scene lock and mount ticket.
    auto boundary = offsets.begin();
    for (size_t i = 0; i < mutations.size(); ++i) {
      if (boundary != offsets.end() && i == *boundary) {
        surface->flushPlatformProjection(transaction.getSurfaceId(), platformMutations);
        ++boundary;
      }
      const auto& m = mutations[i];
      if (m.mutatedViewIsVirtual())
        continue;
      if (m.type != ShadowViewMutation::Update) {
        surface->invalidateFrames();
        surface->needsProjection = true;
      }
      const auto& v = m.newChildShadowView;
      const bool reloadImage = (m.type == ShadowViewMutation::Create ||
                                m.type == ShadowViewMutation::Update) &&
          isImage(v) && imageRequestChanged(m.oldChildShadowView, v);
      switch (m.type) {
        case ShadowViewMutation::Create:
          surface->nodes[v.tag].view = v;
          adoptMeasuredParagraph(*surface, surface->nodes[v.tag]);
          surface->nodes[v.tag].sceneNode = isSceneNode(v);
          updateContentFilter(*surface, surface->nodes[v.tag], v);
          surface->nodes[v.tag].incarnation = ++surface->nextIncarnation;
          surface->nodes[v.tag].invalidatePaint(++surface->rasterRevision);
          break;
        case ShadowViewMutation::Update: {
          auto& node = surface->nodes.at(v.tag);
          // Scroll offsets are patched into each presented frame. A state-only
          // commit can change the scroll range without changing local pixels.
          const auto& previous = node.view;
          if (isScroll(v) && previous.componentHandle == v.componentHandle &&
              previous.componentName == v.componentName &&
              previous.traits.get() == v.traits.get() &&
              previous.props == v.props &&
              previous.eventEmitter == v.eventEmitter &&
              previous.layoutMetrics == v.layoutMetrics &&
              surface->platformTree.virtualHosts.count(v.tag)) {
            node.view.state = v.state;
            setScrollOffset(
                *surface,
                node,
                std::clamp(node.offset, Float{0}, maxOffset(node)));
            break;
          }
          surface->invalidateFrames();
          if (node.view.state != v.state ||
              previous.layoutMetrics.pointScaleFactor != v.layoutMetrics.pointScaleFactor ||
              previous.layoutMetrics.layoutDirection != v.layoutMetrics.layoutDirection)
            node.paragraph.reset();
          if (auto old =
                  dynamic_cast<const ViewProps*>(node.view.props.get())) {
            if (auto next = dynamic_cast<const ViewProps*>(v.props.get())) {
              if (old->transform != next->transform)
                node.animatedMatrix.reset();
              if (old->opacity != next->opacity)
                node.animatedOpacity.reset();
            }
          }
          // Origin is applied during composition. Moving the node preserves its
          // local pixels.
          auto previousLayout = node.view.layoutMetrics;
          previousLayout.frame.origin = v.layoutMetrics.frame.origin;
          const bool localPaint = previousLayout != v.layoutMetrics ||
              previous.componentHandle != v.componentHandle || reloadImage ||
              node.view.state != v.state || localPropsChanged(node.view, v);
          if (localPaint) {
            node.invalidatePaint(++surface->rasterRevision);
          }
          // Virtual nodes contribute only their host and accumulated origin to
          // the native tree. Their paint properties stay in the scene.
          if (!surface->needsProjection &&
              v.tag != transaction.getSurfaceId()) {
            surface->needsProjection =
                !surface->platformTree.virtualHosts.count(v.tag) ||
#ifdef __ANDROID__
                elevation(node.view) != elevation(v) ||
#endif
                node.view.componentHandle != v.componentHandle || isScroll(v) ||
                hostsChildrenSeparately(node.view) !=
                    hostsChildrenSeparately(v) ||
                (!node.children.empty() &&
                 node.view.layoutMetrics.frame.origin !=
                     v.layoutMetrics.frame.origin);
          }
          const bool sceneNode = isSceneNode(v);
          if (previous.props != v.props || node.sceneNode != sceneNode)
            updateContentFilter(*surface, node, v);
          if (localPaint || placementChanged(previous, v))
            invalidateFilterLayers(*surface, node.parent);
          if (node.sceneNode != sceneNode)
            surface->needsProjection = true;
          node.sceneNode = sceneNode;
          node.view = v;
          adoptMeasuredParagraph(*surface, node);
          if (v.tag == transaction.getSurfaceId())
            platformMutations.push_back(m);
          if (isScroll(v)) {
            setScrollOffset(
                *surface,
                node,
                std::clamp(node.offset, Float{0}, maxOffset(node)));
          }
          break;
        }
        case ShadowViewMutation::Insert: {
          auto& parent = surface->nodes.at(m.parentTag);
          auto& children = parent.children;
          invalidateFilterLayers(*surface, m.parentTag);
          children.insert(children.begin() + m.index, v.tag);
          surface->nodes.at(v.tag).parent = m.parentTag;
          break;
        }
        case ShadowViewMutation::Remove: {
          auto& parent = surface->nodes.at(m.parentTag);
          auto& children = parent.children;
          children.erase(children.begin() + m.index);
          invalidateFilterLayers(*surface, m.parentTag);
          surface->nodes.at(m.oldChildShadowView.tag).parent = 0;
          break;
        }
        case ShadowViewMutation::Delete:
          retireScrollTarget(*surface, m.oldChildShadowView.tag, notifications);
          if (surface->active.tag == m.oldChildShadowView.tag ||
              surface->active.scrollTag == m.oldChildShadowView.tag ||
              surface->active.owner == m.oldChildShadowView.tag ||
              surface->activeHost == m.oldChildShadowView.tag) {
            cancellation = std::move(surface->pendingTouchCancel);
            surface->activeHost.reset();
            surface->active = {};
          }
          retired.push_back(
              std::move(
                  surface->nodes.at(m.oldChildShadowView.tag).subscription));
          surface->recordedHits.erase(m.oldChildShadowView.tag);
          if (surface->nodes.at(m.oldChildShadowView.tag).contentFilter)
            --surface->filterCount;
          surface->nodes.erase(m.oldChildShadowView.tag);
          break;
      }
      if (reloadImage) {
        auto& node = surface->nodes.at(v.tag);
        retired.push_back(std::move(node.subscription));
        node.imageBlur.reset();
        node.image.reset();
        node.request = nextRequest++;
        if (hasImageRequest(v)) {
          node.subscription = std::make_shared<ImageSubscription>();
          auto weak = std::weak_ptr<ImageSubscription>(node.subscription);
          starts.emplace_back([surface, weak, v, request = node.request] {
            if (auto subscription = weak.lock()) {
              static_cast<const ImageEventEmitter&>(*v.eventEmitter)
                  .onLoadStart();
              subscription->cancel = surface->loadImage(v, request);
            }
          });
        }
      }
    }
    surface->flushPlatformProjection(transaction.getSurfaceId(), platformMutations);
    if (nativeTicket && platformMutations.size() != initialSize) {
      *nativeTicket = surface->issueNativeTicket();
    }
  }
  notifications.dispatch();
  cancellation.dispatch();
  retired.clear();
  for (auto& start : starts)
    start();
  surface->invalidate();
  return true;
}

bool mount(
    const MountingTransaction& transaction,
    ShadowViewMutationList& platformMutations) {
  return mountTransaction(transaction, platformMutations, nullptr);
}

bool mount(
    const MountingTransaction& transaction,
    ShadowViewMutationList& platformMutations,
    uint64_t& nativeTicket) {
  nativeTicket = 0;
  return mountTransaction(transaction, platformMutations, &nativeTicket);
}

bool acknowledgeNativeMount(SurfaceId id, uint64_t ticket) {
  auto surface = registry.find(id);
  if (!surface)
    return false;
  {
    std::lock_guard lock(surface->mutex);
    if (!surface->acknowledgeNativeTicket(ticket))
      return false;
  }
  surface->invalidate();
  return true;
}

std::vector<SemanticsNode> semantics(SurfaceId id, Tag host, bool includeNativeChildren) {
  std::vector<SemanticsNode> out;
  if (auto s = registry.find(id)) {
    std::lock_guard lock(s->mutex);
    auto it = s->nodes.find(host);
    if (it == s->nodes.end())
      return out;
    for (Tag tag : it->second.children)
      collectSemantics(
          s->nodes,
          tag,
          SkMatrix::I(),
          SkRect::MakeLTRB(
              -SK_ScalarMax, -SK_ScalarMax, SK_ScalarMax, SK_ScalarMax),
          false,
          host,
          SkMatrix::I(),
          false,
          includeNativeChildren,
          out);
  }
  return out;
}

bool performSemanticAction(SurfaceId id, Tag tag, int action) {
  auto s = registry.find(id);
  if (!s)
    return false;
  SharedViewEventEmitter emitter;
  bool tap = false;
  Point position{};
  {
    std::lock_guard lock(s->mutex);
    auto it = s->nodes.find(tag);
    if (it == s->nodes.end())
      return false;
    const auto& n = it->second;
    auto props = dynamic_cast<const ViewProps*>(n.view.props.get());
    if (!props ||
        (props->accessibilityState && props->accessibilityState->disabled))
      return false;
    if (action == Clickable) {
      if (!isActionable(n.view, *props))
        return false;
      emitter = std::dynamic_pointer_cast<const ViewEventEmitter>(
          n.view.eventEmitter);
      if (!emitter)
        return false;
      tap = props->onAccessibilityTap;
    } else {
      if (!isScroll(n.view) ||
          !static_cast<const ScrollViewProps&>(*props).scrollEnabled ||
          (action != ScrollForward && action != ScrollBackward))
        return false;
      auto size = n.view.layoutMetrics.frame.size;
      auto distance = isHorizontal(n) ? size.width : size.height;
      auto target = std::clamp(
          n.offset + (action == ScrollForward ? distance : -distance),
          Float{0},
          maxOffset(n));
      if (target == n.offset)
        return false;
      position = isHorizontal(n) ? Point{target, 0} : Point{0, target};
    }
  }
  if (!emitter)
    return scrollTo(id, tag, position, false, true);
  if (tap)
    emitter->onAccessibilityTap();
  else
    emitter->dispatchEvent("click");
  return true;
}

bool setPortal(SurfaceId id, Tag tag, bool redirected) {
  auto s = registry.find(id);
  if (!s)
    return false;
  std::lock_guard lock(s->mutex);
  auto it = s->nodes.find(tag);
  if (it == s->nodes.end())
    return false;
  if (s->platformTree.virtualHosts.count(tag))
    return false;
  redirected = redirected || it->second.requiresNativeHost;
  if (it->second.portal != redirected) {
    s->invalidateFrames();
    s->needsProjection = true;
  }
  it->second.portal = redirected;
  return redirected;
}

// Raster invalidations and scroll-state commits also clear the draw cache.
// Keep the recorded topology when neither target identity nor geometry changed.
static bool sameHitNode(const HitTree& tree, Tag tag, const HitNode& current) {
  const auto entry = tree.find(tag);
  if (entry == tree.end())
    return false;
  const auto& old = entry->second;
  const auto& a = old.view;
  const auto& b = current.view;
  return old.sceneNode == current.sceneNode && old.incarnation == current.incarnation &&
      a.componentHandle == b.componentHandle && a.props == b.props &&
      a.eventEmitter == b.eventEmitter && a.layoutMetrics == b.layoutMetrics &&
      (b.componentHandle != ParagraphShadowNode::Handle() ||
       (a.state == b.state && old.paragraph == current.paragraph)) &&
      old.portal == current.portal &&
      old.animatedMatrix == current.animatedMatrix &&
      old.paintChildren() == current.paintChildren() &&
      hostsChildrenSeparately(a) == hostsChildrenSeparately(b);
}

static std::vector<int32_t> buildSnapshotLocked(
    const std::shared_ptr<Surface>& s,
    bool animating,
    SurfaceId id,
    Tag host,
    float density,
    std::vector<int32_t>* embeddedGeometry,
    HitFrameHandle* hitFrame,
    FrameHandle* renderFrame) {
  auto it = s->nodes.find(host);
  if (it == s->nodes.end())
    return {};
  auto& cached = s->frames[host];
  auto& recorded = s->recordedHits[host];
  if (cached.entries.empty()) {
    FrameIndex index;
    cached.entries = buildFrame(s->nodes, it->second, &index);
    cached.scrollEntries = std::move(index.scrollEntries);
    bool reuse = recorded && recorded->nodes->size() == index.nodeCount &&
        sameHitNode(*recorded->nodes, host, it->second);
    for (size_t i = 1; reuse && i < cached.entries.size();
         i += frameEntryWords(cached.entries[i + 2])) {
      const auto tag = cached.entries[i + 1];
      reuse = sameHitNode(*recorded->nodes, tag, s->nodes.at(tag));
    }
    if (!reuse) {
      auto nodes = std::make_shared<HitTree>();
      nodes->reserve(index.nodeCount);
      auto copyNode = [&](Tag tag, HitNode& node) {
        if (node.view.componentHandle == ParagraphShadowNode::Handle() &&
            node.view.state)
          prepareParagraphSlot(node);
        auto& copy = nodes->emplace(tag, node).first->second;
        // Only inline text hit testing reads state from a recorded node.
        if (copy.view.componentHandle != ParagraphShadowNode::Handle())
          copy.view.state.reset();
      };
      copyNode(host, it->second);
      for (size_t i = 1; i < cached.entries.size();
           i += frameEntryWords(cached.entries[i + 2])) {
        const auto tag = cached.entries[i + 1];
        copyNode(tag, s->nodes.at(tag));
      }
      recorded = std::make_shared<RecordedHitFrame>(
          RecordedHitFrame{s, host, std::move(nodes), {{}, s->fonts}});
      for (auto i : cached.scrollEntries) {
        const auto tag = cached.entries[i + 1];
        recorded->geometry.scrollOffsets.emplace(tag, scrollOffset(s->nodes.at(tag)));
      }
    }
  }
  cached.entries.front() = animating ? 1 : 0;
  for (size_t i : cached.scrollEntries) {
    const auto& node = s->nodes.at(cached.entries[i + 1]);
    const auto offset = scrollOffset(node);
    if (recorded->geometry.scrollOffsets.at(node.view.tag) != offset) {
      // Retained frames share the node tree; only their scroll offsets diverge.
      if (recorded.use_count() != 1)
        recorded = std::make_shared<RecordedHitFrame>(*recorded);
      recorded->geometry.scrollOffsets.at(node.view.tag) = offset;
    }
    float x = offset.x, y = offset.y;
    std::memcpy(&cached.entries[i + 8], &x, sizeof(x));
    std::memcpy(&cached.entries[i + 9], &y, sizeof(y));
  }
  if (embeddedGeometry) {
    appendHostGeometry(s->nodes, id, host, density, false, *embeddedGeometry);
  }
  if (hitFrame)
    *hitFrame = recorded;
  if (renderFrame) {
    if (!cached.render || cached.render->generation != s->frameGeneration ||
        cached.render->nativeTicket != s->latestNativeTicket()) {
      cached.render = std::make_shared<RecordedFrame>(RecordedFrame{
          s, id, host, it->second.incarnation, s->frameGeneration,
          s->latestNativeTicket(), recorded->nodes});
    }
    *renderFrame = cached.render;
  }
  return cached.entries;
}

static std::vector<int32_t> snapshotFrame(
    SurfaceId id,
    Tag host,
    float density,
    std::vector<int32_t>* embeddedGeometry,
    HitFrameHandle* hitFrame = nullptr,
    FrameHandle* renderFrame = nullptr) {
  auto s = registry.find(id);
  if (!s)
    return {};
  ScrollNotifications notifications;
  std::vector<int32_t> entries;
  {
    std::lock_guard lock(s->mutex);
    refreshParagraphs(*s);
    // UIKit presents all content hosts on the surface's display link.
#ifdef __APPLE__
    const bool animating = host == id && advanceMomentum(*s, notifications);
#else
    const bool animating = advanceMomentum(*s, notifications);
#endif
    entries = buildSnapshotLocked(s, animating, id, host, density, embeddedGeometry, hitFrame, renderFrame);
  }
  notifications.dispatch();
  return entries;
}

// Accessibility focus may be requested between a mount and a display link.
// Reading element order must not publish new touch geometry or advance a fling.
std::vector<int32_t> accessibilityFrame(SurfaceId id, Tag host) {
  auto surface = registry.find(id);
  if (!surface)
    return {};
  std::lock_guard lock(surface->mutex);
  auto root = surface->nodes.find(host);
  if (root == surface->nodes.end())
    return {};
  return buildFrame(surface->nodes, root->second);
}

bool sameFrameScene(const FrameHandle& first, const FrameHandle& second) {
  if (!first || !second || first->surfaceId != second->surfaceId ||
      first->host != second->host ||
      first->hostIncarnation != second->hostIncarnation)
    return false;
  auto scene = first->surface.lock();
  auto other = second->surface.lock();
  return scene && scene == other &&
      scene->attached.load(std::memory_order_acquire);
}

std::vector<int32_t> frame(
    SurfaceId id,
    Tag host,
    float density,
    std::vector<int32_t>& embeddedGeometry,
    HitFrameHandle& hitFrame,
    FrameHandle& renderFrame) {
  hitFrame.reset();
  renderFrame.reset();
  embeddedGeometry.clear();
  return snapshotFrame(
      id, host, density, &embeddedGeometry, &hitFrame, &renderFrame);
}

FrameStatus frameStatus(SurfaceId id, Tag host, const FrameHandle& token) {
  if (!token || token->surfaceId != id || token->host != host)
    return FrameStatus::Invalid;
  auto scene = token->surface.lock();
  if (!scene)
    return FrameStatus::Retired;
  std::lock_guard lock(scene->mutex);
  return scene->frameStatus(*token);
}

std::vector<int32_t> frame(
    SurfaceId id,
    Tag host,
    HitFrameHandle& hitFrame,
    FrameHandle& renderFrame) {
  hitFrame.reset();
  renderFrame.reset();
  return snapshotFrame(id, host, 1, nullptr, &hitFrame, &renderFrame);
}

std::vector<int32_t> frame(SurfaceId id, Tag host, HitFrameHandle& hitFrame) {
  hitFrame.reset();
  return snapshotFrame(id, host, 1, nullptr, &hitFrame);
}

std::vector<int32_t> frame(SurfaceId id, Tag host) {
  return snapshotFrame(id, host, 1, nullptr);
}

std::vector<int32_t> frame(
    SurfaceId id,
    Tag host,
    float density,
    std::vector<int32_t>& embeddedGeometry) {
  embeddedGeometry.clear();
  return snapshotFrame(id, host, density, &embeddedGeometry);
}

std::vector<int32_t> frame(
    SurfaceId id,
    Tag host,
    float density,
    std::vector<int32_t>& embeddedGeometry,
    HitFrameHandle& hitFrame) {
  hitFrame.reset();
  embeddedGeometry.clear();
  return snapshotFrame(id, host, density, &embeddedGeometry, &hitFrame);
}

bool updateAnimated(SurfaceId id, Tag tag, float opacity, const float* matrix) {
  auto surface = registry.find(id);
  if (!surface)
    return false;
  {
    std::lock_guard lock(surface->mutex);
    auto it = surface->nodes.find(tag);
    if (it == surface->nodes.end() ||
        (!it->second.retainsGeometryHost &&
         !surface->platformTree.virtualHosts.count(tag)))
      return false;
    auto& node = it->second;
    bool changed = false;
    if (std::isfinite(opacity) && node.animatedOpacity != opacity) {
      node.animatedOpacity = opacity;
      changed = true;
    }
    if (matrix) {
      auto next = projectTransform(matrix);
      if (node.animatedMatrix != next) {
        node.animatedMatrix = next;
        changed = true;
      }
    }
    // Compare stored overrides, not resolved props: the first override still
    // establishes animation ownership even when its value matches the props.
    if (!changed)
      return true;
    invalidateFilterLayers(*surface, node.parent);
    surface->invalidateFrames();
  }
  surface->invalidate();
  return true;
}

bool isCurrentRasterRevision(SurfaceId id, Tag tag, int revision) {
  auto surface = registry.find(id);
  if (!surface)
    return false;
  std::lock_guard lock(surface->mutex);
  auto node = surface->nodes.find(tag);
  return node != surface->nodes.end() &&
      node->second.revision == static_cast<uint32_t>(revision);
}

template <typename Draw>
static bool withCurrentNode(
    SurfaceId id,
    Tag tag,
    int revision,
    Draw draw,
    const FrameHandle* frame = nullptr,
    const ScheduleImagePreparation* scheduleOverride = nullptr) {
  auto s = registry.find(id);
  if (!s)
    return false;
  const auto validFrame = [&](const Surface& scene) {
    if (!frame)
      return true; // Legacy entry point, not frame-aware.
    if (!*frame || (*frame)->surfaceId != id || (*frame)->host == tag)
      return false;
    auto owner = (*frame)->surface.lock();
    auto nodes = (*frame)->nodes.lock();
    return owner.get() == &scene && nodes && nodes->count(tag) &&
        scene.frameStatus(**frame) == FrameStatus::Current;
  };
  std::unique_lock lock(s->mutex);
  refreshParagraphs(*s);
  auto it = s->nodes.find(tag);
  if (!s->attached.load(std::memory_order_acquire) || !validFrame(*s) ||
      it == s->nodes.end() || static_cast<int>(it->second.revision) != revision)
    return false;
  ImagePreparationWalk walk(tag);
  auto job = walk.next(*s);
  if (!job)
    return draw(*s);
  const auto observer = s->imagePreparationObserver;
  const auto incarnation = it->second.incarnation;
  const std::weak_ptr<Surface> captured = s;
  const auto current = [&](const Surface& scene) {
    const auto it = scene.nodes.find(tag);
    return scene.attached.load(std::memory_order_acquire) &&
        validFrame(scene) && it != scene.nodes.end() &&
        it->second.incarnation == incarnation &&
        static_cast<int>(it->second.revision) == revision;
  };
  const auto stillCurrent = [&] {
    auto live = captured.lock();
    if (!live)
      return false;
    std::lock_guard lock(live->mutex);
    return current(*live);
  };
  const auto registered = [id, captured] { return registry.owns(id, captured); };
  const auto retired = [captured] {
    auto live = captured.lock();
    return !live || !live->attached.load(std::memory_order_acquire);
  };
  const auto& schedule = scheduleOverride ? *scheduleOverride : s->scheduleImagePreparation;
  if (frame && schedule) {
    if (!s->scheduledPreparation.expired())
      return false;
    auto ticket = std::make_shared<QueuedImagePreparation>();
    if (!admitImagePreparation(*s))
      return false;
    ticket->queued = true;
    s->scheduledPreparation = ticket;
    lock.unlock();
    // Keep the scene and image weak. A replaced image can disappear before the
    // executor runs, and a removed surface never receives the finished pixels.
    schedule([registered, captured, weakJob = std::weak_ptr(job), retired, observer, ticket] {
      if (!ticket->queued.exchange(false))
        return;
      {
        auto finish = folly::makeGuard([&] {
          if (auto live = captured.lock()) {
            std::lock_guard sceneLock(live->mutex);
            live->scheduledPreparation.reset();
          }
          finishImagePreparation();
        });
        if (auto pending = weakJob.lock(); pending && !retired())
          pending->prepare(registered, [&] { return !retired(); }, retired, observer);
      }
      if (auto live = captured.lock(); live && live->attached.load(std::memory_order_acquire))
        live->invalidate();
    });
    return false;
  }
  do {
    const auto generation = s->frameGeneration;
    lock = {};
    if (!admitImagePreparation(*s))
      return false;
    {
      auto finish = folly::makeGuard(finishImagePreparation);
      s.reset();
      if (!job->prepare(registered, stillCurrent, retired, observer))
        return false;
    }
    s = captured.lock();
    if (!s)
      return false;
    lock = std::unique_lock(s->mutex);
    if (!current(*s))
      return false;
    // Child indices are meaningful only in the generation they came from.
    if (generation != s->frameGeneration)
      walk = ImagePreparationWalk(tag);
    job = walk.next(*s);
    if (!job) {
      // A trim while this walk was unlocked may have released a previously
      // prepared sibling. Finish it before painting into the caller's buffer.
      walk = ImagePreparationWalk(tag);
      job = walk.next(*s);
    }
  } while (job);
  return draw(*s);
}

bool prepareFrameImages(
    SurfaceId id, Tag tag, int revision, const FrameHandle& frame,
    const ScheduleImagePreparation& schedule) {
  return withCurrentNode(id, tag, revision, [](Surface&) { return true; }, &frame, &schedule);
}

// Each recorded path has known bounds. CanvasState clips to the content
// frame, which can differ from the layout box used for borders and shadows.
template <typename PrepareCanvas>
static bool drawCurrentNode(
    SurfaceId id,
    Tag tag,
    int revision,
    SkCanvas& canvas,
    PrepareCanvas prepareCanvas,
    const FrameHandle* frame) {
  detail::RenderRecord record;
  std::function<void(uint32_t)> observer;
  const bool accepted = withCurrentNode(
      id,
      tag,
      revision,
      [&](Surface& scene) {
        auto& node = scene.nodes.at(tag);
        const bool filtered = node.hasFilterLayer();
        const bool recordedCanvas = canvasState(node.view) != nullptr;
        if (!node.image && !filtered && !recordedCanvas) {
          prepareCanvas(canvas);
          paintLayer(scene, tag, canvas);
          return true;
        }
        if (!node.renderRecord || node.recordedWithFilter != filtered) {
          auto size = node.view.layoutMetrics.frame.size;
          auto bounds = SkRect::MakeWH(size.width, size.height);
          if (auto props =
                  dynamic_cast<const ViewProps*>(node.view.props.get()))
            extendShadowBounds(*props, bounds);
          if (recordedCanvas && !filtered) {
            const auto content = node.view.layoutMetrics.getContentFrame();
            bounds.join(SkRect::MakeXYWH(
                content.origin.x,
                content.origin.y,
                content.size.width,
                content.size.height));
          }
          node.renderRecord = detail::recordLayer(
              bounds, [&](SkCanvas& recording) { paintLayer(scene, tag, recording); });
          node.recordedWithFilter = filtered;
        }
        record = node.renderRecord;
        observer = scene.replayObserver;
        return true;
      },
      frame);
  if (!accepted || !record)
    return accepted;
  if (observer)
    observer(record->getGenerationID());
  prepareCanvas(canvas);
  record->draw(&canvas);
  return !frame ||
      frameStatus(id, (*frame)->host, *frame) == FrameStatus::Current;
}

bool drawNode(SurfaceId id, Tag tag, int revision, SkCanvas& canvas) {
  return drawCurrentNode(id, tag, revision, canvas, [](SkCanvas&) {}, nullptr);
}

bool drawNode(
    SurfaceId id,
    Tag tag,
    int revision,
    SkCanvas& canvas,
    const FrameHandle& frame) {
  return drawCurrentNode(id, tag, revision, canvas, [](SkCanvas&) {}, &frame);
}

static bool rasterNodeImpl(
    SurfaceId id,
    Tag tag,
    int revision,
    void* rgba,
    int width,
    int height,
    size_t rowBytes,
    float scale,
    int left,
    int top,
    const FrameHandle* frame) {
  if (!validRasterOrigin(left, top))
    return false;
  // Validate the caller-owned destination before starting expensive work.
  // Creating this wrapper does not write any pixels; clearing stays in draw.
  auto target = SkSurfaces::WrapPixels(
      SkImageInfo::Make(
          width, height, kRGBA_8888_SkColorType, kPremul_SkAlphaType),
      rgba,
      rowBytes);
  if (!target)
    return false;
  return drawCurrentNode(
      id,
      tag,
      revision,
      *target->getCanvas(),
      [&](SkCanvas& canvas) {
        canvas.clear(SK_ColorTRANSPARENT);
        canvas.translate(-left, -top);
        canvas.scale(scale, scale);
      },
      frame);
}

bool rasterNode(
    SurfaceId id,
    Tag tag,
    int revision,
    void* rgba,
    int width,
    int height,
    size_t rowBytes,
    float scale,
    int left,
    int top) {
  return rasterNodeImpl(
      id,
      tag,
      revision,
      rgba,
      width,
      height,
      rowBytes,
      scale,
      left,
      top,
      nullptr);
}

bool rasterNode(
    SurfaceId id,
    Tag tag,
    int revision,
    void* rgba,
    int width,
    int height,
    size_t rowBytes,
    float scale,
    int left,
    int top,
    const FrameHandle& frame) {
  return rasterNodeImpl(
      id,
      tag,
      revision,
      rgba,
      width,
      height,
      rowBytes,
      scale,
      left,
      top,
      &frame);
}

TouchResult touch(
    SurfaceId id,
    Tag host,
    TouchPhase phase,
    Point page,
    Point screen,
    double milliseconds,
    bool observeEmbeddedScroll) {
  return touch(
      id, host, phase, page, screen, milliseconds, observeEmbeddedScroll, {});
}

TouchResult touch(
    SurfaceId id,
    Tag host,
    TouchPhase phase,
    Point page,
    Point screen,
    double milliseconds,
    bool observeEmbeddedScroll,
    const HitFrameHandle& hitFrame) {
  return touch(
      id,
      host,
      phase,
      page,
      screen,
      milliseconds,
      observeEmbeddedScroll,
      hitFrame,
      page);
}

TouchResult touch(
    SurfaceId id,
    Tag host,
    TouchPhase phase,
    Point page,
    Point screen,
    double milliseconds,
    bool observeEmbeddedScroll,
    const HitFrameHandle& hitFrame,
    Point eventPage) {
  auto surface = registry.find(id);
  if (!surface)
    return TouchResult::Ignored;
  return dispatchTouch(*surface, host, phase, page, screen, milliseconds, observeEmbeddedScroll, hitFrame, eventPage);
}
} // namespace facebook::react::skia
#endif
