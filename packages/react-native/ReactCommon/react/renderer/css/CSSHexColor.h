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
  std::array<uint8_t, 256> digits;
  digits.fill(0xff);
  for (uint8_t digit = 0; digit < 10; ++digit) {
    digits['0' + digit] = digit;
  }
  for (uint8_t digit = 0; digit < 6; ++digit) {
    digits['A' + digit] = 10 + digit;
    digits['a' + digit] = 10 + digit;
  }
  return digits;
}();

template <typename CSSColor, size_t DigitCount>
constexpr std::optional<CSSColor> parseHexDigits(const char *value)
{
  std::array<uint8_t, DigitCount> digits;
  uint8_t combined = 0;
  for (size_t index = 0; index < DigitCount; ++index) {
    digits[index] = hexDigits[static_cast<uint8_t>(value[index])];
    combined |= digits[index];
  }
  if (combined > 0xf) {
    return {};
  }

  constexpr size_t digitsPerChannel = DigitCount < 6 ? 1 : 2;
  constexpr size_t channelCount = DigitCount / digitsPerChannel;

  auto decodeChannel = [&](size_t channel) -> uint8_t {
    auto offset = channel * digitsPerChannel;
    return static_cast<uint8_t>((digits[offset] << 4) | digits[offset + digitsPerChannel - 1]);
  };

  return CSSColor{
      decodeChannel(0), decodeChannel(1), decodeChannel(2), channelCount == 4 ? decodeChannel(3) : uint8_t{255}};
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
  switch (hexColorValue.size()) {
    case 3:
      return detail::parseHexDigits<CSSColor, 3>(hexColorValue.data());
    case 4:
      return detail::parseHexDigits<CSSColor, 4>(hexColorValue.data());
    case 6:
      return detail::parseHexDigits<CSSColor, 6>(hexColorValue.data());
    case 8:
      return detail::parseHexDigits<CSSColor, 8>(hexColorValue.data());
    default:
      return {};
  }
}

} // namespace facebook::react
