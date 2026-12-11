/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.views.text

import android.content.res.AssetManager
import android.graphics.Color
import android.graphics.RectF
import android.graphics.Typeface
import android.graphics.text.LineBreakConfig
import android.os.Build
import android.text.BoringLayout
import android.text.Layout
import android.text.Spannable
import android.text.SpannableString
import android.text.SpannableStringBuilder
import android.text.Spanned
import android.text.StaticLayout
import android.text.TextDirectionHeuristics
import android.text.TextPaint
import android.text.TextUtils
import android.util.LayoutDirection
import android.view.Gravity
import android.view.View
import androidx.annotation.VisibleForTesting
import com.facebook.common.logging.FLog
import com.facebook.infer.annotation.Assertions
import com.facebook.react.bridge.JavaOnlyArray
import com.facebook.react.bridge.JavaOnlyMap
import com.facebook.react.bridge.ReactContext
import com.facebook.react.bridge.ReactNoCrashSoftException
import com.facebook.react.bridge.ReactSoftExceptionLogger
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.bridge.WritableArray
import com.facebook.react.common.ReactConstants
import com.facebook.react.common.annotations.UnstableReactNativeAPI
import com.facebook.react.common.mapbuffer.MapBuffer
import com.facebook.react.common.mapbuffer.ReadableMapBuffer
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.uimanager.DisplayMetricsHolder
import com.facebook.react.uimanager.PixelUtil
import com.facebook.react.uimanager.PixelUtil.dpToPx
import com.facebook.react.uimanager.PixelUtil.pxToDp
import com.facebook.react.uimanager.ReactAccessibilityDelegate
import com.facebook.react.uimanager.ThemedReactContext
import com.facebook.react.util.AndroidVersion.VERSION_CODE_VANILLA_ICE_CREAM
import com.facebook.react.views.text.internal.span.CustomLetterSpacingSpan
import com.facebook.react.views.text.internal.span.CustomLineHeightSpan
import com.facebook.react.views.text.internal.span.CustomStyleSpan
import com.facebook.react.views.text.internal.span.InlineViewHeights
import com.facebook.react.views.text.internal.span.ReactAbsoluteSizeSpan
import com.facebook.react.views.text.internal.span.ReactBackgroundColorSpan
import com.facebook.react.views.text.internal.span.ReactClickableSpan
import com.facebook.react.views.text.internal.span.ReactForegroundColorSpan
import com.facebook.react.views.text.internal.span.ReactFragmentIndexSpan
import com.facebook.react.views.text.internal.span.ReactLinkSpan
import com.facebook.react.views.text.internal.span.ReactOpacitySpan
import com.facebook.react.views.text.internal.span.ReactStrikethroughSpan
import com.facebook.react.views.text.internal.span.ReactTagSpan
import com.facebook.react.views.text.internal.span.ReactTextPaintHolderSpan
import com.facebook.react.views.text.internal.span.ReactUnderlineSpan
import com.facebook.react.views.text.internal.span.SetSpanOperation
import com.facebook.react.views.text.internal.span.ShadowStyleSpan
import com.facebook.react.views.text.internal.span.TextInlineViewPlaceholderSpan
import com.facebook.yoga.YogaMeasureMode
import com.facebook.yoga.YogaMeasureOutput
import java.util.concurrent.ConcurrentHashMap
import kotlin.math.ceil
import kotlin.math.floor
import kotlin.math.max
import kotlin.math.min
import org.json.JSONArray
import org.json.JSONObject

/** Class responsible of creating [Spanned] object for the JS representation of Text */
internal object TextLayoutManager {

  // constants for AttributedString serialization
  const val AS_KEY_HASH: Int = 0
  const val AS_KEY_STRING: Int = 1
  const val AS_KEY_FRAGMENTS: Int = 2
  const val AS_KEY_CACHE_ID: Int = 3
  const val AS_KEY_BASE_ATTRIBUTES: Int = 4

  // constants for Fragment serialization
  const val FR_KEY_STRING: Int = 0
  const val FR_KEY_REACT_TAG: Int = 1
  const val FR_KEY_IS_ATTACHMENT: Int = 2
  const val FR_KEY_WIDTH: Int = 3
  const val FR_KEY_HEIGHT: Int = 4
  const val FR_KEY_TEXT_ATTRIBUTES: Int = 5

  // constants for ParagraphAttributes serialization
  const val PA_KEY_MAX_NUMBER_OF_LINES: Int = 0
  const val PA_KEY_ELLIPSIZE_MODE: Int = 1
  const val PA_KEY_TEXT_BREAK_STRATEGY: Int = 2
  const val PA_KEY_ADJUST_FONT_SIZE_TO_FIT: Int = 3
  const val PA_KEY_INCLUDE_FONT_PADDING: Int = 4
  const val PA_KEY_HYPHENATION_FREQUENCY: Int = 5
  const val PA_KEY_MINIMUM_FONT_SIZE: Int = 6
  const val PA_KEY_TEXT_ALIGN_VERTICAL: Int = 8
  const val PA_KEY_TEXT_WIDTH_MODE: Int = 9
  const val PA_KEY_MINIMUM_FONT_SCALE: Int = 10
  const val PA_KEY_LINE_BREAK: Int = 11
  const val PA_KEY_WORD_BREAK: Int = 12

  private val TAG: String = TextLayoutManager::class.java.simpleName

  // Each thread has its own copy of scratch TextPaint so that TextLayoutManager
  // measurement/Spannable creation can be free-threaded.
  private val textPaintInstance: ThreadLocal<TextPaint> =
      object : ThreadLocal<TextPaint>() {
        override fun initialValue(): TextPaint = TextPaint(TextPaint.ANTI_ALIAS_FLAG)
      }

  private const val DEFAULT_INCLUDE_FONT_PADDING = true

  private const val DEFAULT_ADJUST_FONT_SIZE_TO_FIT = false

  private const val TEXT_WIDTH_MODE_LONGEST_LINE = "longest-line"

  // Sizes arrive in pixels converted from Yoga's floating point DIPs, so a whole number of pixels
  // can arrive a fraction of a pixel short of it (e.g. 371.99997 instead of 372).
  internal const val PIXEL_SIZE_TOLERANCE: Float = 0.001f

  // TextInput spannables keyed by react tag, one map per React instance. Tags restart from the same
  // value in every instance, so entries must not be shared across instances. FabricUIManager
  // creates and destroys the map for its ReactApplicationContext.
  private val tagToSpannableCaches =
      ConcurrentHashMap<ReactContext, ConcurrentHashMap<Int, Spannable>>()

  // These wrappers mirror Android 15 APIs but use reflection because some internal targets still
  // compile against Android 14. Resolved once in <clinit> (JVM-guaranteed thread-safe, avoiding
  // SynchronizedLazyImpl on the hot layout path).
  private val setUseBoundsForWidthMethod: java.lang.reflect.Method? =
      if (Build.VERSION.SDK_INT >= VERSION_CODE_VANILLA_ICE_CREAM) {
        try {
          StaticLayout.Builder::class
              .java
              .getMethod("setUseBoundsForWidth", Boolean::class.javaPrimitiveType)
        } catch (_: ReflectiveOperationException) {
          null
        }
      } else {
        null
      }

  private fun setUseBoundsForWidth(
      builder: StaticLayout.Builder,
      useBoundsForWidth: Boolean,
  ): StaticLayout.Builder? =
      try {
        setUseBoundsForWidthMethod?.invoke(builder, useBoundsForWidth) as? StaticLayout.Builder
      } catch (_: ReflectiveOperationException) {
        null
      }

  private val setShiftDrawingOffsetForStartOverhangMethod: java.lang.reflect.Method? =
      if (Build.VERSION.SDK_INT >= VERSION_CODE_VANILLA_ICE_CREAM) {
        try {
          StaticLayout.Builder::class
              .java
              .getMethod(
                  "setShiftDrawingOffsetForStartOverhang",
                  Boolean::class.javaPrimitiveType,
              )
        } catch (_: ReflectiveOperationException) {
          null
        }
      } else {
        null
      }

  private fun setShiftDrawingOffsetForStartOverhang(
      builder: StaticLayout.Builder,
      shiftDrawingOffsetForStartOverhang: Boolean,
  ): StaticLayout.Builder? =
      try {
        setShiftDrawingOffsetForStartOverhangMethod?.invoke(
            builder,
            shiftDrawingOffsetForStartOverhang,
        ) as? StaticLayout.Builder
      } catch (_: ReflectiveOperationException) {
        null
      }

  private val computeDrawingBoundingBoxMethod: java.lang.reflect.Method? =
      if (Build.VERSION.SDK_INT >= VERSION_CODE_VANILLA_ICE_CREAM) {
        try {
          Layout::class.java.getMethod("computeDrawingBoundingBox")
        } catch (_: ReflectiveOperationException) {
          null
        }
      } else {
        null
      }

  private fun computeDrawingBoundingBox(layout: Layout): RectF? =
      try {
        computeDrawingBoundingBoxMethod?.invoke(layout) as? RectF
      } catch (_: ReflectiveOperationException) {
        null
      }

  // Views hold a ThemedReactContext while FabricUIManager holds the ReactApplicationContext it
  // wraps. Every cache access goes through this so both resolve to the same key.
  private fun spannableCacheKey(reactContext: ReactContext): ReactContext =
      if (reactContext is ThemedReactContext) reactContext.reactApplicationContext else reactContext

  @JvmStatic
  fun createSpannableCache(reactContext: ReactContext) {
    tagToSpannableCaches[spannableCacheKey(reactContext)] = ConcurrentHashMap()
  }

  @JvmStatic
  fun destroySpannableCache(reactContext: ReactContext) {
    tagToSpannableCaches.remove(spannableCacheKey(reactContext))
  }

  internal fun getSpannableCache(reactContext: ReactContext): ConcurrentHashMap<Int, Spannable>? =
      tagToSpannableCaches[spannableCacheKey(reactContext)]

  fun setCachedSpannableForTag(reactContext: ReactContext, reactTag: Int, sp: Spannable) {
    getSpannableCache(reactContext)?.put(reactTag, sp)
  }

  fun deleteCachedSpannableForTag(reactContext: ReactContext, reactTag: Int) {
    getSpannableCache(reactContext)?.remove(reactTag)
  }

  private fun firstFragmentTextAttributes(attributedString: MapBuffer): MapBuffer? {
    if (!attributedString.contains(AS_KEY_FRAGMENTS)) {
      return null
    }
    val fragments = attributedString.getMapBuffer(AS_KEY_FRAGMENTS)
    if (fragments.count == 0) {
      return null
    }
    return fragments.getMapBuffer(0).getMapBuffer(FR_KEY_TEXT_ATTRIBUTES)
  }

  fun isRTL(attributedString: MapBuffer): Boolean {
    val textAttributes = firstFragmentTextAttributes(attributedString) ?: return false
    if (!textAttributes.contains(TextAttributeProps.TA_KEY_LAYOUT_DIRECTION)) {
      return false
    }
    return TextAttributeProps.getLayoutDirection(
        textAttributes.getString(TextAttributeProps.TA_KEY_LAYOUT_DIRECTION),
    ) == LayoutDirection.RTL
  }

  private fun getTextAlignmentAttr(attributedString: MapBuffer): String? {
    val textAttributes = firstFragmentTextAttributes(attributedString) ?: return null
    return if (textAttributes.contains(TextAttributeProps.TA_KEY_ALIGNMENT)) {
      textAttributes.getString(TextAttributeProps.TA_KEY_ALIGNMENT)
    } else {
      null
    }
  }

  private fun getTextJustificationMode(alignmentAttr: String?): Int {
    if (Build.VERSION.SDK_INT < Build.VERSION_CODES.O) {
      return -1
    }

    if (alignmentAttr != null && alignmentAttr == "justified") {
      return Layout.JUSTIFICATION_MODE_INTER_WORD
    }

    return Layout.JUSTIFICATION_MODE_NONE
  }

  private fun getTextAlignment(
      attributedString: MapBuffer,
      spanned: Spannable,
      alignmentAttr: String?,
      isParagraphRTL: Boolean = isRTL(attributedString),
  ): Layout.Alignment {
    // Android will align text based on the script, so normal and opposite alignment needs to be
    // swapped when the directions of paragraph and script don't match.
    // I.e. paragraph is LTR but script is RTL, text needs to be aligned to the left, which means
    // ALIGN_OPPOSITE needs to be used to align RTL script to the left
    val isScriptRTL = TextDirectionHeuristics.FIRSTSTRONG_LTR.isRtl(spanned, 0, spanned.length)
    val swapNormalAndOpposite = isParagraphRTL != isScriptRTL

    var alignment =
        if (swapNormalAndOpposite) Layout.Alignment.ALIGN_OPPOSITE
        else Layout.Alignment.ALIGN_NORMAL

    if (alignmentAttr == null) {
      return alignment
    }

    if (alignmentAttr == "center") {
      alignment = Layout.Alignment.ALIGN_CENTER
    } else if (alignmentAttr == "right" || alignmentAttr == "end") {
      alignment =
          if (swapNormalAndOpposite) Layout.Alignment.ALIGN_NORMAL
          else Layout.Alignment.ALIGN_OPPOSITE
    }

    return alignment
  }

  @JvmStatic
  fun getTextGravity(attributedString: MapBuffer, spanned: Spannable): Int {
    val alignmentAttr = getTextAlignmentAttr(attributedString)
    val alignment = getTextAlignment(attributedString, spanned, alignmentAttr)

    // depending on whether the script is LTR or RTL, ALIGN_NORMAL and ALIGN_OPPOSITE may mean
    // different things
    val swapLeftAndRight = TextDirectionHeuristics.FIRSTSTRONG_LTR.isRtl(spanned, 0, spanned.length)

    return when (alignment) {
      Layout.Alignment.ALIGN_NORMAL -> if (swapLeftAndRight) Gravity.RIGHT else Gravity.LEFT
      Layout.Alignment.ALIGN_OPPOSITE -> if (swapLeftAndRight) Gravity.LEFT else Gravity.RIGHT
      Layout.Alignment.ALIGN_CENTER -> Gravity.CENTER_HORIZONTAL
    }
  }

  private fun isInlineInteractiveRole(
      role: ReactAccessibilityDelegate.Role?,
      accessibilityRole: ReactAccessibilityDelegate.AccessibilityRole?,
  ): Boolean {
    val effectiveRole =
        if (role != null) ReactAccessibilityDelegate.AccessibilityRole.fromRole(role)
        else accessibilityRole
    return when (effectiveRole) {
      ReactAccessibilityDelegate.AccessibilityRole.LINK -> true
      ReactAccessibilityDelegate.AccessibilityRole.BUTTON ->
          ReactNativeFeatureFlags.enableInteractiveInlineButtons()
      else -> false
    }
  }

  @OptIn(UnstableReactNativeAPI::class)
  private fun buildSpannableFromFragments(
      assets: AssetManager,
      fontWeightAdjustment: Int,
      fragments: MapBuffer,
      sb: SpannableStringBuilder,
      ops: MutableList<SetSpanOperation>,
      outputReactTags: IntArray?,
      textEffectRegistry: TextEffectRegistry?,
  ) {
    // Track pending text effects to coalesce consecutive fragments with the same effects into
    // single spans, avoiding duplicate draws (e.g. multiple accent marks in HighlighterTextSpan).
    var pendingEffects: List<TextAttributeProps.TextEffectEntry> = emptyList()
    var pendingEffectStart = 0
    val inlineViews by
        lazy(LazyThreadSafetyMode.NONE) {
          val hasInlineViews =
              ReactNativeFeatureFlags.fixTextInlineViewLineHeight() &&
                  (0 until fragments.count).any { i ->
                    val fragment = fragments.getMapBuffer(i)
                    fragment.contains(FR_KEY_IS_ATTACHMENT) &&
                        fragment.getBoolean(FR_KEY_IS_ATTACHMENT)
                  }
          if (hasInlineViews) InlineViewHeights() else null
        }

    for (i in 0 until fragments.count) {
      val fragment = fragments.getMapBuffer(i)
      val start = sb.length

      val textAttributes =
          TextAttributeProps.fromMapBuffer(fragment.getMapBuffer(FR_KEY_TEXT_ATTRIBUTES))

      sb.append(
          TextTransform.apply(fragment.getString(FR_KEY_STRING), textAttributes.textTransform),
      )

      val end = sb.length
      val reactTag =
          if (fragment.contains(FR_KEY_REACT_TAG)) fragment.getInt(FR_KEY_REACT_TAG) else View.NO_ID
      if (fragment.contains(FR_KEY_IS_ATTACHMENT) && fragment.getBoolean(FR_KEY_IS_ATTACHMENT)) {
        ops.add(
            SetSpanOperation(
                sb.length - 1,
                sb.length,
                TextInlineViewPlaceholderSpan(
                    reactTag,
                    inlineViewSizeToPixels(fragment.getDouble(FR_KEY_WIDTH)),
                    inlineViewSizeToPixels(fragment.getDouble(FR_KEY_HEIGHT)),
                ),
            ),
        )
      } else if (end >= start) {
        if (isInlineInteractiveRole(textAttributes.role, textAttributes.accessibilityRole)) {
          if (ReactNativeFeatureFlags.enablePreparedTextLayout()) {
            ops.add(SetSpanOperation(start, end, ReactLinkSpan(i)))
          } else {
            ops.add(SetSpanOperation(start, end, ReactClickableSpan(reactTag)))
          }
        }
        if (textAttributes.isColorSet) {
          textAttributes.color
              ?.let { ReactForegroundColorSpan(it) }
              ?.let { SetSpanOperation(start, end, it) }
              ?.let { ops.add(it) }
        }
        if (textAttributes.isBackgroundColorSet) {
          textAttributes.backgroundColor
              ?.let { ReactBackgroundColorSpan(it) }
              ?.let { SetSpanOperation(start, end, it) }
              ?.let { ops.add(it) }
        }
        if (!textAttributes.opacity.isNaN()) {
          ops.add(SetSpanOperation(start, end, ReactOpacitySpan(textAttributes.opacity)))
        }
        if (!textAttributes.letterSpacing.isNaN()) {
          ops.add(
              SetSpanOperation(start, end, CustomLetterSpacingSpan(textAttributes.letterSpacing)),
          )
        }
        ops.add(SetSpanOperation(start, end, ReactAbsoluteSizeSpan(textAttributes.fontSize)))
        if (
            textAttributes.fontStyle != ReactConstants.UNSET ||
                textAttributes.fontWeight != ReactConstants.UNSET ||
                textAttributes.fontFeatureSettings != null ||
                textAttributes.fontVariationSettings != null ||
                textAttributes.fontFamily != null
        ) {
          ops.add(
              SetSpanOperation(
                  start,
                  end,
                  CustomStyleSpan(
                      textAttributes.fontStyle,
                      textAttributes.fontWeight,
                      textAttributes.fontFeatureSettings,
                      textAttributes.fontVariationSettings,
                      textAttributes.fontFamily,
                      assets,
                      fontWeightAdjustment,
                  ),
              ),
          )
        }
        if (textAttributes.isUnderlineTextDecorationSet) {
          ops.add(
              SetSpanOperation(
                  start,
                  end,
                  ReactUnderlineSpan(
                      textAttributes.textDecorationColor,
                      textAttributes.textDecorationStyle,
                  ),
              ),
          )
        }
        if (textAttributes.isLineThroughTextDecorationSet) {
          ops.add(
              SetSpanOperation(
                  start,
                  end,
                  ReactStrikethroughSpan(
                      textAttributes.textDecorationColor,
                      textAttributes.textDecorationStyle,
                  ),
              ),
          )
        }
        if (
            (textAttributes.textShadowOffsetDx != 0f ||
                textAttributes.textShadowOffsetDy != 0f ||
                textAttributes.textShadowRadius != 0f) &&
                Color.alpha(textAttributes.textShadowColor) != 0
        ) {
          ops.add(
              SetSpanOperation(
                  start,
                  end,
                  ShadowStyleSpan(
                      textAttributes.textShadowOffsetDx,
                      textAttributes.textShadowOffsetDy,
                      textAttributes.textShadowRadius,
                      textAttributes.textShadowColor,
                  ),
              ),
          )
        }
        if (!textAttributes.lineHeight.isNaN()) {
          ops.add(
              SetSpanOperation(
                  start,
                  end,
                  CustomLineHeightSpan(textAttributes.lineHeight, inlineViews),
              ),
          )
        }

        if (ReactNativeFeatureFlags.enablePreparedTextLayout()) {
          ops.add(SetSpanOperation(start, end, ReactFragmentIndexSpan(i)))
          if (outputReactTags != null) {
            outputReactTags[i] = reactTag
          }
        } else {
          ops.add(SetSpanOperation(start, end, ReactTagSpan(reactTag)))
        }
      }

      // Coalesce consecutive fragments with the same text effects into single spans.
      val effects = textAttributes.textEffects
      if (effects != pendingEffects) {
        // Flush the previous pending effects
        if (pendingEffects.isNotEmpty() && textEffectRegistry != null) {
          for (effect in pendingEffects) {
            val effectProps = jsonStringToReadableMap(effect.props)
            val span = textEffectRegistry.createSpan(effect.name, effectProps)
            if (span != null) {
              ops.add(SetSpanOperation(pendingEffectStart, start, span))
            }
          }
        }
        pendingEffects = effects
        pendingEffectStart = start
      }
    }

    // Flush any remaining pending effects after the last fragment
    if (pendingEffects.isNotEmpty() && textEffectRegistry != null) {
      for (effect in pendingEffects) {
        val effectProps = jsonStringToReadableMap(effect.props)
        val span = textEffectRegistry.createSpan(effect.name, effectProps)
        if (span != null) {
          ops.add(SetSpanOperation(pendingEffectStart, sb.length, span))
        }
      }
    }
  }

  private class FragmentAttributes(
      val props: TextAttributeProps,
      val length: Int,
      val reactTag: Int,
      val isAttachment: Boolean,
      val width: Double,
      val height: Double,
  )

  // Keep isPlainTextFragment in sync with the spans this creates.
  @OptIn(UnstableReactNativeAPI::class)
  private fun buildSpannableFromFragmentsOptimized(
      assets: AssetManager,
      fontWeightAdjustment: Int,
      fragments: MapBuffer,
      outputReactTags: IntArray?,
      textEffectRegistry: TextEffectRegistry?,
      firstFragmentProps: TextAttributeProps? = null,
  ): Spannable {
    val text = StringBuilder()
    val parsedFragments = ArrayList<FragmentAttributes>(fragments.count)

    for (i in 0 until fragments.count) {
      val fragment = fragments.getMapBuffer(i)
      val props =
          firstFragmentProps?.takeIf { i == 0 }
              ?: TextAttributeProps.fromMapBuffer(fragment.getMapBuffer(FR_KEY_TEXT_ATTRIBUTES))
      val fragmentText = TextTransform.apply(fragment.getString(FR_KEY_STRING), props.textTransform)
      text.append(fragmentText)
      parsedFragments.add(
          FragmentAttributes(
              props = props,
              length = fragmentText.length,
              reactTag =
                  if (fragment.contains(FR_KEY_REACT_TAG)) {
                    fragment.getInt(FR_KEY_REACT_TAG)
                  } else {
                    View.NO_ID
                  },
              isAttachment =
                  fragment.contains(FR_KEY_IS_ATTACHMENT) &&
                      fragment.getBoolean(FR_KEY_IS_ATTACHMENT),
              width =
                  if (fragment.contains(FR_KEY_WIDTH)) {
                    fragment.getDouble(FR_KEY_WIDTH)
                  } else {
                    Double.NaN
                  },
              height =
                  if (fragment.contains(FR_KEY_HEIGHT)) {
                    fragment.getDouble(FR_KEY_HEIGHT)
                  } else {
                    Double.NaN
                  },
          ),
      )
    }

    val spannable = SpannableString(text)
    val inlineViews =
        if (
            ReactNativeFeatureFlags.fixTextInlineViewLineHeight() &&
                parsedFragments.any { it.isAttachment }
        ) {
          InlineViewHeights()
        } else {
          null
        }

    // Track pending text effects to coalesce consecutive fragments with the same effects into
    // single spans, avoiding duplicate draws (e.g. multiple accent marks in HighlighterTextSpan).
    var pendingEffects: List<TextAttributeProps.TextEffectEntry> = emptyList()
    var pendingEffectStart = 0

    var start = 0
    for ((i, fragment) in parsedFragments.withIndex()) {
      val end = start + fragment.length
      val spanFlags =
          if (start == 0) Spannable.SPAN_INCLUSIVE_INCLUSIVE else Spannable.SPAN_EXCLUSIVE_INCLUSIVE

      if (fragment.isAttachment) {
        spannable.setSpan(
            TextInlineViewPlaceholderSpan(
                fragment.reactTag,
                inlineViewSizeToPixels(fragment.width),
                inlineViewSizeToPixels(fragment.height),
            ),
            start,
            end,
            spanFlags,
        )
      } else {
        if (isInlineInteractiveRole(fragment.props.role, fragment.props.accessibilityRole)) {
          if (ReactNativeFeatureFlags.enablePreparedTextLayout()) {
            spannable.setSpan(ReactLinkSpan(i), start, end, spanFlags)
          } else {
            spannable.setSpan(ReactClickableSpan(fragment.reactTag), start, end, spanFlags)
          }
        }

        if (fragment.props.isColorSet) {
          spannable.setSpan(
              fragment.props.color?.let { ReactForegroundColorSpan(it) },
              start,
              end,
              spanFlags,
          )
        }

        if (fragment.props.isBackgroundColorSet) {
          spannable.setSpan(
              fragment.props.backgroundColor?.let { ReactBackgroundColorSpan(it) },
              start,
              end,
              spanFlags,
          )
        }

        if (!fragment.props.opacity.isNaN()) {
          spannable.setSpan(ReactOpacitySpan(fragment.props.opacity), start, end, spanFlags)
        }

        if (!fragment.props.letterSpacing.isNaN()) {
          spannable.setSpan(
              CustomLetterSpacingSpan(fragment.props.letterSpacing),
              start,
              end,
              spanFlags,
          )
        }

        spannable.setSpan(ReactAbsoluteSizeSpan(fragment.props.fontSize), start, end, spanFlags)

        if (
            fragment.props.fontStyle != ReactConstants.UNSET ||
                fragment.props.fontWeight != ReactConstants.UNSET ||
                fragment.props.fontFeatureSettings != null ||
                fragment.props.fontVariationSettings != null ||
                fragment.props.fontFamily != null
        ) {
          spannable.setSpan(
              CustomStyleSpan(
                  fragment.props.fontStyle,
                  fragment.props.fontWeight,
                  fragment.props.fontFeatureSettings,
                  fragment.props.fontVariationSettings,
                  fragment.props.fontFamily,
                  assets,
                  fontWeightAdjustment,
              ),
              start,
              end,
              spanFlags,
          )
        }

        if (fragment.props.isUnderlineTextDecorationSet) {
          spannable.setSpan(
              ReactUnderlineSpan(
                  fragment.props.textDecorationColor,
                  fragment.props.textDecorationStyle,
              ),
              start,
              end,
              spanFlags,
          )
        }

        if (fragment.props.isLineThroughTextDecorationSet) {
          spannable.setSpan(
              ReactStrikethroughSpan(
                  fragment.props.textDecorationColor,
                  fragment.props.textDecorationStyle,
              ),
              start,
              end,
              spanFlags,
          )
        }

        if (
            (fragment.props.textShadowOffsetDx != 0f ||
                fragment.props.textShadowOffsetDy != 0f ||
                fragment.props.textShadowRadius != 0f) &&
                Color.alpha(fragment.props.textShadowColor) != 0
        ) {
          spannable.setSpan(
              ShadowStyleSpan(
                  fragment.props.textShadowOffsetDx,
                  fragment.props.textShadowOffsetDy,
                  fragment.props.textShadowRadius,
                  fragment.props.textShadowColor,
              ),
              start,
              end,
              spanFlags,
          )
        }

        if (!fragment.props.lineHeight.isNaN()) {
          spannable.setSpan(
              CustomLineHeightSpan(fragment.props.lineHeight, inlineViews),
              start,
              end,
              spanFlags,
          )
        }

        if (ReactNativeFeatureFlags.enablePreparedTextLayout()) {
          spannable.setSpan(ReactFragmentIndexSpan(i), start, end, spanFlags)
          if (outputReactTags != null) {
            outputReactTags[i] = fragment.reactTag
          }
        } else {
          spannable.setSpan(ReactTagSpan(fragment.reactTag), start, end, spanFlags)
        }
      }

      // Coalesce consecutive fragments with the same text effects into single spans.
      val effects = fragment.props.textEffects
      if (effects != pendingEffects) {
        if (pendingEffects.isNotEmpty() && textEffectRegistry != null) {
          for (effect in pendingEffects) {
            val effectProps = jsonStringToReadableMap(effect.props)
            val span = textEffectRegistry.createSpan(effect.name, effectProps)
            if (span != null) {
              spannable.setSpan(span, pendingEffectStart, start, Spannable.SPAN_EXCLUSIVE_INCLUSIVE)
            }
          }
        }
        pendingEffects = effects
        pendingEffectStart = start
      }

      start = end
    }

    // Flush any remaining pending effects after the last fragment
    if (pendingEffects.isNotEmpty() && textEffectRegistry != null) {
      for (effect in pendingEffects) {
        val effectProps = jsonStringToReadableMap(effect.props)
        val span = textEffectRegistry.createSpan(effect.name, effectProps)
        if (span != null) {
          spannable.setSpan(span, pendingEffectStart, start, Spannable.SPAN_EXCLUSIVE_INCLUSIVE)
        }
      }
    }

    return spannable
  }

  @VisibleForTesting
  internal fun inlineViewSizeToPixels(size: Double): Int =
      ceil(PixelUtil.toPixelFromDIP(size).toDouble()).toInt()

  @OptIn(UnstableReactNativeAPI::class)
  fun getOrCreateSpannableForText(
      assets: AssetManager,
      attributedString: MapBuffer,
      reactTextViewManagerCallback: ReactTextViewManagerCallback?,
  ): Spannable =
      getOrCreateSpannableForText(assets, attributedString, reactTextViewManagerCallback, null)

  @OptIn(UnstableReactNativeAPI::class)
  fun getOrCreateSpannableForText(
      assets: AssetManager,
      fontWeightAdjustment: Int,
      attributedString: MapBuffer,
      reactTextViewManagerCallback: ReactTextViewManagerCallback?,
  ): Spannable =
      getOrCreateSpannableForText(
          assets,
          fontWeightAdjustment,
          attributedString,
          reactTextViewManagerCallback,
          null,
      )

  @OptIn(UnstableReactNativeAPI::class)
  internal fun getOrCreateSpannableForText(
      assets: AssetManager,
      attributedString: MapBuffer,
      reactTextViewManagerCallback: ReactTextViewManagerCallback?,
      textEffectRegistry: TextEffectRegistry?,
  ): Spannable =
      getOrCreateSpannableForText(
          assets,
          0,
          attributedString,
          reactTextViewManagerCallback,
          textEffectRegistry,
      )

  @OptIn(UnstableReactNativeAPI::class)
  internal fun getOrCreateSpannableForText(
      assets: AssetManager,
      fontWeightAdjustment: Int,
      attributedString: MapBuffer,
      reactTextViewManagerCallback: ReactTextViewManagerCallback?,
      textEffectRegistry: TextEffectRegistry?,
  ): Spannable =
      createSpannableFromAttributedString(
          assets,
          fontWeightAdjustment,
          attributedString.getMapBuffer(AS_KEY_FRAGMENTS),
          reactTextViewManagerCallback,
          null,
          textEffectRegistry,
      )

  @OptIn(UnstableReactNativeAPI::class)
  private fun createSpannableFromAttributedString(
      assets: AssetManager,
      fontWeightAdjustment: Int,
      fragments: MapBuffer,
      reactTextViewManagerCallback: ReactTextViewManagerCallback?,
      outputReactTags: IntArray?,
      textEffectRegistry: TextEffectRegistry? = null,
      firstFragmentProps: TextAttributeProps? = null,
  ): Spannable {
    if (ReactNativeFeatureFlags.enablePreparedTextLayout()) {
      val spannable =
          buildSpannableFromFragmentsOptimized(
              assets,
              fontWeightAdjustment,
              fragments,
              outputReactTags,
              textEffectRegistry,
              firstFragmentProps,
          )

      reactTextViewManagerCallback?.onPostProcessSpannable(spannable)
      return spannable
    } else {
      val sb = SpannableStringBuilder()

      // The [SpannableStringBuilder] implementation require setSpan operation to be called
      // up-to-bottom, otherwise all the spannables that are within the region for which one may set
      // a new spannable will be wiped out
      val ops: MutableList<SetSpanOperation> = ArrayList()

      buildSpannableFromFragments(
          assets,
          fontWeightAdjustment,
          fragments,
          sb,
          ops,
          outputReactTags,
          textEffectRegistry,
      )

      // TODO T31905686: add support for inline Images
      // While setting the Spans on the final text, we also check whether any of them are images.
      for (priorityIndex in ops.indices) {
        val op = ops[ops.size - priorityIndex - 1]

        // Actual order of calling {@code execute} does NOT matter,
        // but the {@code priorityIndex} DOES matter.
        op.execute(sb, priorityIndex)
      }

      reactTextViewManagerCallback?.onPostProcessSpannable(sb)
      return sb
    }
  }

  @VisibleForTesting
  internal fun createLayout(
      text: Spannable,
      boring: BoringLayout.Metrics?,
      width: Float,
      widthYogaMeasureMode: YogaMeasureMode,
      includeFontPadding: Boolean,
      textBreakStrategy: Int,
      hyphenationFrequency: Int,
      lineBreakStyle: Int,
      lineBreakWordStyle: Int,
      alignment: Layout.Alignment,
      justificationMode: Int,
      ellipsizeMode: TextUtils.TruncateAt?,
      maxNumberOfLines: Int,
      paint: TextPaint,
  ): Layout {
    // If our text is boring, and fully fits in the available space, we can represent the text
    // layout as a BoringLayout
    if (
        boring != null &&
            (widthYogaMeasureMode == YogaMeasureMode.UNDEFINED ||
                boring.width <= floorPixelWidth(width))
    ) {
      // Guard uses floor() but layout width below uses ceil() for EXACTLY mode intentionally:
      // text that barely fails the floor-based guard falls through to StaticLayout, which also
      // ceils for EXACTLY — no wrapping results, just a slightly less optimal layout class in a
      // rare subpixel edge case.
      val layoutWidth =
          if (widthYogaMeasureMode == YogaMeasureMode.EXACTLY) ceil(width).toInt() else boring.width
      return BoringLayout.make(
          text,
          paint,
          layoutWidth,
          alignment,
          1f,
          0f,
          boring,
          includeFontPadding,
      )
    }

    // Layout.getDesiredWidth is a full measuring pass over the text, so only run it when its
    // result can affect the layout width. It cannot when the width is EXACTLY, nor when the text
    // was boring but did not fit: boring.width is the unwrapped width of the same text and we only
    // get here if it exceeds the floored width, so the minimum of both is the floored width.
    val layoutWidth =
        when {
          widthYogaMeasureMode == YogaMeasureMode.EXACTLY -> ceil(width).toInt()
          widthYogaMeasureMode == YogaMeasureMode.AT_MOST && boring != null ->
              floorPixelWidth(width)
          else -> {
            val desiredWidth = ceil(Layout.getDesiredWidth(text, paint)).toInt()
            if (widthYogaMeasureMode == YogaMeasureMode.AT_MOST) {
              min(desiredWidth, floorPixelWidth(width))
            } else {
              desiredWidth
            }
          }
        }
    // Bounds-based width is limited to text with RTL characters. An EXACTLY width usually comes
    // from an earlier advance-based AT_MOST measurement, and LTR glyph bounds that are wider than
    // their advances (some OEM fonts) would make a single line overflow that width and ellipsize.
    val enableStartOverhang =
        widthYogaMeasureMode == YogaMeasureMode.EXACTLY &&
            TextDirectionHeuristics.ANYRTL_LTR.isRtl(text, 0, text.length)
    val layout =
        buildLayout(
            text,
            layoutWidth,
            includeFontPadding,
            textBreakStrategy,
            hyphenationFrequency,
            lineBreakStyle,
            lineBreakWordStyle,
            alignment,
            justificationMode,
            ellipsizeMode,
            maxNumberOfLines,
            paint,
            enableStartOverhang,
        )

    // Android 15/16 leak RTL line bounds into later LTR lines, shifting the whole drawing right.
    if (enableStartOverhang && hasMixedParagraphDirections(layout)) {
      return buildLayout(
          text,
          layoutWidth,
          includeFontPadding,
          textBreakStrategy,
          hyphenationFrequency,
          lineBreakStyle,
          lineBreakWordStyle,
          alignment,
          justificationMode,
          ellipsizeMode,
          maxNumberOfLines,
          paint,
          enableStartOverhang,
          shiftDrawingOffsetForStartOverhang = false,
      )
    }

    // Layout.draw shifts negative (left-side) overhang, but RTL line starts can overflow to the
    // right. Reserve that ink inside an EXACT layout without changing the width reported to Yoga.
    return if (enableStartOverhang) {
      adjustLayoutForRtlRightOverhang(layout, layoutWidth) { adjustedWidth ->
        buildLayout(
            text,
            adjustedWidth,
            includeFontPadding,
            textBreakStrategy,
            hyphenationFrequency,
            lineBreakStyle,
            lineBreakWordStyle,
            alignment,
            justificationMode,
            ellipsizeMode,
            maxNumberOfLines,
            paint,
            enableStartOverhang,
        )
      }
    } else {
      layout
    }
  }

  /**
   * Rounds a maximum width down to whole pixels, without losing the last pixel of a width that
   * falls a floating point error short of it. Text measured at a whole number of pixels gets that
   * width back as its constraint once Yoga has converted it to DIPs and back, and flooring that to
   * one pixel less wraps the text.
   */
  private fun floorPixelWidth(width: Float): Int = floor(width + PIXEL_SIZE_TOLERANCE).toInt()

  @VisibleForTesting
  internal fun adjustLayoutForRtlRightOverhang(
      layout: Layout,
      layoutWidth: Int,
      rebuild: (Int) -> Layout,
  ): Layout {
    val rightOverhang = getRtlRightOverhang(layout)
    return if (rightOverhang in 1 until layoutWidth) {
      rebuild(layoutWidth - rightOverhang)
    } else {
      layout
    }
  }

  @VisibleForTesting
  internal fun hasMixedParagraphDirections(layout: Layout): Boolean {
    if (Build.VERSION.SDK_INT < VERSION_CODE_VANILLA_ICE_CREAM || layout.lineCount == 0) {
      return false
    }
    val firstDirection = layout.getParagraphDirection(0)
    return (1 until layout.lineCount).any { layout.getParagraphDirection(it) != firstDirection }
  }

  @VisibleForTesting
  internal fun getRtlRightOverhang(layout: Layout): Int {
    if (
        Build.VERSION.SDK_INT < VERSION_CODE_VANILLA_ICE_CREAM ||
            layout.lineCount == 0 ||
            (0 until layout.lineCount).any {
              layout.getParagraphDirection(it) != Layout.DIR_RIGHT_TO_LEFT
            }
    ) {
      return 0
    }

    val drawingBounds = computeDrawingBoundingBox(layout) ?: return 0

    return ceil(drawingBounds.right - layout.width).toInt().coerceAtLeast(0)
  }

  private fun buildLayout(
      text: Spannable,
      layoutWidth: Int,
      includeFontPadding: Boolean,
      textBreakStrategy: Int,
      hyphenationFrequency: Int,
      lineBreakStyle: Int,
      lineBreakWordStyle: Int,
      alignment: Layout.Alignment,
      justificationMode: Int,
      ellipsizeMode: TextUtils.TruncateAt?,
      maxNumberOfLines: Int,
      paint: TextPaint,
      enableStartOverhang: Boolean,
      shiftDrawingOffsetForStartOverhang: Boolean = enableStartOverhang,
  ): Layout {
    val builder =
        StaticLayout.Builder.obtain(text, 0, text.length, paint, layoutWidth)
            .setAlignment(alignment)
            .setLineSpacing(0f, 1f)
            .setIncludePad(includeFontPadding)
            .setBreakStrategy(textBreakStrategy)
            .setHyphenationFrequency(hyphenationFrequency)

    if (maxNumberOfLines != ReactConstants.UNSET && maxNumberOfLines != 0) {
      builder.setEllipsize(ellipsizeMode).setMaxLines(maxNumberOfLines)
    }

    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
      builder.setJustificationMode(justificationMode)
    }

    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
      builder.setUseLineSpacingFromFallbacks(true)
    }

    // Leave the platform default in place unless a style was requested, so text without these props
    // lays out exactly as before.
    if (
        Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU &&
            (lineBreakStyle != LineBreakConfig.LINE_BREAK_STYLE_NONE ||
                lineBreakWordStyle != LineBreakConfig.LINE_BREAK_WORD_STYLE_NONE)
    ) {
      builder.setLineBreakConfig(
          LineBreakConfig.Builder()
              .setLineBreakStyle(lineBreakStyle)
              .setLineBreakWordStyle(lineBreakWordStyle)
              .build()
      )
    }

    // Android shifts negative (left-side) start overhang itself. RTL start overhang is on the
    // right, so createLayout reserves that space in a second pass while preserving the EXACT Yoga
    // measurement returned to the caller.
    if (Build.VERSION.SDK_INT >= VERSION_CODE_VANILLA_ICE_CREAM) {
      setUseBoundsForWidth(builder, enableStartOverhang)
      setShiftDrawingOffsetForStartOverhang(builder, shiftDrawingOffsetForStartOverhang)
    }

    return builder.build()
  }

  /**
   * Sets attributes on the TextPaint, used for content outside the Spannable text, like for empty
   * strings, or newlines after the last trailing character
   */
  @JvmStatic
  fun updateTextPaint(
      paint: TextPaint,
      baseTextAttributes: TextAttributeProps,
      assets: AssetManager,
      fontWeightAdjustment: Int,
  ) {
    if (baseTextAttributes.fontSize != ReactConstants.UNSET) {
      paint.textSize = baseTextAttributes.fontSize.toFloat()
    }

    if (baseTextAttributes.isLetterSpacingSet) {
      paint.letterSpacing = baseTextAttributes.letterSpacing
    }

    if (
        baseTextAttributes.fontStyle != ReactConstants.UNSET ||
            baseTextAttributes.fontWeight != ReactConstants.UNSET ||
            baseTextAttributes.fontFeatureSettings != null ||
            baseTextAttributes.fontVariationSettings != null ||
            baseTextAttributes.fontFamily != null
    ) {
      val typeface =
          ReactTypefaceUtils.applyStyles(
              null,
              baseTextAttributes.fontStyle,
              baseTextAttributes.fontWeight,
              baseTextAttributes.fontFamily,
              assets,
          )
      paint.setTypeface(
          ReactTypefaceUtils.applyFontWeightAdjustment(typeface, fontWeightAdjustment),
      )

      if (
          baseTextAttributes.fontStyle != ReactConstants.UNSET &&
              baseTextAttributes.fontStyle != typeface.style
      ) {
        // https://cs.android.com/android/platform/superproject/main/+/main:frameworks/base/core/java/android/widget/TextView.java;l=2536;drc=d262a68a1e0c3b640274b094a7f1e3a5b75563e9
        val missingStyle = baseTextAttributes.fontStyle and typeface.style.inv()
        paint.isFakeBoldText = missingStyle and Typeface.BOLD != 0
        paint.textSkewX = if ((missingStyle and Typeface.ITALIC) != 0) -0.25f else 0f
      }

      paint.isSubpixelText = true
      paint.isLinearText = true
    } else {
      val typeface = ReactTypefaceUtils.applyFontWeightAdjustment(null, fontWeightAdjustment)
      if (typeface != null) {
        paint.setTypeface(typeface)
      }
    }

    paint.fontFeatureSettings = baseTextAttributes.fontFeatureSettings
    ReactTypefaceUtils.applyFontVariationSettings(paint, baseTextAttributes.fontVariationSettings)
  }

  /**
   * WARNING: This paint should not be used for any layouts which may escape TextLayoutManager, as
   * they may need to be drawn later, and may not safely be reused
   */
  private fun scratchPaintWithAttributes(
      baseTextAttributes: TextAttributeProps,
      assets: AssetManager,
      fontWeightAdjustment: Int,
  ): TextPaint {
    val paint = checkNotNull(textPaintInstance.get())
    resetTextPaint(paint, 12f)
    updateTextPaint(paint, baseTextAttributes, assets, fontWeightAdjustment)
    return paint
  }

  /** Clears every attribute [updateTextPaint] may set, so a reused paint starts from defaults. */
  @JvmStatic
  fun resetTextPaint(paint: TextPaint, textSize: Float) {
    paint.setTypeface(null)
    paint.textSize = textSize
    paint.letterSpacing = 0f
    paint.fontFeatureSettings = null
    paint.isFakeBoldText = false
    paint.textSkewX = 0f
    paint.isSubpixelText = false
    paint.isLinearText = false
    ReactTypefaceUtils.applyFontVariationSettings(paint, null)
  }

  private fun newPaintWithAttributes(
      baseTextAttributes: TextAttributeProps,
      assets: AssetManager,
      fontWeightAdjustment: Int,
  ): TextPaint {
    val paint = TextPaint(TextPaint.ANTI_ALIAS_FLAG)
    paint.density = DisplayMetricsHolder.getScreenDisplayMetrics().density
    updateTextPaint(paint, baseTextAttributes, assets, fontWeightAdjustment)
    return paint
  }

  @OptIn(UnstableReactNativeAPI::class)
  private fun createLayoutForMeasurement(
      assets: AssetManager,
      fontWeightAdjustment: Int,
      attributedString: MapBuffer,
      paragraphAttributes: MapBuffer,
      width: Float,
      widthYogaMeasureMode: YogaMeasureMode,
      height: Float,
      heightYogaMeasureMode: YogaMeasureMode,
      reactTextViewManagerCallback: ReactTextViewManagerCallback?,
      textEffectRegistry: TextEffectRegistry? = null,
      spannableCacheOwner: ReactContext? = null,
  ): Layout? {
    val text: Spannable
    val paint: TextPaint
    if (attributedString.contains(AS_KEY_CACHE_ID)) {
      val cacheId = attributedString.getInt(AS_KEY_CACHE_ID)
      // The instance's map is gone once FabricUIManager.invalidate() ran; a layout of that
      // instance still in flight measures nothing.
      val cache = spannableCacheOwner?.let { getSpannableCache(it) } ?: return null
      text =
          cache[cacheId]
              ?: run {
                // Only ReactEditText.finalize() evicts within a live instance, so this means a
                // collected view's shadow node is still being measured.
                ReactSoftExceptionLogger.logSoftException(
                    TAG,
                    ReactNoCrashSoftException("No cached spannable for TextInput $cacheId"),
                )
                return null
              }
      paint = text.getSpans(0, 0, ReactTextPaintHolderSpan::class.java)[0].textPaint
    } else {
      text =
          getOrCreateSpannableForText(
              assets,
              fontWeightAdjustment,
              attributedString,
              reactTextViewManagerCallback,
              textEffectRegistry,
          )
      val baseTextAttributes =
          TextAttributeProps.fromMapBuffer(attributedString.getMapBuffer(AS_KEY_BASE_ATTRIBUTES))
      paint = scratchPaintWithAttributes(baseTextAttributes, assets, fontWeightAdjustment)
    }

    return createLayout(
            text,
            paint,
            attributedString,
            paragraphAttributes,
            width,
            widthYogaMeasureMode,
            height,
            heightYogaMeasureMode,
        )
        .layout
  }

  @VisibleForTesting
  internal fun createLayout(
      text: Spannable,
      paint: TextPaint,
      attributedString: MapBuffer,
      paragraphAttributes: MapBuffer,
      width: Float,
      widthYogaMeasureMode: YogaMeasureMode,
      height: Float,
      heightYogaMeasureMode: YogaMeasureMode,
  ): CreateLayoutResult {
    var boring = isBoring(text, paint)

    val textBreakStrategy =
        TextAttributeProps.getTextBreakStrategy(
            paragraphAttributes.getString(PA_KEY_TEXT_BREAK_STRATEGY),
        )
    val includeFontPadding =
        if (paragraphAttributes.contains(PA_KEY_INCLUDE_FONT_PADDING))
            paragraphAttributes.getBoolean(PA_KEY_INCLUDE_FONT_PADDING)
        else DEFAULT_INCLUDE_FONT_PADDING
    val hyphenationFrequency =
        TextAttributeProps.getHyphenationFrequency(
            paragraphAttributes.getString(PA_KEY_HYPHENATION_FREQUENCY),
        )
    val lineBreakStyle =
        TextAttributeProps.getLineBreakStyle(
            if (paragraphAttributes.contains(PA_KEY_LINE_BREAK))
                paragraphAttributes.getString(PA_KEY_LINE_BREAK)
            else null,
        )
    val lineBreakWordStyle =
        TextAttributeProps.getLineBreakWordStyle(
            if (paragraphAttributes.contains(PA_KEY_WORD_BREAK))
                paragraphAttributes.getString(PA_KEY_WORD_BREAK)
            else null,
        )
    val adjustFontSizeToFit =
        if (paragraphAttributes.contains(PA_KEY_ADJUST_FONT_SIZE_TO_FIT))
            paragraphAttributes.getBoolean(PA_KEY_ADJUST_FONT_SIZE_TO_FIT)
        else DEFAULT_ADJUST_FONT_SIZE_TO_FIT
    val maximumNumberOfLines =
        if (paragraphAttributes.contains(PA_KEY_MAX_NUMBER_OF_LINES))
            paragraphAttributes.getInt(PA_KEY_MAX_NUMBER_OF_LINES)
        else ReactConstants.UNSET
    val ellipsizeMode =
        if (paragraphAttributes.contains(PA_KEY_ELLIPSIZE_MODE))
            TextAttributeProps.getEllipsizeMode(
                paragraphAttributes.getString(PA_KEY_ELLIPSIZE_MODE),
            )
        else null

    // T226571629: textAlign should be moved to ParagraphAttributes
    val firstFragmentAttrs = firstFragmentTextAttributes(attributedString)
    val alignmentAttr =
        if (
            firstFragmentAttrs != null &&
                firstFragmentAttrs.contains(TextAttributeProps.TA_KEY_ALIGNMENT)
        ) {
          firstFragmentAttrs.getString(TextAttributeProps.TA_KEY_ALIGNMENT)
        } else {
          null
        }
    val isParagraphRTL =
        firstFragmentAttrs != null &&
            firstFragmentAttrs.contains(TextAttributeProps.TA_KEY_LAYOUT_DIRECTION) &&
            TextAttributeProps.getLayoutDirection(
                firstFragmentAttrs.getString(TextAttributeProps.TA_KEY_LAYOUT_DIRECTION),
            ) == LayoutDirection.RTL
    val alignment = getTextAlignment(attributedString, text, alignmentAttr, isParagraphRTL)
    val justificationMode = getTextJustificationMode(alignmentAttr)

    if (adjustFontSizeToFit) {
      val minimumFontSize =
          if (paragraphAttributes.contains(PA_KEY_MINIMUM_FONT_SIZE))
              paragraphAttributes.getDouble(PA_KEY_MINIMUM_FONT_SIZE).toFloat()
          else Float.NaN
      val minimumFontScale =
          if (paragraphAttributes.contains(PA_KEY_MINIMUM_FONT_SCALE))
              paragraphAttributes.getDouble(PA_KEY_MINIMUM_FONT_SCALE).toFloat()
          else Float.NaN

      adjustSpannableFontToFit(
          text,
          width,
          YogaMeasureMode.EXACTLY,
          height,
          heightYogaMeasureMode,
          minimumFontSize,
          minimumFontScale,
          maximumNumberOfLines,
          includeFontPadding,
          textBreakStrategy,
          hyphenationFrequency,
          lineBreakStyle,
          lineBreakWordStyle,
          alignment,
          justificationMode,
          paint,
      )
      // The spans and paint now hold the fitted font size. Re-measure so the final layout does not
      // keep the line metrics of the original, larger font.
      if (boring != null) {
        boring = isBoring(text, paint)
      }
    }

    var layout =
        createLayout(
            text,
            boring,
            width,
            widthYogaMeasureMode,
            includeFontPadding,
            textBreakStrategy,
            hyphenationFrequency,
            lineBreakStyle,
            lineBreakWordStyle,
            alignment,
            justificationMode,
            ellipsizeMode,
            maximumNumberOfLines,
            paint,
        )

    if (
        widthYogaMeasureMode == YogaMeasureMode.AT_MOST &&
            paragraphAttributes.contains(PA_KEY_TEXT_WIDTH_MODE) &&
            paragraphAttributes.getString(PA_KEY_TEXT_WIDTH_MODE) == TEXT_WIDTH_MODE_LONGEST_LINE
    ) {
      val lineCount = calculateLineCount(layout, maximumNumberOfLines)
      val longestLineWidth = longestLineWidth(layout, lineCount)
      val tightenedWidth = max(1, ceil(longestLineWidth).toInt())
      if (tightenedWidth < layout.width) {
        val tightenedLayout =
            buildLayout(
                text,
                tightenedWidth,
                includeFontPadding,
                textBreakStrategy,
                hyphenationFrequency,
                lineBreakStyle,
                lineBreakWordStyle,
                alignment,
                justificationMode,
                ellipsizeMode,
                maximumNumberOfLines,
                paint,
                /* enableStartOverhang = */ false,
            )
        if (calculateLineCount(tightenedLayout, maximumNumberOfLines) == lineCount) {
          layout = tightenedLayout
        }
      }
    }

    return CreateLayoutResult(
        layout,
        textBreakStrategy,
        justificationMode,
    )
  }

  @JvmStatic
  @OptIn(UnstableReactNativeAPI::class)
  fun createPreparedLayout(
      assets: AssetManager,
      attributedString: ReadableMapBuffer,
      paragraphAttributes: ReadableMapBuffer,
      width: Float,
      widthYogaMeasureMode: YogaMeasureMode,
      height: Float,
      heightYogaMeasureMode: YogaMeasureMode,
      reactTextViewManagerCallback: ReactTextViewManagerCallback?,
      textEffectRegistry: TextEffectRegistry? = null,
  ): PreparedLayout =
      createPreparedLayout(
          assets,
          0,
          attributedString,
          paragraphAttributes,
          width,
          widthYogaMeasureMode,
          height,
          heightYogaMeasureMode,
          reactTextViewManagerCallback,
          textEffectRegistry,
      )

  @JvmStatic
  @OptIn(UnstableReactNativeAPI::class)
  fun createPreparedLayout(
      assets: AssetManager,
      fontWeightAdjustment: Int,
      attributedString: ReadableMapBuffer,
      paragraphAttributes: ReadableMapBuffer,
      width: Float,
      widthYogaMeasureMode: YogaMeasureMode,
      height: Float,
      heightYogaMeasureMode: YogaMeasureMode,
      reactTextViewManagerCallback: ReactTextViewManagerCallback?,
      textEffectRegistry: TextEffectRegistry? = null,
  ): PreparedLayout {
    val fragments = attributedString.getMapBuffer(AS_KEY_FRAGMENTS)
    val baseTextAttributes =
        TextAttributeProps.fromMapBuffer(attributedString.getMapBuffer(AS_KEY_BASE_ATTRIBUTES))
    var firstFragmentProps: TextAttributeProps? = null
    if (ReactNativeFeatureFlags.enablePlainTextLayoutAndroid() && fragments.count == 1) {
      val fragment = fragments.getMapBuffer(0)
      val props = TextAttributeProps.fromMapBuffer(fragment.getMapBuffer(FR_KEY_TEXT_ATTRIBUTES))
      createPlainTextPreparedLayout(
              assets,
              fontWeightAdjustment,
              attributedString,
              fragment,
              props,
              baseTextAttributes,
              paragraphAttributes,
              width,
              widthYogaMeasureMode,
              height,
              heightYogaMeasureMode,
              reactTextViewManagerCallback,
          )
          ?.let {
            return it
          }
      firstFragmentProps = props
    }

    val reactTags = IntArray(fragments.count)
    val text =
        createSpannableFromAttributedString(
            assets,
            fontWeightAdjustment,
            fragments,
            reactTextViewManagerCallback,
            reactTags,
            textEffectRegistry,
            firstFragmentProps,
        )
    return createPreparedLayout(
        text,
        newPaintWithAttributes(baseTextAttributes, assets, fontWeightAdjustment),
        reactTags,
        baseTextAttributes,
        attributedString,
        paragraphAttributes,
        width,
        widthYogaMeasureMode,
        height,
        heightYogaMeasureMode,
    )
  }

  @OptIn(UnstableReactNativeAPI::class)
  private fun createPreparedLayout(
      text: Spannable,
      paint: TextPaint,
      reactTags: IntArray,
      baseTextAttributes: TextAttributeProps,
      attributedString: ReadableMapBuffer,
      paragraphAttributes: ReadableMapBuffer,
      width: Float,
      widthYogaMeasureMode: YogaMeasureMode,
      height: Float,
      heightYogaMeasureMode: YogaMeasureMode,
  ): PreparedLayout {
    val result =
        createLayout(
            text,
            paint,
            attributedString,
            paragraphAttributes,
            width,
            widthYogaMeasureMode,
            height,
            heightYogaMeasureMode,
        )

    val maximumNumberOfLines =
        if (paragraphAttributes.contains(PA_KEY_MAX_NUMBER_OF_LINES))
            paragraphAttributes.getInt(PA_KEY_MAX_NUMBER_OF_LINES)
        else ReactConstants.UNSET

    val verticalOffset =
        getVerticalOffset(
            result.layout,
            paragraphAttributes,
            height,
            heightYogaMeasureMode,
            maximumNumberOfLines,
        )

    return PreparedLayout(
        result.layout,
        maximumNumberOfLines,
        verticalOffset,
        reactTags,
        result.textBreakStrategy,
        result.justificationMode,
        baseTextAttributes,
        // `result.layout.text` may be ellipsized; keep the full text for a11y.
        sourceText = text,
    )
  }

  /**
   * Lays out text made of a single fragment whose only styles are its font, size, letter spacing
   * and color, and whose font metrics are its paragraph's base attributes, as text without style
   * spans. The paint made from the base attributes, with the fragment's color, measures and draws
   * it the same as the spans would. Android then measures and draws the text without walking style
   * spans. Returns null for any other text.
   */
  @OptIn(UnstableReactNativeAPI::class)
  private fun createPlainTextPreparedLayout(
      assets: AssetManager,
      fontWeightAdjustment: Int,
      attributedString: ReadableMapBuffer,
      fragment: MapBuffer,
      props: TextAttributeProps,
      baseTextAttributes: TextAttributeProps,
      paragraphAttributes: ReadableMapBuffer,
      width: Float,
      widthYogaMeasureMode: YogaMeasureMode,
      height: Float,
      heightYogaMeasureMode: YogaMeasureMode,
      reactTextViewManagerCallback: ReactTextViewManagerCallback?,
  ): PreparedLayout? {
    // A callback may read or add spans, which this text doesn't have.
    if (postProcessesSpannables(reactTextViewManagerCallback)) {
      return null
    }
    if (fragment.contains(FR_KEY_IS_ATTACHMENT) && fragment.getBoolean(FR_KEY_IS_ATTACHMENT)) {
      return null
    }
    // Font size fitting changes the size spans, which this text does not have.
    if (
        paragraphAttributes.contains(PA_KEY_ADJUST_FONT_SIZE_TO_FIT) &&
            paragraphAttributes.getBoolean(PA_KEY_ADJUST_FONT_SIZE_TO_FIT)
    ) {
      return null
    }
    if (!isPlainTextFragment(props)) {
      return null
    }
    // Android measures some things with the paint alone, which spanned text keeps at the base
    // attributes: the ellipsis, and the empty line after a trailing newline. Those only match when
    // the fragment's font metrics are the base's.
    if (!hasBaseFontMetrics(props, baseTextAttributes)) {
      return null
    }
    val string = TextTransform.apply(fragment.getString(FR_KEY_STRING), props.textTransform)

    val text = SpannableString(string)
    // Touch handling finds the fragment under a touch through this span.
    text.setSpan(ReactFragmentIndexSpan(0), 0, text.length, Spannable.SPAN_INCLUSIVE_INCLUSIVE)

    // The fragment's font metrics are the base attributes', which the paint has already, so only
    // the color is left to apply.
    val paint = newPaintWithAttributes(baseTextAttributes, assets, fontWeightAdjustment)
    if (props.isColorSet) {
      props.color?.let { paint.color = it }
    }
    val reactTag =
        if (fragment.contains(FR_KEY_REACT_TAG)) fragment.getInt(FR_KEY_REACT_TAG) else View.NO_ID

    return createPreparedLayout(
        text,
        paint,
        intArrayOf(reactTag),
        baseTextAttributes,
        attributedString,
        paragraphAttributes,
        width,
        widthYogaMeasureMode,
        height,
        heightYogaMeasureMode,
    )
  }

  private fun postProcessesSpannables(callback: ReactTextViewManagerCallback?): Boolean =
      when (callback) {
        null -> false
        // A subclass may override onPostProcessSpannable itself.
        else ->
            when (callback.javaClass) {
              PreparedLayoutTextViewManager::class.java ->
                  (callback as PreparedLayoutTextViewManager).postProcessesSpannables
              ReactTextViewManager::class.java ->
                  (callback as ReactTextViewManager).postProcessesSpannables
              else -> true
            }
      }

  private fun hasBaseFontMetrics(
      props: TextAttributeProps,
      base: TextAttributeProps,
  ): Boolean =
      props.fontSize == base.fontSize &&
          props.fontStyle == base.fontStyle &&
          props.fontWeight == base.fontWeight &&
          props.fontFamily == base.fontFamily &&
          props.fontFeatureSettings == base.fontFeatureSettings &&
          props.fontVariationSettings == base.fontVariationSettings &&
          props.isLetterSpacingSet == base.isLetterSpacingSet &&
          (!props.isLetterSpacingSet || props.letterSpacing == base.letterSpacing)

  /**
   * Whether every span [buildSpannableFromFragmentsOptimized] creates for this fragment can be
   * replaced by paint attributes. Spans that draw nothing (a transparent background, full opacity)
   * don't count.
   */
  private fun isPlainTextFragment(props: TextAttributeProps): Boolean =
      !isInlineInteractiveRole(props.role, props.accessibilityRole) &&
          !(props.isBackgroundColorSet && Color.alpha(props.backgroundColor ?: 0) != 0) &&
          (props.opacity.isNaN() || props.opacity == 1f) &&
          !props.isUnderlineTextDecorationSet &&
          !props.isLineThroughTextDecorationSet &&
          !((props.textShadowOffsetDx != 0f ||
              props.textShadowOffsetDy != 0f ||
              props.textShadowRadius != 0f) && Color.alpha(props.textShadowColor) != 0) &&
          props.lineHeight.isNaN() &&
          props.textEffects.isEmpty()

  /**
   * How much taller rounding line heights up to whole pixels made a layout than the line heights
   * its text asks for. StaticLayout applies every line height span in a paragraph to each of its
   * lines, and the last one sets the line's height.
   */
  private fun lineHeightRounding(layout: Layout): Float {
    val text = layout.text as? Spanned ?: return 0f
    var rounding = 0f
    for (line in 0 until layout.lineCount) {
      val lineStart = layout.getLineStart(line)
      val paragraphStart = TextUtils.lastIndexOf(text, '\n', lineStart - 1) + 1
      val paragraphEnd =
          TextUtils.indexOf(text, '\n', lineStart).let { if (it < 0) text.length else it }
      val span =
          text.getSpans(paragraphStart, paragraphEnd, CustomLineHeightSpan::class.java).lastOrNull()
              ?: continue
      rounding += span.lineHeight - span.height
    }
    return rounding
  }

  @JvmStatic
  fun adjustSpannableFontToFit(
      text: Spannable,
      width: Float,
      widthYogaMeasureMode: YogaMeasureMode,
      height: Float,
      heightYogaMeasureMode: YogaMeasureMode,
      minimumFontSizeAttr: Float,
      minimumFontScale: Float,
      maximumNumberOfLines: Int,
      includeFontPadding: Boolean,
      textBreakStrategy: Int,
      hyphenationFrequency: Int,
      lineBreakStyle: Int,
      lineBreakWordStyle: Int,
      alignment: Layout.Alignment,
      justificationMode: Int,
      paint: TextPaint,
  ) {
    var boring = isBoring(text, paint)
    var layout: Layout

    // Find the largest font size used in the spannable to use as a starting point.
    var currentFontSize = 0
    val spans = text.getSpans(0, text.length, ReactAbsoluteSizeSpan::class.java)
    for (span in spans) {
      currentFontSize = max(currentFontSize, span.size)
    }

    // An explicit minimum font size wins over minimumFontScale, which is applied to the largest
    // font size in the spannable. The 4dp floor matches the iOS implementation.
    val absoluteMinimumFontSize = 4.dpToPx().toInt()
    val minimumFontSize =
        when {
          !minimumFontSizeAttr.isNaN() -> minimumFontSizeAttr.toInt()
          !minimumFontScale.isNaN() && minimumFontScale > 0f ->
              max((minimumFontScale * currentFontSize).toInt(), absoluteMinimumFontSize)
          else -> absoluteMinimumFontSize
        }
    currentFontSize = max(currentFontSize, minimumFontSize)

    var intervalStart = minimumFontSize
    var intervalEnd = currentFontSize
    var previousFontSize = currentFontSize

    // `true` instead of `intervalStart != intervalEnd` so that the last iteration where both are at
    // the same size goes through and updates all relevant objects with the final font size
    while (true) {
      // Always use the point closer to the end of the interval, this way at the end when
      // end - start == 1, we land at current = end instead of current = start. In the first case
      // one measurement may be enough if intervalEnd is small enough to fit. In the second case
      // we always end up doing two measurements to check whether intervalEnd would fit.
      val currentFontSize = (intervalStart + intervalEnd + 1) / 2

      val ratio = currentFontSize.toFloat() / previousFontSize.toFloat()
      paint.textSize = max((paint.textSize * ratio).toInt(), minimumFontSize).toFloat()

      val sizeSpans = text.getSpans(0, text.length, ReactAbsoluteSizeSpan::class.java)
      for (span in sizeSpans) {
        text.setSpan(
            ReactAbsoluteSizeSpan(max((span.size * ratio).toInt(), minimumFontSize)),
            text.getSpanStart(span),
            text.getSpanEnd(span),
            text.getSpanFlags(span),
        )
        text.removeSpan(span)
      }
      if (boring != null) {
        boring = isBoring(text, paint)
      }
      layout =
          createLayout(
              text,
              boring,
              width,
              widthYogaMeasureMode,
              includeFontPadding,
              textBreakStrategy,
              hyphenationFrequency,
              lineBreakStyle,
              lineBreakWordStyle,
              alignment,
              justificationMode,
              null,
              ReactConstants.UNSET,
              paint,
          )

      if (intervalStart == intervalEnd) {
        // everything is updated at this point
        break
      }

      val singleLineTextExceedsWidth = text.length == 1 && layout.getLineWidth(0) > width
      val exceedsHeight =
          heightYogaMeasureMode != YogaMeasureMode.UNDEFINED &&
              layout.height > height + PIXEL_SIZE_TOLERANCE &&
              layout.height - lineHeightRounding(layout) > height + PIXEL_SIZE_TOLERANCE
      val exceedsMaximumNumberOfLines =
          maximumNumberOfLines != ReactConstants.UNSET &&
              maximumNumberOfLines != 0 &&
              layout.lineCount > maximumNumberOfLines

      if (
          currentFontSize > minimumFontSize &&
              (exceedsMaximumNumberOfLines || exceedsHeight || singleLineTextExceedsWidth)
      ) {
        // Text doesn't fit the constraints. If intervalEnd - intervalStart == 1, it's known that
        // the correct font size is intervalStart. Set intervalEnd to match intervalStart and do one
        // more iteration to update layout correctly.
        intervalEnd = if (intervalEnd - intervalStart == 1) intervalStart else currentFontSize
      } else {
        // Text fits the constraints
        intervalStart = currentFontSize
      }

      previousFontSize = currentFontSize
    }
  }

  @JvmStatic
  @OptIn(UnstableReactNativeAPI::class)
  fun measureText(
      assets: AssetManager,
      attributedString: MapBuffer,
      paragraphAttributes: MapBuffer,
      width: Float,
      widthYogaMeasureMode: YogaMeasureMode,
      height: Float,
      heightYogaMeasureMode: YogaMeasureMode,
      reactTextViewManagerCallback: ReactTextViewManagerCallback?,
      attachmentsPositions: FloatArray?,
      textEffectRegistry: TextEffectRegistry? = null,
  ): Long =
      measureText(
          assets,
          0,
          attributedString,
          paragraphAttributes,
          width,
          widthYogaMeasureMode,
          height,
          heightYogaMeasureMode,
          reactTextViewManagerCallback,
          attachmentsPositions,
          textEffectRegistry,
      )

  @JvmStatic
  @OptIn(UnstableReactNativeAPI::class)
  fun measureText(
      assets: AssetManager,
      fontWeightAdjustment: Int,
      attributedString: MapBuffer,
      paragraphAttributes: MapBuffer,
      width: Float,
      widthYogaMeasureMode: YogaMeasureMode,
      height: Float,
      heightYogaMeasureMode: YogaMeasureMode,
      reactTextViewManagerCallback: ReactTextViewManagerCallback?,
      attachmentsPositions: FloatArray?,
      textEffectRegistry: TextEffectRegistry? = null,
      spannableCacheOwner: ReactContext? = null,
  ): Long {
    // TODO(5578671): Handle text direction (see View#getTextDirectionHeuristic)
    val layout =
        createLayoutForMeasurement(
            assets,
            fontWeightAdjustment,
            attributedString,
            paragraphAttributes,
            width,
            widthYogaMeasureMode,
            height,
            heightYogaMeasureMode,
            reactTextViewManagerCallback,
            textEffectRegistry,
            spannableCacheOwner,
        ) ?: return YogaMeasureOutput.make(0f, 0f)

    val maximumNumberOfLines =
        if (paragraphAttributes.contains(PA_KEY_MAX_NUMBER_OF_LINES))
            paragraphAttributes.getInt(PA_KEY_MAX_NUMBER_OF_LINES)
        else ReactConstants.UNSET

    val text = layout.text as Spanned

    val calculatedLineCount = calculateLineCount(layout, maximumNumberOfLines)
    val calculatedWidth =
        calculateWidth(layout, text, width, widthYogaMeasureMode, calculatedLineCount)
    val calculatedHeight =
        calculateHeight(layout, height, heightYogaMeasureMode, calculatedLineCount)

    if (attachmentsPositions != null) {
      var attachmentIndex = 0
      var lastAttachmentFoundInSpan: Int

      val metrics = AttachmentMetrics()
      var i = 0
      while (i < text.length) {
        lastAttachmentFoundInSpan =
            nextAttachmentMetrics(
                layout,
                text,
                calculatedWidth,
                calculatedLineCount,
                i,
                0f,
                metrics,
            )
        if (metrics.wasFound) {
          attachmentsPositions[attachmentIndex] = metrics.top.pxToDp()
          attachmentsPositions[attachmentIndex + 1] = metrics.left.pxToDp()
          attachmentIndex += 2
        }
        i = lastAttachmentFoundInSpan
      }
    }

    val widthInSP = calculatedWidth.pxToDp()
    val heightInSP = calculatedHeight.pxToDp()

    return YogaMeasureOutput.make(widthInSP, heightInSP)
  }

  @JvmStatic
  fun measurePreparedLayout(
      preparedLayout: PreparedLayout,
      width: Float,
      widthYogaMeasureMode: YogaMeasureMode,
      height: Float,
      heightYogaMeasureMode: YogaMeasureMode,
  ): FloatArray {
    val layout = preparedLayout.layout
    val text = layout.text as Spanned
    val maximumNumberOfLines = preparedLayout.maximumNumberOfLines

    val calculatedLineCount = calculateLineCount(layout, maximumNumberOfLines)
    val calculatedWidth =
        calculateWidth(layout, text, width, widthYogaMeasureMode, calculatedLineCount)
    val calculatedHeight =
        calculateHeight(layout, height, heightYogaMeasureMode, calculatedLineCount)

    if (text.getSpans(0, text.length, TextInlineViewPlaceholderSpan::class.java).isEmpty()) {
      return floatArrayOf(calculatedWidth.pxToDp(), calculatedHeight.pxToDp())
    }

    val retList = ArrayList<Float>()
    retList.add(calculatedWidth.pxToDp())
    retList.add(calculatedHeight.pxToDp())

    val metrics = AttachmentMetrics()
    var lastAttachmentFoundInSpan: Int
    run {
      var i = 0
      while (i < text.length) {
        lastAttachmentFoundInSpan =
            nextAttachmentMetrics(
                layout,
                text,
                calculatedWidth,
                calculatedLineCount,
                i,
                preparedLayout.verticalOffset,
                metrics,
            )
        if (metrics.wasFound) {
          retList.add(metrics.top.pxToDp())
          retList.add(metrics.left.pxToDp())
          retList.add(metrics.width.pxToDp())
          retList.add(metrics.height.pxToDp())
        }
        i = lastAttachmentFoundInSpan
      }
    }

    val ret = FloatArray(retList.size)
    for (i in retList.indices) {
      ret[i] = retList[i]
    }
    return ret
  }

  private fun getVerticalOffset(
      layout: Layout,
      paragraphAttributes: ReadableMapBuffer,
      height: Float,
      heightMeasureMode: YogaMeasureMode,
      maximumNumberOfLines: Int,
  ): Float {
    val textAlignVertical =
        if (paragraphAttributes.contains(PA_KEY_TEXT_ALIGN_VERTICAL))
            paragraphAttributes.getString(PA_KEY_TEXT_ALIGN_VERTICAL)
        else null

    if (textAlignVertical == null) {
      return 0f
    }

    val textHeight = layout.height
    val calculatedLineCount = calculateLineCount(layout, maximumNumberOfLines)
    val boxHeight = calculateHeight(layout, height, heightMeasureMode, calculatedLineCount)

    if (textHeight > boxHeight) {
      return 0f
    }

    when (textAlignVertical) {
      "auto",
      "top" -> return 0f
      "center" -> return (boxHeight - textHeight) / 2f
      "bottom" -> return boxHeight - textHeight
      else -> {
        FLog.w(ReactConstants.TAG, "Invalid textAlignVertical: $textAlignVertical")
        return 0f
      }
    }
  }

  private fun calculateLineCount(layout: Layout, maximumNumberOfLines: Int): Int =
      if (maximumNumberOfLines == ReactConstants.UNSET || maximumNumberOfLines == 0)
          layout.lineCount
      else min(maximumNumberOfLines, layout.lineCount)

  @VisibleForTesting
  internal fun longestLineWidth(layout: Layout, lineCount: Int): Float {
    var longestLineWidth = 0f
    for (line in 0 until lineCount) {
      val lineEnd = layout.getLineEnd(line)
      val endsWithNewLine = lineEnd > 0 && layout.text[lineEnd - 1] == '\n'
      val lineWidth = if (endsWithNewLine) layout.getLineMax(line) else layout.getLineWidth(line)
      longestLineWidth = max(longestLineWidth, lineWidth)
    }
    return longestLineWidth
  }

  private fun calculateWidth(
      layout: Layout,
      text: Spanned,
      width: Float,
      widthYogaMeasureMode: YogaMeasureMode,
      calculatedLineCount: Int,
  ): Float {
    // Our layout must be created at a physical pixel boundary, so may be sized smaller by a
    // subpixel compared to the assigned layout width.
    if (widthYogaMeasureMode == YogaMeasureMode.EXACTLY) {
      return width
    }

    return layout.width.toFloat()
  }

  private fun calculateHeight(
      layout: Layout,
      height: Float,
      heightYogaMeasureMode: YogaMeasureMode,
      calculatedLineCount: Int,
  ): Float {
    var calculatedHeight = height
    if (heightYogaMeasureMode != YogaMeasureMode.EXACTLY) {
      // StaticLayout only seems to change its height in response to maxLines when ellipsizing, so
      // we must truncate
      calculatedHeight = layout.getLineBottom(calculatedLineCount - 1).toFloat()
      if (heightYogaMeasureMode == YogaMeasureMode.AT_MOST && calculatedHeight > height) {
        calculatedHeight = height
      }
    }
    return calculatedHeight
  }

  private fun nextAttachmentMetrics(
      layout: Layout,
      text: Spanned,
      calculatedWidth: Float,
      calculatedLineCount: Int,
      i: Int,
      verticalOffset: Float,
      metrics: AttachmentMetrics,
  ): Int {
    // Calculate the positions of the attachments (views) that will be rendered inside the
    // Spanned Text. The following logic is only executed when a text contains views inside.
    // This follows a similar logic than used in pre-fabric (see ReactTextView.onLayout method).
    val lastAttachmentFoundInSpan =
        text.nextSpanTransition(i, text.length, TextInlineViewPlaceholderSpan::class.java)
    val placeholders =
        text.getSpans(i, lastAttachmentFoundInSpan, TextInlineViewPlaceholderSpan::class.java)

    if (placeholders.size == 0) {
      metrics.wasFound = false
      return lastAttachmentFoundInSpan
    }

    Assertions.assertCondition(placeholders.size == 1)
    val placeholder = placeholders[0]

    val start = text.getSpanStart(placeholder)
    val line = layout.getLineForOffset(start)
    val isLineTruncated = layout.getEllipsisCount(line) > 0
    val isAttachmentTruncated =
        line > calculatedLineCount ||
            (isLineTruncated && start >= layout.getLineStart(line) + layout.getEllipsisStart(line))
    if (isAttachmentTruncated) {
      metrics.top = Float.NaN
      metrics.left = Float.NaN
    } else {
      val placeholderWidth = placeholder.width.toFloat()
      val placeholderHeight = placeholder.height.toFloat()

      // Calculate if the direction of the placeholder character is Right-To-Left.
      val isRtlChar = layout.isRtlCharAt(start)
      val isRtlParagraph = layout.getParagraphDirection(line) == Layout.DIR_RIGHT_TO_LEFT

      // The direction of the paragraph may not be exactly the direction the string is heading in at
      // the position of the placeholder. So, if the direction of the character is the same as the
      // paragraph use primary, secondary otherwise.
      val characterAndParagraphDirectionMatch = isRtlParagraph == isRtlChar
      var placeholderLeftPosition =
          if (characterAndParagraphDirectionMatch) layout.getPrimaryHorizontal(start)
          else layout.getSecondaryHorizontal(start)
      if (isRtlChar) {
        placeholderLeftPosition -= placeholderWidth
      }

      // Vertically align the inline view to the baseline of the line of text.
      val placeholderTopPosition = layout.getLineBaseline(line) - placeholderHeight

      // The attachment array returns the positions of each of the attachments as
      metrics.top = placeholderTopPosition
      metrics.left = placeholderLeftPosition
    }

    // The text may be vertically aligned to the top, center, or bottom of the container. This is
    // not captured in the Layout, but rather applied separately. We need to account for this here.
    metrics.top += verticalOffset

    metrics.wasFound = true
    metrics.width = placeholder.width.toFloat()
    metrics.height = placeholder.height.toFloat()
    return lastAttachmentFoundInSpan
  }

  @JvmStatic
  @OptIn(UnstableReactNativeAPI::class)
  fun measureLines(
      assetManager: AssetManager,
      attributedString: MapBuffer,
      paragraphAttributes: MapBuffer,
      width: Float,
      height: Float,
      reactTextViewManagerCallback: ReactTextViewManagerCallback?,
      textEffectRegistry: TextEffectRegistry? = null,
  ): WritableArray =
      measureLines(
          assetManager,
          0,
          attributedString,
          paragraphAttributes,
          width,
          height,
          reactTextViewManagerCallback,
          textEffectRegistry,
      )

  @JvmStatic
  @OptIn(UnstableReactNativeAPI::class)
  fun measureLines(
      assetManager: AssetManager,
      fontWeightAdjustment: Int,
      attributedString: MapBuffer,
      paragraphAttributes: MapBuffer,
      width: Float,
      height: Float,
      reactTextViewManagerCallback: ReactTextViewManagerCallback?,
      textEffectRegistry: TextEffectRegistry? = null,
  ): WritableArray {
    val layout =
        createLayoutForMeasurement(
            assetManager,
            fontWeightAdjustment,
            attributedString,
            paragraphAttributes,
            width,
            YogaMeasureMode.EXACTLY,
            height,
            YogaMeasureMode.EXACTLY,
            reactTextViewManagerCallback,
            textEffectRegistry,
        )!!
    return FontMetricsUtil.getFontMetrics(
        layout.text,
        layout,
        DisplayMetricsHolder.getScreenDisplayMetrics(),
    )
  }

  private fun isBoring(text: Spannable, paint: TextPaint): BoringLayout.Metrics? {
    val metrics =
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU) {
          BoringLayout.isBoring(text, paint)
        } else {
          // Default to include fallback line spacing on Android 13+, like TextView
          // https://cs.android.com/android/_/android/platform/frameworks/base/+/78c774defb238c05c42b34a12b6b3b0c64844ed7
          BoringLayout.isBoring(text, paint, TextDirectionHeuristics.FIRSTSTRONG_LTR, true, null)
        }

    // BoringLayout.isBoring() sometimes thinks text width is negative for some strings, even on
    // Android 15+. Fallback to StaticLayout.
    if (metrics == null || metrics.width < 0) {
      return null
    }

    return metrics
  }

  internal class CreateLayoutResult(
      val layout: Layout,
      val textBreakStrategy: Int,
      val justificationMode: Int,
  )

  private class AttachmentMetrics {
    var wasFound: Boolean = false
    var top: Float = 0f
    var left: Float = 0f
    var width: Float = 0f
    var height: Float = 0f
  }

  private fun jsonStringToReadableMap(json: String?): ReadableMap? {
    if (json == null) return null
    return try {
      jsonObjectToReadableMap(JSONObject(json))
    } catch (_: Exception) {
      null
    }
  }

  private fun jsonObjectToReadableMap(jsonObject: JSONObject): JavaOnlyMap {
    val map = JavaOnlyMap()
    val keys = jsonObject.keys()
    while (keys.hasNext()) {
      val key = keys.next()
      putJsonValue(map, key, jsonObject.get(key))
    }
    return map
  }

  private fun jsonArrayToReadableArray(jsonArray: JSONArray): JavaOnlyArray {
    val array = JavaOnlyArray()
    for (i in 0 until jsonArray.length()) {
      pushJsonValue(array, jsonArray.get(i))
    }
    return array
  }

  private fun putJsonValue(map: JavaOnlyMap, key: String, value: Any) {
    when (value) {
      JSONObject.NULL -> map.putNull(key)
      is Boolean -> map.putBoolean(key, value)
      is Number -> map.putDouble(key, value.toDouble())
      is String -> map.putString(key, value)
      is JSONObject -> map.putMap(key, jsonObjectToReadableMap(value))
      is JSONArray -> map.putArray(key, jsonArrayToReadableArray(value))
      else ->
          FLog.w(
              ReactConstants.TAG,
              "Unsupported text effect prop type for key $key: ${value.javaClass.name}",
          )
    }
  }

  private fun pushJsonValue(array: JavaOnlyArray, value: Any) {
    when (value) {
      JSONObject.NULL -> array.pushNull()
      is Boolean -> array.pushBoolean(value)
      is Number -> array.pushDouble(value.toDouble())
      is String -> array.pushString(value)
      is JSONObject -> array.pushMap(jsonObjectToReadableMap(value))
      is JSONArray -> array.pushArray(jsonArrayToReadableArray(value))
      else ->
          FLog.w(
              ReactConstants.TAG,
              "Unsupported text effect prop type: ${value.javaClass.name}",
          )
    }
  }
}
