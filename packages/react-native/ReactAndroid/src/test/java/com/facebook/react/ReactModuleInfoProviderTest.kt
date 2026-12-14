/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react

import com.facebook.react.animated.NativeAnimatedModule
import com.facebook.react.devsupport.LogBoxModule
import com.facebook.react.devsupport.interfaces.DevSupportManager
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlagsForTests
import com.facebook.react.module.annotations.ReactModule
import com.facebook.react.module.model.ReactModuleInfo
import com.facebook.react.module.model.ReactModuleInfoProvider
import com.facebook.react.modules.accessibilityinfo.AccessibilityInfoModule
import com.facebook.react.modules.appearance.AppearanceModule
import com.facebook.react.modules.appstate.AppStateModule
import com.facebook.react.modules.blob.BlobModule
import com.facebook.react.modules.blob.FileReaderModule
import com.facebook.react.modules.camera.ImageStoreManager
import com.facebook.react.modules.clipboard.ClipboardModule
import com.facebook.react.modules.core.DeviceEventManagerModule
import com.facebook.react.modules.core.ExceptionsManagerModule
import com.facebook.react.modules.core.HeadlessJsTaskSupportModule
import com.facebook.react.modules.debug.DevMenuModule
import com.facebook.react.modules.debug.DevSettingsModule
import com.facebook.react.modules.debug.SourceCodeModule
import com.facebook.react.modules.deviceinfo.DeviceInfoModule
import com.facebook.react.modules.devloading.DevLoadingModule
import com.facebook.react.modules.devtoolsruntimesettings.ReactDevToolsRuntimeSettingsModule
import com.facebook.react.modules.dialog.DialogModule
import com.facebook.react.modules.fresco.FrescoModule
import com.facebook.react.modules.i18nmanager.I18nManagerModule
import com.facebook.react.modules.image.ImageLoaderModule
import com.facebook.react.modules.intent.IntentModule
import com.facebook.react.modules.network.NetworkingModule
import com.facebook.react.modules.permissions.PermissionsModule
import com.facebook.react.modules.reactdevtoolssettings.ReactDevToolsSettingsManagerModule
import com.facebook.react.modules.share.ShareModule
import com.facebook.react.modules.sound.SoundManagerModule
import com.facebook.react.modules.statusbar.StatusBarModule
import com.facebook.react.modules.systeminfo.AndroidInfoModule
import com.facebook.react.modules.toast.ToastModule
import com.facebook.react.modules.vibration.VibrationModule
import com.facebook.react.modules.websocket.WebSocketModule
import com.facebook.react.runtime.CoreReactPackage
import com.facebook.react.shell.MainReactPackage
import org.assertj.core.api.Assertions.assertThat
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.mockito.kotlin.mock
import org.robolectric.RobolectricTestRunner

/**
 * The OSS packages list their module infos by hand instead of reading @ReactModule by reflection at
 * startup. This test reads the annotations and checks that the lists match them. It calls
 * `fallbackForMissingClass()` directly, because internal builds load a generated provider instead.
 */
@RunWith(RobolectricTestRunner::class)
class ReactModuleInfoProviderTest {

  @Before
  fun setUp() {
    ReactNativeFeatureFlagsForTests.setUp()
  }

  @Test
  fun mainReactPackage_moduleInfosMatchAnnotations() {
    val modules =
        listOf(
                AccessibilityInfoModule::class.java,
                AppearanceModule::class.java,
                AppStateModule::class.java,
                BlobModule::class.java,
                DevLoadingModule::class.java,
                FileReaderModule::class.java,
                ClipboardModule::class.java,
                DialogModule::class.java,
                FrescoModule::class.java,
                I18nManagerModule::class.java,
                ImageLoaderModule::class.java,
                ImageStoreManager::class.java,
                IntentModule::class.java,
                NativeAnimatedModule::class.java,
                NetworkingModule::class.java,
                PermissionsModule::class.java,
                ReactDevToolsSettingsManagerModule::class.java,
                ReactDevToolsRuntimeSettingsModule::class.java,
                ShareModule::class.java,
                StatusBarModule::class.java,
                SoundManagerModule::class.java,
                ToastModule::class.java,
                VibrationModule::class.java,
                WebSocketModule::class.java,
            )
            .filterNot {
              it == NativeAnimatedModule::class.java &&
                  ReactNativeFeatureFlags.cxxNativeAnimatedEnabled()
            }
    assertMatchesAnnotations(MainReactPackage().fallbackForMissingClass(), modules)
  }

  @Test
  fun coreReactPackage_moduleInfosMatchAnnotations() {
    assertMatchesAnnotations(
        CoreReactPackage(mock<DevSupportManager>(), mock()).fallbackForMissingClass(),
        listOf(
            AndroidInfoModule::class.java,
            DeviceInfoModule::class.java,
            DevMenuModule::class.java,
            DevSettingsModule::class.java,
            SourceCodeModule::class.java,
            LogBoxModule::class.java,
            DeviceEventManagerModule::class.java,
            ExceptionsManagerModule::class.java,
            HeadlessJsTaskSupportModule::class.java,
        ),
    )
  }

  private fun assertMatchesAnnotations(
      provider: ReactModuleInfoProvider,
      moduleClasses: List<Class<*>>,
  ) {
    val expected =
        moduleClasses.map { moduleClass ->
          val reactModule = checkNotNull(moduleClass.getAnnotation(ReactModule::class.java))
          ReactModuleInfo(
              reactModule.name,
              moduleClass.name,
              reactModule.canOverrideExistingModule,
              reactModule.needsEagerInit,
              reactModule.isCxxModule,
              ReactModuleInfo.classIsTurboModule(moduleClass),
          )
        }

    val actual = provider.getReactModuleInfos()

    assertThat(actual.keys).containsExactlyInAnyOrderElementsOf(expected.map { it.name })
    for (info in expected) {
      assertThat(actual[info.name]).usingRecursiveComparison().isEqualTo(info)
    }
  }
}
