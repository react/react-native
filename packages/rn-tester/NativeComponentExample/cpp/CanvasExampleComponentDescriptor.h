/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <React/RendererCore.h>
#include <React/View.h>
// This Fabric component consumes the renderer extension for framework authors.
#pragma push_macro("RN_ALLOW_FRAMEWORKS")
#ifndef RN_ALLOW_FRAMEWORKS
#define RN_ALLOW_FRAMEWORKS
#endif
#include <react/renderer/components/text/SkiaCanvas.h>
#pragma pop_macro("RN_ALLOW_FRAMEWORKS")

namespace facebook::react {

inline constexpr char CanvasExampleName[] = "RNTCanvasExample";

struct CanvasExampleProps final : ViewProps {
  std::string path;
  CanvasExampleProps() = default;
  CanvasExampleProps(
      const PropsParserContext& context,
      const CanvasExampleProps& source,
      const RawProps& raw)
      : ViewProps(context, source, raw),
        path(convertRawProp(context, raw, "path", source.path, std::string{})) {
  }
  void setProp(
      const PropsParserContext& context,
      RawPropsPropNameHash hash,
      const char* name,
      const RawValue& value) {
    ViewProps::setProp(context, hash, name, value);
    if (hash == CONSTEXPR_RAW_PROPS_KEY_HASH("path"))
      fromRawValue(context, value, path, std::string{});
  }
};

class CanvasExampleNode final : public ConcreteViewShadowNode<
                                    CanvasExampleName,
                                    CanvasExampleProps,
                                    ViewEventEmitter,
                                    skia::CanvasState> {
 public:
  using ConcreteViewShadowNode::ConcreteViewShadowNode;
  static skia::CanvasState initialStateData(
      const Props::Shared& props,
      const ShadowNodeFamily::Shared&,
      const ComponentDescriptor&) {
    return record(static_cast<const CanvasExampleProps&>(*props).path);
  }
  CanvasExampleNode(
      const ShadowNode& source,
      const ShadowNodeFragment& fragment)
      : ConcreteViewShadowNode(source, fragment) {
    const auto& path = getConcreteProps().path;
    if (path !=
        static_cast<const CanvasExampleNode&>(source).getConcreteProps().path)
      setStateData(record(path));
  }

 private:
  static skia::CanvasState record(const std::string& path) {
    return skia::CanvasState::record({96, 20}, [&](skia::Canvas& canvas) {
      canvas.strokePath(path, colorFromRGBA(159, 240, 214, 255), 2);
    });
  }
};

using CanvasExampleDescriptor = ConcreteComponentDescriptor<CanvasExampleNode>;

} // namespace facebook::react
