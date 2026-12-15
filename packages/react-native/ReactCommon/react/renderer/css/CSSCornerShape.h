/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>
#include <react/renderer/css/CSSTokenizer.h>
#include <array>
#include <limits>
#include <optional>
#include <string>
#include <variant>

namespace facebook::react {

// CSS Borders Level 4 defines the keywords and their equivalent superellipse(K) values.
// https://drafts.csswg.org/css-borders-4/#corner-shaping
// Clockwise from the top left. The computed value is the superellipse parameter K.
using CornerShapeParameters = std::array<float, 4>;

// https://drafts.csswg.org/css-borders-4/#corner-shaping-shorthand
inline CornerShapeParameters expandCornerShape(CornerShapeParameters result, size_t count)
{
  if (count < 2) {
    result[1] = result[0];
  }
  if (count < 3) {
    result[2] = result[0];
  }
  if (count < 4) {
    result[3] = result[1];
  }
  return result;
}

inline std::optional<CornerShapeParameters> parseCornerShape(std::string input, size_t limit = 4)
{
  constexpr float infinity = std::numeric_limits<float>::infinity();
  for (char &c : input) {
    if (c >= 'A' && c <= 'Z') {
      c += 'a' - 'A';
    }
  }
  if (input.find('\0') != std::string::npos) {
    return {};
  }
  CSSTokenizer tokens(input);
  auto next = [&]() {
    auto token = tokens.next();
    return token.type() == CSSTokenType::WhiteSpace ? tokens.next() : token;
  };
  CornerShapeParameters result{};
  size_t count = 0;
  auto token = next();
  while (token.type() != CSSTokenType::EndOfFile) {
    if (count >= limit || count >= result.size()) {
      return {};
    }
    auto name = token.stringValue();
    auto &k = result[count++];
    if (token.type() == CSSTokenType::Ident) {
      if (name == "round") {
        k = 1;
      } else if (name == "squircle") {
        k = 2;
      } else if (name == "bevel") {
        k = 0;
      } else if (name == "scoop") {
        k = -1;
      } else if (name == "square") {
        k = infinity;
      } else if (name == "notch") {
        k = -infinity;
      } else {
        return {};
      }
    } else if (token.type() == CSSTokenType::Function && name == "superellipse") {
      auto argument = next();
      if (argument.type() == CSSTokenType::Number) {
        k = argument.numericValue();
      } else if (argument.type() == CSSTokenType::Ident && argument.stringValue() == "infinity") {
        k = infinity;
      } else if (argument.type() == CSSTokenType::Delim && argument.stringValue() == "-") {
        auto ident = tokens.next();
        if (ident.type() != CSSTokenType::Ident || ident.stringValue() != "infinity") {
          return {};
        }
        k = -infinity;
      } else {
        return {};
      }
      if (next().type() != CSSTokenType::CloseParen) {
        return {};
      }
    } else {
      return {};
    }
    // A closing parenthesis already separates adjacent CSS components.
    token = next();
  }
  if (!count) {
    return {};
  }
  return expandCornerShape(result, count);
}

// As with borderRadius, more specific properties override shorthands, and
// logical properties override their physical counterparts at the same level.
struct CornerShapeDeclarations {
  static constexpr std::array names{
      "cornerShape",
      "cornerTopShape",
      "cornerRightShape",
      "cornerBottomShape",
      "cornerLeftShape",
      "cornerBlockStartShape",
      "cornerInlineEndShape",
      "cornerBlockEndShape",
      "cornerInlineStartShape",
      "cornerTopLeftShape",
      "cornerTopRightShape",
      "cornerBottomRightShape",
      "cornerBottomLeftShape",
      "cornerStartStartShape",
      "cornerStartEndShape",
      "cornerEndEndShape",
      "cornerEndStartShape",
  };
  // Animated updates K directly in numeric objects, bypassing CSS tokenization.
  // CSS transitions instead interpolate in normalized half-corner space.
  // https://drafts.csswg.org/css-borders-4/#corner-shape-interpolation
  using Value = std::variant<std::monostate, std::string, CornerShapeParameters>;
  std::array<Value, names.size()> values{};

  static constexpr size_t limit(size_t index)
  {
    return index == 0 ? 4 : index <= 8 ? 2 : 1;
  }

  std::optional<CornerShapeParameters> resolve(bool rtl, bool swapLeftAndRightInRTL = false) const
  {
    // The root can swap physical radii to start/end even in an LTR subtree.
    // Only mirror their shapes when start resolves to the right on this view.
    const bool swapPhysical = rtl && swapLeftAndRightInRTL;
    // https://drafts.csswg.org/css-borders-4/#corner-shaping-side-shorthands
    constexpr int sides[][2] = {{0, 1}, {1, 2}, {3, 2}, {0, 3}};
    CornerShapeParameters result{1, 1, 1, 1};
    bool present = false;
    for (size_t i = 0; i < values.size(); ++i) {
      std::optional<CornerShapeParameters> parsed;
      if (const auto *parameters = std::get_if<CornerShapeParameters>(&values[i])) {
        parsed = *parameters;
      } else if (const auto *text = std::get_if<std::string>(&values[i])) {
        parsed = parseCornerShape(*text, limit(i));
      }
      if (!parsed) {
        continue;
      }
      present = true;
      if (i == 0) {
        for (size_t j = 0; j < result.size(); ++j) {
          result[j ^ swapPhysical] = (*parsed)[j];
        }
      } else if (i <= 8) {
        auto &side = sides[(i - 1) % 4];
        for (int j = 0; j < 2; ++j) {
          result[side[j] ^ (i > 4 ? rtl : swapPhysical)] = (*parsed)[j];
        }
      } else {
        result[((i - 9) % 4) ^ (i > 12 ? rtl : swapPhysical)] = (*parsed)[0];
      }
    }
    return present ? std::optional{result} : std::nullopt;
  }
};

} // namespace facebook::react
