/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.image

import com.facebook.drawee.backends.pipeline.Fresco
import com.facebook.drawee.backends.pipeline.PipelineDraweeControllerBuilder
import com.facebook.imagepipeline.core.ImagePipeline
import com.facebook.imagepipeline.core.ImagePipelineConfig
import com.facebook.imagepipeline.core.ImagePipelineFactory
import com.facebook.react.bridge.ReactTestHelper
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.testutils.shadows.ShadowSoLoader
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.Mockito.mockStatic
import org.mockito.Mockito.times
import org.mockito.kotlin.mock
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.annotation.Config

@Config(shadows = [ShadowSoLoader::class])
@RunWith(RobolectricTestRunner::class)
class ReactImageManagerTest {

  private lateinit var themedContext: ThemedReactContext

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    ImagePipelineFactory.shutDown()
    val reactContext = ReactTestHelper.createTestReactApplicationContext()
    themedContext = ThemedReactContext(reactContext, RuntimeEnvironment.getApplication(), null, -1)
  }

  @After
  fun tearDown() {
    ImagePipelineFactory.shutDown()
    ReactNativeFeatureFlags.dangerouslyReset()
  }

  @Test
  fun testCreateViewInstanceUsesFallbackSupplierWhenOnlyImagePipelineFactoryInitialized() {
    val config = ImagePipelineConfig.newBuilder(RuntimeEnvironment.getApplication()).build()
    ImagePipelineFactory.initialize(config)

    mockStatic(Fresco::class.java).use { mockedFresco ->
      mockedFresco.`when`<Boolean> { Fresco.hasBeenInitialized() }.thenReturn(false)

      val manager = ReactImageManager()
      val view1 = manager.createViewInstance(themedContext)
      val view2 = manager.createViewInstance(themedContext)

      assertThat(view1).isNotNull()
      assertThat(view2).isNotNull()
      mockedFresco.verify({ Fresco.hasBeenInitialized() }, times(2))
      mockedFresco.verifyNoMoreInteractions()
    }
  }

  @Test
  fun testCreateViewInstanceRefreshesFallbackSupplierAfterFactoryRestart() {
    val app = RuntimeEnvironment.getApplication()
    ImagePipelineFactory.initialize(ImagePipelineConfig.newBuilder(app).build())

    mockStatic(Fresco::class.java).use { mockedFresco ->
      mockedFresco.`when`<Boolean> { Fresco.hasBeenInitialized() }.thenReturn(false)

      val manager = ReactImageManager()
      assertThat(manager.createViewInstance(themedContext)).isNotNull()

      ImagePipelineFactory.shutDown()
      ImagePipelineFactory.initialize(ImagePipelineConfig.newBuilder(app).build())

      assertThat(manager.createViewInstance(themedContext)).isNotNull()
    }
  }

  @Test
  fun testCreateViewInstanceUsesFrescoWhenDraweeInitialized() {
    val mockBuilder = mock<PipelineDraweeControllerBuilder>()

    mockStatic(Fresco::class.java).use { mockedFresco ->
      mockedFresco.`when`<Boolean> { Fresco.hasBeenInitialized() }.thenReturn(true)
      mockedFresco
          .`when`<PipelineDraweeControllerBuilder> { Fresco.newDraweeControllerBuilder() }
          .thenReturn(mockBuilder)

      val manager = ReactImageManager()
      val view = manager.createViewInstance(themedContext)

      assertThat(view).isNotNull()
      mockedFresco.verify { Fresco.newDraweeControllerBuilder() }
    }
  }

  @Test
  fun testCreateViewInstanceSwallowsMissingDraweeWhenOnlyDirectPipelineOverrideRegistered() {
    val pipeline = mock<ImagePipeline>()
    ImagePipelineFactory.initialize(pipeline)

    mockStatic(Fresco::class.java).use { mockedFresco ->
      mockedFresco.`when`<Boolean> { Fresco.hasBeenInitialized() }.thenReturn(false)

      val manager = ReactImageManager()
      val view = manager.createViewInstance(themedContext)

      assertThat(view).isNotNull()
      view.maybeUpdateView()
    }
  }

  @Test
  fun testCreateViewInstanceSwallowsDraweeControllerBuilderException() {
    mockStatic(Fresco::class.java).use { mockedFresco ->
      mockedFresco.`when`<Boolean> { Fresco.hasBeenInitialized() }.thenReturn(true)
      mockedFresco
          .`when`<PipelineDraweeControllerBuilder> { Fresco.newDraweeControllerBuilder() }
          .thenThrow(NullPointerException("SimpleDraweeView was not initialized!"))

      val manager = ReactImageManager()
      val view = manager.createViewInstance(themedContext)

      assertThat(view).isNotNull()
      view.maybeUpdateView()
    }
  }
}
