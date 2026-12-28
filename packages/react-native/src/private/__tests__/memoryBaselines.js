/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

export const BASELINE_TOLERANCE_PERCENT: number = 5;

export default {
  beforeFantomSetup: {
    dev: 519,
    opt: 300,
  },
  fantomSetupDelta: {
    dev: 55,
    opt: 25,
  },
  environmentSetupDelta: {
    dev: 114,
    opt: 79,
  },
  basicSurfaceRenderDelta: {
    dev: 356,
    opt: 220,
  },
  basicSurfaceRetainedDelta: {
    dev: 331,
    opt: 200,
  },
  feedScreenRenderDelta: {
    dev: 591,
    opt: 350,
  },
};
