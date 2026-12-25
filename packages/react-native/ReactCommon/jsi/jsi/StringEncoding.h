/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <jsi/jsi.h>

#include <string>

namespace facebook::jsi {

/// Same result as `value.utf8(runtime)`, which Hermes computes one character at
/// a time for strings it stores as UTF-16.
std::string utf8FromString(Runtime &runtime, const String &value);

} // namespace facebook::jsi
