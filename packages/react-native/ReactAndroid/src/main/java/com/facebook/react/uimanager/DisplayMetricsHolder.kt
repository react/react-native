/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.uimanager

import android.annotation.SuppressLint
import android.app.Activity
import android.content.Context
import android.util.DisplayMetrics
import android.view.WindowManager
import androidx.core.view.ViewCompat
import androidx.core.view.WindowInsetsCompat
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.uimanager.PixelUtil.pxToDp
import com.facebook.react.views.view.isEdgeToEdgeFeatureFlagOn

/**
 * Holds an instance of the current DisplayMetrics so we don't have to thread it through all the
 * classes that need it.
 */
public object DisplayMetricsHolder {
  private const val INITIALIZATION_MISSING_MESSAGE =
      "DisplayMetricsHolder must be initialized with initDisplayMetricsIfNotInitialized or initDisplayMetrics"

  @JvmStatic private var screenDisplayMetrics: DisplayMetrics? = null

  /** Screen metrics returns the metrics of the default screen on the device. */
  @JvmStatic
  public fun getScreenDisplayMetrics(): DisplayMetrics {
    checkNotNull(screenDisplayMetrics) { INITIALIZATION_MISSING_MESSAGE }
    return screenDisplayMetrics as DisplayMetrics
  }

  @JvmStatic
  public fun setScreenDisplayMetrics(displayMetrics: DisplayMetrics?) {
    screenDisplayMetrics = displayMetrics
  }

  @JvmStatic
  public fun initDisplayMetricsIfNotInitialized(context: Context) {
    if (screenDisplayMetrics != null) {
      return
    }
    initDisplayMetrics(context)
  }

  @JvmStatic
  @SuppressLint("DeprecatedMethod") // for Android Lint
  @Suppress("DEPRECATION") // for Kotlin compiler
  public fun initDisplayMetrics(context: Context) {
    val displayMetrics = context.resources.displayMetrics
    val screenDisplayMetrics = DisplayMetrics()
    screenDisplayMetrics.setTo(displayMetrics)
    try {
      val wm = context.getSystemService(Context.WINDOW_SERVICE) as WindowManager
      // getRealMetrics includes system decor (e.g. nav bar) excluded from resource metrics.
      wm.defaultDisplay.getRealMetrics(screenDisplayMetrics)
    } catch (_: Exception) {
      // Non-visual contexts (e.g. Application) may throw on API 30+.
      // Falls back to resource display metrics copied via setTo() above.
    }
    if (
        displayMetrics.densityDpi != screenDisplayMetrics.densityDpi &&
            ReactNativeFeatureFlags.useWindowDensityForDisplayMetricsAndroid()
    ) {
      screenDisplayMetrics.density = displayMetrics.density
      screenDisplayMetrics.densityDpi = displayMetrics.densityDpi
    }
    // Preserve fontScale from the configuration because getRealMetrics() returns
    // physical display metrics without the system font scale setting.
    // This is needed for proper text scaling when fontScale < 1.0
    screenDisplayMetrics.scaledDensity = displayMetrics.scaledDensity
    DisplayMetricsHolder.screenDisplayMetrics = screenDisplayMetrics
  }

  internal fun getStatusBarHeightPx(activity: Activity?): Int {
    val windowInsets = activity?.window?.decorView?.let(ViewCompat::getRootWindowInsets) ?: return 0
    return windowInsets
        .getInsets(
            WindowInsetsCompat.Type.statusBars() or
                WindowInsetsCompat.Type.navigationBars() or
                WindowInsetsCompat.Type.displayCutout(),
        )
        .top
  }

  /**
   * Returns the encoded screen size for positioning a Modal on its first frame.
   *
   * Excludes vertical system bar insets that the Modal window will not draw behind, matching
   * [com.facebook.react.views.modal.ReactModalHostView]:
   * - When [navigationBarTranslucent] or [isEdgeToEdgeFeatureFlagOn] is true, the Modal renders
   *   edge-to-edge across the full screen height (no vertical insets subtracted).
   * - When only [statusBarTranslucent] is true, only bottom insets are subtracted.
   * - Otherwise, both top and bottom vertical insets are subtracted.
   *
   * @param activity the [Activity] to get the insets from.
   * @param statusBarTranslucent whether the Modal draws behind the status bar.
   * @param navigationBarTranslucent whether the Modal draws behind the navigation bar.
   * @return the encoded screen size as a [Long] value, where the first 32 bits represent the width
   *   and the last 32 bits represent the height in dp (density-independent pixels).
   */
  // This annotation can be removed once FabricUIManager is migrated to Kotlin
  @JvmOverloads
  @JvmName("getEncodedScreenSizeWithoutVerticalInsets")
  @JvmStatic
  internal fun getEncodedScreenSizeWithoutVerticalInsets(
      activity: Activity?,
      statusBarTranslucent: Boolean = false,
      navigationBarTranslucent: Boolean = false,
  ): Long {
    if (activity == null) {
      return 0
    }
    val metrics = checkNotNull(screenDisplayMetrics)
    if (navigationBarTranslucent || isEdgeToEdgeFeatureFlagOn) {
      return encodeFloatsToLong(
          metrics.widthPixels.toFloat().pxToDp(),
          metrics.heightPixels.toFloat().pxToDp(),
      )
    }
    val windowInsets = activity.window?.decorView?.let(ViewCompat::getRootWindowInsets) ?: return 0
    val insets =
        windowInsets.getInsets(
            WindowInsetsCompat.Type.statusBars() or
                WindowInsetsCompat.Type.navigationBars() or
                WindowInsetsCompat.Type.displayCutout(),
        )
    val verticalInsets = if (statusBarTranslucent) insets.bottom else insets.top + insets.bottom
    return encodeFloatsToLong(
        metrics.widthPixels.toFloat().pxToDp(),
        (metrics.heightPixels - verticalInsets).toFloat().pxToDp(),
    )
  }

  internal fun encodeFloatsToLong(width: Float, height: Float): Long =
      (width.toRawBits().toLong()) shl 32 or (height.toRawBits().toLong())
}
