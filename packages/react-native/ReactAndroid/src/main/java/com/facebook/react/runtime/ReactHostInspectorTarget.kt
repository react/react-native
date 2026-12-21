/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.runtime

import com.facebook.jni.HybridData
import com.facebook.proguard.annotations.DoNotStripAny
import com.facebook.react.bridge.UiThreadUtil
import com.facebook.react.common.annotations.FrameworkAPI
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.devsupport.InspectorThread
import com.facebook.react.devsupport.inspector.FrameTimingSequence
import com.facebook.react.devsupport.inspector.TracingState
import com.facebook.react.devsupport.inspector.TracingStateListener
import com.facebook.react.devsupport.perfmonitor.PerfMonitorInspectorTarget
import com.facebook.react.devsupport.perfmonitor.PerfMonitorUpdateListener
import com.facebook.soloader.SoLoader
import java.io.Closeable
import java.util.concurrent.Executor

@DoNotStripAny
@UnstableReactNativeAPI
@OptIn(FrameworkAPI::class)
internal class ReactHostInspectorTarget(reactHostImpl: ReactHostImpl) :
    PerfMonitorInspectorTarget, Closeable {
  // fbjni looks for the exact name "mHybridData":
  // https://github.com/facebookincubator/fbjni/blob/5587a7fd2b191656be9391a3832ce04c034009a5/cxx/fbjni/detail/Hybrid.h#L310
  @Suppress("NoHungarianNotation")
  private val mHybridData: HybridData = initHybrid(reactHostImpl, InspectorThread.executor)

  private val perfMonitorListeners = mutableSetOf<PerfMonitorUpdateListener>()

  @Volatile private var closed = false

  private external fun initHybrid(reactHostImpl: ReactHostImpl, executor: Executor): HybridData

  external fun sendDebuggerResumeCommand()

  private external fun startBackgroundTrace(): Boolean

  private external fun stopAndMaybeEmitBackgroundTrace(): Boolean

  private external fun stopTracing()

  external override fun getTracingState(): TracingState

  external fun registerTracingStateListener(listener: TracingStateListener): Long

  external fun unregisterTracingStateListener(subscriptionId: Long)

  external fun recordFrameTimings(frameTimingSequence: FrameTimingSequence)

  override fun addPerfMonitorListener(listener: PerfMonitorUpdateListener) {
    perfMonitorListeners.add(listener)
    registerTracingStateListener { state, _ ->
      runOnUiThreadIfNeeded { listener.onRecordingStateChanged(state) }
    }
  }

  // The tracing entry points run on the inspector thread, which the host target is confined to.

  override fun pauseAndAnalyzeBackgroundTrace(): Boolean =
      InspectorThread.runOnInspectorThreadSync {
        isValid() &&
            getTracingState() == TracingState.ENABLED_IN_BACKGROUND_MODE &&
            stopAndMaybeEmitBackgroundTrace()
      }

  override fun resumeBackgroundTrace() {
    InspectorThread.runOnInspectorThread {
      if (isValid()) {
        startBackgroundTrace()
      }
    }
  }

  override fun stopBackgroundTrace() {
    InspectorThread.runOnInspectorThread {
      if (isValid()) {
        stopTracing()
      }
    }
  }

  fun handleNativePerfIssueAdded(
      name: String,
  ) {
    runOnUiThreadIfNeeded {
      perfMonitorListeners.forEach { listener -> listener.onPerfIssueAdded(name) }
    }
  }

  /**
   * Frees the native target on the inspector thread, after the inspector work already queued there:
   * the native `HostTarget` calls back into it until it is destroyed on that thread.
   */
  override fun close() {
    closed = true
    InspectorThread.runOnInspectorThread { mHybridData.resetNative() }
  }

  fun isValid(): Boolean {
    return !closed && mHybridData.isValid()
  }

  private companion object {
    init {
      SoLoader.loadLibrary("rninstance")
    }
  }
}

/**
 * Runs the block on the UI thread: immediately if already on it, otherwise posted. Inspector
 * callbacks arrive on the inspector thread, while the listeners they notify belong to the UI
 * thread.
 */
internal fun runOnUiThreadIfNeeded(block: () -> Unit) {
  if (UiThreadUtil.isOnUiThread()) {
    block()
  } else {
    UiThreadUtil.runOnUiThread(block)
  }
}
