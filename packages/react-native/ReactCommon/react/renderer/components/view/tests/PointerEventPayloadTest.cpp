/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <hermes/hermes.h>
#include <jsi/jsi.h>
#include <react/renderer/components/view/PointerEvent.h>

namespace facebook::react {

TEST(PointerEventPayloadTest, publishesPropertiesOnDistinctRuntimes) {
  PointerEvent event{};
  event.pointerId = 2;
  event.pointerType = "touch";
  event.clientPoint = {4, 5};
  event.isPrimary = true;

  auto firstRuntime = hermes::makeHermesRuntime();
  auto secondRuntime = hermes::makeHermesRuntime();
  for (auto* runtime :
       {firstRuntime.get(), secondRuntime.get(), firstRuntime.get()}) {
    auto object = event.asJSIValue(*runtime).asObject(*runtime);
    EXPECT_EQ(object.getProperty(*runtime, "pointerId").asNumber(), 2);
    EXPECT_EQ(object.getProperty(*runtime, "clientX").asNumber(), 4);
    EXPECT_EQ(object.getProperty(*runtime, "x").asNumber(), 4);
    EXPECT_TRUE(object.getProperty(*runtime, "isPrimary").getBool());
  }
}

} // namespace facebook::react
