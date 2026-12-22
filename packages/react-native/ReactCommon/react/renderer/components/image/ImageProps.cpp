/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/renderer/components/image/ImageProps.h>
#include <react/renderer/components/image/conversions.h>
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
          Float{1})),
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

static folly::dynamic convertEdgeInsets(const EdgeInsets& edgeInsets) {
  folly::dynamic edgeInsetsResult = folly::dynamic::object();
  edgeInsetsResult["left"] = edgeInsets.left;
  edgeInsetsResult["top"] = edgeInsets.top;
  edgeInsetsResult["right"] = edgeInsets.right;
  edgeInsetsResult["bottom"] = edgeInsets.bottom;
  return edgeInsetsResult;
}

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

folly::dynamic ImageProps::getDiffProps(const Props* prevProps) const {
  static const auto defaultProps = ImageProps();

  const ImageProps* oldProps = prevProps == nullptr
      ? &defaultProps
      : static_cast<const ImageProps*>(prevProps);

  folly::dynamic result = ViewProps::getDiffProps(oldProps);

  if (!std::ranges::equal(sources, oldProps->sources, hasSamePayload)) {
    auto sourcesArray = folly::dynamic::array();
    for (const auto& source : sources) {
      sourcesArray.push_back(toDynamic(source));
    }
    // Image.android.js sends the first source's headers only when it has
    // some. ReactImageManager ignores null headers, so an empty map clears the
    // previous source's, and ReactVitoImageView builds a separate network
    // request for any non-null headers, so a source without them gets none.
    if (!sources.empty()) {
      bool previousHadHeaders =
          !oldProps->sources.empty() && !oldProps->sources[0].headers.empty();
      if (!sources[0].headers.empty() || previousHadHeaders) {
        result["headers"] = sourcesArray[0]["headers"];
      }
    }
    result["source"] = sourcesArray;
  }

  if (defaultSource != oldProps->defaultSource) {
    result["defaultSource"] = toDynamic(defaultSource);
  }

  if (loadingIndicatorSource != oldProps->loadingIndicatorSource) {
    result["loadingIndicatorSrc"] = toDynamic(loadingIndicatorSource);
  }

  if (resizeMode != oldProps->resizeMode) {
    switch (resizeMode) {
      case ImageResizeMode::Cover:
        result["resizeMode"] = "cover";
        break;
      case ImageResizeMode::Contain:
        result["resizeMode"] = "contain";
        break;
      case ImageResizeMode::Stretch:
        result["resizeMode"] = "stretch";
        break;
      case ImageResizeMode::Center:
        result["resizeMode"] = "center";
        break;
      case ImageResizeMode::Repeat:
        result["resizeMode"] = "repeat";
        break;
      case ImageResizeMode::None:
        result["resizeMode"] = "none";
        break;
    }
  }

  if (blurRadius != oldProps->blurRadius) {
    result["blurRadius"] = blurRadius;
  }

  if (capInsets != oldProps->capInsets) {
    result["capInsets"] = convertEdgeInsets(capInsets);
  }

  if (ReactNativeFeatureFlags::enableImageTransparentTintColor()) {
    // New: emit any defined tint (including transparent); emit null to clear on
    // unset.
    if (tintColor != oldProps->tintColor) {
      if (tintColor.has_value()) {
        result["tintColor"] = *tintColor.value();
      } else {
        result["tintColor"] = folly::dynamic(nullptr);
      }
    }
  } else {
    // pre-`std::optional` behavior
    SharedColor tintColorValue = tintColor.value_or(SharedColor{});
    SharedColor prevTintColorValue =
        oldProps->tintColor.value_or(SharedColor{});
    if (tintColorValue != prevTintColorValue) {
      result["tintColor"] = tintColorValue ? folly::dynamic(*tintColorValue)
                                           : folly::dynamic(nullptr);
    }
  }

  if (internal_analyticTag != oldProps->internal_analyticTag) {
    result["internal_analyticTag"] = internal_analyticTag;
  }

  if (resizeMethod != oldProps->resizeMethod) {
    result["resizeMethod"] = resizeMethod;
  }

  if (resizeMultiplier != oldProps->resizeMultiplier) {
    result["resizeMultiplier"] = resizeMultiplier;
  }

  if (shouldNotifyLoadEvents != oldProps->shouldNotifyLoadEvents) {
    result["shouldNotifyLoadEvents"] = shouldNotifyLoadEvents;
  }

#ifdef ANDROID
  if (onLoadStart != oldProps->onLoadStart) {
    result["onLoadStart"] = onLoadStart;
  }

  if (onProgress != oldProps->onProgress) {
    result["onProgress"] = onProgress;
  }

  if (onLoad != oldProps->onLoad) {
    result["onLoad"] = onLoad;
  }

  if (onLoadEnd != oldProps->onLoadEnd) {
    result["onLoadEnd"] = onLoadEnd;
  }

  if (onError != oldProps->onError) {
    result["onError"] = onError;
  }
#endif

  if (overlayColor != oldProps->overlayColor) {
    result["overlayColor"] = *overlayColor;
  }

  if (fadeDuration != oldProps->fadeDuration) {
    result["fadeDuration"] =
        fadeDuration.has_value() ? folly::dynamic(*fadeDuration) : nullptr;
  }

  if (progressiveRenderingEnabled != oldProps->progressiveRenderingEnabled) {
    result["progressiveRenderingEnabled"] =
        progressiveRenderingEnabled.has_value()
        ? folly::dynamic(*progressiveRenderingEnabled)
        : nullptr;
  }

  return result;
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

inline std::string toString(ImageResizeMode resizeMode) {
  switch (resizeMode) {
    case ImageResizeMode::Cover:
      return "cover";
    case ImageResizeMode::Contain:
      return "contain";
    case ImageResizeMode::Stretch:
      return "stretch";
    case ImageResizeMode::Center:
      return "center";
    case ImageResizeMode::Repeat:
      return "repeat";
    case ImageResizeMode::None:
      return "none";
  }
}

#endif

} // namespace facebook::react
