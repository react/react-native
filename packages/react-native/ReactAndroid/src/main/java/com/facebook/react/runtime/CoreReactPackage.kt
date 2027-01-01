/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.runtime

import com.facebook.fbreact.specs.NativeDevMenuSpec
import com.facebook.fbreact.specs.NativeDevSettingsSpec
import com.facebook.fbreact.specs.NativeDeviceEventManagerSpec
import com.facebook.fbreact.specs.NativeDeviceInfoSpec
import com.facebook.fbreact.specs.NativeExceptionsManagerSpec
import com.facebook.fbreact.specs.NativeHeadlessJsTaskSupportSpec
import com.facebook.fbreact.specs.NativeLogBoxSpec
import com.facebook.fbreact.specs.NativePlatformConstantsAndroidSpec
import com.facebook.fbreact.specs.NativeSourceCodeSpec
import com.facebook.react.BaseReactPackage
import com.facebook.react.bridge.NativeModule
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.common.ClassFinder
import com.facebook.react.common.annotations.VisibleForTesting
import com.facebook.react.devsupport.LogBoxModule
import com.facebook.react.devsupport.interfaces.DevSupportManager
import com.facebook.react.module.annotations.ReactModuleList
import com.facebook.react.module.model.ReactModuleInfo
import com.facebook.react.module.model.ReactModuleInfoProvider
import com.facebook.react.modules.core.DefaultHardwareBackBtnHandler
import com.facebook.react.modules.core.DeviceEventManagerModule
import com.facebook.react.modules.core.ExceptionsManagerModule
import com.facebook.react.modules.core.HeadlessJsTaskSupportModule
import com.facebook.react.modules.debug.DevMenuModule
import com.facebook.react.modules.debug.DevSettingsModule
import com.facebook.react.modules.debug.SourceCodeModule
import com.facebook.react.modules.deviceinfo.DeviceInfoModule
import com.facebook.react.modules.systeminfo.AndroidInfoModule

@ReactModuleList(
    nativeModules =
        [
            AndroidInfoModule::class,
            DeviceInfoModule::class,
            DevMenuModule::class,
            DevSettingsModule::class,
            SourceCodeModule::class,
            LogBoxModule::class,
            DeviceEventManagerModule::class,
            ExceptionsManagerModule::class,
            HeadlessJsTaskSupportModule::class,
        ],
)
internal class CoreReactPackage(
    private val devSupportManager: DevSupportManager,
    private val hardwareBackBtnHandler: DefaultHardwareBackBtnHandler,
) : BaseReactPackage() {

  override fun getModule(name: String, reactContext: ReactApplicationContext): NativeModule? =
      when (name) {
        AndroidInfoModule.NAME -> AndroidInfoModule(reactContext)
        DeviceInfoModule.NAME -> DeviceInfoModule(reactContext)
        SourceCodeModule.NAME -> SourceCodeModule(reactContext)
        DevMenuModule.NAME -> DevMenuModule(reactContext, devSupportManager)
        DevSettingsModule.NAME -> DevSettingsModule(reactContext, devSupportManager)
        DeviceEventManagerModule.NAME ->
            DeviceEventManagerModule(reactContext, hardwareBackBtnHandler)

        LogBoxModule.NAME -> LogBoxModule(reactContext, devSupportManager)
        ExceptionsManagerModule.NAME -> ExceptionsManagerModule(devSupportManager)
        HeadlessJsTaskSupportModule.NAME -> HeadlessJsTaskSupportModule(reactContext)
        else -> null
      }

  override fun getReactModuleInfoProvider(): ReactModuleInfoProvider {
    if (!ClassFinder.canLoadClassesFromAnnotationProcessors()) {
      return fallbackForMissingClass()
    }
    try {
      val reactModuleInfoProviderClass =
          ClassFinder.findClass("${CoreReactPackage::class.java.name}$\$ReactModuleInfoProvider")
      @Suppress("DEPRECATION")
      return reactModuleInfoProviderClass?.newInstance() as? ReactModuleInfoProvider
          ?: fallbackForMissingClass()
    } catch (e: Exception) {
      when (e) {
        is ClassNotFoundException -> return fallbackForMissingClass()
        is InstantiationException,
        is IllegalAccessException ->
            throw RuntimeException(
                "No ReactModuleInfoProvider for ${CoreReactPackage::class.java.name}$\$ReactModuleInfoProvider",
                e,
            )
        else -> throw e
      }
    }
  }

  @VisibleForTesting
  internal fun fallbackForMissingClass(): ReactModuleInfoProvider {
    // In the OSS case, the annotation processor does not run. The module infos are written by hand
    // so that startup does not load each module class and read its annotation by reflection.
    // ReactModuleInfoProviderTest checks them against the @ReactModule annotations.
    val reactModuleInfoMap =
        listOf(
                turboModuleInfo(
                    NativePlatformConstantsAndroidSpec.NAME,
                    "com.facebook.react.modules.systeminfo.AndroidInfoModule",
                ),
                turboModuleInfo(
                    NativeDeviceInfoSpec.NAME,
                    "com.facebook.react.modules.deviceinfo.DeviceInfoModule",
                ),
                turboModuleInfo(
                    NativeSourceCodeSpec.NAME,
                    "com.facebook.react.modules.debug.SourceCodeModule",
                ),
                turboModuleInfo(
                    NativeDevMenuSpec.NAME,
                    "com.facebook.react.modules.debug.DevMenuModule",
                ),
                turboModuleInfo(
                    NativeDevSettingsSpec.NAME,
                    "com.facebook.react.modules.debug.DevSettingsModule",
                ),
                turboModuleInfo(
                    NativeDeviceEventManagerSpec.NAME,
                    "com.facebook.react.modules.core.DeviceEventManagerModule",
                ),
                turboModuleInfo(
                    NativeLogBoxSpec.NAME,
                    "com.facebook.react.devsupport.LogBoxModule",
                ),
                turboModuleInfo(
                    NativeExceptionsManagerSpec.NAME,
                    "com.facebook.react.modules.core.ExceptionsManagerModule",
                ),
                turboModuleInfo(
                    NativeHeadlessJsTaskSupportSpec.NAME,
                    "com.facebook.react.modules.core.HeadlessJsTaskSupportModule",
                ),
            )
            .associateBy { it.name }
    return ReactModuleInfoProvider { reactModuleInfoMap }
  }

  private fun turboModuleInfo(name: String, className: String): ReactModuleInfo =
      ReactModuleInfo(
          name = name,
          className = className,
          canOverrideExistingModule = false,
          needsEagerInit = false,
          isCxxModule = false,
          isTurboModule = true,
      )
}
