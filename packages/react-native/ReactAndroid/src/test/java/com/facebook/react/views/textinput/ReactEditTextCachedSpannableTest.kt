/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.textinput

import android.text.Spannable
import android.util.DisplayMetrics
import androidx.core.content.res.ResourcesCompat.ID_NULL
import com.facebook.react.bridge.ReactTestHelper.createTestReactApplicationContext
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.StateWrapper
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.views.text.TextLayoutManager
import com.facebook.testutils.shadows.ShadowSoLoader
import org.assertj.core.api.Assertions.assertThat
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.kotlin.mock
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.annotation.Config

@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowSoLoader::class])
class ReactEditTextCachedSpannableTest {

  private lateinit var manager: ReactTextInputManager
  private lateinit var view: ReactEditText

  @Before
  fun setup() {
    ReactNativeFeatureFlagsForTests.setUp()
    val context = createTestReactApplicationContext(RuntimeEnvironment.getApplication())
    val themedContext = ThemedReactContext(context, context.baseContext, null, ID_NULL)
    DisplayMetricsHolder.setScreenDisplayMetrics(DisplayMetrics())
    manager = ReactTextInputManager()
    view = manager.createViewInstance(themedContext)
    view.id = 42
    view.stateWrapper = mock<StateWrapper>()
  }

  @Test
  fun testDropViewInstanceRemovesCachedSpannable() {
    view.text?.append("a")
    assertThat(getSpannableCache()).containsKey(view.id)

    manager.onDropViewInstance(view)

    assertThat(getSpannableCache()).doesNotContainKey(view.id)
  }

  @Suppress("UNCHECKED_CAST")
  private fun getSpannableCache(): Map<Int, Spannable> =
      TextLayoutManager::class
          .java
          .getDeclaredField("tagToSpannableCache")
          .apply { isAccessible = true }
          .get(null) as Map<Int, Spannable>
}
