/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict
 * @format
 */

'use strict';

/**
 * Single source of truth for the 6 reserved primitive types used in
 * React Native component props. Each type maps to its per-language
 * representation (C++ type name, C++ includes, Java imports).
 *
 * Previously these mappings were scattered across CppHelpers.js,
 * ComponentsGeneratorUtils.js, and JavaHelpers.js.
 */

export type ReservedPrimitiveName =
  | 'ColorPrimitive'
  | 'EdgeInsetsPrimitive'
  | 'ImageRequestPrimitive'
  | 'ImageSourcePrimitive'
  | 'PointPrimitive'
  | 'DimensionPrimitive';

type CppTypeInfo = {
  readonly typeName: string,
  readonly localIncludes: ReadonlyArray<string>,
  readonly conversionIncludes: ReadonlyArray<string>,
};

type JavaImportInfo = {
  readonly interfaceImports: ReadonlyArray<string>,
  readonly delegateImports: ReadonlyArray<string>,
};

type ReservedTypeMapping = {
  readonly cpp: CppTypeInfo,
  readonly java: JavaImportInfo,
};

const RESERVED_TYPES: Readonly<
  Record<ReservedPrimitiveName, ReservedTypeMapping>,
> = {
  ColorPrimitive: {
    cpp: {
      typeName: 'SharedColor',
      localIncludes: ['#include <React/Graphics.h>'],
      conversionIncludes: [],
    },
    java: {
      interfaceImports: [],
      delegateImports: ['import com.facebook.react.bridge.ColorPropConverter;'],
    },
  },
  ImageSourcePrimitive: {
    cpp: {
      typeName: 'ImageSource',
      localIncludes: [
        '#include <React/ImageManager.h>',
        '#ifdef RN_SERIALIZABLE_STATE\n#include <react/renderer/imagemanager/BinaryImageSource.h>\n#endif',
      ],
      conversionIncludes: ['#include <React/Image.h>'],
    },
    java: {
      interfaceImports: ['import com.facebook.react.bridge.ReadableMap;'],
      delegateImports: ['import com.facebook.react.bridge.ReadableMap;'],
    },
  },
  ImageRequestPrimitive: {
    cpp: {
      typeName: 'ImageRequest',
      localIncludes: ['#include <React/ImageManager.h>'],
      conversionIncludes: [],
    },
    java: {
      // ImageRequestPrimitive is not used in Java component props
      interfaceImports: [],
      delegateImports: [],
    },
  },
  PointPrimitive: {
    cpp: {
      typeName: 'Point',
      localIncludes: ['#include <React/Graphics.h>'],
      conversionIncludes: [],
    },
    java: {
      interfaceImports: ['import com.facebook.react.bridge.ReadableMap;'],
      delegateImports: ['import com.facebook.react.bridge.ReadableMap;'],
    },
  },
  EdgeInsetsPrimitive: {
    cpp: {
      typeName: 'EdgeInsets',
      localIncludes: ['#include <React/Graphics.h>'],
      conversionIncludes: [],
    },
    java: {
      interfaceImports: ['import com.facebook.react.bridge.ReadableMap;'],
      delegateImports: ['import com.facebook.react.bridge.ReadableMap;'],
    },
  },
  DimensionPrimitive: {
    cpp: {
      typeName: 'YGValue',
      localIncludes: [
        '#include <yoga/Yoga.h>',
        '#ifdef RN_SERIALIZABLE_STATE\n#include <react/renderer/core/BinaryYogaValue.h>\n#endif',
        '#include <React/RendererCore.h>',
      ],
      conversionIncludes: ['#include <React/View.h>'],
    },
    java: {
      interfaceImports: ['import com.facebook.yoga.YogaValue;'],
      delegateImports: [
        'import com.facebook.react.bridge.DimensionPropConverter;',
      ],
    },
  },
};

function getCppTypeForReservedPrimitive(name: ReservedPrimitiveName): string {
  return RESERVED_TYPES[name].cpp.typeName;
}

function getCppLocalIncludesForReservedPrimitive(
  name: ReservedPrimitiveName,
): ReadonlyArray<string> {
  return RESERVED_TYPES[name].cpp.localIncludes;
}

function getCppConversionIncludesForReservedPrimitive(
  name: ReservedPrimitiveName,
): ReadonlyArray<string> {
  return RESERVED_TYPES[name].cpp.conversionIncludes;
}

function getJavaImportsForReservedPrimitive(
  name: ReservedPrimitiveName,
  type: 'interface' | 'delegate',
): ReadonlyArray<string> {
  const info = RESERVED_TYPES[name].java;
  return type === 'interface' ? info.interfaceImports : info.delegateImports;
}

module.exports = {
  RESERVED_TYPES,
  getCppTypeForReservedPrimitive,
  getCppLocalIncludesForReservedPrimitive,
  getCppConversionIncludesForReservedPrimitive,
  getJavaImportsForReservedPrimitive,
};
