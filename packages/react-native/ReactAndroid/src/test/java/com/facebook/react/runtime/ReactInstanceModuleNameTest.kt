/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.runtime

import com.facebook.react.bridge.NativeModule
import com.facebook.react.common.annotations.FrameworkAPI
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.module.annotations.ReactModule
import com.facebook.testutils.shadows.ShadowSoLoader
import org.assertj.core.api.Assertions.assertThat
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

@OptIn(FrameworkAPI::class, UnstableReactNativeAPI::class)
@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowSoLoader::class])
class ReactInstanceModuleNameTest {

  @ReactModule(name = "AnnotatedTestModule") private abstract class AnnotatedModule : NativeModule

  private abstract class ModuleWithoutAnnotation : NativeModule

  @Test
  fun `returns the name from @ReactModule, every time`() {
    assertThat(ReactInstance.getModuleName(AnnotatedModule::class.java))
        .isEqualTo("AnnotatedTestModule")
    assertThat(ReactInstance.getModuleName(AnnotatedModule::class.java))
        .isEqualTo("AnnotatedTestModule")
  }

  @Test
  fun `returns null for a class without @ReactModule, every time`() {
    assertThat(ReactInstance.getModuleName(ModuleWithoutAnnotation::class.java)).isNull()
    assertThat(ReactInstance.getModuleName(ModuleWithoutAnnotation::class.java)).isNull()
  }
}
