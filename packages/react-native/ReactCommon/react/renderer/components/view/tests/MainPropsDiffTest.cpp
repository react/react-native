/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#if defined(RN_SERIALIZABLE_STATE) && defined(PROPS_DIFF_GOLDENS_PATH)
#include <react/renderer/components/view/ViewProps.h>
#include <react/test_utils/MainPropsDiff.h>

namespace facebook::react {
TEST(MainPropsDiffTest, ViewFlagOffDiffMatchesMainGolden) {
  expectMainPropsDiff<ViewProps>("View");
}
} // namespace facebook::react
#endif
