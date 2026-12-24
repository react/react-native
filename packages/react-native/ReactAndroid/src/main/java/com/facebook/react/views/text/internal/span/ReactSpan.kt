/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.text.internal.span

/**
 * Enables us to distinguish between spans that were added by React Native and spans that were added
 * by something else. All spans that React Native adds should implement this interface.
 */
internal interface ReactSpan {
  /**
   * Whether [other] draws and measures text exactly like this span, so that one can stand in for
   * the other. Span kinds that don't override this are never treated as the same.
   */
  fun hasSameStyle(other: ReactSpan): Boolean = false
}
