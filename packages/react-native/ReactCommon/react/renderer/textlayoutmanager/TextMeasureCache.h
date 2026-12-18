/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#include <bit>
#include <cstdint>
#include <functional>
#include <limits>
#include <type_traits>

#include <React/RendererCore.h>
#include <React/Utils.h>
#include <react/renderer/attributedstring/AttributedString.h>
#include <react/renderer/attributedstring/ParagraphAttributes.h>
#include <react/utils/FloatComparison.h>
#include <react/utils/SimpleThreadSafeCache.h>

namespace facebook::react {

struct LineMeasurement {
  std::string text;
  Rect frame;
  Float descender;
  Float capHeight;
  Float ascender;
  Float xHeight;

  LineMeasurement(std::string text, Rect frame, Float descender, Float capHeight, Float ascender, Float xHeight);

  LineMeasurement(const folly::dynamic &data);

  bool operator==(const LineMeasurement &rhs) const;

  static inline Float baseline(const std::vector<LineMeasurement> &lines)
  {
    if (!lines.empty()) {
      return lines[0].ascender;
    }
    return 0;
  }
};

using LinesMeasurements = std::vector<LineMeasurement>;

/*
 * Describes a result of text measuring.
 */
class TextMeasurement final {
 public:
  class Attachment final {
   public:
    Rect frame;
    bool isClipped;
  };

  using Attachments = std::vector<Attachment>;

  Size size;
  Attachments attachments;
};

// The Key type that is used for Text Measure Cache.
// The equivalence and hashing operations of this are defined to respect the
// nature of text measuring.
class TextMeasureCacheKey final {
 public:
  AttributedString attributedString{};
  ParagraphAttributes paragraphAttributes{};
  LayoutConstraints layoutConstraints{};
  // The measured size depends on the pixel scale factor because layout metrics
  // are rounded to the pixel grid. Two otherwise-identical measures at different
  // densities are not interchangeable, so the scale factor is part of the key.
  Float pointScaleFactor{};
};

// The Key type that is used for Line Measure Cache.
// The equivalence and hashing operations of this are defined to respect the
// nature of text measuring.
class LineMeasureCacheKey final {
 public:
  AttributedString attributedString{};
  ParagraphAttributes paragraphAttributes{};
  Size size{};
};

/**
 * Cache key, mapping an AttributedString under given constraints, to a prepared
 * (laid out and drawable) representation of the text.
 */
class PreparedTextCacheKey final {
 public:
  AttributedString attributedString{};
  ParagraphAttributes paragraphAttributes{};
  LayoutConstraints layoutConstraints{};
  // A prepared layout is rounded to the pixel grid, so it is only reusable at
  // the pixel scale factor it was laid out at.
  Float pointScaleFactor{};
};

/*
 * Maximum size of the Cache.
 * The number was empirically chosen based on approximation of an average amount
 * of meaningful measures per surface.
 */
constexpr auto kSimpleThreadSafeCacheSizeCap = size_t{1024};

/*
 * Thread-safe, evicting hash table designed to store text measurement
 * information.
 */
using TextMeasureCache = SimpleThreadSafeCache<TextMeasureCacheKey, TextMeasurement, kSimpleThreadSafeCacheSizeCap>;

/*
 * Thread-safe, evicting hash table designed to store line measurement
 * information.
 */
using LineMeasureCache = SimpleThreadSafeCache<LineMeasureCacheKey, LinesMeasurements, kSimpleThreadSafeCacheSizeCap>;

inline bool areTextAttributesEquivalentLayoutWise(const TextAttributes &lhs, const TextAttributes &rhs)
{
  // Here we check all attributes that affect layout metrics and don't check any
  // attributes that affect only a decorative aspect of displayed text (like
  // colors).
  return std::tie(
             lhs.fontFamily,
             lhs.fontWeight,
             lhs.fontStyle,
             lhs.fontVariant,
             lhs.fontVariationSettings,
             lhs.allowFontScaling,
             lhs.dynamicTypeRamp,
             lhs.textTransform,
             lhs.baseWritingDirection,
             lhs.lineBreakStrategy,
             lhs.lineBreakMode,
             lhs.layoutDirection,
             lhs.alignment) ==
      std::tie(
             rhs.fontFamily,
             rhs.fontWeight,
             rhs.fontStyle,
             rhs.fontVariant,
             rhs.fontVariationSettings,
             rhs.allowFontScaling,
             rhs.dynamicTypeRamp,
             rhs.textTransform,
             rhs.baseWritingDirection,
             rhs.lineBreakStrategy,
             rhs.lineBreakMode,
             rhs.layoutDirection,
             rhs.alignment) &&
      exactFloatEquality(lhs.fontSize, rhs.fontSize) &&
      exactFloatEquality(lhs.fontSizeMultiplier, rhs.fontSizeMultiplier) &&
      exactFloatEquality(lhs.letterSpacing, rhs.letterSpacing) && exactFloatEquality(lhs.lineHeight, rhs.lineHeight) &&
      exactFloatEquality(lhs.maxFontSizeMultiplier, rhs.maxFontSizeMultiplier) && lhs.textEffects == rhs.textEffects;
}

namespace detail {

// Give every NaN one encoding and collapse the signed zeros
inline constexpr auto textCacheFloatBits = []<typename T>(T value) {
  using Bits = std::conditional_t<sizeof(T) == sizeof(uint32_t), uint32_t, uint64_t>;
  static_assert(std::numeric_limits<T>::is_iec559 && (sizeof(T) == sizeof(uint32_t) || sizeof(T) == sizeof(uint64_t)));
  constexpr auto infinity = std::bit_cast<Bits>(std::numeric_limits<T>::infinity());
  constexpr auto canonicalNaN = std::bit_cast<Bits>(std::numeric_limits<T>::quiet_NaN());
  const auto bits = std::bit_cast<Bits>(value);
  const auto magnitude = bits << 1;
  return magnitude > (infinity << 1) ? canonicalNaN : (magnitude == 0 ? Bits{0} : bits);
};

inline void combineTextCacheFloatPair(size_t &seed, Float first, Float second)
{
  const auto firstBits = textCacheFloatBits(first);
  const auto secondBits = textCacheFloatBits(second);
  if constexpr (sizeof(Float) == sizeof(uint32_t) && sizeof(size_t) == sizeof(uint64_t)) {
    const auto pair = (static_cast<uint64_t>(firstBits) << 32) | secondBits;
    // Fold high bits down at different offsets so power-of-two bucket indexes see both floats
    facebook::react::hash_combine(seed, pair ^ (pair >> 16) ^ (pair >> 47));
  } else {
    facebook::react::hash_combine(seed, firstBits, secondBits);
  }
}

template <typename... DisplayOptionals>
void combineTextCacheOptionals(size_t &seed, const TextAttributes &attributes, const DisplayOptionals &...display)
{
  facebook::react::hash_combine_optionals(
      seed,
      attributes.fontWeight,
      attributes.fontStyle,
      attributes.fontVariant,
      attributes.fontVariationSettings,
      attributes.allowFontScaling,
      attributes.dynamicTypeRamp,
      attributes.alignment,
      display...);
}

template <bool IncludeDisplayAttributes>
size_t hashCacheTextAttributes(const TextAttributes &attributes)
{
  auto seed = std::hash<std::string>{}(attributes.fontFamily);
  facebook::react::hash_combine(seed, textCacheFloatBits(attributes.maxFontSizeMultiplier));
  combineTextCacheFloatPair(seed, attributes.fontSize, attributes.fontSizeMultiplier);
  combineTextCacheFloatPair(seed, attributes.letterSpacing, attributes.lineHeight);
  if constexpr (IncludeDisplayAttributes) {
    size_t textEffectsHash = 0;
    for (const auto &effect : attributes.textEffects) {
      facebook::react::hash_combine(textEffectsHash, effect);
    }
    facebook::react::hash_combine(
        seed,
        attributes.foregroundColor,
        attributes.backgroundColor,
        attributes.textDecorationColor,
        attributes.textShadowColor,
        textEffectsHash);
    combineTextCacheFloatPair(seed, attributes.opacity, attributes.textShadowRadius);
    if (attributes.textShadowOffset) {
      combineTextCacheFloatPair(seed, attributes.textShadowOffset->width, attributes.textShadowOffset->height);
    }
    combineTextCacheOptionals(
        seed,
        attributes,
        attributes.textTransform,
        attributes.baseWritingDirection,
        attributes.lineBreakStrategy,
        attributes.lineBreakMode,
        attributes.textDecorationLineType,
        attributes.textDecorationStyle,
        attributes.isHighlighted,
        attributes.isPressable,
        attributes.layoutDirection,
        attributes.accessibilityRole,
        attributes.role);
  } else {
    combineTextCacheOptionals(seed, attributes);
  }
  return seed;
}

} // namespace detail

// Hash a subset of the attributes compared by areTextAttributesEquivalentLayoutWise
inline size_t textAttributesHashLayoutWise(const TextAttributes &attributes)
{
  return detail::hashCacheTextAttributes<false>(attributes);
}

inline bool areAttributedStringFragmentsEquivalentLayoutWise(
    const AttributedString::Fragment &lhs,
    const AttributedString::Fragment &rhs)
{
  return lhs.string == rhs.string && areTextAttributesEquivalentLayoutWise(lhs.textAttributes, rhs.textAttributes) &&
      // LayoutMetrics of an attachment fragment affects the size of a measured
      // attributed string.
      (!lhs.isAttachment() || (lhs.parentShadowView.layoutMetrics == rhs.parentShadowView.layoutMetrics));
}

inline bool areAttributedStringFragmentsEquivalentDisplayWise(
    const AttributedString::Fragment &lhs,
    const AttributedString::Fragment &rhs)
{
  return lhs.string == rhs.string && lhs.textAttributes.equalsForTextCache(rhs.textAttributes) &&
      // LayoutMetrics of an attachment fragment affects the size of a measured
      // attributed string.
      (!lhs.isAttachment() || (lhs.parentShadowView.layoutMetrics == rhs.parentShadowView.layoutMetrics));
}

inline size_t attributedStringFragmentHashLayoutWise(const AttributedString::Fragment &fragment)
{
  // Here we are not taking `isAttachment` and `layoutMetrics` into account
  // because they are logically interdependent and this can break an invariant
  // between hash and equivalence functions (and cause cache misses).
  auto seed = std::hash<std::string>{}(fragment.string);
  facebook::react::hash_combine(seed, textAttributesHashLayoutWise(fragment.textAttributes));
  return seed;
}

inline size_t attributedStringFragmentHashDisplayWise(const AttributedString::Fragment &fragment)
{
  // Here we are not taking `isAttachment` and `layoutMetrics` into account
  // because they are logically interdependent and this can break an invariant
  // between hash and equivalence functions (and cause cache misses).
  auto seed = std::hash<std::string>{}(fragment.string);
  facebook::react::hash_combine(seed, detail::hashCacheTextAttributes<true>(fragment.textAttributes));
  return seed;
}

inline bool areAttributedStringsEquivalentLayoutWise(const AttributedString &lhs, const AttributedString &rhs)
{
  auto &lhsFragment = lhs.getFragments();
  auto &rhsFragment = rhs.getFragments();

  if (lhsFragment.size() != rhsFragment.size()) {
    return false;
  }

  auto size = lhsFragment.size();
  for (auto i = size_t{0}; i < size; i++) {
    if (!areAttributedStringFragmentsEquivalentLayoutWise(lhsFragment.at(i), rhsFragment.at(i))) {
      return false;
    }
  }

  return true;
}

inline bool areAttributedStringsEquivalentDisplayWise(const AttributedString &lhs, const AttributedString &rhs)
{
  auto &lhsFragment = lhs.getFragments();
  auto &rhsFragment = rhs.getFragments();

  if (lhsFragment.size() != rhsFragment.size()) {
    return false;
  }

  auto size = lhsFragment.size();
  for (size_t i = 0; i < size; i++) {
    if (!areAttributedStringFragmentsEquivalentDisplayWise(lhsFragment.at(i), rhsFragment.at(i))) {
      return false;
    }
  }

  return true;
}

inline size_t attributedStringHashLayoutWise(const AttributedString &attributedString)
{
  auto seed = size_t{0};

  for (const auto &fragment : attributedString.getFragments()) {
    facebook::react::hash_combine(seed, attributedStringFragmentHashLayoutWise(fragment));
  }

  return seed;
}

inline size_t attributedStringHashDisplayWise(const AttributedString &attributedString)
{
  size_t seed = 0;

  for (const auto &fragment : attributedString.getFragments()) {
    facebook::react::hash_combine(seed, attributedStringFragmentHashDisplayWise(fragment));
  }

  return seed;
}

inline bool operator==(const TextMeasureCacheKey &lhs, const TextMeasureCacheKey &rhs)
{
  return areAttributedStringsEquivalentLayoutWise(lhs.attributedString, rhs.attributedString) &&
      lhs.paragraphAttributes.equalsForTextCache(rhs.paragraphAttributes) &&
      lhs.layoutConstraints == rhs.layoutConstraints && exactFloatEquality(lhs.pointScaleFactor, rhs.pointScaleFactor);
}

inline bool operator==(const LineMeasureCacheKey &lhs, const LineMeasureCacheKey &rhs)
{
  return areAttributedStringsEquivalentLayoutWise(lhs.attributedString, rhs.attributedString) &&
      lhs.paragraphAttributes.equalsForTextCache(rhs.paragraphAttributes) && lhs.size == rhs.size;
}

/*
 * Data detection skips links inside a nested Text whose role differs from the
 * root Text's role, so with `dataDetectorType` set the prepared layout also
 * depends on the root's role. Fragments already carry their own roles.
 */
inline bool usesDataDetectors(const ParagraphAttributes &paragraphAttributes)
{
  return paragraphAttributes.dataDetectorType.has_value() &&
      *paragraphAttributes.dataDetectorType != DataDetectorType::None;
}

inline bool operator==(const PreparedTextCacheKey &lhs, const PreparedTextCacheKey &rhs)
{
  if (!(areAttributedStringsEquivalentDisplayWise(lhs.attributedString, rhs.attributedString) &&
        lhs.paragraphAttributes.equalsForTextCache(rhs.paragraphAttributes) &&
        lhs.layoutConstraints == rhs.layoutConstraints &&
        exactFloatEquality(lhs.pointScaleFactor, rhs.pointScaleFactor))) {
    return false;
  }
  if (!usesDataDetectors(lhs.paragraphAttributes)) {
    return true;
  }
  const auto &lhsBase = lhs.attributedString.getBaseTextAttributes();
  const auto &rhsBase = rhs.attributedString.getBaseTextAttributes();
  return lhsBase.accessibilityRole == rhsBase.accessibilityRole && lhsBase.role == rhsBase.role;
}

namespace detail {

inline size_t hashConstrainedTextCacheKey(
    size_t seed,
    const ParagraphAttributes &paragraphAttributes,
    const LayoutConstraints &constraints,
    Float pointScaleFactor)
{
  facebook::react::hash_combine(
      seed,
      hashParagraphAttributes(paragraphAttributes, textCacheFloatBits),
      constraints,
      textCacheFloatBits(pointScaleFactor));
  return seed;
}

} // namespace detail

} // namespace facebook::react

namespace std {

template <>
struct hash<facebook::react::TextMeasureCacheKey> {
  size_t operator()(const facebook::react::TextMeasureCacheKey &key) const
  {
    return facebook::react::detail::hashConstrainedTextCacheKey(
        attributedStringHashLayoutWise(key.attributedString),
        key.paragraphAttributes,
        key.layoutConstraints,
        key.pointScaleFactor);
  }
};

template <>
struct hash<facebook::react::LineMeasureCacheKey> {
  size_t operator()(const facebook::react::LineMeasureCacheKey &key) const
  {
    return facebook::react::hash_combine(
        attributedStringHashLayoutWise(key.attributedString),
        facebook::react::detail::hashParagraphAttributes(
            key.paragraphAttributes, facebook::react::detail::textCacheFloatBits),
        key.size);
  }
};

template <>
struct hash<facebook::react::PreparedTextCacheKey> {
  size_t operator()(const facebook::react::PreparedTextCacheKey &key) const
  {
    auto seed = facebook::react::detail::hashConstrainedTextCacheKey(
        attributedStringHashDisplayWise(key.attributedString),
        key.paragraphAttributes,
        key.layoutConstraints,
        key.pointScaleFactor);
    if (facebook::react::usesDataDetectors(key.paragraphAttributes)) {
      const auto &base = key.attributedString.getBaseTextAttributes();
      facebook::react::hash_combine(seed, base.accessibilityRole, base.role);
    }
    return seed;
  }
};

} // namespace std
