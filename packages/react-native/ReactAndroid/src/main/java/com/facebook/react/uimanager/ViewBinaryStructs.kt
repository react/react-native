/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:OptIn(com.facebook.react.common.annotations.UnstableReactNativeAPI::class)

package com.facebook.react.uimanager

internal object ViewBinaryStructs {
  val edgeInsetsLayout =
      BinaryStructDescriptor(
          BinaryStructDescriptor.Field(0, "left", BinaryValueDescriptor.FLOAT32),
          BinaryStructDescriptor.Field(1, "top", BinaryValueDescriptor.FLOAT32),
          BinaryStructDescriptor.Field(2, "right", BinaryValueDescriptor.FLOAT32),
          BinaryStructDescriptor.Field(3, "bottom", BinaryValueDescriptor.FLOAT32),
      )

  val binaryStrings: BinaryValueDescriptor =
      BinaryValueDescriptor.array(BinaryValueDescriptor.STRING)
  val platformColorLayout: BinaryStructDescriptor =
      BinaryStructDescriptor(
          BinaryStructDescriptor.Field(0, "resource_paths", binaryStrings, false),
          BinaryStructDescriptor.Field(1, "fallback", BinaryValueDescriptor.STRING, true),
      )
  val platformColorValue: BinaryValueDescriptor = platformColorLayout.value
  val nativeDrawableColor: BinaryValueDescriptor =
      BinaryValueDescriptor.union(BinaryValueDescriptor.INT32, platformColorValue)
  val nativeDrawableType: BinaryValueDescriptor =
      BinaryValueDescriptor.enumeration("RippleAndroid", "ThemeAttrAndroid")
  val nativeDrawableLayout: BinaryStructDescriptor =
      BinaryStructDescriptor(
          BinaryStructDescriptor.Field(0, "attribute", BinaryValueDescriptor.STRING, false),
          BinaryStructDescriptor.Field(1, "type", nativeDrawableType, false),
          BinaryStructDescriptor.Field(2, "rippleRadius", BinaryValueDescriptor.FLOAT32, true),
          BinaryStructDescriptor.Field(3, "color", nativeDrawableColor, true),
          BinaryStructDescriptor.Field(4, "alpha", BinaryValueDescriptor.FLOAT32, true),
          BinaryStructDescriptor.Field(5, "borderless", BinaryValueDescriptor.BOOL, false),
      )
  val nativeDrawableValue: BinaryValueDescriptor = nativeDrawableLayout.value
  val accessibilityCheckedKeyword: BinaryValueDescriptor =
      BinaryValueDescriptor.enumeration("mixed", "none")
  val accessibilityChecked: BinaryValueDescriptor =
      BinaryValueDescriptor.union(BinaryValueDescriptor.BOOL, accessibilityCheckedKeyword)
  val accessibilityStateLayout: BinaryStructDescriptor =
      BinaryStructDescriptor(
          BinaryStructDescriptor.Field(0, "disabled", BinaryValueDescriptor.BOOL, true),
          BinaryStructDescriptor.Field(1, "selected", BinaryValueDescriptor.BOOL, true),
          BinaryStructDescriptor.Field(4, "checked", accessibilityChecked, true),
          BinaryStructDescriptor.Field(2, "busy", BinaryValueDescriptor.BOOL, true),
          BinaryStructDescriptor.Field(3, "expanded", BinaryValueDescriptor.BOOL, true),
      )
  val accessibilityStateValue: BinaryValueDescriptor = accessibilityStateLayout.value
  val accessibilityValueLayout: BinaryStructDescriptor =
      BinaryStructDescriptor(
          BinaryStructDescriptor.Field(0, "min", BinaryValueDescriptor.INT32, true),
          BinaryStructDescriptor.Field(1, "max", BinaryValueDescriptor.INT32, true),
          BinaryStructDescriptor.Field(2, "now", BinaryValueDescriptor.INT32, true),
          BinaryStructDescriptor.Field(3, "text", BinaryValueDescriptor.STRING, true),
      )
  val accessibilityValueDescriptor: BinaryValueDescriptor = accessibilityValueLayout.value
  val accessibilityActionLayout: BinaryStructDescriptor =
      BinaryStructDescriptor(
          BinaryStructDescriptor.Field(0, "name", BinaryValueDescriptor.STRING, false),
          BinaryStructDescriptor.Field(1, "label", BinaryValueDescriptor.STRING, true),
      )
  val accessibilityActionValue: BinaryValueDescriptor = accessibilityActionLayout.value
  val accessibilityActionsValue: BinaryValueDescriptor =
      BinaryValueDescriptor.array(accessibilityActionValue)
  val boxShadowLayout: BinaryStructDescriptor =
      BinaryStructDescriptor(
          BinaryStructDescriptor.Field(0, "offsetX", BinaryValueDescriptor.FLOAT32, false),
          BinaryStructDescriptor.Field(1, "offsetY", BinaryValueDescriptor.FLOAT32, false),
          BinaryStructDescriptor.Field(2, "blurRadius", BinaryValueDescriptor.FLOAT32, false),
          BinaryStructDescriptor.Field(3, "spreadDistance", BinaryValueDescriptor.FLOAT32, false),
          BinaryStructDescriptor.Field(4, "color", BinaryValueDescriptor.INT32, true),
          BinaryStructDescriptor.Field(5, "inset", BinaryValueDescriptor.BOOL, false),
      )
  val boxShadowValue: BinaryValueDescriptor = boxShadowLayout.value
  val boxShadowsValue: BinaryValueDescriptor = BinaryValueDescriptor.array(boxShadowValue)
  val dropShadowLayout: BinaryStructDescriptor =
      BinaryStructDescriptor(
          BinaryStructDescriptor.Field(0, "offsetX", BinaryValueDescriptor.FLOAT32, false),
          BinaryStructDescriptor.Field(1, "offsetY", BinaryValueDescriptor.FLOAT32, false),
          BinaryStructDescriptor.Field(
              2,
              "standardDeviation",
              BinaryValueDescriptor.FLOAT32,
              false,
          ),
          BinaryStructDescriptor.Field(3, "color", BinaryValueDescriptor.INT32, true),
      )
  val dropShadowValue: BinaryValueDescriptor = dropShadowLayout.value
  val filterLayout: BinaryStructDescriptor =
      BinaryStructDescriptor(
          BinaryStructDescriptor.Field(0, "blur", BinaryValueDescriptor.FLOAT32, true),
          BinaryStructDescriptor.Field(1, "brightness", BinaryValueDescriptor.FLOAT32, true),
          BinaryStructDescriptor.Field(2, "contrast", BinaryValueDescriptor.FLOAT32, true),
          BinaryStructDescriptor.Field(3, "grayscale", BinaryValueDescriptor.FLOAT32, true),
          BinaryStructDescriptor.Field(4, "hueRotate", BinaryValueDescriptor.FLOAT32, true),
          BinaryStructDescriptor.Field(5, "invert", BinaryValueDescriptor.FLOAT32, true),
          BinaryStructDescriptor.Field(6, "opacity", BinaryValueDescriptor.FLOAT32, true),
          BinaryStructDescriptor.Field(7, "saturate", BinaryValueDescriptor.FLOAT32, true),
          BinaryStructDescriptor.Field(8, "sepia", BinaryValueDescriptor.FLOAT32, true),
          BinaryStructDescriptor.Field(9, "dropShadow", dropShadowValue, true),
      )
  val filterValue: BinaryValueDescriptor = filterLayout.value
  val filtersValue: BinaryValueDescriptor = BinaryValueDescriptor.array(filterValue)
  val binaryLength: BinaryValueDescriptor =
      BinaryValueDescriptor.union(
          BinaryValueDescriptor.NULL,
          BinaryValueDescriptor.FLOAT32,
          BinaryValueDescriptor.PERCENT,
      )
  val nullableColor: BinaryValueDescriptor =
      BinaryValueDescriptor.union(BinaryValueDescriptor.NULL, BinaryValueDescriptor.INT32)
  val colorStopLayout: BinaryStructDescriptor =
      BinaryStructDescriptor(
          BinaryStructDescriptor.Field(0, "color", nullableColor, false),
          BinaryStructDescriptor.Field(1, "position", binaryLength, false),
      )
  val colorStopValue: BinaryValueDescriptor = colorStopLayout.value
  val colorStopsValue: BinaryValueDescriptor = BinaryValueDescriptor.array(colorStopValue)
  val gradientDirectionType: BinaryValueDescriptor =
      BinaryValueDescriptor.enumeration("angle", "keyword")
  val gradientKeyword: BinaryValueDescriptor =
      BinaryValueDescriptor.enumeration(
          "to top right",
          "to bottom right",
          "to top left",
          "to bottom left",
      )
  val gradientDirectionParameter: BinaryValueDescriptor =
      BinaryValueDescriptor.union(BinaryValueDescriptor.FLOAT32, gradientKeyword)
  val gradientDirectionLayout: BinaryStructDescriptor =
      BinaryStructDescriptor(
          BinaryStructDescriptor.Field(0, "type", gradientDirectionType, false),
          BinaryStructDescriptor.Field(1, "value", gradientDirectionParameter, false),
      )
  val gradientDirectionValue: BinaryValueDescriptor = gradientDirectionLayout.value
  val radialDimensionsLayout: BinaryStructDescriptor =
      BinaryStructDescriptor(
          BinaryStructDescriptor.Field(0, "x", binaryLength, false),
          BinaryStructDescriptor.Field(1, "y", binaryLength, false),
      )
  val radialDimensionsValue: BinaryValueDescriptor = radialDimensionsLayout.value
  val backgroundPositionLayout: BinaryStructDescriptor =
      BinaryStructDescriptor(
          BinaryStructDescriptor.Field(0, "left", binaryLength, true),
          BinaryStructDescriptor.Field(1, "top", binaryLength, true),
          BinaryStructDescriptor.Field(2, "right", binaryLength, true),
          BinaryStructDescriptor.Field(3, "bottom", binaryLength, true),
      )
  val backgroundPositionValue: BinaryValueDescriptor = backgroundPositionLayout.value
  val radialSizeKeyword: BinaryValueDescriptor =
      BinaryValueDescriptor.enumeration(
          "closest-side",
          "farthest-side",
          "closest-corner",
          "farthest-corner",
      )
  val radialSize: BinaryValueDescriptor =
      BinaryValueDescriptor.union(
          BinaryValueDescriptor.NULL,
          radialSizeKeyword,
          radialDimensionsValue,
      )
  val backgroundImageType: BinaryValueDescriptor =
      BinaryValueDescriptor.enumeration(
          "linear-gradient",
          "radial-gradient",
          "conic-gradient",
          "url",
      )
  val radialShape: BinaryValueDescriptor = BinaryValueDescriptor.enumeration("circle", "ellipse")
  val backgroundImageLayout: BinaryStructDescriptor =
      BinaryStructDescriptor(
          BinaryStructDescriptor.Field(0, "type", backgroundImageType, false),
          BinaryStructDescriptor.Field(1, "direction", gradientDirectionValue, true),
          BinaryStructDescriptor.Field(2, "colorStops", colorStopsValue, true),
          BinaryStructDescriptor.Field(3, "shape", radialShape, true),
          BinaryStructDescriptor.Field(4, "size", radialSize, true),
          BinaryStructDescriptor.Field(5, "position", backgroundPositionValue, true),
          BinaryStructDescriptor.Field(6, "from", BinaryValueDescriptor.FLOAT32, true),
          BinaryStructDescriptor.Field(7, "uri", BinaryValueDescriptor.STRING, true),
          BinaryStructDescriptor.Field(8, "intrinsicWidth", BinaryValueDescriptor.FLOAT32, true),
          BinaryStructDescriptor.Field(9, "intrinsicHeight", BinaryValueDescriptor.FLOAT32, true),
      )
  val backgroundImageValue: BinaryValueDescriptor = backgroundImageLayout.value
  val backgroundImagesValue: BinaryValueDescriptor =
      BinaryValueDescriptor.array(backgroundImageValue)
  val binaryAuto: BinaryValueDescriptor = BinaryValueDescriptor.enumeration("auto")
  val binaryLengthOrAuto: BinaryValueDescriptor =
      BinaryValueDescriptor.union(
          BinaryValueDescriptor.NULL,
          BinaryValueDescriptor.FLOAT32,
          BinaryValueDescriptor.PERCENT,
          binaryAuto,
      )
  val backgroundSizeLayout: BinaryStructDescriptor =
      BinaryStructDescriptor(
          BinaryStructDescriptor.Field(0, "x", binaryLengthOrAuto, false),
          BinaryStructDescriptor.Field(1, "y", binaryLengthOrAuto, false),
      )
  val backgroundSizeValue: BinaryValueDescriptor = backgroundSizeLayout.value
  val backgroundSizeKeyword: BinaryValueDescriptor =
      BinaryValueDescriptor.enumeration("cover", "contain")
  val backgroundSizeElement: BinaryValueDescriptor =
      BinaryValueDescriptor.union(backgroundSizeKeyword, backgroundSizeValue)
  val backgroundSizesValue: BinaryValueDescriptor =
      BinaryValueDescriptor.array(backgroundSizeElement)
  val backgroundRepeatKeyword: BinaryValueDescriptor =
      BinaryValueDescriptor.enumeration("repeat", "space", "round", "no-repeat")
  val backgroundRepeatLayout: BinaryStructDescriptor =
      BinaryStructDescriptor(
          BinaryStructDescriptor.Field(0, "x", backgroundRepeatKeyword, false),
          BinaryStructDescriptor.Field(1, "y", backgroundRepeatKeyword, false),
      )
  val backgroundRepeatValue: BinaryValueDescriptor = backgroundRepeatLayout.value
  val backgroundRepeatsValue: BinaryValueDescriptor =
      BinaryValueDescriptor.array(backgroundRepeatValue)
  val backgroundPositionsValue: BinaryValueDescriptor =
      BinaryValueDescriptor.array(backgroundPositionValue)
}
