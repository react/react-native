/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.soloader

import android.content.Context
import android.os.SystemClock
import com.facebook.common.logging.FLog
import com.facebook.soloader.SoFileLoader
import com.facebook.soloader.SoLoader
import com.facebook.soloader.SoSource
import com.facebook.soloader.observer.Observer
import com.facebook.soloader.observer.ObserverHolder
import com.facebook.soloader.recovery.RecoveryStrategy
import dalvik.system.BaseDexClassLoader
import java.io.File
import java.io.IOException

/**
 * Loads, on a background thread, the native libraries that the previous start of the same install
 * loaded through SoLoader in its first seconds.
 *
 * Libraries that aren't part of React Native (Reanimated, Screens, Expo modules, ...) are loaded
 * lazily, mostly on the JS thread while it evaluates the bundle and renders the first screen. That
 * thread is on the critical path of a cold start, while the thread that started the ReactHost is
 * idle by then. With this, the JS thread finds them already loaded; SoLoader makes a thread that
 * asks for a library while another thread is loading it wait for that load instead of loading it
 * again.
 *
 * The list is recorded on every start, so it follows the app's dependencies without any
 * configuration. It is keyed by the APK path, which changes on every install and update, so the
 * first start of a new version preloads nothing.
 */
public object StartupLibraryPreloader {
  private const val TAG = "StartupLibraryPreloader"
  private const val FILE_NAME = "rn_startup_native_libraries"
  private const val RECORDING_WINDOW_MS = 5_000L
  private const val MAX_LIBRARIES = 64

  @Volatile private var started = false

  @JvmStatic
  public fun start(context: Context) {
    if (started) {
      return
    }
    started = true
    val appContext = context.applicationContext ?: context
    val recorder = Recorder(SystemClock.uptimeMillis() + RECORDING_WINDOW_MS)
    ObserverHolder.addObserver(recorder)
    val thread = Thread({ preloadAndRecord(appContext, recorder) }, "StartupLibraryPreloader")
    recorder.ignoredThread = thread
    thread.start()
  }

  private fun preloadAndRecord(context: Context, recorder: Recorder) {
    val key = context.applicationInfo.sourceDir ?: return
    val file = File(context.noBackupFilesDir, FILE_NAME)
    val previous = readLibraries(file, key)
    val classLoader = context.classLoader as? BaseDexClassLoader
    for (library in previous) {
      // A name SoLoader can't find makes it run its recovery steps under a lock that every other
      // load waits on, so only load libraries the app's class loader knows.
      if (classLoader?.findLibrary(OpenSourceMergedSoMapping.mapLibName(library)) == null) {
        continue
      }
      try {
        SoLoader.loadLibrary(library)
      } catch (t: Throwable) {
        FLog.w(TAG, "Could not preload $library", t)
      }
    }

    val remaining = recorder.deadline - SystemClock.uptimeMillis()
    if (remaining > 0) {
      try {
        Thread.sleep(remaining)
      } catch (e: InterruptedException) {
        return
      }
    }
    val recorded = recorder.stop()
    if (recorded != previous) {
      writeLibraries(file, key, recorded)
    }
  }

  internal fun readLibraries(file: File, key: String): List<String> {
    val lines =
        try {
          file.readLines()
        } catch (e: IOException) {
          return emptyList()
        }
    if (lines.firstOrNull() != key) {
      return emptyList()
    }
    return lines.drop(1).filter { it.isNotEmpty() }.take(MAX_LIBRARIES)
  }

  internal fun writeLibraries(file: File, key: String, libraries: List<String>) {
    val temp = File(file.path + ".tmp")
    try {
      temp.writeText((listOf(key) + libraries).joinToString("\n"))
      if (!temp.renameTo(file)) {
        temp.delete()
      }
    } catch (e: IOException) {
      FLog.w(TAG, "Could not save the startup library list", e)
      temp.delete()
    }
  }

  /**
   * Records the libraries that other threads ask SoLoader for until [deadline], including ones the
   * preloader already loaded, so a library stays in the list only while a start still needs it.
   */
  internal class Recorder(val deadline: Long) : Observer {
    @Volatile var ignoredThread: Thread? = null
    @Volatile private var recording = true
    private val libraries = LinkedHashSet<String>()

    fun stop(): List<String> {
      recording = false
      synchronized(libraries) {
        return libraries.toList()
      }
    }

    override fun onLoadLibraryStart(library: String, mergedLibrary: String?, flags: Int) {
      if (
          !recording ||
              Thread.currentThread() === ignoredThread ||
              SystemClock.uptimeMillis() > deadline
      ) {
        return
      }
      synchronized(libraries) {
        if (libraries.size < MAX_LIBRARIES) {
          libraries.add(library)
        }
      }
    }

    override fun onLoadLibraryEnd(t: Throwable?, wasLoaded: Boolean): Unit = Unit

    override fun onLoadDependencyStart(library: String, flags: Int): Unit = Unit

    override fun onLoadDependencyEnd(t: Throwable?, wasLoaded: Boolean): Unit = Unit

    override fun onSoSourceLoadLibraryStart(source: SoSource): Unit = Unit

    override fun onSoSourceLoadLibraryEnd(t: Throwable?): Unit = Unit

    override fun onRecoveryStart(recovery: RecoveryStrategy): Unit = Unit

    override fun onRecoveryEnd(t: Throwable?): Unit = Unit

    override fun onGetDependenciesStart(): Unit = Unit

    override fun onGetDependenciesEnd(t: Throwable?): Unit = Unit

    override fun onSoFileLoaderLoadStart(
        soFileLoader: SoFileLoader,
        method: String,
        flags: Int,
    ): Unit = Unit

    override fun onSoFileLoaderLoadEnd(t: Throwable?): Unit = Unit
  }
}
