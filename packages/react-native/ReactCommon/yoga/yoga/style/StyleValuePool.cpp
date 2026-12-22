/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <yoga/style/StyleValuePool.h>

namespace facebook::yoga {

FloatOptional StyleValuePool::resolveLength(
    StyleValueHandle handle,
    float referenceLength) const {
  const float value = getStoredValue(handle);
  return FloatOptional{
      handle.isPoint() ? value : value * referenceLength * 0.01f};
}

} // namespace facebook::yoga
