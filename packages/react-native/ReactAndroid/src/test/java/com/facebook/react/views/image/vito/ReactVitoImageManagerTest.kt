/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.image.vito

import android.app.Activity
import android.view.View
import android.widget.FrameLayout
import com.facebook.common.internal.Supplier
import com.facebook.fresco.vito.core.FrescoDrawableInterface
import com.facebook.fresco.vito.view.VitoView
import com.facebook.react.R
import com.facebook.react.bridge.BridgeReactContext
import com.facebook.react.bridge.JSApplicationIllegalArgumentException
import com.facebook.react.bridge.JavaOnlyArray
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.ReactStylesDiffMap
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.uimanager.TouchTargetHelper
import com.facebook.react.views.image.ImageLoadEvent
import com.facebook.react.views.image.ReactCallerContextFactory
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertSame
import org.junit.Assert.assertThrows
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.Mockito.mockStatic
import org.mockito.kotlin.argumentCaptor
import org.mockito.kotlin.mock
import org.mockito.kotlin.verify
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.util.ReflectionHelpers

@RunWith(RobolectricTestRunner::class)
class ReactVitoImageManagerTest {

  private lateinit var themedReactContext: ThemedReactContext
  private lateinit var manager: ReactVitoImageManager
  private val callerContextRequests = mutableListOf<Pair<String?, String?>>()

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    val activity = Robolectric.buildActivity(Activity::class.java).create().get()
    DisplayMetricsHolder.setScreenDisplayMetrics(activity.resources.displayMetrics)
    @Suppress("DEPRECATION") val reactContext = BridgeReactContext(activity)
    themedReactContext = ThemedReactContext(reactContext, activity, MODULE_NAME, SURFACE_ID)
    manager =
        ReactVitoImageManager(
            globalImageLoadListener = null,
            callerContextFactory =
                ReactCallerContextFactory { surfaceName, analyticTag ->
                  callerContextRequests.add(surfaceName to analyticTag)
                  CallerContext(surfaceName, analyticTag)
                },
        )
  }

  @After
  fun tearDown() {
    DisplayMetricsHolder.setScreenDisplayMetrics(null)
    ReactNativeFeatureFlags.dangerouslyReset()
  }

  @Test
  fun pointerEvents_decidesWhichViewGetsTouches() {
    val root = FrameLayout(themedReactContext).apply { id = 1 }
    val button = View(themedReactContext).apply { id = 2 }
    val image = manager.createViewInstance(themedReactContext).apply { id = 3 }
    root.layout(0, 0, 100, 100)
    root.addView(button)
    button.layout(0, 0, 100, 100)
    root.addView(image)
    // Laying the image out loads it; no image pipeline is set up here.
    mockStatic(VitoView::class.java).use { image.layout(50, 0, 100, 100) }
    fun targetAfter(pointerEvents: String?): Int {
      manager.setPointerEvents(image, pointerEvents)
      return TouchTargetHelper.findTargetTagForTouch(75f, 50f, root)
    }

    assertEquals(3, TouchTargetHelper.findTargetTagForTouch(75f, 50f, root))
    assertEquals(2, targetAfter("none"))
    assertEquals(2, targetAfter("box-none"))
    assertEquals(3, targetAfter("box-only"))
    assertEquals(2, targetAfter("none"))
    assertEquals(3, targetAfter(null))
  }

  @Test
  fun importantForInteraction_followsPointerEvents() {
    ReactNativeFeatureFlags.dangerouslyReset()
    ReactNativeFeatureFlags.override(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun syncAndroidClipBoundsWithOverflow(): Boolean = true
        },
    )
    val image = manager.createViewInstance(themedReactContext)
    fun tagAfter(pointerEvents: String?): Any? {
      manager.updateProperties(
          image,
          ReactStylesDiffMap(JavaOnlyMap.of("pointerEvents", pointerEvents)),
      )
      return image.getTag(R.id.important_for_interaction)
    }

    assertEquals(INTERACTION_AUTO, image.getTag(R.id.important_for_interaction))
    assertEquals(INTERACTION_NONE, tagAfter("none"))
    assertEquals(INTERACTION_AUTO, tagAfter(null))
  }

  @Test
  fun createViewInstance_requestsCallerContextForModule() {
    val view = manager.createViewInstance(themedReactContext)

    assertSame(themedReactContext, view.context)
    assertEquals(listOf(MODULE_NAME to null), callerContextRequests)
  }

  @Test
  fun createViewInstance_withDefaultFallbackCallerContextFactory_passesStringCallerContext() {
    val defaultManager = ReactVitoImageManager()
    val view = defaultManager.createViewInstance(themedReactContext)

    val callerContext = ReflectionHelpers.getField<Any?>(view, "callerContext")
    assertEquals("ReactNativeVito:$MODULE_NAME:", callerContext)

    defaultManager.setInternalAnalyticsTag(view, "feed_image")
    val taggedCallerContext = ReflectionHelpers.getField<Any?>(view, "callerContext")
    assertEquals("ReactNativeVito:$MODULE_NAME:feed_image", taggedCallerContext)
  }

  @Test
  fun setInternalAnalyticsTag_requestsTaggedCallerContext() {
    val view = manager.createViewInstance(themedReactContext)
    callerContextRequests.clear()

    manager.setInternalAnalyticsTag(view, "feed_image")

    assertEquals(listOf(MODULE_NAME to "feed_image"), callerContextRequests)
  }

  @Test
  fun receiveCommand_whenCallbacksDisabled_skipsArgumentValidation() {
    val supplier = RecordingBooleanSupplier(false)
    manager.setUseVisibilityCallbacksForLogging(supplier)

    manager.receiveCommand(manager.createViewInstance(themedReactContext), COMMAND_NAME, null)

    assertEquals(1, supplier.invocationCount)
  }

  @Test
  fun receiveCommand_whenArgumentsMissing_throwsHelpfulException() {
    manager.setUseVisibilityCallbacksForLogging(Supplier { true })
    val view = manager.createViewInstance(themedReactContext)

    listOf(null, JavaOnlyArray()).forEach { arguments ->
      val exception =
          assertThrows(JSApplicationIllegalArgumentException::class.java) {
            manager.receiveCommand(view, COMMAND_NAME, arguments)
          }

      assertEquals("Illegal number of arguments for '$COMMAND_NAME' command", exception.message)
    }
  }

  @Test
  fun receiveCommand_withInvisibleValue_reportsInvisible() {
    manager.setUseVisibilityCallbacksForLogging(Supplier { true })
    val view = manager.createViewInstance(themedReactContext)
    val drawable = mock<FrescoDrawableInterface>()

    mockStatic(VitoView::class.java).use { vitoView ->
      vitoView.`when`<FrescoDrawableInterface?> { VitoView.getDrawable(view) }.thenReturn(drawable)

      manager.receiveCommand(view, COMMAND_NAME, JavaOnlyArray.of(false))

      val visible = argumentCaptor<Boolean>()
      verify(drawable).reportVisible(visible.capture())
      assertFalse(visible.firstValue)
    }
  }

  @Test
  fun exportedDirectEvents_mapImageEventsToRegistrationNames() {
    val eventTypes = manager.exportedCustomDirectEventTypeConstants

    assertEquals(
        mapOf("registrationName" to "onLoadStart"),
        eventTypes[ImageLoadEvent.eventNameForType(ImageLoadEvent.ON_LOAD_START)],
    )
    assertEquals(
        mapOf("registrationName" to "onProgress"),
        eventTypes[ImageLoadEvent.eventNameForType(ImageLoadEvent.ON_PROGRESS)],
    )
    assertEquals(
        mapOf("registrationName" to "onLoad"),
        eventTypes[ImageLoadEvent.eventNameForType(ImageLoadEvent.ON_LOAD)],
    )
    assertEquals(
        mapOf("registrationName" to "onError"),
        eventTypes[ImageLoadEvent.eventNameForType(ImageLoadEvent.ON_ERROR)],
    )
    assertEquals(
        mapOf("registrationName" to "onLoadEnd"),
        eventTypes[ImageLoadEvent.eventNameForType(ImageLoadEvent.ON_LOAD_END)],
    )
  }

  private data class CallerContext(val surfaceName: String?, val analyticTag: String?)

  private class RecordingBooleanSupplier(private val value: Boolean) : Supplier<Boolean> {
    var invocationCount = 0
      private set

    override fun get(): Boolean {
      invocationCount++
      return value
    }
  }

  companion object {
    private const val COMMAND_NAME = "setIsVisible_EXPERIMENTAL"
    private const val MODULE_NAME = "TestSurface"
    private const val SURFACE_ID = 17

    // ImportantForInteractionHelper's values for an image with pointerEvents auto and none.
    private const val INTERACTION_AUTO = 0x8
    private const val INTERACTION_NONE = 0x2 or 0x4 or 0x80
  }
}
