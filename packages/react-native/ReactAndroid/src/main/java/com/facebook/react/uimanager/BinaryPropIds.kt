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
    public const val SHADOW_OFFSET: Int = 127
    public const val ISOLATION: Int = 128
    public const val CURSOR: Int = 129
    public const val WIDTH: Int = 130
    public const val HEIGHT: Int = 131
    public const val FLEX: Int = 132
    public const val ALIGN_CONTENT: Int = 133
    public const val ALIGN_ITEMS: Int = 134
    public const val ALIGN_SELF: Int = 135
    public const val ASPECT_RATIO: Int = 136
    public const val BOX_SIZING: Int = 137
    public const val DISPLAY: Int = 138
    public const val FLEX_BASIS: Int = 139
    public const val FLEX_DIRECTION: Int = 140
    public const val ROW_GAP: Int = 141
    public const val COLUMN_GAP: Int = 142
    public const val FLEX_GROW: Int = 143
    public const val FLEX_SHRINK: Int = 144
    public const val FLEX_WRAP: Int = 145
    public const val JUSTIFY_CONTENT: Int = 146
    public const val MAX_HEIGHT: Int = 147
    public const val MAX_WIDTH: Int = 148
    public const val MIN_HEIGHT: Int = 149
    public const val MIN_WIDTH: Int = 150
    public const val STYLE_OVERFLOW: Int = 151
    public const val POSITION_TYPE: Int = 152
    public const val DIRECTION: Int = 153
    public const val BORDER_CURVE: Int = 154
    public const val BORDER_TOP_LEFT_CURVE: Int = 155
    public const val BORDER_TOP_RIGHT_CURVE: Int = 156
    public const val BORDER_BOTTOM_RIGHT_CURVE: Int = 157
    public const val BORDER_BOTTOM_LEFT_CURVE: Int = 158
    public const val BORDER_TOP_START_CURVE: Int = 159
    public const val BORDER_TOP_END_CURVE: Int = 160
    public const val BORDER_BOTTOM_START_CURVE: Int = 161
    public const val BORDER_BOTTOM_END_CURVE: Int = 162
    public const val BORDER_END_END_CURVE: Int = 163
    public const val BORDER_END_START_CURVE: Int = 164
    public const val BORDER_START_END_CURVE: Int = 165
    public const val BORDER_START_START_CURVE: Int = 166
    public const val BORDER_LEFT_STYLE: Int = 167
    public const val BORDER_RIGHT_STYLE: Int = 168
    public const val BORDER_TOP_STYLE: Int = 169
    public const val BORDER_BOTTOM_STYLE: Int = 170
    public const val BORDER_END_STYLE: Int = 171
    public const val BORDER_START_STYLE: Int = 172
    public const val BORDER_BLOCK_STYLE: Int = 173
    public const val BORDER_BLOCK_END_STYLE: Int = 174
    public const val BORDER_BLOCK_START_STYLE: Int = 175
    public const val BORDER_HORIZONTAL_WIDTH: Int = 176
    public const val BORDER_VERTICAL_WIDTH: Int = 177
    public const val MARGIN_LEFT: Int = 178
    public const val MARGIN_TOP: Int = 179
    public const val MARGIN_RIGHT: Int = 180
    public const val MARGIN_BOTTOM: Int = 181
    public const val MARGIN_START: Int = 182
    public const val MARGIN_END: Int = 183
    public const val MARGIN_HORIZONTAL: Int = 184
    public const val MARGIN_VERTICAL: Int = 185
    public const val MARGIN: Int = 186
    public const val PADDING_LEFT: Int = 187
    public const val PADDING_TOP: Int = 188
    public const val PADDING_RIGHT: Int = 189
    public const val PADDING_BOTTOM: Int = 190
    public const val PADDING_START: Int = 191
    public const val PADDING_END: Int = 192
    public const val PADDING_HORIZONTAL: Int = 193
    public const val PADDING_VERTICAL: Int = 194
    public const val PADDING: Int = 195
    public const val LEFT: Int = 196
    public const val TOP: Int = 197
    public const val RIGHT: Int = 198
    public const val BOTTOM: Int = 199
    public const val START: Int = 200
    public const val END: Int = 201
    public const val INSET_INLINE: Int = 202
    public const val INSET_BLOCK: Int = 203
    public const val INSET: Int = 204
    public const val BORDER_HORIZONTAL_COLOR: Int = 205
    public const val BORDER_VERTICAL_COLOR: Int = 206
    public const val BORDER_HORIZONTAL_STYLE: Int = 207
    public const val BORDER_VERTICAL_STYLE: Int = 208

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
    internal val ACCESSIBILITY_ROLE_VALUES: Array<String> =
        arrayOf(
            "none",
            "button",
            "dropdownlist",
            "togglebutton",
            "link",
            "search",
            "image",
            "keyboardkey",
            "text",
            "adjustable",
            "imagebutton",
            "header",
            "summary",
            "alert",
            "checkbox",
            "combobox",
            "menu",
            "menubar",
            "menuitem",
            "progressbar",
            "radio",
            "radiogroup",
            "scrollbar",
            "spinbutton",
            "switch",
            "tab",
            "tabbar",
            "tablist",
            "timer",
            "list",
            "toolbar",
            "grid",
            "pager",
            "scrollview",
            "horizontalscrollview",
            "viewgroup",
            "webview",
            "drawerlayout",
            "slidingdrawer",
            "iconmenu",
        )
    internal val ISOLATION_VALUES: Array<String> = arrayOf("auto", "isolate")
    internal val CURSOR_VALUES: Array<String> =
        arrayOf(
            "auto",
            "alias",
            "all-scroll",
            "cell",
            "col-resize",
            "context-menu",
            "copy",
            "crosshair",
            "default",
            "e-resize",
            "ew-resize",
            "grab",
            "grabbing",
            "help",
            "move",
            "ne-resize",
            "nesw-resize",
            "n-resize",
            "ns-resize",
            "nw-resize",
            "nwse-resize",
            "no-drop",
            "none",
            "not-allowed",
            "pointer",
            "progress",
            "row-resize",
            "s-resize",
            "se-resize",
            "sw-resize",
            "text",
            "url",
            "w-resize",
            "wait",
            "zoom-in",
            "zoom-out",
        )
    internal val ALIGN_VALUES: Array<String> =
        arrayOf(
            "auto",
            "flex-start",
            "center",
            "flex-end",
            "stretch",
            "baseline",
            "space-between",
            "space-around",
            "space-evenly",
            "start",
            "end",
        )
    internal val BOX_SIZING_VALUES: Array<String> = arrayOf("border-box", "content-box")
    internal val DISPLAY_VALUES: Array<String> = arrayOf("flex", "none", "contents", "grid")
    internal val FLEX_DIRECTION_VALUES: Array<String> =
        arrayOf("column", "column-reverse", "row", "row-reverse")
    internal val FLEX_WRAP_VALUES: Array<String> = arrayOf("nowrap", "wrap", "wrap-reverse")
    internal val JUSTIFY_CONTENT_VALUES: Array<String> =
        arrayOf(
            "auto",
            "flex-start",
            "center",
            "flex-end",
            "space-between",
            "space-around",
            "space-evenly",
            "stretch",
            "start",
            "end",
        )
    internal val POSITION_VALUES: Array<String> = arrayOf("static", "relative", "absolute")
    internal val DIRECTION_VALUES: Array<String> = arrayOf("inherit", "ltr", "rtl")
    internal val BORDER_CURVE_VALUES: Array<String> = arrayOf("circular", "continuous")
    internal val YOGA_KEYWORD_VALUES: Array<String> =
        arrayOf("auto", "max-content", "fit-content", "stretch")

    internal val BACKGROUND_SIZE_VALUES: Array<String> = arrayOf("cover", "contain")

    /** The strings of the enum props' Int values, mirroring `viewPropValues`. */
    internal fun enumValues(id: Int): Array<String>? =
        when (id) {
          ROLE -> ROLE_VALUES
          OUTLINE_STYLE,
          BORDER_STYLE,
          BORDER_LEFT_STYLE,
          BORDER_RIGHT_STYLE,
          BORDER_TOP_STYLE,
          BORDER_BOTTOM_STYLE,
          BORDER_END_STYLE,
          BORDER_START_STYLE,
          BORDER_BLOCK_STYLE,
          BORDER_BLOCK_END_STYLE,
          BORDER_BLOCK_START_STYLE,
          BORDER_HORIZONTAL_STYLE,
          BORDER_VERTICAL_STYLE -> BORDER_STYLE_VALUES
          MIX_BLEND_MODE -> MIX_BLEND_MODE_VALUES
          POINTER_EVENTS -> POINTER_EVENTS_VALUES
          OVERFLOW,
          SCROLL,
          STYLE_OVERFLOW -> OVERFLOW_VALUES
          BACKFACE_VISIBILITY -> BACKFACE_VISIBILITY_VALUES
          ACCESSIBILITY_LIVE_REGION -> ACCESSIBILITY_LIVE_REGION_VALUES
          IMPORTANT_FOR_ACCESSIBILITY -> IMPORTANT_FOR_ACCESSIBILITY_VALUES
          BACKGROUND_SIZE -> BACKGROUND_SIZE_VALUES
          ACCESSIBILITY_ROLE -> ACCESSIBILITY_ROLE_VALUES
          ISOLATION -> ISOLATION_VALUES
          CURSOR -> CURSOR_VALUES
          ALIGN_CONTENT,
          ALIGN_ITEMS,
          ALIGN_SELF -> ALIGN_VALUES
          BOX_SIZING -> BOX_SIZING_VALUES
          DISPLAY -> DISPLAY_VALUES
          FLEX_DIRECTION -> FLEX_DIRECTION_VALUES
          FLEX_WRAP -> FLEX_WRAP_VALUES
          JUSTIFY_CONTENT -> JUSTIFY_CONTENT_VALUES
          POSITION_TYPE -> POSITION_VALUES
          DIRECTION -> DIRECTION_VALUES
          BORDER_CURVE,
          BORDER_TOP_LEFT_CURVE,
          BORDER_TOP_RIGHT_CURVE,
          BORDER_BOTTOM_RIGHT_CURVE,
          BORDER_BOTTOM_LEFT_CURVE,
          BORDER_TOP_START_CURVE,
          BORDER_TOP_END_CURVE,
          BORDER_BOTTOM_START_CURVE,
          BORDER_BOTTOM_END_CURVE,
          BORDER_END_END_CURVE,
          BORDER_END_START_CURVE,
          BORDER_START_END_CURVE,
          BORDER_START_START_CURVE -> BORDER_CURVE_VALUES
          WIDTH,
          HEIGHT,
          MIN_WIDTH,
          MIN_HEIGHT,
          MAX_WIDTH,
          MAX_HEIGHT,
          FLEX_BASIS,
          ROW_GAP,
          COLUMN_GAP,
          MARGIN,
          MARGIN_LEFT,
          MARGIN_TOP,
          MARGIN_RIGHT,
          MARGIN_BOTTOM,
          MARGIN_START,
          MARGIN_END,
          MARGIN_HORIZONTAL,
          MARGIN_VERTICAL,
          PADDING,
          PADDING_LEFT,
          PADDING_TOP,
          PADDING_RIGHT,
          PADDING_BOTTOM,
          PADDING_START,
          PADDING_END,
          PADDING_HORIZONTAL,
          PADDING_VERTICAL,
          LEFT,
          TOP,
          RIGHT,
          BOTTOM,
          START,
          END,
          INSET,
          INSET_BLOCK,
          INSET_INLINE -> YOGA_KEYWORD_VALUES
          else -> null
        }
  }

  /** Paragraph prop ids. */
  internal object Paragraph {
    const val COLOR: Int = 512
    const val FONT_FAMILY: Int = 513
    const val FONT_SIZE: Int = 514
    const val FONT_SIZE_MULTIPLIER: Int = 515
    const val FONT_WEIGHT: Int = 516
    const val FONT_STYLE: Int = 517
    const val FONT_VARIANT: Int = 518
    const val FONT_VARIATION_SETTINGS: Int = 519
    const val ALLOW_FONT_SCALING: Int = 520
    const val MAX_FONT_SIZE_MULTIPLIER: Int = 521
    const val DYNAMIC_TYPE_RAMP: Int = 522
    const val LETTER_SPACING: Int = 523
    const val TEXT_TRANSFORM: Int = 524
    const val LINE_HEIGHT: Int = 525
    const val TEXT_ALIGN: Int = 526
    const val BASE_WRITING_DIRECTION: Int = 527
    const val LINE_BREAK_STRATEGY_IOS: Int = 528
    const val LINE_BREAK_MODE_IOS: Int = 529
    const val TEXT_DECORATION_COLOR: Int = 530
    const val TEXT_DECORATION_LINE: Int = 531
    const val TEXT_DECORATION_STYLE: Int = 532
    const val TEXT_SHADOW_OFFSET: Int = 533
    const val TEXT_SHADOW_RADIUS: Int = 534
    const val TEXT_SHADOW_COLOR: Int = 535
    const val IS_HIGHLIGHTED: Int = 536
    const val IS_PRESSABLE: Int = 537
    const val NUMBER_OF_LINES: Int = 538
    const val ELLIPSIZE_MODE: Int = 539
    const val TEXT_BREAK_STRATEGY: Int = 540
    const val ADJUSTS_FONT_SIZE_TO_FIT: Int = 541
    const val MINIMUM_FONT_SCALE: Int = 542
    const val MINIMUM_FONT_SIZE: Int = 543
    const val INCLUDE_FONT_PADDING: Int = 544
    const val ANDROID_HYPHENATION_FREQUENCY: Int = 545
    const val TEXT_ALIGN_VERTICAL: Int = 546
    const val SELECTABLE: Int = 547
    const val ON_TEXT_LAYOUT: Int = 548
    const val DISABLED: Int = 549
    const val SELECTION_COLOR: Int = 550
    const val DATA_DETECTOR_TYPE: Int = 551
    const val LINE_BREAK: Int = 552
    const val WORD_BREAK: Int = 553

    @JvmField
    val NAMES: Array<String> =
        arrayOf(
            "color",
            "fontFamily",
            "fontSize",
            "fontSizeMultiplier",
            "fontWeight",
            "fontStyle",
            "fontVariant",
            "fontVariationSettings",
            "allowFontScaling",
            "maxFontSizeMultiplier",
            "dynamicTypeRamp",
            "letterSpacing",
            "textTransform",
            "lineHeight",
            "textAlign",
            "baseWritingDirection",
            "lineBreakStrategyIOS",
            "lineBreakModeIOS",
            "textDecorationColor",
            "textDecorationLine",
            "textDecorationStyle",
            "textShadowOffset",
            "textShadowRadius",
            "textShadowColor",
            "isHighlighted",
            "isPressable",
            "numberOfLines",
            "ellipsizeMode",
            "textBreakStrategy",
            "adjustsFontSizeToFit",
            "minimumFontScale",
            "minimumFontSize",
            "includeFontPadding",
            "android_hyphenationFrequency",
            "textAlignVertical",
            "selectable",
            "onTextLayout",
            "disabled",
            "selectionColor",
            "dataDetectorType",
            "lineBreak",
            "wordBreak",
        )

    val FONT_WEIGHT_VALUES: Array<String> =
        arrayOf("100", "200", "300", "400", "500", "600", "700", "800", "900")
    val FONT_STYLE_VALUES: Array<String> = arrayOf("normal", "italic", "oblique")
    val DYNAMIC_TYPE_RAMP_VALUES: Array<String> =
        arrayOf(
            "caption2",
            "caption1",
            "footnote",
            "subheadline",
            "callout",
            "body",
            "headline",
            "title3",
            "title2",
            "title1",
            "largeTitle",
        )
    val TEXT_TRANSFORM_VALUES: Array<String> =
        arrayOf("none", "uppercase", "lowercase", "capitalize", "unset")
    val TEXT_ALIGN_VALUES: Array<String> =
        arrayOf("auto", "left", "center", "right", "justified", "start", "end")
    val BASE_WRITING_DIRECTION_VALUES: Array<String> = arrayOf("auto", "ltr", "rtl")
    val LINE_BREAK_STRATEGY_VALUES: Array<String> =
        arrayOf("none", "push-out", "hangul-word", "standard")
    val LINE_BREAK_MODE_VALUES: Array<String> =
        arrayOf("wordWrapping", "char", "clip", "head", "middle", "tail")
    val TEXT_DECORATION_LINE_VALUES: Array<String> =
        arrayOf("none", "underline", "strikethrough", "underline-strikethrough")
    val TEXT_DECORATION_STYLE_VALUES: Array<String> =
        arrayOf("solid", "double", "dotted", "dashed", "wavy")
    val ELLIPSIZE_MODE_VALUES: Array<String> = arrayOf("clip", "head", "tail", "middle")
    val TEXT_BREAK_STRATEGY_VALUES: Array<String> = arrayOf("simple", "highQuality", "balanced")
    val HYPHENATION_FREQUENCY_VALUES: Array<String> = arrayOf("none", "normal", "full")
    val LINE_BREAK_VALUES: Array<String> = arrayOf("auto", "loose", "normal", "strict")
    val WORD_BREAK_VALUES: Array<String> = arrayOf("normal", "auto-phrase")
    val TEXT_ALIGN_VERTICAL_VALUES: Array<String> = arrayOf("auto", "top", "bottom", "center")
    val DATA_DETECTOR_TYPE_VALUES: Array<String> =
        arrayOf("all", "email", "link", "none", "phoneNumber")

    /** The strings of the enum props' Int values, mirroring `paragraphPropValues`. */
    fun enumValues(id: Int): Array<String>? =
        when (id) {
          FONT_WEIGHT -> FONT_WEIGHT_VALUES
          FONT_STYLE -> FONT_STYLE_VALUES
          DYNAMIC_TYPE_RAMP -> DYNAMIC_TYPE_RAMP_VALUES
          TEXT_TRANSFORM -> TEXT_TRANSFORM_VALUES
          TEXT_ALIGN -> TEXT_ALIGN_VALUES
          BASE_WRITING_DIRECTION -> BASE_WRITING_DIRECTION_VALUES
          LINE_BREAK_STRATEGY_IOS -> LINE_BREAK_STRATEGY_VALUES
          LINE_BREAK_MODE_IOS -> LINE_BREAK_MODE_VALUES
          TEXT_DECORATION_LINE -> TEXT_DECORATION_LINE_VALUES
          TEXT_DECORATION_STYLE -> TEXT_DECORATION_STYLE_VALUES
          ELLIPSIZE_MODE -> ELLIPSIZE_MODE_VALUES
          TEXT_BREAK_STRATEGY -> TEXT_BREAK_STRATEGY_VALUES
          ANDROID_HYPHENATION_FREQUENCY -> HYPHENATION_FREQUENCY_VALUES
          LINE_BREAK -> LINE_BREAK_VALUES
          WORD_BREAK -> WORD_BREAK_VALUES
          TEXT_ALIGN_VERTICAL -> TEXT_ALIGN_VERTICAL_VALUES
          DATA_DETECTOR_TYPE -> DATA_DETECTOR_TYPE_VALUES
          else -> null
        }
  }

  /** Image prop ids. */
  internal object Image {
    const val SOURCE: Int = 512
    const val HEADERS: Int = 513
    const val DEFAULT_SOURCE: Int = 514
    const val LOADING_INDICATOR_SRC: Int = 515
    const val RESIZE_MODE: Int = 516
    const val BLUR_RADIUS: Int = 517
    const val CAP_INSETS: Int = 518
    const val TINT_COLOR: Int = 519
    const val INTERNAL_ANALYTIC_TAG: Int = 520
    const val RESIZE_METHOD: Int = 521
    const val RESIZE_MULTIPLIER: Int = 522
    const val SHOULD_NOTIFY_LOAD_EVENTS: Int = 523
    const val OVERLAY_COLOR: Int = 524
    const val FADE_DURATION: Int = 525
    const val PROGRESSIVE_RENDERING_ENABLED: Int = 526

    const val ON_LOAD_START: Int = 527
    const val ON_PROGRESS: Int = 528
    const val ON_LOAD: Int = 529
    const val ON_LOAD_END: Int = 530
    const val ON_ERROR: Int = 531

    @JvmField
    val NAMES: Array<String> =
        arrayOf(
            "source",
            "headers",
            "defaultSource",
            "loadingIndicatorSrc",
            "resizeMode",
            "blurRadius",
            "capInsets",
            "tintColor",
            "internal_analyticTag",
            "resizeMethod",
            "resizeMultiplier",
            "shouldNotifyLoadEvents",
            "overlayColor",
            "fadeDuration",
            "progressiveRenderingEnabled",
            "onLoadStart",
            "onProgress",
            "onLoad",
            "onLoadEnd",
            "onError",
        )

    val RESIZE_MODE_VALUES: Array<String> =
        arrayOf("cover", "contain", "stretch", "center", "repeat", "none")

    /** The strings of the enum props' Int values, mirroring `imagePropValues`. */
    fun enumValues(id: Int): Array<String>? =
        when (id) {
          RESIZE_MODE -> RESIZE_MODE_VALUES
          else -> null
        }
  }

  /** ScrollView prop ids. */
  internal object ScrollView {
    const val ALWAYS_BOUNCE_HORIZONTAL: Int = 512
    const val ALWAYS_BOUNCE_VERTICAL: Int = 513
    const val BOUNCES: Int = 514
    const val BOUNCES_ZOOM: Int = 515
    const val CAN_CANCEL_CONTENT_TOUCHES: Int = 516
    const val CENTER_CONTENT: Int = 517
    const val AUTOMATICALLY_ADJUST_CONTENT_INSETS: Int = 518
    const val AUTOMATICALLY_ADJUSTS_SCROLL_INDICATOR_INSETS: Int = 519
    const val AUTOMATICALLY_ADJUST_KEYBOARD_INSETS: Int = 520
    const val DECELERATION_RATE: Int = 521
    const val END_DRAGGING_SENSITIVITY_MULTIPLIER: Int = 522
    const val DIRECTIONAL_LOCK_ENABLED: Int = 523
    const val INDICATOR_STYLE: Int = 524
    const val KEYBOARD_DISMISS_MODE: Int = 525
    const val MAINTAIN_VISIBLE_CONTENT_POSITION: Int = 526
    const val MAXIMUM_ZOOM_SCALE: Int = 527
    const val MINIMUM_ZOOM_SCALE: Int = 528
    const val SCROLL_ENABLED: Int = 529
    const val PAGING_ENABLED: Int = 530
    const val PINCH_GESTURE_ENABLED: Int = 531
    const val SCROLLS_TO_TOP: Int = 532
    const val SHOWS_HORIZONTAL_SCROLL_INDICATOR: Int = 533
    const val SHOWS_VERTICAL_SCROLL_INDICATOR: Int = 534
    const val PERSISTENT_SCROLLBAR: Int = 535
    const val HORIZONTAL: Int = 536
    const val SCROLL_EVENT_THROTTLE: Int = 537
    const val ZOOM_SCALE: Int = 538
    const val CONTENT_INSET: Int = 539
    const val CONTENT_OFFSET: Int = 540
    const val SCROLL_INDICATOR_INSETS: Int = 541
    const val SNAP_TO_INTERVAL: Int = 542
    const val SNAP_TO_ALIGNMENT: Int = 543
    const val DISABLE_INTERVAL_MOMENTUM: Int = 544
    const val SNAP_TO_OFFSETS: Int = 545
    const val SNAP_TO_START: Int = 546
    const val SNAP_TO_END: Int = 547
    const val CONTENT_INSET_ADJUSTMENT_BEHAVIOR: Int = 548
    const val SCROLL_TO_OVERFLOW_ENABLED: Int = 549
    const val IS_INVERTED_VIRTUALIZED_LIST: Int = 550
    const val SEND_MOMENTUM_EVENTS: Int = 551
    const val NESTED_SCROLL_ENABLED: Int = 552
    const val FADING_EDGE_LENGTH: Int = 553
    const val OVER_SCROLL_MODE: Int = 554
    const val END_FILL_COLOR: Int = 555
    const val SCROLLS_CHILD_TO_FOCUS: Int = 556

    @JvmField
    val NAMES: Array<String> =
        arrayOf(
            "alwaysBounceHorizontal",
            "alwaysBounceVertical",
            "bounces",
            "bouncesZoom",
            "canCancelContentTouches",
            "centerContent",
            "automaticallyAdjustContentInsets",
            "automaticallyAdjustsScrollIndicatorInsets",
            "automaticallyAdjustKeyboardInsets",
            "decelerationRate",
            "endDraggingSensitivityMultiplier",
            "directionalLockEnabled",
            "indicatorStyle",
            "keyboardDismissMode",
            "maintainVisibleContentPosition",
            "maximumZoomScale",
            "minimumZoomScale",
            "scrollEnabled",
            "pagingEnabled",
            "pinchGestureEnabled",
            "scrollsToTop",
            "showsHorizontalScrollIndicator",
            "showsVerticalScrollIndicator",
            "persistentScrollbar",
            "horizontal",
            "scrollEventThrottle",
            "zoomScale",
            "contentInset",
            "contentOffset",
            "scrollIndicatorInsets",
            "snapToInterval",
            "snapToAlignment",
            "disableIntervalMomentum",
            "snapToOffsets",
            "snapToStart",
            "snapToEnd",
            "contentInsetAdjustmentBehavior",
            "scrollToOverflowEnabled",
            "isInvertedVirtualizedList",
            "sendMomentumEvents",
            "nestedScrollEnabled",
            "fadingEdgeLength",
            "overScrollMode",
            "endFillColor",
            "scrollsChildToFocus",
        )

    val INDICATOR_STYLE_VALUES: Array<String> = arrayOf("default", "black", "white")
    val KEYBOARD_DISMISS_MODE_VALUES: Array<String> = arrayOf("none", "on-drag", "interactive")
    val SNAP_TO_ALIGNMENT_VALUES: Array<String> = arrayOf("start", "center", "end")
    val CONTENT_INSET_ADJUSTMENT_BEHAVIOR_VALUES: Array<String> =
        arrayOf("never", "automatic", "scrollableAxes", "always")

    /** The strings of the enum props' Int values, mirroring `scrollViewPropValues`. */
    fun enumValues(id: Int): Array<String>? =
        when (id) {
          INDICATOR_STYLE -> INDICATOR_STYLE_VALUES
          KEYBOARD_DISMISS_MODE -> KEYBOARD_DISMISS_MODE_VALUES
          SNAP_TO_ALIGNMENT -> SNAP_TO_ALIGNMENT_VALUES
          CONTENT_INSET_ADJUSTMENT_BEHAVIOR -> CONTENT_INSET_ADJUSTMENT_BEHAVIOR_VALUES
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
