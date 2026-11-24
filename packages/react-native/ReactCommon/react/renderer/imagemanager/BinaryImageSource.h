/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#ifdef RN_SERIALIZABLE_STATE
#include <react/renderer/components/view/BinaryPropIds.h>
#include <react/renderer/core/BinaryPropsWriter.h>
#include <react/renderer/imagemanager/primitives.h>

namespace facebook::react {

struct BinaryImageSourceHeaders {
  const std::vector<std::pair<std::string, std::string>> &headers;
};

inline folly::dynamic toDynamic(const BinaryImageSourceHeaders &value)
{
  folly::dynamic result = folly::dynamic::object();
  for (const auto &[name, header] : value.headers)
    result[name] = header;
  return result;
}

inline void writeValue(BinaryPropsWriter &writer, const BinaryImageSourceHeaders &value)
{
  auto map = writer.beginMap();
  for (const auto &[name, header] : value.headers) {
    writer.string(name);
    writer.string(header);
  }
  writer.end(map);
}

inline constexpr const BinaryStructDescriptor &binaryStructDescriptor(std::type_identity<ImageSource>)
{
  return imageSourceLayout;
}

template <typename Sink>
void writeFields(Sink &sink, const ImageSource &source)
{
  sink.setEnum(ImageSourceField::Type, source.type);
  sink.set(ImageSourceField::Uri, source.uri);
  sink.set(ImageSourceField::Bundle, source.bundle);
  sink.set(ImageSourceField::Scale, source.scale);
  sink.set(ImageSourceField::Width, source.size.width);
  sink.set(ImageSourceField::Height, source.size.height);
  sink.set(ImageSourceField::Body, source.body);
  sink.set(ImageSourceField::Method, source.method);
  sink.setEnum(ImageSourceField::Cache, source.cache);
  sink.set(ImageSourceField::Headers, binaryMixedValue(BinaryImageSourceHeaders{source.headers}));
}

} // namespace facebook::react
#endif
