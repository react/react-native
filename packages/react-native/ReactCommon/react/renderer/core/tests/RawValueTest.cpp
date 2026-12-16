/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>
#include <hermes/hermes.h>
#include <react/renderer/core/RawValue.h>

using namespace facebook;
using namespace facebook::react;

TEST(RawValueTest, intValueDoesNotOverflow) {
  auto runtime = facebook::hermes::makeHermesRuntime();
  auto rawValue = RawValue(*runtime, jsi::Value(*runtime, 4294967040.0));
  EXPECT_EQ((int64_t)rawValue, 4294967040);
  EXPECT_EQ((int)rawValue, static_cast<int>(4294967040));

  rawValue = RawValue(folly::dynamic(4294967040.0));
  EXPECT_EQ((int64_t)rawValue, 4294967040);
  EXPECT_EQ((int)rawValue, static_cast<int>(4294967040));
}

TEST(RawValueTest, forEachEntryKeepsTheJSIOrder) {
  auto runtime = facebook::hermes::makeHermesRuntime();
  auto value = runtime->evaluateJavaScript(
      std::make_shared<jsi::StringBuffer>(
          "({b: 1, a: 2, skipped: undefined, c: null})"),
      "test.js");
  auto rawValue = RawValue(*runtime, value);

  std::vector<std::string> keys;
  EXPECT_TRUE(rawValue.forEachEntry(
      [&](std::string_view key, const RawValue& /*entry*/) {
        keys.emplace_back(key);
      }));
  EXPECT_EQ(keys, (std::vector<std::string>{"b", "a", "c"}));
}

TEST(RawValueTest, forEachEntryVisitsADynamicObject) {
  auto rawValue = RawValue(folly::dynamic::object("a", 1)("b", 2));

  int sum = 0;
  EXPECT_TRUE(
      rawValue.forEachEntry([&](std::string_view /*key*/,
                                const RawValue& entry) { sum += (int)entry; }));
  EXPECT_EQ(sum, 3);
}

TEST(RawValueTest, forEachEntryRejectsValuesThatAreNotObjects) {
  auto noop = [](std::string_view /*key*/, const RawValue& /*entry*/) {};
  EXPECT_FALSE(RawValue(folly::dynamic(1)).forEachEntry(noop));
  EXPECT_FALSE(RawValue(folly::dynamic::array(1, 2)).forEachEntry(noop));
  EXPECT_FALSE(RawValue(folly::dynamic(nullptr)).forEachEntry(noop));

  auto runtime = facebook::hermes::makeHermesRuntime();
  auto array = runtime->evaluateJavaScript(
      std::make_shared<jsi::StringBuffer>("[1, 2]"), "test.js");
  EXPECT_FALSE(RawValue(*runtime, array).forEachEntry(noop));
  EXPECT_FALSE(RawValue(*runtime, jsi::Value(1)).forEachEntry(noop));
}
