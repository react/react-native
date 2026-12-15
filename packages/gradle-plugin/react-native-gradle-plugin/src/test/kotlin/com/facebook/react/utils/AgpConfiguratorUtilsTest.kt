/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.utils

import com.android.build.api.dsl.LibraryExtension
import com.facebook.react.tests.evaluate
import java.io.File
import org.assertj.core.api.Assertions.assertThat
import org.gradle.api.Project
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
  fun configureBuildTypesForLibraries_withReactNativePrefab_copiesReleaseSettings() {
    val project = evaluatedLibrary { ext ->
      ext.buildTypes.getByName("release").externalNativeBuild.cmake.cppFlags("-DFROM_RELEASE")
    }

    val debugOptimized = project.libraryExtension.buildTypes.getByName("debugOptimized")
    assertThat(debugOptimized.matchingFallbacks).containsExactly("release")
    assertThat(debugOptimized.externalNativeBuild.cmake.cppFlags).contains("-DFROM_RELEASE")
    assertThat(debugOptimized.externalNativeBuild.cmake.arguments)
        .containsExactly(
            "-DCMAKE_BUILD_TYPE=RelWithDebInfo",
            "-DREACT_NATIVE_LIBRARY_DEBUG_OPTIMIZED=True",
        )
  }

  @Test
  fun configureBuildTypesForLibraries_withItsOwnCMakeBuildType_keepsIt() {
    val project = evaluatedLibrary { ext ->
      ext.defaultConfig.externalNativeBuild.cmake.arguments("-DCMAKE_BUILD_TYPE=Release")
    }

    val debugOptimized = project.libraryExtension.buildTypes.getByName("debugOptimized")
    assertThat(debugOptimized.externalNativeBuild.cmake.arguments)
        .containsExactly("-DREACT_NATIVE_LIBRARY_DEBUG_OPTIMIZED=True")
  }

  @Test
  fun configureBuildTypesForLibraries_withReactNativePrefab_copiesReleaseSources() {
    val project = evaluatedLibrary { ext ->
      ext.sourceSets.getByName("release").jniLibs.directories.add("prebuilt/release")
    }

    val sources = project.libraryExtension.sourceSets.getByName("debugOptimized")
    assertThat(sources.java.directories).containsExactly("src/release/java")
    assertThat(sources.kotlin.directories).contains("src/release/kotlin")
    assertThat(sources.jniLibs.directories)
        .containsExactly("src/release/jniLibs", "prebuilt/release")
  }

  @Test
  fun configureBuildTypesForLibraries_withReactNativePrefab_inheritsReleaseDependencies() {
    val project = evaluatedLibrary(releaseDependency = "com.facebook.react.test:release-only:1.0")

    assertThat(
            project.configurations.getByName("debugOptimizedImplementation").allDependencies.map {
              it.name
            }
        )
        .contains("release-only")
  }

  @Test
  fun configureBuildTypesForLibraries_withoutPrefab_addsNothing() {
    val project = evaluatedLibrary { ext -> ext.buildFeatures.prefab = false }

    assertThat(project.libraryExtension.buildTypes.names)
        .containsExactlyInAnyOrder("debug", "release")
  }

  @Test
  fun configureBuildTypesForLibraries_withoutReactNative_addsNothing() {
    val project = evaluatedLibrary(dependency = "com.facebook.react.test:other:1.0")

    assertThat(project.libraryExtension.buildTypes.names)
        .containsExactlyInAnyOrder("debug", "release")
  }

  @Test
  fun configureBuildTypesForLibraries_withProductFlavors_addsNothing() {
    val project = evaluatedLibrary { ext ->
      ext.flavorDimensions += "store"
      ext.productFlavors.create("play")
    }

    assertThat(project.libraryExtension.buildTypes.names)
        .containsExactlyInAnyOrder("debug", "release")
  }

  @Test
  fun configureBuildTypesForLibraries_withItsOwnDebugOptimized_keepsIt() {
    val project = evaluatedLibrary { ext ->
      ext.buildTypes.create("debugOptimized").matchingFallbacks += "debug"
    }

    val debugOptimized = project.libraryExtension.buildTypes.getByName("debugOptimized")
    assertThat(debugOptimized.matchingFallbacks).containsExactly("debug")
  }

  private val Project.libraryExtension
    get() = extensions.getByType(LibraryExtension::class.java)

  private fun evaluatedLibrary(
      dependency: String = "com.facebook.react:react-android:1.0",
      releaseDependency: String? = null,
      configure: (LibraryExtension) -> Unit = {},
  ): Project {
    val project = ProjectBuilder.builder().withProjectDir(tempFolder.newFolder("library")).build()
    project.plugins.apply("com.android.library")
    project.libraryExtension.apply {
      compileSdk = 35
      namespace = "com.facebook.react.test.library"
      buildFeatures.prefab = true
      externalNativeBuild.cmake.path = tempFolder.newFile("CMakeLists.txt")
      configure(this)
    }
    project.dependencies.add("implementation", dependency)
    releaseDependency?.let { project.dependencies.add("releaseImplementation", it) }
    AgpConfiguratorUtils.configureBuildTypesForLibraries(project)
    evaluate(project)
    return project
  }
}
