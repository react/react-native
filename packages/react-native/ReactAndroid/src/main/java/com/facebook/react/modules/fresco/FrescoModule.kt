/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.modules.fresco

import androidx.annotation.VisibleForTesting
import com.facebook.common.logging.FLog
import com.facebook.drawee.backends.pipeline.DraweeConfig
import com.facebook.drawee.backends.pipeline.Fresco
import com.facebook.imagepipeline.backends.okhttp3.OkHttpImagePipelineConfigFactory
import com.facebook.imagepipeline.core.DownsampleMode
import com.facebook.imagepipeline.core.ImagePipeline
import com.facebook.imagepipeline.core.ImagePipelineConfig
import com.facebook.imagepipeline.listener.RequestListener
import com.facebook.react.bridge.LifecycleEventListener
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.bridge.ReactContext
import com.facebook.react.bridge.ReactContextBaseJavaModule
import com.facebook.react.common.ReactConstants
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.module.annotations.ReactModule
import com.facebook.react.modules.common.ModuleDataCleaner
import com.facebook.react.modules.network.CookieJarContainer
import com.facebook.react.modules.network.ForwardingCookieHandler
import com.facebook.react.modules.network.OkHttpClientProvider
import com.facebook.react.turbomodule.core.interfaces.TurboModule
import java.util.concurrent.TimeUnit
import okhttp3.ConnectionPool
import okhttp3.Dispatcher
import okhttp3.JavaNetCookieJar
import okhttp3.OkHttpClient

/**
 * Module to initialize the Fresco library.
 *
 * Does not expose any methods to JavaScript code. For initialization and cleanup only.
 */
@ReactModule(name = FrescoModule.NAME, needsEagerInit = true)
public open class FrescoModule
@JvmOverloads
constructor(
    reactContext: ReactApplicationContext?,
    private val clearOnDestroy: Boolean = true,
    imagePipelineConfig: ImagePipelineConfig? = null,
) :
    ReactContextBaseJavaModule(reactContext),
    ModuleDataCleaner.Cleanable,
    LifecycleEventListener,
    TurboModule {
  private var config: ImagePipelineConfig? = imagePipelineConfig
  private var pipeline: ImagePipeline? = null

  /**
   * Create a new Fresco module with a default configuration (or the previously given configuration
   * via [FrescoModule].
   *
   * @param reactContext the context to use
   * @param imagePipeline the Fresco image pipeline to use
   * @param clearOnDestroy whether to clear the memory cache in onHostDestroy: this should be `true`
   *   for pure RN apps and `false` for apps that use Fresco outside of RN as well
   * @param hasBeenInitializedExternally whether Fresco has already been initialized
   */
  @JvmOverloads
  public constructor(
      reactContext: ReactApplicationContext?,
      imagePipeline: ImagePipeline?,
      clearOnDestroy: Boolean = true,
      hasBeenInitializedExternally: Boolean = false,
  ) : this(reactContext, clearOnDestroy) {
    pipeline = imagePipeline
    if (hasBeenInitializedExternally) {
      hasBeenInitialized = true
    }
  }

  override fun initialize() {
    super.initialize()
    val reactContext = reactApplicationContext
    reactContext.addLifecycleEventListener(this)
    if (!hasBeenInitialized()) {
      val pipelineConfig = config ?: getDefaultConfig(reactContext)
      val draweeConfigBuilder = DraweeConfig.newBuilder()
      Fresco.initialize(
          reactContext.applicationContext,
          pipelineConfig,
          draweeConfigBuilder.build(),
      )
      hasBeenInitialized = true
    } else if (config != null) {
      FLog.w(
          ReactConstants.TAG,
          "Fresco has already been initialized with a different config. " +
              "The new Fresco configuration will be ignored!",
      )
    }
    config = null
  }

  override fun getName(): String = NAME

  override fun clearSensitiveData() {
    // Clear image cache.
    imagePipeline?.clearCaches()
  }

  override fun onHostResume(): Unit = Unit

  override fun onHostPause(): Unit = Unit

  override fun onHostDestroy() {
    // According to the javadoc for LifecycleEventListener#onHostDestroy, this is only called when
    // the 'last' ReactActivity is being destroyed, which effectively means the app is being
    // backgrounded.
    if (hasBeenInitialized() && clearOnDestroy) {
      imagePipeline?.clearMemoryCaches()
    }
  }

  private val imagePipeline: ImagePipeline?
    get() {
      if (pipeline == null) {
        pipeline = Fresco.getImagePipeline()
      }
      return pipeline
    }

  override fun invalidate() {
    reactApplicationContext.removeLifecycleEventListener(this)
    super.invalidate()
  }

  public companion object {
    public const val NAME: String = "FrescoModule"

    /** OkHttp's default number of requests per host. */
    private const val DEFAULT_MAX_REQUESTS_PER_HOST = ImageRequestLimiter.DEFAULT_REQUESTS_PER_HOST

    /** OkHttp's default number of requests at once across all hosts. */
    private const val MAX_REQUESTS = 64

    private var hasBeenInitialized = false

    /**
     * Check whether the FrescoModule has already been initialized. If this is the case, Calls to
     * [FrescoModule] will ignore the given configuration.
     *
     * @return true if this module has already been initialized
     */
    @JvmStatic public fun hasBeenInitialized(): Boolean = hasBeenInitialized

    private fun getDefaultConfig(context: ReactContext): ImagePipelineConfig =
        createConfigBuilder(
                context,
                ReactNativeFeatureFlags.maxImageRequestsPerHostAndroid().toInt(),
            )
            .build()

    /**
     * Get the default Fresco configuration builder. Allows adding of configuration options in
     * addition to the default values.
     *
     * The image client keeps OkHttp's default of 5 requests per host here: the
     * `maxImageRequestsPerHostAndroid` feature flag only applies to the configuration that
     * [FrescoModule] creates itself.
     *
     * @return [com.facebook.imagepipeline.core.ImagePipelineConfig.Builder] that has been
     *   initialized with default values
     */
    @JvmStatic
    public fun getDefaultConfigBuilder(context: ReactContext): ImagePipelineConfig.Builder =
        createConfigBuilder(context, DEFAULT_MAX_REQUESTS_PER_HOST)

    private fun createConfigBuilder(
        context: ReactContext,
        maxRequestsPerHost: Int,
    ): ImagePipelineConfig.Builder {
      val requestListeners = HashSet<RequestListener>()
      requestListeners.add(SystraceRequestListener())
      val requestsPerHost = imageRequestsPerHost(maxRequestsPerHost)
      val client = createImageClient(requestsPerHost)

      // make sure to forward cookies for any requests via the okHttpClient
      // so that image requests to endpoints that use cookies still work

      @Suppress("DEPRECATION_ERROR") // Conflicting okhttp versions
      val container = client.cookieJar() as CookieJarContainer

      val handler = ForwardingCookieHandler()
      container.setCookieJar(JavaNetCookieJar(handler))
      val builder =
          OkHttpImagePipelineConfigFactory.newBuilder(context.applicationContext, client)
              .setNetworkFetcher(ReactOkHttpNetworkFetcher(client, requestsPerHost))
              .setDownsampleMode(DownsampleMode.AUTO)
              .setRequestListeners(requestListeners)
      builder.experiment().setBinaryXmlEnabled(true)
      return builder
    }

    /**
     * The image client's limit of downloads at once per host: [maxRequestsPerHost] capped at
     * OkHttp's overall limit of 64, or OkHttp's default of 5 when it isn't above 5 or the app
     * provides its own `OkHttpClientFactory` client.
     */
    private fun imageRequestsPerHost(maxRequestsPerHost: Int): Int =
        if (
            maxRequestsPerHost <= DEFAULT_MAX_REQUESTS_PER_HOST ||
                OkHttpClientProvider.factory != null
        ) {
          DEFAULT_MAX_REQUESTS_PER_HOST
        } else {
          maxRequestsPerHost.coerceAtMost(MAX_REQUESTS)
        }

    /**
     * Creates the client for image downloads. OkHttp runs at most 5 requests per host at once, so a
     * screen of images from one host downloads 5 at a time, and on a high-latency network most of
     * the time goes to waiting for responses. [maxRequestsPerHost] raises that limit (up to
     * OkHttp's overall limit of 64), with a connection pool sized to match. An app-provided
     * `OkHttpClientFactory` client is used as is, since its dispatcher may be shared with the app's
     * other networking.
     */
    @VisibleForTesting
    internal fun createImageClient(maxRequestsPerHost: Int): OkHttpClient {
      val limit = imageRequestsPerHost(maxRequestsPerHost)
      if (limit == DEFAULT_MAX_REQUESTS_PER_HOST) {
        return OkHttpClientProvider.createClient()
      }
      val dispatcher = Dispatcher()
      dispatcher.maxRequestsPerHost = limit
      return OkHttpClientProvider.createClientBuilder()
          .dispatcher(dispatcher)
          .connectionPool(ConnectionPool(limit, 5, TimeUnit.MINUTES))
          .build()
    }
  }
}
