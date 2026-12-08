/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <algorithm>
#include <array>
#include <atomic>
#include <span>
#include <utility>

#include <react/common/mapbuffer/JReadableMapBuffer.h>
#include <react/debug/react_native_assert.h>
#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/jni/NativeArray.h>
#include <react/renderer/attributedstring/conversions.h>
#include <react/renderer/core/conversions.h>
#include <react/renderer/mapbuffer/MapBuffer.h>
#include <react/renderer/mapbuffer/MapBufferBuilder.h>
#include <react/renderer/telemetry/TransactionTelemetry.h>
#include <react/renderer/textlayoutmanager/TextLayoutManager.h>
#include <react/renderer/textlayoutmanager/TextLayoutManagerExtended.h>

namespace facebook::react {

static_assert(TextLayoutManagerExtended::supportsLineMeasurement());
static_assert(TextLayoutManagerExtended::supportsPreparedTextLayout());

namespace {

jni::local_ref<jni::JArrayInt> makeReactTagsArray(
    const AttributedString& attributedString) {
  const auto& fragments = attributedString.getFragments();
  constexpr size_t kInlineTagCapacity = 8;
  std::array<int, kInlineTagCapacity> inlineTags{};
  std::vector<int> heapTags;
  std::span<int> tagSpan{inlineTags};
  if (fragments.size() > kInlineTagCapacity) {
    heapTags.resize(fragments.size());
    tagSpan = heapTags;
  }
  for (size_t i = 0; i < fragments.size(); i++) {
    tagSpan[i] = fragments[i].parentShadowView.tag;
  }

  auto javaReactTags = jni::JArrayInt::newArray(fragments.size());
  javaReactTags->setRegion(
      0, static_cast<jsize>(fragments.size()), tagSpan.data());
  return javaReactTags;
}

TextMeasurement parseMeasurementsArray(
    jni::alias_ref<jni::JArrayFloat> measurementsArr) {
  react_native_assert(measurementsArr != nullptr);
  auto measurements = measurementsArr->getRegion(
      0, static_cast<jsize>(measurementsArr->size()));

  react_native_assert(measurementsArr->size() >= 2);
  react_native_assert((measurementsArr->size() - 2) % 4 == 0);

  TextMeasurement textMeasurement;
  textMeasurement.size.width = measurements[0];
  textMeasurement.size.height = measurements[1];

  if (measurementsArr->size() > 2) {
    textMeasurement.attachments.reserve((measurementsArr->size() - 2) / 4);
    for (size_t i = 2; i < measurementsArr->size(); i += 4) {
      auto top = measurements[i];
      auto left = measurements[i + 1];
      auto width = measurements[i + 2];
      auto height = measurements[i + 3];

      if (std::isnan(top) || std::isnan(left)) {
        textMeasurement.attachments.push_back(
            TextMeasurement::Attachment{.frame = Rect{}, .isClipped = true});
      } else {
        textMeasurement.attachments.push_back(
            TextMeasurement::Attachment{
                .frame =
                    {.origin = {.x = left, .y = top},
                     .size = {.width = width, .height = height}},
                .isClipped = false});
      }
    }
  }

  return textMeasurement;
}

int countAttachments(const AttributedString& attributedString) {
  int count = 0;

  for (const auto& fragment : attributedString.getFragments()) {
    if (fragment.isAttachment()) {
      count++;
    }
  }

  return count;
}

Size measureText(
    const std::shared_ptr<const ContextContainer>& contextContainer,
    MapBuffer attributedString,
    MapBuffer paragraphAttributes,
    float minWidth,
    float maxWidth,
    float minHeight,
    float maxHeight,
    jfloatArray attachmentPositions) {
  auto fabricUIManager =
      contextContainer->at<jni::alias_ref<jobject>>("FabricUIManager");

  static auto measure =
      jni::findClassStatic("com/facebook/react/fabric/FabricUIManager")
          ->getMethod<jlong(
              JReadableMapBuffer::javaobject,
              JReadableMapBuffer::javaobject,
              jfloat,
              jfloat,
              jfloat,
              jfloat,
              jfloatArray)>("measureText");

  auto attributedStringBuffer =
      JReadableMapBuffer::createWithContents(std::move(attributedString));
  auto paragraphAttributesBuffer =
      JReadableMapBuffer::createWithContents(std::move(paragraphAttributes));

  return yogaMeassureToSize(measure(
      fabricUIManager,
      attributedStringBuffer.get(),
      paragraphAttributesBuffer.get(),
      minWidth,
      maxWidth,
      minHeight,
      maxHeight,
      attachmentPositions));
}

TextMeasurement doMeasure(
    const std::shared_ptr<const ContextContainer>& contextContainer,
    const AttributedString& attributedString,
    const ParagraphAttributes& paragraphAttributes,
    const TextLayoutContext& layoutContext,
    const LayoutConstraints& layoutConstraints) {
  const int attachmentCount = countAttachments(attributedString);
  auto env = jni::Environment::current();
  auto attachmentPositions = env->NewFloatArray(attachmentCount * 2);

  auto minimumSize = layoutConstraints.minimumSize;
  auto maximumSize = layoutConstraints.maximumSize;

  // We assume max height will have no effect on measurement, so we override it
  // with a constant value with no constraints, to enable cache reuse later down
  // in the stack.
  // TODO: This is suss, and not at the right layer
  maximumSize.height = std::numeric_limits<Float>::infinity();

  auto attributedStringMap = toMapBuffer(attributedString);
  auto paragraphAttributesMap = toMapBuffer(paragraphAttributes);

  auto size = measureText(
      contextContainer,
      std::move(attributedStringMap),
      std::move(paragraphAttributesMap),
      minimumSize.width,
      maximumSize.width,
      minimumSize.height,
      maximumSize.height,
      attachmentPositions);

  jfloat* attachmentDataElements =
      env->GetFloatArrayElements(attachmentPositions, nullptr /*isCopy*/);
  std::span<float> attachmentData{
      attachmentDataElements, static_cast<size_t>(attachmentCount * 2)};

  auto attachments = TextMeasurement::Attachments{};
  if (attachmentCount > 0) {
    for (const auto& fragment : attributedString.getFragments()) {
      if (fragment.isAttachment()) {
        float top = attachmentData[attachments.size() * 2];
        float left = attachmentData[attachments.size() * 2 + 1];
        if (std::isnan(top) || std::isnan(left)) {
          attachments.push_back(
              TextMeasurement::Attachment{.frame = Rect{}, .isClipped = true});
        } else {
          float width =
              fragment.parentShadowView.layoutMetrics.frame.size.width;
          float height =
              fragment.parentShadowView.layoutMetrics.frame.size.height;

          auto rect = facebook::react::Rect{
              .origin = {.x = left, .y = top},
              .size = facebook::react::Size{.width = width, .height = height}};
          attachments.push_back(
              TextMeasurement::Attachment{.frame = rect, .isClipped = false});
        }
      }
    }
  }

  // Clean up allocated ref
  env->ReleaseFloatArrayElements(
      attachmentPositions, attachmentDataElements, JNI_ABORT);
  env->DeleteLocalRef(attachmentPositions);

  return TextMeasurement{.size = size, .attachments = attachments};
}

} // namespace

TextLayoutManager::TextLayoutManager(
    const std::shared_ptr<const ContextContainer>& contextContainer)
    : contextContainer_(std::move(contextContainer)),
      textMeasureCache_(kSimpleThreadSafeCacheSizeCap),
      lineMeasureCache_(kSimpleThreadSafeCacheSizeCap),
      preparedTextCache_(
          ReactNativeFeatureFlags::useJavaPreparedLayoutCacheAndroid()
              ? 0
              : static_cast<size_t>(std::max(
                    0.0,
                    ReactNativeFeatureFlags::preparedTextCacheSize()))),
      javaPreparedTextCache_(
          ReactNativeFeatureFlags::useJavaPreparedLayoutCacheAndroid()
              ? static_cast<size_t>(std::max(
                    0.0,
                    ReactNativeFeatureFlags::preparedTextCacheSize()))
              : 0),
      pendingReleaseQueue_(
          std::make_shared<PreparedTextLayout::PendingReleaseQueue>()) {}

TextMeasurement TextLayoutManager::measure(
    const AttributedStringBox& attributedStringBox,
    const ParagraphAttributes& paragraphAttributes,
    const TextLayoutContext& layoutContext,
    const LayoutConstraints& layoutConstraints) const {
  auto& attributedString = attributedStringBox.getValue();

  auto measureText = [&]() {
    auto telemetry = TransactionTelemetry::threadLocalTelemetry();
    if (telemetry != nullptr) {
      telemetry->willMeasureText();
    }

    auto measurement = doMeasure(
        contextContainer_,
        attributedString,
        paragraphAttributes,
        layoutContext,
        layoutConstraints);

    if (telemetry != nullptr) {
      telemetry->didMeasureText();
    }

    return measurement;
  };

  auto measurement =
      (ReactNativeFeatureFlags::disableTextLayoutManagerCacheAndroid() ||
       ReactNativeFeatureFlags::enablePreparedTextLayout())
      ? measureText()
      : textMeasureCache_.get(
            {.attributedString = attributedString,
             .paragraphAttributes = paragraphAttributes,
             .layoutConstraints = layoutConstraints,
             .pointScaleFactor = layoutContext.pointScaleFactor},
            std::move(measureText));

  measurement.size = layoutConstraints.clamp(measurement.size);
  return measurement;
}

TextMeasurement TextLayoutManager::measureCachedSpannableById(
    int64_t cacheId,
    const ParagraphAttributes& paragraphAttributes,
    const TextLayoutContext& layoutContext,
    const LayoutConstraints& layoutConstraints) const {
  auto env = jni::Environment::current();
  auto attachmentPositions = env->NewFloatArray(0);
  auto minimumSize = layoutConstraints.minimumSize;
  auto maximumSize = layoutConstraints.maximumSize;

  auto localDataBuilder = MapBufferBuilder();

  // TODO: this is always sourced from an int, and Java expects an int
  localDataBuilder.putInt(AS_KEY_CACHE_ID, static_cast<int32_t>(cacheId));

  auto size = measureText(
      contextContainer_,
      localDataBuilder.build(),
      toMapBuffer(paragraphAttributes),
      minimumSize.width,
      maximumSize.width,
      minimumSize.height,
      maximumSize.height,
      attachmentPositions);

  // Clean up allocated ref - it still takes up space in the JNI ref table even
  // though it's 0 length
  env->DeleteLocalRef(attachmentPositions);

  // TODO: currently we do not support attachments for cached IDs - should we?
  auto attachments = TextMeasurement::Attachments{};

  return TextMeasurement{.size = size, .attachments = attachments};
}

LinesMeasurements TextLayoutManager::measureLines(
    const AttributedStringBox& attributedStringBox,
    const ParagraphAttributes& paragraphAttributes,
    const Size& size) const {
  react_native_assert(
      attributedStringBox.getMode() == AttributedStringBox::Mode::Value);
  const auto& attributedString = attributedStringBox.getValue();

  auto doMeasureLines = [&]() {
    auto fabricUIManager =
        contextContainer_->at<jni::alias_ref<jobject>>("FabricUIManager");
    static auto measureLines =
        jni::findClassStatic("com/facebook/react/fabric/FabricUIManager")
            ->getMethod<NativeArray::javaobject(
                JReadableMapBuffer::javaobject,
                JReadableMapBuffer::javaobject,
                jfloat,
                jfloat)>("measureLines");

    auto attributedStringMB =
        JReadableMapBuffer::createWithContents(toMapBuffer(attributedString));
    auto paragraphAttributesMB = JReadableMapBuffer::createWithContents(
        toMapBuffer(paragraphAttributes));

    auto array = measureLines(
        fabricUIManager,
        attributedStringMB.get(),
        paragraphAttributesMB.get(),
        size.width,
        size.height);

    auto dynamicArray = cthis(array)->consume();
    LinesMeasurements lineMeasurements;
    lineMeasurements.reserve(dynamicArray.size());

    for (const auto& data : dynamicArray) {
      lineMeasurements.emplace_back(data);
    }

    // Explicitly release smart pointers to free up space faster in JNI
    // tables
    attributedStringMB.reset();
    paragraphAttributesMB.reset();

    return lineMeasurements;
  };

  return ReactNativeFeatureFlags::disableTextLayoutManagerCacheAndroid()
      ? doMeasureLines()
      : lineMeasureCache_.get(
            {.attributedString = attributedString,
             .paragraphAttributes = paragraphAttributes,
             .size = size},
            std::move(doMeasureLines));
}

jni::local_ref<jni::JArrayLong> TextLayoutManager::drainPendingEvictions()
    const {
  if (!pendingReleaseQueue_->hasPending.load(std::memory_order_acquire)) {
    return nullptr;
  }

  std::vector<int64_t> ids;
  {
    std::lock_guard<std::mutex> lock(pendingReleaseQueue_->mutex);
    if (pendingReleaseQueue_->ids.empty()) {
      pendingReleaseQueue_->hasPending.store(false, std::memory_order_release);
      return nullptr;
    }
    ids.swap(pendingReleaseQueue_->ids);
    pendingReleaseQueue_->hasPending.store(false, std::memory_order_release);
  }

  static_assert(sizeof(int64_t) == sizeof(jlong));
  auto javaIds = jni::JArrayLong::newArray(ids.size());
  javaIds->setRegion(
      0,
      static_cast<jsize>(ids.size()),
      reinterpret_cast<const jlong*>(ids.data()));
  return javaIds;
}

TextLayoutManager::PreparedTextLayout TextLayoutManager::prepareLayout(
    const AttributedString& attributedString,
    const ParagraphAttributes& paragraphAttributes,
    const TextLayoutContext& layoutContext,
    const LayoutConstraints& layoutConstraints) const {
  if (ReactNativeFeatureFlags::useJavaPreparedLayoutCacheAndroid()) {
    static auto prepareAndMeasureTextLayoutToCache =
        jni::findClassStatic("com/facebook/react/fabric/FabricUIManager")
            ->getMethod<jni::JArrayFloat(
                jlong,
                JReadableMapBuffer::javaobject,
                JReadableMapBuffer::javaobject,
                jfloat,
                jfloat,
                jfloat,
                jfloat,
                jlongArray)>("prepareAndMeasureTextLayoutToCache");

    static std::atomic<int64_t> nextPreparedLayoutCacheId{0};

    const auto [key, preparedText] = javaPreparedTextCache_.getOrCreate(
        attributedString,
        paragraphAttributes,
        layoutConstraints,
        layoutContext.pointScaleFactor,
        [&]() {
          auto fabricUIManager =
              contextContainer_->at<jni::alias_ref<jobject>>("FabricUIManager");
          auto attributedStringMB = JReadableMapBuffer::createWithContents(
              toMapBuffer(attributedString));
          auto paragraphAttributesMB = JReadableMapBuffer::createWithContents(
              toMapBuffer(paragraphAttributes));
          auto evictIds = drainPendingEvictions();

          auto minimumSize = layoutConstraints.minimumSize;
          auto maximumSize = layoutConstraints.maximumSize;
          const auto cacheId = nextPreparedLayoutCacheId.fetch_add(
                                   1, std::memory_order_relaxed) +
              1;
          auto measurementsArr = prepareAndMeasureTextLayoutToCache(
              fabricUIManager,
              cacheId,
              attributedStringMB.get(),
              paragraphAttributesMB.get(),
              minimumSize.width,
              maximumSize.width,
              minimumSize.height,
              maximumSize.height,
              evictIds.get());
          return PreparedTextLayout{
              cacheId,
              layoutConstraints,
              parseMeasurementsArray(measurementsArr),
              pendingReleaseQueue_};
        });

    const auto& fragments = attributedString.getFragments();
    const auto& cacheKeyFragments = key->attributedString.getFragments();
    for (size_t i = 0; i < fragments.size(); i++) {
      if (fragments[i].parentShadowView.tag !=
          cacheKeyFragments[i].parentShadowView.tag) {
        return preparedText.withDivergentReactTags();
      }
    }
    return preparedText;
  }

  static auto prepareTextLayout =
      jni::findClassStatic("com/facebook/react/fabric/FabricUIManager")
          ->getMethod<JPreparedLayout::javaobject(
              JReadableMapBuffer::javaobject,
              JReadableMapBuffer::javaobject,
              jfloat,
              jfloat,
              jfloat,
              jfloat)>("prepareTextLayout");

  static auto reusePreparedLayoutWithNewReactTags =
      jni::findClassStatic("com/facebook/react/fabric/FabricUIManager")
          ->getMethod<JPreparedLayout::javaobject(
              JPreparedLayout::javaobject, jintArray)>(
              "reusePreparedLayoutWithNewReactTags");

  const auto [key, preparedText] = preparedTextCache_.getWithKey(
      {.attributedString = attributedString,
       .paragraphAttributes = paragraphAttributes,
       .layoutConstraints = layoutConstraints,
       .pointScaleFactor = layoutContext.pointScaleFactor},
      [&]() {
        auto fabricUIManager =
            contextContainer_->at<jni::alias_ref<jobject>>("FabricUIManager");
        auto attributedStringMB = JReadableMapBuffer::createWithContents(
            toMapBuffer(attributedString));
        auto paragraphAttributesMB = JReadableMapBuffer::createWithContents(
            toMapBuffer(paragraphAttributes));

        auto minimumSize = layoutConstraints.minimumSize;
        auto maximumSize = layoutConstraints.maximumSize;

        return PreparedTextLayout{jni::make_global(prepareTextLayout(
            fabricUIManager,
            attributedStringMB.get(),
            paragraphAttributesMB.get(),
            minimumSize.width,
            maximumSize.width,
            minimumSize.height,
            maximumSize.height))};
      });

  // PreparedTextCacheKey allows equality of layouts which are the same
  // display-wise, but ShadowView fragments (and thus react tags) may have
  // changed.
  const auto& fragments = attributedString.getFragments();
  const auto& cacheKeyFragments = key->attributedString.getFragments();
  bool needsNewReactTags = [&] {
    for (size_t i = 0; i < fragments.size(); i++) {
      if (fragments[i].parentShadowView.tag !=
          cacheKeyFragments[i].parentShadowView.tag) {
        return true;
      }
    }
    return false;
  }();

  if (needsNewReactTags) {
    if (ReactNativeFeatureFlags::deferPreparedLayoutReactTagsToMountAndroid()) {
      return preparedText->withDivergentReactTags();
    }

    auto javaReactTags = makeReactTagsArray(attributedString);

    auto fabricUIManager =
        contextContainer_->at<jni::alias_ref<jobject>>("FabricUIManager");
    return PreparedTextLayout{
        jni::make_global(reusePreparedLayoutWithNewReactTags(
            fabricUIManager, preparedText->get(), javaReactTags.get()))};
  } else {
    return PreparedTextLayout{*preparedText};
  }
}

TextMeasurement TextLayoutManager::measurePreparedLayout(
    const PreparedTextLayout& preparedLayout,
    const TextLayoutContext& /*layoutContext*/,
    const LayoutConstraints& layoutConstraints) const {
  if (const auto* cached =
          preparedLayout.cachedMeasurementFor(layoutConstraints)) {
    return *cached;
  }

  auto fabricUIManager =
      contextContainer_->at<jni::alias_ref<jobject>>("FabricUIManager");

  auto minimumSize = layoutConstraints.minimumSize;
  auto maximumSize = layoutConstraints.maximumSize;

  if (preparedLayout.isCachedInJava()) {
    static auto measurePreparedLayoutById =
        jni::findClassStatic("com/facebook/react/fabric/FabricUIManager")
            ->getMethod<jni::JArrayFloat(
                jlong, jfloat, jfloat, jfloat, jfloat)>(
                "measurePreparedLayoutById");

    auto measurementsArr = measurePreparedLayoutById(
        fabricUIManager,
        preparedLayout.cacheId(),
        minimumSize.width,
        maximumSize.width,
        minimumSize.height,
        maximumSize.height);
    if (measurementsArr == nullptr) {
      return {};
    }
    return parseMeasurementsArray(measurementsArr);
  }

  static auto measurePreparedLayout =
      jni::findClassStatic("com/facebook/react/fabric/FabricUIManager")
          ->getMethod<jni::JArrayFloat(
              JPreparedLayout::javaobject, jfloat, jfloat, jfloat, jfloat)>(
              "measurePreparedLayout");

  auto measurementsArr = measurePreparedLayout(
      fabricUIManager,
      preparedLayout.get(),
      minimumSize.width,
      maximumSize.width,
      minimumSize.height,
      maximumSize.height);
  return parseMeasurementsArray(measurementsArr);
}

jni::local_ref<JPreparedLayout>
TextLayoutManager::resolvePreparedLayoutForMount(
    const PreparedTextLayout& preparedLayout,
    const AttributedString& attributedString) const {
  auto fabricUIManager =
      contextContainer_->at<jni::alias_ref<jobject>>("FabricUIManager");

  static auto getPreparedLayoutFromCache =
      jni::findClassStatic("com/facebook/react/fabric/FabricUIManager")
          ->getMethod<JPreparedLayout::javaobject(
              jlong, jintArray, jlongArray)>("getPreparedLayoutFromCache");

  jni::local_ref<jni::JArrayInt> javaReactTags;
  if (preparedLayout.hasDivergentReactTags()) {
    javaReactTags = makeReactTagsArray(attributedString);
  }
  auto evictIds = drainPendingEvictions();

  return getPreparedLayoutFromCache(
      fabricUIManager,
      preparedLayout.cacheId(),
      javaReactTags.get(),
      evictIds.get());
}

} // namespace facebook::react
