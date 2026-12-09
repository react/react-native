/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace facebook::react {

namespace detail {
inline constexpr auto hexDigits = [] {
  std::array<int8_t, 256> digits;
  digits.fill(-1);
  for (int8_t digit = 0; digit < 10; ++digit) {
    digits['0' + digit] = digit;
  }
  for (int8_t digit = 10; digit < 16; ++digit) {
    digits['A' + (digit - 10)] = digit;
    digits['a' + (digit - 10)] = digit;
  }
  return digits;
}();

template <typename CSSColor, size_t DigitsPerChannel>
constexpr std::optional<CSSColor> parseHexDigits(std::string_view value, bool hasAlpha)
{
  auto decodeChannel = [&](size_t channel) {
    auto offset = channel * DigitsPerChannel;
    int8_t high = hexDigits[static_cast<uint8_t>(value[offset])];
    if constexpr (DigitsPerChannel == 1) {
      return high;
    } else {
      int8_t low = hexDigits[static_cast<uint8_t>(value[offset + 1])];
      return (high * 16) | low;
    }
  };

  auto red = decodeChannel(0);
  auto green = decodeChannel(1);
  auto blue = decodeChannel(2);
  constexpr int opaque = DigitsPerChannel == 1 ? 15 : 255;
  auto alpha = hasAlpha ? decodeChannel(3) : opaque;
  // An invalid digit is negative even after packing, so one sign check
  // validates all channels before narrowing them to bytes.
  if ((red | green | blue | alpha) < 0) {
    return {};
  }

  // Multiplication by 17 duplicates a shorthand digit into both nibbles.
  constexpr int scale = DigitsPerChannel == 1 ? 17 : 1;
  return CSSColor{
      static_cast<uint8_t>(red * scale),
      static_cast<uint8_t>(green * scale),
      static_cast<uint8_t>(blue * scale),
      static_cast<uint8_t>(alpha * scale)};
}
} // namespace detail

/**
 * Parses a CSS <hex-color> value from hash token string value and returns a
 * CSSColor if it is valid.
 * https://www.w3.org/TR/css-color-4/#hex-color
 */
template <typename CSSColor>
constexpr std::optional<CSSColor> parseCSSHexColor(std::string_view hexColorValue)
{
  const auto size = hexColorValue.size();
  if (size == 3 || size == 4) {
    return detail::parseHexDigits<CSSColor, 1>(hexColorValue, size == 4);
  }
  if (size == 6 || size == 8) {
    return detail::parseHexDigits<CSSColor, 2>(hexColorValue, size == 8);
  }
  return {};
}

} // namespace facebook::react
