/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

import com.android.build.gradle.internal.tasks.factory.dependsOn
import com.facebook.react.tasks.internal.*
import com.facebook.react.tasks.internal.utils.*
import de.undercouch.gradle.tasks.download.Download

plugins {
  id("com.facebook.react")
  alias(libs.plugins.download)
}

// This is the version of CMake we're requesting to the Android SDK to use.
// If missing it will be downloaded automatically. Only CMake versions shipped with the
// Android SDK are supported (you can find them listed in the SDK Manager of Android Studio).
val cmakeVersion = System.getenv("CMAKE_VERSION") ?: "3.30.5"
val cmakePath = "${getSDKPath()}/cmake/$cmakeVersion"
val cmakeBinaryPath = "${cmakePath}/bin/cmake"
val ndkBuildJobs = Runtime.getRuntime().availableProcessors().toString()

fun getSDKPath(): String {
  val androidSdkRoot = System.getenv("ANDROID_SDK_ROOT")
  val androidHome = System.getenv("ANDROID_HOME")
  return when {
    !androidSdkRoot.isNullOrBlank() -> androidSdkRoot
    !androidHome.isNullOrBlank() -> androidHome
    else -> throw IllegalStateException("Neither ANDROID_SDK_ROOT nor ANDROID_HOME is set.")
  }
}

val FOLLY_VERSION = libs.versions.folly.get()
val GFLAGS_VERSION = libs.versions.gflags.get()
val GOOGLETEST_VERSION = libs.versions.googletest.get()
val NLOHMANNJSON_VERSION = libs.versions.nlohmannjson.get()

val buildDir = project.layout.buildDirectory.get().asFile
val downloadsDir =
    if (System.getenv("REACT_NATIVE_DOWNLOADS_DIR") != null) {
      File(System.getenv("REACT_NATIVE_DOWNLOADS_DIR"))
    } else {
      File("$buildDir/downloads")
    }
val thirdParty = File("$buildDir/third-party")
val reportsDir = File("$buildDir/reports")
val reactNativeRootDir = projectDir.parentFile.parentFile
val reactNativeDir = File("$reactNativeRootDir/packages/react-native")
val reactAndroidDir = File("$reactNativeDir/ReactAndroid")
val reactAndroidBuildDir = File("$reactAndroidDir/build")
val reactAndroidDownloadsDir =
    if (System.getenv("REACT_NATIVE_DOWNLOADS_DIR") != null) {
      File(System.getenv("REACT_NATIVE_DOWNLOADS_DIR"))
    } else {
      File("$reactAndroidBuildDir/downloads")
    }

val testerDir = File("$projectDir/tester")
val testerBuildDir = File("$buildDir/tester")
val testerOptBuildDir = File("$buildDir/tester-opt")

fun testerBuildOutputFileTree(dir: File) =
    fileTree(dir.toString())
        .include("**/*.cmake", "**/*.marks", "**/compiler_depends.ts", "**/Makefile", "**/link.txt")

val testerBuildOutputFileTree = testerBuildOutputFileTree(testerBuildDir)

val createNativeDepsDirectories by
    tasks.registering {
      downloadsDir.mkdirs()
      thirdParty.mkdirs()
      reportsDir.mkdirs()
    }

val downloadFollyDest = File(reactAndroidDownloadsDir, "folly-${FOLLY_VERSION}.tar.gz")

val prepareFolly by
    tasks.registering(Copy::class) {
      dependsOn(listOf(":packages:react-native:ReactAndroid:downloadFolly"))
      from(tarTree(downloadFollyDest))
      from("tester/third-party/folly/")
      include("folly-${FOLLY_VERSION}/folly/**/*", "CMakeLists.txt")
      eachFile { path = path.substringAfter("/") }
      includeEmptyDirs = false
      into("$thirdParty/folly")
    }

val downloadGflagsDest = File(downloadsDir, "gflags-${GFLAGS_VERSION}.tar.gz")
val downloadGflags by
    tasks.registering(Download::class) {
      dependsOn(createNativeDepsDirectories)
      src("https://github.com/gflags/gflags/archive/v${GFLAGS_VERSION}.tar.gz")
      onlyIfModified(true)
      overwrite(false)
      retries(5)
      quiet(true)
      dest(downloadGflagsDest)
    }

val prepareGflags by
    tasks.registering(PrepareGflagsTask::class) {
      dependsOn(listOf(downloadGflags))
      gflagsPath.setFrom(tarTree(downloadGflagsDest))
      gflagsThirdPartyPath.set(project.file("tester/third-party/gflags/"))
      gflagsVersion.set(GFLAGS_VERSION)
      outputDir.set(File(thirdParty, "gflags"))
    }

val downloadGoogleTestDest = File(downloadsDir, "googletest-${GOOGLETEST_VERSION}.tar.gz")
val downloadGoogleTest by
    tasks.registering(Download::class) {
      dependsOn(createNativeDepsDirectories)
      src("https://github.com/google/googletest/archive/v${GOOGLETEST_VERSION}.tar.gz")
      onlyIfModified(true)
      overwrite(false)
      retries(5)
      quiet(true)
      dest(downloadGoogleTestDest)
    }

val prepareGoogleTest by
    tasks.registering(Copy::class) {
      dependsOn(listOf(downloadGoogleTest))
      from(tarTree(downloadGoogleTestDest))
      eachFile { path = path.substringAfter("/") }
      includeEmptyDirs = false
      into("$thirdParty/googletest")
    }

val downloadNlohmannJsonDest = File(downloadsDir, "nlohmann_json-${NLOHMANNJSON_VERSION}.tar.gz")
val downloadNlohmannJson by
    tasks.registering(Download::class) {
      dependsOn(createNativeDepsDirectories)
      src("https://github.com/nlohmann/json/archive/v${NLOHMANNJSON_VERSION}.tar.gz")
      onlyIfModified(true)
      overwrite(false)
      retries(5)
      quiet(true)
      dest(downloadNlohmannJsonDest)
    }

val prepareNlohmannJson by
    tasks.registering(Copy::class) {
      dependsOn(listOf(downloadNlohmannJson))
      from(tarTree(downloadNlohmannJsonDest))
      from("tester/third-party/nlohmann_json/")
      include(
          "json-${NLOHMANNJSON_VERSION}/src/**/*",
          "json-${NLOHMANNJSON_VERSION}/include/**/*",
          "CMakeLists.txt",
      )
      eachFile { path = path.substringAfter("/") }
      includeEmptyDirs = false
      into("$thirdParty/nlohmann_json")
    }

val boringsslVersion = "603b54d3d338efde4b84ece7be9aa410e44b1417"
val boringsslArchive = File(downloadsDir, "boringssl-$boringsslVersion.tar.gz")
val downloadBoringSSL by
    tasks.registering(Download::class) {
      dependsOn(createNativeDepsDirectories)
      src("https://github.com/google/boringssl/archive/$boringsslVersion.tar.gz")
      onlyIfModified(true)
      overwrite(false)
      retries(5)
      quiet(true)
      dest(boringsslArchive)
    }
val prepareBoringSSL by
    tasks.registering(Copy::class) {
      dependsOn(downloadBoringSSL)
      from(tarTree(boringsslArchive))
      eachFile { path = path.substringAfter("/") }
      includeEmptyDirs = false
      into("$thirdParty/boringssl")
    }

// Match the CPU Skia revision used by the native tester in Buck.
val skiaVersion = "3f8fc145ba678f3bd47af50f8fb51bcde474ef9c"

fun downloadSkiaSource(name: String, url: String, destination: File) =
    tasks.register<Download>("downloadSkia${name}") {
      dependsOn(createNativeDepsDirectories)
      src(url)
      onlyIfModified(true)
      overwrite(false)
      retries(5)
      quiet(true)
      dest(destination)
    }

val skiaArchive = File(downloadsDir, "skia-$skiaVersion.tar.gz")
val downloadSkia =
    downloadSkiaSource(
        "Core",
        "https://github.com/google/skia/archive/$skiaVersion.tar.gz",
        skiaArchive,
    )
val prepareSkiaSource by
    tasks.registering(Copy::class) {
      dependsOn(downloadSkia)
      from(tarTree(skiaArchive))
      from("tester/third-party/skia/CMakeLists.txt")
      eachFile { path = path.substringAfter("/") }
      filesMatching("**/SkRasterPipeline_opts.h") {
        filter { line ->
          line.replace(
              "#if !defined(__clang__)",
              "#if defined(SK_RASTER_PIPELINE_FORCE_SCALAR) || !defined(__clang__)",
          )
        }
      }
      filesMatching("**/SkBlitter_Sprite.cpp") {
        filter { line ->
          line
              .replace(
                  "    if (gSkForceRasterPipelineBlitter) {",
                  "#if !defined(SK_FORCE_RASTER_PIPELINE_BLITTER)\n    if (gSkForceRasterPipelineBlitter) {",
              )
              .replace(
                  "    if (!blitter && !paint.getMaskFilter()) {",
                  "#endif\n    if (!blitter && !paint.getMaskFilter()) {",
              )
        }
      }
      includeEmptyDirs = false
      into("$thirdParty/skia")
    }

// GN builds these dependencies into libskia, including FreeType's color PNG glyph support.
val skiaDependencies =
    mapOf(
        "freetype" to "https://github.com/freetype/freetype/archive/refs/tags/VER-2-14-2.tar.gz",
        "harfbuzz" to
            "https://chromium.googlesource.com/external/github.com/harfbuzz/harfbuzz.git/+archive/8d1b000a3edc90c12267b836b4ef3f81c0e53edc.tar.gz",
        "libpng" to "https://github.com/pnggroup/libpng/archive/refs/tags/v1.6.55.tar.gz",
        "zlib" to
            "https://chromium.googlesource.com/chromium/src/third_party/zlib/+archive/c876c8f87101c5a75f6014b0f832499afeb65b73.tar.gz",
    )
val prepareSkiaDependencies =
    skiaDependencies.map { (name, url) ->
      val archive = File(downloadsDir, "skia-$name-${url.substringAfterLast('/')}")
      val download = downloadSkiaSource(name.replaceFirstChar { it.uppercase() }, url, archive)
      tasks.register<Copy>("prepareSkia${name.replaceFirstChar { it.uppercase() }}") {
        dependsOn(download, prepareSkiaSource)
        from(tarTree(archive))
        if (name == "freetype" || name == "libpng") {
          eachFile { path = path.substringAfter("/") }
        }
        if (name == "zlib") {
          filesMatching("zutil.h") {
            filter { line ->
              line.replace(
                  "defined(TARGET_OS_MAC)",
                  "(defined(TARGET_OS_MAC) && !defined(__APPLE__))",
              )
            }
          }
        }
        includeEmptyDirs = false
        into("$thirdParty/skia/third_party/externals/$name")
      }
    }

var codegenSrcDir = File("$reactAndroidBuildDir/generated/source/codegen/jni")
var codegenOutDir = File("$buildDir/codegen")
val prepareRNCodegen by
    tasks.registering(Copy::class) {
      dependsOn(":packages:react-native:ReactAndroid:generateCodegenArtifactsFromSchema")
      from(codegenSrcDir)
      from("tester/codegen")
      include("react/**/*.h", "react/**/*.cpp", "CMakeLists.txt")
      includeEmptyDirs = false
      duplicatesStrategy = DuplicatesStrategy.INCLUDE
      into(codegenOutDir)
    }

val enableHermesBuild by
    tasks.registering {
      project(":packages:react-native:ReactAndroid:hermes-engine") {
        tasks.configureEach { enabled = true }
      }
    }

val prepareHermesDependencies by
    tasks.registering {
      dependsOn(
          enableHermesBuild,
          ":packages:react-native:ReactAndroid:hermes-engine:buildHermesLibWithDebugger",
          ":packages:react-native:ReactAndroid:hermes-engine:prepareHeadersForPrefabWithDebugger",
      )
    }

val prepareNative3pDependencies by
    tasks.registering {
      dependsOn(
          prepareGflags,
          prepareGoogleTest,
          prepareNlohmannJson,
          prepareFolly,
          prepareBoringSSL,
          prepareSkiaSource,
          *prepareSkiaDependencies.toTypedArray(),
          ":packages:react-native:ReactAndroid:prepareBoost",
          ":packages:react-native:ReactAndroid:prepareDoubleConversion",
          ":packages:react-native:ReactAndroid:prepareFastFloat",
          ":packages:react-native:ReactAndroid:prepareFmt",
          ":packages:react-native:ReactAndroid:prepareGlog",
      )
    }

val prepareAllDependencies by
    tasks.registering {
      dependsOn(prepareRNCodegen, prepareHermesDependencies, prepareNative3pDependencies)
    }

fun registerFantomTesterTasks(
    variant: String,
    buildType: String,
    variantBuildDir: File,
): TaskProvider<CustomExecTask> {
  val variantBuildOutputFileTree = testerBuildOutputFileTree(variantBuildDir)
  val logSuffix = if (variant == "Dev") "" else "-${variant.lowercase()}"

  val configure =
      tasks.register<CustomExecTask>("configureFantomTester$variant") {
        dependsOn(prepareAllDependencies)
        workingDir(testerDir)
        inputs.dir(testerDir)
        inputs.property(
            "hermesSourceTag",
            providers.gradleProperty("react.internal.fantomHermesTag").orElse(""),
        )
        outputs.files(variantBuildOutputFileTree)
        commandLine(
            cmakeBinaryPath,
            // Suppress all warnings as this is the Hermes build and we can't fix them.
            "--log-level=ERROR",
            "-S",
            ".",
            "-B",
            variantBuildDir.toString(),
            "-DCMAKE_BUILD_TYPE=$buildType",
            "-DFANTOM_CODEGEN_DIR=$buildDir/codegen",
            "-DFANTOM_THIRD_PARTY_DIR=$buildDir/third-party",
            "-DFANTOM_NINJA=$cmakePath/bin/ninja",
            "-DREACT_ANDROID_DIR=$reactAndroidDir",
            "-DREACT_COMMON_DIR=$reactNativeDir/ReactCommon",
            "-DREACT_CXX_PLATFORM_DIR=$reactNativeDir/ReactCxxPlatform",
            "-DREACT_THIRD_PARTY_NDK_DIR=$reactAndroidBuildDir/third-party-ndk",
            // Tests rely on props in getRenderedOutput() in every mode.
            "-DRN_ENABLE_DEBUG_STRING_CONVERTIBLE=ON",
            "-DHERMES_V1_ENABLED=1",
        )
        standardOutputFile.set(
            project.file("$buildDir/reports/configure-fantom_tester$logSuffix.log")
        )
        errorOutputFile.set(
            project.file("$buildDir/reports/configure-fantom_tester$logSuffix.error.log")
        )
      }

  return tasks.register<CustomExecTask>("buildFantomTester$variant") {
    dependsOn(configure)
    workingDir(testerDir)
    inputs.dir(testerDir)
    inputs.files(variantBuildOutputFileTree)
    outputs.upToDateWhen { false }
    commandLine(
        cmakeBinaryPath,
        "--build",
        variantBuildDir.toString(),
        "--target",
        "fantom_tester",
        "-j",
        ndkBuildJobs,
    )
    standardOutputFile.set(project.file("$buildDir/reports/build-fantom_tester$logSuffix.log"))
    errorOutputFile.set(
        project.file("$buildDir/reports/build-fantom_tester$logSuffix.error.log")
    )
  }
}

val buildFantomTesterDev = registerFantomTesterTasks("Dev", "Debug", testerBuildDir)
val buildFantomTesterOpt = registerFantomTesterTasks("Opt", "Release", testerOptBuildDir)

// Compiles bytecode for `@fantom_mode opt` and `@fantom_js_bytecode` tests.
// It comes from the same Hermes build as the VM linked into the tester.
val copyHermesCompiler by
    tasks.registering(Copy::class) {
      dependsOn(prepareHermesDependencies)
      from("$reactAndroidDir/hermes-engine/build/hermes/bin") { include("hermesc") }
      into("$buildDir/hermesc")
    }

val buildFantomTester by
    tasks.registering {
      dependsOn(buildFantomTesterDev, buildFantomTesterOpt, copyHermesCompiler)
    }

val buildReactCommonTests by
    tasks.registering(CustomExecTask::class) {
      dependsOn("configureFantomTesterDev")
      workingDir(testerDir)
      inputs.files(testerBuildOutputFileTree)
      outputs.upToDateWhen { false }
      commandLine(
          cmakeBinaryPath,
          "--build",
          testerBuildDir.toString(),
          "--target",
          "react_common_tests",
          "-j",
          ndkBuildJobs,
      )
      standardOutputFile.set(project.file("$buildDir/reports/build-react_common_tests.log"))
      errorOutputFile.set(project.file("$buildDir/reports/build-react_common_tests.error.log"))
    }

val testReactCommon by
    tasks.registering(Exec::class) {
      dependsOn(buildReactCommonTests)
      outputs.upToDateWhen { false }
      commandLine(
          "$cmakePath/bin/ctest",
          "--test-dir",
          "$testerBuildDir/react-common-tests",
          "--output-on-failure",
          "--output-junit",
          "$reportsDir/react-common-tests.xml",
          "-j",
          ndkBuildJobs,
      )
    }
