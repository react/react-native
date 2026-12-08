/*
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
package com.facebook.react.fabric

import android.view.MotionEvent
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class SkiaFrameInputGateTest {
  @Test
  fun unknownFrameConsumesDownAndRecoveryDoesNotReviveStream() {
    val gate = SkiaFrameInputGate()
    assertEquals(SkiaFrameInputGate.CONSUME, gate.event(MotionEvent.ACTION_DOWN))
    gate.succeeded()
    assertFalse(gate.pendingAllowed())
    assertEquals(SkiaFrameInputGate.CONSUME, gate.event(MotionEvent.ACTION_MOVE))
    assertEquals(SkiaFrameInputGate.CONSUME, gate.event(MotionEvent.ACTION_UP))
    assertEquals(SkiaFrameInputGate.PASS, gate.event(MotionEvent.ACTION_DOWN))
  }

  @Test
  fun failedActiveStreamCancelsOnceEvenAfterSuccessfulDraw() {
    val gate = SkiaFrameInputGate()
    gate.succeeded()
    assertEquals(SkiaFrameInputGate.PASS, gate.event(MotionEvent.ACTION_DOWN))
    gate.failed()
    gate.succeeded()
    assertFalse(gate.pendingAllowed())
    assertEquals(SkiaFrameInputGate.CANCEL_AND_CONSUME, gate.event(MotionEvent.ACTION_MOVE))
    assertEquals(SkiaFrameInputGate.CONSUME, gate.event(MotionEvent.ACTION_POINTER_DOWN))
    assertEquals(SkiaFrameInputGate.CONSUME, gate.event(MotionEvent.ACTION_CANCEL))
    assertEquals(SkiaFrameInputGate.PASS, gate.event(MotionEvent.ACTION_DOWN))
  }

  @Test
  fun pendingTimeoutCannotReplayFailedGeometry() {
    val gate = SkiaFrameInputGate()
    gate.succeeded()
    gate.event(MotionEvent.ACTION_DOWN)
    assertTrue(gate.pendingAllowed())
    gate.failed()
    assertFalse(gate.pendingAllowed())
    gate.succeeded()
    assertFalse(gate.pendingAllowed())
  }

  @Test
  fun persistentFailureAllowsOnlyOneRetryUntilSuccess() {
    val gate = SkiaFrameInputGate()
    assertTrue(gate.failed())
    repeat(10) { assertFalse(gate.failed()) }
    gate.succeeded()
    assertTrue(gate.failed())
  }

  @Test
  fun proactiveCancellationDoesNotUnsuppressTheStream() {
    val gate = SkiaFrameInputGate()
    gate.succeeded()
    gate.event(MotionEvent.ACTION_DOWN)
    gate.failed()
    assertTrue(gate.takeCancellation())
    assertFalse(gate.takeCancellation())
    gate.succeeded()
    assertEquals(SkiaFrameInputGate.CONSUME, gate.event(MotionEvent.ACTION_MOVE))
    assertEquals(SkiaFrameInputGate.CONSUME, gate.event(MotionEvent.ACTION_UP))
    assertEquals(SkiaFrameInputGate.CONSUME, gate.event(MotionEvent.ACTION_MOVE))
    assertEquals(SkiaFrameInputGate.PASS, gate.event(MotionEvent.ACTION_DOWN))
  }

  @Test
  fun recoveryWithoutActiveStreamAcceptsFreshDown() {
    val gate = SkiaFrameInputGate()
    gate.failed()
    gate.succeeded()
    assertEquals(SkiaFrameInputGate.PASS, gate.event(MotionEvent.ACTION_DOWN))
  }
}
