/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

namespace fbsystrace {
template <const char *, int>
struct FbSystraceSection {
  template <typename... Args>
  explicit FbSystraceSection(Args &&...)
  {
  }
};
} // namespace fbsystrace
