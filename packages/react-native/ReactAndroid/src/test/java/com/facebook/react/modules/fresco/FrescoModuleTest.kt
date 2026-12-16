/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.modules.fresco

import android.content.Context
import com.facebook.drawee.backends.pipeline.DraweeConfig
import com.facebook.drawee.backends.pipeline.Fresco
import com.facebook.drawee.view.SimpleDraweeView
import com.facebook.imagepipeline.core.ImagePipeline
import com.facebook.imagepipeline.core.ImagePipelineConfig
import com.facebook.imagepipeline.core.ImagePipelineConfigInterface
import com.facebook.imagepipeline.core.ImagePipelineFactory
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.bridge.ReactTestHelper
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.soloader.nativeloader.NativeLoader
import com.facebook.testutils.shadows.ShadowSoLoader
import org.assertj.core.api.Assertions.assertThat
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.Mockito.mockStatic
import org.mockito.kotlin.any
import org.mockito.kotlin.anyOrNull
import org.mockito.kotlin.eq
import org.mockito.kotlin.mock
import org.mockito.kotlin.never
import org.mockito.kotlin.verify
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config
import org.robolectric.util.ReflectionHelpers

@Config(shadows = [ShadowSoLoader::class])
@RunWith(RobolectricTestRunner::class)
class FrescoModuleTest {

  private lateinit var reactContext: ReactApplicationContext

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
    resetFrescoModuleState()
    ImagePipelineFactory.shutDown()
    reactContext = ReactTestHelper.createTestReactApplicationContext()
  }

  @After
  fun tearDown() {
    ImagePipelineFactory.shutDown()
    resetFrescoModuleState()
    ReactNativeFeatureFlags.dangerouslyReset()
  }

  @Test
  fun testInitializeWithoutDraweeInitializesOnlyImagePipelineFactory() {
    val config = mock<ImagePipelineConfig>()

    mockStatic(Fresco::class.java).use { mockedFresco ->
      mockStatic(ImagePipelineFactory::class.java).use { mockedFactory ->
        var initialized = false
        mockedFactory
            .`when`<Boolean> { ImagePipelineFactory.hasImagePipeline() }
            .thenAnswer { initialized }
        mockedFactory
            .`when`<Unit> { ImagePipelineFactory.initialize(any<ImagePipelineConfigInterface>()) }
            .thenAnswer { initialized = true }

        val module =
            FrescoModule(
                reactContext,
                clearOnDestroy = true,
                imagePipelineConfig = config,
                initializeDrawee = false,
            )
        module.initialize()

        mockedFactory.verify {
          ImagePipelineFactory.initialize(eq<ImagePipelineConfigInterface>(config))
        }
        mockedFresco.verifyNoInteractions()
        assertThat(NativeLoader.isInitialized()).isTrue()
        assertThat(FrescoModule.hasBeenInitialized()).isTrue()
      }
    }
  }

  @Test
  fun testInitializeWithDefaultInitializesDraweeWhenPipelineUninitialized() {
    val config = mock<ImagePipelineConfig>()

    mockStatic(Fresco::class.java).use { mockedFresco ->
      mockStatic(ImagePipelineFactory::class.java).use { mockedFactory ->
        var initialized = false
        mockedFactory
            .`when`<Boolean> { ImagePipelineFactory.hasBeenInitialized() }
            .thenAnswer { initialized }
        mockedFactory
            .`when`<Boolean> { ImagePipelineFactory.hasImagePipeline() }
            .thenAnswer { initialized }
        mockedFresco
            .`when`<Unit> {
              Fresco.initialize(any<Context>(), anyOrNull(), anyOrNull<DraweeConfig>())
            }
            .thenAnswer { initialized = true }

        val module = FrescoModule(reactContext, clearOnDestroy = true, imagePipelineConfig = config)
        module.initialize()

        mockedFresco.verify {
          Fresco.initialize(any<Context>(), eq(config), anyOrNull<DraweeConfig>())
        }
        assertThat(FrescoModule.hasBeenInitialized()).isTrue()
      }
    }
  }

  @Test
  fun testInitializeWithDefaultSkipsWhenImagePipelineFactoryAlreadyInitialized() {
    val config = mock<ImagePipelineConfig>()

    mockStatic(Fresco::class.java).use { mockedFresco ->
      mockStatic(ImagePipelineFactory::class.java).use { mockedFactory ->
        mockedFactory.`when`<Boolean> { ImagePipelineFactory.hasBeenInitialized() }.thenReturn(true)
        mockedFactory.`when`<Boolean> { ImagePipelineFactory.hasImagePipeline() }.thenReturn(true)

        assertThat(FrescoModule.hasBeenInitialized()).isTrue()
        FrescoModule(reactContext, clearOnDestroy = true, imagePipelineConfig = config).initialize()

        mockedFresco.verify(
            { Fresco.initialize(any<Context>(), anyOrNull(), anyOrNull<DraweeConfig>()) },
            never(),
        )
        mockedFactory.verify(
            { ImagePipelineFactory.initialize(any<ImagePipelineConfigInterface>()) },
            never(),
        )
      }
    }
  }

  @Test
  fun testInitializeWithDefaultInitializesSimpleDraweeViewWhenFactoryAlreadyInitialized() {
    val config = ImagePipelineConfig.newBuilder(reactContext.applicationContext).build()
    ImagePipelineFactory.initialize(config)

    @Suppress("DEPRECATION")
    mockStatic(SimpleDraweeView::class.java).use { mockedSimpleDraweeView ->
      mockStatic(Fresco::class.java).use { mockedFresco ->
        mockedFresco.`when`<Boolean> { Fresco.hasBeenInitialized() }.thenReturn(false)

        FrescoModule(reactContext, clearOnDestroy = true, imagePipelineConfig = null).initialize()

        mockedFresco.verify(
            { Fresco.initialize(any<Context>(), anyOrNull(), anyOrNull<DraweeConfig>()) },
            never(),
        )
        mockedSimpleDraweeView.verify { SimpleDraweeView.initialize(any()) }
      }
    }
  }

  @Test
  fun testInitializeWithDefaultSkipsWhenOnlyDirectOverrideRegistered() {
    val config = mock<ImagePipelineConfig>()
    val pipeline = mock<ImagePipeline>()
    ImagePipelineFactory.initialize(pipeline)

    mockStatic(Fresco::class.java).use { mockedFresco ->
      FrescoModule(reactContext, clearOnDestroy = true, imagePipelineConfig = config).initialize()

      mockedFresco.verify(
          { Fresco.initialize(any<Context>(), anyOrNull(), anyOrNull<DraweeConfig>()) },
          never(),
      )
      assertThat(ImagePipelineFactory.getImagePipelineOrNull()).isSameAs(pipeline)
    }
  }

  @Test
  fun testSubsequentInitializeDoesNotReinitializeAfterPipelineOnlyInit() {
    val firstConfig = mock<ImagePipelineConfig>()
    val secondConfig = mock<ImagePipelineConfig>()

    mockStatic(Fresco::class.java).use { mockedFresco ->
      mockStatic(ImagePipelineFactory::class.java).use { mockedFactory ->
        var initialized = false
        mockedFactory
            .`when`<Boolean> { ImagePipelineFactory.hasBeenInitialized() }
            .thenAnswer { initialized }
        mockedFactory
            .`when`<Boolean> { ImagePipelineFactory.hasImagePipeline() }
            .thenAnswer { initialized }
        mockedFactory
            .`when`<Unit> { ImagePipelineFactory.initialize(any<ImagePipelineConfigInterface>()) }
            .thenAnswer { initialized = true }

        FrescoModule(
                reactContext,
                clearOnDestroy = true,
                imagePipelineConfig = firstConfig,
                initializeDrawee = false,
            )
            .initialize()
        FrescoModule(reactContext, clearOnDestroy = true, imagePipelineConfig = secondConfig)
            .initialize()

        mockedFactory.verify {
          ImagePipelineFactory.initialize(eq<ImagePipelineConfigInterface>(firstConfig))
        }
        mockedFactory.verify(
            { ImagePipelineFactory.initialize(eq<ImagePipelineConfigInterface>(secondConfig)) },
            never(),
        )
        mockedFresco.verify(
            { Fresco.initialize(any<Context>(), anyOrNull(), anyOrNull<DraweeConfig>()) },
            never(),
        )
      }
    }
  }

  @Test
  fun testHasBeenInitializedTracksImagePipelineFactoryShutdown() {
    val pipeline = mock<ImagePipeline>()
    assertThat(FrescoModule.hasBeenInitialized()).isFalse()

    ImagePipelineFactory.initialize(pipeline)
    assertThat(FrescoModule.hasBeenInitialized()).isTrue()

    ImagePipelineFactory.shutDown()
    assertThat(FrescoModule.hasBeenInitialized()).isFalse()
  }

  @Test
  fun testHasBeenInitializedExternallySkipsDraweeAndPipelineInit() {
    val pipeline = mock<ImagePipeline>()

    mockStatic(Fresco::class.java).use { mockedFresco ->
      mockStatic(ImagePipelineFactory::class.java).use { mockedFactory ->
        FrescoModule(
                reactContext,
                imagePipeline = pipeline,
                clearOnDestroy = false,
                hasBeenInitializedExternally = true,
            )
            .initialize()

        mockedFresco.verifyNoInteractions()
        mockedFactory.verifyNoInteractions()
        assertThat(FrescoModule.hasBeenInitialized()).isTrue()
      }
    }
  }

  @Test
  fun testInitializeWithoutDraweeSkipsWhenImagePipelineAlreadyRegistered() {
    val pipeline = mock<ImagePipeline>()
    ImagePipelineFactory.initialize(pipeline)

    mockStatic(Fresco::class.java).use { mockedFresco ->
      FrescoModule(
              reactContext,
              clearOnDestroy = false,
              imagePipelineConfig = null,
              initializeDrawee = false,
          )
          .initialize()

      mockedFresco.verifyNoInteractions()
      assertThat(ImagePipelineFactory.getImagePipelineOrNull()).isSameAs(pipeline)
      assertThat(FrescoModule.hasBeenInitialized()).isTrue()
    }
  }

  @Test
  fun testClearSensitiveDataAndOnHostDestroyUseDirectImagePipelineOverride() {
    val pipeline = mock<ImagePipeline>()
    ImagePipelineFactory.initialize(pipeline)

    val module =
        FrescoModule(
            reactContext,
            clearOnDestroy = true,
            imagePipelineConfig = null,
            initializeDrawee = false,
        )
    module.initialize()

    module.clearSensitiveData()
    verify(pipeline).clearCaches()

    module.onHostDestroy()
    verify(pipeline).clearMemoryCaches()
  }

  @Test
  fun testOnHostDestroyRespectsClearOnDestroyFalse() {
    val pipeline = mock<ImagePipeline>()
    ImagePipelineFactory.initialize(pipeline)

    val module =
        FrescoModule(
            reactContext,
            clearOnDestroy = false,
            imagePipelineConfig = null,
            initializeDrawee = false,
        )
    module.initialize()
    module.onHostDestroy()

    verify(pipeline, never()).clearMemoryCaches()
  }

  private fun resetFrescoModuleState() {
    ReflectionHelpers.setStaticField(
        FrescoModule::class.java,
        "hasBeenInitializedExternally",
        false,
    )
  }
}
