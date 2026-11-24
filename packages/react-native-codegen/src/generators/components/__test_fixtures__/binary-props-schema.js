/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

'use strict';

/*:: import type {SchemaType} from '../../../CodegenSchema'; */

const schema /*: SchemaType */ = {
  modules: {
    BinaryPropsFixture: {
      type: 'Component',
      components: {
        BinaryPropsRichFixture: {
          generateOptionalProperties: true,
          generateOptionalObjectProperties: true,
          extendsProps: [
            {
              type: 'ReactNativeBuiltInType',
              knownTypeName: 'ReactNativeCoreViewProps',
            },
          ],
          events: [],
          commands: [],
          props: [
            {
              name: 'config',
              optional: true,
              typeAnnotation: {
                type: 'ObjectTypeAnnotation',
                properties: [
                  {
                    name: 'choices',
                    optional: true,
                    typeAnnotation: {
                      type: 'ArrayTypeAnnotation',
                      elementType: {
                        type: 'StringEnumTypeAnnotation',
                        options: ['first', 'second'],
                        default: 'first',
                      },
                    },
                  },
                  {
                    name: 'colors',
                    optional: true,
                    typeAnnotation: {
                      type: 'ArrayTypeAnnotation',
                      elementType: {
                        type: 'ReservedPropTypeAnnotation',
                        name: 'ColorPrimitive',
                      },
                    },
                  },
                  {
                    name: 'offsets',
                    optional: true,
                    typeAnnotation: {
                      type: 'ArrayTypeAnnotation',
                      elementType: {
                        type: 'ReservedPropTypeAnnotation',
                        name: 'PointPrimitive',
                      },
                    },
                  },
                  {
                    name: 'dimensions',
                    optional: true,
                    typeAnnotation: {
                      type: 'ArrayTypeAnnotation',
                      elementType: {
                        type: 'ReservedPropTypeAnnotation',
                        name: 'DimensionPrimitive',
                      },
                    },
                  },
                  {
                    name: 'nested',
                    optional: true,
                    typeAnnotation: {
                      type: 'ArrayTypeAnnotation',
                      elementType: {
                        type: 'ArrayTypeAnnotation',
                        elementType: {
                          type: 'ObjectTypeAnnotation',
                          properties: [
                            {
                              name: 'label',
                              optional: false,
                              typeAnnotation: {
                                type: 'StringTypeAnnotation',
                                default: '',
                              },
                            },
                            {
                              name: 'weight',
                              optional: true,
                              typeAnnotation: {
                                type: 'FloatTypeAnnotation',
                                default: 0,
                              },
                            },
                            {
                              name: 'payload',
                              optional: true,
                              typeAnnotation: {type: 'MixedTypeAnnotation'},
                            },
                          ],
                        },
                      },
                    },
                  },
                  {
                    name: 'image',
                    optional: true,
                    typeAnnotation: {
                      type: 'ReservedPropTypeAnnotation',
                      name: 'ImageSourcePrimitive',
                    },
                  },
                  {
                    name: 'level',
                    optional: true,
                    typeAnnotation: {
                      type: 'Int32EnumTypeAnnotation',
                      options: [0, 2],
                      default: 0,
                    },
                  },
                ],
              },
            },
          ],
        },
        BinaryPropsFixture: {
          extendsProps: [
            {
              type: 'ReactNativeBuiltInType',
              knownTypeName: 'ReactNativeCoreViewProps',
            },
          ],
          events: [],
          commands: [],
          props: [
            {
              name: 'opacity',
              optional: true,
              typeAnnotation: {
                type: 'FloatTypeAnnotation',
                default: 1,
              },
            },
            {
              name: 'title',
              optional: true,
              typeAnnotation: {
                type: 'StringTypeAnnotation',
                default: '',
              },
            },
            {
              name: 'enabled',
              optional: true,
              typeAnnotation: {
                type: 'BooleanTypeAnnotation',
                default: false,
              },
            },
            {
              name: 'count',
              optional: true,
              typeAnnotation: {
                type: 'Int32TypeAnnotation',
                default: 0,
              },
            },
            {
              name: 'precision',
              optional: true,
              typeAnnotation: {
                type: 'DoubleTypeAnnotation',
                default: 0,
              },
            },
            {
              name: 'mode',
              optional: true,
              typeAnnotation: {
                type: 'StringEnumTypeAnnotation',
                default: 'first',
                options: ['first', 'second'],
              },
            },
            {
              name: 'level',
              optional: true,
              typeAnnotation: {
                type: 'Int32EnumTypeAnnotation',
                default: 0,
                options: [0, 2],
              },
            },
            {
              name: 'tint',
              optional: true,
              typeAnnotation: {
                type: 'ReservedPropTypeAnnotation',
                name: 'ColorPrimitive',
              },
            },
            {
              name: 'source',
              optional: true,
              typeAnnotation: {
                type: 'ReservedPropTypeAnnotation',
                name: 'ImageSourcePrimitive',
              },
            },
            {
              name: 'point',
              optional: true,
              typeAnnotation: {
                type: 'ReservedPropTypeAnnotation',
                name: 'PointPrimitive',
              },
            },
            {
              name: 'insets',
              optional: true,
              typeAnnotation: {
                type: 'ReservedPropTypeAnnotation',
                name: 'EdgeInsetsPrimitive',
              },
            },
            {
              name: 'dimension',
              optional: true,
              typeAnnotation: {
                type: 'ReservedPropTypeAnnotation',
                name: 'DimensionPrimitive',
              },
            },
            {
              name: 'numbers',
              optional: true,
              typeAnnotation: {
                type: 'ArrayTypeAnnotation',
                elementType: {
                  type: 'Int32TypeAnnotation',
                },
              },
            },
            {
              name: 'details',
              optional: true,
              typeAnnotation: {
                type: 'ObjectTypeAnnotation',
                properties: [
                  {
                    name: 'label',
                    optional: false,
                    typeAnnotation: {
                      type: 'StringTypeAnnotation',
                      default: '',
                    },
                  },
                  {
                    name: 'amount',
                    optional: false,
                    typeAnnotation: {
                      type: 'DoubleTypeAnnotation',
                      default: 0,
                    },
                  },
                  {
                    name: 'size',
                    optional: true,
                    typeAnnotation: {
                      type: 'StringEnumTypeAnnotation',
                      default: 'small',
                      options: ['small', 'large'],
                    },
                  },
                  {
                    name: 'origin',
                    optional: true,
                    typeAnnotation: {
                      type: 'ObjectTypeAnnotation',
                      properties: [
                        {
                          name: 'x',
                          optional: false,
                          typeAnnotation: {
                            type: 'FloatTypeAnnotation',
                            default: 0,
                          },
                        },
                      ],
                    },
                  },
                ],
              },
            },
            {
              name: 'items',
              optional: true,
              typeAnnotation: {
                type: 'ArrayTypeAnnotation',
                elementType: {
                  type: 'ObjectTypeAnnotation',
                  properties: [
                    {
                      name: 'label',
                      optional: false,
                      typeAnnotation: {
                        type: 'StringTypeAnnotation',
                        default: '',
                      },
                    },
                    {
                      name: 'amount',
                      optional: false,
                      typeAnnotation: {
                        type: 'DoubleTypeAnnotation',
                        default: 0,
                      },
                    },
                  ],
                },
              },
            },
            {
              name: 'payload',
              optional: true,
              typeAnnotation: {type: 'MixedTypeAnnotation'},
            },
          ],
        },
      },
    },
    BinaryPropsOptionalFixture: {
      type: 'Component',
      components: {
        // A cleared prop is sent as an explicit null.
        BinaryPropsOptionalFixture: {
          generateOptionalProperties: true,
          extendsProps: [
            {
              type: 'ReactNativeBuiltInType',
              knownTypeName: 'ReactNativeCoreViewProps',
            },
          ],
          events: [],
          commands: [],
          props: [
            {
              name: 'label',
              optional: true,
              typeAnnotation: {
                type: 'StringTypeAnnotation',
                default: null,
              },
            },
            {
              name: 'ratio',
              optional: true,
              typeAnnotation: {
                type: 'FloatTypeAnnotation',
                default: null,
              },
            },
            {
              name: 'shape',
              optional: true,
              typeAnnotation: {
                type: 'ObjectTypeAnnotation',
                properties: [
                  {
                    name: 'width',
                    optional: false,
                    typeAnnotation: {
                      type: 'FloatTypeAnnotation',
                      default: 0,
                    },
                  },
                ],
              },
            },
            {
              name: 'payload',
              optional: true,
              typeAnnotation: {type: 'MixedTypeAnnotation'},
            },
          ],
        },
      },
    },
    BinaryPropsOptionalObjectFixture: {
      type: 'Component',
      components: {
        // An unset struct field is absent; a field with a default is sent.
        BinaryPropsOptionalObjectFixture: {
          generateOptionalProperties: true,
          generateOptionalObjectProperties: true,
          extendsProps: [
            {
              type: 'ReactNativeBuiltInType',
              knownTypeName: 'ReactNativeCoreViewProps',
            },
          ],
          events: [],
          commands: [],
          props: [
            {
              name: 'config',
              optional: true,
              typeAnnotation: {
                type: 'ObjectTypeAnnotation',
                properties: [
                  {
                    name: 'name',
                    optional: true,
                    typeAnnotation: {
                      type: 'StringTypeAnnotation',
                      default: null,
                    },
                  },
                  {
                    name: 'scale',
                    optional: true,
                    typeAnnotation: {
                      type: 'FloatTypeAnnotation',
                      default: null,
                    },
                  },
                  {
                    name: 'count',
                    optional: true,
                    typeAnnotation: {
                      type: 'Int32TypeAnnotation',
                      default: 1,
                    },
                  },
                ],
              },
            },
          ],
        },
      },
    },
  },
};

module.exports = schema;
