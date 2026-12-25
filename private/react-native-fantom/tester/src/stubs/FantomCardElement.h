/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/renderer/components/view/ElementProps.h>
#include <react/renderer/components/view/ViewShadowNode.h>
#include <react/renderer/core/ConcreteComponentDescriptor.h>
#include <react/renderer/core/PropsMacros.h>
#include <react/renderer/graphics/Color.h>
#include <yoga/style/Style.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace facebook::react {

// NOLINTNEXTLINE(facebook-hte-CArray, modernize-avoid-c-arrays)
inline constexpr char FantomCardElementName[] = "FantomCardElement";

enum class FantomCardVariant : uint8_t { None, Outlined, Filled };

inline void fromRawValue(const PropsParserContext & /*context*/, const RawValue &value, FantomCardVariant &result)
{
  result = FantomCardVariant::None;
  if (value.hasType<std::string>()) {
    auto name = static_cast<std::string>(value);
    if (name == "outlined") {
      result = FantomCardVariant::Outlined;
    } else if (name == "filled") {
      result = FantomCardVariant::Filled;
    }
  }
}

/*
 * Props of a `card` element for benchmarks, built on `element` in C++: its
 * `variant` prop selects the padding, background color, border radius, border
 * width and border color, the same values that `CustomElementCards.js` gives
 * the JavaScript versions as styles. It reports `card` as its tag name unless
 * `nodeName` names another.
 */
class FantomCardElementProps final : public ElementProps {
 public:
  FantomCardElementProps() = default;
  FantomCardElementProps(
      const PropsParserContext &context,
      const FantomCardElementProps &sourceProps,
      const RawProps &rawProps)
      : ElementProps(context, sourceProps, rawProps), variant(sourceProps.variant)
  {
    // Applies the variant only when the update sets it, so the fields it set
    // before are kept, like any other prop the update leaves out
    if (const auto *value = rawProps.at("variant")) {
      fromRawValue(context, *value, variant);
      applyVariant();
    }
  }

  void
  setProp(const PropsParserContext &context, RawPropsPropNameHash hash, const char *propName, const RawValue &value)
  {
    ElementProps::setProp(context, hash, propName, value);
    if (hash == CONSTEXPR_RAW_PROPS_KEY_HASH("variant")) {
      fromRawValue(context, value, variant);
      applyVariant();
    }
  }

  // Out of line, so that the class has a key function and one unique
  // type_info, which keeps casts of its props to ViewProps cheap
  std::optional<std::string_view> getTagName() const override;

  FantomCardVariant variant{FantomCardVariant::None};

 private:
  void applyVariant()
  {
    switch (variant) {
      case FantomCardVariant::Outlined:
        setBox(12, colorFromRGBA(0xff, 0xff, 0xff, 0xff), 8, 1, colorFromRGBA(0xd0, 0xd7, 0xde, 0xff));
        return;
      case FantomCardVariant::Filled:
        setBox(16, colorFromRGBA(0xee, 0xf2, 0xf6, 0xff), 12, 2, colorFromRGBA(0x8c, 0x95, 0x9f, 0xff));
        return;
      case FantomCardVariant::None: {
        static constinit const auto yogaDefaults = yoga::Style{};
        yogaStyle.setPadding(yoga::Edge::All, yogaDefaults.padding(yoga::Edge::All));
        yogaStyle.setBorder(yoga::Edge::All, yogaDefaults.border(yoga::Edge::All));
        backgroundColor = {};
        borderRadii.all = std::nullopt;
        borderColors.all = std::nullopt;
        return;
      }
    }
  }

  void setBox(float padding, SharedColor background, float radius, float borderWidth, SharedColor borderColor)
  {
    yogaStyle.setPadding(yoga::Edge::All, yoga::StyleLength::points(padding));
    yogaStyle.setBorder(yoga::Edge::All, yoga::StyleLength::points(borderWidth));
    backgroundColor = background;
    borderRadii.all = ValueUnit{radius, UnitType::Point};
    borderColors.all = borderColor;
  }
};

// The descriptor uses the iterator setter, when enabled, only for props that
// satisfy this
static_assert(HasIteratorSetterCtor<FantomCardElementProps>);

using FantomCardElementShadowNode = AbstractViewShadowNode<FantomCardElementName, FantomCardElementProps>;

using FantomCardElementComponentDescriptor = ConcreteComponentDescriptor<FantomCardElementShadowNode>;

} // namespace facebook::react
