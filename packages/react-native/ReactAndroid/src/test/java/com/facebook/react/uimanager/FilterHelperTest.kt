/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.uimanager

import com.facebook.react.bridge.JavaOnlyArray
import com.facebook.react.bridge.JavaOnlyMap
import org.assertj.core.api.Assertions.assertThat
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner

@RunWith(RobolectricTestRunner::class)
class FilterHelperTest {

  @Test
  fun `parseFilters keeps earlier filters when blur is too small to draw`() {
    val filters = JavaOnlyArray.of(JavaOnlyMap.of("grayscale", 1.0), JavaOnlyMap.of("blur", 0.0))

    assertThat(FilterHelper.parseFilters(filters)).isNotNull()
  }
}
