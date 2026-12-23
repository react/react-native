/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.modal

import android.app.Activity
import android.os.Looper
import android.widget.FrameLayout
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReactTestHelper.createTestReactApplicationContext
import com.facebook.react.bridge.queue.MessageQueueThread
import com.facebook.react.bridge.queue.ReactQueueConfiguration
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.ReactStylesDiffMap
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.soloader.SoLoader
import com.facebook.testutils.shadows.ShadowSoLoader
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.kotlin.mock
import org.mockito.kotlin.whenever
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.android.controller.ActivityController
import org.robolectric.annotation.Config
import org.robolectric.util.ReflectionHelpers

@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowSoLoader::class])
class ReactModalHostViewDialogTitleTest {
  private lateinit var controller: ActivityController<Activity>
  private lateinit var host: ReactModalHostView
  private val manager = ReactModalHostManager()

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    SoLoader.setInTestMode()
    controller = Robolectric.buildActivity(Activity::class.java)
    val activity = controller.setup().get()
    DisplayMetricsHolder.initDisplayMetrics(activity)
    val reactContext = createTestReactApplicationContext()
    val themedContext = ThemedReactContext(reactContext, activity, null, -1)
    val queueThread = mock<MessageQueueThread>()
    val queues = mock<ReactQueueConfiguration>()
    whenever(queues.getUIQueueThread()).thenReturn(queueThread)
    whenever(queues.getNativeModulesQueueThread()).thenReturn(queueThread)
    whenever(queues.getJSQueueThread()).thenReturn(queueThread)
    themedContext.initializeMessageQueueThreads(queues)
    host = ReactModalHostView(themedContext)
    val parent = FrameLayout(activity)
    activity.setContentView(parent)
    parent.addView(host)
    reactContext.onHostResume(activity)
  }

  @After
  fun tearDown() {
    host.onDropInstance()
    if (!controller.get().isDestroyed) {
      controller.pause().stop().destroy()
    }
  }

  private fun setLabel(label: String?) {
    manager.updateProperties(host, ReactStylesDiffMap(JavaOnlyMap.of("accessibilityLabel", label)))
  }

  // What screen readers announce; the shadow's title starts as "" and can't tell unset from
  // cleared.
  private fun windowTitle(): CharSequence? =
      ReflectionHelpers.getField<CharSequence?>(
          checkNotNull(host.dialog?.window).attributes,
          "accessibilityTitle",
      )

  @Test
  fun theAccessibilityLabelTitlesTheDialogWindow() {
    setLabel("Delete photo?")

    assertThat(windowTitle()).isEqualTo("Delete photo?")
  }

  @Test
  fun withoutAnAccessibilityLabelTheDialogWindowTitleIsNeverSet() {
    manager.updateProperties(host, ReactStylesDiffMap(JavaOnlyMap.of("transparent", true)))
    manager.updateProperties(host, ReactStylesDiffMap(JavaOnlyMap.of("transparent", false)))

    assertThat(windowTitle()).isNull()
  }

  @Test
  fun changingTheAccessibilityLabelRetitlesTheOpenDialog() {
    setLabel("Delete photo?")
    val dialog = host.dialog

    setLabel("Delete 2 photos?")

    assertThat(host.dialog).isSameAs(dialog)
    assertThat(windowTitle()).isEqualTo("Delete 2 photos?")
  }

  @Test
  fun removingTheAccessibilityLabelClearsTheTitleWithAnEmptyOne() {
    setLabel("Delete photo?")

    setLabel(null)

    assertThat(windowTitle()).isNotNull().isEmpty()
  }

  @Test
  fun anUnlabelledDialogRecreatedByAPropChangeGetsNoTitle() {
    manager.updateProperties(host, ReactStylesDiffMap(JavaOnlyMap.of("transparent", true)))
    val firstDialog = host.dialog

    manager.updateProperties(host, ReactStylesDiffMap(JavaOnlyMap.of("animationType", "fade")))

    assertThat(host.dialog).isNotSameAs(firstDialog)
    assertThat(windowTitle()).isNull()
  }

  @Test
  fun aDialogRecreatedAsItsLabelIsRemovedGetsNoTitle() {
    setLabel("Delete photo?")
    val firstDialog = host.dialog

    manager.updateProperties(
        host,
        ReactStylesDiffMap(JavaOnlyMap.of("accessibilityLabel", null, "animationType", "fade")),
    )

    assertThat(host.dialog).isNotSameAs(firstDialog)
    assertThat(windowTitle()).isNull()
  }

  @Test
  fun aLabelChangeWhileTheActivityIsFinishingLeavesTheWindowAlone() {
    setLabel("Delete photo?")
    controller.get().finish()

    setLabel("Delete 2 photos?")

    assertThat(windowTitle()).isEqualTo("Delete photo?")
  }

  @Test
  fun aLabelFirstAppliedToAWindowThatIsGoneIsStillClearedLater() {
    manager.updateProperties(host, ReactStylesDiffMap(JavaOnlyMap.of("transparent", true)))
    controller.get().windowManager.removeView(checkNotNull(host.dialog?.window).decorView)
    shadowOf(Looper.getMainLooper()).idle()

    setLabel("Delete photo?")
    setLabel(null)

    assertThat(windowTitle()).isNotNull().isEmpty()
  }

  @Test
  fun aLabelAddedBackAfterBeingRemovedTitlesTheWindowAgain() {
    setLabel("Delete photo?")
    setLabel(null)

    setLabel("Delete 2 photos?")

    assertThat(windowTitle()).isEqualTo("Delete 2 photos?")
  }

  @Test
  fun thePlaceholderViewInTheParentHierarchyStaysUnlabelled() {
    setLabel("Delete photo?")

    assertThat(host.contentDescription).isNull()
  }
}
