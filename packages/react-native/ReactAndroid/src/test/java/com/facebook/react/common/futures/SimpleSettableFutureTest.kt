/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.common.futures

import java.util.concurrent.TimeUnit
import org.assertj.core.api.Assertions.assertThat
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner

@RunWith(RobolectricTestRunner::class)
class SimpleSettableFutureTest {

  @Test
  fun getOrThrow_passesThroughNullResult() {
    // MessageQueueThreadImpl.callOnQueue stores callable.call() unchecked, and callables such as
    // Callable<Void> legitimately return null, so get() must pass null through instead of throwing.
    // Exercised via getOrThrow, which delegates directly to get() and would propagate any throw.
    val future = SimpleSettableFuture<Any?>()

    future.set(null)

    assertThat(future.getOrThrow()).isNull()
  }

  @Test
  fun getWithTimeout_passesThroughNullResult() {
    val future = SimpleSettableFuture<Any?>()

    future.set(null)

    assertThat(future.get(10, TimeUnit.SECONDS)).isNull()
  }
}
