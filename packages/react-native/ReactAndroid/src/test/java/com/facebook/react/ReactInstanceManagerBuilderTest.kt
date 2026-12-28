/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:Suppress("DEPRECATION")

package com.facebook.react

import android.app.Application
import com.facebook.react.bridge.JavaScriptExecutorFactory
import org.assertj.core.api.Assertions.assertThatThrownBy
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.kotlin.mock
import org.robolectric.RobolectricTestRunner

@RunWith(RobolectricTestRunner::class)
class ReactInstanceManagerBuilderTest {
  @Test
  fun buildRequiresAnExplicitExecutorFactory() {
    val builder = ReactInstanceManagerBuilder().setApplication(mock<Application>())

    repeat(2) {
      assertThatThrownBy { builder.build() }
          .isInstanceOf(IllegalStateException::class.java)
          .hasMessage(
              "A JavaScriptExecutorFactory must be provided. Use setJavaScriptExecutorFactory() or migrate to the New Architecture."
          )
    }
  }

  @Test
  fun clearingTheExecutorFactoryDoesNotRestoreADefault() {
    val builder =
        ReactInstanceManagerBuilder()
            .setApplication(mock<Application>())
            .setJavaScriptExecutorFactory(mock<JavaScriptExecutorFactory>())
            .setJavaScriptExecutorFactory(null)

    assertThatThrownBy { builder.build() }
        .isInstanceOf(IllegalStateException::class.java)
        .hasMessage(
            "A JavaScriptExecutorFactory must be provided. Use setJavaScriptExecutorFactory() or migrate to the New Architecture."
        )
  }

  @Test
  fun anExplicitFactoryAllowsTheRemainingBuilderValidation() {
    val builder =
        ReactInstanceManagerBuilder()
            .setApplication(mock<Application>())
            .setJavaScriptExecutorFactory(mock<JavaScriptExecutorFactory>())

    assertThatThrownBy { builder.build() }
        .isInstanceOf(IllegalStateException::class.java)
        .hasMessage("JS Bundle File or Asset URL has to be provided when dev support is disabled")
  }
}
