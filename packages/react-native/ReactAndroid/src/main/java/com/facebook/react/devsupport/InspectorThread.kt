/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.devsupport

import android.os.Handler
import android.os.HandlerThread
import android.os.Looper
import android.os.Process
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import java.util.concurrent.Executor

/**
 * The thread that inspector (debugger) code runs on: a dedicated thread if
 * [ReactNativeFeatureFlags.enableDedicatedInspectorThreadAndroid] is enabled, otherwise the main
 * thread.
 */
internal object InspectorThread {
  private val looper: Looper by lazy {
    if (ReactNativeFeatureFlags.enableDedicatedInspectorThreadAndroid()) {
      HandlerThread("ReactNativeInspector", Process.THREAD_PRIORITY_DISPLAY)
          .apply { start() }
          .looper
    } else {
      Looper.getMainLooper()
    }
  }

  /** A handler for the inspector thread. */
  val handler: Handler by lazy { Handler(looper) }

  /** Runs tasks on the inspector thread: immediately if already on it, otherwise posted. */
  val executor: Executor = Executor { command -> runOnInspectorThread(command::run) }

  /** Whether the calling thread is the inspector thread. */
  fun isOnInspectorThread(): Boolean = Looper.myLooper() == looper

  /** Runs the block on the inspector thread: immediately if already on it, otherwise posted. */
  fun runOnInspectorThread(block: () -> Unit) {
    if (isOnInspectorThread()) {
      block()
    } else {
      handler.post(block)
    }
  }
}
