/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/style/GridLine.h>
#include <cstdint>

namespace facebook::yoga {

// A resolved grid-line placement: a half-open [start, end) track interval plus
// its span. Line number can be negative to denote an implicit line before the
// explicit grid.
struct LinePlacement {
  int32_t start = 0;
  int32_t end = 0;
  int32_t span = 1;
};

inline bool isDefiniteLine(const GridLine& line) {
  return line.type == GridLineType::Integer && line.integer != 0;
}

// Resolves the start and end line of one axis to zero-based track indices,
// applying the conflict rules of css-grid-1 §8.3.1. `explicitLineCount` is the
// number of explicit tracks plus one. An axis without a definite line returns
// start and end -1, and only its span is meaningful. -1 is also a real
// position (an implicit track before the explicit grid), so callers tell the
// two apart with isDefiniteLine, not by the value.
LinePlacement resolveLinePlacement(
    const GridLine& startLine,
    const GridLine& endLine,
    int32_t explicitLineCount);

} // namespace facebook::yoga
