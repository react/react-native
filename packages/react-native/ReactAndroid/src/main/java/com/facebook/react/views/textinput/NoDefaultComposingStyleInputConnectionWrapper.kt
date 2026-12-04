/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.textinput

import android.os.Build
import android.text.Spannable
import android.text.SpannableString
import android.text.Spanned
import android.text.style.CharacterStyle
import android.view.inputmethod.InputConnection
import android.view.inputmethod.InputConnectionWrapper
import android.view.inputmethod.TextAttribute
import androidx.annotation.RequiresApi

/**
 * Keeps [android.view.inputmethod.BaseInputConnection] from applying the theme's default composing
 * style (`android:candidatesTextStyleSpans`, an underline by default) to composing text. Styling
 * supplied by the IME is kept.
 */
internal class NoDefaultComposingStyleInputConnectionWrapper(
    target: InputConnection,
    private val editText: ReactEditText,
) : InputConnectionWrapper(target, false) {

  override fun setComposingText(text: CharSequence, newCursorPosition: Int): Boolean =
      super.setComposingText(asSpannable(text), newCursorPosition)

  @RequiresApi(Build.VERSION_CODES.TIRAMISU)
  override fun setComposingText(
      text: CharSequence,
      newCursorPosition: Int,
      textAttribute: TextAttribute?,
  ): Boolean = super.setComposingText(asSpannable(text), newCursorPosition, textAttribute)

  override fun setComposingRegion(start: Int, end: Int): Boolean {
    val consumed = super.setComposingRegion(start, end)
    removeDefaultComposingStyle()
    return consumed
  }

  @RequiresApi(Build.VERSION_CODES.TIRAMISU)
  override fun setComposingRegion(start: Int, end: Int, textAttribute: TextAttribute?): Boolean {
    val consumed = super.setComposingRegion(start, end, textAttribute)
    removeDefaultComposingStyle()
    return consumed
  }

  // The default style is only added to composing text that is not already Spannable.
  private fun asSpannable(text: CharSequence): CharSequence =
      text as? Spannable ?: SpannableString(text)

  // setComposingRegion clears every composing span and then applies only the default style, so any
  // composing CharacterStyle left in the region is the default one.
  private fun removeDefaultComposingStyle() {
    val text = editText.text ?: return
    for (span in text.getSpans(0, text.length, CharacterStyle::class.java)) {
      if ((text.getSpanFlags(span) and Spanned.SPAN_COMPOSING) != 0) {
        text.removeSpan(span)
      }
    }
  }
}
