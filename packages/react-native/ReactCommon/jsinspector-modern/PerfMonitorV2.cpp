/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "PerfMonitorV2.h"
#include "HostTarget.h"

#include <folly/json.h>
#include <react/timing/primitives.h>

namespace facebook::react::jsinspector_modern {

void PerfMonitorUpdateHandler::handlePerfIssueAdded(
    const std::string& message) {
  folly::dynamic payload;
  try {
    payload = folly::parseJson(message);
  } catch (const std::exception&) {
    return;
  }

  if (!payload.isObject()) {
    return;
  }

  const auto* name = payload.get_ptr("name");
  if (name == nullptr || !name->isString()) {
    return;
  }

  auto optionalString = [&](const char* key) -> std::optional<std::string> {
    const auto* field = payload.get_ptr(key);
    if (field == nullptr || field->isNull() || !field->isString()) {
      return std::nullopt;
    }
    return field->asString();
  };

  delegate_.unstable_onPerfIssueAdded(
      PerfIssuePayload{
          .name = name->asString(),
          .severity = optionalString("severity"),
          .description = optionalString("description"),
          .learnMoreUrl = optionalString("learnMoreUrl"),
      });
}

} // namespace facebook::react::jsinspector_modern
