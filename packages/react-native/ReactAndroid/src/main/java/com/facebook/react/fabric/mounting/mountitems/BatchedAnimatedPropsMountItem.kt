/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.fabric.mounting.mountitems

import android.view.View
import com.facebook.react.bridge.JavaOnlyArray
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.fabric.FabricUIManager.IS_DEVELOPMENT_ENVIRONMENT
import com.facebook.react.fabric.mounting.MountingManager
import com.facebook.react.fabric.mounting.PendingSynchronousProps
import com.facebook.react.uimanager.AnimatedTransform
import com.facebook.react.uimanager.ViewProps

/** Applies a view's typed animated props. Primitive parameters, so a call doesn't box. */
internal fun interface TypedAnimatedPropsApplier {
  /** Returns false when the caller should apply the view's props through the props map path. */
  fun apply(
      viewTag: Int,
      hasOpacity: Boolean,
      opacity: Double,
      transform: AnimatedTransform?,
  ): Boolean
}

internal class BatchedAnimatedPropsMountItem(
    private val intBuffer: IntArray,
    private val doubleBuffer: DoubleArray,
    private val rawPropsBuffer: Array<Any?>,
    private val pendingProps: PendingSynchronousProps,
) : MountItem {

  // Result of the last successful [scanTyped].
  private var scannedIntEnd = 0
  private var scannedDoubleEnd = 0
  private var scannedHasOpacity = false
  private var scannedOpacity = 0.0
  private var scannedHasTransform = false
  private val scannedTransform = AnimatedTransform()

  override fun execute(mountingManager: MountingManager) {
    val typedApplier = TypedAnimatedPropsApplier { viewTag, hasOpacity, opacity, transform ->
      // Props pending for the view must be merged with this update, which the props path does.
      if (pendingProps.hasPending(viewTag)) {
        return@TypedAnimatedPropsApplier false
      }
      try {
        mountingManager.updateAnimatedPropsTyped(viewTag, hasOpacity, opacity, transform)
      } catch (ex: Exception) {
        // Match SynchronousMountItem's handling of view-manager failures. Report the view as
        // handled: it may be partly updated, so applying it again through props is no better.
        true
      }
    }
    decode(typedApplier) { viewTag, props ->
      try {
        val effectiveProps =
            if (pendingProps.hasPending(viewTag) && mountingManager.getViewExists(viewTag)) {
              pendingProps.takeMergedWith(viewTag, props)
            } else {
              props
            }
        if (!mountingManager.updateAnimatedPropsSynchronously(viewTag, effectiveProps)) {
          pendingProps.add(viewTag, props)
        }
      } catch (ex: Exception) {
        // Match SynchronousMountItem's handling of view-manager failures.
      }
    }
  }

  /**
   * Reads one view, starting after its tag, when its commands are only opacity and plain number
   * transform operations. Returns false, without consuming anything, when the view has any other
   * command, so the caller decodes it as props.
   *
   * Views whose manager the typed path doesn't cover are scanned and then decoded as props; the
   * scan only reads the buffers.
   */
  private fun scanTyped(intStart: Int, doubleStart: Int): Boolean {
    var intIdx = intStart
    var doubleIdx = doubleStart
    scannedHasOpacity = false
    scannedHasTransform = false
    while (true) {
      when (intBuffer[intIdx++]) {
        CMD_END_OF_VIEW -> break
        CMD_OPACITY -> {
          scannedHasOpacity = true
          scannedOpacity = doubleBuffer[doubleIdx++]
        }
        CMD_START_OF_TRANSFORM -> {
          // A later transform replaces an earlier one, as it does in the props map.
          scannedHasTransform = true
          scannedTransform.clear()
          while (true) {
            val transformCmd = intBuffer[intIdx++]
            if (transformCmd == CMD_END_OF_TRANSFORM) {
              break
            }
            val op =
                when (transformCmd) {
                  CMD_TRANSLATE_X,
                  CMD_TRANSLATE_Y -> {
                    if (intBuffer[intIdx++] != CMD_UNIT_PX) {
                      return false
                    }
                    if (transformCmd == CMD_TRANSLATE_X) AnimatedTransform.TRANSLATE_X
                    else AnimatedTransform.TRANSLATE_Y
                  }
                  CMD_SCALE -> AnimatedTransform.SCALE
                  CMD_SCALE_X -> AnimatedTransform.SCALE_X
                  CMD_SCALE_Y -> AnimatedTransform.SCALE_Y
                  CMD_ROTATE -> AnimatedTransform.ROTATE
                  CMD_ROTATE_X -> AnimatedTransform.ROTATE_X
                  CMD_ROTATE_Y -> AnimatedTransform.ROTATE_Y
                  CMD_ROTATE_Z -> AnimatedTransform.ROTATE_Z
                  CMD_PERSPECTIVE -> AnimatedTransform.PERSPECTIVE
                  else -> return false
                }
            scannedTransform.add(op, doubleBuffer[doubleIdx++])
          }
        }
        else -> return false
      }
    }
    scannedIntEnd = intIdx
    scannedDoubleEnd = doubleIdx
    return true
  }

  internal fun decode(apply: (Int, ReadableMap) -> Unit) {
    decode(null, apply)
  }

  internal fun decode(
      typedApplier: TypedAnimatedPropsApplier?,
      apply: (Int, ReadableMap) -> Unit,
  ) {
    var intIdx = 0
    var doubleIdx = 0
    var rawIdx = 0
    while (intIdx < intBuffer.size) {
      val command = intBuffer[intIdx++]
      require(command == CMD_START_OF_VIEW) { "Expected start of animated view, got $command" }
      val viewTag = intBuffer[intIdx++]

      if (intBuffer[intIdx] == CMD_RAW_PROPS) {
        require(intBuffer[intIdx + 1] == CMD_END_OF_VIEW) { "Raw props must be the whole view" }
        intIdx += 2
        apply(viewTag, rawPropsBuffer[rawIdx++] as ReadableMap)
        continue
      }

      if (
          typedApplier != null &&
              scanTyped(intIdx, doubleIdx) &&
              typedApplier.apply(
                  viewTag,
                  scannedHasOpacity,
                  scannedOpacity,
                  if (scannedHasTransform) scannedTransform else null,
              )
      ) {
        intIdx = scannedIntEnd
        doubleIdx = scannedDoubleEnd
        continue
      }

      val props = JavaOnlyMap()
      while (true) {
        val cmd = intBuffer[intIdx++]
        if (cmd == CMD_END_OF_VIEW) {
          break
        }

        when (cmd) {
          CMD_OPACITY,
          CMD_ELEVATION,
          CMD_Z_INDEX,
          CMD_SHADOW_OPACITY,
          CMD_SHADOW_RADIUS,
          CMD_OUTLINE_OFFSET,
          CMD_OUTLINE_WIDTH -> props.putDouble(commandToString(cmd), doubleBuffer[doubleIdx++])
          CMD_BACKGROUND_COLOR,
          CMD_COLOR,
          CMD_TINT_COLOR,
          CMD_PLACEHOLDER_TEXT_COLOR,
          CMD_SHADOW_COLOR,
          CMD_BORDER_COLOR,
          CMD_BORDER_TOP_COLOR,
          CMD_BORDER_BOTTOM_COLOR,
          CMD_BORDER_LEFT_COLOR,
          CMD_BORDER_RIGHT_COLOR,
          CMD_BORDER_START_COLOR,
          CMD_BORDER_END_COLOR,
          CMD_BORDER_BLOCK_COLOR,
          CMD_BORDER_BLOCK_START_COLOR,
          CMD_BORDER_BLOCK_END_COLOR,
          CMD_OUTLINE_COLOR -> props.putInt(commandToString(cmd), intBuffer[intIdx++])
          CMD_BORDER_RADIUS,
          CMD_BORDER_TOP_LEFT_RADIUS,
          CMD_BORDER_TOP_RIGHT_RADIUS,
          CMD_BORDER_TOP_START_RADIUS,
          CMD_BORDER_TOP_END_RADIUS,
          CMD_BORDER_BOTTOM_LEFT_RADIUS,
          CMD_BORDER_BOTTOM_RIGHT_RADIUS,
          CMD_BORDER_BOTTOM_START_RADIUS,
          CMD_BORDER_BOTTOM_END_RADIUS,
          CMD_BORDER_START_START_RADIUS,
          CMD_BORDER_START_END_RADIUS,
          CMD_BORDER_END_START_RADIUS,
          CMD_BORDER_END_END_RADIUS ->
              putLength(
                  props,
                  commandToString(cmd),
                  intBuffer[intIdx++],
                  doubleBuffer[doubleIdx++],
              )
          CMD_START_OF_TRANSFORM -> {
            val transform = JavaOnlyArray()
            while (true) {
              val transformCmd = intBuffer[intIdx++]
              if (transformCmd == CMD_END_OF_TRANSFORM) {
                break
              }
              val name = transformCommandToString(transformCmd)
              val entry = JavaOnlyMap()
              when (transformCmd) {
                CMD_TRANSLATE_X,
                CMD_TRANSLATE_Y ->
                    putLength(entry, name, intBuffer[intIdx++], doubleBuffer[doubleIdx++])
                CMD_MATRIX -> {
                  val matrix = JavaOnlyArray()
                  repeat(16) { matrix.pushDouble(doubleBuffer[doubleIdx++]) }
                  entry.putArray(name, matrix)
                }
                // Angles are in radians.
                else -> entry.putDouble(name, doubleBuffer[doubleIdx++])
              }
              transform.pushMap(entry)
            }
            props.putArray(ViewProps.TRANSFORM, transform)
          }
          else -> error("Unknown animated prop command: $cmd")
        }
      }

      apply(viewTag, props)
    }
    require(doubleIdx == doubleBuffer.size && rawIdx == rawPropsBuffer.size) {
      "Unused values in animated props buffer"
    }
  }

  override fun toString(): String {
    if (!IS_DEVELOPMENT_ENVIRONMENT) return "BATCHED UPDATE PROPS <hidden>"
    val updates = mutableListOf<String>()
    decode { tag, props -> updates.add("[$tag]: ${props.toHashMap()}") }
    return "BATCHED UPDATE PROPS ${updates.joinToString()}"
  }

  override fun getSurfaceId(): Int = View.NO_ID

  companion object {
    // Keep command values in sync with AnimatedPropBufferEncoder.cpp.
    private const val CMD_START_OF_VIEW = 1
    private const val CMD_START_OF_TRANSFORM = 2
    private const val CMD_END_OF_TRANSFORM = 3
    private const val CMD_END_OF_VIEW = 4
    private const val CMD_RAW_PROPS = 5
    private const val CMD_OPACITY = 10
    private const val CMD_ELEVATION = 11
    private const val CMD_Z_INDEX = 12
    private const val CMD_SHADOW_OPACITY = 13
    private const val CMD_SHADOW_RADIUS = 14
    private const val CMD_BACKGROUND_COLOR = 15
    private const val CMD_COLOR = 16
    private const val CMD_TINT_COLOR = 17
    private const val CMD_PLACEHOLDER_TEXT_COLOR = 18
    private const val CMD_SHADOW_COLOR = 19
    private const val CMD_BORDER_RADIUS = 20
    private const val CMD_BORDER_TOP_LEFT_RADIUS = 21
    private const val CMD_BORDER_TOP_RIGHT_RADIUS = 22
    private const val CMD_BORDER_TOP_START_RADIUS = 23
    private const val CMD_BORDER_TOP_END_RADIUS = 24
    private const val CMD_BORDER_BOTTOM_LEFT_RADIUS = 25
    private const val CMD_BORDER_BOTTOM_RIGHT_RADIUS = 26
    private const val CMD_BORDER_BOTTOM_START_RADIUS = 27
    private const val CMD_BORDER_BOTTOM_END_RADIUS = 28
    private const val CMD_BORDER_START_START_RADIUS = 29
    private const val CMD_BORDER_START_END_RADIUS = 30
    private const val CMD_BORDER_END_START_RADIUS = 31
    private const val CMD_BORDER_END_END_RADIUS = 32
    private const val CMD_BORDER_COLOR = 40
    private const val CMD_BORDER_TOP_COLOR = 41
    private const val CMD_BORDER_BOTTOM_COLOR = 42
    private const val CMD_BORDER_LEFT_COLOR = 43
    private const val CMD_BORDER_RIGHT_COLOR = 44
    private const val CMD_BORDER_START_COLOR = 45
    private const val CMD_BORDER_END_COLOR = 46
    private const val CMD_BORDER_BLOCK_COLOR = 47
    private const val CMD_BORDER_BLOCK_START_COLOR = 48
    private const val CMD_BORDER_BLOCK_END_COLOR = 49
    private const val CMD_OUTLINE_COLOR = 50
    private const val CMD_OUTLINE_OFFSET = 51
    private const val CMD_OUTLINE_WIDTH = 52
    private const val CMD_TRANSLATE_X = 100
    private const val CMD_TRANSLATE_Y = 101
    private const val CMD_SCALE = 102
    private const val CMD_SCALE_X = 103
    private const val CMD_SCALE_Y = 104
    private const val CMD_ROTATE = 105
    private const val CMD_ROTATE_X = 106
    private const val CMD_ROTATE_Y = 107
    private const val CMD_ROTATE_Z = 108
    private const val CMD_SKEW_X = 109
    private const val CMD_SKEW_Y = 110
    private const val CMD_MATRIX = 111
    private const val CMD_PERSPECTIVE = 112
    private const val CMD_UNIT_PX = 202
    private const val CMD_UNIT_PERCENT = 203

    private fun putLength(map: JavaOnlyMap, name: String, unit: Int, value: Double) =
        when (unit) {
          CMD_UNIT_PX -> map.putDouble(name, value)
          CMD_UNIT_PERCENT -> map.putString(name, "$value%")
          else -> error("Unknown length unit: $unit")
        }

    private fun commandToString(command: Int): String =
        when (command) {
          CMD_OPACITY -> ViewProps.OPACITY
          CMD_ELEVATION -> ViewProps.ELEVATION
          CMD_Z_INDEX -> ViewProps.Z_INDEX
          CMD_SHADOW_OPACITY -> "shadowOpacity"
          CMD_SHADOW_RADIUS -> "shadowRadius"
          CMD_BACKGROUND_COLOR -> ViewProps.BACKGROUND_COLOR
          CMD_COLOR -> ViewProps.COLOR
          CMD_TINT_COLOR -> "tintColor"
          CMD_PLACEHOLDER_TEXT_COLOR -> "placeholderTextColor"
          CMD_SHADOW_COLOR -> ViewProps.SHADOW_COLOR
          CMD_BORDER_RADIUS -> ViewProps.BORDER_RADIUS
          CMD_BORDER_TOP_LEFT_RADIUS -> ViewProps.BORDER_TOP_LEFT_RADIUS
          CMD_BORDER_TOP_RIGHT_RADIUS -> ViewProps.BORDER_TOP_RIGHT_RADIUS
          CMD_BORDER_TOP_START_RADIUS -> ViewProps.BORDER_TOP_START_RADIUS
          CMD_BORDER_TOP_END_RADIUS -> ViewProps.BORDER_TOP_END_RADIUS
          CMD_BORDER_BOTTOM_LEFT_RADIUS -> ViewProps.BORDER_BOTTOM_LEFT_RADIUS
          CMD_BORDER_BOTTOM_RIGHT_RADIUS -> ViewProps.BORDER_BOTTOM_RIGHT_RADIUS
          CMD_BORDER_BOTTOM_START_RADIUS -> ViewProps.BORDER_BOTTOM_START_RADIUS
          CMD_BORDER_BOTTOM_END_RADIUS -> ViewProps.BORDER_BOTTOM_END_RADIUS
          CMD_BORDER_START_START_RADIUS -> ViewProps.BORDER_START_START_RADIUS
          CMD_BORDER_START_END_RADIUS -> ViewProps.BORDER_START_END_RADIUS
          CMD_BORDER_END_START_RADIUS -> ViewProps.BORDER_END_START_RADIUS
          CMD_BORDER_END_END_RADIUS -> ViewProps.BORDER_END_END_RADIUS
          CMD_BORDER_COLOR -> ViewProps.BORDER_COLOR
          CMD_BORDER_TOP_COLOR -> ViewProps.BORDER_TOP_COLOR
          CMD_BORDER_BOTTOM_COLOR -> ViewProps.BORDER_BOTTOM_COLOR
          CMD_BORDER_LEFT_COLOR -> ViewProps.BORDER_LEFT_COLOR
          CMD_BORDER_RIGHT_COLOR -> ViewProps.BORDER_RIGHT_COLOR
          CMD_BORDER_START_COLOR -> ViewProps.BORDER_START_COLOR
          CMD_BORDER_END_COLOR -> ViewProps.BORDER_END_COLOR
          CMD_BORDER_BLOCK_COLOR -> ViewProps.BORDER_BLOCK_COLOR
          CMD_BORDER_BLOCK_START_COLOR -> ViewProps.BORDER_BLOCK_START_COLOR
          CMD_BORDER_BLOCK_END_COLOR -> ViewProps.BORDER_BLOCK_END_COLOR
          CMD_OUTLINE_COLOR -> ViewProps.OUTLINE_COLOR
          CMD_OUTLINE_OFFSET -> ViewProps.OUTLINE_OFFSET
          CMD_OUTLINE_WIDTH -> ViewProps.OUTLINE_WIDTH
          else -> error("Unknown animated prop command: $command")
        }

    private fun transformCommandToString(command: Int): String =
        when (command) {
          CMD_TRANSLATE_X -> ViewProps.TRANSLATE_X
          CMD_TRANSLATE_Y -> ViewProps.TRANSLATE_Y
          CMD_SCALE -> "scale"
          CMD_SCALE_X -> ViewProps.SCALE_X
          CMD_SCALE_Y -> ViewProps.SCALE_Y
          CMD_ROTATE -> "rotate"
          CMD_ROTATE_X -> "rotateX"
          CMD_ROTATE_Y -> "rotateY"
          CMD_ROTATE_Z -> "rotateZ"
          CMD_SKEW_X -> "skewX"
          CMD_SKEW_Y -> "skewY"
          CMD_MATRIX -> "matrix"
          CMD_PERSPECTIVE -> "perspective"
          else -> error("Unknown animated prop command: $command")
        }
  }
}
