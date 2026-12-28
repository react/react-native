/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.devsupport.inspector

import android.os.Looper
import java.util.concurrent.ConcurrentLinkedQueue
import org.assertj.core.api.Assertions.assertThat
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf

@RunWith(RobolectricTestRunner::class)
class FrameTimingsObserverTest {
  @Test
  fun deliversOnlyFramesFromTheActiveRecordingOnTheMainThread() {
    val deliveries = ConcurrentLinkedQueue<Pair<String, Thread>>()
    val stopped =
        FrameTimingsObserver(false) { deliveries.add("stopped" to Thread.currentThread()) }
    val active = FrameTimingsObserver(false) { deliveries.add("active" to Thread.currentThread()) }

    stopped.start()
    stopped.stop()
    active.start()
    shadowOf(Looper.getMainLooper()).idle()
    active.stop()

    assertThat(deliveries).containsExactly("active" to Looper.getMainLooper().thread)
  }
}
