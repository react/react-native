/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/renderer/components/image/ImageProps.h>
#include <react/renderer/components/image/conversions.h>
#ifdef RN_SERIALIZABLE_STATE
#include <react/renderer/components/view/DynamicPropsSink.h>
#include <react/renderer/core/BinaryPropsWriter.h>
#include <react/renderer/core/graphicsConversions.h>
#endif
#include <react/renderer/core/propsConversions.h>
#include <react/renderer/debug/debugStringConvertibleUtils.h>
#include <react/renderer/graphics/Color.h>

#include <algorithm>
#include <tuple>

namespace facebook::react {

ImageProps::ImageProps(
    const PropsParserContext& context,
    const ImageProps& sourceProps,
    const RawProps& rawProps)
    : ViewProps(context, sourceProps, rawProps),
      sources(
          convertRawProp(context, rawProps, "source", sourceProps.sources, {})),
      defaultSource(convertRawProp(
          context,
          rawProps,
          "defaultSource",
          sourceProps.defaultSource,
          {})),
      // The wire name of this prop is "loadingIndicatorSrc"
      // (ImageViewNativeComponent.js / the Android @ReactProp setter);
      // "loadingIndicatorSource" is only the JS-facing <Image> prop that
      // Image.android.js translates.
      loadingIndicatorSource(convertRawProp(
          context,
          rawProps,
          "loadingIndicatorSrc",
          sourceProps.loadingIndicatorSource,
          {})),
      resizeMode(convertRawProp(
          context,
          rawProps,
          "resizeMode",
          sourceProps.resizeMode,
          ImageResizeMode::Cover)),
      blurRadius(convertRawProp(
          context,
          rawProps,
          "blurRadius",
          sourceProps.blurRadius,
          {})),
      capInsets(convertRawProp(
          context,
          rawProps,
          "capInsets",
          sourceProps.capInsets,
          {})),
      tintColor(convertRawProp(
          context,
          rawProps,
          "tintColor",
          sourceProps.tintColor,
          {})),
      internal_analyticTag(convertRawProp(
          context,
          rawProps,
          "internal_analyticTag",
          sourceProps.internal_analyticTag,
          {})),
      resizeMethod(convertRawProp(
          context,
          rawProps,
          "resizeMethod",
          sourceProps.resizeMethod,
          {"auto"})),
      resizeMultiplier(convertRawProp(
          context,
          rawProps,
          "resizeMultiplier",
          sourceProps.resizeMultiplier,
          1)),
      shouldNotifyLoadEvents(convertRawProp(
          context,
          rawProps,
          "shouldNotifyLoadEvents",
          sourceProps.shouldNotifyLoadEvents,
          {})),
#ifdef ANDROID
      onLoadStart(convertRawProp(
          context,
          rawProps,
          "onLoadStart",
          sourceProps.onLoadStart,
          {})),
      onProgress(convertRawProp(
          context,
          rawProps,
          "onProgress",
          sourceProps.onProgress,
          {})),
      onLoad(
          convertRawProp(context, rawProps, "onLoad", sourceProps.onLoad, {})),
      onLoadEnd(convertRawProp(
          context,
          rawProps,
          "onLoadEnd",
          sourceProps.onLoadEnd,
          {})),
      onError(convertRawProp(
          context,
          rawProps,
          "onError",
          sourceProps.onError,
          {})),
#endif
      overlayColor(convertRawProp(
          context,
          rawProps,
          "overlayColor",
          sourceProps.overlayColor,
          {})),
      fadeDuration(convertRawProp(
          context,
          rawProps,
          "fadeDuration",
          sourceProps.fadeDuration,
          {})),
      progressiveRenderingEnabled(convertRawProp(
          context,
          rawProps,
          "progressiveRenderingEnabled",
          sourceProps.progressiveRenderingEnabled,
          {})) {
}

void ImageProps::setProp(
    const PropsParserContext& context,
    RawPropsPropNameHash hash,
    const char* propName,
    const RawValue& value) {
  // All Props structs setProp methods must always, unconditionally,
  // call all super::setProp methods, since multiple structs may
  // reuse the same values.
  ViewProps::setProp(context, hash, propName, value);

  static auto defaults = ImageProps{};

  switch (hash) {
    RAW_SET_PROP_SWITCH_CASE(sources, "source");
    RAW_SET_PROP_SWITCH_CASE(defaultSource, "defaultSource");
    RAW_SET_PROP_SWITCH_CASE(loadingIndicatorSource, "loadingIndicatorSrc");
    RAW_SET_PROP_SWITCH_CASE_BASIC(resizeMode);
    RAW_SET_PROP_SWITCH_CASE_BASIC(blurRadius);
    RAW_SET_PROP_SWITCH_CASE_BASIC(capInsets);
    RAW_SET_PROP_SWITCH_CASE_BASIC(tintColor);
    RAW_SET_PROP_SWITCH_CASE_BASIC(internal_analyticTag);
    RAW_SET_PROP_SWITCH_CASE_BASIC(resizeMethod);
    RAW_SET_PROP_SWITCH_CASE_BASIC(resizeMultiplier);
    RAW_SET_PROP_SWITCH_CASE_BASIC(shouldNotifyLoadEvents);
#ifdef ANDROID
    RAW_SET_PROP_SWITCH_CASE_BASIC(onLoadStart);
    RAW_SET_PROP_SWITCH_CASE_BASIC(onProgress);
    RAW_SET_PROP_SWITCH_CASE_BASIC(onLoad);
    RAW_SET_PROP_SWITCH_CASE_BASIC(onLoadEnd);
    RAW_SET_PROP_SWITCH_CASE_BASIC(onError);
#endif
    RAW_SET_PROP_SWITCH_CASE_BASIC(overlayColor);
    RAW_SET_PROP_SWITCH_CASE_BASIC(fadeDuration);
    RAW_SET_PROP_SWITCH_CASE_BASIC(progressiveRenderingEnabled);
  }
}

#ifdef RN_SERIALIZABLE_STATE

// ImageSource::operator== compares only the request identity: type and URI.
static bool hasSamePayload(const ImageSource& lhs, const ImageSource& rhs) {
  return std::tie(
             lhs.type,
             lhs.uri,
             lhs.bundle,
             lhs.scale,
             lhs.size,
             lhs.body,
             lhs.method,
             lhs.cache,
             lhs.headers) ==
      std::tie(
             rhs.type,
             rhs.uri,
             rhs.bundle,
             rhs.scale,
             rhs.size,
             rhs.body,
             rhs.method,
             rhs.cache,
             rhs.headers);
}

ComponentName ImageProps::getDiffPropsImplementationTarget() const {
  return "Image";
}

static const ImageProps* imagePropsOrDefaults(const Props* props) {
  static const auto defaultProps = ImageProps();
  return props == nullptr ? &defaultProps
                          : static_cast<const ImageProps*>(props);
}

folly::dynamic ImageProps::getDiffProps(const Props* prevProps) const {
  const auto* oldProps = imagePropsOrDefaults(prevProps);
  folly::dynamic result = ViewProps::getDiffProps(oldProps);
  DynamicPropsSink sink{result};
  diffProps(sink, *oldProps);
  return result;
}

bool ImageProps::getBinaryDiffProps(
    BinaryPropsWriter& writer,
    const Props* prevProps) const {
  const auto* oldProps = imagePropsOrDefaults(prevProps);
  ViewProps::writeViewBinaryDiffProps(writer, oldProps);
  diffProps(writer, *oldProps);
  return true;
}

namespace {

// The headers of the first source, which Image also sends as a prop.
struct ImageSourceHeaders {
  const std::vector<std::pair<std::string, std::string>>& headers;
};

} // namespace

namespace {

folly::dynamic toDynamic(const ImageSourceHeaders& sourceHeaders) {
  folly::dynamic result = folly::dynamic::object();
  for (const auto& [name, value] : sourceHeaders.headers) {
    result[name] = value;
  }
  return result;
}

} // namespace

namespace {

void writeValue(
    BinaryPropsWriter& writer,
    const ImageSourceHeaders& sourceHeaders) {
  auto map = writer.beginMap();
  for (const auto& [name, value] : sourceHeaders.headers) {
    writer.string(name);
    writer.string(value);
  }
  writer.end(map);
}

} // namespace

static constexpr const BinaryStructDescriptor& binaryStructDescriptor(
    std::type_identity<ImageSource>) {
  return imageSourceLayout;
}

template <typename Sink>
static void writeFields(Sink& sink, const ImageSource& source) {
  sink.setEnum(ImageSourceField::Type, source.type);
  sink.set(ImageSourceField::Uri, source.uri);
  sink.set(ImageSourceField::Bundle, source.bundle);
  sink.set(ImageSourceField::Scale, source.scale);
  sink.set(ImageSourceField::Width, source.size.width);
  sink.set(ImageSourceField::Height, source.size.height);
  sink.set(ImageSourceField::Body, source.body);
  sink.set(ImageSourceField::Method, source.method);
  sink.setEnum(ImageSourceField::Cache, source.cache);
  sink.set(
      ImageSourceField::Headers,
      binaryMixedValue(ImageSourceHeaders{source.headers}));
}

template <typename Sink>
void ImageProps::diffProps(Sink& sink, const ImageProps& oldProps) const {
  if (!std::ranges::equal(sources, oldProps.sources, hasSamePayload)) {
    // Matches Image.android.js, which sends the first source's headers.
    if (!sources.empty()) {
      sink.set(ImagePropId::Headers, ImageSourceHeaders{sources[0].headers});
    }
    sink.set(ImagePropId::Source, sources);
  }

  if (defaultSource != oldProps.defaultSource) {
    sink.set(ImagePropId::DefaultSource, defaultSource);
  }

  if (loadingIndicatorSource != oldProps.loadingIndicatorSource) {
    sink.set(ImagePropId::LoadingIndicatorSrc, loadingIndicatorSource);
  }

  if (resizeMode != oldProps.resizeMode) {
    sink.setEnum(ImagePropId::ResizeMode, resizeMode);
  }

  if (blurRadius != oldProps.blurRadius) {
    sink.set(ImagePropId::BlurRadius, blurRadius);
  }

  if (capInsets != oldProps.capInsets) {
    sink.set(ImagePropId::CapInsets, capInsets);
  }

  if (ReactNativeFeatureFlags::enableImageTransparentTintColor()) {
    // New: emit any defined tint (including transparent); emit null to clear on
    // unset.
    if (tintColor != oldProps.tintColor) {
      if (tintColor.has_value()) {
        sink.set(ImagePropId::TintColor, *tintColor.value());
      } else {
        sink.set(ImagePropId::TintColor, nullptr);
      }
    }
  } else {
    // pre-`std::optional` behavior
    SharedColor tintColorValue = tintColor.value_or(SharedColor{});
    SharedColor prevTintColorValue = oldProps.tintColor.value_or(SharedColor{});
    if (tintColorValue != prevTintColorValue) {
      if (tintColorValue) {
        sink.set(ImagePropId::TintColor, *tintColorValue);
      } else {
        sink.set(ImagePropId::TintColor, nullptr);
      }
    }
  }

  if (internal_analyticTag != oldProps.internal_analyticTag) {
    sink.set(ImagePropId::InternalAnalyticTag, internal_analyticTag);
  }

  if (resizeMethod != oldProps.resizeMethod) {
    sink.set(ImagePropId::ResizeMethod, resizeMethod);
  }

  if (resizeMultiplier != oldProps.resizeMultiplier) {
    sink.set(ImagePropId::ResizeMultiplier, resizeMultiplier);
  }

  if (shouldNotifyLoadEvents != oldProps.shouldNotifyLoadEvents) {
    sink.set(ImagePropId::ShouldNotifyLoadEvents, shouldNotifyLoadEvents);
  }

#ifdef ANDROID
  if (onLoadStart != oldProps.onLoadStart) {
    sink.set(ImagePropId::OnLoadStart, onLoadStart);
  }

  if (onProgress != oldProps.onProgress) {
    sink.set(ImagePropId::OnProgress, onProgress);
  }

  if (onLoad != oldProps.onLoad) {
    sink.set(ImagePropId::OnLoad, onLoad);
  }

  if (onLoadEnd != oldProps.onLoadEnd) {
    sink.set(ImagePropId::OnLoadEnd, onLoadEnd);
  }

  if (onError != oldProps.onError) {
    sink.set(ImagePropId::OnError, onError);
  }

#endif

  if (overlayColor != oldProps.overlayColor) {
    sink.set(ImagePropId::OverlayColor, *overlayColor);
  }

  if (fadeDuration != oldProps.fadeDuration) {
    sink.set(ImagePropId::FadeDuration, fadeDuration);
  }

  if (progressiveRenderingEnabled != oldProps.progressiveRenderingEnabled) {
    sink.set(
        ImagePropId::ProgressiveRenderingEnabled, progressiveRenderingEnabled);
  }
}

#endif

#if RN_DEBUG_STRING_CONVERTIBLE
SharedDebugStringConvertibleList ImageProps::getDebugProps() const {
  const auto& imageProps = ImageProps();

  auto sourcesList = SharedDebugStringConvertibleList{};
  if (sources.size() == 1) {
    sourcesList = sources[0].getDebugProps("source");
  } else if (sources.size() > 1) {
    for (const auto& source : sources) {
      std::string sourceName = "source-" + react::toString(source.scale) + "x";
      auto debugProps = source.getDebugProps(sourceName);
      sourcesList.insert(
          sourcesList.end(), debugProps.begin(), debugProps.end());
    }
  }

  return ViewProps::getDebugProps() +
      defaultSource.getDebugProps("defaultSource") + sourcesList +
      SharedDebugStringConvertibleList{
          debugStringConvertibleItem(
              "blurRadius", blurRadius, imageProps.blurRadius),
          debugStringConvertibleItem(
              "resizeMode",
              toString(resizeMode),
              toString(imageProps.resizeMode)),
          debugStringConvertibleItem(
              "tintColor", toString(tintColor), toString(imageProps.tintColor)),
      };
}

#endif

} // namespace facebook::react
