/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:Suppress("DEPRECATION")

package com.facebook.react.views.modal

import android.annotation.SuppressLint
import android.app.Activity
import android.app.Dialog
import android.content.Context
import android.content.DialogInterface
import android.graphics.Rect
import android.os.Build
import android.util.TypedValue
import android.view.Gravity
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.view.ViewStructure
import android.view.WindowManager
import android.view.accessibility.AccessibilityEvent
import android.view.accessibility.AccessibilityNodeInfo
import android.widget.FrameLayout
import androidx.activity.ComponentDialog
import androidx.activity.OnBackPressedCallback
import androidx.annotation.UiThread
import androidx.core.view.ViewCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import com.facebook.common.logging.FLog
import com.facebook.react.R
import com.facebook.react.bridge.GuardedRunnable
import com.facebook.react.bridge.LifecycleEventListener
import com.facebook.react.bridge.ReactContext
import com.facebook.react.bridge.UiThreadUtil
import com.facebook.react.bridge.WritableMap
import com.facebook.react.bridge.WritableNativeMap
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.common.annotations.VisibleForTesting
import com.facebook.react.common.build.ReactBuildConfig
import com.facebook.react.config.ReactFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.uimanager.JSKeyDispatcher
import com.facebook.react.uimanager.JSPointerDispatcher
import com.facebook.react.uimanager.JSTouchDispatcher
import com.facebook.react.uimanager.PixelUtil.pxToDp
import com.facebook.react.uimanager.RootView
import com.facebook.react.uimanager.StateWrapper
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.uimanager.UIManagerHelper
import com.facebook.react.uimanager.UIManagerModule
import com.facebook.react.uimanager.events.EventDispatcher
import com.facebook.react.views.common.ContextUtils
import com.facebook.react.views.view.ReactViewGroup
import com.facebook.react.views.view.disableEdgeToEdge
import com.facebook.react.views.view.enableEdgeToEdge
import com.facebook.react.views.view.isEdgeToEdgeFeatureFlagOn
import com.facebook.react.views.view.setStatusBarTranslucency

internal fun getContentSizedPresentingBounds(decor: View): Rect {
  val insets =
      ViewCompat.getRootWindowInsets(decor)
          ?.getInsets(
              WindowInsetsCompat.Type.systemBars() or WindowInsetsCompat.Type.displayCutout()
          )
  return Rect(
      insets?.left ?: 0,
      insets?.top ?: 0,
      decor.width - (insets?.right ?: 0),
      decor.height - (insets?.bottom ?: 0),
  )
}

/**
 * ReactModalHostView is a view that sits in the view hierarchy representing a Modal view.
 *
 * It does a number of things:
 * 1. It creates a [Dialog]. We use this Dialog to actually display the Modal in the window.
 * 2. It creates a [DialogRootViewGroup]. This view is the view that is displayed by the Dialog. To
 *    display a view within a Dialog, that view must have its parent set to the window the Dialog
 *    creates. Because of this, we can not use the ReactModalHostView since it sits in the normal
 *    React view hierarchy. We do however want all of the layout magic to happen as if the
 *    DialogRootViewGroup were part of the hierarchy. Therefore, we forward all view changes around
 *    addition and removal of views to the DialogRootViewGroup.
 */
@SuppressLint("ViewConstructor")
public class ReactModalHostView(context: ThemedReactContext) :
    ViewGroup(context), LifecycleEventListener {

  @get:VisibleForTesting
  public var dialog: ComponentDialog? = null
    private set

  public var transparent: Boolean = false
  public var onShowListener: DialogInterface.OnShowListener? = null
  public var onRequestCloseListener: OnRequestCloseListener? = null

  internal var dialogTitle: String? = null
  private var dialogTitleApplied = false

  internal var contentSized: Boolean = false
    set(value) {
      if (field != value) {
        field = value
        dialogRootViewGroup.isContentSized = value
        createNewDialog = true
      }
    }

  internal var allowOutsidePressDismissal: Boolean = false

  public var statusBarTranslucent: Boolean = false
    get() = field || isEdgeToEdgeFeatureFlagOn
    set(value) {
      field = value
      createNewDialog = createNewDialog || !isEdgeToEdgeFeatureFlagOn
    }

  public var navigationBarTranslucent: Boolean = false
    get() = field || isEdgeToEdgeFeatureFlagOn
    set(value) {
      field = value
      createNewDialog = createNewDialog || !isEdgeToEdgeFeatureFlagOn
    }

  public var animationType: String? = null
    set(value) {
      field = value
      createNewDialog = true
    }

  public var hardwareAccelerated: Boolean = false
    set(value) {
      field = value
      createNewDialog = true
    }

  public var stateWrapper: StateWrapper?
    get() = dialogRootViewGroup.stateWrapper
    public set(stateWrapper) {
      dialogRootViewGroup.stateWrapper = stateWrapper
    }

  public var eventDispatcher: EventDispatcher?
    get() = dialogRootViewGroup.eventDispatcher
    public set(eventDispatcher) {
      dialogRootViewGroup.eventDispatcher = eventDispatcher
    }

  private val dialogRootViewGroup: DialogRootViewGroup

  // Set this flag to true if changing a particular property on the view requires a new Dialog to
  // be created or Dialog was destroyed. For instance, animation does since it affects Dialog
  // creation through the theme
  // but transparency does not since we can access the window to update the property.
  private var createNewDialog = false
  private var presentingDecorView: View? = null
  private var lastPresentingSize: Pair<Int, Int>? = null
  private var presentingHorizontalOffset = 0

  private val contentLayoutListener =
      View.OnLayoutChangeListener { _, _, _, _, _, _, _, _, _ ->
        if (contentSized && hasContentSizedBounds()) {
          if (dialog == null || createNewDialog) {
            showOrUpdate()
          } else {
            resizeContentSizedDialog()
          }
        }
      }

  private val presentingLayoutListener =
      View.OnLayoutChangeListener { view, _, _, _, _, _, _, _, _ -> updatePresentingSize(view) }

  init {
    dialogRootViewGroup = DialogRootViewGroup(context)
  }

  public override fun dispatchProvideStructure(structure: ViewStructure) {
    dialogRootViewGroup.dispatchProvideStructure(structure)
  }

  override fun shouldDelayChildPressedState(): Boolean = false

  protected override fun onLayout(changed: Boolean, l: Int, t: Int, r: Int, b: Int) {
    // Fabric lays out the modal content directly.
  }

  private val modalContent: View?
    get() = dialogRootViewGroup.getChildAt(0)

  private fun hasContentSizedBounds(): Boolean =
      isAttachedToWindow && modalContent?.let { it.width > 0 && it.height > 0 } == true

  private fun resizeContentSizedDialog() {
    val content = modalContent ?: return
    val currentDialog = dialog ?: return
    val window = currentDialog.window ?: return
    if (!currentDialog.isShowing) {
      return
    }
    val horizontalOffset = if (navigationBarTranslucent) presentingHorizontalOffset else 0
    val attributes = window.attributes
    if (
        attributes.width == content.width &&
            attributes.height == content.height &&
            attributes.x == horizontalOffset
    ) {
      return
    }
    // Fabric can deliver bounds before the dialog decor attaches.
    try {
      attributes.width = content.width
      attributes.height = content.height
      attributes.x = horizontalOffset
      window.attributes = attributes
    } catch (e: IllegalArgumentException) {
      FLog.e(TAG, "ReactModalHostView: error while resizing dialog: ", e.message)
    }
  }

  private fun observePresentingWindow(activity: Activity?) {
    val decor = if (contentSized && isAttachedToWindow) activity?.window?.decorView else null
    if (decor !== presentingDecorView) {
      presentingDecorView?.removeOnLayoutChangeListener(presentingLayoutListener)
      presentingDecorView = decor
      lastPresentingSize = null
      presentingHorizontalOffset = 0
      decor?.addOnLayoutChangeListener(presentingLayoutListener)
    }
    decor?.let(::updatePresentingSize)
  }

  private fun updatePresentingSize(decor: View) {
    if (stateWrapper == null) {
      return
    }
    val bounds = getContentSizedPresentingBounds(decor)
    val width = bounds.width()
    val height = bounds.height()
    if (width <= 0 || height <= 0) {
      return
    }
    // Edge-to-edge dialogs are centered on the full window unless explicitly offset.
    val horizontalOffset = (bounds.left - (decor.width - bounds.right)) / 2
    if (presentingHorizontalOffset != horizontalOffset) {
      presentingHorizontalOffset = horizontalOffset
      if (hasContentSizedBounds()) {
        resizeContentSizedDialog()
      }
    }
    if (lastPresentingSize != (width to height)) {
      lastPresentingSize = width to height
      dialogRootViewGroup.updateState(width, height)
    }
  }

  override fun setId(id: Int) {
    super.setId(id)

    // Forward the ID to our content view, so event dispatching behaves correctly
    dialogRootViewGroup.id = id
  }

  protected override fun onAttachedToWindow() {
    super.onAttachedToWindow()
    modalContent?.addOnLayoutChangeListener(contentLayoutListener)
    (context as ThemedReactContext).addLifecycleEventListener(this)
    if (contentSized) {
      showOrUpdate()
    }
  }

  protected override fun onDetachedFromWindow() {
    super.onDetachedFromWindow()
    onDropInstance()
  }

  public override fun addView(child: View?, index: Int) {
    UiThreadUtil.assertOnUiThread()
    dialogRootViewGroup.addView(child, index)
    if (isAttachedToWindow) {
      child?.addOnLayoutChangeListener(contentLayoutListener)
    }
  }

  public override fun getChildCount(): Int = dialogRootViewGroup.childCount

  public override fun getChildAt(index: Int): View? = dialogRootViewGroup.getChildAt(index)

  public override fun removeView(child: View?) {
    UiThreadUtil.assertOnUiThread()

    if (child != null) {
      child.removeOnLayoutChangeListener(contentLayoutListener)
      dialogRootViewGroup.removeView(child)
    }
  }

  public override fun removeViewAt(index: Int) {
    removeView(getChildAt(index))
  }

  public override fun addChildrenForAccessibility(outChildren: ArrayList<View>) {
    // Explicitly override this to prevent accessibility events being passed down to children
    // Those will be handled by the mHostView which lives in the dialog
  }

  // Explicitly override this to prevent accessibility events being passed down to children
  // Those will be handled by the mHostView which lives in the dialog
  public override fun dispatchPopulateAccessibilityEvent(event: AccessibilityEvent): Boolean = false

  public fun onDropInstance() {
    modalContent?.removeOnLayoutChangeListener(contentLayoutListener)
    observePresentingWindow(null)
    (context as ThemedReactContext).removeLifecycleEventListener(this)
    dismiss()
  }

  private fun dismiss() {
    UiThreadUtil.assertOnUiThread()

    dialog?.let { nonNullDialog ->
      if (nonNullDialog.isShowing) {
        nonNullDialog.window?.let { window ->
          (context as ThemedReactContext).onExtraWindowDestroy(window)
        }
        val dialogContext =
            ContextUtils.findContextOfType(nonNullDialog.context, Activity::class.java)
        // A destroyed Activity (e.g. relaunched on a configuration change without finishing) has
        // already removed the dialog's window, so dismissing it would throw.
        if (dialogContext == null || !(dialogContext.isFinishing || dialogContext.isDestroyed)) {
          try {
            nonNullDialog.dismiss()
          } catch (e: IllegalArgumentException) {
            FLog.e(TAG, "ReactModalHostView: error while dismissing dialog: ", e.message)
          }
        }
      }
      dialog = null
      dialogTitleApplied = false
      createNewDialog = true

      // We need to remove the mHostView from the parent
      // It is possible we are dismissing this dialog and reattaching the hostView to another
      (dialogRootViewGroup.parent as? ViewGroup)?.removeViewAt(0)
    }
  }

  public override fun onHostResume() {
    // We show the dialog again when the host resumes
    showOrUpdate()
  }

  public override fun onHostPause() {
    // do nothing
  }

  public override fun onHostDestroy() {
    // Drop the instance if the host is destroyed which will dismiss the dialog
    onDropInstance()
  }

  private fun getCurrentActivity(): Activity? = (context as ThemedReactContext).currentActivity

  private fun isFlagSecureSet(activity: Activity?): Boolean {
    if (activity == null) {
      return false
    }

    val flags = activity.window.attributes.flags
    return (flags and WindowManager.LayoutParams.FLAG_SECURE) != 0
  }

  /**
   * showOrUpdate will display the Dialog. It is called by the manager once all properties are set
   * because we need to know all of them before creating the Dialog. It is also smart during updates
   * if the changed properties can be applied directly to the Dialog or require the recreation of a
   * new Dialog.
   */
  public fun showOrUpdate() {
    UiThreadUtil.assertOnUiThread()

    val currentActivity = getCurrentActivity()
    val activityCanShow =
        currentActivity != null && !currentActivity.isFinishing && !currentActivity.isDestroyed
    observePresentingWindow(if (activityCanShow) currentActivity else null)

    if (createNewDialog) {
      dismiss()
    } else if (dialog != null) {
      updateProperties()
      if (contentSized && hasContentSizedBounds()) {
        resizeContentSizedDialog()
      }
      return
    }

    if (contentSized && (!activityCanShow || !hasContentSizedBounds())) {
      return
    }

    // Reset the flag since we are going to create a new dialog
    createNewDialog = false
    val theme: Int =
        when (animationType) {
          "fade" -> R.style.Theme_FullScreenDialogAnimatedFade
          "slide" -> R.style.Theme_FullScreenDialogAnimatedSlide
          else -> R.style.Theme_FullScreenDialog
        }

    val newDialog =
        if (contentSized) ReactModalDialog(currentActivity ?: context, theme)
        else ComponentDialog(currentActivity ?: context, theme)
    dialog = newDialog
    val window = requireNotNull(newDialog.window)
    window.setFlags(
        WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE,
        WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE,
    )

    newDialog.setContentView(contentView)
    if (contentSized) {
      val content = checkNotNull(modalContent)
      window.setGravity(Gravity.CENTER)
      window.attributes =
          window.attributes.apply {
            width = content.width
            height = content.height
            x = if (navigationBarTranslucent) presentingHorizontalOffset else 0
          }
    }
    updateProperties()

    newDialog.setOnShowListener(onShowListener)

    val handleCloseAction: () -> Unit = {
      val listener =
          checkNotNull(onRequestCloseListener) {
            "onRequestClose callback must be set if back key is expected to close the modal"
          }
      listener.onRequestClose(newDialog)
    }

    val backPressedCallback: OnBackPressedCallback =
        object : OnBackPressedCallback(true) {
          override fun handleOnBackPressed() {
            handleCloseAction()
          }
        }

    newDialog.onBackPressedDispatcher.addCallback(newDialog, backPressedCallback)
    newDialog.setOnKeyListener(
        object : DialogInterface.OnKeyListener {
          override fun onKey(dialog: DialogInterface, keyCode: Int, event: KeyEvent): Boolean {
            if (event.action == KeyEvent.ACTION_UP) {
              // We need to stop the BACK button and ESCAPE key from closing the dialog by default
              // so we capture that event and instead inform JS so that it can make the decision as
              // to whether or not to allow the back/escape key to close the dialog. If it chooses
              // to, it can just set visible to false on the Modal and the Modal will go away
              if (keyCode == KeyEvent.KEYCODE_BACK || keyCode == KeyEvent.KEYCODE_ESCAPE) {
                // Consuming the event here keeps it from reaching the dialog's views, so send the
                // keyup to JS ourselves to match the keydown it already received.
                dialogRootViewGroup.dispatchJSKeyEvent(event)
                handleCloseAction()
                return true
              } else {
                // We redirect the rest of the key events to the current activity, since the
                // activity expects to receive those events and react to them, ie. in the case of
                // the dev menu
                val innerCurrentActivity =
                    (this@ReactModalHostView.context as ReactContext).currentActivity
                if (innerCurrentActivity != null) {
                  val handled = innerCurrentActivity.onKeyUp(keyCode, event)
                  if (handled) {
                    // The event won't reach the dialog's views, so send the keyup to JS here.
                    dialogRootViewGroup.dispatchJSKeyEvent(event)
                  }
                  return handled
                }
              }
            }
            return false
          }
        },
    )

    window.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE)
    if (hardwareAccelerated) {
      window.addFlags(WindowManager.LayoutParams.FLAG_HARDWARE_ACCELERATED)
    }
    val flagSecureSet = isFlagSecureSet(currentActivity)
    if (flagSecureSet) {
      window.setFlags(
          WindowManager.LayoutParams.FLAG_SECURE,
          WindowManager.LayoutParams.FLAG_SECURE,
      )
    }
    if (activityCanShow) {
      newDialog.show()
      updateSystemAppearance()
      window.clearFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE)
      (context as ThemedReactContext).onExtraWindowCreate(window)
    }
  }

  private val contentView: View
    /**
     * Returns the view that will be the root view of the dialog. We are wrapping this in a
     * FrameLayout because this is the system's way of notifying us that the dialog size has
     * changed. This has the pleasant side-effect of us not having to preface all Modals with "top:
     * statusBarHeight", since that margin will be included in the FrameLayout.
     */
    get() =
        FrameLayout(context).apply {
          addView(dialogRootViewGroup)
          if (!statusBarTranslucent) {
            // this is needed to prevent content hiding behind systems bars < API 30
            this.fitsSystemWindows = true
          }
        }

  /**
   * updateProperties will update the properties that do not require us to recreate the dialog
   * Properties that do require us to recreate the dialog should set mPropertyRequiresNewDialog to
   * true when the property changes
   */
  private fun updateProperties() {
    val dialog = checkNotNull(dialog) { "dialog must exist when we call updateProperties" }
    val dialogWindow =
        checkNotNull(dialog.window) { "dialog must have window when we call updateProperties" }
    val currentActivity = getCurrentActivity()
    if (currentActivity == null || currentActivity.isFinishing || currentActivity.isDestroyed) {
      // If the activity has disappeared, then we shouldn't update the window associated to the
      // Dialog.
      return
    }
    try {
      val title = dialogTitle
      if (title != null) {
        dialogTitleApplied = true
        dialogWindow.setTitle(title)
      } else if (dialogTitleApplied) {
        // The window manager keeps the previous title when given null.
        dialogWindow.setTitle("")
        dialogTitleApplied = false
      }
      if (contentSized) {
        dialog.setCanceledOnTouchOutside(allowOutsidePressDismissal)
      }
      val activityWindow = currentActivity.window
      if (activityWindow != null) {
        val activityWindowFlags = activityWindow.attributes.flags
        if ((activityWindowFlags and WindowManager.LayoutParams.FLAG_FULLSCREEN) != 0) {
          dialogWindow.addFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN)
        } else {
          dialogWindow.clearFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN)
        }
      }

      // Navigation bar cannot be translucent without status bar being translucent too
      if (navigationBarTranslucent) {
        dialogWindow.enableEdgeToEdge()
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q && transparent) {
          dialogWindow.isNavigationBarContrastEnforced = false
        }
      } else {
        dialogWindow.disableEdgeToEdge()
        dialogWindow.setStatusBarTranslucency(statusBarTranslucent)
      }

      // Transparent modals are never dimmed.
      if (transparent) {
        dialogWindow.clearFlags(WindowManager.LayoutParams.FLAG_DIM_BEHIND)
      } else {
        dialogWindow.setDimAmount(resolveThemeDimAmount(dialog.context))
        dialogWindow.addFlags(WindowManager.LayoutParams.FLAG_DIM_BEHIND)
      }
    } catch (e: IllegalArgumentException) {
      // This is to prevent a crash from the following error, without a clear repro steps:
      // java.lang.IllegalArgumentException: View=DecorView@c94931b[XxxActivity] not attached to
      // window manager
      FLog.e(TAG, "ReactModalHostView: error while setting window flags: ", e.message)
    }
  }

  private fun resolveThemeDimAmount(context: Context): Float {
    val value = TypedValue()
    if (!context.theme.resolveAttribute(android.R.attr.backgroundDimAmount, value, true)) {
      return DEFAULT_DIM_AMOUNT
    }
    val amount =
        when (value.type) {
          TypedValue.TYPE_FLOAT -> value.float
          TypedValue.TYPE_INT_DEC,
          TypedValue.TYPE_INT_HEX -> value.data.toFloat()
          else -> return DEFAULT_DIM_AMOUNT
        }
    return amount.takeIf { it in 0f..1f } ?: DEFAULT_DIM_AMOUNT
  }

  /**
   * Updates the system appearance of the dialog to match the activity that it is being displayed
   * on.
   */
  private fun updateSystemAppearance() {
    val currentActivity = getCurrentActivity() ?: return
    val dialog = checkNotNull(dialog) { "dialog must exist when we call updateProperties" }
    val dialogWindow =
        checkNotNull(dialog.window) { "dialog must have window when we call updateProperties" }
    val activityWindow = currentActivity.window
    // Modeled after the version check in StatusBarModule.setStyle
    if (Build.VERSION.SDK_INT > Build.VERSION_CODES.R) {
      val activityWindowInsetsController =
          WindowInsetsControllerCompat(activityWindow, activityWindow.decorView)
      val dialogWindowInsetsController =
          WindowInsetsControllerCompat(dialogWindow, dialogWindow.decorView)

      if (isEdgeToEdgeFeatureFlagOn) {
        activityWindowInsetsController.systemBarsBehavior =
            WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
        dialogWindowInsetsController.systemBarsBehavior =
            WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
      }

      dialogWindowInsetsController.isAppearanceLightStatusBars =
          activityWindowInsetsController.isAppearanceLightStatusBars

      activityWindow.decorView.rootWindowInsets?.let { insets ->
        val activityRootWindowInsets = WindowInsetsCompat.toWindowInsetsCompat(insets)
        syncSystemBarsVisibility(activityRootWindowInsets, dialogWindowInsetsController)
      }
    } else {
      dialogWindow.decorView.systemUiVisibility = activityWindow.decorView.systemUiVisibility
    }
  }

  /**
   * Syncs the visibility of the system bars based on their visibility in the root window insets.
   * This ensures consistency between the system bars visibility in the activity and the dialog.
   */
  private fun syncSystemBarsVisibility(
      activityRootWindowInsets: WindowInsetsCompat,
      dialogWindowInsetsController: WindowInsetsControllerCompat?,
      types: List<Int> =
          listOf(WindowInsetsCompat.Type.statusBars(), WindowInsetsCompat.Type.navigationBars()),
  ) {
    types.forEach { type ->
      val isVisible = activityRootWindowInsets.isVisible(type)
      if (isVisible) {
        dialogWindowInsetsController?.show(type)
      } else {
        dialogWindowInsetsController?.hide(type)
      }
    }
  }

  /**
   * Sets the testID on the DialogRootViewGroup. Since the accessibility events are not triggered on
   * the on the ReactModalHostView, the testID is forwarded to the DialogRootViewGroup to set the
   * resource-id.
   */
  public fun setDialogRootViewGroupTestId(testId: String?) {
    dialogRootViewGroup.setTag(R.id.react_test_id, testId)
  }

  // This listener is called when the user presses KeyEvent.KEYCODE_BACK
  // An event is then passed to JS which can either close or not close the Modal by setting the
  // visible property
  public fun interface OnRequestCloseListener {
    public fun onRequestClose(dialog: DialogInterface?)
  }

  private companion object {
    private const val TAG = "ReactModalHost"
    private const val DEFAULT_DIM_AMOUNT = 0.5f
  }

  private inner class ReactModalDialog(context: Context, theme: Int) :
      ComponentDialog(context, theme) {
    override fun cancel() {
      // An outside press requests closure; JS owns whether the modal is visible.
      onRequestCloseListener?.onRequestClose(this)
    }
  }

  /**
   * DialogRootViewGroup is the ViewGroup which contains all the children of a Modal. It gets all
   * child information forwarded from [ReactModalHostView] and uses that to create children. It is
   * also responsible for acting as a RootView and handling touch events. It does this the same way
   * as ReactRootView.
   *
   * To get layout to work properly, we need to layout all the elements within the Modal as if they
   * can fill the entire window. To do that, we need to explicitly set the styleWidth and
   * styleHeight on the LayoutShadowNode to be the window size. This is done through the
   * UIManagerModule, and will then cause the children to layout as if they can fill the window.
   */
  public class DialogRootViewGroup internal constructor(context: Context) :
      ReactViewGroup(context), RootView {

    internal var isContentSized: Boolean = false
    internal var stateWrapper: StateWrapper? = null
    internal var eventDispatcher: EventDispatcher? = null

    private var viewWidth = 0
    private var viewHeight = 0
    private val jSTouchDispatcher: JSTouchDispatcher = JSTouchDispatcher(this)
    private var jSPointerDispatcher: JSPointerDispatcher? = null
    private var jSKeyDispatcher: JSKeyDispatcher? = null

    private val reactContext: ThemedReactContext
      get() = context as ThemedReactContext

    init {
      if (ReactFeatureFlags.dispatchPointerEvents) {
        jSPointerDispatcher = JSPointerDispatcher(this)
      }
      if (ReactNativeFeatureFlags.enableKeyEvents()) {
        jSKeyDispatcher = JSKeyDispatcher()
      }
    }

    override fun onInitializeAccessibilityNodeInfo(info: AccessibilityNodeInfo) {
      super.onInitializeAccessibilityNodeInfo(info)

      val testId = getTag(R.id.react_test_id) as String?
      if (testId != null) {
        info.viewIdResourceName = testId
      }
    }

    override fun onSizeChanged(w: Int, h: Int, oldw: Int, oldh: Int) {
      super.onSizeChanged(w, h, oldw, oldh)
      viewWidth = w
      viewHeight = h

      // Content-sized windows must not feed their own size back into Fabric's screen bounds.
      if (!isContentSized) {
        updateState(viewWidth, viewHeight)
      }
    }

    @UiThread
    public fun updateState(width: Int, height: Int) {
      val realWidth: Float = width.toFloat().pxToDp()
      val realHeight: Float = height.toFloat().pxToDp()

      val sw = stateWrapper
      if (sw != null) {
        // new architecture
        val newStateData: WritableMap = WritableNativeMap()
        newStateData.putDouble("screenWidth", realWidth.toDouble())
        newStateData.putDouble("screenHeight", realHeight.toDouble())
        sw.updateState(newStateData)
      } else if (!ReactBuildConfig.UNSTABLE_ENABLE_MINIFY_LEGACY_ARCHITECTURE) {
        // When UNSTABLE_ENABLE_MINIFY_LEGACY_ARCHITECTURE = true, means the Legacy Architecture is
        // fully disabled and can be minified.
        // The goal is to compile-out UIManagerModule from the following code block:
        run {
          // old architecture
          // TODO: T44725185 remove after full migration to Fabric
          reactContext.runOnNativeModulesQueueThread(
              object : GuardedRunnable(reactContext) {
                override fun runGuarded() {
                  reactContext.reactApplicationContext
                      .getNativeModule(UIManagerModule::class.java)
                      ?.updateNodeSize(id, viewWidth, viewHeight)
                }
              },
          )
        }
      }
    }

    override fun handleException(t: Throwable) {
      reactContext.reactApplicationContext.handleException(RuntimeException(t))
    }

    override fun onInterceptTouchEvent(event: MotionEvent): Boolean {
      eventDispatcher?.let { eventDispatcher ->
        jSTouchDispatcher.handleTouchEvent(event, eventDispatcher, reactContext)
        jSPointerDispatcher?.handleMotionEvent(event, eventDispatcher, true)
      }
      return super.onInterceptTouchEvent(event)
    }

    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(event: MotionEvent): Boolean {
      eventDispatcher?.let { eventDispatcher ->
        jSTouchDispatcher.handleTouchEvent(event, eventDispatcher, reactContext)
        jSPointerDispatcher?.handleMotionEvent(event, eventDispatcher, false)
      }
      super.onTouchEvent(event)
      // In case when there is no children interested in handling touch event, we return true from
      // the root view in order to receive subsequent events related to that gesture
      return true
    }

    override fun onInterceptHoverEvent(event: MotionEvent): Boolean {
      eventDispatcher?.let { jSPointerDispatcher?.handleMotionEvent(event, it, true) }
      return super.onInterceptHoverEvent(event)
    }

    override fun onHoverEvent(event: MotionEvent): Boolean {
      eventDispatcher?.let { jSPointerDispatcher?.handleMotionEvent(event, it, false) }
      return super.onHoverEvent(event)
    }

    @OptIn(UnstableReactNativeAPI::class)
    override fun onChildStartedNativeGesture(childView: View?, ev: MotionEvent) {
      eventDispatcher?.let { eventDispatcher ->
        jSTouchDispatcher.onChildStartedNativeGesture(ev, eventDispatcher, reactContext)
        jSPointerDispatcher?.onChildStartedNativeGesture(childView, ev, eventDispatcher)
      }
    }

    override fun onChildEndedNativeGesture(childView: View, ev: MotionEvent) {
      eventDispatcher?.let { jSTouchDispatcher.onChildEndedNativeGesture(ev, it) }
      jSPointerDispatcher?.onChildEndedNativeGesture()
    }

    override fun requestDisallowInterceptTouchEvent(disallowIntercept: Boolean) {
      // No-op - override in order to still receive events to onInterceptTouchEvent
      // even when some other view disallow that
    }

    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
      // Dispatch during the capture phase before children handle the event as the focus could shift
      dispatchJSKeyEvent(event)
      return super.dispatchKeyEvent(event)
    }

    /**
     * Sends [event] to JS as a keydown or keyup event targeting the focused view in this Modal.
     *
     * The Modal is shown in its own window, so the key dispatch of the React root it belongs to
     * never sees key events for views inside it. This mirrors what
     * [com.facebook.react.runtime.ReactSurfaceView] and [com.facebook.react.ReactRootView] do for
     * their own window.
     */
    internal fun dispatchJSKeyEvent(event: KeyEvent) {
      val keyDispatcher = jSKeyDispatcher ?: return
      eventDispatcher?.let { eventDispatcher ->
        keyDispatcher.handleKeyEvent(event, eventDispatcher, UIManagerHelper.getSurfaceId(this))
      }
    }

    override fun requestChildFocus(child: View?, focused: View?) {
      super.requestChildFocus(child, focused)

      if (ReactNativeFeatureFlags.enableKeyEvents()) {
        val focusedViewTag = focused?.id
        if (focusedViewTag != null) {
          jSKeyDispatcher?.setFocusedView(focusedViewTag)
        }
      }
    }

    override fun onFocusChanged(gainFocus: Boolean, direction: Int, previouslyFocusedRect: Rect?) {
      super.onFocusChanged(gainFocus, direction, previouslyFocusedRect)

      if (ReactNativeFeatureFlags.enableKeyEvents()) {
        if (gainFocus) {
          val focusedViewTag = focusedChild?.id
          if (focusedViewTag != null) {
            jSKeyDispatcher?.setFocusedView(focusedViewTag)
          }
        } else {
          jSKeyDispatcher?.clearFocus()
        }
      }
    }
  }
}
