/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.textinput

import android.text.Editable
import android.text.TextWatcher
import com.facebook.react.bridge.ReactContext
import com.facebook.react.bridge.WritableMap
import com.facebook.react.bridge.WritableNativeMap
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.uimanager.StateWrapper
import com.facebook.react.uimanager.UIManagerHelper
import com.facebook.react.uimanager.events.EventDispatcher

@OptIn(UnstableReactNativeAPI::class)
internal class ReactTextInputTextWatcher(
    reactContext: ReactContext,
    private val editText: ReactEditText,
) : TextWatcher {
  private val eventDispatcher: EventDispatcher? = UIManagerHelper.getEventDispatcher(reactContext)
  private val surfaceId = UIManagerHelper.getSurfaceId(reactContext)
  private var previousText: String? = null

  override fun beforeTextChanged(s: CharSequence, start: Int, count: Int, after: Int) {
    // Incoming charSequence gets mutated before onTextChanged() is invoked
    previousText = s.toString()
  }

  override fun onTextChanged(s: CharSequence, start: Int, before: Int, count: Int) {
    if (editText.disableTextDiffing) {
      return
    }

    // Rearranging the text (i.e. changing between singleline and multiline attributes) can
    // also trigger onTextChanged, call the event in JS only when the text actually changed
    if (count == 0 && before == 0) {
      return
    }

    val newText = s.toString().substring(start, start + count)
    val oldText = checkNotNull(previousText).substring(start, start + before)
    // Don't send same text changes
    if (count == before && newText == oldText) {
      return
    }

    val stateWrapper = editText.stateWrapper

    if (stateWrapper != null) {
      val newStateData: WritableMap = WritableNativeMap()
      newStateData.putInt("mostRecentEventCount", editText.incrementAndGetEventCounter())
      newStateData.putInt("opaqueCacheId", editText.id)
      // Committing the state synchronously re-measures and re-lays out the input (and anything
      // depending on its size) before the current frame is drawn, so the view's size and its
      // text never disagree for a frame (e.g. when a multiline input gains or loses a line).
      stateWrapper.updateState(newStateData, StateWrapper.UpdateMode.unstable_Immediate)
    }

    // The event that contains the event counter and updates it must be sent first.
    eventDispatcher?.dispatchEvent(
        ReactTextChangedEvent(
            surfaceId,
            editText.id,
            s.toString(),
            editText.incrementAndGetEventCounter(),
            editText.selectionStart,
            editText.selectionEnd,
        ),
    )
  }

  override fun afterTextChanged(s: Editable) = Unit
}
