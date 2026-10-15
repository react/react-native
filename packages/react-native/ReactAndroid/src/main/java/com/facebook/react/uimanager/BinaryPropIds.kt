/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:OptIn(UnstableReactNativeAPI::class)

package com.facebook.react.uimanager

import com.facebook.react.common.annotations.UnstableReactNativeAPI

/**
 * Ids of the props in the binary props records of the core components, mirroring C++
 * `BinaryPropIds.h`: View from 1, and the props each other component adds from 512. Text attributes
 * named like a View prop reuse the View id. binary-props-tables.json pins these tables on both
 * sides.
 */
@UnstableReactNativeAPI
public object BinaryPropIds {
  /**
   * The id of a Raw record that holds a component's own section, mirroring C++
   * `binaryComponentSectionId`. No prop has it: generated delegates and the map fallback skip it.
   */
  public const val COMPONENT_SECTION: Int = 0

  /** View prop ids. */
  public object View {
    public const val ELEVATION: Int = 1
    public const val FOCUSABLE: Int = 2
    public const val NEEDS_OFFSCREEN_ALPHA_COMPOSITING: Int = 3
    public const val RENDER_TO_HARDWARE_TEXTURE_ANDROID: Int = 4
    public const val SCREEN_READER_FOCUSABLE: Int = 5
    public const val ACCESSIBILITY_COLLECTION: Int = 6
    public const val ACCESSIBILITY_COLLECTION_ITEM: Int = 7
    public const val ROLE: Int = 8
    public const val OPACITY: Int = 9
    public const val BACKGROUND_COLOR: Int = 10
    public const val OUTLINE_COLOR: Int = 11
    public const val OUTLINE_OFFSET: Int = 12
    public const val OUTLINE_STYLE: Int = 13
    public const val OUTLINE_WIDTH: Int = 14
    public const val SHADOW_COLOR: Int = 15
    public const val SHADOW_OPACITY: Int = 16
    public const val SHADOW_RADIUS: Int = 17
    public const val SHOULD_RASTERIZE: Int = 18
    public const val COLLAPSABLE: Int = 19
    public const val REMOVE_CLIPPED_SUBVIEWS: Int = 20
    public const val COLLAPSABLE_CHILDREN: Int = 21
    public const val ON_LAYOUT: Int = 22
    public const val Z_INDEX: Int = 23
    public const val BOX_SHADOW: Int = 24
    public const val FILTER: Int = 25
    public const val BACKGROUND_IMAGE: Int = 26
    public const val BACKGROUND_SIZE: Int = 27
    public const val BACKGROUND_POSITION: Int = 28
    public const val BACKGROUND_REPEAT: Int = 29
    public const val MIX_BLEND_MODE: Int = 30
    public const val POINTER_EVENTS: Int = 31
    public const val HIT_SLOP: Int = 32
    public const val NATIVE_ID: Int = 33
    public const val TEST_ID: Int = 34
    public const val ACCESSIBLE: Int = 35
    public const val OVERFLOW: Int = 36
    public const val SCROLL: Int = 37
    public const val BACKFACE_VISIBILITY: Int = 38
    public const val NATIVE_BACKGROUND_ANDROID: Int = 39
    public const val NATIVE_FOREGROUND_ANDROID: Int = 40
    public const val ON_POINTER_ENTER: Int = 41
    public const val ON_POINTER_ENTER_CAPTURE: Int = 42
    public const val ON_POINTER_MOVE: Int = 43
    public const val ON_POINTER_MOVE_CAPTURE: Int = 44
    public const val ON_POINTER_LEAVE: Int = 45
    public const val ON_POINTER_LEAVE_CAPTURE: Int = 46
    public const val ON_POINTER_OVER: Int = 47
    public const val ON_POINTER_OVER_CAPTURE: Int = 48
    public const val ON_POINTER_OUT: Int = 49
    public const val ON_POINTER_OUT_CAPTURE: Int = 50
    public const val ON_CLICK: Int = 51
    public const val ON_CLICK_CAPTURE: Int = 52
    public const val ON_MOVE_SHOULD_SET_RESPONDER: Int = 53
    public const val ON_MOVE_SHOULD_SET_RESPONDER_CAPTURE: Int = 54
    public const val ON_START_SHOULD_SET_RESPONDER: Int = 55
    public const val ON_START_SHOULD_SET_RESPONDER_CAPTURE: Int = 56
    public const val ON_RESPONDER_GRANT: Int = 57
    public const val ON_RESPONDER_REJECT: Int = 58
    public const val ON_RESPONDER_START: Int = 59
    public const val ON_RESPONDER_END: Int = 60
    public const val ON_RESPONDER_RELEASE: Int = 61
    public const val ON_RESPONDER_MOVE: Int = 62
    public const val ON_RESPONDER_TERMINATE: Int = 63
    public const val ON_RESPONDER_TERMINATION_REQUEST: Int = 64
    public const val ON_SHOULD_BLOCK_NATIVE_RESPONDER: Int = 65
    public const val ON_TOUCH_START: Int = 66
    public const val ON_TOUCH_MOVE: Int = 67
    public const val ON_TOUCH_END: Int = 68
    public const val ON_TOUCH_CANCEL: Int = 69
    public const val BORDER_WIDTH: Int = 70
    public const val BORDER_TOP_WIDTH: Int = 71
    public const val BORDER_LEFT_WIDTH: Int = 72
    public const val BORDER_START_WIDTH: Int = 73
    public const val BORDER_END_WIDTH: Int = 74
    public const val BORDER_RIGHT_WIDTH: Int = 75
    public const val BORDER_BOTTOM_WIDTH: Int = 76
    public const val BORDER_STYLE: Int = 77
    public const val BORDER_COLOR: Int = 78
    public const val BORDER_LEFT_COLOR: Int = 79
    public const val BORDER_RIGHT_COLOR: Int = 80
    public const val BORDER_TOP_COLOR: Int = 81
    public const val BORDER_BOTTOM_COLOR: Int = 82
    public const val BORDER_END_COLOR: Int = 83
    public const val BORDER_START_COLOR: Int = 84
    public const val BORDER_BLOCK_COLOR: Int = 85
    public const val BORDER_BLOCK_END_COLOR: Int = 86
    public const val BORDER_BLOCK_START_COLOR: Int = 87
    public const val BORDER_RADIUS: Int = 88
    public const val BORDER_TOP_LEFT_RADIUS: Int = 89
    public const val BORDER_TOP_RIGHT_RADIUS: Int = 90
    public const val BORDER_BOTTOM_RIGHT_RADIUS: Int = 91
    public const val BORDER_BOTTOM_LEFT_RADIUS: Int = 92
    public const val BORDER_TOP_START_RADIUS: Int = 93
    public const val BORDER_TOP_END_RADIUS: Int = 94
    public const val BORDER_BOTTOM_START_RADIUS: Int = 95
    public const val BORDER_BOTTOM_END_RADIUS: Int = 96
    public const val BORDER_END_END_RADIUS: Int = 97
    public const val BORDER_END_START_RADIUS: Int = 98
    public const val BORDER_START_END_RADIUS: Int = 99
    public const val BORDER_START_START_RADIUS: Int = 100
    public const val TRANSFORM: Int = 101
    public const val TRANSFORM_ORIGIN: Int = 102
    public const val ACCESSIBILITY_STATE: Int = 103
    public const val ACCESSIBILITY_LABEL: Int = 104
    public const val ACCESSIBILITY_LABELLED_BY: Int = 105
    public const val ACCESSIBILITY_ORDER: Int = 106
    public const val ACCESSIBILITY_LIVE_REGION: Int = 107
    public const val ACCESSIBILITY_HINT: Int = 108
    public const val ACCESSIBILITY_ROLE: Int = 109
    public const val ACCESSIBILITY_LANGUAGE: Int = 110
    public const val ACCESSIBILITY_VALUE: Int = 111
    public const val ACCESSIBILITY_ACTIONS: Int = 112
    public const val ACCESSIBILITY_VIEW_IS_MODAL: Int = 113
    public const val ACCESSIBILITY_ELEMENTS_HIDDEN: Int = 114
    public const val ACCESSIBILITY_IGNORES_INVERT_COLORS: Int = 115
    public const val ON_ACCESSIBILITY_TAP: Int = 116
    public const val ON_ACCESSIBILITY_MAGIC_TAP: Int = 117
    public const val ON_ACCESSIBILITY_ESCAPE: Int = 118
    public const val ON_ACCESSIBILITY_ACTION: Int = 119
    public const val IMPORTANT_FOR_ACCESSIBILITY: Int = 120
    public const val NEXT_FOCUS_DOWN: Int = 121
    public const val NEXT_FOCUS_FORWARD: Int = 122
    public const val NEXT_FOCUS_LEFT: Int = 123
    public const val NEXT_FOCUS_RIGHT: Int = 124
    public const val NEXT_FOCUS_UP: Int = 125
    public const val ON_SAFE_AREA_INSETS_CHANGE: Int = 126

    public const val BORDER_BLOCK_WIDTH: Int = 209
    public const val BORDER_INLINE_WIDTH: Int = 210
    public const val BORDER_INLINE_COLOR: Int = 211
    public const val BORDER_INLINE_END_COLOR: Int = 212
    public const val BORDER_INLINE_START_COLOR: Int = 213

    @JvmField
    internal val NAMES: Array<String> =
        arrayOf(
            "elevation",
            "focusable",
            "needsOffscreenAlphaCompositing",
            "renderToHardwareTextureAndroid",
            "screenReaderFocusable",
            "accessibilityCollection",
            "accessibilityCollectionItem",
            "role",
            "opacity",
            "backgroundColor",
            "outlineColor",
            "outlineOffset",
            "outlineStyle",
            "outlineWidth",
            "shadowColor",
            "shadowOpacity",
            "shadowRadius",
            "shouldRasterize",
            "collapsable",
            "removeClippedSubviews",
            "collapsableChildren",
            "onLayout",
            "zIndex",
            "boxShadow",
            "filter",
            "backgroundImage",
            "backgroundSize",
            "backgroundPosition",
            "backgroundRepeat",
            "mixBlendMode",
            "pointerEvents",
            "hitSlop",
            "nativeID",
            "testID",
            "accessible",
            "overflow",
            "scroll",
            "backfaceVisibility",
            "nativeBackgroundAndroid",
            "nativeForegroundAndroid",
            "onPointerEnter",
            "onPointerEnterCapture",
            "onPointerMove",
            "onPointerMoveCapture",
            "onPointerLeave",
            "onPointerLeaveCapture",
            "onPointerOver",
            "onPointerOverCapture",
            "onPointerOut",
            "onPointerOutCapture",
            "onClick",
            "onClickCapture",
            "onMoveShouldSetResponder",
            "onMoveShouldSetResponderCapture",
            "onStartShouldSetResponder",
            "onStartShouldSetResponderCapture",
            "onResponderGrant",
            "onResponderReject",
            "onResponderStart",
            "onResponderEnd",
            "onResponderRelease",
            "onResponderMove",
            "onResponderTerminate",
            "onResponderTerminationRequest",
            "onShouldBlockNativeResponder",
            "onTouchStart",
            "onTouchMove",
            "onTouchEnd",
            "onTouchCancel",
            "borderWidth",
            "borderTopWidth",
            "borderLeftWidth",
            "borderStartWidth",
            "borderEndWidth",
            "borderRightWidth",
            "borderBottomWidth",
            "borderStyle",
            "borderColor",
            "borderLeftColor",
            "borderRightColor",
            "borderTopColor",
            "borderBottomColor",
            "borderEndColor",
            "borderStartColor",
            "borderBlockColor",
            "borderBlockEndColor",
            "borderBlockStartColor",
            "borderRadius",
            "borderTopLeftRadius",
            "borderTopRightRadius",
            "borderBottomRightRadius",
            "borderBottomLeftRadius",
            "borderTopStartRadius",
            "borderTopEndRadius",
            "borderBottomStartRadius",
            "borderBottomEndRadius",
            "borderEndEndRadius",
            "borderEndStartRadius",
            "borderStartEndRadius",
            "borderStartStartRadius",
            "transform",
            "transformOrigin",
            "accessibilityState",
            "accessibilityLabel",
            "accessibilityLabelledBy",
            "experimental_accessibilityOrder",
            "accessibilityLiveRegion",
            "accessibilityHint",
            "accessibilityRole",
            "accessibilityLanguage",
            "accessibilityValue",
            "accessibilityActions",
            "accessibilityViewIsModal",
            "accessibilityElementsHidden",
            "accessibilityIgnoresInvertColors",
            "onAccessibilityTap",
            "onAccessibilityMagicTap",
            "onAccessibilityEscape",
            "onAccessibilityAction",
            "importantForAccessibility",
            "nextFocusDown",
            "nextFocusForward",
            "nextFocusLeft",
            "nextFocusRight",
            "nextFocusUp",
            "experimental_onSafeAreaInsetsChange",
            "shadowOffset",
            "isolation",
            "cursor",
            "width",
            "height",
            "flex",
            "alignContent",
            "alignItems",
            "alignSelf",
            "aspectRatio",
            "boxSizing",
            "display",
            "flexBasis",
            "flexDirection",
            "rowGap",
            "columnGap",
            "flexGrow",
            "flexShrink",
            "flexWrap",
            "justifyContent",
            "maxHeight",
            "maxWidth",
            "minHeight",
            "minWidth",
            "overflow",
            "position",
            "direction",
            "borderCurve",
            "borderTopLeftCurve",
            "borderTopRightCurve",
            "borderBottomRightCurve",
            "borderBottomLeftCurve",
            "borderTopStartCurve",
            "borderTopEndCurve",
            "borderBottomStartCurve",
            "borderBottomEndCurve",
            "borderEndEndCurve",
            "borderEndStartCurve",
            "borderStartEndCurve",
            "borderStartStartCurve",
            "borderLeftStyle",
            "borderRightStyle",
            "borderTopStyle",
            "borderBottomStyle",
            "borderEndStyle",
            "borderStartStyle",
            "borderBlockStyle",
            "borderBlockEndStyle",
            "borderBlockStartStyle",
            "borderHorizontalWidth",
            "borderVerticalWidth",
            "marginLeft",
            "marginTop",
            "marginRight",
            "marginBottom",
            "marginStart",
            "marginEnd",
            "marginHorizontal",
            "marginVertical",
            "margin",
            "paddingLeft",
            "paddingTop",
            "paddingRight",
            "paddingBottom",
            "paddingStart",
            "paddingEnd",
            "paddingHorizontal",
            "paddingVertical",
            "padding",
            "left",
            "top",
            "right",
            "bottom",
            "start",
            "end",
            "insetInline",
            "insetBlock",
            "inset",
            "borderHorizontalColor",
            "borderVerticalColor",
            "borderHorizontalStyle",
            "borderVerticalStyle",
            "borderBlockWidth",
            "borderInlineWidth",
            "borderInlineColor",
            "borderInlineEndColor",
            "borderInlineStartColor",
        )

    internal val ROLE_VALUES: Array<String> =
        arrayOf(
            "alert",
            "alertdialog",
            "application",
            "article",
            "banner",
            "button",
            "cell",
            "checkbox",
            "columnheader",
            "combobox",
            "complementary",
            "contentinfo",
            "definition",
            "dialog",
            "directory",
            "document",
            "feed",
            "figure",
            "form",
            "grid",
            "group",
            "heading",
            "img",
            "link",
            "list",
            "listitem",
            "log",
            "main",
            "marquee",
            "math",
            "menu",
            "menubar",
            "menuitem",
            "meter",
            "navigation",
            "none",
            "note",
            "option",
            "presentation",
            "progressbar",
            "radio",
            "radiogroup",
            "region",
            "row",
            "rowgroup",
            "rowheader",
            "scrollbar",
            "searchbox",
            "separator",
            "slider",
            "spinbutton",
            "status",
            "summary",
            "switch",
            "tab",
            "table",
            "tablist",
            "tabpanel",
            "term",
            "timer",
            "toolbar",
            "tooltip",
            "tree",
            "treegrid",
            "treeitem",
        )
    internal val BORDER_STYLE_VALUES: Array<String> = arrayOf("solid", "dotted", "dashed")
    internal val MIX_BLEND_MODE_VALUES: Array<String> =
        arrayOf(
            "normal",
            "multiply",
            "screen",
            "overlay",
            "darken",
            "lighten",
            "color-dodge",
            "color-burn",
            "hard-light",
            "soft-light",
            "difference",
            "exclusion",
            "hue",
            "saturation",
            "color",
            "luminosity",
            "plus-lighter",
        )
    internal val POINTER_EVENTS_VALUES: Array<String> =
        arrayOf("auto", "none", "box-none", "box-only")
    internal val OVERFLOW_VALUES: Array<String> = arrayOf("visible", "hidden", "scroll")
    internal val BACKFACE_VISIBILITY_VALUES: Array<String> = arrayOf("auto", "visible", "hidden")
    internal val ACCESSIBILITY_LIVE_REGION_VALUES: Array<String> =
        arrayOf("none", "polite", "assertive")
    internal val IMPORTANT_FOR_ACCESSIBILITY_VALUES: Array<String> =
        arrayOf("auto", "yes", "no", "no-hide-descendants")

    internal val BACKGROUND_SIZE_VALUES: Array<String> = arrayOf("cover", "contain")

    /** The strings of the enum props' Int values, mirroring `viewPropValues`. */
    internal fun enumValues(id: Int): Array<String>? =
        when (id) {
          ROLE -> ROLE_VALUES
          OUTLINE_STYLE,
          BORDER_STYLE -> BORDER_STYLE_VALUES
          MIX_BLEND_MODE -> MIX_BLEND_MODE_VALUES
          POINTER_EVENTS -> POINTER_EVENTS_VALUES
          OVERFLOW,
          SCROLL -> OVERFLOW_VALUES
          BACKFACE_VISIBILITY -> BACKFACE_VISIBILITY_VALUES
          ACCESSIBILITY_LIVE_REGION -> ACCESSIBILITY_LIVE_REGION_VALUES
          IMPORTANT_FOR_ACCESSIBILITY -> IMPORTANT_FOR_ACCESSIBILITY_VALUES
          BACKGROUND_SIZE -> BACKGROUND_SIZE_VALUES
          else -> null
        }
  }

  /** Mirrors `transformOperationNames`: the Int operations of a transform record. */
  internal object TransformOperation {
    const val TRANSLATE_X: Int = 0
    const val TRANSLATE_Y: Int = 1
    const val TRANSLATE_Z: Int = 2
    const val SCALE_X: Int = 3
    const val SCALE_Y: Int = 4
    const val SCALE_Z: Int = 5
    const val ROTATE_X: Int = 6
    const val ROTATE_Y: Int = 7
    const val ROTATE_Z: Int = 8
    const val SKEW_X: Int = 9
    const val SKEW_Y: Int = 10
    const val SKEW_Z: Int = 11
    const val SCALE: Int = 12
    const val PERSPECTIVE: Int = 13
    const val MATRIX: Int = 14
    val NAMES: Array<String> =
        arrayOf(
            "translateX",
            "translateY",
            "translateZ",
            "scaleX",
            "scaleY",
            "scaleZ",
            "rotateX",
            "rotateY",
            "rotateZ",
            "skewX",
            "skewY",
            "skewZ",
            "scale",
            "perspective",
            "matrix",
        )
  }
}
