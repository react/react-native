/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.uimanager.events

import org.assertj.core.api.Assertions.assertThat
import org.junit.Test
import org.mockito.kotlin.mock

class FabricEventDispatcherTest {
  @Test
  fun processEvents_ignoresReentrantCalls() {
    val underTest = FabricEventDispatcher(mock(), mock())
    var count = 0
    underTest.addBatchEventDispatchedListener {
      count++
      underTest.processEvents()
    }

    underTest.processEvents()
    assertThat(count).isEqualTo(1)

    underTest.processEvents()
    assertThat(count).isEqualTo(2)
  }
}
