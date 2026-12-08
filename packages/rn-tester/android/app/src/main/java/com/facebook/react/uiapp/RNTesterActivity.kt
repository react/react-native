/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.uiapp

import android.content.res.Configuration
import android.graphics.Color
import android.os.Bundle
import android.view.View
import android.view.ViewGroup
import android.widget.FrameLayout
import android.widget.LinearLayout
import androidx.core.graphics.drawable.toDrawable
import androidx.core.view.ViewCompat
import androidx.core.view.WindowInsetsCompat
import com.facebook.react.FBRNTesterEndToEndHelper
import com.facebook.react.ReactActivity
import com.facebook.react.defaults.DefaultReactActivityDelegate
import com.facebook.react.devsupport.DevMenuConfiguration
import com.facebook.react.interfaces.fabric.ReactSurface
import java.io.FileDescriptor
import java.io.PrintWriter

internal open class RNTesterActivity : ReactActivity() {
  private var companionSurface: ReactSurface? = null

  class RNTesterActivityDelegate(val activity: ReactActivity, mainComponentName: String) :
      DefaultReactActivityDelegate(activity, mainComponentName) {
    private val PARAM_ROUTE = "route"
    private val initialProps = Bundle()

    override fun onCreate(savedInstanceState: Bundle?) {
      // Get remote param before calling super which uses it
      val bundle = activity.intent?.extras

      if (bundle != null && bundle.containsKey(PARAM_ROUTE)) {
        val routeUri = "rntester://example/${bundle.getString(PARAM_ROUTE)}Example"
        initialProps.putString("exampleFromAppetizeParams", routeUri)
      }
      bundle?.getString("fabricRenderer")?.let { renderer ->
        initialProps.putString("fabricSkiaBackend", bundle.getString("fabricSkiaBackend"))
        initialProps.putString("fabricRenderer", if (renderer == "both") "native" else renderer)
      }
      FBRNTesterEndToEndHelper.onCreate(activity.application)
      super.onCreate(savedInstanceState)
    }

    override fun getMainComponentName(): String? =
        if (activity.intent.hasExtra("fabricRenderer")) "SkiaSurfaceExample"
        else super.getMainComponentName()

    override fun getLaunchOptions(): Bundle = initialProps
  }

  // set background color so it will show below transparent system bars on forced edge-to-edge
  private fun maybeUpdateBackgroundColor() {
    val isDarkMode =
        resources.configuration.uiMode and Configuration.UI_MODE_NIGHT_MASK ==
            Configuration.UI_MODE_NIGHT_YES

    val color =
        if (isDarkMode) {
          Color.rgb(11, 6, 0)
        } else {
          Color.rgb(243, 248, 255)
        }

    window?.setBackgroundDrawable(color.toDrawable())
  }

  override fun onCreate(savedInstanceState: Bundle?) {
    super.onCreate(savedInstanceState)

    fullyDrawnReporter.addReporter()
    maybeUpdateBackgroundColor()

    reactDelegate?.reactHost?.let { reactHost ->
      val devMenuConfiguration =
          DevMenuConfiguration(
              devMenuEnabled = true,
              shakeGestureEnabled = true,
              keyboardShortcutsEnabled = true,
          )
      reactHost.setDevMenuConfiguration(devMenuConfiguration)
    }

    // register insets listener to update margins on the ReactRootView to avoid overlap w/ system
    // bars
    reactDelegate?.reactRootView?.let { rootView ->
      val insetsType: Int =
          WindowInsetsCompat.Type.systemBars() or WindowInsetsCompat.Type.displayCutout()

      val windowInsetsListener = { view: View, windowInsets: WindowInsetsCompat ->
        val insets = windowInsets.getInsets(insetsType)

        (view.layoutParams as FrameLayout.LayoutParams).apply {
          setMargins(insets.left, insets.top, insets.right, insets.bottom)
        }

        WindowInsetsCompat.CONSUMED
      }
      ViewCompat.setOnApplyWindowInsetsListener(rootView, windowInsetsListener)
      if (intent.getStringExtra("fabricRenderer") == "both") {
        val host = reactDelegate?.reactHost ?: return@let
        val secondary =
            host.createSurface(
                this,
                "SkiaSurfaceExample",
                Bundle().apply {
                  putString("fabricRenderer", "skia")
                  putString("fabricSkiaBackend", intent.getStringExtra("fabricSkiaBackend"))
                },
            )
        companionSurface = secondary
        (rootView.parent as? ViewGroup)?.removeView(rootView)
        val stack = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL }
        for (child in listOfNotNull(rootView, secondary.view)) {
          val slot = FrameLayout(this)
          slot.addView(child, FrameLayout.LayoutParams(-1, -1))
          stack.addView(slot, LinearLayout.LayoutParams(-1, 0, 1f))
        }
        setContentView(stack)
        secondary.start()
      }
    }
  }

  override fun onDestroy() {
    companionSurface?.stop()
    companionSurface = null
    super.onDestroy()
  }

  override fun onConfigurationChanged(newConfig: Configuration) {
    super.onConfigurationChanged(newConfig)

    // update background color on UI mode change
    maybeUpdateBackgroundColor()
  }

  override fun createReactActivityDelegate() = RNTesterActivityDelegate(this, mainComponentName)

  override fun getMainComponentName() = "RNTesterApp"

  override fun dump(
      prefix: String,
      fd: FileDescriptor?,
      writer: PrintWriter,
      args: Array<String>?,
  ) {
    FBRNTesterEndToEndHelper.maybeDump(prefix, writer, args)
  }
}
