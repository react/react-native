/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict
 * @format
 */

export default function reportConsoleWrapperError(error: unknown): void {
  try {
    const ExceptionsManager =
      require('../../../Libraries/Core/ExceptionsManager').default;
    ExceptionsManager.handleException(error, true);
  } catch {
    // A failure in the fatal reporter itself must not escape the console wrapper.
  }
}
