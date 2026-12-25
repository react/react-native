/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.text

import android.graphics.Rect
import android.os.Build
import android.os.Bundle
import android.text.Layout
import android.text.Spanned
import android.text.style.ClickableSpan
import android.view.View
import android.view.accessibility.AccessibilityEvent
import android.view.accessibility.AccessibilityNodeInfo
import android.view.accessibility.AccessibilityNodeProvider
import android.widget.TextView
import androidx.annotation.RequiresApi
import androidx.core.view.ViewCompat
import androidx.core.view.accessibility.AccessibilityNodeInfoCompat
import androidx.core.view.accessibility.AccessibilityNodeProviderCompat
import com.facebook.react.R
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.uimanager.ReactAccessibilityDelegate
import com.facebook.react.views.text.internal.span.ReactClickableSpan
import com.facebook.react.views.text.internal.span.ReactLinkSpan
import com.facebook.react.views.text.internal.span.ReactSpan
import java.text.BreakIterator

@OptIn(UnstableReactNativeAPI::class)
internal class ReactTextViewAccessibilityDelegate(
    view: View,
    originalFocus: Boolean,
    originalImportantForAccessibility: Int,
) : ReactAccessibilityDelegate(view, originalFocus, originalImportantForAccessibility) {
  private var accessibilityLinks: AccessibilityLinks? = null
  private var characterLocationProvider: AccessibilityNodeProviderCompat? = null
  private var textTraversal: TextTraversal? = null

  init {
    accessibilityLinks = hostView.getTag(R.id.accessibility_links) as AccessibilityLinks?
  }

  companion object {
    fun setDelegate(view: View, originalFocus: Boolean, originalImportantForAccessibility: Int) {
      // if a view already has an accessibility delegate, replacing it could cause
      // problems,so leave it alone.
      if (
          !ViewCompat.hasAccessibilityDelegate(view) &&
              (view.getTag(R.id.accessibility_role) != null ||
                  view.getTag(R.id.accessibility_state) != null ||
                  view.getTag(R.id.accessibility_actions) != null ||
                  view.getTag(R.id.react_test_id) != null ||
                  view.getTag(R.id.accessibility_collection_item) != null ||
                  view.getTag(R.id.accessibility_links) != null ||
                  view.getTag(R.id.role) != null)
      ) {
        ViewCompat.setAccessibilityDelegate(
            view,
            ReactTextViewAccessibilityDelegate(
                view,
                originalFocus,
                originalImportantForAccessibility,
            ),
        )
      }
    }

    private fun resetDelegate(
        view: View,
        originalFocus: Boolean,
        originalImportantForAccessibility: Int,
    ) {
      ViewCompat.setAccessibilityDelegate(
          view,
          ReactTextViewAccessibilityDelegate(
              view,
              originalFocus,
              originalImportantForAccessibility,
          ),
      )
    }

    /**
     * Stores the links among the clickable spans of [text] in a view tag and resets the
     * accessibility delegate so that these can be picked up by the accessibility system. A view
     * that already has this delegate keeps it when the text has no links, before or after the
     * update, as the delegate only reads the links when it's created.
     */
    fun updateAccessibilityLinks(view: View, text: Spanned) {
      val accessibilityLinks = AccessibilityLinks(text)
      val hadLinks = view.getTag(R.id.accessibility_links) != null
      view.setTag(
          R.id.accessibility_links,
          if (accessibilityLinks.size() > 0) accessibilityLinks else null,
      )
      if (
          accessibilityLinks.size() == 0 &&
              !hadLinks &&
              ViewCompat.getAccessibilityDelegate(view) is ReactTextViewAccessibilityDelegate
      ) {
        // Like setting the delegate through ViewCompat, which makes an "auto" view important.
        if (view.importantForAccessibility == View.IMPORTANT_FOR_ACCESSIBILITY_AUTO) {
          view.importantForAccessibility = View.IMPORTANT_FOR_ACCESSIBILITY_YES
        }
        return
      }
      resetDelegate(view, view.isFocusable, view.importantForAccessibility)
    }
  }

  override fun onVirtualViewKeyboardFocusChanged(virtualViewId: Int, hasFocus: Boolean) {
    if (accessibilityLinks == null) {
      return
    }

    val link = accessibilityLinks?.getLinkById(virtualViewId) ?: return

    val span = getLinkSpan(link) ?: return

    if (span is ReactClickableSpan && hostView is TextView) {
      span.isKeyboardFocused = hasFocus
      span.focusBgColor = hostView.highlightColor
      hostView.invalidate()
    } else if (hostView is PreparedLayoutTextView) {
      if (hasFocus) {
        hostView.setSelection(link.start, link.end)
      } else {
        hostView.clearSelection()
      }
    }
  }

  override fun onPerformActionForVirtualView(
      virtualViewId: Int,
      action: Int,
      arguments: Bundle?,
  ): Boolean {
    if (accessibilityLinks == null) {
      return false
    }

    val link = accessibilityLinks?.getLinkById(virtualViewId) ?: return false

    val span = getLinkSpan(link) ?: return false

    if (action == AccessibilityNodeInfoCompat.ACTION_CLICK) {
      span.onClick(hostView)
      return true
    }

    return false
  }

  override fun getVisibleVirtualViews(virtualViewIds: MutableList<Int>) {
    val accessibilityLinks = accessibilityLinks ?: return

    for (i in 0 until accessibilityLinks.size()) {
      virtualViewIds.add(i)
    }
  }

  override fun getVirtualViewAt(x: Float, y: Float): Int {
    val accessibilityLinks = accessibilityLinks ?: return INVALID_ID
    if (
        accessibilityLinks.size() == 0 ||
            (hostView !is TextView && hostView !is PreparedLayoutTextView)
    ) {
      return INVALID_ID
    }

    var localX = x
    var localY = y
    localX -= hostView.paddingLeft.toFloat()
    localY -= hostView.paddingTop.toFloat()
    localX += hostView.scrollX.toFloat()
    localY += hostView.scrollY.toFloat()

    val layout = getLayoutFromHost() ?: return INVALID_ID
    val line = layout.getLineForVertical(localY.toInt())
    val charOffset = layout.getOffsetForHorizontal(line, localX)

    val clickableSpan =
        getFirstSpan(charOffset, charOffset, ClickableSpan::class.java) ?: return INVALID_ID

    val spanned = getSpannedFromHost() ?: return INVALID_ID
    val start = spanned.getSpanStart(clickableSpan)
    val end = spanned.getSpanEnd(clickableSpan)

    val link: AccessibilityLinks.AccessibleLink? = accessibilityLinks.getLinkBySpanPos(start, end)
    return link?.id ?: INVALID_ID
  }

  private fun getLayoutFromHost(): Layout? {
    return if (hostView is PreparedLayoutTextView) {
      hostView.preparedLayout?.layout
    } else if (hostView is ReactTextView && hostView.preparedLayout != null) {
      hostView.preparedLayout?.layout
    } else if (hostView is TextView) {
      hostView.layout
    } else {
      null
    }
  }

  /**
   * The span of [link]: the one that covers exactly its range, preferring a native link (e.g. one
   * found by `dataDetectorType`) over a React link span with the same range, as a tap does.
   */
  private fun getLinkSpan(link: AccessibilityLinks.AccessibleLink): ClickableSpan? {
    val spanned = getSpannedFromHost() ?: return null
    val spans = spanned.getSpans(link.start, link.end, ClickableSpan::class.java)
    val exact =
        spans.filter {
          spanned.getSpanStart(it) == link.start && spanned.getSpanEnd(it) == link.end
        }
    return exact.firstOrNull { it !is ReactLinkSpan }
        ?: exact.firstOrNull()
        ?: getFirstSpan(link.start, link.end, ClickableSpan::class.java)
  }

  protected fun <T> getFirstSpan(start: Int, end: Int, classType: Class<T>?): T? {
    val spanned = getSpannedFromHost() ?: return null
    val spans = spanned.getSpans(start, end, classType)
    // A native link (e.g. one found by `dataDetectorType`) that overlaps the React link span of a
    // pressable root Text is the one a tap opens, so it is the one an accessibility action opens.
    return spans.firstOrNull { it !is ReactLinkSpan } ?: spans.firstOrNull()
  }

  private fun getSpannedFromHost(): Spanned? {
    val host = hostView
    return if (host is PreparedLayoutTextView) {
      host.preparedLayout?.layout?.text as? Spanned
    } else if (host is ReactTextView && host.preparedLayout != null) {
      host.preparedLayout?.layout?.text as? Spanned
    } else if (host is TextView) {
      host.text as? Spanned
    } else {
      null
    }
  }

  override fun onInitializeAccessibilityNodeInfo(host: View, info: AccessibilityNodeInfoCompat) {
    super.onInitializeAccessibilityNodeInfo(host, info)
    // PreparedLayoutTextView isn't actually a TextView, so we need to teach it about its text that
    // it is holding so TalkBack knows what to announce when focusing it.
    if (host is PreparedLayoutTextView) {
      info.text = host.text
      if (
          Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE &&
              host.preparedLayout != null &&
              ReactNativeFeatureFlags.enablePreparedTextAccessibilityCharacterLocations()
      ) {
        val key = AccessibilityNodeInfo.EXTRA_DATA_TEXT_CHARACTER_LOCATION_KEY
        if (key !in info.availableExtraData) {
          info.availableExtraData = info.availableExtraData + key
        }
      }
      if (host.contentDescription.isNullOrEmpty() && !host.text.isNullOrEmpty()) {
        info.addAction(AccessibilityNodeInfoCompat.ACTION_NEXT_AT_MOVEMENT_GRANULARITY)
        info.addAction(AccessibilityNodeInfoCompat.ACTION_PREVIOUS_AT_MOVEMENT_GRANULARITY)
        info.movementGranularities =
            AccessibilityNodeInfoCompat.MOVEMENT_GRANULARITY_CHARACTER or
                AccessibilityNodeInfoCompat.MOVEMENT_GRANULARITY_WORD
      }
    }
  }

  override fun performAccessibilityAction(host: View, action: Int, args: Bundle?): Boolean {
    if (host is PreparedLayoutTextView && host.contentDescription.isNullOrEmpty()) {
      when (action) {
        AccessibilityNodeInfoCompat.ACTION_SET_SELECTION -> textTraversal?.cursor = -1
        AccessibilityNodeInfoCompat.ACTION_NEXT_AT_MOVEMENT_GRANULARITY,
        AccessibilityNodeInfoCompat.ACTION_PREVIOUS_AT_MOVEMENT_GRANULARITY ->
            return traverseText(
                host,
                action,
                args?.getInt(AccessibilityNodeInfoCompat.ACTION_ARGUMENT_MOVEMENT_GRANULARITY_INT)
                    ?: 0,
            )
      }
    }
    return super.performAccessibilityAction(host, action, args)
  }

  internal fun resetTextTraversal() {
    textTraversal = null
  }

  private fun traverseText(host: PreparedLayoutTextView, action: Int, granularity: Int): Boolean {
    val text = host.text ?: return false
    val traversal =
        textTraversal?.takeIf { it.granularity == granularity }
            ?: TextTraversal(
                    when (granularity) {
                      AccessibilityNodeInfoCompat.MOVEMENT_GRANULARITY_CHARACTER ->
                          BreakIterator.getCharacterInstance()
                      AccessibilityNodeInfoCompat.MOVEMENT_GRANULARITY_WORD ->
                          BreakIterator.getWordInstance()
                      else -> return false
                    }.apply { setText(text.toString()) },
                    granularity,
                    textTraversal?.cursor ?: -1,
                )
                .also { textTraversal = it }
    val forward = action == AccessibilityNodeInfoCompat.ACTION_NEXT_AT_MOVEMENT_GRANULARITY
    var from = if (traversal.cursor >= 0) traversal.cursor else if (forward) 0 else text.length
    while (true) {
      val to = if (forward) traversal.breaks.following(from) else traversal.breaks.preceding(from)
      if (to == BreakIterator.DONE) {
        return false
      }
      val start = minOf(from, to)
      val end = maxOf(from, to)
      if (
          granularity == AccessibilityNodeInfoCompat.MOVEMENT_GRANULARITY_CHARACTER ||
              (start until end).any { Character.isLetterOrDigit(Character.codePointAt(text, it)) }
      ) {
        traversal.cursor = to
        @Suppress("DEPRECATION")
        val event =
            AccessibilityEvent.obtain(
                AccessibilityEvent.TYPE_VIEW_TEXT_TRAVERSED_AT_MOVEMENT_GRANULARITY
            )
        host.onInitializeAccessibilityEvent(event)
        event.text.add(text)
        event.fromIndex = start
        event.toIndex = end
        event.action = action
        event.movementGranularity = granularity
        host.parent?.requestSendAccessibilityEvent(host, event)
        return true
      }
      from = to
    }
  }

  @Suppress("DEPRECATION")
  override fun onPopulateNodeForVirtualView(virtualViewId: Int, node: AccessibilityNodeInfoCompat) {
    // If we get an invalid virtualViewId for some reason (which is known to happen in API 19 and
    // below), return an "empty" node to prevent from crashing. This will never be presented to
    // the user, as Talkback filters out nodes with no content to announce.
    val accessibilityLinks = accessibilityLinks
    if (accessibilityLinks == null) {
      node.contentDescription = ""
      node.setBoundsInParent(Rect(0, 0, 1, 1))
      return
    }

    val accessibleTextSpan: AccessibilityLinks.AccessibleLink? =
        accessibilityLinks.getLinkById(virtualViewId)
    if (accessibleTextSpan == null) {
      node.contentDescription = ""
      node.setBoundsInParent(Rect(0, 0, 1, 1))
      return
    }

    // NOTE: The span may not actually have visible bounds within its parent,
    // due to line limits, etc.
    val bounds = getBoundsInParent(accessibleTextSpan)
    if (bounds == null) {
      node.contentDescription = ""
      node.setBoundsInParent(Rect(0, 0, 1, 1))
      return
    }

    node.contentDescription = accessibleTextSpan.description
    node.addAction(AccessibilityNodeInfoCompat.ACTION_CLICK)
    node.setBoundsInParent(bounds)
    node.setClickable(true)
    node.roleDescription = hostView.resources.getString(R.string.link_description)
    node.className = AccessibilityRole.getValue(AccessibilityRole.BUTTON)
  }

  private fun getBoundsInParent(accessibleLink: AccessibilityLinks.AccessibleLink): Rect? {
    // This view is not a text view, so return the entire views bounds.
    if (hostView !is TextView && hostView !is PreparedLayoutTextView) {
      return Rect(0, 0, hostView.width, hostView.height)
    }

    val textViewLayout = getLayoutFromHost() ?: return Rect(0, 0, hostView.width, hostView.height)

    val startOffset = accessibleLink.start
    val endOffset = accessibleLink.end

    // Ensure the link hasn't been ellipsized away; in such cases,
    // getPrimaryHorizontal will crash (and the link isn't rendered anyway).
    val startOffsetLineNumber = textViewLayout.getLineForOffset(startOffset)
    val startLineEndOffset = textViewLayout.getLineEnd(startOffsetLineNumber)
    val endOffsetLineNumber = textViewLayout.getLineForOffset(endOffset)
    val endLineEndOffset = textViewLayout.getLineEnd(endOffsetLineNumber)
    if (startOffset > startLineEndOffset || endOffset > endLineEndOffset) {
      return null
    }

    val rootRect = Rect()

    val startXCoordinates = textViewLayout.getPrimaryHorizontal(startOffset).toDouble()

    val isMultiline = startOffsetLineNumber != endOffsetLineNumber
    textViewLayout.getLineBounds(startOffsetLineNumber, rootRect)

    val verticalOffset = hostView.scrollY + hostView.paddingTop
    rootRect.top += verticalOffset
    rootRect.bottom += verticalOffset
    rootRect.left =
        (rootRect.left + (startXCoordinates + hostView.paddingLeft - hostView.scrollX)).toInt()

    // The bounds for multi-line strings should *only* include the first line. This is because for
    // API 25 and below, Talkback's click is triggered at the center point of these bounds, and if
    // that center point is outside the spannable, it will click on something else. There is no
    // harm in not outlining the wrapped part of the string, as the text for the whole string will
    // be read regardless of the bounding box.
    if (isMultiline) {
      return Rect(rootRect.left, rootRect.top, rootRect.right, rootRect.bottom)
    }
    val endXCoordinates = textViewLayout.getPrimaryHorizontal(endOffset).toDouble()
    return Rect(rootRect.left, rootRect.top, endXCoordinates.toInt(), rootRect.bottom)
  }

  override fun getAccessibilityNodeProvider(host: View): AccessibilityNodeProviderCompat? {
    // Only set a NodeProvider if we have virtual views, otherwise just return null here so that
    // we fall back to the View class's default behavior. If we don't do this, then Views with
    // no virtual children will fall back to using ExploreByTouchHelper's onPopulateNodeForHost
    // method to populate their AccessibilityNodeInfo, which defaults to doing nothing, so no
    // AccessibilityNodeInfo will be created. Alternatively, we could override
    // onPopulateNodeForHost instead, and have it create an AccessibilityNodeInfo for the host
    // but this is what the default View class does by itself, so we may as well defer to it.
    if (accessibilityLinks == null) return null
    val provider = superGetAccessibilityNodeProvider(host) ?: return null
    if (
        Build.VERSION.SDK_INT < Build.VERSION_CODES.UPSIDE_DOWN_CAKE ||
            host !is PreparedLayoutTextView ||
            !ReactNativeFeatureFlags.enablePreparedTextAccessibilityCharacterLocations()
    ) {
      return provider
    }

    return characterLocationProvider
        ?: HostCharacterLocationProvider(host, provider).also { characterLocationProvider = it }
  }

  private class TextTraversal(val breaks: BreakIterator, val granularity: Int, var cursor: Int)

  class AccessibilityLinks(text: Spanned) {
    private val links: List<AccessibleLink>

    init {
      val accessibleLinks = mutableListOf<AccessibleLink>()
      val spans = text.getSpans(0, text.length, ClickableSpan::class.java)

      // Do not generate virtual views if whole text is a single link
      if (!isWholeTextSingleLink(text, spans)) {
        spans.sortBy { text.getSpanStart(it) }
        for (i in spans.indices) {
          val span = spans[i]
          val start = text.getSpanStart(span)
          val end = text.getSpanEnd(span)
          // zero length spans, and out of range spans should not be included.
          if (start == end || start < 0 || end < 0 || start > text.length || end > text.length) {
            continue
          }

          val link = AccessibleLink()
          link.description = text.subSequence(start, end).toString()
          link.start = start
          link.end = end
          link.id = i
          accessibleLinks.add(link)
        }
      }
      links = accessibleLinks
    }

    fun getLinkById(id: Int): AccessibleLink? {
      for (link in links) {
        if (link.id == id) {
          return link
        }
      }

      return null
    }

    fun getLinkBySpanPos(start: Int, end: Int): AccessibleLink? {
      for (link in links) {
        if (link.start == start && link.end == end) {
          return link
        }
      }

      return null
    }

    fun size(): Int {
      return links.size
    }

    class AccessibleLink {
      var description: String? = null
      var start: Int = 0
      var end: Int = 0
      var id: Int = 0
    }
  }
}

private abstract class ForwardingAccessibilityNodeProvider(
    private val delegate: AccessibilityNodeProviderCompat,
) : AccessibilityNodeProviderCompat() {
  override fun createAccessibilityNodeInfo(virtualViewId: Int): AccessibilityNodeInfoCompat? =
      delegate.createAccessibilityNodeInfo(virtualViewId)

  override fun findAccessibilityNodeInfosByText(
      text: String,
      virtualViewId: Int,
  ): List<AccessibilityNodeInfoCompat>? =
      delegate.findAccessibilityNodeInfosByText(text, virtualViewId)

  override fun performAction(virtualViewId: Int, action: Int, arguments: Bundle?): Boolean =
      delegate.performAction(virtualViewId, action, arguments)

  override fun findFocus(focus: Int): AccessibilityNodeInfoCompat? = delegate.findFocus(focus)

  override fun addExtraDataToAccessibilityNodeInfo(
      virtualViewId: Int,
      info: AccessibilityNodeInfoCompat,
      extraDataKey: String,
      arguments: Bundle?,
  ): Unit =
      delegate.addExtraDataToAccessibilityNodeInfo(virtualViewId, info, extraDataKey, arguments)
}

/** Routes requests for the host's character locations to the View that draws the text. */
@RequiresApi(Build.VERSION_CODES.UPSIDE_DOWN_CAKE)
private class HostCharacterLocationProvider(
    private val host: PreparedLayoutTextView,
    delegate: AccessibilityNodeProviderCompat,
) : ForwardingAccessibilityNodeProvider(delegate) {
  override fun addExtraDataToAccessibilityNodeInfo(
      virtualViewId: Int,
      info: AccessibilityNodeInfoCompat,
      extraDataKey: String,
      arguments: Bundle?,
  ) {
    if (
        virtualViewId == AccessibilityNodeProvider.HOST_VIEW_ID &&
            extraDataKey == AccessibilityNodeInfo.EXTRA_DATA_TEXT_CHARACTER_LOCATION_KEY
    ) {
      host.addExtraDataToAccessibilityNodeInfo(info.unwrap(), extraDataKey, arguments)
    } else {
      super.addExtraDataToAccessibilityNodeInfo(virtualViewId, info, extraDataKey, arguments)
    }
  }
}

private fun isWholeTextSingleLink(text: Spanned, spans: Array<ClickableSpan>): Boolean {
  if (spans.size != 1) {
    return false
  }

  val span = spans[0]
  // Activating the host runs the Text's own press handler, which a native link (e.g. one found by
  // `dataDetectorType`) isn't part of. Such a link keeps its own virtual view so it can be opened.
  if (span !is ReactSpan) {
    return false
  }
  val start = text.getSpanStart(span)
  val end = text.getSpanEnd(span)
  return start == 0 && end == text.length
}
