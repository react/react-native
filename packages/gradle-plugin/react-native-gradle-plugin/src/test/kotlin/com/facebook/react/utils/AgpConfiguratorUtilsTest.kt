/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.utils

import com.android.build.api.dsl.LibraryExtension
import java.io.File
import org.assertj.core.api.Assertions.assertThat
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
  fun configureBuildTypesForLibraries_withPrefab_copiesRelease() {
    val library = evaluatedLibrary { ext ->
      ext.buildTypes.getByName("release").externalNativeBuild.cmake.cppFlags("-DFROM_RELEASE")
      ext.sourceSets.getByName("release").jniLibs.directories.add("prebuilt/release")
    }

    val debugOptimized = library.buildTypes.getByName("debugOptimized")
    assertThat(debugOptimized.matchingFallbacks).containsExactly("release")
    assertThat(debugOptimized.externalNativeBuild.cmake.cppFlags).containsExactly("-DFROM_RELEASE")
    assertThat(debugOptimized.externalNativeBuild.cmake.arguments)
        .containsExactly("-DCMAKE_BUILD_TYPE=RelWithDebInfo")
    val sources = library.sourceSets.getByName("debugOptimized")
    assertThat(sources.java.directories).containsExactly("src/release/java")
    assertThat(sources.jniLibs.directories).contains("prebuilt/release")
  }

  @Test
  fun configureBuildTypesForLibraries_withoutPrefab_addsNothing() {
    val library = evaluatedLibrary { ext -> ext.buildFeatures.prefab = false }

    assertThat(library.buildTypes.names).containsExactlyInAnyOrder("debug", "release")
  }

  @Test
  fun configureBuildTypesForLibraries_withItsOwnDebugOptimized_keepsIt() {
    val library = evaluatedLibrary { ext ->
      ext.buildTypes.create("debugOptimized").matchingFallbacks += "debug"
    }

    assertThat(library.buildTypes.getByName("debugOptimized").matchingFallbacks)
        .containsExactly("debug")
  }

  private fun evaluatedLibrary(configure: (LibraryExtension) -> Unit): LibraryExtension {
    val project = ProjectBuilder.builder().withProjectDir(tempFolder.newFolder("library")).build()
    project.plugins.apply("com.android.library")
    val library = project.extensions.getByType(LibraryExtension::class.java)
    library.compileSdk = 35
    library.namespace = "com.facebook.react.test.library"
    library.buildFeatures.prefab = true
    configure(library)
    AgpConfiguratorUtils.configureBuildTypesForLibraries(project)
    // Looking up a task by name evaluates the project, which finalizes the DSL.
    project.getTasksByName("help", false)
    return library
  }
}
