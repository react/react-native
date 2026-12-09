/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>
#include <react/renderer/attributedstring/AttributedString.h>
#include <react/renderer/attributedstring/ParagraphAttributes.h>
#include <memory>

namespace skia::textlayout {
class Paragraph;
}

namespace facebook::react::skia {
uint64_t fontGeneration();
void advanceFontGeneration();

enum class ParagraphCache { ThreadLocal, Isolated };
std::unique_ptr<::skia::textlayout::Paragraph> layoutParagraph(
    const AttributedString& text,
    float width,
    const ParagraphAttributes& attributes,
    ParagraphCache cache = ParagraphCache::ThreadLocal);
} // namespace facebook::react::skia
