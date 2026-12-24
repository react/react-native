/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.modules.deviceinfo

import android.util.DisplayMetrics
import androidx.annotation.VisibleForTesting
import androidx.core.view.ViewCompat
import androidx.core.view.WindowInsetsCompat
import androidx.window.layout.WindowMetricsCalculator
import com.facebook.fbreact.specs.NativeDeviceInfoSpec
import com.facebook.react.bridge.LifecycleEventListener
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.bridge.ReactNoCrashSoftException
import com.facebook.react.bridge.ReactSoftExceptionLogger
import com.facebook.react.bridge.WritableMap
import com.facebook.react.bridge.WritableNativeMap
import com.facebook.react.module.annotations.ReactModule
import com.facebook.react.uimanager.DisplayMetricsHolder.getScreenDisplayMetrics
import com.facebook.react.uimanager.DisplayMetricsHolder.initDisplayMetricsIfNotInitialized
import com.facebook.react.views.view.isEdgeToEdgeFeatureFlagOn

/** Module that exposes Android Constants to JS. */
@ReactModule(name = NativeDeviceInfoSpec.NAME)
internal class DeviceInfoModule(reactContext: ReactApplicationContext) :
    NativeDeviceInfoSpec(reactContext), LifecycleEventListener {
  private var fontScale: Float = reactContext.resources.configuration.fontScale
  @Volatile private var previousDimensions: DimensionsValues? = null

  init {
    initDisplayMetricsIfNotInitialized(reactContext)
    reactContext.addLifecycleEventListener(this)
  }

  @VisibleForTesting
  internal fun getWindowDisplayMetrics(): DisplayMetrics {
    val windowDisplayMetrics = DisplayMetrics()
    windowDisplayMetrics.setTo(reactApplicationContext.resources.displayMetrics)

    val activity = reactApplicationContext.currentActivity ?: return windowDisplayMetrics
    val bounds =
        try {
          WindowMetricsCalculator.getOrCreate().computeCurrentWindowMetrics(activity).bounds
        } catch (error: NoSuchMethodError) {
          ReactSoftExceptionLogger.logSoftException(
              NAME,
              ReactNoCrashSoftException(
                  "WindowMetrics API is unavailable; falling back to resource display metrics.",
                  error,
              ),
          )
          return windowDisplayMetrics
        }

    if (isEdgeToEdgeFeatureFlagOn) {
      windowDisplayMetrics.widthPixels = bounds.width()
      windowDisplayMetrics.heightPixels = bounds.height()
    } else {
      // WindowMetrics bounds include system bars. When edge-to-edge is not enabled, we subtract
      // them so that window dimensions reflect the usable content area. If insets aren't yet
      // available (e.g. before the first layout pass), fall back to resources.displayMetrics,
      // which already excludes system bars in non-edge-to-edge mode.
      ViewCompat.getRootWindowInsets(activity.window.decorView)?.let {
        val insets =
            it.getInsets(
                WindowInsetsCompat.Type.systemBars() or WindowInsetsCompat.Type.displayCutout(),
            )
        windowDisplayMetrics.widthPixels = bounds.width() - (insets.left + insets.right)
        windowDisplayMetrics.heightPixels = bounds.height() - (insets.top + insets.bottom)
      }
    }

    return windowDisplayMetrics
  }

  /** The values sent to JS as `Dimensions`, so they can be compared without building the maps. */
  private data class DimensionsValues(
      val window: PhysicalPixels,
      val screen: PhysicalPixels,
  )

  private data class PhysicalPixels(
      val width: Int,
      val height: Int,
      val scale: Float,
      val fontScale: Float,
      val densityDpi: Int,
  ) {
    constructor(
        displayMetrics: DisplayMetrics,
        fontScale: Float,
    ) : this(
        displayMetrics.widthPixels,
        displayMetrics.heightPixels,
        displayMetrics.density,
        fontScale,
        displayMetrics.densityDpi,
    )

    fun toWritableMap(): WritableMap =
        WritableNativeMap().apply {
          putInt("width", width)
          putInt("height", height)
          putDouble("scale", scale.toDouble())
          putDouble("fontScale", fontScale.toDouble())
          putDouble("densityDpi", densityDpi.toDouble())
        }
  }

  private fun getDimensionsValues(): DimensionsValues =
      DimensionsValues(
          window = PhysicalPixels(getWindowDisplayMetrics(), fontScale),
          screen = PhysicalPixels(getScreenDisplayMetrics(), fontScale),
      )

  private fun DimensionsValues.toWritableMap(): WritableMap =
      WritableNativeMap().apply {
        putMap("windowPhysicalPixels", window.toWritableMap())
        putMap("screenPhysicalPixels", screen.toWritableMap())
      }

  @Suppress("REDUNDANT_VISIBILITY_MODIFIER")
  public override fun getTypedExportedConstants(): Map<String, Any> {
    val dimensions = getDimensionsValues()

    // Cache the initial dimensions for later comparison in emitUpdateDimensionsEvent
    previousDimensions = dimensions

    return mapOf(
        "Dimensions" to dimensions.toWritableMap().toHashMap(),
        "isEdgeToEdge" to isEdgeToEdgeFeatureFlagOn,
    )
  }

  override fun onHostResume() {
    updateFontScale()
  }

  /**
   * Re-reads the font scale from the configuration and emits `didUpdateDimensions` if it changed.
   */
  fun updateFontScale() {
    val newFontScale = reactApplicationContext.resources?.configuration?.fontScale
    if (newFontScale != null && newFontScale != fontScale) {
      fontScale = newFontScale
      emitUpdateDimensionsEvent()
    }
  }

  override fun onHostPause(): Unit = Unit

  override fun onHostDestroy(): Unit = Unit

  fun emitUpdateDimensionsEvent() {
    reactApplicationContext.let { context ->
      if (context.hasActiveReactInstance()) {
        // Don't emit an event to JS if the dimensions haven't changed. This runs on every global
        // layout, e.g. on each keystroke in a TextInput, so the values are compared before any
        // map is built.
        val dimensions = getDimensionsValues()
        val previous = previousDimensions
        previousDimensions = dimensions
        if (previous != null && dimensions != previous) {
          context.emitDeviceEvent("didUpdateDimensions", dimensions.toWritableMap())
        }
      } else {
        ReactSoftExceptionLogger.logSoftException(
            NativeDeviceInfoSpec.NAME,
            ReactNoCrashSoftException(
                "No active CatalystInstance, cannot emitUpdateDimensionsEvent",
            ),
        )
      }
    }
  }

  override fun invalidate() {
    super.invalidate()
    reactApplicationContext.removeLifecycleEventListener(this)
  }

  companion object {
    const val NAME: String = NativeDeviceInfoSpec.NAME
  }
}
