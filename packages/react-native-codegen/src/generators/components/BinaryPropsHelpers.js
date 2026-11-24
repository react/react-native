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
  ComponentShape,
  NamedShape,
  PropTypeAnnotation,
} from '../../CodegenSchema';

function getBinaryProps(
  component: ComponentShape,
): ReadonlyArray<{prop: NamedShape<PropTypeAnnotation>, id: number}> {
  return component.props.map((prop, index) => ({prop, id: 512 + index}));
}

function supportsBinaryProp(
  type: PropTypeAnnotation | ComponentArrayTypeAnnotation['elementType'],
): boolean {
  switch (type.type) {
    case 'BooleanTypeAnnotation':
    case 'StringTypeAnnotation':
    case 'Int32TypeAnnotation':
    case 'DoubleTypeAnnotation':
    case 'FloatTypeAnnotation':
    case 'StringEnumTypeAnnotation':
    case 'Int32EnumTypeAnnotation':
    case 'MixedTypeAnnotation':
      return true;
    case 'ArrayTypeAnnotation':
      return supportsBinaryProp(type.elementType);
    case 'ObjectTypeAnnotation':
      return type.properties.every(property =>
        supportsBinaryProp(property.typeAnnotation),
      );
    case 'ReservedPropTypeAnnotation':
      return [
        'ColorPrimitive',
        'ImageSourcePrimitive',
        'PointPrimitive',
        'EdgeInsetsPrimitive',
        'DimensionPrimitive',
      ].includes(type.name);
    default:
      return false;
  }
}

function supportsBinaryProps(component: ComponentShape): boolean {
  return component.props.every(prop => supportsBinaryProp(prop.typeAnnotation));
}

// A struct, or an array of structs: its records carry field ids.
function isStructProp(type: PropTypeAnnotation): boolean {
  return (
    type.type === 'ObjectTypeAnnotation' ||
    (type.type === 'ArrayTypeAnnotation' &&
      type.elementType.type === 'ObjectTypeAnnotation')
  );
}

module.exports = {
  getBinaryProps,
  isStructProp,
  supportsBinaryProp,
  supportsBinaryProps,
};
