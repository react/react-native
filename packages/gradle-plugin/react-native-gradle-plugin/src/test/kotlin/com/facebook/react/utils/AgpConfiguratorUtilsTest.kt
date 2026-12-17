/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.utils

import com.android.build.api.dsl.ApplicationExtension
import com.android.build.api.variant.ApplicationAndroidComponentsExtension
import com.android.build.api.variant.ResValue
import java.io.File
import org.assertj.core.api.Assertions.assertThat
import org.gradle.api.Project
import org.gradle.api.provider.MapProperty
import org.gradle.testfixtures.ProjectBuilder
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder

class AgpConfiguratorUtilsTest {

  @get:Rule val tempFolder = TemporaryFolder()

  @Test
  fun getPackageNameFromManifest_withEmptyFile_returnsNull() {
    val mainFolder = tempFolder.newFolder("awesome-module/src/main/")
    val manifest = File(mainFolder, "AndroidManifest.xml").apply { writeText("") }

    val actual = getPackageNameFromManifest(manifest)
    assertThat(actual).isNull()
  }

  @Test
  fun getPackageNameFromManifest_withMissingPackage_returnsNull() {
    val mainFolder = tempFolder.newFolder("awesome-module/src/main/")
    val manifest =
        File(mainFolder, "AndroidManifest.xml").apply {
          writeText(
              // language=xml
              """
              <manifest xmlns:android="http://schemas.android.com/apk/res/android">
              </manifest>
              """
                  .trimIndent(),
          )
        }

    val actual = getPackageNameFromManifest(manifest)
    assertThat(actual).isNull()
  }

  @Test
  fun getPackageNameFromManifest_withPackage_returnsPackage() {
    val mainFolder = tempFolder.newFolder("awesome-module/src/main/")
    val manifest =
        File(mainFolder, "AndroidManifest.xml").apply {
          writeText(
              // language=xml
              """
              <manifest xmlns:android="http://schemas.android.com/apk/res/android" package="com.facebook.react" >
              </manifest>
              """
                  .trimIndent(),
          )
        }

    val actual = getPackageNameFromManifest(manifest)
    assertThat(actual).isNotNull()
    assertThat(actual).isEqualTo("com.facebook.react")
  }

  @Test
  fun configureDevServerLocation_withoutExplicitIp_injectsIpOnlyForDebuggableVariants() {
    val app = androidAppProject("app")
    val variantResValues = collectVariantResValues(app)

    AgpConfiguratorUtils.configureDevServerLocation(app)
    evaluate(app)

    val debugResValues = variantResValues.getValue("debug").toNameValueMap()
    val releaseResValues = variantResValues.getValue("release").toNameValueMap()

    assertThat(debugResValues)
        .containsEntry("string" to "react_native_dev_server_ip", getHostIpAddress())
        .containsEntry("integer" to "react_native_dev_server_port", DEFAULT_DEV_SERVER_PORT)
    assertThat(releaseResValues)
        .doesNotContainKey("string" to "react_native_dev_server_ip")
        .containsEntry("integer" to "react_native_dev_server_port", DEFAULT_DEV_SERVER_PORT)
  }

  @Test
  fun configureDevServerLocation_withCustomDebuggableBuildType_injectsIp() {
    val app = androidAppProject("app")
    app.extensions.getByType(ApplicationExtension::class.java).buildTypes {
      create("staging") { it.isDebuggable = true }
      create("beta") { it.isDebuggable = false }
    }
    val variantResValues = collectVariantResValues(app)

    AgpConfiguratorUtils.configureDevServerLocation(app)
    evaluate(app)

    val stagingResValues = variantResValues.getValue("staging").toNameValueMap()
    val betaResValues = variantResValues.getValue("beta").toNameValueMap()

    assertThat(stagingResValues)
        .containsEntry("string" to "react_native_dev_server_ip", getHostIpAddress())
        .containsEntry("integer" to "react_native_dev_server_port", DEFAULT_DEV_SERVER_PORT)
    assertThat(betaResValues)
        .doesNotContainKey("string" to "react_native_dev_server_ip")
        .containsEntry("integer" to "react_native_dev_server_port", DEFAULT_DEV_SERVER_PORT)
  }

  @Test
  fun configureDevServerLocation_withExplicitIp_injectsIpForAllVariants() {
    val app = androidAppProject("app")
    app.extensions.extraProperties.set("reactNativeDevServerIp", "192.168.1.42")
    val variantResValues = collectVariantResValues(app)

    AgpConfiguratorUtils.configureDevServerLocation(app)
    evaluate(app)

    val debugResValues = variantResValues.getValue("debug").toNameValueMap()
    val releaseResValues = variantResValues.getValue("release").toNameValueMap()

    assertThat(debugResValues)
        .containsEntry("string" to "react_native_dev_server_ip", "192.168.1.42")
        .containsEntry("integer" to "react_native_dev_server_port", DEFAULT_DEV_SERVER_PORT)
    assertThat(releaseResValues)
        .containsEntry("string" to "react_native_dev_server_ip", "192.168.1.42")
        .containsEntry("integer" to "react_native_dev_server_port", DEFAULT_DEV_SERVER_PORT)
  }

  private fun androidAppProject(name: String): Project {
    val project =
        ProjectBuilder.builder().withName(name).withProjectDir(tempFolder.newFolder(name)).build()
    project.plugins.apply("com.android.application")
    project.extensions.getByType(ApplicationExtension::class.java).apply {
      compileSdk = 35
      namespace = "com.facebook.react.test.$name"
    }
    return project
  }

  private fun collectVariantResValues(
      project: Project
  ): MutableMap<String, MapProperty<ResValue.Key, ResValue>> {
    val result = mutableMapOf<String, MapProperty<ResValue.Key, ResValue>>()
    project.extensions.getByType(ApplicationAndroidComponentsExtension::class.java).apply {
      onVariants(selector().all()) { variant -> result[variant.name] = variant.resValues }
    }
    return result
  }

  private fun MapProperty<ResValue.Key, ResValue>.toNameValueMap():
      Map<Pair<String, String>, String> =
      get().entries.associate { (key, resValue) -> (key.type to key.name) to resValue.value }

  // AGP finalizes a project's DSL when the project is evaluated, and Gradle evaluates a project
  // when its tasks are looked up by name.
  private fun evaluate(project: Project) {
    project.getTasksByName("help", false)
    assertThat(project.state.executed).isTrue()
  }
}
