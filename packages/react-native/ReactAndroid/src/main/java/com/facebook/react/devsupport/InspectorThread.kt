/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.devsupport

import android.annotation.SuppressLint
import android.os.Handler
import android.os.HandlerThread
import android.os.Looper
import android.os.Process
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import java.util.concurrent.ExecutionException
import java.util.concurrent.Executor
import java.util.concurrent.FutureTask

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

  /**
   * Runs the block on the inspector thread and waits for its result: immediately if already on it.
   * The inspector thread waits for the main thread only for a bounded time, so the main thread may
   * call this.
   */
  @SuppressLint("BadMethodUse-java.util.concurrent.Future.get")
  fun <T> runOnInspectorThreadSync(block: () -> T): T {
    if (isOnInspectorThread()) {
      return block()
    }
    val task = FutureTask(block)
    handler.post(task)
    try {
      return task.get()
    } catch (e: ExecutionException) {
      throw e.cause ?: e
    }
  }

  /**
   * Like [runOnInspectorThreadSync], but runs the block ahead of everything queued on the inspector
   * thread, so the caller waits only for the task the inspector thread is running now.
   */
  @SuppressLint("BadMethodUse-java.util.concurrent.Future.get")
  fun runNextOnInspectorThreadSync(block: () -> Unit) {
    if (isOnInspectorThread()) {
      block()
      return
    }
    val task = FutureTask(block)
    handler.postAtFrontOfQueue(task)
    try {
      task.get()
    } catch (e: ExecutionException) {
      throw e.cause ?: e
    }
  }
}
