/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.shell

import android.annotation.SuppressLint
import com.facebook.fbreact.specs.NativeAccessibilityInfoSpec
import com.facebook.fbreact.specs.NativeAnimatedModuleSpec
import com.facebook.fbreact.specs.NativeAppStateSpec
import com.facebook.fbreact.specs.NativeAppearanceSpec
import com.facebook.fbreact.specs.NativeBlobModuleSpec
import com.facebook.fbreact.specs.NativeClipboardSpec
import com.facebook.fbreact.specs.NativeDevLoadingViewSpec
import com.facebook.fbreact.specs.NativeDialogManagerAndroidSpec
import com.facebook.fbreact.specs.NativeFileReaderModuleSpec
import com.facebook.fbreact.specs.NativeI18nManagerSpec
import com.facebook.fbreact.specs.NativeImageLoaderAndroidSpec
import com.facebook.fbreact.specs.NativeImageStoreAndroidSpec
import com.facebook.fbreact.specs.NativeIntentAndroidSpec
import com.facebook.fbreact.specs.NativeNetworkingAndroidSpec
import com.facebook.fbreact.specs.NativePermissionsAndroidSpec
import com.facebook.fbreact.specs.NativeReactDevToolsRuntimeSettingsModuleSpec
import com.facebook.fbreact.specs.NativeReactDevToolsSettingsManagerSpec
import com.facebook.fbreact.specs.NativeShareModuleSpec
import com.facebook.fbreact.specs.NativeSoundManagerSpec
import com.facebook.fbreact.specs.NativeStatusBarManagerAndroidSpec
import com.facebook.fbreact.specs.NativeToastAndroidSpec
import com.facebook.fbreact.specs.NativeVibrationSpec
import com.facebook.react.BaseReactPackage
import com.facebook.react.ViewManagerOnDemandReactPackage
import com.facebook.react.animated.NativeAnimatedModule
import com.facebook.react.bridge.ModuleSpec
import com.facebook.react.bridge.NativeModule
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.common.ClassFinder
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.common.annotations.VisibleForTesting
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.module.annotations.ReactModuleList
import com.facebook.react.module.model.ReactModuleInfo
import com.facebook.react.module.model.ReactModuleInfoProvider
import com.facebook.react.modules.accessibilityinfo.AccessibilityInfoModule
import com.facebook.react.modules.appearance.AppearanceModule
import com.facebook.react.modules.appstate.AppStateModule
import com.facebook.react.modules.blob.BlobModule
import com.facebook.react.modules.blob.FileReaderModule
import com.facebook.react.modules.camera.ImageStoreManager
import com.facebook.react.modules.clipboard.ClipboardModule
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
import com.facebook.react.modules.toast.ToastModule
import com.facebook.react.modules.vibration.VibrationModule
import com.facebook.react.modules.websocket.WebSocketModule
import com.facebook.react.uimanager.ViewManager
import com.facebook.react.views.drawer.ReactDrawerLayoutManager
import com.facebook.react.views.image.ReactImageManager
import com.facebook.react.views.modal.ReactModalHostManager
import com.facebook.react.views.progressbar.ReactProgressBarViewManager
import com.facebook.react.views.safeareaview.ReactSafeAreaViewManager
import com.facebook.react.views.scroll.ReactHorizontalScrollContainerViewManager
import com.facebook.react.views.scroll.ReactHorizontalScrollViewManager
import com.facebook.react.views.scroll.ReactNestedScrollViewManager
import com.facebook.react.views.scroll.ReactScrollViewManager
import com.facebook.react.views.swiperefresh.SwipeRefreshLayoutManager
import com.facebook.react.views.switchview.ReactSwitchManager
import com.facebook.react.views.text.PreparedLayoutTextViewManager
import com.facebook.react.views.text.ReactTextViewManager
import com.facebook.react.views.text.SelectableTextViewManager
import com.facebook.react.views.textinput.ReactTextInputManager
import com.facebook.react.views.unimplementedview.ReactUnimplementedViewManager
import com.facebook.react.views.view.ReactViewManager
import com.facebook.react.views.virtual.view.ReactVirtualViewManager

/**
 * Package defining basic modules and view managers.
 *
 * @param config configuration for the Main package.
 */
@ReactModuleList(
    nativeModules =
        [
            AccessibilityInfoModule::class,
            AppearanceModule::class,
            AppStateModule::class,
            BlobModule::class,
            DevLoadingModule::class,
            FileReaderModule::class,
            ClipboardModule::class,
            DialogModule::class,
            FrescoModule::class,
            I18nManagerModule::class,
            ImageLoaderModule::class,
            ImageStoreManager::class,
            IntentModule::class,
            NativeAnimatedModule::class,
            NetworkingModule::class,
            PermissionsModule::class,
            ReactDevToolsSettingsManagerModule::class,
            ReactDevToolsRuntimeSettingsModule::class,
            ShareModule::class,
            SoundManagerModule::class,
            StatusBarModule::class,
            ToastModule::class,
            VibrationModule::class,
            WebSocketModule::class,
        ],
)
@OptIn(UnstableReactNativeAPI::class)
public class MainReactPackage
@JvmOverloads
constructor(private val config: MainPackageConfig? = null) :
    BaseReactPackage(), ViewManagerOnDemandReactPackage {

  override fun getModule(name: String, reactContext: ReactApplicationContext): NativeModule? =
      when (name) {
        AccessibilityInfoModule.NAME -> AccessibilityInfoModule(reactContext)
        AppearanceModule.NAME -> AppearanceModule(reactContext)
        AppStateModule.NAME -> AppStateModule(reactContext)
        BlobModule.NAME -> BlobModule(reactContext)
        DevLoadingModule.NAME -> DevLoadingModule(reactContext)
        FileReaderModule.NAME -> FileReaderModule(reactContext)
        ClipboardModule.NAME -> ClipboardModule(reactContext)
        DialogModule.NAME -> DialogModule(reactContext)
        FrescoModule.NAME -> FrescoModule(reactContext, true, config?.frescoConfig)
        I18nManagerModule.NAME -> I18nManagerModule(reactContext)
        ImageLoaderModule.NAME -> ImageLoaderModule(reactContext)
        ImageStoreManager.NAME -> ImageStoreManager(reactContext)
        IntentModule.NAME -> IntentModule(reactContext)
        NativeAnimatedModule.NAME ->
            if (ReactNativeFeatureFlags.cxxNativeAnimatedEnabled()) null
            else NativeAnimatedModule(reactContext)
        NetworkingModule.NAME -> NetworkingModule(reactContext)
        PermissionsModule.NAME -> PermissionsModule(reactContext)
        ShareModule.NAME -> ShareModule(reactContext)
        StatusBarModule.NAME -> StatusBarModule(reactContext)
        SoundManagerModule.NAME -> SoundManagerModule(reactContext)
        ToastModule.NAME -> ToastModule(reactContext)
        VibrationModule.NAME -> VibrationModule(reactContext)
        WebSocketModule.NAME -> WebSocketModule(reactContext)
        ReactDevToolsSettingsManagerModule.NAME -> ReactDevToolsSettingsManagerModule(reactContext)
        ReactDevToolsRuntimeSettingsModule.NAME -> ReactDevToolsRuntimeSettingsModule(reactContext)
        else -> null
      }

  @Suppress("DEPRECATION")
  override fun createViewManagers(
      reactContext: ReactApplicationContext,
  ): List<ViewManager<*, *>> =
      listOf(
          ReactDrawerLayoutManager(),
          ReactHorizontalScrollViewManager(),
          ReactHorizontalScrollContainerViewManager(),
          ReactProgressBarViewManager(),
          if (ReactNativeFeatureFlags.useNestedScrollViewAndroid()) ReactNestedScrollViewManager()
          else ReactScrollViewManager(),
          ReactSwitchManager(),
          ReactSafeAreaViewManager(),
          SwipeRefreshLayoutManager(),
          // Native equivalents
          ReactImageManager(),
          ReactModalHostManager(),
          ReactTextInputManager(),
          if (ReactNativeFeatureFlags.enablePreparedTextLayout()) PreparedLayoutTextViewManager()
          else ReactTextViewManager(),
          SelectableTextViewManager(),
          ReactViewManager(),
          ReactVirtualViewManager(),
          ReactUnimplementedViewManager(),
      )

  /**
   * A map of view managers that should be registered with
   * [com.facebook.react.uimanager.UIManagerModule]
   */
  @Suppress("DEPRECATION")
  @SuppressLint("VisibleForTests")
  public val viewManagersMap: Map<String, ModuleSpec> =
      mapOf(
          ReactDrawerLayoutManager.REACT_CLASS to
              ModuleSpec.viewManagerSpec { ReactDrawerLayoutManager() },
          ReactHorizontalScrollViewManager.REACT_CLASS to
              ModuleSpec.viewManagerSpec { ReactHorizontalScrollViewManager() },
          ReactHorizontalScrollContainerViewManager.REACT_CLASS to
              ModuleSpec.viewManagerSpec { ReactHorizontalScrollContainerViewManager() },
          ReactProgressBarViewManager.REACT_CLASS to
              ModuleSpec.viewManagerSpec { ReactProgressBarViewManager() },
          ReactSafeAreaViewManager.REACT_CLASS to
              ModuleSpec.viewManagerSpec { ReactSafeAreaViewManager() },
          ReactScrollViewManager.REACT_CLASS to
              ModuleSpec.viewManagerSpec {
                if (ReactNativeFeatureFlags.useNestedScrollViewAndroid())
                    ReactNestedScrollViewManager()
                else ReactScrollViewManager()
              },
          ReactSwitchManager.REACT_CLASS to ModuleSpec.viewManagerSpec { ReactSwitchManager() },
          SwipeRefreshLayoutManager.REACT_CLASS to
              ModuleSpec.viewManagerSpec { SwipeRefreshLayoutManager() },
          ReactImageManager.REACT_CLASS to ModuleSpec.viewManagerSpec { ReactImageManager() },
          ReactModalHostManager.REACT_CLASS to
              ModuleSpec.viewManagerSpec { ReactModalHostManager() },
          ReactTextInputManager.REACT_CLASS to
              ModuleSpec.viewManagerSpec { ReactTextInputManager() },
          ReactTextViewManager.REACT_CLASS to
              ModuleSpec.viewManagerSpec {
                if (ReactNativeFeatureFlags.enablePreparedTextLayout())
                    PreparedLayoutTextViewManager()
                else ReactTextViewManager()
              },
          SelectableTextViewManager.REACT_CLASS to
              ModuleSpec.viewManagerSpec { SelectableTextViewManager() },
          ReactViewManager.REACT_CLASS to ModuleSpec.viewManagerSpec { ReactViewManager() },
          ReactVirtualViewManager.REACT_CLASS to
              ModuleSpec.viewManagerSpec { ReactVirtualViewManager() },
          ReactUnimplementedViewManager.REACT_CLASS to
              ModuleSpec.viewManagerSpec { ReactUnimplementedViewManager() },
      )

  public override fun getViewManagers(reactContext: ReactApplicationContext): List<ModuleSpec> =
      viewManagersMap.values.toList()

  override fun getViewManagerNames(reactContext: ReactApplicationContext): Collection<String> =
      viewManagersMap.keys

  override fun createViewManager(
      reactContext: ReactApplicationContext,
      viewManagerName: String,
  ): ViewManager<*, *>? {
    val spec = viewManagersMap[viewManagerName]
    return spec?.provider?.get() as? ViewManager<*, *>
  }

  override fun getReactModuleInfoProvider(): ReactModuleInfoProvider {
    if (!ClassFinder.canLoadClassesFromAnnotationProcessors()) {
      return fallbackForMissingClass()
    }
    try {
      val reactModuleInfoProviderClass =
          ClassFinder.findClass(
              "com.facebook.react.shell.MainReactPackage$\$ReactModuleInfoProvider",
          )
      @Suppress("DEPRECATION")
      return reactModuleInfoProviderClass?.newInstance() as? ReactModuleInfoProvider
          ?: fallbackForMissingClass()
    } catch (e: ClassNotFoundException) {
      return fallbackForMissingClass()
    } catch (e: InstantiationException) {
      throw RuntimeException(
          "No ReactModuleInfoProvider for MainReactPackage$\$ReactModuleInfoProvider",
          e,
      )
    } catch (e: IllegalAccessException) {
      throw RuntimeException(
          "No ReactModuleInfoProvider for MainReactPackage$\$ReactModuleInfoProvider",
          e,
      )
    }
  }

  @VisibleForTesting
  internal fun fallbackForMissingClass(): ReactModuleInfoProvider {
    // In the OSS case, the annotation processor does not run. The module infos are written by hand
    // so that startup does not load each module class and read its annotation by reflection.
    // ReactModuleInfoProviderTest checks them against the @ReactModule annotations.
    val moduleMap =
        listOfNotNull(
                turboModuleInfo(
                    NativeAccessibilityInfoSpec.NAME,
                    "com.facebook.react.modules.accessibilityinfo.AccessibilityInfoModule",
                ),
                turboModuleInfo(
                    NativeAppearanceSpec.NAME,
                    "com.facebook.react.modules.appearance.AppearanceModule",
                ),
                turboModuleInfo(
                    NativeAppStateSpec.NAME,
                    "com.facebook.react.modules.appstate.AppStateModule",
                ),
                turboModuleInfo(
                    NativeBlobModuleSpec.NAME,
                    "com.facebook.react.modules.blob.BlobModule",
                ),
                turboModuleInfo(
                    NativeDevLoadingViewSpec.NAME,
                    "com.facebook.react.modules.devloading.DevLoadingModule",
                ),
                turboModuleInfo(
                    NativeFileReaderModuleSpec.NAME,
                    "com.facebook.react.modules.blob.FileReaderModule",
                ),
                turboModuleInfo(
                    NativeClipboardSpec.NAME,
                    "com.facebook.react.modules.clipboard.ClipboardModule",
                ),
                turboModuleInfo(
                    NativeDialogManagerAndroidSpec.NAME,
                    "com.facebook.react.modules.dialog.DialogModule",
                ),
                turboModuleInfo(
                    FrescoModule.NAME,
                    "com.facebook.react.modules.fresco.FrescoModule",
                    needsEagerInit = true,
                ),
                turboModuleInfo(
                    NativeI18nManagerSpec.NAME,
                    "com.facebook.react.modules.i18nmanager.I18nManagerModule",
                ),
                turboModuleInfo(
                    NativeImageLoaderAndroidSpec.NAME,
                    "com.facebook.react.modules.image.ImageLoaderModule",
                ),
                turboModuleInfo(
                    NativeImageStoreAndroidSpec.NAME,
                    "com.facebook.react.modules.camera.ImageStoreManager",
                ),
                turboModuleInfo(
                    NativeIntentAndroidSpec.NAME,
                    "com.facebook.react.modules.intent.IntentModule",
                ),
                if (ReactNativeFeatureFlags.cxxNativeAnimatedEnabled()) null
                else
                    turboModuleInfo(
                        NativeAnimatedModuleSpec.NAME,
                        "com.facebook.react.animated.NativeAnimatedModule",
                    ),
                turboModuleInfo(
                    NativeNetworkingAndroidSpec.NAME,
                    "com.facebook.react.modules.network.NetworkingModule",
                ),
                turboModuleInfo(
                    NativePermissionsAndroidSpec.NAME,
                    "com.facebook.react.modules.permissions.PermissionsModule",
                ),
                turboModuleInfo(
                    NativeReactDevToolsSettingsManagerSpec.NAME,
                    "com.facebook.react.modules.reactdevtoolssettings.ReactDevToolsSettingsManagerModule",
                ),
                turboModuleInfo(
                    NativeReactDevToolsRuntimeSettingsModuleSpec.NAME,
                    "com.facebook.react.modules.devtoolsruntimesettings.ReactDevToolsRuntimeSettingsModule",
                ),
                turboModuleInfo(
                    NativeShareModuleSpec.NAME,
                    "com.facebook.react.modules.share.ShareModule",
                ),
                turboModuleInfo(
                    NativeStatusBarManagerAndroidSpec.NAME,
                    "com.facebook.react.modules.statusbar.StatusBarModule",
                ),
                turboModuleInfo(
                    NativeSoundManagerSpec.NAME,
                    "com.facebook.react.modules.sound.SoundManagerModule",
                ),
                turboModuleInfo(
                    NativeToastAndroidSpec.NAME,
                    "com.facebook.react.modules.toast.ToastModule",
                ),
                turboModuleInfo(
                    NativeVibrationSpec.NAME,
                    "com.facebook.react.modules.vibration.VibrationModule",
                ),
                turboModuleInfo(
                    WebSocketModule.NAME,
                    "com.facebook.react.modules.websocket.WebSocketModule",
                ),
            )
            .associateBy { it.name }
    return ReactModuleInfoProvider { moduleMap }
  }

  private fun turboModuleInfo(
      name: String,
      className: String,
      needsEagerInit: Boolean = false,
  ): ReactModuleInfo =
      ReactModuleInfo(
          name = name,
          className = className,
          canOverrideExistingModule = false,
          needsEagerInit = needsEagerInit,
          isCxxModule = false,
          isTurboModule = true,
      )
}
