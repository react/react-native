/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react

import androidx.activity.BackEventCompat
import androidx.activity.OnBackPressedCallback
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner

@RunWith(RobolectricTestRunner::class)
class ReactActivityTest {

  // The callback registration in onCreate() isn't covered here: onCreate() needs a
  // ReactApplication, and its SDK 36 check never passes with robolectric.properties at sdk=33.
  class TestActivity : ReactActivity()

  /**
   * ReactActivity.onBackPressed() reaches the React host through its delegate, which needs a
   * ReactApplication to be installed. Overriding it lets the callback's own body run without one;
   * the state it leaves the callback in is what these tests are about.
   */
  class StubbedBackActivity : ReactActivity() {
    var backDispatches = 0
      private set

    /**
     * The callback's own state while [onBackPressed] runs. The callback disables itself for the
     * duration of the dispatch, and that is what stops [ReactActivity.onBackPressed] falling back
     * to `super.onBackPressed()`, where the dispatcher would consult this very callback again.
     */
    var enabledDuringDispatch: Boolean? = null
      private set

    override fun onBackPressed() {
      backDispatches++
      enabledDuringDispatch = backPressedCallback.isEnabled
    }
  }

  /**
   * isFinishing() is the last thing that can be overridden without touching the delegate. The probe
   * callback shows up as a back press reaching the dispatcher, which is what
   * invokeDefaultOnBackPressed() is for when the activity is not finishing. It is registered
   * without a lifecycle owner on purpose: those only register on ON_START, which never happens for
   * an activity that is only constructed.
   */
  class GuardActivity : ReactActivity() {
    var finishing = false
    var dispatcherBacks = 0
      private set

    override fun isFinishing(): Boolean = finishing

    fun installProbeCallback() {
      onBackPressedDispatcher.addCallback(
          object : OnBackPressedCallback(true) {
            override fun handleOnBackPressed() {
              dispatcherBacks++
            }
          },
      )
    }
  }

  private lateinit var activity: TestActivity

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    activity = Robolectric.buildActivity(TestActivity::class.java).get()
  }

  @After
  fun tearDown() {
    ReactNativeFeatureFlags.dangerouslyReset()
  }

  @Test
  fun backPressedCallbackIsEnabledByDefault() {
    assertThat(activity.backPressedCallback.isEnabled).isTrue()
  }

  /**
   * The dispatcher takes the last ENABLED callback, so no plain back press can enter this
   * activity's callback while it is disabled, and the value it restores is invisible to one. A
   * started gesture is the case where the dispatcher does not filter: it keeps the callback it saw
   * at ON_BACK_STARTED and prefers it for the commit (activity 1.10.1 stores it at line 225,
   * prefers it at line 257).
   *
   * Reaching that with a real gesture needs a second enabled callback: with React Native's alone,
   * turning it off also unregisters the window-level callback (updateBackInvokedCallbackState,
   * lines 89 to 105, reached from updateEnabledCallbacks at line 114) and Android stops routing the
   * gesture, so the callback is never entered. With a second enabled callback earlier in the list
   * than this one, such as the activity's own FragmentManager, the window-level callback stays
   * registered and the started gesture commits to this one while it is disabled. A library
   * forwarding a press to this callback directly reaches the same code. Either way the callback is
   * entered disabled, and this is the only test that gets here through the dispatcher rather than
   * calling handleOnBackPressed() itself.
   */
  @Test
  fun handleOnBackPressedReachedByAStartedGestureLeavesItDisabled() {
    enablePredictiveBack()
    val withBackStub = Robolectric.buildActivity(StubbedBackActivity::class.java).get()
    withBackStub.onBackPressedDispatcher.addCallback(withBackStub.backPressedCallback)
    withBackStub.onBackPressedDispatcher.dispatchOnBackStarted(BackEventCompat(0f, 0f, 0f, 0))

    withBackStub.backPressedCallback.isEnabled = false
    withBackStub.onBackPressedDispatcher.onBackPressed()

    assertThat(withBackStub.backDispatches).isEqualTo(1)
    assertThat(withBackStub.enabledDuringDispatch).isFalse()
    assertThat(withBackStub.backPressedCallback.isEnabled).isFalse()
  }

  /**
   * The other half: with no gesture in progress, a disabled callback is not entered at all, so an
   * unconditional re-enable cannot be seen by a plain back press. It is the started gesture above
   * that makes the state reachable. This one pins androidx' rule rather than anything in this
   * class: it keeps the row above from going quiet without anyone noticing, because if the
   * dispatcher ever stops preferring the callback that started the gesture, that test stops
   * reaching the code.
   */
  @Test
  fun aDisabledCallbackIsNotEnteredByAPlainBackPress() {
    val withBackStub = Robolectric.buildActivity(StubbedBackActivity::class.java).get()
    withBackStub.onBackPressedDispatcher.addCallback(withBackStub.backPressedCallback)
    withBackStub.backPressedCallback.isEnabled = false

    withBackStub.onBackPressedDispatcher.onBackPressed()

    assertThat(withBackStub.backDispatches).isZero()
    assertThat(withBackStub.backPressedCallback.isEnabled).isFalse()
  }

  @Test
  fun setInterceptEnabledHasNoEffectWithoutFeatureFlag() {
    activity.setInterceptEnabled(false)

    assertThat(activity.backPressedCallback.isEnabled).isTrue()
  }

  @Test
  fun setInterceptEnabledTogglesCallbackWithFeatureFlag() {
    enablePredictiveBack()

    activity.setInterceptEnabled(false)
    assertThat(activity.backPressedCallback.isEnabled).isFalse()

    activity.setInterceptEnabled(true)
    assertThat(activity.backPressedCallback.isEnabled).isTrue()
  }

  @Test
  fun invokeDefaultOnBackPressedRestoresDisabledState() {
    enablePredictiveBack()
    activity.backPressedCallback.isEnabled = false

    activity.invokeDefaultOnBackPressed()

    assertThat(activity.backPressedCallback.isEnabled).isFalse()
  }

  // Without the feature flag, the callback is re-enabled as before, even if it was disabled.
  @Test
  fun invokeDefaultOnBackPressedReEnablesWithoutFeatureFlag() {
    activity.backPressedCallback.isEnabled = false

    activity.invokeDefaultOnBackPressed()

    assertThat(activity.backPressedCallback.isEnabled).isTrue()
  }

  @Test
  fun invokeDefaultOnBackPressedRestoresEnabledState() {
    activity.invokeDefaultOnBackPressed()

    assertThat(activity.backPressedCallback.isEnabled).isTrue()
  }

  // The dispatcher only ever runs an enabled callback, so this path is reached when another
  // callback hands a back press to React Native's directly, through getBackPressedCallback().
  @Test
  fun handleOnBackPressedOnDisabledCallbackLeavesItDisabled() {
    enablePredictiveBack()
    val withBackStub = Robolectric.buildActivity(StubbedBackActivity::class.java).get()
    withBackStub.backPressedCallback.isEnabled = false

    withBackStub.backPressedCallback.handleOnBackPressed()

    assertThat(withBackStub.backDispatches).isEqualTo(1)
    assertThat(withBackStub.enabledDuringDispatch).isFalse()
    assertThat(withBackStub.backPressedCallback.isEnabled).isFalse()
  }

  @Test
  fun handleOnBackPressedReEnablesWithoutFeatureFlag() {
    val withBackStub = Robolectric.buildActivity(StubbedBackActivity::class.java).get()
    withBackStub.backPressedCallback.isEnabled = false

    withBackStub.backPressedCallback.handleOnBackPressed()

    assertThat(withBackStub.backDispatches).isEqualTo(1)
    assertThat(withBackStub.backPressedCallback.isEnabled).isTrue()
  }

  @Test
  fun handleOnBackPressedOnEnabledCallbackLeavesItEnabled() {
    val withBackStub = Robolectric.buildActivity(StubbedBackActivity::class.java).get()

    withBackStub.backPressedCallback.handleOnBackPressed()

    assertThat(withBackStub.backDispatches).isEqualTo(1)
    assertThat(withBackStub.enabledDuringDispatch).isFalse()
    assertThat(withBackStub.backPressedCallback.isEnabled).isTrue()
  }

  // invokeDefaultOnBackPressed() has to leave a finishing activity alone: Android is already
  // tearing it down, and dispatching back again would run a callback that is not ours.
  @Test
  fun invokeDefaultOnBackPressedDoesNotDispatchWhenFinishing() {
    enablePredictiveBack()
    val finishingActivity = Robolectric.buildActivity(GuardActivity::class.java).get()
    finishingActivity.finishing = true
    finishingActivity.installProbeCallback()

    finishingActivity.invokeDefaultOnBackPressed()

    assertThat(finishingActivity.dispatcherBacks).isEqualTo(0)
  }

  @Test
  fun invokeDefaultOnBackPressedDispatchesWhenFinishingWithoutFeatureFlag() {
    val finishingActivity = Robolectric.buildActivity(GuardActivity::class.java).get()
    finishingActivity.finishing = true
    finishingActivity.installProbeCallback()

    finishingActivity.invokeDefaultOnBackPressed()

    assertThat(finishingActivity.dispatcherBacks).isEqualTo(1)
  }

  @Test
  fun invokeDefaultOnBackPressedDispatchesWhenNotFinishing() {
    val normalActivity = Robolectric.buildActivity(GuardActivity::class.java).get()
    normalActivity.finishing = false
    normalActivity.installProbeCallback()

    normalActivity.invokeDefaultOnBackPressed()

    assertThat(normalActivity.dispatcherBacks).isEqualTo(1)
  }

  private fun enablePredictiveBack() {
    ReactNativeFeatureFlags.override(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun enablePredictiveBackAndroid(): Boolean = true
        },
    )
  }
}
