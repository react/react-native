/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "FantomCardElement.h"

namespace facebook::react {

std::optional<std::string_view> FantomCardElementProps::getTagName() const {
  auto name = nodeName.view();
  return name.empty() ? std::string_view{"card"} : name;
}

} // namespace facebook::react
