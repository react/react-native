/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#if defined(RN_SERIALIZABLE_STATE) && defined(PROPS_DIFF_GOLDENS_PATH)

#include <folly/json.h>
#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/test_utils/PropsPayloads.h>

#include <fstream>

namespace facebook::react {

template <typename PropsT>
void expectMainPropsDiff(const std::string& component) {
  ASSERT_FALSE(ReactNativeFeatureFlags::enableBinaryPropsAndroid());
  std::ifstream input(PROPS_DIFF_GOLDENS_PATH);
  ASSERT_TRUE(input.good());
  auto fixtures =
      folly::parseJson(std::string{std::istreambuf_iterator<char>{input}, {}});
  const auto& golden = fixtures["components"][component];
  ContextContainer container;
  PropsParserContext context{-1, container};
  RawPropsParser parser;
  parser.prepare<PropsT>();
  auto previous = std::make_shared<const PropsT>();
  for (size_t i = 0; i < golden["commits"].size(); ++i) {
    RawProps raw(golden["commits"][i]);
    raw.parse(parser);
    auto props = std::make_shared<const PropsT>(context, *previous, raw);
    auto actual = props->getDiffProps(i == 0 ? nullptr : previous.get());
    EXPECT_TRUE(detail::payloadValuesMatch(actual, golden["expected"][i]))
        << component << " commit " << i << "\nactual: " << actual
        << "\nexpected: " << golden["expected"][i];
    previous = std::move(props);
  }
}

} // namespace facebook::react

#endif
