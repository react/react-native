/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.soloader

import android.os.SystemClock
import java.io.File
import org.assertj.core.api.Assertions.assertThat
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner

@RunWith(RobolectricTestRunner::class)
class StartupLibraryPreloaderTest {
  @get:Rule val folder = TemporaryFolder()

  private fun file(): File = File(folder.root, "libraries")

  @Test
  fun readLibraries_withNoFile_returnsEmpty() {
    assertThat(StartupLibraryPreloader.readLibraries(file(), "/data/app/a/base.apk")).isEmpty()
  }

  @Test
  fun writeThenRead_withSameKey_returnsLibrariesInOrder() {
    val key = "/data/app/a/base.apk"
    StartupLibraryPreloader.writeLibraries(file(), key, listOf("worklets", "reanimated"))
    assertThat(StartupLibraryPreloader.readLibraries(file(), key))
        .containsExactly("worklets", "reanimated")
  }

  @Test
  fun readLibraries_afterAppUpdate_returnsEmpty() {
    StartupLibraryPreloader.writeLibraries(file(), "/data/app/a/base.apk", listOf("worklets"))
    assertThat(StartupLibraryPreloader.readLibraries(file(), "/data/app/b/base.apk")).isEmpty()
  }

  @Test
  fun recorder_recordsEachLibraryOnceInFirstLoadOrder() {
    val recorder = StartupLibraryPreloader.Recorder(SystemClock.uptimeMillis() + 60_000)
    recorder.onLoadLibraryStart("expo-modules-core", null, 0)
    recorder.onLoadLibraryStart("reanimated", null, 0)
    recorder.onLoadLibraryStart("expo-modules-core", null, 0)
    assertThat(recorder.stop()).containsExactly("expo-modules-core", "reanimated")
  }

  @Test
  fun recorder_ignoresThePreloaderThreadAndLoadsAfterStop() {
    val recorder = StartupLibraryPreloader.Recorder(SystemClock.uptimeMillis() + 60_000)
    recorder.ignoredThread = Thread.currentThread()
    recorder.onLoadLibraryStart("worklets", null, 0)
    recorder.ignoredThread = null
    recorder.onLoadLibraryStart("reanimated", null, 0)
    recorder.stop()
    recorder.onLoadLibraryStart("rnscreens", null, 0)
    assertThat(recorder.stop()).containsExactly("reanimated")
  }

  @Test
  fun recorder_ignoresLoadsAfterTheDeadline() {
    val recorder = StartupLibraryPreloader.Recorder(SystemClock.uptimeMillis() - 1)
    recorder.onLoadLibraryStart("imagepipeline", null, 0)
    assertThat(recorder.stop()).isEmpty()
  }
}
