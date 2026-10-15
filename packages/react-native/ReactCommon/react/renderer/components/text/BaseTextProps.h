/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#include <React/Graphics.h>
#include <React/RendererCore.h>
#include <react/renderer/attributedstring/TextAttributes.h>

namespace facebook::react {

/*
 * `Props`-like class which is used as a base class for all Props classes
 * that can have text attributes (such as Text and Paragraph).
 */
class BaseTextProps {
 public:
  BaseTextProps() = default;
  BaseTextProps(const PropsParserContext &context, const BaseTextProps &sourceProps, const RawProps &rawProps);

  void
  setProp(const PropsParserContext &context, RawPropsPropNameHash hash, const char *propName, const RawValue &value);

#pragma mark - Props

  TextAttributes textAttributes{};

#pragma mark - DebugStringConvertible (partially)

#if RN_DEBUG_STRING_CONVERTIBLE
  SharedDebugStringConvertibleList getDebugProps() const;
#endif

#ifdef RN_SERIALIZABLE_STATE
  void appendTextAttributesProps(folly::dynamic &result, const BaseTextProps *prevProps) const;

  /*
   * Writes the text attributes that differ from `oldProps` into `sink`, a
   * DynamicPropsSink or a BinaryPropsWriter.
   */
  template <typename Sink>
  void diffTextAttributes(Sink &sink, const BaseTextProps &oldProps) const;
#endif
};

} // namespace facebook::react
