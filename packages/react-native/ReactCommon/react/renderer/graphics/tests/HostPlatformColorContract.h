/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/renderer/graphics/ColorComponents.h>
#include <react/renderer/graphics/HostPlatformColor.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

namespace facebook::react::test {

/*
 * What the shared color code in Color.cpp expects from a platform's
 * HostPlatformColor.h. See ../__docs__/HostPlatformColorContract.md.
 *
 * A provider is a struct with a `Color` type and the static functions below.
 * HostPlatformColorFunctions is the provider for the HostPlatformColor.h the
 * build compiles; a test can write its own to model another host.
 */
struct HostPlatformColorFunctions {
  using Color = facebook::react::Color;

  static Color fromRGBA(uint8_t r, uint8_t g, uint8_t b, uint8_t a)
  {
    return hostPlatformColorFromRGBA(r, g, b, a);
  }
  static Color fromComponents(ColorComponents components)
  {
    return hostPlatformColorFromComponents(components);
  }
  static float red(Color color)
  {
    return redFromHostPlatformColor(color);
  }
  static float green(Color color)
  {
    return greenFromHostPlatformColor(color);
  }
  static float blue(Color color)
  {
    return blueFromHostPlatformColor(color);
  }
  static float alpha(Color color)
  {
    return alphaFromHostPlatformColor(color);
  }
  static ColorComponents components(Color color)
  {
    return colorComponentsFromHostPlatformColor(color);
  }
  static bool isMeaningful(Color color)
  {
    return hostPlatformColorIsColorMeaningful(color);
  }
};

namespace detail {

struct RGBA {
  uint8_t red;
  uint8_t green;
  uint8_t blue;
  uint8_t alpha;
};

// Channels that differ from each other show a swapped channel; transparent
// white and opaque black show alpha read from the wrong channel.
constexpr std::array<RGBA, 7> kColors{{
    {.red = 0, .green = 0, .blue = 0, .alpha = 0},
    {.red = 255, .green = 255, .blue = 255, .alpha = 255},
    {.red = 255, .green = 255, .blue = 255, .alpha = 0},
    {.red = 0, .green = 0, .blue = 0, .alpha = 255},
    {.red = 0xAA, .green = 0xBB, .blue = 0xCC, .alpha = 0xFF},
    {.red = 0x11, .green = 0x22, .blue = 0x33, .alpha = 0x44},
    {.red = 255, .green = 0, .blue = 15, .alpha = 17},
}};

// Each component times 255 is far from a halfway point, so every host rounds
// it to the same byte: 51, 102, 153, 204 and 64, 191, 13, 242.
constexpr std::array<ColorComponents, 2> kComponents{{
    {.red = 0.2f, .green = 0.4f, .blue = 0.6f, .alpha = 0.8f, .colorSpace = ColorSpace::sRGB},
    {.red = 0.25f, .green = 0.75f, .blue = 0.05f, .alpha = 0.95f, .colorSpace = ColorSpace::sRGB},
}};

struct Reading {
  const char *getter;
  float actual;
  float expected;
};

// A value matches when it lies in [0, 255], give or take float noise, and
// rounds to the expected byte.
// NaN and infinities never match.
inline bool roundsToSameByte(float actual, float expected)
{
  constexpr float kSlack = 0.01f;
  return actual >= -kSlack && actual <= 255.0f + kSlack && std::lround(actual) == std::lround(expected);
}

inline std::string describe(const RGBA &c)
{
  std::ostringstream out;
  out << "fromRGBA(" << +c.red << ", " << +c.green << ", " << +c.blue << ", " << +c.alpha << ")";
  return out.str();
}

inline std::string describe(const ColorComponents &c)
{
  std::ostringstream out;
  out << "fromComponents({" << c.red << ", " << c.green << ", " << c.blue << ", " << c.alpha << "})";
  return out.str();
}

inline void check(const std::string &source, const Reading &reading, float scale, std::vector<std::string> &violations)
{
  if (roundsToSameByte(reading.actual * scale, reading.expected * scale)) {
    return;
  }
  std::ostringstream out;
  out << reading.getter << "(" << source << ") is " << reading.actual << ", expected " << reading.expected;
  violations.push_back(out.str());
}

template <typename Provider>
void checkColor(
    const typename Provider::Color &color,
    const std::string &source,
    const ColorComponents &expected,
    std::vector<std::string> &violations)
{
  // The channel getters return each channel as a number of 0 to 255.
  const std::array<Reading, 4> channels{{
      {.getter = "red",
       .actual = static_cast<float>(Provider::red(color)),
       .expected = std::round(expected.red * 255.0f)},
      {.getter = "green",
       .actual = static_cast<float>(Provider::green(color)),
       .expected = std::round(expected.green * 255.0f)},
      {.getter = "blue",
       .actual = static_cast<float>(Provider::blue(color)),
       .expected = std::round(expected.blue * 255.0f)},
      {.getter = "alpha",
       .actual = static_cast<float>(Provider::alpha(color)),
       .expected = std::round(expected.alpha * 255.0f)},
  }};
  for (const auto &reading : channels) {
    check(source, reading, 1.0f, violations);
  }

  // components() returns each channel as a fraction of 0 to 1.
  const auto actual = Provider::components(color);
  const std::array<Reading, 4> components{{
      {.getter = "components.red", .actual = actual.red, .expected = expected.red},
      {.getter = "components.green", .actual = actual.green, .expected = expected.green},
      {.getter = "components.blue", .actual = actual.blue, .expected = expected.blue},
      {.getter = "components.alpha", .actual = actual.alpha, .expected = expected.alpha},
  }};
  for (const auto &reading : components) {
    check(source, reading, 255.0f, violations);
  }

  // A color is meaningful exactly when its alpha is not zero.
  const bool meaningful = Provider::isMeaningful(color);
  if (meaningful != (expected.alpha != 0)) {
    std::ostringstream out;
    out << "isMeaningful(" << source << ") is " << std::boolalpha << meaningful << ", expected " << !meaningful;
    violations.push_back(out.str());
  }
}

} // namespace detail

/*
 * Returns one line for each rule the provider breaks, or nothing when it meets
 * the contract.
 */
template <typename Provider = HostPlatformColorFunctions>
std::vector<std::string> hostPlatformColorContractViolations()
{
  std::vector<std::string> violations;

  for (const auto &rgba : detail::kColors) {
    const ColorComponents expected{
        .red = static_cast<float>(rgba.red) / 255.0f,
        .green = static_cast<float>(rgba.green) / 255.0f,
        .blue = static_cast<float>(rgba.blue) / 255.0f,
        .alpha = static_cast<float>(rgba.alpha) / 255.0f};
    detail::checkColor<Provider>(
        Provider::fromRGBA(rgba.red, rgba.green, rgba.blue, rgba.alpha), detail::describe(rgba), expected, violations);
  }

  for (const auto &components : detail::kComponents) {
    detail::checkColor<Provider>(
        Provider::fromComponents(components), detail::describe(components), components, violations);
  }

  return violations;
}

} // namespace facebook::react::test
