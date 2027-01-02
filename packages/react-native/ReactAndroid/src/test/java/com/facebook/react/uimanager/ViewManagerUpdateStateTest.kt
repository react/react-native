/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:Suppress("DEPRECATION")

package com.facebook.react.uimanager

import android.view.View
import com.facebook.react.ReactRootView
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReactTestHelper
import com.facebook.react.fabric.mounting.MountingManager
import com.facebook.react.fabric.mounting.MountingManager.MountItemExecutor
import com.facebook.react.fabric.mounting.SurfaceMountingManager
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.touch.JSResponderHandler
import com.facebook.react.views.modal.ReactModalHostManager
import com.facebook.react.views.modal.ReactModalHostView
import com.facebook.react.views.safeareaview.ReactSafeAreaViewManager
import com.facebook.react.views.scroll.ReactHorizontalScrollViewManager
import com.facebook.react.views.scroll.ReactNestedScrollViewManager
import com.facebook.react.views.scroll.ReactScrollView
import com.facebook.react.views.scroll.ReactScrollViewManager
import com.facebook.react.views.text.PreparedLayoutTextView
import com.facebook.react.views.text.PreparedLayoutTextViewManager
import com.facebook.testutils.shadows.ShadowSoLoader
import org.assertj.core.api.Assertions.assertThat
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.kotlin.doReturn
import org.mockito.kotlin.mock
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

@RunWith(RobolectricTestRunner::class)
@Config(shadows = [ShadowSoLoader::class])
class ViewManagerUpdateStateTest {
  private lateinit var themedReactContext: ThemedReactContext
  private val surfaceId = 1
  private val reactTag = 42

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    val reactContext = ReactTestHelper.createTestReactApplicationContext()
    themedReactContext = ThemedReactContext(reactContext, reactContext, null, -1)
  }

  @Test
  fun createView_callsStateOnlyOverride() {
    val manager = StateOnlyViewManager()
    val stateWrapper = mock<StateWrapper>()

    manager.createView(
        reactTag,
        themedReactContext,
        ReactStylesDiffMap(JavaOnlyMap.of()),
        stateWrapper,
        JSResponderHandler(),
    )

    assertThat(manager.receivedStates).containsExactly(stateWrapper)
    assertThat(manager.extraData).containsExactly(stateWrapper)
  }

  @Test
  fun createView_withoutState_doesNotCallStateOnlyOverride() {
    val manager = StateOnlyViewManager()

    manager.createView(reactTag, themedReactContext, null, null, JSResponderHandler())

    assertThat(manager.receivedStates).isEmpty()
  }

  @Test
  fun surfaceUpdateState_callsStateOnlyOverride() {
    val manager = StateOnlyViewManager()
    val smm = startSurface(manager)
    val initialState = mock<StateWrapper>()
    val nextState = mock<StateWrapper>()

    smm.createView(manager.name, reactTag, JavaOnlyMap.of(), initialState, null, true)
    smm.updateState(reactTag, nextState)

    assertThat(manager.receivedStates).containsExactly(initialState, nextState)
    assertThat(manager.extraData).containsExactly(initialState, nextState)
  }

  @Test
  fun createView_passesPropsAndStateToLegacyOverride() {
    val manager = LegacyStateViewManager()
    val props = ReactStylesDiffMap(JavaOnlyMap.of("testID", "a"))
    val stateWrapper = mock<StateWrapper>()

    manager.createView(reactTag, themedReactContext, props, stateWrapper, JSResponderHandler())

    assertThat(manager.receivedProps).containsExactly(props)
    assertThat(manager.receivedStates).containsExactly(stateWrapper)
    assertThat(manager.extraData).containsExactly(stateWrapper)
  }

  @Test
  fun surfaceUpdateState_passesCurrentPropsAndStateToLegacyOverride() {
    val manager = LegacyStateViewManager()
    val smm = startSurface(manager)
    val initialState = mock<StateWrapper>()
    val nextState = mock<StateWrapper>()

    smm.createView(manager.name, reactTag, JavaOnlyMap.of(), initialState, null, true)
    smm.updateProps(reactTag, JavaOnlyMap.of("testID", "b"))
    smm.updateState(reactTag, nextState)

    assertThat(manager.receivedProps.last().getString("testID")).isEqualTo("b")
    assertThat(manager.receivedStates).containsExactly(initialState, nextState)
    assertThat(manager.extraData).containsExactly(initialState, nextState)
  }

  @Test
  fun legacyOverload_withoutState_doesNotCallStateOnlyOverride() {
    val manager = StateOnlyViewManager()
    val view = manager.createViewInstance(themedReactContext)

    assertThat(manager.updateState(view, null, null)).isNull()
    assertThat(manager.receivedStates).isEmpty()
  }

  @Test
  fun scrollViewManagers_storeStateWrapper() {
    val stateWrapper = mock<StateWrapper>()

    val scrollView = ReactScrollViewManager().createView(stateWrapper)
    val horizontalScrollView = ReactHorizontalScrollViewManager().createView(stateWrapper)
    val nestedScrollView = ReactNestedScrollViewManager().createView(stateWrapper)

    assertThat(scrollView.stateWrapper).isSameAs(stateWrapper)
    assertThat(horizontalScrollView.stateWrapper).isSameAs(stateWrapper)
    assertThat(nestedScrollView.stateWrapper).isSameAs(stateWrapper)
  }

  @Test
  fun scrollViewManagerSubclass_legacyOverrideCallingSuper_storesStateWrapper() {
    val manager = LegacyScrollViewManager()
    val props = ReactStylesDiffMap(JavaOnlyMap.of())
    val stateWrapper = mock<StateWrapper>()

    val view =
        manager.createView(reactTag, themedReactContext, props, stateWrapper, JSResponderHandler())

    assertThat(manager.receivedProps).containsExactly(props)
    assertThat(view.stateWrapper).isSameAs(stateWrapper)
  }

  @Test
  fun scrollViewManagerSubclass_stateOnlyOverrideCallingSuper_storesStateWrapper() {
    val manager = StateOnlyScrollViewManager()
    val stateWrapper = mock<StateWrapper>()

    val view = manager.createView(stateWrapper)

    assertThat(manager.receivedStates).containsExactly(stateWrapper)
    assertThat(view.stateWrapper).isSameAs(stateWrapper)
  }

  @Test
  fun safeAreaViewManager_storesStateWrapper() {
    val stateWrapper = mock<StateWrapper>()

    val view = ReactSafeAreaViewManager().createView(stateWrapper)

    assertThat(view.stateWrapper).isSameAs(stateWrapper)
  }

  @Test
  fun modalHostManager_storesStateWrapper() {
    val stateWrapper = mock<StateWrapper>()
    val view = ReactModalHostView(themedReactContext)

    ReactModalHostManager().updateState(view, null, stateWrapper)

    assertThat(view.stateWrapper).isSameAs(stateWrapper)
  }

  @Test
  fun preparedLayoutTextViewManager_returnsStateDataReference() {
    val stateData = Any()
    val stateWrapper = mock<ReferenceStateWrapper> { on { stateDataReference } doReturn stateData }
    val manager = PreparedLayoutTextViewManager()
    val view = PreparedLayoutTextView(themedReactContext)

    assertThat(manager.updateState(view, null, stateWrapper)).isSameAs(stateData)
  }

  private fun <T : View> ViewManager<T, *>.createView(stateWrapper: StateWrapper): T =
      createView(
          reactTag,
          themedReactContext,
          ReactStylesDiffMap(JavaOnlyMap.of()),
          stateWrapper,
          JSResponderHandler(),
      )

  private fun startSurface(manager: ViewManager<*, *>): SurfaceMountingManager {
    val mountingManager =
        MountingManager(ViewManagerRegistry(listOf(manager)), MountItemExecutor {})
    mountingManager.startSurface(surfaceId, themedReactContext, ReactRootView(themedReactContext))
    return mountingManager.getSurfaceManagerEnforced(surfaceId, "test")
  }

  private class StateOnlyViewManager : SimpleViewManager<View>() {
    val receivedStates = mutableListOf<StateWrapper>()
    val extraData = mutableListOf<Any?>()

    override fun getName(): String = "StateOnlyView"

    public override fun createViewInstance(reactContext: ThemedReactContext): View =
        View(reactContext)

    override fun updateState(view: View, stateWrapper: StateWrapper): Any {
      receivedStates.add(stateWrapper)
      return stateWrapper
    }

    override fun updateExtraData(root: View, extraData: Any?) {
      this.extraData.add(extraData)
    }
  }

  private class LegacyStateViewManager : SimpleViewManager<View>() {
    val receivedProps = mutableListOf<ReactStylesDiffMap>()
    val receivedStates = mutableListOf<StateWrapper>()
    val extraData = mutableListOf<Any?>()

    override fun getName(): String = "LegacyStateView"

    public override fun createViewInstance(reactContext: ThemedReactContext): View =
        View(reactContext)

    @Suppress("OVERRIDE_DEPRECATION")
    override fun updateState(
        view: View,
        props: ReactStylesDiffMap,
        stateWrapper: StateWrapper,
    ): Any {
      receivedProps.add(props)
      receivedStates.add(stateWrapper)
      return stateWrapper
    }

    override fun updateExtraData(root: View, extraData: Any?) {
      this.extraData.add(extraData)
    }
  }

  private class LegacyScrollViewManager : ReactScrollViewManager() {
    val receivedProps = mutableListOf<ReactStylesDiffMap>()

    @Suppress("OVERRIDE_DEPRECATION")
    override fun updateState(
        view: ReactScrollView,
        props: ReactStylesDiffMap,
        stateWrapper: StateWrapper,
    ): Any? {
      receivedProps.add(props)
      return super.updateState(view, props, stateWrapper)
    }
  }

  private class StateOnlyScrollViewManager : ReactScrollViewManager() {
    val receivedStates = mutableListOf<StateWrapper>()

    override fun updateState(view: ReactScrollView, stateWrapper: StateWrapper): Any? {
      receivedStates.add(stateWrapper)
      return super.updateState(view, stateWrapper)
    }
  }
}
