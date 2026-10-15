/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#include <optional>
#include <string>

#include <React/Graphics.h>
#include <React/ImageManager.h>
#include <React/RendererCore.h>
#include <React/View.h>

namespace facebook::react {

// TODO (T28334063): Consider for codegen.
class ImageProps final : public ViewProps {
 public:
  ImageProps() = default;
  ImageProps(const PropsParserContext &context, const ImageProps &sourceProps, const RawProps &rawProps);

  void
  setProp(const PropsParserContext &context, RawPropsPropNameHash hash, const char *propName, const RawValue &value);

#pragma mark - Props

  ImageSources sources{};
  ImageSource defaultSource{};
  ImageSource loadingIndicatorSource{};
  ImageResizeMode resizeMode{ImageResizeMode::Cover};
  Float blurRadius{};
  EdgeInsets capInsets{};
  std::optional<SharedColor> tintColor{};
  std::string internal_analyticTag{};
  std::string resizeMethod{"auto"};
  Float resizeMultiplier{1.f};
  bool shouldNotifyLoadEvents{};
#ifdef ANDROID
  // Whether JS has each load event handler. Android can send only those events.
  bool onLoadStart{};
  bool onProgress{};
  bool onLoad{};
  bool onLoadEnd{};
  bool onError{};
#endif
  SharedColor overlayColor{};
  std::optional<Float> fadeDuration{};
  std::optional<bool> progressiveRenderingEnabled{};

#ifdef RN_SERIALIZABLE_STATE
  ComponentName getDiffPropsImplementationTarget() const override;
  folly::dynamic getDiffProps(const Props *prevProps) const override;
  bool getBinaryDiffProps(BinaryPropsWriter &writer, const Props *prevProps) const override;
#endif

#if RN_DEBUG_STRING_CONVERTIBLE
  SharedDebugStringConvertibleList getDebugProps() const override;
#endif

#ifdef RN_SERIALIZABLE_STATE
 private:
  template <typename Sink>
  void diffProps(Sink &sink, const ImageProps &oldProps) const;
#endif
};

} // namespace facebook::react
