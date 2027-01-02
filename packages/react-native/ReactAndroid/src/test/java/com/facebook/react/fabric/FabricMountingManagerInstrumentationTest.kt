/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.fabric

import android.graphics.Rect
import android.os.ParcelFileDescriptor
import android.os.Process
import android.os.SystemClock
import android.util.Log
import android.view.View
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import com.facebook.react.ReactRootView
import com.facebook.react.bridge.JSExceptionHandler
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.bridge.ReadableType
import com.facebook.react.bridge.WritableNativeArray
import com.facebook.react.bridge.WritableNativeMap
import com.facebook.react.fabric.events.EventBeatManager
import com.facebook.react.fabric.mounting.MountingManager
import com.facebook.react.fabric.mounting.MountingManager.MountItemExecutor
import com.facebook.react.fabric.mounting.mountitems.IntBufferBatchMountItem
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsCxxInterop
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsDefaults
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.BackgroundStyleApplicator
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.LengthPercentage
import com.facebook.react.uimanager.LengthPercentageType
import com.facebook.react.uimanager.PixelUtil
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.uimanager.ViewManager
import com.facebook.react.uimanager.ViewManagerRegistry
import com.facebook.react.uimanager.events.BatchEventDispatchedListener
import com.facebook.react.uimanager.style.BorderRadiusProp
import com.facebook.react.views.view.ReactViewGroup
import com.facebook.react.views.view.ReactViewManager
import com.facebook.soloader.SoLoader
import java.util.UUID
import org.assertj.core.api.Assertions.assertThat
import org.assertj.core.api.Assertions.within
import org.junit.After
import org.junit.Before
import org.junit.BeforeClass
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.Mockito.mock
import org.mockito.Mockito.`when`

/**
 * Instrumentation tests for [MountingManager] that run on a real Android device/emulator.
 *
 * These tests construct [IntBufferBatchMountItem] objects manually (the same format that C++
 * executeMount serializes mutations into) and execute them against a [MountingManager]. This
 * validates that the Java-side mount item dispatcher correctly handles the Create→Insert and
 * Preallocate→Delete→Create→Insert sequences.
 */
@RunWith(AndroidJUnit4::class)
class FabricMountingManagerInstrumentationTest {
  private lateinit var mountingManager: MountingManager
  private lateinit var themedReactContext: ThemedReactContext

  private val surfaceId = 1
  private var nativeFeatureFlagsHelper: FabricMountingManagerTestHelper? = null

  companion object {
    @BeforeClass
    @JvmStatic
    fun setupClass() {
      SoLoader.init(InstrumentationRegistry.getInstrumentation().targetContext, false)
    }
  }

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    val context = InstrumentationRegistry.getInstrumentation().targetContext
    val reactAppContext = mock(ReactApplicationContext::class.java)
    themedReactContext = ThemedReactContext(reactAppContext, context, null, surfaceId)
    mountingManager =
        MountingManager(
            ViewManagerRegistry(listOf<ViewManager<*, *>>(ReactViewManager())),
            MountItemExecutor {},
        )
  }

  @After
  fun tearDown() {
    try {
      while (cleanups.isNotEmpty()) {
        cleanups.removeLast()()
      }
    } finally {
      bindingDependencies.clear()
      nativeFeatureFlagsHelper?.resetFeatureFlags()
      ReactNativeFeatureFlags.dangerouslyReset()
      ReactNativeFeatureFlagsCxxInterop.dangerouslyReset()
    }
  }

  private fun startSurface() {
    val rootView = ReactRootView(themedReactContext)
    mountingManager.startSurface(surfaceId, themedReactContext, rootView)
  }

  private fun createAndInsertMountItem(
      reactTag: Int,
      parentTag: Int,
      index: Int,
      componentName: String = "RCTView",
  ): IntBufferBatchMountItem {
    val intBuffer =
        intArrayOf(
            IntBufferBatchMountItem.INSTRUCTION_CREATE,
            0,
            reactTag,
            1,
            IntBufferBatchMountItem.INSTRUCTION_INSERT,
            reactTag,
            parentTag,
            index,
        )
    val objBuffer = arrayOf<Any?>(JavaOnlyMap.of(), null, null)
    return IntBufferBatchMountItem(surfaceId, intBuffer, objBuffer, arrayOf(componentName), 1)
  }

  /** Basic test: CREATE + INSERT via IntBufferBatchMountItem produces a mounted view. */
  @Test
  fun executeMount_createAndInsert_producesView() {
    startSurface()

    val mountItem = createAndInsertMountItem(42, surfaceId, 0)
    mountItem.execute(mountingManager)

    val smm = mountingManager.getSurfaceManagerEnforced(surfaceId, "test")
    assertThat(smm.getViewExists(42)).isTrue()
    assertThat(smm.getView(42)).isNotNull()
  }

  @Test
  fun writableNativeMap_createdInCxx_preservesContentsAndRemainsWritable() {
    val map = createWritableNativeMapFromCxx(true)

    map.putInt("added", 7)
    map.putString("label", "writable")
    assertThat(map.getInt("value")).isEqualTo(42)
    assertThat(map.getMap("nested")?.getBoolean("enabled")).isTrue()
    assertThat(map.getInt("added")).isEqualTo(7)
    assertThat(map.getString("label")).isEqualTo("writable")
  }

  @Test
  fun writableNativeMap_createdInCxxWithoutContents_isEmptyAndWritable() {
    val map = createWritableNativeMapFromCxx(false)

    assertThat(map.toString()).isEqualTo("{}")
    map.putInt("value", 42)
    assertThat(map.getInt("value")).isEqualTo(42)
  }

  private fun createWritableNativeMapFromCxx(withContents: Boolean): WritableNativeMap {
    val token = UUID.randomUUID().toString()
    val startMarker = "WritableNativeMap start $token"
    val endMarker = "WritableNativeMap end $token"
    Log.i("WritableNativeMapTest", startMarker)
    val map = FabricMountingManagerTestHelper.createWritableNativeMapFromCxx(withContents)
    Log.i("WritableNativeMapTest", endMarker)

    val deadline = SystemClock.elapsedRealtime() + 2_000
    do {
      val descriptor =
          InstrumentationRegistry.getInstrumentation()
              .uiAutomation
              .executeShellCommand("logcat -d -b main --pid=${Process.myPid()}")
      val logs =
          ParcelFileDescriptor.AutoCloseInputStream(descriptor).bufferedReader().use {
            it.readText()
          }
      if (logs.contains(endMarker)) {
        assertThat(logs).contains(startMarker)
        assertThat(logs.substringAfter(startMarker).substringBefore(endMarker))
            .doesNotContain("Attempt to set C++ native pointer twice")
        return map
      }
    } while (SystemClock.elapsedRealtime() < deadline)
    throw AssertionError("WritableNativeMap log markers did not arrive")
  }

  @Test
  fun writableNativeMap_mutationAfterImportingValues_preservesCachedPointers() {
    val map = WritableNativeMap()
    map.putDouble("opacity", 1.0)

    assertThat(map.hasKey("opacity")).isTrue()
    assertThat(map.getType("opacity")).isEqualTo(ReadableType.Number)

    map.putDouble("opacity", 0.3)
    repeat(64) { map.putInt("newKey$it", it) }

    val entry = map.entryIterator.next()
    assertThat(entry.key).isEqualTo("opacity")
    assertThat(entry.value).isEqualTo(0.3)
  }

  /**
   * Simulates the scenario fixed by D98729251 via IntBufferBatchMountItem:
   * 1. Preallocate a view (simulates the C++ preallocation drain calling Java preallocateView)
   * 2. Delete it (simulates C++ destroyUnmountedShadowNode calling Java destroyUnmountedView)
   * 3. CREATE + INSERT via batch mount item (simulates C++ executeMount after the fix erases from
   *    allocatedViewRegistry_, so CREATE is included in the batch)
   */
  @Test
  fun executeMount_createAfterPreallocateAndDelete_succeeds() {
    startSurface()
    val smm = mountingManager.getSurfaceManagerEnforced(surfaceId, "test")

    smm.preallocateView("RCTView", 42, JavaOnlyMap.of(), null, true)
    assertThat(smm.getViewExists(42)).isTrue()

    smm.deleteView(42)
    assertThat(smm.getViewExists(42)).isFalse()

    val mountItem = createAndInsertMountItem(42, surfaceId, 0)
    mountItem.execute(mountingManager)

    assertThat(smm.getViewExists(42)).isTrue()
    assertThat(smm.getView(42)).isNotNull()
  }

  /**
   * Multiple tags go through preallocate → delete → recreate cycle. Simulates a concurrent render
   * being superseded.
   */
  @Test
  fun executeMount_multipleTagsRecycledAfterConcurrentRenderCancellation() {
    startSurface()
    val smm = mountingManager.getSurfaceManagerEnforced(surfaceId, "test")

    for (tag in intArrayOf(42, 43, 44)) {
      smm.preallocateView("RCTView", tag, JavaOnlyMap.of(), null, true)
    }

    for (tag in intArrayOf(42, 43, 44)) {
      smm.deleteView(tag)
      assertThat(smm.getViewExists(tag)).isFalse()
    }

    for ((index, tag) in intArrayOf(42, 43, 44).withIndex()) {
      val mountItem = createAndInsertMountItem(tag, surfaceId, index)
      mountItem.execute(mountingManager)
      assertThat(smm.getViewExists(tag)).isTrue()
      assertThat(smm.getView(tag)).isNotNull()
    }
  }

  /**
   * REMOVE + DELETE + CREATE + INSERT for the same tag in a single batch. Simulates full lifecycle
   * during tree reconciliation.
   */
  @Test
  fun executeMount_removeDeleteCreateInsert_sameTagInOneBatch() {
    startSurface()
    val smm = mountingManager.getSurfaceManagerEnforced(surfaceId, "test")

    val initialMount = createAndInsertMountItem(42, surfaceId, 0)
    initialMount.execute(mountingManager)
    assertThat(smm.getView(42)).isNotNull()

    val intBuffer =
        intArrayOf(
            IntBufferBatchMountItem.INSTRUCTION_REMOVE,
            42,
            surfaceId,
            0,
            IntBufferBatchMountItem.INSTRUCTION_DELETE,
            42,
            IntBufferBatchMountItem.INSTRUCTION_CREATE,
            0,
            42,
            1,
            IntBufferBatchMountItem.INSTRUCTION_INSERT,
            42,
            surfaceId,
            0,
        )
    val objBuffer = arrayOf<Any?>(JavaOnlyMap.of(), null, null)
    val batchMount = IntBufferBatchMountItem(surfaceId, intBuffer, objBuffer, arrayOf("RCTView"), 2)
    batchMount.execute(mountingManager)

    assertThat(smm.getViewExists(42)).isTrue()
    assertThat(smm.getView(42)).isNotNull()
  }

  // ---- Native code tests via FabricMountingManagerTestHelper ----

  private fun createFabricUIManager(
      viewManagers: List<ViewManager<*, *>> = listOf(ReactViewManager()),
  ): FabricUIManager {
    val context = InstrumentationRegistry.getInstrumentation().targetContext
    val reactAppContext = mock(ReactApplicationContext::class.java)
    `when`(reactAppContext.applicationContext).thenReturn(context)
    `when`(reactAppContext.exceptionHandler).thenReturn(JSExceptionHandler {})
    val viewManagerRegistry = ViewManagerRegistry(viewManagers)
    return FabricUIManager(reactAppContext, viewManagerRegistry, BatchEventDispatchedListener {})
  }

  private fun mountPaddedView(
      fixTextLayoutOnPixelDensityChange: Boolean,
  ): Pair<FabricMountingManagerTestHelper, ReactViewGroup> {
    val fabricUIManager = createFabricUIManager(listOf(PaddingViewManager()))
    val helper = FabricMountingManagerTestHelper.create(fabricUIManager)
    helper.overrideFeatureFlags(fixTextLayoutOnPixelDensityChange)
    nativeFeatureFlagsHelper = helper
    fabricUIManager.setBinding(FabricUIManagerBinding())
    fabricUIManager.startSurface(
        SurfaceHandlerBinding("TestSurface"),
        themedReactContext,
        ReactRootView(themedReactContext).apply { setRootViewTag(surfaceId) },
    )
    helper.startSurfaceWithConstraints(surfaceId, 300f, 300f, 2f)
    lateinit var view: ReactViewGroup
    InstrumentationRegistry.getInstrumentation().runOnMainSync {
      helper.mountViewWithPadding(surfaceId, 42, 10f)
      view = fabricUIManager.resolveView(42) as ReactViewGroup
    }
    return helper to view
  }

  private fun createTestHelper(): FabricMountingManagerTestHelper =
      FabricMountingManagerTestHelper.create(createFabricUIManager())

  /** Enables the pull model in the C++ feature flags that the helper's native code reads. */
  private fun enablePullModel() {
    ReactNativeFeatureFlagsCxxInterop.dangerouslyForceOverride(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun enableMountingCoordinatorPullModelAndroid(): Boolean = true
        },
    )
  }

  /**
   * Exercises the real C++ FabricMountingManager::onSurfaceStart and verifies the surfaceId tag is
   * registered in allocatedViewRegistry_.
   */
  @Test
  fun native_startSurface_registersSurfaceTag() {
    val helper = createTestHelper()
    helper.startSurface(surfaceId)
    assertThat(helper.isTagAllocated(surfaceId, surfaceId)).isTrue()
  }

  /**
   * Exercises the real C++ preallocation queue — verifies the tag is added to
   * allocatedViewRegistry_.
   */
  @Test
  fun native_preallocateView_addsToRegistry() {
    val helper = createTestHelper()
    helper.startSurface(surfaceId)
    helper.preallocateView(surfaceId, 42)
    assertThat(helper.isTagAllocated(surfaceId, 42)).isTrue()
  }

  /**
   * Verifies that stopSurface clears the allocatedViewRegistry_ for the surface, even if views were
   * preallocated.
   */
  @Test
  fun native_stopSurface_clearsRegistry() {
    val helper = createTestHelper()
    helper.startSurface(surfaceId)
    helper.preallocateView(surfaceId, 42)
    assertThat(helper.isTagAllocated(surfaceId, 42)).isTrue()

    helper.stopSurface(surfaceId)
    assertThat(helper.isTagAllocated(surfaceId, 42)).isFalse()
  }

  @Test
  fun native_destroyUnmountedView_removesFromAllocatedRegistry() {
    val helper = createTestHelper()
    helper.startSurface(surfaceId)
    helper.preallocateView(surfaceId, 42)
    assertThat(helper.isTagAllocated(surfaceId, 42)).isTrue()
    helper.destroyUnmountedView(surfaceId, 42)
    assertThat(helper.isTagAllocated(surfaceId, 42)).isFalse()
  }

  /**
   * Runs a batch through the real C++ encoder, the JNI call and the Kotlin decoder, and checks the
   * props that reach the mounted views. The C++ and Kotlin command tables must stay in sync.
   */
  @Test
  fun native_synchronouslyUpdateAnimatedProps_appliesEncodedBatchToViews() {
    val fabricUIManager = createFabricUIManager()
    val helper = FabricMountingManagerTestHelper.create(fabricUIManager)
    val uiMountingManager =
        FabricUIManager::class
            .java
            .getDeclaredField("mMountingManager")
            .apply { isAccessible = true }
            .get(fabricUIManager) as MountingManager
    uiMountingManager.startSurface(surfaceId, themedReactContext, ReactRootView(themedReactContext))
    for ((index, tag) in intArrayOf(42, 43, 44).withIndex()) {
      createAndInsertMountItem(tag, surfaceId, index).execute(uiMountingManager)
    }

    val opacity = WritableNativeMap().apply { putDouble("opacity", 0.25) }
    val transform =
        WritableNativeMap().apply {
          putArray(
              "transform",
              WritableNativeArray().apply {
                pushMap(WritableNativeMap().apply { putDouble("translateX", 10.0) })
                pushMap(WritableNativeMap().apply { putString("rotate", "90deg") })
                pushMap(WritableNativeMap().apply { putDouble("scale", 2.0) })
              },
          )
        }
    val rawFallback =
        WritableNativeMap().apply {
          putDouble("opacity", 0.5)
          putString("testID", "animated-view")
        }
    InstrumentationRegistry.getInstrumentation().runOnMainSync {
      helper.synchronouslyUpdateAnimatedProps(
          intArrayOf(42, 43, 44),
          arrayOf(opacity, transform, rawFallback),
      )
    }

    val smm = uiMountingManager.getSurfaceManagerEnforced(surfaceId, "test")
    assertThat(smm.getView(42).alpha).isEqualTo(0.25f)
    val transformed = smm.getView(43)
    assertThat(transformed.translationX).isCloseTo(PixelUtil.toPixelFromDIP(10.0), within(0.01f))
    assertThat(transformed.rotation).isCloseTo(90f, within(0.01f))
    assertThat(transformed.scaleX).isCloseTo(2f, within(0.001f))
    assertThat(transformed.scaleY).isCloseTo(2f, within(0.001f))
    val fallbackView = smm.getView(44)
    assertThat(fallbackView.alpha).isEqualTo(0.5f)
    assertThat(fallbackView.tag).isEqualTo("animated-view")
  }

  /**
   * Exercises typed C++ `AnimatedProps::props`, mixed `rawProps` + overriding typed `props`, and
   * unsupported typed-prop fallback end-to-end across C++ encoding, JNI, and Kotlin decoding.
   */
  @Test
  fun native_synchronouslyUpdateAnimatedProps_appliesTypedAnimatedPropsToViews() {
    val fabricUIManager = createFabricUIManager()
    val helper = FabricMountingManagerTestHelper.create(fabricUIManager)
    val uiMountingManager =
        FabricUIManager::class
            .java
            .getDeclaredField("mMountingManager")
            .apply { isAccessible = true }
            .get(fabricUIManager) as MountingManager
    uiMountingManager.startSurface(surfaceId, themedReactContext, ReactRootView(themedReactContext))
    for ((index, tag) in intArrayOf(52, 53, 54).withIndex()) {
      createAndInsertMountItem(tag, surfaceId, index).execute(uiMountingManager)
    }

    InstrumentationRegistry.getInstrumentation().runOnMainSync {
      helper.synchronouslyUpdateTypedAnimatedProps(52, 53, 54)
    }

    val smm = uiMountingManager.getSurfaceManagerEnforced(surfaceId, "test")
    val typedView = smm.getView(52)
    assertThat(typedView.alpha).isEqualTo(0.25f)
    assertThat(BackgroundStyleApplicator.getBackgroundColor(typedView))
        .isEqualTo(0xff112233.toInt())
    val borderRadius =
        BackgroundStyleApplicator.getBorderRadius(typedView, BorderRadiusProp.BORDER_RADIUS)
    assertThat(borderRadius).isEqualTo(LengthPercentage(12f, LengthPercentageType.POINT))
    assertThat(typedView.translationX).isCloseTo(PixelUtil.toPixelFromDIP(10.0), within(0.01f))
    assertThat(typedView.translationY).isCloseTo(PixelUtil.toPixelFromDIP(-5.0), within(0.01f))
    assertThat(typedView.rotation).isCloseTo(90f, within(0.01f))
    assertThat(typedView.scaleX).isCloseTo(2f, within(0.001f))
    assertThat(typedView.scaleY).isCloseTo(2f, within(0.001f))

    val mixedView = smm.getView(53)
    assertThat(mixedView.alpha).isEqualTo(0.75f)
    assertThat(mixedView.elevation).isCloseTo(PixelUtil.toPixelFromDIP(6.0), within(0.01f))

    val fallbackView = smm.getView(54)
    assertThat(fallbackView.alpha).isEqualTo(0.5f)
    assertThat(fallbackView.tag).isEqualTo("typed-fallback")
  }

  /**
   * In the pull model, a view whose family is destroyed before the queue drains must not be
   * preallocated: no family callback is left to destroy it.
   */
  @Test
  fun native_drainPreallocationQueue_pullModel_skipsViewWhoseFamilyWasDestroyed() {
    enablePullModel()
    val helper = createTestHelper()
    helper.startSurface(surfaceId)
    helper.queuePreallocation(surfaceId, 42)
    helper.dropFamily(42)

    helper.drainPreallocationQueue()

    assertThat(helper.isTagAllocated(surfaceId, 42)).isFalse()
  }

  /**
   * A commit can create and delete a view before the queue drains, when the view is flattened again
   * by the next commit. The drain must not register the tag again: its next Create would be skipped
   * and the view would never exist.
   */
  @Test
  fun native_drainPreallocationQueue_skipsViewThatACommitCreatedAndDeleted() {
    val helper = createTestHelper()
    helper.startSurface(surfaceId)
    helper.queuePreallocation(surfaceId, 42)
    helper.commitQueuedView(42)
    helper.executeCreateMutation(surfaceId, 42)
    helper.executeDeleteMutation(surfaceId, 42)

    helper.drainPreallocationQueue()

    assertThat(helper.isTagAllocated(surfaceId, 42)).isFalse()
  }

  /** A view that no commit has taken yet is still preallocated. */
  @Test
  fun native_drainPreallocationQueue_preallocatesViewNotYetCommitted() {
    val helper = createTestHelper()
    helper.startSurface(surfaceId)
    helper.queuePreallocation(surfaceId, 42)

    helper.drainPreallocationQueue()

    assertThat(helper.isTagAllocated(surfaceId, 42)).isTrue()
  }

  /**
   * The differ never mounts a view with `display: 'contents'`, so no Delete would ever destroy a
   * preallocated one.
   */
  @Test
  fun native_drainPreallocationQueue_skipsDisplayContentsView() {
    val helper = createTestHelper()
    helper.startSurface(surfaceId)
    helper.queueDisplayContentsPreallocation(surfaceId, 42)

    helper.drainPreallocationQueue()

    assertThat(helper.isTagAllocated(surfaceId, 42)).isFalse()
  }

  /** Without the pull model, a committed family does not destroy its view. */
  @Test
  fun native_destroyCommittedView_keepsPreallocatedView() {
    val helper = createTestHelper()
    helper.startSurface(surfaceId)
    helper.preallocateView(surfaceId, 42)

    helper.destroyCommittedView(surfaceId, 42)

    assertThat(helper.isTagAllocated(surfaceId, 42)).isTrue()
  }

  /**
   * A pull can skip the commits that created and deleted the view of a committed family. Its
   * preallocated view is destroyed with the family.
   */
  @Test
  fun native_destroyCommittedView_pullModel_destroysPreallocatedView() {
    enablePullModel()
    val helper = createTestHelper()
    helper.startSurface(surfaceId)
    helper.preallocateView(surfaceId, 42)

    helper.destroyCommittedView(surfaceId, 42)

    assertThat(helper.isTagAllocated(surfaceId, 42)).isFalse()
  }

  /**
   * In the pull model, a family can be destroyed before the pending Delete of its mounted view
   * executes. A view that a mount created stays registered until that Delete.
   */
  @Test
  fun native_destroyCommittedView_pullModel_keepsViewCreatedByMount() {
    enablePullModel()
    val helper = createTestHelper()
    helper.startSurface(surfaceId)
    helper.preallocateView(surfaceId, 42)
    helper.executeCreateMutation(surfaceId, 42)

    helper.destroyCommittedView(surfaceId, 42)

    assertThat(helper.isTagAllocated(surfaceId, 42)).isTrue()
  }

  @Test
  fun native_updateSurfaceConstraints_resendsPaddingAndOverflowInsetInPixels() {
    val (helper, view) = mountPaddedView(fixTextLayoutOnPixelDensityChange = true)
    assertThat(view.paddingTop).isEqualTo(20)
    assertThat(view.overflowInset).isEqualTo(Rect(-20, -20, -20, -20))

    InstrumentationRegistry.getInstrumentation().runOnMainSync {
      helper.updateSurfaceConstraints(surfaceId, 300f, 300f, 1f)
    }

    assertThat(intArrayOf(view.paddingLeft, view.paddingTop, view.paddingRight, view.paddingBottom))
        .containsExactly(10, 10, 10, 10)
    assertThat(view.overflowInset).isEqualTo(Rect(-10, -10, -10, -10))
  }

  @Test
  fun native_updateSurfaceConstraints_withoutFlag_keepsPaddingAndOverflowInsetInPixels() {
    val (helper, view) = mountPaddedView(fixTextLayoutOnPixelDensityChange = false)

    InstrumentationRegistry.getInstrumentation().runOnMainSync {
      helper.updateSurfaceConstraints(surfaceId, 300f, 300f, 1f)
    }

    assertThat(view.paddingTop).isEqualTo(20)
    assertThat(view.overflowInset).isEqualTo(Rect(-20, -20, -20, -20))
  }

  private class PaddingViewManager : ReactViewManager() {
    override fun setPadding(view: ReactViewGroup, left: Int, top: Int, right: Int, bottom: Int) {
      view.setPadding(left, top, right, bottom)
    }
  }

  // ---- Surface lifecycle through a real FabricUIManagerBinding ----

  /**
   * The pull model is tested with Props 2.0 (accumulated, exclusive and reconciled props, and props
   * diffed on insert); the push model with all of these flags off.
   */
  private fun overrideCxxFlags(pullModel: Boolean) {
    ReactNativeFeatureFlagsCxxInterop.dangerouslyForceOverride(
        object : ReactNativeFeatureFlagsDefaults() {
          override fun enableMountingCoordinatorPullModelAndroid(): Boolean = pullModel

          override fun enableAccumulatedUpdatesInRawPropsAndroid(): Boolean = pullModel

          override fun enableExclusivePropsUpdateAndroid(): Boolean = pullModel

          override fun enablePropsUpdateReconciliationAndroid(): Boolean = pullModel

          override fun enablePreallocatedPropsDiffOnInsertAndroid(): Boolean = pullModel
        },
    )
  }

  /**
   * Run in reverse order after each test: stop the surfaces a test leaves running, then unregister
   * the bindings.
   */
  private val cleanups = ArrayDeque<() -> Unit>()

  /**
   * Kept alive until the bindings are unregistered, as a React instance keeps them: the native
   * binding's event beat uses the event beat manager, and the helper owns the view component
   * descriptor of the committed views.
   */
  private val bindingDependencies = mutableListOf<Any>()

  private fun registerBinding(fabricUIManager: FabricUIManager): FabricMountingManagerTestHelper {
    val binding = FabricUIManagerBinding()
    val helper = FabricMountingManagerTestHelper.create(fabricUIManager)
    cleanups.addLast { runOnUiThread { binding.unregister() } }
    val componentFactory = ComponentFactory()
    val eventBeatManager = EventBeatManager()
    bindingDependencies.addAll(listOf(helper, eventBeatManager))
    helper.registerViewComponent(componentFactory)
    DisplayMetricsHolder.initDisplayMetricsIfNotInitialized(themedReactContext)
    binding.register(
        helper.createRuntimeExecutor(),
        helper.createRuntimeScheduler(),
        fabricUIManager,
        eventBeatManager,
        componentFactory,
    )
    return helper
  }

  private fun runOnUiThread(block: () -> Unit) {
    InstrumentationRegistry.getInstrumentation().runOnMainSync(block)
  }

  private val rootMeasureSpec = View.MeasureSpec.makeMeasureSpec(100, View.MeasureSpec.EXACTLY)

  private fun startSurfaceWithHandler(fabricUIManager: FabricUIManager): SurfaceHandlerBinding {
    val surfaceHandler = SurfaceHandlerBinding("TestModule")
    surfaceHandler.setLayoutConstraints(
        rootMeasureSpec,
        rootMeasureSpec,
        0,
        0,
        false,
        false,
        1f,
        1f,
    )
    fabricUIManager.startSurface(
        surfaceHandler,
        themedReactContext,
        ReactRootView(themedReactContext),
    )
    return surfaceHandler
  }

  /** Starts a surface through the bridgeless path and returns its id and a function stopping it. */
  private fun startBridgelessSurface(fabricUIManager: FabricUIManager): Pair<Int, () -> Unit> {
    val surfaceHandler = startSurfaceWithHandler(fabricUIManager)
    return surfaceHandler.surfaceId to { fabricUIManager.stopSurface(surfaceHandler) }
  }

  /** Starts a surface through the legacy path and returns its id and a function stopping it. */
  private fun startLegacySurface(fabricUIManager: FabricUIManager): Pair<Int, () -> Unit> {
    val surfaceId =
        fabricUIManager.startSurface(
            ReactRootView(themedReactContext),
            "TestModule",
            null,
            rootMeasureSpec,
            rootMeasureSpec,
        )
    return surfaceId to { fabricUIManager.stopSurface(surfaceId) }
  }

  @Test
  fun native_fabricUIManagerContext_aliasUsesOwnedGlobalHandle() {
    val fabricUIManager = createFabricUIManager()
    registerBinding(fabricUIManager)

    assertThat(FabricMountingManagerTestHelper.fabricUIManagerAliasUsesOwnedHandle(fabricUIManager))
        .isTrue()
    assertThat(
            FabricMountingManagerTestHelper.readFabricUIManagerFromContext(
                fabricUIManager,
                useGlobalRef = false,
                uninstall = false,
            ),
        )
        .isSameAs(fabricUIManager)
  }

  @Test
  fun native_fabricUIManagerContext_legacyCopiesLeaveAliasValid() {
    val fabricUIManager = createFabricUIManager()
    registerBinding(fabricUIManager)

    repeat(64) {
      assertThat(
              FabricMountingManagerTestHelper.readFabricUIManagerFromContext(
                  fabricUIManager,
                  useGlobalRef = true,
                  uninstall = false,
              ),
          )
          .isSameAs(fabricUIManager)
      assertThat(
              FabricMountingManagerTestHelper.fabricUIManagerAliasUsesOwnedHandle(fabricUIManager),
          )
          .isTrue()
      assertThat(
              FabricMountingManagerTestHelper.readFabricUIManagerFromContext(
                  fabricUIManager,
                  useGlobalRef = false,
                  uninstall = false,
              ),
          )
          .isSameAs(fabricUIManager)
    }
  }

  @Test
  fun native_fabricUIManagerContext_readsSurviveUninstall() {
    for (useGlobalRef in listOf(false, true)) {
      repeat(8) {
        val fabricUIManager = createFabricUIManager()
        registerBinding(fabricUIManager)

        assertThat(
                FabricMountingManagerTestHelper.readFabricUIManagerFromContext(
                    fabricUIManager,
                    useGlobalRef = useGlobalRef,
                    uninstall = true,
                ),
            )
            .isSameAs(fabricUIManager)
      }
    }
  }

  @Test
  fun native_stopSurfaceWithSurfaceHandler_pullModel_pullsDeletes() {
    assertStoppingSurfacePullsDeletes(pullModel = true, ::startBridgelessSurface)
  }

  @Test
  fun native_stopSurfaceWithSurfaceHandler_pushModel_pullsDeletes() {
    assertStoppingSurfacePullsDeletes(pullModel = false, ::startBridgelessSurface)
  }

  /** The legacy stop also runs on the UI thread, where its stop commit pulls inline. */
  @Test
  fun native_stopSurface_pullModel_pullsDeletes() {
    assertStoppingSurfacePullsDeletes(pullModel = true, ::startLegacySurface)
  }

  /**
   * The transaction that stops a surface deletes its views. Mounting override delegates, such as
   * LayoutAnimations and C++ Animated, must see it pulled.
   */
  private fun assertStoppingSurfacePullsDeletes(
      pullModel: Boolean,
      startSurface: (FabricUIManager) -> Pair<Int, () -> Unit>,
  ) {
    overrideCxxFlags(pullModel)
    val fabricUIManager = createFabricUIManager()
    val helper = registerBinding(fabricUIManager)
    lateinit var stopSurface: () -> Unit
    var running = true
    var mounted = false
    runOnUiThread {
      val (surfaceId, stop) = startSurface(fabricUIManager)
      stopSurface = stop
      cleanups.addLast { if (running) runOnUiThread(stop) }
      helper.recordPulledDeletes(surfaceId)
      helper.commitViews(surfaceId, intArrayOf(42, 43))
      mounted = fabricUIManager.resolveView(42) != null
    }
    assertThat(mounted).isTrue()

    runOnUiThread {
      running = false
      stopSurface()
    }

    assertThat(helper.pulledDeleteTags()).containsExactlyInAnyOrder(42, 43)
  }
}
