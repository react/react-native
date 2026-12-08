/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <yoga/Yoga.h>

#include <yoga/algorithm/PixelGrid.h>
#include <yoga/numeric/Comparison.h>

#include <cmath>

namespace facebook::yoga {

namespace {

double roundValueToPixelGridDouble(
    const double value,
    const double pointScaleFactor,
    const bool forceCeil,
    const bool forceFloor) {
  double scaledValue = value * pointScaleFactor;
  // We want to calculate `fractional` such that `floor(scaledValue) =
  // scaledValue
  // - fractional`.
  //
  // `copysign(x - trunc(x), x)` is bit-identical to `fmod(x, 1.0)` for every
  // double (including -0.0, infinities and NaN) but avoids the libm `fmod`
  // loop, which is slow on some platforms (e.g. Android's bionic). This
  // function runs six times per node on every layout pass.
  double fractional =
      std::copysign(scaledValue - std::trunc(scaledValue), scaledValue);
  if (fractional < 0) {
    // This branch is for handling negative numbers for `value`.
    //
    // Regarding `floor` and `ceil`. Note that for a number x, `floor(x) <= x <=
    // ceil(x)` even for negative numbers. Here are a couple of examples:
    //   - x =  2.2: floor( 2.2) =  2, ceil( 2.2) =  3
    //   - x = -2.2: floor(-2.2) = -3, ceil(-2.2) = -2
    //
    // Regarding `fmodf`. For fractional negative numbers, `fmodf` returns a
    // negative number. For example, `fmodf(-2.2) = -0.2`. However, we want
    // `fractional` to be the number such that subtracting it from `value` will
    // give us `floor(value)`. In the case of negative numbers, adding 1 to
    // `fmodf(value)` gives us this. Let's continue the example from above:
    //   - fractional = fmodf(-2.2) = -0.2
    //   - Add 1 to the fraction: fractional2 = fractional + 1 = -0.2 + 1 = 0.8
    //   - Finding the `floor`: -2.2 - fractional2 = -2.2 - 0.8 = -3
    ++fractional;
  }
  if (yoga::inexactEquals(fractional, 0)) {
    // First we check if the value is already rounded
    scaledValue = scaledValue - fractional;
  } else if (yoga::inexactEquals(fractional, 1.0)) {
    scaledValue = scaledValue - fractional + 1.0;
  } else if (forceCeil) {
    // Next we check if we need to use forced rounding
    scaledValue = scaledValue - fractional + 1.0;
  } else if (forceFloor) {
    scaledValue = scaledValue - fractional;
  } else {
    // Finally we just round the value
    scaledValue = scaledValue - fractional +
        (!std::isnan(fractional) &&
                 (fractional > 0.5 || yoga::inexactEquals(fractional, 0.5))
             ? 1.0
             : 0.0);
  }
  return (std::isnan(scaledValue) || std::isnan(pointScaleFactor))
      ? YGUndefined
      : scaledValue / pointScaleFactor;
}

} // namespace

float roundValueToPixelGrid(
    const double value,
    const double pointScaleFactor,
    const bool forceCeil,
    const bool forceFloor) {
  return static_cast<float>(roundValueToPixelGridDouble(
      value, pointScaleFactor, forceCeil, forceFloor));
}

namespace {

// Sizes depend on the rounded absolute edges. Text uses outward rounding so
// that a measured glyph cannot be clipped.
float roundedSize(double start, double length, double scale, bool text) {
  const double pixels = length * scale;
  if (text && inexactEquals(std::round(pixels), pixels)) {
    return static_cast<float>(std::round(pixels) / scale);
  }
  return static_cast<float>(
      roundValueToPixelGridDouble(start + length, scale, text, false) -
      roundValueToPixelGridDouble(start, scale, false, text));
}

} // namespace

struct PixelGridProjection {
  struct Frame {
    float left, top, width, height;

    bool operator==(const Frame&) const = default;

    static Frame fromLayout(const LayoutResults& layout) {
      return {
          layout.position(PhysicalEdge::Left),
          layout.position(PhysicalEdge::Top),
          layout.dimension(Dimension::Width),
          layout.dimension(Dimension::Height)};
    }

    Frame rounded(double x, double y, double scale, bool text) const {
      if (scale == 0) {
        return *this;
      }
      return {
          roundValueToPixelGrid(left, scale, false, text),
          roundValueToPixelGrid(top, scale, false, text),
          roundedSize(x, width, scale, text),
          roundedSize(y, height, scale, text)};
    }

    void store(LayoutResults& layout) const {
      layout.position_[to_underlying(PhysicalEdge::Left)] = left;
      layout.position_[to_underlying(PhysicalEdge::Top)] = top;
      layout.setDimension(Dimension::Width, width);
      layout.setDimension(Dimension::Height, height);
    }
  };

  using GridWindow = LayoutResults::GridWindow;

  // Above this magnitude, avoid relying on subpixel phase arithmetic.
  // Traversing the subtree still produces the same result as a fresh
  // projection.
  static bool canCachePhase(double pixels) {
    return std::abs(pixels) <= 0x1p24;
  }

  // Distances in physical pixels to the nearest change in either rounded edge.
  // Intersection over descendants gives translations safe for the whole
  // subtree.
  struct PhaseRange {
    double before{}, after{};

    static PhaseRange
    forSize(double origin, double length, double scale, bool text) {
      const double pixels = length * scale;
      if (!canCachePhase(origin * scale) ||
          !canCachePhase((origin + length) * scale)) {
        return {};
      }
      if (pixels == std::round(pixels)) {
        return {INFINITY, INFINITY};
      }
      PhaseRange range{1, 1};
      // Stay outside the tolerance used by inexactEquals at each threshold.
      constexpr double margin = 0.0002;
      for (double edge : {origin, origin + length}) {
        double value = edge * scale - (text ? 0.0 : 0.5);
        double fraction = value - std::floor(value);
        if (!(fraction > margin && fraction < 1 - margin)) {
          return {};
        }
        range.intersect({fraction - margin, 1 - fraction - margin});
      }
      return range;
    }

    void intersect(PhaseRange other) {
      before = std::min(before, other.before);
      after = std::min(after, other.after);
    }

    // Store a circular interval in 1/256-pixel units, always rounding inward.
    GridWindow encode(double origin) const {
      if (!canCachePhase(origin)) {
        return {};
      }
      if (std::isinf(before) && std::isinf(after)) {
        return {0, 255};
      }
      double phase = (origin - std::floor(origin)) * 256;
      int first = static_cast<int>(std::ceil(phase - before * 256));
      int end = static_cast<int>(std::floor(phase + after * 256));
      return {
          static_cast<uint8_t>(first),
          static_cast<uint8_t>(std::clamp(end - first, 0, 254))};
    }

    static PhaseRange at(GridWindow window, double origin) {
      if (!window.count || !canCachePhase(origin)) {
        return {};
      }
      if (window.count == 255) {
        return {INFINITY, INFINITY};
      }
      double delta = (origin - std::floor(origin)) -
          static_cast<double>(window.first) / 256;
      double offset = (delta - std::floor(delta)) * 256;
      if (!(offset > 0 && offset < window.count)) {
        return {};
      }
      return {offset / 256, (window.count - offset) / 256};
    }
  };

  // The absolute origin is accumulated in double. Only cache an exact float.
  static float exactOrigin(double coordinate) {
    float stored = static_cast<float>(coordinate);
    return stored == coordinate ? stored : YGUndefined;
  }

  enum class Projection { Check, Apply };

  static bool
  updateSubtree(Node* node, double parentX, double parentY, Projection pass) {
    auto& layout = node->getLayout();
    const double scale = node->getConfig()->getPointScaleFactor();
    const bool apply = pass == Projection::Apply;
    if (!apply && layout.gridScale == scale &&
        (layout.lastGridParentLeft == parentX ||
         PhaseRange::at(layout.gridX, parentX * scale).after > 0) &&
        (layout.lastGridParentTop == parentY ||
         PhaseRange::at(layout.gridY, parentY * scale).after > 0)) {
      return false;
    }

    const bool text = node->getNodeType() == NodeType::Text;
    const Frame raw{
        layout.rawOrigin_[to_underlying(PhysicalEdge::Left)],
        layout.rawOrigin_[to_underlying(PhysicalEdge::Top)],
        layout.rawDimension(Dimension::Width),
        layout.rawDimension(Dimension::Height)};
    const double x = parentX + raw.left;
    const double y = parentY + raw.top;
    const auto rounded = raw.rounded(x, y, scale, text);
    bool changed = rounded != Frame::fromLayout(layout);
    if (changed) {
      if (!apply) {
        return true;
      }
      rounded.store(layout);
    }

    PhaseRange horizontal{INFINITY, INFINITY}, vertical{INFINITY, INFINITY};
    for (size_t i = 0; i < node->getChildCount(); ++i) {
      auto* child = node->getChild(i);
      // Hidden subtrees were already zeroed by layout. Their descendants may
      // intentionally remain dirty until they become visible.
      if (child->style().display() == Display::None) {
        continue;
      }
      if (apply && child->getOwner() != node) {
        // Fabric's clone callback must run on the new parent before we write
        // either the children's frames or their layout notification flags.
        if (updateSubtree(child, x, y, Projection::Check)) {
          node->cloneChildIfNeeded(i);
          child = node->getChild(i);
          changed |= updateSubtree(child, x, y, Projection::Apply);
        }
      } else if (updateSubtree(child, x, y, pass)) {
        if (!apply) {
          return true;
        }
        changed = true;
      }
      if (apply) {
        // Cloning a display: contents node can also clone its descendants.
        if (child->getOwner() == node && child->isDirty()) {
          node->markDirtyAndPropagate();
        }
        const auto& nested = child->getLayout();
        if (nested.gridScale == scale) {
          horizontal.intersect(PhaseRange::at(nested.gridX, x * scale));
          vertical.intersect(PhaseRange::at(nested.gridY, y * scale));
        } else {
          horizontal = vertical = {};
        }
      }
    }
    if (apply) {
      horizontal.intersect(PhaseRange::forSize(x, raw.width, scale, text));
      vertical.intersect(PhaseRange::forSize(y, raw.height, scale, text));
      layout.gridX = horizontal.encode(parentX * scale);
      layout.gridY = vertical.encode(parentY * scale);
      layout.lastGridParentLeft = exactOrigin(parentX);
      layout.lastGridParentTop = exactOrigin(parentY);
      layout.gridScale = static_cast<float>(scale);
      if (changed) {
        node->setHasNewLayout(true);
      }
    }
    return changed;
  }
};

void updatePixelGridForSharedChildren(Node* root) {
  PixelGridProjection::updateSubtree(
      root, 0, 0, PixelGridProjection::Projection::Apply);
}

void roundLayoutResultsToPixelGrid(Node* node, double parentX, double parentY) {
  const auto frame = PixelGridProjection::Frame::fromLayout(node->getLayout());
  const double x = parentX + frame.left;
  const double y = parentY + frame.top;
  const double scale = node->getConfig()->getPointScaleFactor();
  if (scale != 0) {
    frame.rounded(x, y, scale, node->getNodeType() == NodeType::Text)
        .store(node->getLayout());
  }
  for (auto* child : node->getChildren()) {
    if (child->getOwner() == node) {
      roundLayoutResultsToPixelGrid(child, x, y);
    }
  }
}

} // namespace facebook::yoga
