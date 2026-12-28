/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <vector>

#include <react/runtime/JSEvaluationObserver.h>

using namespace facebook::react;

namespace {

// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
std::vector<std::string> firstSeen;
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
std::vector<std::string> secondSeen;

void recordFirst(
    JSEvaluationKind /*kind*/,
    const uint8_t* /*data*/,
    size_t /*size*/,
    const std::string& sourceURL) {
  firstSeen.push_back(sourceURL);
}

void recordSecond(
    JSEvaluationKind /*kind*/,
    const uint8_t* /*data*/,
    size_t /*size*/,
    const std::string& sourceURL) {
  secondSeen.push_back(sourceURL);
}

[[noreturn]] void throwing(
    JSEvaluationKind /*kind*/,
    const uint8_t* /*data*/,
    size_t /*size*/,
    const std::string& /*sourceURL*/) {
  throw std::runtime_error("observer failed");
}

void notify(const std::string& sourceURL) {
  notifyJSEvaluation(JSEvaluationKind::Bundle, nullptr, 0, sourceURL);
}

} // namespace

TEST(JSEvaluationObserver, EveryObserverSeesEachEvaluationUntilRemoved) {
  firstSeen.clear();
  secondSeen.clear();
  addJSEvaluationObserver(recordFirst);
  addJSEvaluationObserver(recordSecond);
  addJSEvaluationObserver(recordFirst);

  notify("a.bundle");
  removeJSEvaluationObserver(recordFirst);
  notify("b.bundle");
  removeJSEvaluationObserver(recordSecond);
  notify("c.bundle");

  EXPECT_EQ(firstSeen, std::vector<std::string>{"a.bundle"});
  EXPECT_EQ(secondSeen, (std::vector<std::string>{"a.bundle", "b.bundle"}));
}

TEST(JSEvaluationObserver, AddingReportsEvaluationsAlreadyMade) {
  const auto before = addJSEvaluationObserver(recordFirst);
  removeJSEvaluationObserver(recordFirst);

  notify("a.bundle");
  notify("b.bundle");

  EXPECT_EQ(addJSEvaluationObserver(recordFirst), before + 2);
  removeJSEvaluationObserver(recordFirst);
}

TEST(JSEvaluationObserver, AThrowingObserverDoesNotStopOthers) {
  secondSeen.clear();
  addJSEvaluationObserver(throwing);
  addJSEvaluationObserver(recordSecond);

  EXPECT_NO_THROW(notify("a.bundle"));

  removeJSEvaluationObserver(throwing);
  removeJSEvaluationObserver(recordSecond);
  EXPECT_EQ(secondSeen, std::vector<std::string>{"a.bundle"});
}
