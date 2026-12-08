/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#if defined(__ANDROID__) || \
    defined(__ENVIRONMENT_IPHONE_OS_VERSION_MIN_REQUIRED__)
#include "SkiaParagraphLayout.h"
#include "../../SkiaSurface.h"

// Match the ABI of the Skia archives.
#define SK_RELEASE 1
#define SK_GANESH 1
#define SK_DISABLE_LEGACY_SHAPER_FACTORY 1
#include "SkiaColor.h"
#include "include/core/SkPaint.h"
#include "modules/skparagraph/include/FontCollection.h"
#include "modules/skparagraph/include/Paragraph.h"
#include "modules/skparagraph/include/ParagraphBuilder.h"
#ifdef __ANDROID__
#include "../../SkiaAndroidFonts.h"
#include "include/ports/SkFontMgr_android.h"
#include "include/ports/SkFontScanner_FreeType.h"
#include "modules/skunicode/include/SkUnicode_icu.h"
#else
#include <CoreText/CoreText.h>
#include "include/ports/SkFontMgr_mac_ct.h"
#include "modules/skunicode/include/SkUnicode_libgrapheme.h"
#endif
#include <algorithm>
#include <atomic>
#include <cmath>

namespace facebook::react::skia {
namespace {
namespace para = ::skia::textlayout;
void setTextPaint(para::TextStyle& style, const TextAttributes& attributes) {
  const auto foreground =
      toSkColor(attributes.foregroundColor, SK_ColorBLACK, attributes.opacity);
  style.setColor(foreground);
  if (attributes.backgroundColor) {
    SkPaint background;
    background.setColor(toSkColor(
        attributes.backgroundColor, SK_ColorTRANSPARENT, attributes.opacity));
    style.setBackgroundPaint(background);
  }

  switch (attributes.textDecorationLineType.value_or(
      TextDecorationLineType::None)) {
    case TextDecorationLineType::None:
      return;
    case TextDecorationLineType::Underline:
      style.setDecoration(para::kUnderline);
      break;
    case TextDecorationLineType::Strikethrough:
      style.setDecoration(para::kLineThrough);
      break;
    case TextDecorationLineType::UnderlineStrikethrough:
      style.setDecoration(
          static_cast<para::TextDecoration>(
              para::kUnderline | para::kLineThrough));
      break;
  }
  style.setDecorationColor(
      attributes.textDecorationColor ? toSkColor(
                                           attributes.textDecorationColor,
                                           SK_ColorTRANSPARENT,
                                           attributes.opacity)
                                     : foreground);
  switch (attributes.textDecorationStyle.value_or(TextDecorationStyle::Solid)) {
    case TextDecorationStyle::Wavy:
      style.setDecorationStyle(para::kWavy);
      break;
    case TextDecorationStyle::Solid:
      style.setDecorationStyle(para::kSolid);
      break;
    case TextDecorationStyle::Double:
      style.setDecorationStyle(para::kDouble);
      break;
    case TextDecorationStyle::Dotted:
      style.setDecorationStyle(para::kDotted);
      break;
    case TextDecorationStyle::Dashed:
      style.setDecorationStyle(para::kDashed);
      break;
  }
}

float textScale(const TextAttributes& attributes) {
  return attributes.allowFontScaling.value_or(true) &&
          std::isfinite(attributes.fontSizeMultiplier)
      ? attributes.fontSizeMultiplier
      : 1.f;
}

void setUniformLineHeight(
    para::ParagraphStyle& style,
    const AttributedString& text) {
  const auto& fragments = text.getFragments();
  if (fragments.empty())
    return;
  const auto& first = fragments.front().textAttributes;
  const auto height = first.lineHeight * textScale(first);
  if (!std::isfinite(height) || height <= 0)
    return;
  for (const auto& fragment : fragments) {
    const auto& attributes = fragment.textAttributes;
    if (fragment.isAttachment() ||
        attributes.lineHeight * textScale(attributes) != height) {
      return;
    }
  }

  // Fallback faces can have different baselines. For a shared explicit line
  // height use one line box, so their ascents and descents cannot accumulate.
  const auto size =
      (std::isfinite(first.fontSize) && first.fontSize > 0 ? first.fontSize
                                                           : 14.f) *
      textScale(first);
  if (size <= 0)
    return;
  para::StrutStyle strut;
  strut.setFontFamilies({SkString(
      first.fontFamily.empty() ? "sans-serif" : first.fontFamily.c_str())});
  strut.setFontSize(size);
  strut.setHeight(height / size);
  strut.setHeightOverride(true);
  strut.setHalfLeading(true);
  strut.setStrutEnabled(true);
  strut.setForceStrutHeight(true);
  style.setStrutStyle(strut);
}

std::atomic<uint64_t> fontRevision{};
thread_local uint64_t paragraphLayouts{};

struct ParagraphFonts {
  sk_sp<para::FontCollection> collection = sk_make_sp<para::FontCollection>();
#ifdef __ANDROID__
  AndroidFonts::PreparedFamilies families;
  sk_sp<SkUnicode> unicode = SkUnicodes::ICU::Make();
#else
  sk_sp<SkUnicode> unicode = SkUnicodes::Libgrapheme::Make();
  uint64_t generation = fontGeneration();
#endif
  ParagraphFonts() {
    collection->setDefaultFontManager(systemFonts());
  }

  static const sk_sp<SkFontMgr>& systemFonts() {
#ifdef __ANDROID__
    thread_local auto manager =
        SkFontMgr_New_Android(nullptr, SkFontScanner_Make_FreeType());
#else
    const auto current = fontGeneration();
    thread_local auto previous = current;
    thread_local auto manager = SkFontMgr_New_CoreText(nullptr);
    if (current != previous) {
      manager = SkFontMgr_New_CoreText(nullptr);
      previous = current;
    }
#endif
    return manager;
  }
};

std::unique_ptr<para::Paragraph> shape(
    const AttributedString& text,
    float width,
    const ParagraphAttributes& attributes,
    ParagraphFonts& ownedFonts) {
  auto& fonts = ownedFonts.collection;
#ifdef __ANDROID__
  AndroidFonts::prepare(
      text, *fonts, *ParagraphFonts::systemFonts(), ownedFonts.families);
#else
  const auto generation = fontGeneration();
  if (generation != ownedFonts.generation) {
    fonts->setDefaultFontManager(ParagraphFonts::systemFonts());
    fonts->clearCaches();
    ownedFonts.generation = generation;
  }
#endif
  para::ParagraphStyle paragraphStyle;
  // Yoga supplies fractional dp widths after physical-pixel alignment.
  paragraphStyle.setApplyRoundingHack(false);
  if (attributes.maximumNumberOfLines > 0) {
    paragraphStyle.setMaxLines(attributes.maximumNumberOfLines);
    if (attributes.ellipsizeMode != EllipsizeMode::Clip)
      paragraphStyle.setEllipsis(u"…");
  }
  if (!text.getFragments().empty()) {
    const auto alignment = text.getFragments().front().textAttributes.alignment;
    if (alignment == TextAlignment::Center)
      paragraphStyle.setTextAlign(para::TextAlign::kCenter);
    if (alignment == TextAlignment::Right)
      paragraphStyle.setTextAlign(para::TextAlign::kRight);
    if (alignment == TextAlignment::Justified)
      paragraphStyle.setTextAlign(para::TextAlign::kJustify);
  }
  setUniformLineHeight(paragraphStyle, text);
  auto builder = para::ParagraphBuilder::make(paragraphStyle, fonts, ownedFonts.unicode);
  for (const auto& fragment : text.getFragments()) {
    const auto& attributes = fragment.textAttributes;
    para::TextStyle style;
    const float fontSize =
        std::isfinite(attributes.fontSize) ? attributes.fontSize : 14;
    const float size = fontSize * textScale(attributes);
    if (fontSize > 0 && attributes.lineHeight > 0 &&
        std::isfinite(attributes.lineHeight)) {
      style.setHeight(attributes.lineHeight / fontSize);
      style.setHeightOverride(true);
      style.setHalfLeading(true);
    }
    style.setFontSize(size);
    if (!attributes.fontFamily.empty())
      style.setFontFamilies({SkString(attributes.fontFamily)});
    if (std::isfinite(attributes.letterSpacing))
      style.setLetterSpacing(attributes.letterSpacing);
    style.setFontStyle(SkFontStyle(
        static_cast<int>(attributes.fontWeight.value_or(FontWeight::Regular)),
        SkFontStyle::kNormal_Width,
        attributes.fontStyle == FontStyle::Italic
            ? SkFontStyle::kItalic_Slant
            : SkFontStyle::kUpright_Slant));
    setTextPaint(style, attributes);
    builder->pushStyle(style);
    if (fragment.isAttachment()) {
      // Align the bottom of inline attachments to the alphabetic baseline.
      auto size = fragment.parentShadowView.layoutMetrics.frame.size;
      builder->addPlaceholder(
          {SkDoubleToScalar(size.width),
           SkDoubleToScalar(size.height),
           para::PlaceholderAlignment::kBaseline,
           para::TextBaseline::kAlphabetic,
           SkDoubleToScalar(size.height)});
    } else {
      builder->addText(fragment.string.data(), fragment.string.size());
    }
    builder->pop();
  }
  auto paragraph = builder->Build();
  paragraph->layout(width);
  ++paragraphLayouts;
  return paragraph;
}
} // namespace

uint64_t fontGeneration() {
#ifndef __ANDROID__
  static const bool observing = [] {
    CFNotificationCenterAddObserver(
        CFNotificationCenterGetLocalCenter(),
        &fontRevision,
        [](CFNotificationCenterRef,
           void*,
           CFStringRef,
           const void*,
           CFDictionaryRef) { notifyFontChange(); },
        kCTFontManagerRegisteredFontsChangedNotification,
        nullptr,
        CFNotificationSuspensionBehaviorDeliverImmediately);
    return true;
  }();
  (void)observing;
#endif
  return fontRevision.load();
}

void advanceFontGeneration() {
  ++fontRevision;
}

uint64_t paragraphLayoutCountForTesting() {
  return paragraphLayouts;
}

std::unique_ptr<::skia::textlayout::Paragraph> layoutParagraph(
    const AttributedString& text,
    float width,
    const ParagraphAttributes& attributes,
    ParagraphCache cache) {
  if (cache == ParagraphCache::Isolated) {
    // Measured paragraphs can move from the Yoga thread to the mount thread.
    ParagraphFonts fonts;
    fonts.collection->getParagraphCache()->turnOn(false);
    return shape(text, width, attributes, fonts);
  }
  thread_local ParagraphFonts fonts;
  return shape(text, width, attributes, fonts);
}

#ifdef __ANDROID__
void registerFonts() {
  AndroidFonts::registerNatives();
}
#endif

} // namespace facebook::react::skia
#endif
