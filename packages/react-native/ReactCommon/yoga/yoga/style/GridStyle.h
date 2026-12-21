/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <memory>
#include <string>

#include <yoga/enums/GridAutoFlow.h>
#include <yoga/style/GridLine.h>
#include <yoga/style/GridTemplateAreas.h>
#include <yoga/style/GridTrackSize.h>

namespace facebook::yoga {

/**
 * The CSS Grid properties of a single node.
 */
struct GridStyle {
  // Grid container properties
  GridTrackList templateColumns{};
  GridTrackList templateRows{};
  GridTrackRepeat templateColumnsRepeat{};
  GridTrackRepeat templateRowsRepeat{};
  GridTrackList autoColumns{};
  GridTrackList autoRows{};
  GridAutoFlow autoFlow = GridAutoFlow::Row;
  GridTemplateAreas templateAreas{};

  // Grid item properties
  GridLine columnStart{};
  GridLine columnEnd{};
  GridLine rowStart{};
  GridLine rowEnd{};
  // The area of the container's grid-template-areas to place the item in.
  // Empty for none.
  std::string area{};

  bool operator==(const GridStyle& other) const = default;
};

/**
 * Storage for a GridStyle which stays empty until the first grid property is
 * set.
 */
class GridStyleStorage {
 public:
  GridStyleStorage() = default;
  GridStyleStorage(GridStyleStorage&&) noexcept = default;
  GridStyleStorage& operator=(GridStyleStorage&&) noexcept = default;

  GridStyleStorage(const GridStyleStorage& other) {
    *this = other;
  }

  GridStyleStorage& operator=(const GridStyleStorage& other) {
    grid_ = other.grid_ == nullptr ? nullptr
                                   : std::make_unique<GridStyle>(*other.grid_);
    return *this;
  }

  const GridStyle& get() const {
    return grid_ == nullptr ? defaults() : *grid_;
  }

  GridStyle& ensure() {
    if (grid_ == nullptr) {
      grid_ = std::make_unique<GridStyle>();
    }
    return *grid_;
  }

  bool operator==(const GridStyleStorage& other) const {
    return grid_ == other.grid_ || get() == other.get();
  }

 private:
  static const GridStyle& defaults() {
    static const GridStyle kDefaults{};
    return kDefaults;
  }

  std::unique_ptr<GridStyle> grid_{};
};

} // namespace facebook::yoga
