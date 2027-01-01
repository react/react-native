/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace facebook::yoga {

// A named area of grid-template-areas, as the grid lines that bound it, which
// are numbered as in grid-row-start: the first line is 1.
struct GridNamedArea {
  std::string name;
  int32_t rowStart = 0;
  int32_t rowEnd = 0;
  int32_t columnStart = 0;
  int32_t columnEnd = 0;

  bool operator==(const GridNamedArea& other) const = default;
};

// https://www.w3.org/TR/css-grid-1/#grid-template-areas-property
struct GridTemplateAreas {
  // The rows and columns of the template, null cells included. The explicit
  // grid has at least as many.
  size_t rowCount = 0;
  size_t columnCount = 0;
  std::vector<GridNamedArea> areas{};

  const GridNamedArea* find(const std::string& name) const {
    for (const auto& area : areas) {
      if (area.name == name) {
        return &area;
      }
    }
    return nullptr;
  }

  bool operator==(const GridTemplateAreas& other) const = default;
};

} // namespace facebook::yoga
