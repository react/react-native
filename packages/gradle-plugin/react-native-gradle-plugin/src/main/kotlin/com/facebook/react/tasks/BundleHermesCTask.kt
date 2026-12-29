/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.tasks

import com.facebook.react.utils.Os.cliPath
import com.facebook.react.utils.detectOSAwareHermesCommand
import com.facebook.react.utils.moveTo
import com.facebook.react.utils.windowsAwareCommandLine
import java.io.File
import javax.inject.Inject
import org.gradle.api.DefaultTask
import org.gradle.api.file.ConfigurableFileTree
import org.gradle.api.file.DirectoryProperty
import org.gradle.api.file.RegularFileProperty
import org.gradle.api.provider.ListProperty
import org.gradle.api.provider.Property
import org.gradle.api.tasks.*
import org.gradle.process.ExecOperations
import org.gradle.workers.WorkAction
import org.gradle.workers.WorkParameters
import org.gradle.workers.WorkerExecutor

@UntrackedTask(because = "Gradle can't replicate Metro's cache invalidation")
abstract class BundleHermesCTask : DefaultTask() {

  init {
    group = "react"
  }

  @get:Inject abstract val workerExecutor: WorkerExecutor

  @get:Internal abstract val root: DirectoryProperty

  @get:InputFiles
  val sources: ConfigurableFileTree =
      project.fileTree(root) { fileTree ->
        fileTree.include("**/*.js")
        fileTree.include("**/*.jsx")
        fileTree.include("**/*.ts")
        fileTree.include("**/*.tsx")
        fileTree.exclude("**/android/**/*")
        fileTree.exclude("**/ios/**/*")
        fileTree.exclude("**/build/**/*")
        fileTree.exclude("**/node_modules/**/*")
      }

  @get:Input abstract val nodeExecutableAndArgs: ListProperty<String>

  @get:InputFile abstract val cliFile: RegularFileProperty

  @get:Internal abstract val reactNativeDir: DirectoryProperty

  @get:Input abstract val bundleCommand: Property<String>

  @get:InputFile abstract val entryFile: RegularFileProperty

  @get:InputFile @get:Optional abstract val bundleConfig: RegularFileProperty

  @get:Input abstract val bundleAssetName: Property<String>

  @get:Input abstract val minifyEnabled: Property<Boolean>

  @get:Input abstract val hermesEnabled: Property<Boolean>

  @get:Input abstract val devEnabled: Property<Boolean>

  @get:Input abstract val resetMetroCacheBeforeBundling: Property<Boolean>

  @get:Input abstract val extraPackagerArgs: ListProperty<String>

  @get:Input abstract val hermesCommand: Property<String>

  @get:Input abstract val hermesFlags: ListProperty<String>

  @get:OutputDirectory abstract val jsBundleDir: DirectoryProperty

  @get:OutputDirectory abstract val resourcesDir: DirectoryProperty

  @get:OutputDirectory abstract val jsIntermediateSourceMapsDir: RegularFileProperty

  @get:OutputDirectory abstract val jsSourceMapsDir: DirectoryProperty

  @TaskAction
  fun run() {
    jsBundleDir.get().asFile.mkdirs()
    resourcesDir.get().asFile.mkdirs()
    jsIntermediateSourceMapsDir.get().asFile.mkdirs()
    jsSourceMapsDir.get().asFile.mkdirs()
    val bundleAssetFilename = bundleAssetName.get()

    val bundleFile = File(jsBundleDir.get().asFile, bundleAssetFilename)
    val packagerSourceMap = resolvePackagerSourceMapFile(bundleAssetFilename)

    // Release the project lock while the external commands run.
    workerExecutor.noIsolation().submit(BundleHermesWorkAction::class.java) { work ->
      work.root.set(root)
      work.bundleCommand.set(getBundleCommand(bundleFile, packagerSourceMap))
      work.bundleFile.set(bundleFile)

      if (hermesEnabled.get()) {
        val bytecodeFile = File("${bundleFile}.hbc")
        work.hermesCommand.set(hermesCommand)
        work.hermesFlags.set(hermesFlags)
        work.bytecodeFile.set(bytecodeFile)

        if (hermesFlags.get().contains("-output-source-map")) {
          val compilerSourceMap = resolveCompilerSourceMap(bundleAssetFilename)
          val composeScriptFile =
              File(reactNativeDir.get().asFile, "scripts/compose-source-maps.js")
          work.hermesTempSourceMap.set(File("$bytecodeFile.map"))
          work.compilerSourceMap.set(compilerSourceMap)
          work.composeCommand.set(
              getComposeSourceMapsCommand(
                  composeScriptFile,
                  packagerSourceMap,
                  compilerSourceMap,
                  resolveOutputSourceMap(bundleAssetFilename),
              )
          )
        }
      }
    }
  }

  internal fun resolvePackagerSourceMapFile(bundleAssetName: String) =
      if (hermesEnabled.get()) {
        File(jsIntermediateSourceMapsDir.get().asFile, "$bundleAssetName.packager.map")
      } else {
        resolveOutputSourceMap(bundleAssetName)
      }

  internal fun resolveOutputSourceMap(bundleAssetName: String) =
      File(jsSourceMapsDir.get().asFile, "$bundleAssetName.map")

  internal fun resolveCompilerSourceMap(bundleAssetName: String) =
      File(jsIntermediateSourceMapsDir.get().asFile, "$bundleAssetName.compiler.map")

  internal fun getBundleCommand(bundleFile: File, sourceMapFile: File): List<Any> {
    val rootFile = root.get().asFile
    val commandLine =
        mutableListOf<String>().apply {
          addAll(nodeExecutableAndArgs.get())
          add(cliFile.get().asFile.cliPath(rootFile))
          add(bundleCommand.get())
          add("--platform")
          add("android")
          add("--dev")
          add(devEnabled.get().toString())
          if (resetMetroCacheBeforeBundling.get()) {
            add("--reset-cache")
          }
          add("--entry-file")
          add(entryFile.get().asFile.cliPath(rootFile))
          add("--bundle-output")
          add(bundleFile.cliPath(rootFile))
          add("--assets-dest")
          add(resourcesDir.get().asFile.cliPath(rootFile))
          add("--sourcemap-output")
          add(sourceMapFile.cliPath(rootFile))
          if (bundleConfig.isPresent) {
            add("--config")
            add(bundleConfig.get().asFile.cliPath(rootFile))
          }
          add("--minify")
          add(minifyEnabled.get().toString())
          addAll(extraPackagerArgs.get())
          add("--verbose")
        }
    return windowsAwareCommandLine(commandLine)
  }

  internal fun getHermescCommand(
      hermesCommand: String,
      bytecodeFile: File,
      bundleFile: File,
  ): List<Any> =
      buildHermescCommand(
          root.get().asFile,
          hermesCommand,
          bytecodeFile,
          bundleFile,
          hermesFlags.get(),
      )

  internal fun getComposeSourceMapsCommand(
      composeScript: File,
      packagerSourceMap: File,
      compilerSourceMap: File,
      outputSourceMap: File,
  ): List<Any> {
    val rootFile = root.get().asFile
    return windowsAwareCommandLine(
        *nodeExecutableAndArgs.get().toTypedArray(),
        composeScript.cliPath(rootFile),
        packagerSourceMap.cliPath(rootFile),
        compilerSourceMap.cliPath(rootFile),
        "-o",
        outputSourceMap.cliPath(rootFile),
    )
  }
}

private fun buildHermescCommand(
    root: File,
    hermesCommand: String,
    bytecodeFile: File,
    bundleFile: File,
    hermesFlags: List<String>,
): List<Any> =
    windowsAwareCommandLine(
        hermesCommand,
        "-w",
        "-emit-binary",
        "-max-diagnostic-width=80",
        "-out",
        bytecodeFile.cliPath(root),
        bundleFile.cliPath(root),
        *hermesFlags.toTypedArray(),
    )

internal abstract class BundleHermesWorkAction : WorkAction<BundleHermesWorkAction.Parameters> {
  interface Parameters : WorkParameters {
    val root: DirectoryProperty
    val bundleCommand: ListProperty<Any>
    val bundleFile: RegularFileProperty
    val hermesCommand: Property<String>
    val hermesFlags: ListProperty<String>
    val bytecodeFile: RegularFileProperty
    val composeCommand: ListProperty<Any>
    val hermesTempSourceMap: RegularFileProperty
    val compilerSourceMap: RegularFileProperty
  }

  @get:Inject abstract val execOperations: ExecOperations

  override fun execute() {
    runCommand(parameters.bundleCommand.get())
    val configuredHermesCommand = parameters.hermesCommand.orNull ?: return
    val root = parameters.root.get().asFile
    val bytecodeFile = parameters.bytecodeFile.get().asFile
    val bundleFile = parameters.bundleFile.get().asFile

    val hermesCommand = detectOSAwareHermesCommand(root, configuredHermesCommand)
    runCommand(
        buildHermescCommand(
            root,
            hermesCommand,
            bytecodeFile,
            bundleFile,
            parameters.hermesFlags.get(),
        )
    )
    bytecodeFile.moveTo(bundleFile)

    val composeCommand = parameters.composeCommand.getOrElse(emptyList())
    if (composeCommand.isNotEmpty()) {
      parameters.hermesTempSourceMap.get().asFile.moveTo(parameters.compilerSourceMap.get().asFile)
      runCommand(composeCommand)
    }
  }

  private fun runCommand(command: List<Any>) {
    execOperations.exec { exec ->
      exec.workingDir(parameters.root.get().asFile)
      exec.commandLine(command)
    }
  }
}
