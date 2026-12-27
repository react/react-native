/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.modules.appearance

import android.content.Context
import androidx.appcompat.app.AppCompatDelegate
import com.facebook.fbreact.specs.NativeAppearanceSpec
import com.facebook.jni.annotations.DoNotStrip
import com.facebook.react.bridge.LifecycleEventListener
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.bridge.UiThreadUtil
import com.facebook.react.bridge.buildReadableMap
import com.facebook.react.module.annotations.ReactModule
import com.facebook.react.views.common.UiModeUtils

/** Module that exposes the user's preferred color scheme. */
@ReactModule(name = NativeAppearanceSpec.NAME)
public class AppearanceModule
@JvmOverloads
constructor(
    reactContext: ReactApplicationContext,
    private val overrideColorScheme: OverrideColorScheme? = null,
) : NativeAppearanceSpec(reactContext), LifecycleEventListener {

  private val currentContext: Context
    get() = reactApplicationContext.getCurrentActivity() ?: reactApplicationContext

  private var lastEmittedColorScheme: String = colorSchemeForCurrentConfiguration(currentContext)

  private val schemeChangeListener: () -> Unit = { onConfigurationChanged(currentContext) }

  init {
    // Register as a listener for color scheme changes if override is provided
    overrideColorScheme?.addSchemeChangeListener(schemeChangeListener)
    // A recreated activity delivers its new configuration at creation, not through
    // onConfigurationChanged, so re-check the scheme whenever the host resumes.
    reactApplicationContext.addLifecycleEventListener(this)
  }

  /** Optional override to the current color scheme */
  public interface OverrideColorScheme {
    /**
     * Color scheme will use the return value instead of the current system configuration. Available
     * scheme: {light, dark}
     */
    public fun getScheme(): String

    /**
     * Register a listener to be notified when the color scheme changes. The listener will be
     * invoked whenever the underlying theme preference changes.
     *
     * Default implementation does nothing. Override this method if you want to support dynamic
     * color scheme updates.
     */
    public fun addSchemeChangeListener(listener: () -> Unit) {
      // no-op
    }

    /**
     * Unregisters a previously added color scheme change listener. Default implementation is a
     * no-op; override to remove the listener from your source.
     */
    public fun removeSchemeChangeListener(listener: () -> Unit) {
      // no-op
    }
  }

  private fun colorSchemeForCurrentConfiguration(context: Context): String {
    if (overrideColorScheme != null) {
      return overrideColorScheme.getScheme()
    }

    return if (UiModeUtils.isDarkMode(context)) "dark" else "light"
  }

  public override fun getColorScheme(): String {
    // Attempt to use the Activity context first in order to get the most up to date
    // scheme. This covers the scenario when AppCompatDelegate.setDefaultNightMode()
    // is called directly (which can occur in Brownfield apps for example).
    val activity = reactApplicationContext.getCurrentActivity()
    return colorSchemeForCurrentConfiguration(activity ?: reactApplicationContext)
  }

  public override fun setColorScheme(style: String) {
    UiThreadUtil.runOnUiThread {
      when (style) {
        "dark" -> AppCompatDelegate.setDefaultNightMode(AppCompatDelegate.MODE_NIGHT_YES)
        "light" -> AppCompatDelegate.setDefaultNightMode(AppCompatDelegate.MODE_NIGHT_NO)
        "auto",
        "unspecified" ->
            AppCompatDelegate.setDefaultNightMode(AppCompatDelegate.MODE_NIGHT_FOLLOW_SYSTEM)
      }
    }
  }

  override fun onHostResume() {
    schemeChangeListener.invoke()
  }

  override fun onHostPause(): Unit = Unit

  override fun onHostDestroy(): Unit = Unit

  /** Stub */
  public override fun addListener(eventName: String): Unit = Unit

  /** Stub */
  public override fun removeListeners(count: Double): Unit = Unit

  /*
   * Call this from your root activity whenever configuration changes. If the
   * color scheme has changed, an event will emitted.
   */
  public fun onConfigurationChanged(currentContext: Context) {
    val newColorScheme = colorSchemeForCurrentConfiguration(currentContext)
    if (lastEmittedColorScheme != newColorScheme) {
      lastEmittedColorScheme = newColorScheme
      emitAppearanceChanged(newColorScheme)
    }
  }

  /** Sends an event to the JS instance that the preferred color scheme has changed. */
  public fun emitAppearanceChanged(colorScheme: String) {
    val appearancePreferences = buildReadableMap { put("colorScheme", colorScheme) }

    val reactApplicationContext = getReactApplicationContextIfActiveOrWarn()
    reactApplicationContext?.emitDeviceEvent(APPEARANCE_CHANGED_EVENT_NAME, appearancePreferences)

    // Invalidate platform color cache on native side
    invalidatePlatformColorCache()
  }

  public fun invalidatePlatformColorCache() {
    // call into static invalidatePlatformColorCache?.run() method
    Companion.invalidatePlatformColorCache?.run()
  }

  public override fun invalidate() {
    overrideColorScheme?.removeSchemeChangeListener(schemeChangeListener)
    reactApplicationContext.removeLifecycleEventListener(this)
    invalidatePlatformColorCache()
    super.invalidate()
  }

  public companion object {
    public const val NAME: String = NativeAppearanceSpec.NAME
    private const val APPEARANCE_CHANGED_EVENT_NAME = "appearanceChanged"

    // Must remain `var` (not `val`) — this field is set from JNI in
    // configurePlatformColorCacheInvalidationHook.cpp. Android 17+ crashes
    // if JNI modifies a static final field (which `val` compiles to).
    @DoNotStrip private var invalidatePlatformColorCache: Runnable? = null
  }
}
