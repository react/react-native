/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "ConditionalValues.h"

#include <react/renderer/css/CSSSyntaxParser.h>
#include <react/utils/iequals.h>

namespace facebook::react {

namespace {

// Parses `<feature>: <value>` inside the parentheses of a media query.
std::optional<MediaCondition> parseMediaFeatureBlock(
    CSSSyntaxParser& blockParser) {
  const auto featureName = blockParser.consumeComponentValue<std::string_view>(
      CSSDelimiter::OptionalWhitespace,
      [](const CSSPreservedToken& token) -> std::string_view {
        if (token.type() == CSSTokenType::Ident) {
          return token.stringValue();
        }
        return {};
      });
  if (featureName.empty()) {
    return std::nullopt;
  }

  const bool hasColon = blockParser.consumeComponentValue<bool>(
      CSSDelimiter::OptionalWhitespace,
      [](const CSSPreservedToken& token) -> bool {
        return token.type() == CSSTokenType::Delim &&
            token.stringValue() == ":";
      });
  if (!hasColon) {
    return std::nullopt;
  }

  const auto featureValue = blockParser.consumeComponentValue<std::string_view>(
      CSSDelimiter::OptionalWhitespace,
      [](const CSSPreservedToken& token) -> std::string_view {
        if (token.type() == CSSTokenType::Ident) {
          return token.stringValue();
        }
        return {};
      });
  if (featureValue.empty()) {
    return std::nullopt;
  }

  if (iequals(featureName, "prefers-color-scheme")) {
    MediaCondition condition{};
    condition.features |=
        static_cast<MediaFeatureSet>(MediaFeature::ColorScheme);
    if (iequals(featureValue, "light")) {
      condition.colorScheme = ColorScheme::Light;
      return condition;
    }
    if (iequals(featureValue, "dark")) {
      condition.colorScheme = ColorScheme::Dark;
      return condition;
    }
  }

  return std::nullopt;
}

} // namespace

std::optional<MediaCondition> parseMediaCondition(std::string_view query) {
  CSSSyntaxParser parser(query);

  const bool hasAt = parser.consumeComponentValue<bool>(
      CSSDelimiter::OptionalWhitespace,
      [](const CSSPreservedToken& token) -> bool {
        return token.type() == CSSTokenType::Delim &&
            token.stringValue() == "@";
      });
  if (!hasAt) {
    return std::nullopt;
  }

  // `@media(...)`: `media(` is a function token.
  auto condition = parser.consumeComponentValue<std::optional<MediaCondition>>(
      CSSDelimiter::None,
      [](const CSSFunctionBlock& func,
         CSSSyntaxParser& blockParser) -> std::optional<MediaCondition> {
        if (!iequals(func.name, "media")) {
          return std::nullopt;
        }
        return parseMediaFeatureBlock(blockParser);
      });

  // `@media (...)`: `media` is an ident, then a block in parentheses.
  if (!condition.has_value()) {
    const bool hasMediaIdent = parser.consumeComponentValue<bool>(
        CSSDelimiter::None, [](const CSSPreservedToken& token) -> bool {
          return token.type() == CSSTokenType::Ident &&
              iequals(token.stringValue(), "media");
        });
    if (!hasMediaIdent) {
      return std::nullopt;
    }

    condition = parser.consumeComponentValue<std::optional<MediaCondition>>(
        CSSDelimiter::OptionalWhitespace,
        [](const CSSSimpleBlock& block,
           CSSSyntaxParser& blockParser) -> std::optional<MediaCondition> {
          if (block.openBracketType != CSSTokenType::OpenParen) {
            return std::nullopt;
          }
          return parseMediaFeatureBlock(blockParser);
        });
  }

  if (!condition.has_value()) {
    return std::nullopt;
  }

  parser.consumeWhitespace();
  if (!parser.isFinished()) {
    return std::nullopt;
  }

  return condition;
}

} // namespace facebook::react
