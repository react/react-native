/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.textinput

import com.facebook.react.bridge.Arguments
import com.facebook.react.bridge.WritableMap
import com.facebook.react.uimanager.events.Event

/** Event emitted by EditText when the user pastes or a keyboard inserts content. */
internal class ReactTextInputPasteEvent(
    surfaceId: Int,
    viewId: Int,
    private val text: String?,
    private val files: List<PastedFile>,
) : Event<ReactTextInputPasteEvent>(surfaceId, viewId) {

  internal data class PastedFile(
      val blobId: String,
      val size: Long,
      val type: String,
      val name: String,
      val lastModified: Double,
  )

  override fun getEventName(): String = EVENT_NAME

  override fun canCoalesce(): Boolean = false

  protected override fun getEventData(): WritableMap {
    val types = Arguments.createArray()
    if (text != null) {
      types.pushString("text/plain")
    }
    if (files.isNotEmpty()) {
      types.pushString("Files")
    }

    val filesArray = Arguments.createArray()
    for (file in files) {
      filesArray.pushMap(
          Arguments.createMap().apply {
            putString("blobId", file.blobId)
            putInt("offset", 0)
            // A file that is too large to read can be larger than an Int.
            putDouble("size", file.size.toDouble())
            putString("type", file.type)
            putString("name", file.name)
            putDouble("lastModified", file.lastModified)
          }
      )
    }

    val clipboardData =
        Arguments.createMap().apply {
          putArray("types", types)
          if (text != null) {
            putString("text", text)
          }
          putArray("files", filesArray)
        }
    return Arguments.createMap().apply {
      putInt("target", viewTag)
      putMap("clipboardData", clipboardData)
    }
  }

  companion object {
    const val EVENT_NAME: String = "topPaste"
  }
}
