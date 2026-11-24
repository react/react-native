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

import type {
  ComponentArrayTypeAnnotation,
  NamedShape,
  PropTypeAnnotation,
} from '../../CodegenSchema';

const {generateStructName} = require('./CppHelpers');

type BinaryType =
  PropTypeAnnotation | ComponentArrayTypeAnnotation['elementType'];

const primitiveKinds: {[kind: string]: [string, string]} = {
  BooleanTypeAnnotation: ['binaryBool', 'BOOL'],
  Int32TypeAnnotation: ['binaryInt32', 'INT32'],
  FloatTypeAnnotation: ['binaryFloat32', 'FLOAT32'],
  DoubleTypeAnnotation: ['binaryFloat64', 'FLOAT64'],
  StringTypeAnnotation: ['binaryString', 'STRING'],
  MixedTypeAnnotation: ['binaryMixed', 'MIXED'],
};

function cppDescriptor(
  type: BinaryType,
  component: string,
  path: ReadonlyArray<string>,
  declarations: Array<string>,
  suffix: string = '',
): string {
  const primitive = primitiveKinds[type.type];
  if (primitive != null) return primitive[0];
  const name = `${generateStructName(component, path)}BinaryValue${suffix}`;
  switch (type.type) {
    case 'ObjectTypeAnnotation':
      return `${generateStructName(component, path)}Value`;
    case 'ArrayTypeAnnotation': {
      const element = cppDescriptor(
        type.elementType,
        component,
        path,
        declarations,
        suffix + 'Element',
      );
      declarations.push(
        `inline constexpr BinaryValueDescriptor ${name}{BinaryValueKind::Array, nullptr, &${element}};`,
      );
      return name;
    }
    case 'StringEnumTypeAnnotation': {
      declarations.push(
        `inline constexpr std::array<std::string_view, ${type.options.length}> ${name}Values{{${type.options.map(value => JSON.stringify(value)).join(', ')}}};`,
      );
      declarations.push(
        `inline constexpr BinaryValueDescriptor ${name}{BinaryValueKind::Enum, nullptr, nullptr, {}, ${name}Values};`,
      );
      return name;
    }
    case 'Int32EnumTypeAnnotation': {
      declarations.push(
        `inline constexpr std::array<double, ${type.options.length}> ${name}Values{{${type.options.join(', ')}}};`,
      );
      declarations.push(
        `inline constexpr BinaryValueDescriptor ${name}{BinaryValueKind::Enum, nullptr, nullptr, {}, {}, ${name}Values};`,
      );
      return name;
    }
    case 'ReservedPropTypeAnnotation':
      switch (type.name) {
        case 'ColorPrimitive':
          return 'binaryInt32';
        case 'DimensionPrimitive':
          return 'binaryYogaValueDescriptor';
        case 'ImageSourcePrimitive':
          return 'imageSourceValue';
        case 'PointPrimitive':
          return 'pointValue';
        case 'EdgeInsetsPrimitive':
          return 'edgeInsetsValue';
        default:
          return 'binaryMixed';
      }
    default:
      return 'binaryMixed';
  }
}

function javaDescriptor(
  type: BinaryType,
  path: ReadonlyArray<string>,
  structure: (
    path: ReadonlyArray<string>,
    properties: ReadonlyArray<NamedShape<PropTypeAnnotation>>,
  ) => string,
): string {
  const primitive = primitiveKinds[type.type];
  if (primitive != null) return `BinaryValueDescriptor.${primitive[1]}`;
  switch (type.type) {
    case 'ObjectTypeAnnotation':
      return `BinaryValueDescriptor.structure(${structure(path, type.properties)})`;
    case 'ArrayTypeAnnotation':
      return `BinaryValueDescriptor.array(${javaDescriptor(type.elementType, path, structure)})`;
    case 'StringEnumTypeAnnotation':
      return `BinaryValueDescriptor.enumeration(${type.options.map(value => JSON.stringify(value)).join(', ')})`;
    case 'Int32EnumTypeAnnotation':
      return `BinaryValueDescriptor.numericEnumeration(${type.options.map(value => `${value}d`).join(', ')})`;
    case 'ReservedPropTypeAnnotation':
      if (type.name === 'DimensionPrimitive')
        return 'BinaryValueDescriptor.union(BinaryValueDescriptor.FLOAT32, BinaryValueDescriptor.PERCENT_EXACT, BinaryValueDescriptor.enumeration("undefined", "auto", "max-content", "fit-content", "stretch"))';
      if (type.name === 'ImageSourcePrimitive') {
        const fields = [
          [
            'type',
            'BinaryValueDescriptor.enumeration("invalid", "remote", "local")',
          ],
          ['uri', 'BinaryValueDescriptor.STRING'],
          ['bundle', 'BinaryValueDescriptor.STRING'],
          ['scale', 'BinaryValueDescriptor.FLOAT32'],
          ['width', 'BinaryValueDescriptor.FLOAT32'],
          ['height', 'BinaryValueDescriptor.FLOAT32'],
          ['body', 'BinaryValueDescriptor.STRING'],
          ['method', 'BinaryValueDescriptor.STRING'],
          [
            'cache',
            'BinaryValueDescriptor.enumeration("default", "reload", "force-cache", "only-if-cached")',
          ],
          ['headers', 'BinaryValueDescriptor.MIXED'],
        ];
        return `BinaryValueDescriptor.structure(new BinaryStructDescriptor(${fields.map(([name, value], id) => `new BinaryStructDescriptor.Field(${id}, "${name}", ${value})`).join(', ')}))`;
      }
      if (type.name === 'ColorPrimitive') return 'BinaryValueDescriptor.INT32';
      if (
        type.name === 'PointPrimitive' ||
        type.name === 'EdgeInsetsPrimitive'
      ) {
        const names =
          type.name === 'PointPrimitive'
            ? ['x', 'y']
            : ['left', 'top', 'right', 'bottom'];
        return `BinaryValueDescriptor.structure(new BinaryStructDescriptor(${names.map((name, id) => `new BinaryStructDescriptor.Field(${id}, "${name}", BinaryValueDescriptor.FLOAT32)`).join(', ')}))`;
      }
      return 'BinaryValueDescriptor.MIXED';
    default:
      return 'BinaryValueDescriptor.MIXED';
  }
}

module.exports = {cppDescriptor, javaDescriptor};
