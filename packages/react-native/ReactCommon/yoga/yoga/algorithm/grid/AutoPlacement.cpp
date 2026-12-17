/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <yoga/algorithm/grid/AutoPlacement.h>

#include <yoga/algorithm/grid/LinePlacement.h>
#include <yoga/debug/AssertFatal.h>
#include <yoga/enums/GridAutoFlow.h>
#include <yoga/node/Node.h>
#include <yoga/style/GridLine.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace facebook::yoga {

namespace {

bool isPlaceable(const Node* child) {
  return child->style().positionType() != PositionType::Absolute &&
      child->style().display() != Display::None;
}

// The first placed area that overlaps the given one, or null. It scans the
// placed areas until it finds one, and a search for a free position can try
// several candidates.
const AutoPlacement::AutoPlacementItem* findOverlap(
    const std::vector<AutoPlacement::AutoPlacementItem>& placed,
    int32_t rowStart,
    int32_t rowEnd,
    int32_t columnStart,
    int32_t columnEnd) {
  for (const auto& area : placed) {
    if (area.rowStart < rowEnd && area.rowEnd > rowStart &&
        area.columnStart < columnEnd && area.columnEnd > columnStart) {
      return &area;
    }
  }
  return nullptr;
}

} // namespace

// 8.5. Grid Item Placement Algorithm
// https://www.w3.org/TR/css-grid-1/#auto-placement-algo
AutoPlacement AutoPlacement::performAutoPlacement(
    Node* node,
    size_t explicitColumnCount,
    size_t explicitRowCount) {
  std::vector<AutoPlacementItem> items;
  items.reserve(node->getChildCount());

  int32_t minColumnStart = 0;
  int32_t minRowStart = 0;
  // Column flow is row flow with the axes exchanged. In column flow the
  // algorithm below runs on the transposed grid: what it calls a column is a
  // row of the grid, and the placements are transposed back at the end.
  const GridAutoFlow autoFlow = node->style().gridAutoFlow();
  const bool isColumnFlow =
      autoFlow == GridAutoFlow::Column || autoFlow == GridAutoFlow::ColumnDense;
  if (isColumnFlow) {
    std::swap(explicitColumnCount, explicitRowCount);
  }
  const auto columnStartOf = [&](const Node* child) -> const GridLine& {
    return isColumnFlow ? child->style().gridRowStart()
                        : child->style().gridColumnStart();
  };
  const auto columnEndOf = [&](const Node* child) -> const GridLine& {
    return isColumnFlow ? child->style().gridRowEnd()
                        : child->style().gridColumnEnd();
  };
  const auto rowStartOf = [&](const Node* child) -> const GridLine& {
    return isColumnFlow ? child->style().gridColumnStart()
                        : child->style().gridRowStart();
  };
  const auto rowEndOf = [&](const Node* child) -> const GridLine& {
    return isColumnFlow ? child->style().gridColumnEnd()
                        : child->style().gridRowEnd();
  };

  auto maxColumnEnd = static_cast<int32_t>(explicitColumnCount);
  auto maxRowEnd = static_cast<int32_t>(explicitRowCount);

  // Dense packing places each item in the first free area, and sparse packing
  // in the first one after the items placed before it
  // https://www.w3.org/TR/css-grid-1/#auto-placement-algo
  const bool isDense = autoFlow == GridAutoFlow::RowDense ||
      autoFlow == GridAutoFlow::ColumnDense;

  // Records a placed grid area and updates the running grid bounds.
  const auto recordGridArea = [&](const AutoPlacementItem& area) {
    yoga::assertFatal(
        area.columnEnd > area.columnStart,
        "Grid item column end must be greater than column start");
    yoga::assertFatal(
        area.rowEnd > area.rowStart,
        "Grid item row end must be greater than row start");
    items.push_back(area);
    minColumnStart = std::min(minColumnStart, area.columnStart);
    minRowStart = std::min(minRowStart, area.rowStart);
    maxColumnEnd = std::max(maxColumnEnd, area.columnEnd);
    maxRowEnd = std::max(maxRowEnd, area.rowEnd);
  };

  const auto explicitColumnLineCount =
      static_cast<int32_t>(explicitColumnCount + 1);
  const auto explicitRowLineCount = static_cast<int32_t>(explicitRowCount + 1);

  // Step 1: Position anything that is not auto-positioned. An item has a
  // definite position in an axis when its start or end is a line number.
  for (Node* child : node->getLayoutChildren()) {
    if (!isPlaceable(child)) {
      continue;
    }

    const auto& gridItemColumnStart = columnStartOf(child);
    const auto& gridItemColumnEnd = columnEndOf(child);
    const auto& gridItemRowStart = rowStartOf(child);
    const auto& gridItemRowEnd = rowEndOf(child);
    const bool hasDefiniteColumn = isDefiniteLine(gridItemColumnStart) ||
        isDefiniteLine(gridItemColumnEnd);
    const bool hasDefiniteRow =
        isDefiniteLine(gridItemRowStart) || isDefiniteLine(gridItemRowEnd);

    if (hasDefiniteColumn && hasDefiniteRow) {
      const auto columnPlacement = resolveLinePlacement(
          gridItemColumnStart, gridItemColumnEnd, explicitColumnLineCount);
      const auto rowPlacement = resolveLinePlacement(
          gridItemRowStart, gridItemRowEnd, explicitRowLineCount);

      recordGridArea(
          AutoPlacementItem{
              .columnStart = columnPlacement.start,
              .columnEnd = columnPlacement.end,
              .rowStart = rowPlacement.start,
              .rowEnd = rowPlacement.end,
              .node = child});
    }
  }

  // Extend the grid to every definite column before step 2, because an item
  // locked to a row starts its search at the first implicit column
  size_t rowLockedItemCount = 0;
  for (Node* child : node->getLayoutChildren()) {
    if (!isPlaceable(child)) {
      continue;
    }
    const auto& gridItemColumnStart = columnStartOf(child);
    const auto& gridItemColumnEnd = columnEndOf(child);
    if (isDefiniteLine(gridItemColumnStart) ||
        isDefiniteLine(gridItemColumnEnd)) {
      const auto columnPlacement = resolveLinePlacement(
          gridItemColumnStart, gridItemColumnEnd, explicitColumnLineCount);
      minColumnStart = std::min(minColumnStart, columnPlacement.start);
      maxColumnEnd = std::max(maxColumnEnd, columnPlacement.end);
    } else if (
        isDefiniteLine(rowStartOf(child)) || isDefiniteLine(rowEndOf(child))) {
      rowLockedItemCount++;
    }
  }

  // Step 2: Process the items locked to a given row (definite row, no definite
  // column), placing each into the first non-overlapping slot to its right.
  // The column after the last item this step placed in each row, sorted by
  // row: in sparse packing a later item in the same row goes past it.
  std::vector<std::pair<int32_t, int32_t>> nextColumnByRow;
  nextColumnByRow.reserve(rowLockedItemCount);
  for (Node* child : node->getLayoutChildren()) {
    if (!isPlaceable(child)) {
      continue;
    }

    const auto& gridItemColumnStart = columnStartOf(child);
    const auto& gridItemColumnEnd = columnEndOf(child);
    const auto& gridItemRowStart = rowStartOf(child);
    const auto& gridItemRowEnd = rowEndOf(child);
    const bool hasDefiniteColumn = isDefiniteLine(gridItemColumnStart) ||
        isDefiniteLine(gridItemColumnEnd);
    const bool hasDefiniteRow =
        isDefiniteLine(gridItemRowStart) || isDefiniteLine(gridItemRowEnd);

    if (hasDefiniteRow && !hasDefiniteColumn) {
      const auto rowPlacement = resolveLinePlacement(
          gridItemRowStart, gridItemRowEnd, explicitRowLineCount);
      const auto rowStart = rowPlacement.start;
      const auto rowEnd = rowPlacement.end;

      const auto columnSpan =
          resolveLinePlacement(
              gridItemColumnStart, gridItemColumnEnd, explicitColumnLineCount)
              .span;

      auto nextColumn = std::lower_bound(
          nextColumnByRow.begin(),
          nextColumnByRow.end(),
          rowStart,
          [](const auto& entry, int32_t row) { return entry.first < row; });
      if (nextColumn == nextColumnByRow.end() ||
          nextColumn->first != rowStart) {
        nextColumn = nextColumnByRow.insert(
            nextColumn, std::pair{rowStart, minColumnStart});
      }
      auto columnStart = isDense ? minColumnStart : nextColumn->second;
      auto columnEnd = columnStart + columnSpan;

      while (const auto* overlap =
                 findOverlap(items, rowStart, rowEnd, columnStart, columnEnd)) {
        columnStart = overlap->columnEnd;
        columnEnd = columnStart + columnSpan;
      }

      recordGridArea(
          AutoPlacementItem{
              .columnStart = columnStart,
              .columnEnd = columnEnd,
              .rowStart = rowStart,
              .rowEnd = rowEnd,
              .node = child});
      nextColumn->second = columnEnd;
    }
  }

  // Step 3: Make the implicit grid at least as wide as the widest span of an
  // item without a definite column
  auto largestColumnSpan = 1;
  for (Node* child : node->getLayoutChildren()) {
    const auto& gridItemColumnStart = columnStartOf(child);
    const auto& gridItemColumnEnd = columnEndOf(child);
    if (isPlaceable(child) && !isDefiniteLine(gridItemColumnStart) &&
        !isDefiniteLine(gridItemColumnEnd)) {
      largestColumnSpan = std::max(
          largestColumnSpan,
          resolveLinePlacement(
              gridItemColumnStart, gridItemColumnEnd, explicitColumnLineCount)
              .span);
    }
  }

  // If the largest span is wider than the current grid, extend the end.
  const auto currentGridWidth = maxColumnEnd - minColumnStart;
  if (largestColumnSpan > currentGridWidth) {
    maxColumnEnd = minColumnStart + largestColumnSpan;
  }

  // Step 4: Position the remaining grid items using the auto-placement cursor.
  std::array<int32_t, 2> autoPlacementCursor = {minColumnStart, minRowStart};
  for (Node* child : node->getLayoutChildren()) {
    if (!isPlaceable(child)) {
      continue;
    }

    const auto& gridItemColumnStart = columnStartOf(child);
    const auto& gridItemColumnEnd = columnEndOf(child);
    const auto& gridItemRowStart = rowStartOf(child);
    const auto& gridItemRowEnd = rowEndOf(child);
    // Steps 1 and 2 placed every item with a definite row
    if (isDefiniteLine(gridItemRowStart) || isDefiniteLine(gridItemRowEnd)) {
      continue;
    }
    const bool hasDefiniteColumn = isDefiniteLine(gridItemColumnStart) ||
        isDefiniteLine(gridItemColumnEnd);

    const auto columnPlacement = resolveLinePlacement(
        gridItemColumnStart, gridItemColumnEnd, explicitColumnLineCount);
    const auto rowPlacement = resolveLinePlacement(
        gridItemRowStart, gridItemRowEnd, explicitRowLineCount);

    // If the item has a definite column position, keep it and search downward
    // for a row where it does not overlap an occupied cell.
    if (hasDefiniteColumn) {
      const auto columnStart = columnPlacement.start;
      const auto columnEnd = columnPlacement.end;

      // Set the cursor to the item's column-start line. In dense packing the
      // search starts from the first row; in sparse packing, if that moves
      // the cursor backwards, advance to the next row.
      const auto previousColumnPosition = autoPlacementCursor[0];
      autoPlacementCursor[0] = columnStart;
      if (isDense) {
        autoPlacementCursor[1] = minRowStart;
      } else if (autoPlacementCursor[0] < previousColumnPosition) {
        autoPlacementCursor[1]++;
      }

      const auto rowSpan = rowPlacement.span;
      while (const auto* overlap = findOverlap(
                 items,
                 autoPlacementCursor[1],
                 autoPlacementCursor[1] + rowSpan,
                 columnStart,
                 columnEnd)) {
        autoPlacementCursor[1] = overlap->rowEnd;
      }

      recordGridArea(
          AutoPlacementItem{
              .columnStart = columnStart,
              .columnEnd = columnEnd,
              .rowStart = autoPlacementCursor[1],
              .rowEnd = autoPlacementCursor[1] + rowSpan,
              .node = child});
    }
    // If the item has an automatic position in both axes, sweep the cursor
    // left-to-right then top-to-bottom until it fits.
    else {
      const auto itemColumnSpan = columnPlacement.span;
      const auto itemRowSpan = rowPlacement.span;

      if (isDense) {
        autoPlacementCursor = {minColumnStart, minRowStart};
      }

      bool foundPosition = false;
      while (!foundPosition) {
        while (autoPlacementCursor[0] + itemColumnSpan <= maxColumnEnd) {
          const auto columnStart = autoPlacementCursor[0];
          const auto columnEnd = columnStart + itemColumnSpan;
          const auto rowStart = autoPlacementCursor[1];
          const auto rowEnd = rowStart + itemRowSpan;

          if (const auto* overlap = findOverlap(
                  items, rowStart, rowEnd, columnStart, columnEnd)) {
            autoPlacementCursor[0] = overlap->columnEnd;
          } else {
            recordGridArea(
                AutoPlacementItem{
                    .columnStart = columnStart,
                    .columnEnd = columnEnd,
                    .rowStart = rowStart,
                    .rowEnd = rowEnd,
                    .node = child});
            foundPosition = true;
            break;
          }
        }

        if (!foundPosition) {
          // Cursor overflowed the grid width; move to the next row.
          autoPlacementCursor[1]++;
          autoPlacementCursor[0] = minColumnStart;
        }
      }
    }
  }

  if (isColumnFlow) {
    for (auto& item : items) {
      std::swap(item.columnStart, item.rowStart);
      std::swap(item.columnEnd, item.rowEnd);
    }
    std::swap(minColumnStart, minRowStart);
    std::swap(maxColumnEnd, maxRowEnd);
  }

  return AutoPlacement{
      .gridItems = std::move(items),
      .minColumnStart = minColumnStart,
      .minRowStart = minRowStart,
      .maxColumnEnd = maxColumnEnd,
      .maxRowEnd = maxRowEnd};
}

ResolvedAutoPlacement ResolvedAutoPlacement::resolveGridItemPlacements(
    Node* node,
    size_t explicitColumnCount,
    size_t explicitRowCount) {
  return resolveGridItemPlacements(
      AutoPlacement::performAutoPlacement(
          node, explicitColumnCount, explicitRowCount));
}

ResolvedAutoPlacement ResolvedAutoPlacement::resolveGridItemPlacements(
    const AutoPlacement& autoPlacement) {
  const int32_t minColumnStart = autoPlacement.minColumnStart;
  const int32_t minRowStart = autoPlacement.minRowStart;

  ResolvedAutoPlacement resolved;
  resolved.minColumnStart = minColumnStart;
  resolved.minRowStart = minRowStart;
  resolved.maxColumnEnd = autoPlacement.maxColumnEnd;
  resolved.maxRowEnd = autoPlacement.maxRowEnd;

  resolved.gridItems.reserve(autoPlacement.gridItems.size());

  for (const auto& placement : autoPlacement.gridItems) {
    resolved.gridItems.emplace_back(
        static_cast<size_t>(placement.columnStart - minColumnStart),
        static_cast<size_t>(placement.columnEnd - minColumnStart),
        static_cast<size_t>(placement.rowStart - minRowStart),
        static_cast<size_t>(placement.rowEnd - minRowStart),
        placement.node);
  }

  return resolved;
}

} // namespace facebook::yoga
