/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#include <react/renderer/textlayoutmanager/TextMeasureCache.h>

#include <memory>

namespace facebook::react {

/*
 * A shadow node that keeps the lines of its last layout. Header-only and free
 * of platform headers, so the DOM APIs can read the lines without depending on
 * the text component.
 */
class TextLayoutLinesProvider {
 public:
  virtual ~TextLayoutLinesProvider() = default;

  /*
   * The lines of the last layout, or null when none were kept.
   */
  virtual std::shared_ptr<const LinesMeasurements> getLinesMeasurements() const = 0;
};

} // namespace facebook::react
