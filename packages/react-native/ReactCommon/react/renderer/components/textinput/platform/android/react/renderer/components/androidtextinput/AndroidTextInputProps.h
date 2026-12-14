/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#include <React/Graphics.h>
#include <React/ImageManager.h>
#include <React/RendererCore.h>
#include <react/renderer/attributedstring/TextAttributes.h>
#include <react/renderer/attributedstring/conversions.h>
#include <react/renderer/components/textinput/BaseTextInputProps.h>
#include <react/renderer/components/textinput/basePrimitives.h>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace facebook::react {

struct AndroidTextInputTextShadowOffsetStruct {
  double width;
  double height;
};

inline static bool operator==(
    const AndroidTextInputTextShadowOffsetStruct &lhs,
    const AndroidTextInputTextShadowOffsetStruct &rhs)
{
  return lhs.width == rhs.width && lhs.height == rhs.height;
}

static inline void
fromRawValue(const PropsParserContext &context, const RawValue &value, AndroidTextInputTextShadowOffsetStruct &result)
{
  auto map = (std::unordered_map<std::string, RawValue>)value;

  auto width = map.find("width");
  if (width != map.end()) {
    fromRawValue(context, width->second, result.width);
  }
  auto height = map.find("height");
  if (height != map.end()) {
    fromRawValue(context, height->second, result.height);
  }
}

static inline std::string toString(const AndroidTextInputTextShadowOffsetStruct &value)
{
  return "[Object AndroidTextInputTextShadowOffsetStruct]";
}

inline folly::dynamic toDynamic(const AndroidTextInputTextShadowOffsetStruct &value)
{
  folly::dynamic dynamicValue = folly::dynamic::object();
  dynamicValue["width"] = value.width;
  dynamicValue["height"] = value.height;
  return dynamicValue;
}

/*
 * Whether JS listens to these events. ReactTextInputManager only sets up the
 * native watchers for them when their props are sent. Stored in a uint8_t
 * because a std::bitset takes at least a full machine word, even for 4 bits.
 */
struct AndroidTextInputEvents {
  uint8_t bits{};

  enum class Offset : uint8_t {
    KeyPress = 0,
    SelectionChange = 1,
    ContentSizeChange = 2,
    Scroll = 3,
  };

  constexpr bool operator[](const Offset offset) const
  {
    return ((bits >> static_cast<uint8_t>(offset)) & 1) != 0;
  }

  constexpr void set(const Offset offset, const bool value)
  {
    const auto mask = static_cast<uint8_t>(1 << static_cast<uint8_t>(offset));
    bits = static_cast<uint8_t>(value ? (bits | mask) : (bits & ~mask));
  }

  bool operator==(const AndroidTextInputEvents &rhs) const = default;
};

class AndroidTextInputProps final : public BaseTextInputProps {
 public:
  AndroidTextInputProps() = default;
  AndroidTextInputProps(
      const PropsParserContext &context,
      const AndroidTextInputProps &sourceProps,
      const RawProps &rawProps);

  void
  setProp(const PropsParserContext &context, RawPropsPropNameHash hash, const char *propName, const RawValue &value);

  folly::dynamic getDynamic() const;

#pragma mark - Props

  std::string autoComplete{};
  std::string returnKeyLabel{};
  int numberOfLines{0};
  bool disableFullscreenUI{false};
  std::string textBreakStrategy{};
  std::string inlineImageLeft{};
  int inlineImagePadding{0};
  std::string importantForAutofill{};
  bool showSoftInputOnFocus{true};
  bool autoCorrect{false};
  bool allowFontScaling{false};
  Float maxFontSizeMultiplier{0.0};
  std::string keyboardType{};
  std::string returnKeyType{};
  bool secureTextEntry{false};
  std::string value{};
  bool selectTextOnFocus{false};
  bool caretHidden{false};
  bool contextMenuHidden{false};
  SharedColor textShadowColor{};
  Float textShadowRadius{0.0};
  std::string textDecorationLine{};
  std::string fontStyle{};
  AndroidTextInputTextShadowOffsetStruct textShadowOffset{};
  Float lineHeight{0.0};
  std::string textTransform{};
  SharedColor color{};
  Float letterSpacing{0.0};
  Float fontSize{0.0};
  std::string textAlign{};
  bool includeFontPadding{false};
  std::string fontWeight{};
  std::string fontFamily{};

  // Named so it doesn't hide BaseViewProps::events.
  AndroidTextInputEvents textInputEvents{};

  /**
   * Auxiliary information to detect if these props are set or not.
   * See AndroidTextInputComponentDescriptor for usage.
   * TODO T63008435: can these, and this feature, be removed entirely?
   */
  bool hasPadding{};
  bool hasPaddingHorizontal{};
  bool hasPaddingVertical{};
  bool hasPaddingLeft{};
  bool hasPaddingTop{};
  bool hasPaddingRight{};
  bool hasPaddingBottom{};
  bool hasPaddingStart{};
  bool hasPaddingEnd{};

#if RN_DEBUG_STRING_CONVERTIBLE
  SharedDebugStringConvertibleList getDebugProps() const override;
#endif

  ComponentName getDiffPropsImplementationTarget() const override;
  folly::dynamic getDiffProps(const Props *prevProps) const override;

 private:
  // Android distinguishes an unspecified autoCorrect from explicit false.
  bool hasAutoCorrect_{};
  bool hasNumberOfLines_{};
  // Android also supports ligatures and contextual alternates, which the
  // shared layout FontVariant bitmask cannot represent.
  std::optional<std::vector<std::string>> fontVariants_;
};

} // namespace facebook::react
