/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

@file:OptIn(com.facebook.react.common.annotations.UnstableReactNativeAPI::class)

package com.facebook.react.uimanager

internal object CoreBinaryStructs {
  val pointLayout =
      BinaryStructDescriptor(
          BinaryStructDescriptor.Field(0, "x", BinaryValueDescriptor.FLOAT32),
          BinaryStructDescriptor.Field(1, "y", BinaryValueDescriptor.FLOAT32),
      )
  val sizeLayout =
      BinaryStructDescriptor(
          BinaryStructDescriptor.Field(0, "width", BinaryValueDescriptor.FLOAT32),
          BinaryStructDescriptor.Field(1, "height", BinaryValueDescriptor.FLOAT32),
      )
  val imageSourceLayout =
      BinaryStructDescriptor(
          BinaryStructDescriptor.Field(
              0,
              "type",
              BinaryValueDescriptor.enumeration("invalid", "remote", "local"),
          ),
          BinaryStructDescriptor.Field(1, "uri", BinaryValueDescriptor.STRING),
          BinaryStructDescriptor.Field(2, "bundle", BinaryValueDescriptor.STRING),
          BinaryStructDescriptor.Field(3, "scale", BinaryValueDescriptor.FLOAT32),
          BinaryStructDescriptor.Field(4, "width", BinaryValueDescriptor.FLOAT32),
          BinaryStructDescriptor.Field(5, "height", BinaryValueDescriptor.FLOAT32),
          BinaryStructDescriptor.Field(6, "body", BinaryValueDescriptor.STRING),
          BinaryStructDescriptor.Field(7, "method", BinaryValueDescriptor.STRING),
          BinaryStructDescriptor.Field(
              8,
              "cache",
              BinaryValueDescriptor.enumeration(
                  "default",
                  "reload",
                  "force-cache",
                  "only-if-cached",
              ),
          ),
          BinaryStructDescriptor.Field(9, "headers", BinaryValueDescriptor.MIXED),
      )
  val maintainVisibleContentPositionLayout =
      BinaryStructDescriptor(
          BinaryStructDescriptor.Field(0, "minIndexForVisible", BinaryValueDescriptor.INT32),
          BinaryStructDescriptor.Field(
              1,
              "autoscrollToTopThreshold",
              BinaryValueDescriptor.INT32,
              true,
          ),
      )
}
