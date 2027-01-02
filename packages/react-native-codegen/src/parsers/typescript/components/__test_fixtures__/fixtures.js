/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

// @licenselint-loose-mode

'use strict';

const EVENT_DEFINITION = `
  boolean_required: boolean;
  boolean_optional_key?: boolean;
  boolean_optional_value: boolean | null | undefined;
  boolean_optional_both?: boolean | null | undefined;

  string_required: string;
  string_optional_key?: (string);
  string_optional_value: (string) | null | undefined;
  string_optional_both?: (string | null | undefined);

  double_required: Double;
  double_optional_key?: Double;
  double_optional_value: Double | null | undefined;
  double_optional_both?: Double | null | undefined;

  float_required: Float;
  float_optional_key?: Float;
  float_optional_value: Float | null | undefined;
  float_optional_both?: Float | null | undefined;

  int32_required: Int32;
  int32_optional_key?: Int32;
  int32_optional_value: Int32 | null | undefined;
  int32_optional_both?: Int32 | null | undefined;

  union_required: 'small' | 'large';
  union_optional_key?: 'small' | 'large';
  union_optional_value: ('small' | 'large') | null | undefined;
  union_optional_both?: ('small' | 'large') | null | undefined;

  object_required: {
    boolean_required: boolean;
  };

  object_optional_key?: {
    string_optional_key?: string;
  };

  object_optional_value: {
    float_optional_value: Float | null | undefined;
  } | null | undefined;

  object_optional_both?: {
    int32_optional_both?: Int32 | null | undefined;
  } | null | undefined;

  object_required_nested_2_layers: {
    object_optional_nested_1_layer?: {
      boolean_required: Int32;
      string_optional_key?: string;
      double_optional_value: Double | null | undefined;
      float_optional_value: Float | null | undefined;
      int32_optional_both?: Int32 | null | undefined;
    } | null | undefined;
  };

  object_readonly_required: Readonly<{
    boolean_required: boolean;
  }>;

  object_readonly_optional_key?: Readonly<{
    string_optional_key?: string;
  }>;

  object_readonly_optional_value: Readonly<{
    float_optional_value: Float | null | undefined;
  }> | null | undefined;

  object_readonly_optional_both?: Readonly<{
    int32_optional_both?: Int32 | null | undefined;
  }> | null | undefined;

  boolean_array_required: boolean[];
  boolean_array_optional_key?: ReadonlyArray<boolean>;
  boolean_array_optional_value: boolean[] | null | undefined;
  boolean_array_optional_both?: boolean[] | null | undefined;

  string_array_required: string[];
  string_array_optional_key?: (string[]);
  string_array_optional_value: (string[]) | null | undefined;
  string_array_optional_both?: (string[] | null | undefined);

  double_array_required: Double[];
  double_array_optional_key?: Double[];
  double_array_optional_value: Double[] | null | undefined;
  double_array_optional_both?: Double[] | null | undefined;

  float_array_required: Float[];
  float_array_optional_key?: Float[];
  float_array_optional_value: Float[] | null | undefined;
  float_array_optional_both?: Float[] | null | undefined;

  int32_array_required: Int32[];
  int32_array_optional_key?: Int32[];
  int32_array_optional_value: Int32[] | null | undefined;
  int32_array_optional_both?: Int32[] | null | undefined;

  union_array_required: ('small' | 'large')[];
  union_array_optional_key?: Array<'small' | 'large'>;
  union_array_optional_value: ('small' | 'large')[] | null | undefined;
  union_array_optional_both?: ('small' | 'large')[] | null | undefined;

  object_array_required: {
    boolean_required: boolean;
  }[];

  object_array_optional_key?: {
    string_optional_key?: string;
  }[];

  object_array_optional_value: {
    float_optional_value: Float | null | undefined;
  }[] | null | undefined;

  object_array_optional_both?: {
    int32_optional_both?: Int32 | null | undefined;
  }[] | null | undefined;

  int32_array_array_required: Int32[][];
  int32_array_array_optional_key?: ReadonlyArray<ReadonlyArray<Int32>>;
  int32_array_array_optional_value: Int32[][] | null | undefined;
  int32_array_array_optional_both?: Int32[][] | null | undefined;
`;

const ONE_OF_EACH_PROP_EVENT_DEFAULT_AND_OPTIONS = `
/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

'use strict';

import type {
  BubblingEventHandler,
  DirectEventHandler,
  WithDefault,
} from 'CodegenTypes';
import type {ViewProps} from 'ViewPropTypes';
import type {HostComponent} from 'react-native';

const codegenNativeComponent = require('codegenNativeComponent');

export interface ModuleProps extends ViewProps {
  // Props
  boolean_default_true_optional_both?: WithDefault<boolean, true>;

  // Events
  onDirectEventDefinedInlineNull: DirectEventHandler<null>;
  onBubblingEventDefinedInlineNull: BubblingEventHandler<null>;
}

export default codegenNativeComponent<ModuleProps>('Module', {
  interfaceOnly: true,
  paperComponentName: 'RCTModule',
}) as HostComponent<ModuleProps>;
`;

const ONE_OF_EACH_PROP_EVENT_DEFAULT_AND_OPTIONS_NO_CAST = `
/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

const codegenNativeComponent = require('codegenNativeComponent');

import type {
  BubblingEventHandler,
  DirectEventHandler,
  WithDefault,
} from 'CodegenTypes';
import type {ViewProps} from 'ViewPropTypes';
import type {HostComponent} from 'react-native';

export interface ModuleProps extends ViewProps {
  // Props
  boolean_default_true_optional_both?: WithDefault<boolean, true>;

  // Events
  onDirectEventDefinedInlineNull: DirectEventHandler<null>;
  onBubblingEventDefinedInlineNull: BubblingEventHandler<null>;
}

export default codegenNativeComponent<ModuleProps>('Module', {
  interfaceOnly: true,
  excludedPlatforms: ['android'],
  paperComponentName: 'RCTModule',
}) as HostComponent<ModuleProps>;
`;

const NO_PROPS_EVENTS_ONLY_DEPRECATED_VIEW_CONFIG_NAME_OPTION = `
/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

const codegenNativeComponent = require('codegenNativeComponent');

import type {ViewProps} from 'ViewPropTypes';
import type {HostComponent} from 'react-native';

export interface ModuleProps extends ViewProps {

}

export default codegenNativeComponent<ModuleProps>('Module', {
  deprecatedViewConfigName: 'DeprecateModuleName',
}) as HostComponent<ModuleProps>;
`;

const ALL_PROP_TYPES_NO_EVENTS = `
/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

'use strict';

const codegenNativeComponent = require('codegenNativeComponent');

import type {Int32, Double, Float, WithDefault, UnsafeMixed} from 'CodegenTypes';
import type {ImageSource} from 'ImageSource';
import type {
  ColorValue,
  ColorArrayValue,
  PointValue,
  EdgeInsetsValue,
  DimensionValue,
} from 'StyleSheetTypes';
import type {ViewProps} from 'ViewPropTypes';
import type {HostComponent} from 'react-native';

export interface ModuleProps extends ViewProps {
  // Props
  // Boolean props
  boolean_required: boolean;
  boolean_optional_key?: WithDefault<boolean, true>;
  boolean_optional_both?: WithDefault<boolean, true>;

  // Boolean props, null default
  boolean_null_optional_key?: WithDefault<boolean, null>;
  boolean_null_optional_both?: WithDefault<boolean, null>;

  // String props
  string_required: string;
  string_optional_key?: WithDefault<string, ''>;
  string_optional_both?: WithDefault<string, ''>;

  // String props, null default
  string_null_optional_key?: WithDefault<string, null>;
  string_null_optional_both?: WithDefault<string, null>;

  // Stringish props
  stringish_required: Stringish;
  stringish_optional_key?: WithDefault<Stringish, ''>;
  stringish_optional_both?: WithDefault<Stringish, ''>;

  // Stringish props, null default
  stringish_null_optional_key?: WithDefault<Stringish, null>;
  stringish_null_optional_both?: WithDefault<Stringish, null>;

  // Double props
  double_required: Double;
  double_optional_key?: WithDefault<Double, 1.1>;
  double_optional_both?: WithDefault<Double, 1.1>;

  // Float props
  float_required: Float;
  float_optional_key?: WithDefault<Float, 1.1>;
  float_optional_both?: WithDefault<Float, 1.1>;

  // Float props, null default
  float_null_optional_key?: WithDefault<Float, null>;
  float_null_optional_both?: WithDefault<Float, null>;

  // Int32 props
  int32_required: Int32;
  int32_optional_key?: WithDefault<Int32, 1>;
  int32_optional_both?: WithDefault<Int32, 1>;

  // String enum props
  enum_optional_key?: WithDefault<'small' | 'large', 'small'>;
  enum_optional_both?: WithDefault<'small' | 'large', 'small'>;

  // Int enum props
  int_enum_optional_key?: WithDefault<0 | 1, 0>;

  // Object props
  object_optional_key?: Readonly<{prop: string}>;
  object_optional_both?: Readonly<{prop: string} | null | undefined>;
  object_optional_value: Readonly<{prop: string} | null | undefined>;

  // ImageSource props
  image_required: ImageSource;
  image_optional_value: ImageSource | null | undefined;
  image_optional_both?: ImageSource | null | undefined;

  // ColorValue props
  color_required: ColorValue;
  color_optional_key?: ColorValue;
  color_optional_value: ColorValue | null | undefined;
  color_optional_both?: ColorValue | null | undefined;

  // ColorArrayValue props
  color_array_required: ColorArrayValue;
  color_array_optional_key?: ColorArrayValue;
  color_array_optional_value: ColorArrayValue | null | undefined;
  color_array_optional_both?: ColorArrayValue | null | undefined;

  // ProcessedColorValue props
  processed_color_required: ProcessedColorValue;
  processed_color_optional_key?: ProcessedColorValue;
  processed_color_optional_value: ProcessedColorValue | null | undefined;
  processed_color_optional_both?: ProcessedColorValue | null | undefined;

  // PointValue props
  point_required: PointValue;
  point_optional_key?: PointValue;
  point_optional_value: PointValue | null | undefined;
  point_optional_both?: PointValue | null | undefined;

  // EdgeInsets props
  insets_required: EdgeInsetsValue;
  insets_optional_key?: EdgeInsetsValue;
  insets_optional_value: EdgeInsetsValue | null | undefined;
  insets_optional_both?: EdgeInsetsValue | null | undefined;


  // DimensionValue props
  dimension_required: DimensionValue;
  dimension_optional_key?: DimensionValue;
  dimension_optional_value: DimensionValue | null | undefined;
  dimension_optional_both?: DimensionValue | null | undefined;

  // Mixed props
  mixed_required: UnsafeMixed,
  mixed_optional_key?: UnsafeMixed,
}

export default codegenNativeComponent<ModuleProps>(
  'Module',
) as HostComponent<ModuleProps>;
`;

const ARRAY_PROP_TYPES_NO_EVENTS = `
/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

'use strict';

const codegenNativeComponent = require('codegenNativeComponent');

import type {Int32, Double, Float, UnsafeMixed, WithDefault} from 'CodegenTypes';
import type {ImageSource} from 'ImageSource';
import type {
  ColorValue,
  ColorArrayValue,
  PointValue,
  EdgeInsetsValue,
  DimensionValue,
} from 'StyleSheetTypes';
import type {ViewProps} from 'ViewPropTypes';
import type {HostComponent} from 'react-native';

type ObjectType = Readonly<{prop: string}>;
type ArrayObjectType = ReadonlyArray<Readonly<{prop: string}>>;

export interface ModuleProps extends ViewProps {
  // Props
  // Boolean props
  array_boolean_required: ReadonlyArray<boolean>;
  array_boolean_optional_key?: ReadonlyArray<boolean>;
  array_boolean_optional_value: ReadonlyArray<boolean> | null | undefined;
  array_boolean_optional_both?: ReadonlyArray<boolean> | null | undefined;

  // String props
  array_string_required: ReadonlyArray<string>;
  array_string_optional_key?: ReadonlyArray<string>;
  array_string_optional_value: ReadonlyArray<string> | null | undefined;
  array_string_optional_both?: ReadonlyArray<string> | null | undefined;

  // Double props
  array_double_required: ReadonlyArray<Double>;
  array_double_optional_key?: ReadonlyArray<Double>;
  array_double_optional_value: ReadonlyArray<Double> | null | undefined;
  array_double_optional_both?: ReadonlyArray<Double> | null | undefined;

  // Float props
  array_float_required: ReadonlyArray<Float>;
  array_float_optional_key?: ReadonlyArray<Float>;
  array_float_optional_value: ReadonlyArray<Float> | null | undefined;
  array_float_optional_both?: ReadonlyArray<Float> | null | undefined;

  // Int32 props
  array_int32_required: ReadonlyArray<Int32>;
  array_int32_optional_key?: ReadonlyArray<Int32>;
  array_int32_optional_value: ReadonlyArray<Int32> | null | undefined;
  array_int32_optional_both?: ReadonlyArray<Int32> | null | undefined;

  // String enum props
  array_enum_optional_key?: WithDefault<
    ReadonlyArray<'small' | 'large'>,
    'small'
  >;
  array_enum_optional_both?: WithDefault<
    ReadonlyArray<'small' | 'large'>,
    'small'
  >;

  // ImageSource props
  array_image_required: ReadonlyArray<ImageSource>;
  array_image_optional_key?: ReadonlyArray<ImageSource>;
  array_image_optional_value: ReadonlyArray<ImageSource> | null | undefined;
  array_image_optional_both?: ReadonlyArray<ImageSource> | null | undefined;

  // ColorValue props
  array_color_required: ReadonlyArray<ColorValue>;
  array_color_optional_key?: ReadonlyArray<ColorValue>;
  array_color_optional_value: ReadonlyArray<ColorValue> | null | undefined;
  array_color_optional_both?: ReadonlyArray<ColorValue> | null | undefined;

  // PointValue props
  array_point_required: ReadonlyArray<PointValue>;
  array_point_optional_key?: ReadonlyArray<PointValue>;
  array_point_optional_value: ReadonlyArray<PointValue> | null | undefined;
  array_point_optional_both?: ReadonlyArray<PointValue> | null | undefined;

  // EdgeInsetsValue props
  array_insets_required: ReadonlyArray<EdgeInsetsValue>;
  array_insets_optional_key?: ReadonlyArray<EdgeInsetsValue>;
  array_insets_optional_value: ReadonlyArray<EdgeInsetsValue> | null | undefined;
  array_insets_optional_both?: ReadonlyArray<EdgeInsetsValue> | null | undefined;

  // DimensionValue props
  array_dimension_required: ReadonlyArray<DimensionValue>;
  array_dimension_optional_key?: ReadonlyArray<DimensionValue>;
  array_dimension_optional_value: ReadonlyArray<DimensionValue> | null | undefined;
  array_dimension_optional_both?: ReadonlyArray<DimensionValue> | null | undefined;

  // Object props
  array_object_required: ReadonlyArray<Readonly<{prop: string}>>;
  array_object_optional_key?: ReadonlyArray<Readonly<{prop: string}>>;
  array_object_optional_value: ArrayObjectType | null | undefined;
  array_object_optional_both?: ReadonlyArray<ObjectType> | null | undefined;

  // UnsafeMixed props
  array_mixed_required: ReadonlyArray<UnsafeMixed>;
  array_mixed_optional_key?: ReadonlyArray<UnsafeMixed>;
  array_mixed_optional_value: ReadonlyArray<UnsafeMixed> | null | undefined;
  array_mixed_optional_both?: ReadonlyArray<UnsafeMixed> | null | undefined;

  // Nested array object types
  array_of_array_object_required: ReadonlyArray<
    Readonly<{
      // This needs to be the same name as the top level array above
      array_object_required: ReadonlyArray<Readonly<{prop: string}>>;
    }>
  >;
  array_of_array_object_optional_key?: ReadonlyArray<
    Readonly<{
      // This needs to be the same name as the top level array above
      array_object_optional_key: ReadonlyArray<Readonly<{prop?: string}>>;
    }>
  >;
  array_of_array_object_optional_value: ReadonlyArray<
    Readonly<{
      // This needs to be the same name as the top level array above
      array_object_optional_value: ReadonlyArray<
        Readonly<{prop: string | null | undefined}>
      >;
    }>
  > | null | undefined;
  array_of_array_object_optional_both?: ReadonlyArray<
    Readonly<{
      // This needs to be the same name as the top level array above
      array_object_optional_both: ReadonlyArray<
        Readonly<{prop?: string | null | undefined}>
      >;
    }>
  > | null | undefined;

  // Nested array of array of object types
  array_of_array_of_object_required: ReadonlyArray<
    ReadonlyArray<
      Readonly<{
        prop: string;
      }>
    >
  >;

  // Nested array of array of object types (in file)
  array_of_array_of_object_required_in_file: ReadonlyArray<
    ReadonlyArray<ObjectType>
  >;

  // Nested array of array of object types (with spread)
  array_of_array_of_object_required_with_spread: ReadonlyArray<
    ReadonlyArray<
      Readonly<ObjectType & {}>,
    >,
  >,
}

export default codegenNativeComponent<ModuleProps>(
  'Module',
) as HostComponent<ModuleProps>;
`;

const ARRAY2_PROP_TYPES_NO_EVENTS = `
/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

'use strict';

const codegenNativeComponent = require('codegenNativeComponent');

import type {Int32, Double, Float, WithDefault} from 'CodegenTypes';
import type {ImageSource} from 'ImageSource';
import type {
  ColorValue,
  ColorArrayValue,
  PointValue,
  EdgeInsetsValue,
} from 'StyleSheetTypes';
import type {ViewProps} from 'ViewPropTypes';
import type {HostComponent} from 'react-native';

type ObjectType = Readonly<{prop: string}>;
type ArrayObjectType = readonly Readonly<{prop: string}>[];

export interface ModuleProps extends ViewProps {
  // Props
  // Boolean props
  array_boolean_required: readonly boolean[];
  array_boolean_optional_key?: readonly boolean[];
  array_boolean_optional_value: readonly boolean[] | null | undefined;
  array_boolean_optional_both?: readonly boolean[] | null | undefined;

  // String props
  array_string_required: readonly string[];
  array_string_optional_key?: readonly string[];
  array_string_optional_value: readonly string[] | null | undefined;
  array_string_optional_both?: readonly string[] | null | undefined;

  // Double props
  array_double_required: readonly Double[];
  array_double_optional_key?: readonly Double[];
  array_double_optional_value: readonly Double[] | null | undefined;
  array_double_optional_both?: readonly Double[] | null | undefined;

  // Float props
  array_float_required: readonly Float[];
  array_float_optional_key?: readonly Float[];
  array_float_optional_value: readonly Float[] | null | undefined;
  array_float_optional_both?: readonly Float[] | null | undefined;

  // Int32 props
  array_int32_required: readonly Int32[];
  array_int32_optional_key?: readonly Int32[];
  array_int32_optional_value: readonly Int32[] | null | undefined;
  array_int32_optional_both?: readonly Int32[] | null | undefined;

  // String enum props
  array_enum_optional_key?: WithDefault<
    readonly ('small' | 'large')[],
    'small'
  >;
  array_enum_optional_both?: WithDefault<
    readonly ('small' | 'large')[],
    'small'
  >;

  // ImageSource props
  array_image_required: readonly ImageSource[];
  array_image_optional_key?: readonly ImageSource[];
  array_image_optional_value: readonly ImageSource[] | null | undefined;
  array_image_optional_both?: readonly ImageSource[] | null | undefined;

  // ColorValue props
  array_color_required: readonly ColorValue[];
  array_color_optional_key?: readonly ColorValue[];
  array_color_optional_value: readonly ColorValue[] | null | undefined;
  array_color_optional_both?: readonly ColorValue[] | null | undefined;

  // PointValue props
  array_point_required: readonly PointValue[];
  array_point_optional_key?: readonly PointValue[];
  array_point_optional_value: readonly PointValue[] | null | undefined;
  array_point_optional_both?: readonly PointValue[] | null | undefined;

  // EdgeInsetsValue props
  array_insets_required: readonly EdgeInsetsValue[];
  array_insets_optional_key?: readonly EdgeInsetsValue[];
  array_insets_optional_value: readonly EdgeInsetsValue[] | null | undefined;
  array_insets_optional_both?: readonly EdgeInsetsValue[] | null | undefined;

  // Object props
  array_object_required: readonly Readonly<{prop: string}>[];
  array_object_optional_key?: readonly Readonly<{prop: string}>[];
  array_object_optional_value: ArrayObjectType | null | undefined;
  array_object_optional_both?: readonly ObjectType[] | null | undefined;

  // Nested array object types
  array_of_array_object_required: readonly Readonly<{
      // This needs to be the same name as the top level array above
      array_object_required: readonly Readonly<{prop: string}>[];
    }>[];
  array_of_array_object_optional_key?: readonly Readonly<{
      // This needs to be the same name as the top level array above
      array_object_optional_key: readonly Readonly<{prop?: string}>[];
    }>[];
  array_of_array_object_optional_value: readonly Readonly<{
      // This needs to be the same name as the top level array above
      array_object_optional_value: readonly Readonly<{prop: string | null | undefined}>[];
    }>[] | null | undefined;
  array_of_array_object_optional_both?: readonly Readonly<{
      // This needs to be the same name as the top level array above
      array_object_optional_both: readonly Readonly<{prop?: string | null | undefined}>[];
    }>[] | null | undefined;

  // Nested array of array of object types
  array_of_array_of_object_required: readonly Readonly<{
        prop: string;
      }>[][];

  // Nested array of array of object types (in file)
  array_of_array_of_object_required_in_file: readonly ObjectType[][];

  // Nested array of array of object types (with spread)
  array_of_array_of_object_required_with_spread: readonly Readonly<ObjectType & {}>[][];
}

export default codegenNativeComponent<ModuleProps>(
  'Module',
) as HostComponent<ModuleProps>;
`;

const OBJECT_PROP_TYPES_NO_EVENTS = `
/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

'use strict';

const codegenNativeComponent = require('codegenNativeComponent');

import type {Int32, Double, Float, WithDefault} from 'CodegenTypes';
import type {ImageSource} from 'ImageSource';
import type {
  ColorValue,
  ColorArrayValue,
  PointValue,
  EdgeInsetsValue,
  DimensionValue,
} from 'StyleSheetTypes';
import type {ViewProps} from 'ViewPropTypes';
import type {HostComponent} from 'react-native';

export interface ModuleProps extends ViewProps {
  // Props
  // Boolean props
  boolean_required: Readonly<{prop: boolean}>;
  boolean_optional: Readonly<{prop?: WithDefault<boolean, false>}>;

  // String props
  string_required: Readonly<{prop: string}>;
  string_optional: Readonly<{prop?: WithDefault<string, ''>}>;

  // Double props
  double_required: Readonly<{prop: Double}>;
  double_optional: Readonly<{prop?: WithDefault<Double, 0.0>}>;

  // Float props
  float_required: Readonly<{prop: Float}>;
  float_optional: Readonly<{prop?: WithDefault<Float, 0.0>}>;

  // Int32 props
  int_required: Readonly<{prop: Int32}>;
  int_optional: Readonly<{prop?: WithDefault<Int32, 0>}>;

  // String enum props
  enum_optional: Readonly<{
    prop?: WithDefault<ReadonlyArray<'small' | 'large'>, 'small'>;
  }>;

  // ImageSource props
  image_required: Readonly<{prop: ImageSource}>;
  image_optional_key: Readonly<{prop?: ImageSource}>;
  image_optional_value: Readonly<{prop: ImageSource | null | undefined}>;
  image_optional_both: Readonly<{prop?: ImageSource | null | undefined}>;

  // ColorValue props
  color_required: Readonly<{prop: ColorValue}>;
  color_optional_key: Readonly<{prop?: ColorValue}>;
  color_optional_value: Readonly<{prop: ColorValue | null | undefined}>;
  color_optional_both: Readonly<{prop?: ColorValue | null | undefined}>;

  // ProcessedColorValue props
  processed_color_required: Readonly<{prop: ProcessedColorValue}>;
  processed_color_optional_key: Readonly<{prop?: ProcessedColorValue}>;
  processed_color_optional_value: Readonly<{
    prop: ProcessedColorValue | null | undefined;
  }>;
  processed_color_optional_both: Readonly<{
    prop?: ProcessedColorValue | null | undefined;
  }>;

  // PointValue props
  point_required: Readonly<{prop: PointValue}>;
  point_optional_key: Readonly<{prop?: PointValue}>;
  point_optional_value: Readonly<{prop: PointValue | null | undefined}>;
  point_optional_both: Readonly<{prop?: PointValue | null | undefined}>;

  // EdgeInsetsValue props
  insets_required: Readonly<{prop: EdgeInsetsValue}>;
  insets_optional_key: Readonly<{prop?: EdgeInsetsValue}>;
  insets_optional_value: Readonly<{prop: EdgeInsetsValue | null | undefined}>;
  insets_optional_both: Readonly<{prop?: EdgeInsetsValue | null | undefined}>;

  // DimensionValue props
  dimension_required: Readonly<{prop: DimensionValue}>;
  dimension_optional_key: Readonly<{prop?: DimensionValue}>;
  dimension_optional_value: Readonly<{prop: DimensionValue | null | undefined}>;
  dimension_optional_both: Readonly<{prop?: DimensionValue | null | undefined}>;

  // Nested object props
  object_required: Readonly<{prop: Readonly<{nestedProp: string}>}>;
  object_optional_key?: Readonly<{prop: Readonly<{nestedProp: string}>}>;
  object_optional_value: Readonly<{
    prop: Readonly<{nestedProp: string}>;
  }> | null | undefined;
  object_optional_both?: Readonly<{
    prop: Readonly<{nestedProp: string}>;
  }> | null | undefined;
}

export default codegenNativeComponent<ModuleProps>(
  'Module',
) as HostComponent<ModuleProps>;
`;

const PROPS_ALIASED_LOCALLY = `
/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

'use strict';

import type {ViewProps} from 'ViewPropTypes';
import type {HostComponent} from 'react-native';

const codegenNativeComponent = require('codegenNativeComponent');

type DeepSpread = Readonly<{
  otherStringProp: string;
}>;

export interface PropsInFile extends DeepSpread {
  isEnabled: boolean;
  label: string;
}

type ReadOnlyPropsInFile = Readonly<PropsInFile>;

export interface ModuleProps extends ViewProps, ReadOnlyPropsInFile {
  localType: ReadOnlyPropsInFile;
  localArr: ReadonlyArray<ReadOnlyPropsInFile>;
}

export default codegenNativeComponent<ModuleProps>(
  'Module',
) as HostComponent<ModuleProps>;
`;

const EVENTS_DEFINED_INLINE_WITH_ALL_TYPES = `
/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

import type {HostComponent} from 'react-native';
const codegenNativeComponent = require('codegenNativeComponent');

import type {
  Int32,
  Double,
  Float,
  BubblingEventHandler,
  DirectEventHandler,
} from 'CodegenTypes';

import type {ViewProps} from 'ViewPropTypes';

export interface ModuleProps extends ViewProps {
  // No Props

  // Events
  onDirectEventDefinedInline: DirectEventHandler<
    Readonly<{
      ${EVENT_DEFINITION}
    }>
  >;

  onDirectEventDefinedInlineOptionalKey?: (DirectEventHandler<
    Readonly<{
      ${EVENT_DEFINITION}
    }>
  >);

  onDirectEventDefinedInlineOptionalValue: (DirectEventHandler<
    Readonly<{
      ${EVENT_DEFINITION}
    }>
  >) | null | undefined;

  onDirectEventDefinedInlineOptionalBoth?: (DirectEventHandler<
    Readonly<{
      ${EVENT_DEFINITION}
    }>
  > | null | undefined);

  onDirectEventDefinedInlineWithPaperName?: DirectEventHandler<
    Readonly<{
      ${EVENT_DEFINITION}
    }>,
    'paperDirectEventDefinedInlineWithPaperName'
  > | null | undefined;

  onBubblingEventDefinedInline: BubblingEventHandler<
    Readonly<{
      ${EVENT_DEFINITION}
    }>
  >;

  onBubblingEventDefinedInlineOptionalKey?: BubblingEventHandler<
    Readonly<{
      ${EVENT_DEFINITION}
    }>
  >;

  onBubblingEventDefinedInlineOptionalValue: BubblingEventHandler<
    Readonly<{
      ${EVENT_DEFINITION}
    }>
  > | null | undefined;

  onBubblingEventDefinedInlineOptionalBoth?: BubblingEventHandler<
    Readonly<{
      ${EVENT_DEFINITION}
    }>
  > | null | undefined;

  onBubblingEventDefinedInlineWithPaperName?: BubblingEventHandler<
    Readonly<{
      ${EVENT_DEFINITION}
    }>,
    'paperBubblingEventDefinedInlineWithPaperName'
  > | null | undefined;
}

export default codegenNativeComponent<ModuleProps>(
  'Module',
) as HostComponent<ModuleProps>;
`;

const EVENTS_DEFINED_AS_NULL_INLINE = `
/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

'use strict';

const codegenNativeComponent = require('codegenNativeComponent');

import type {BubblingEventHandler, DirectEventHandler} from 'CodegenTypese';
import type {ViewProps} from 'ViewPropTypes';
import type {HostComponent} from 'react-native';

export interface ModuleProps extends ViewProps {
  // No props

  // Events defined inline
  onDirectEventDefinedInlineNull: DirectEventHandler<null>;
  onDirectEventDefinedInlineNullOptionalKey?: DirectEventHandler<null>;
  onDirectEventDefinedInlineNullOptionalValue: DirectEventHandler<null> | null | undefined;
  onDirectEventDefinedInlineNullOptionalBoth?: DirectEventHandler<null>;
  onDirectEventDefinedInlineNullWithPaperName?: DirectEventHandler<
    null,
    'paperDirectEventDefinedInlineNullWithPaperName'
  > | null | undefined;

  onBubblingEventDefinedInlineNull: BubblingEventHandler<undefined>;
  onBubblingEventDefinedInlineNullOptionalKey?: BubblingEventHandler<undefined>;
  onBubblingEventDefinedInlineNullOptionalValue: BubblingEventHandler<undefined> | null | undefined;
  onBubblingEventDefinedInlineNullOptionalBoth?: BubblingEventHandler<undefined> | null | undefined;
  onBubblingEventDefinedInlineNullWithPaperName?: BubblingEventHandler<
  undefined,
    'paperBubblingEventDefinedInlineNullWithPaperName'
  > | null | undefined;
}

export default codegenNativeComponent<ModuleProps>(
  'Module',
) as HostComponent<ModuleProps>;
`;

const PROPS_AND_EVENTS_TYPES_EXPORTED = `
/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

const codegenNativeComponent = require('codegenNativeComponent');

import type {ViewProps} from 'ViewPropTypes';
import type {HostComponent} from 'react-native';
import type {
  BubblingEventHandler,
  DirectEventHandler,
} from 'CodegenTypes';

export type EventInFile = Readonly<{
  ${EVENT_DEFINITION}
}>;

export interface ModuleProps extends ViewProps {
  // No props

  // Events defined inline
  onBubblingEventDefinedInline: BubblingEventHandler<EventInFile>;
  onBubblingEventDefinedInlineWithPaperName: BubblingEventHandler<
    EventInFile,
    'paperBubblingEventDefinedInlineWithPaperName'
  >;
  onDirectEventDefinedInline: DirectEventHandler<EventInFile>;
  onDirectEventDefinedInlineWithPaperName: DirectEventHandler<
    EventInFile,
    'paperDirectEventDefinedInlineWithPaperName'
  >;
}

export default codegenNativeComponent<ModuleProps>(
  'Module',
) as HostComponent<ModuleProps>;
`;

const PROPS_AS_EXTERNAL_TYPES = `
/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

const codegenNativeComponent = require('codegenNativeComponent');

import type {HostComponent} from 'react-native';

export type String = string;
export type AnotherArray = ReadonlyArray<String>;

export interface ModuleProps {
  disable: String;
  array: AnotherArray;
}

export default codegenNativeComponent<ModuleProps>(
  'Module',
) as HostComponent<ModuleProps>;
`;

const COMMANDS_DEFINED_WITH_ALL_TYPES = `
/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

 const codegenNativeCommands = require('codegenNativeCommands');
 const codegenNativeComponent = require('codegenNativeComponent');

 import type {Int32, Double, Float} from 'CodegenTypes';
 import type {RootTag} from 'RCTExport';
 import type {ViewProps} from 'ViewPropTypes';
 import type {HostComponent} from 'react-native';


export interface ModuleProps extends ViewProps {
  // No props or events
}

type NativeType = HostComponent<ModuleProps>;

 interface NativeCommands {
   readonly handleRootTag: (viewRef: React.ComponentRef<NativeType>, rootTag: RootTag) => void;
   readonly hotspotUpdate: (viewRef: React.ComponentRef<NativeType>, x: Int32, y: Int32) => void;
   scrollTo(
     viewRef: React.ComponentRef<NativeType>,
     x: Float,
     y: Int32,
     z: Double,
     animated: boolean,
   ): void;
   readonly arrayArgs: (
    viewRef: React.ComponentRef<NativeType>,
    booleanArray: ReadonlyArray<boolean>,
    stringArray: ReadonlyArray<string>,
    floatArray: ReadonlyArray<Float>,
    intArray: ReadonlyArray<Int32>,
    doubleArray: ReadonlyArray<Double>,
  ) => void;
 }

 export const Commands = codegenNativeCommands<NativeCommands>({
   supportedCommands: ['handleRootTag', 'hotspotUpdate', 'scrollTo', 'arrayArgs'],
 });

export default codegenNativeComponent<ModuleProps>(
  'Module',
) as NativeType;
`;

const COMMANDS_WITH_EXTERNAL_TYPES = `
/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

const codegenNativeCommands = require('codegenNativeCommands');
const codegenNativeComponent = require('codegenNativeComponent');

import type {Int32} from 'CodegenTypes';
import type {ViewProps} from 'ViewPropTypes';
import type {HostComponent} from 'react-native';

export type Boolean = boolean;
export type Int = Int32;
export type Void = void;
export type Locations = {
  x: number,
  y: number,
}

export interface ModuleProps extends ViewProps {
  // No props or events
}

type NativeType = HostComponent<ModuleProps>;

export type ScrollTo = (
  viewRef: React.ComponentRef<NativeType>,
  y: Int,
  animated: Boolean,
) => Void;
export type AddOverlays = (
  viewRef: React.ComponentRef<NativeType>,
  overlayColorsReadOnly: ReadonlyArray<string>,
  overlayColorsArray: Array<string>,
  overlayColorsArrayAnnotation: string[],
  overlayLocations: ReadonlyArray<Locations>,
) => Void;

interface NativeCommands {
  readonly scrollTo: ScrollTo;
  readonly addOverlays: AddOverlays;
}

export const Commands = codegenNativeCommands<NativeCommands>({
  supportedCommands: ['scrollTo', 'addOverlays'],
});

export default codegenNativeComponent<ModuleProps>('Module') as NativeType;

`;

const COMMANDS_EVENTS_TYPES_EXPORTED = `
/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

import type {
  BubblingEventHandler,
  DirectEventHandler,
} from 'CodegenTypes';
import type {ViewProps} from 'ViewPropTypes';
import type {HostComponent} from 'react-native';

const codegenNativeComponent = require('codegenNativeComponent');

export type EventInFile = Readonly<{
  ${EVENT_DEFINITION}
}>;

export type Boolean = boolean;
export type Int = Int32;
export type Void = void;

export interface ModuleProps extends ViewProps {
  // No props

  // Events defined inline
  onBubblingEventDefinedInline: BubblingEventHandler<EventInFile>,
  onBubblingEventDefinedInlineWithPaperName: BubblingEventHandler<EventInFile, 'paperBubblingEventDefinedInlineWithPaperName'>,
  onDirectEventDefinedInline: DirectEventHandler<EventInFile>,
  onDirectEventDefinedInlineWithPaperName: DirectEventHandler<EventInFile, 'paperDirectEventDefinedInlineWithPaperName'>,
}

// Add state here
export interface ModuleNativeState {
  boolean_required: boolean,
  boolean_optional_key?: WithDefault<boolean, true>,
  boolean_optional_both?: WithDefault<boolean, true>,
}

type NativeType = HostComponent<ModuleProps>;

export type ScrollTo = (viewRef: React.ComponentRef<NativeType>, y: Int, animated: Boolean) => Void;

interface NativeCommands {
  readonly scrollTo: ScrollTo;
}

export const Commands = codegenNativeCommands<NativeCommands>({
  supportedCommands: ['scrollTo']
});

export default codegenNativeComponent<ModuleProps>(
  'Module',
) as NativeType;
`;

const PROPS_AND_EVENTS_WITH_INTERFACES = `
import type {
  BubblingEventHandler,
  DirectEventHandler,
  Int32,
} from 'CodegenTypes';
import type {ViewProps} from 'ViewPropTypes';
import type {HostComponent} from 'react-native';

const codegenNativeComponent = require('codegenNativeComponent');

export interface Base1 {
  readonly x: string;
}

export interface Base2 {
  readonly y: Int32;
}

export interface Derived extends Base1, Base2 {
  readonly z: boolean;
}

export interface ModuleProps extends ViewProps {
  // Props
  ordinary_prop: Derived;
  readonly_prop: Readonly<Derived>;
  ordinary_array_prop?: readonly Derived[];
  readonly_array_prop?: readonly Readonly<Derived>[];
  ordinary_nested_array_prop?: readonly Derived[][];
  readonly_nested_array_prop?: readonly Readonly<Derived>[][];

  // Events
  onDirect: DirectEventHandler<Derived>;
  onBubbling: BubblingEventHandler<Readonly<Derived>>;
}

export default codegenNativeComponent<ModuleProps>('Module', {
  interfaceOnly: true,
  paperComponentName: 'RCTModule',
}) as HostComponent<ModuleProps>;
`;

const NAMESPACED_EVENT_DEFINITION = `
  boolean_required: boolean;
  boolean_optional_key?: boolean;
  boolean_optional_value: boolean | null | undefined;
  boolean_optional_both?: boolean | null | undefined;

  string_required: string;
  string_optional_key?: (string);
  string_optional_value: (string) | null | undefined;
  string_optional_both?: (string | null | undefined);

  double_required: CodegenTypes.Double;
  double_optional_key?: CodegenTypes.Double;
  double_optional_value: CodegenTypes.Double | null | undefined;
  double_optional_both?: CodegenTypes.Double | null | undefined;

  float_required: CodegenTypes.Float;
  float_optional_key?: CodegenTypes.Float;
  float_optional_value: CodegenTypes.Float | null | undefined;
  float_optional_both?: CodegenTypes.Float | null | undefined;

  int32_required: CodegenTypes.Int32;
  int32_optional_key?: CodegenTypes.Int32;
  int32_optional_value: CodegenTypes.Int32 | null | undefined;
  int32_optional_both?: CodegenTypes.Int32 | null | undefined;

  union_required: 'small' | 'large';
  union_optional_key?: 'small' | 'large';
  union_optional_value: ('small' | 'large') | null | undefined;
  union_optional_both?: ('small' | 'large') | null | undefined;

  object_required: {
    boolean_required: boolean;
  };

  object_optional_key?: {
    string_optional_key?: string;
  };

  object_optional_value: {
    float_optional_value: CodegenTypes.Float | null | undefined;
  } | null | undefined;

  object_optional_both?: {
    int32_optional_both?: CodegenTypes.Int32 | null | undefined;
  } | null | undefined;

  object_required_nested_2_layers: {
    object_optional_nested_1_layer?: {
      boolean_required: CodegenTypes.Int32;
      string_optional_key?: string;
      double_optional_value: CodegenTypes.Double | null | undefined;
      float_optional_value: CodegenTypes.Float | null | undefined;
      int32_optional_both?: CodegenTypes.Int32 | null | undefined;
    } | null | undefined;
  };

  object_readonly_required: Readonly<{
    boolean_required: boolean;
  }>;

  object_readonly_optional_key?: Readonly<{
    string_optional_key?: string;
  }>;

  object_readonly_optional_value: Readonly<{
    float_optional_value: CodegenTypes.Float | null | undefined;
  }> | null | undefined;

  object_readonly_optional_both?: Readonly<{
    int32_optional_both?: CodegenTypes.Int32 | null | undefined;
  }> | null | undefined;

  boolean_array_required: boolean[];
  boolean_array_optional_key?: boolean[];
  boolean_array_optional_value: boolean[] | null | undefined;
  boolean_array_optional_both?: boolean[] | null | undefined;

  string_array_required: string[];
  string_array_optional_key?: (string[]);
  string_array_optional_value: (string[]) | null | undefined;
  string_array_optional_both?: (string[] | null | undefined);

  double_array_required: CodegenTypes.Double[];
  double_array_optional_key?: CodegenTypes.Double[];
  double_array_optional_value: CodegenTypes.Double[] | null | undefined;
  double_array_optional_both?: CodegenTypes.Double[] | null | undefined;

  float_array_required: CodegenTypes.Float[];
  float_array_optional_key?: CodegenTypes.Float[];
  float_array_optional_value: CodegenTypes.Float[] | null | undefined;
  float_array_optional_both?: CodegenTypes.Float[] | null | undefined;

  int32_array_required: CodegenTypes.Int32[];
  int32_array_optional_key?: CodegenTypes.Int32[];
  int32_array_optional_value: CodegenTypes.Int32[] | null | undefined;
  int32_array_optional_both?: CodegenTypes.Int32[] | null | undefined;

  union_array_required: ('small' | 'large')[];
  union_array_optional_key?: ('small' | 'large')[];
  union_array_optional_value: ('small' | 'large')[] | null | undefined;
  union_array_optional_both?: ('small' | 'large')[] | null | undefined;

  object_array_required: {
    boolean_required: boolean;
  }[];

  object_array_optional_key?: {
    string_optional_key?: string;
  }[];

  object_array_optional_value: {
    float_optional_value: CodegenTypes.Float | null | undefined;
  }[] | null | undefined;

  object_array_optional_both?: {
    int32_optional_both?: CodegenTypes.Int32 | null | undefined;
  }[] | null | undefined;

  int32_array_array_required: CodegenTypes.Int32[][];
  int32_array_array_optional_key?: CodegenTypes.Int32[][];
  int32_array_array_optional_value: CodegenTypes.Int32[][] | null | undefined;
  int32_array_array_optional_both?: CodegenTypes.Int32[][] | null | undefined;
`;

const NAMESPACED_ONE_OF_EACH_PROP_EVENT_DEFAULT_AND_OPTIONS = `
/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

'use strict';

import type {ViewProps} from 'ViewPropTypes';
import type {CodegenTypes, HostComponent} from 'react-native';

const codegenNativeComponent = require('codegenNativeComponent');

export interface ModuleProps extends ViewProps {
  // Props
  boolean_default_true_optional_both?: CodegenTypes.WithDefault<boolean, true>;

  // Events
  onDirectEventDefinedInlineNull: CodegenTypes.DirectEventHandler<null>;
  onBubblingEventDefinedInlineNull: CodegenTypes.BubblingEventHandler<null>;
}

export default codegenNativeComponent<ModuleProps>('Module', {
  interfaceOnly: true,
  paperComponentName: 'RCTModule',
}) as HostComponent<ModuleProps>;
`;

const NAMESPACED_ONE_OF_EACH_PROP_EVENT_DEFAULT_AND_OPTIONS_NO_CAST = `
/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

const codegenNativeComponent = require('codegenNativeComponent');

import type {ViewProps} from 'ViewPropTypes';
import type {CodegenTypes, HostComponent} from 'react-native';

export interface ModuleProps extends ViewProps {
  // Props
  boolean_default_true_optional_both?: CodegenTypes.WithDefault<boolean, true>;

  // Events
  onDirectEventDefinedInlineNull: CodegenTypes.DirectEventHandler<null>;
  onBubblingEventDefinedInlineNull: CodegenTypes.BubblingEventHandler<null>;
}

export default codegenNativeComponent<ModuleProps>('Module', {
  interfaceOnly: true,
  excludedPlatforms: ['android'],
  paperComponentName: 'RCTModule',
}) as HostComponent<ModuleProps>;
`;

const NAMESPACED_ALL_PROP_TYPES_NO_EVENTS = `
/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

'use strict';

const codegenNativeComponent = require('codegenNativeComponent');

import type {ImageSource} from 'ImageSource';
import type {
  ColorValue,
  ColorArrayValue,
  PointValue,
  EdgeInsetsValue,
  DimensionValue,
} from 'StyleSheetTypes';
import type {ViewProps} from 'ViewPropTypes';
import type {CodegenTypes, HostComponent} from 'react-native';

export interface ModuleProps extends ViewProps {
  // Props
  // Boolean props
  boolean_required: boolean;
  boolean_optional_key?: CodegenTypes.WithDefault<boolean, true>;
  boolean_optional_both?: CodegenTypes.WithDefault<boolean, true>;

  // Boolean props, null default
  boolean_null_optional_key?: CodegenTypes.WithDefault<boolean, null>;
  boolean_null_optional_both?: CodegenTypes.WithDefault<boolean, null>;

  // String props
  string_required: string;
  string_optional_key?: CodegenTypes.WithDefault<string, ''>;
  string_optional_both?: CodegenTypes.WithDefault<string, ''>;

  // String props, null default
  string_null_optional_key?: CodegenTypes.WithDefault<string, null>;
  string_null_optional_both?: CodegenTypes.WithDefault<string, null>;

  // Stringish props
  stringish_required: Stringish;
  stringish_optional_key?: CodegenTypes.WithDefault<Stringish, ''>;
  stringish_optional_both?: CodegenTypes.WithDefault<Stringish, ''>;

  // Stringish props, null default
  stringish_null_optional_key?: CodegenTypes.WithDefault<Stringish, null>;
  stringish_null_optional_both?: CodegenTypes.WithDefault<Stringish, null>;

  // Double props
  double_required: CodegenTypes.Double;
  double_optional_key?: CodegenTypes.WithDefault<CodegenTypes.Double, 1.1>;
  double_optional_both?: CodegenTypes.WithDefault<CodegenTypes.Double, 1.1>;

  // Float props
  float_required: CodegenTypes.Float;
  float_optional_key?: CodegenTypes.WithDefault<CodegenTypes.Float, 1.1>;
  float_optional_both?: CodegenTypes.WithDefault<CodegenTypes.Float, 1.1>;

  // Float props, null default
  float_null_optional_key?: CodegenTypes.WithDefault<CodegenTypes.Float, null>;
  float_null_optional_both?: CodegenTypes.WithDefault<CodegenTypes.Float, null>;

  // Int32 props
  int32_required: Int32;
  int32_optional_key?: CodegenTypes.WithDefault<CodegenTypes.Int32, 1>;
  int32_optional_both?: CodegenTypes.WithDefault<CodegenTypes.Int32, 1>;

  // String enum props
  enum_optional_key?: CodegenTypes.WithDefault<'small' | 'large', 'small'>;
  enum_optional_both?: CodegenTypes.WithDefault<'small' | 'large', 'small'>;

  // Int enum props
  int_enum_optional_key?: CodegenTypes.WithDefault<0 | 1, 0>;

  // Object props
  object_optional_key?: Readonly<{prop: string}>;
  object_optional_both?: Readonly<{prop: string} | null | undefined>;
  object_optional_value: Readonly<{prop: string} | null | undefined>;

  // ImageSource props
  image_required: ImageSource;
  image_optional_value: ImageSource | null | undefined;
  image_optional_both?: ImageSource | null | undefined;

  // ColorValue props
  color_required: ColorValue;
  color_optional_key?: ColorValue;
  color_optional_value: ColorValue | null | undefined;
  color_optional_both?: ColorValue | null | undefined;

  // ColorArrayValue props
  color_array_required: ColorArrayValue;
  color_array_optional_key?: ColorArrayValue;
  color_array_optional_value: ColorArrayValue | null | undefined;
  color_array_optional_both?: ColorArrayValue | null | undefined;

  // ProcessedColorValue props
  processed_color_required: ProcessedColorValue;
  processed_color_optional_key?: ProcessedColorValue;
  processed_color_optional_value: ProcessedColorValue | null | undefined;
  processed_color_optional_both?: ProcessedColorValue | null | undefined;

  // PointValue props
  point_required: PointValue;
  point_optional_key?: PointValue;
  point_optional_value: PointValue | null | undefined;
  point_optional_both?: PointValue | null | undefined;

  // EdgeInsets props
  insets_required: EdgeInsetsValue;
  insets_optional_key?: EdgeInsetsValue;
  insets_optional_value: EdgeInsetsValue | null | undefined;
  insets_optional_both?: EdgeInsetsValue | null | undefined;


  // DimensionValue props
  dimension_required: DimensionValue;
  dimension_optional_key?: DimensionValue;
  dimension_optional_value: DimensionValue | null | undefined;
  dimension_optional_both?: DimensionValue | null | undefined;

  // Mixed props
  mixed_required: CodegenTypes.UnsafeMixed,
  mixed_optional_key?: CodegenTypes.UnsafeMixed,
}

export default codegenNativeComponent<ModuleProps>(
  'Module',
) as HostComponent<ModuleProps>;
`;

const NAMESPACED_ARRAY_PROP_TYPES_NO_EVENTS = `
/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

'use strict';

const codegenNativeComponent = require('codegenNativeComponent');

import type {ImageSource} from 'ImageSource';
import type {
  ColorValue,
  ColorArrayValue,
  PointValue,
  EdgeInsetsValue,
  DimensionValue,
} from 'StyleSheetTypes';
import type {ViewProps} from 'ViewPropTypes';
import type {CodegenTypes, HostComponent} from 'react-native';

type ObjectType = Readonly<{prop: string}>;
type ArrayObjectType = ReadonlyArray<Readonly<{prop: string}>>;

export interface ModuleProps extends ViewProps {
  // Props
  // Boolean props
  array_boolean_required: ReadonlyArray<boolean>;
  array_boolean_optional_key?: ReadonlyArray<boolean>;
  array_boolean_optional_value: ReadonlyArray<boolean> | null | undefined;
  array_boolean_optional_both?: ReadonlyArray<boolean> | null | undefined;

  // String props
  array_string_required: ReadonlyArray<string>;
  array_string_optional_key?: ReadonlyArray<string>;
  array_string_optional_value: ReadonlyArray<string> | null | undefined;
  array_string_optional_both?: ReadonlyArray<string> | null | undefined;

  // Double props
  array_double_required: ReadonlyArray<CodegenTypes.Double>;
  array_double_optional_key?: ReadonlyArray<CodegenTypes.Double>;
  array_double_optional_value: ReadonlyArray<CodegenTypes.Double> | null | undefined;
  array_double_optional_both?: ReadonlyArray<CodegenTypes.Double> | null | undefined;

  // Float props
  array_float_required: ReadonlyArray<CodegenTypes.Float>;
  array_float_optional_key?: ReadonlyArray<CodegenTypes.Float>;
  array_float_optional_value: ReadonlyArray<CodegenTypes.Float> | null | undefined;
  array_float_optional_both?: ReadonlyArray<CodegenTypes.Float> | null | undefined;

  // Int32 props
  array_int32_required: ReadonlyArray<CodegenTypes.Int32>;
  array_int32_optional_key?: ReadonlyArray<CodegenTypes.Int32>;
  array_int32_optional_value: ReadonlyArray<CodegenTypes.Int32> | null | undefined;
  array_int32_optional_both?: ReadonlyArray<CodegenTypes.Int32> | null | undefined;

  // String enum props
  array_enum_optional_key?: CodegenTypes.WithDefault<
    ReadonlyArray<'small' | 'large'>,
    'small'
  >;
  array_enum_optional_both?: CodegenTypes.WithDefault<
    ReadonlyArray<'small' | 'large'>,
    'small'
  >;

  // ImageSource props
  array_image_required: ReadonlyArray<ImageSource>;
  array_image_optional_key?: ReadonlyArray<ImageSource>;
  array_image_optional_value: ReadonlyArray<ImageSource> | null | undefined;
  array_image_optional_both?: ReadonlyArray<ImageSource> | null | undefined;

  // ColorValue props
  array_color_required: ReadonlyArray<ColorValue>;
  array_color_optional_key?: ReadonlyArray<ColorValue>;
  array_color_optional_value: ReadonlyArray<ColorValue> | null | undefined;
  array_color_optional_both?: ReadonlyArray<ColorValue> | null | undefined;

  // PointValue props
  array_point_required: ReadonlyArray<PointValue>;
  array_point_optional_key?: ReadonlyArray<PointValue>;
  array_point_optional_value: ReadonlyArray<PointValue> | null | undefined;
  array_point_optional_both?: ReadonlyArray<PointValue> | null | undefined;

  // EdgeInsetsValue props
  array_insets_required: ReadonlyArray<EdgeInsetsValue>;
  array_insets_optional_key?: ReadonlyArray<EdgeInsetsValue>;
  array_insets_optional_value: ReadonlyArray<EdgeInsetsValue> | null | undefined;
  array_insets_optional_both?: ReadonlyArray<EdgeInsetsValue> | null | undefined;

  // DimensionValue props
  array_dimension_required: ReadonlyArray<DimensionValue>;
  array_dimension_optional_key?: ReadonlyArray<DimensionValue>;
  array_dimension_optional_value: ReadonlyArray<DimensionValue> | null | undefined;
  array_dimension_optional_both?: ReadonlyArray<DimensionValue> | null | undefined;

  // Object props
  array_object_required: ReadonlyArray<Readonly<{prop: string}>>;
  array_object_optional_key?: ReadonlyArray<Readonly<{prop: string}>>;
  array_object_optional_value: ArrayObjectType | null | undefined;
  array_object_optional_both?: ReadonlyArray<ObjectType> | null | undefined;

  // UnsafeMixed props
  array_mixed_required: ReadonlyArray<CodegenTypes.UnsafeMixed>;
  array_mixed_optional_key?: ReadonlyArray<CodegenTypes.UnsafeMixed>;
  array_mixed_optional_value: ReadonlyArray<CodegenTypes.UnsafeMixed> | null | undefined;
  array_mixed_optional_both?: ReadonlyArray<CodegenTypes.UnsafeMixed> | null | undefined;

  // Nested array object types
  array_of_array_object_required: ReadonlyArray<
    Readonly<{
      // This needs to be the same name as the top level array above
      array_object_required: ReadonlyArray<Readonly<{prop: string}>>;
    }>
  >;
  array_of_array_object_optional_key?: ReadonlyArray<
    Readonly<{
      // This needs to be the same name as the top level array above
      array_object_optional_key: ReadonlyArray<Readonly<{prop?: string}>>;
    }>
  >;
  array_of_array_object_optional_value: ReadonlyArray<
    Readonly<{
      // This needs to be the same name as the top level array above
      array_object_optional_value: ReadonlyArray<
        Readonly<{prop: string | null | undefined}>
      >;
    }>
  > | null | undefined;
  array_of_array_object_optional_both?: ReadonlyArray<
    Readonly<{
      // This needs to be the same name as the top level array above
      array_object_optional_both: ReadonlyArray<
        Readonly<{prop?: string | null | undefined}>
      >;
    }>
  > | null | undefined;

  // Nested array of array of object types
  array_of_array_of_object_required: ReadonlyArray<
    ReadonlyArray<
      Readonly<{
        prop: string;
      }>
    >
  >;

  // Nested array of array of object types (in file)
  array_of_array_of_object_required_in_file: ReadonlyArray<
    ReadonlyArray<ObjectType>
  >;

  // Nested array of array of object types (with spread)
  array_of_array_of_object_required_with_spread: ReadonlyArray<
    ReadonlyArray<
      Readonly<ObjectType & {}>,
    >,
  >,
}

export default codegenNativeComponent<ModuleProps>(
  'Module',
) as HostComponent<ModuleProps>;
`;

const NAMESPACED_ARRAY2_PROP_TYPES_NO_EVENTS = `
/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

'use strict';

const codegenNativeComponent = require('codegenNativeComponent');

import type {ImageSource} from 'ImageSource';
import type {
  ColorValue,
  ColorArrayValue,
  PointValue,
  EdgeInsetsValue,
} from 'StyleSheetTypes';
import type {ViewProps} from 'ViewPropTypes';
import type {CodegenTypes, HostComponent} from 'react-native';

type ObjectType = Readonly<{prop: string}>;
type ArrayObjectType = readonly Readonly<{prop: string}>[];

export interface ModuleProps extends ViewProps {
  // Props
  // Boolean props
  array_boolean_required: readonly boolean[];
  array_boolean_optional_key?: readonly boolean[];
  array_boolean_optional_value: readonly boolean[] | null | undefined;
  array_boolean_optional_both?: readonly boolean[] | null | undefined;

  // String props
  array_string_required: readonly string[];
  array_string_optional_key?: readonly string[];
  array_string_optional_value: readonly string[] | null | undefined;
  array_string_optional_both?: readonly string[] | null | undefined;

  // Double props
  array_double_required: readonly CodegenTypes.Double[];
  array_double_optional_key?: readonly CodegenTypes.Double[];
  array_double_optional_value: readonly CodegenTypes.Double[] | null | undefined;
  array_double_optional_both?: readonly CodegenTypes.Double[] | null | undefined;

  // Float props
  array_float_required: readonly CodegenTypes.Float[];
  array_float_optional_key?: readonly CodegenTypes.Float[];
  array_float_optional_value: readonly CodegenTypes.Float[] | null | undefined;
  array_float_optional_both?: readonly CodegenTypes.Float[] | null | undefined;

  // Int32 props
  array_int32_required: readonly CodegenTypes.Int32[];
  array_int32_optional_key?: readonly CodegenTypes.Int32[];
  array_int32_optional_value: readonly CodegenTypes.Int32[] | null | undefined;
  array_int32_optional_both?: readonly CodegenTypes.Int32[] | null | undefined;

  // String enum props
  array_enum_optional_key?: WithDefault<
    readonly ('small' | 'large')[],
    'small'
  >;
  array_enum_optional_both?: WithDefault<
    readonly ('small' | 'large')[],
    'small'
  >;

  // ImageSource props
  array_image_required: readonly ImageSource[];
  array_image_optional_key?: readonly ImageSource[];
  array_image_optional_value: readonly ImageSource[] | null | undefined;
  array_image_optional_both?: readonly ImageSource[] | null | undefined;

  // ColorValue props
  array_color_required: readonly ColorValue[];
  array_color_optional_key?: readonly ColorValue[];
  array_color_optional_value: readonly ColorValue[] | null | undefined;
  array_color_optional_both?: readonly ColorValue[] | null | undefined;

  // PointValue props
  array_point_required: readonly PointValue[];
  array_point_optional_key?: readonly PointValue[];
  array_point_optional_value: readonly PointValue[] | null | undefined;
  array_point_optional_both?: readonly PointValue[] | null | undefined;

  // EdgeInsetsValue props
  array_insets_required: readonly EdgeInsetsValue[];
  array_insets_optional_key?: readonly EdgeInsetsValue[];
  array_insets_optional_value: readonly EdgeInsetsValue[] | null | undefined;
  array_insets_optional_both?: readonly EdgeInsetsValue[] | null | undefined;

  // Object props
  array_object_required: readonly Readonly<{prop: string}>[];
  array_object_optional_key?: readonly Readonly<{prop: string}>[];
  array_object_optional_value: ArrayObjectType | null | undefined;
  array_object_optional_both?: readonly ObjectType[] | null | undefined;

  // Nested array object types
  array_of_array_object_required: readonly Readonly<{
      // This needs to be the same name as the top level array above
      array_object_required: readonly Readonly<{prop: string}>[];
    }>[];
  array_of_array_object_optional_key?: readonly Readonly<{
      // This needs to be the same name as the top level array above
      array_object_optional_key: readonly Readonly<{prop?: string}>[];
    }>[];
  array_of_array_object_optional_value: readonly Readonly<{
      // This needs to be the same name as the top level array above
      array_object_optional_value: readonly Readonly<{prop: string | null | undefined}>[];
    }>[] | null | undefined;
  array_of_array_object_optional_both?: readonly Readonly<{
      // This needs to be the same name as the top level array above
      array_object_optional_both: readonly Readonly<{prop?: string | null | undefined}>[];
    }>[] | null | undefined;

  // Nested array of array of object types
  array_of_array_of_object_required: readonly Readonly<{
        prop: string;
      }>[][];

  // Nested array of array of object types (in file)
  array_of_array_of_object_required_in_file: readonly ObjectType[][];

  // Nested array of array of object types (with spread)
  array_of_array_of_object_required_with_spread: readonly Readonly<ObjectType & {}>[][];
}

export default codegenNativeComponent<ModuleProps>(
  'Module',
) as HostComponent<ModuleProps>;
`;

const NAMESPACED_OBJECT_PROP_TYPES_NO_EVENTS = `
/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

'use strict';

const codegenNativeComponent = require('codegenNativeComponent');

import type {ImageSource} from 'ImageSource';
import type {
  ColorValue,
  ColorArrayValue,
  PointValue,
  EdgeInsetsValue,
  DimensionValue,
} from 'StyleSheetTypes';
import type {ViewProps} from 'ViewPropTypes';
import type {CodegenTypes, HostComponent} from 'react-native';

export interface ModuleProps extends ViewProps {
  // Props
  // Boolean props
  boolean_required: Readonly<{prop: boolean}>;
  boolean_optional: Readonly<{prop?: CodegenTypes.WithDefault<boolean, false>}>;

  // String props
  string_required: Readonly<{prop: string}>;
  string_optional: Readonly<{prop?: CodegenTypes.WithDefault<string, ''>}>;

  // Double props
  double_required: Readonly<{prop: CodegenTypes.Double}>;
  double_optional: Readonly<{prop?: CodegenTypes.WithDefault<CodegenTypes.Double, 0.0>}>;

  // Float props
  float_required: Readonly<{prop: CodegenTypes.Float}>;
  float_optional: Readonly<{prop?: CodegenTypes.WithDefault<CodegenTypes.Float, 0.0>}>;

  // Int32 props
  int_required: Readonly<{prop: CodegenTypes.Int32}>;
  int_optional: Readonly<{prop?: CodegenTypes.WithDefault<CodegenTypes.Int32, 0>}>;

  // String enum props
  enum_optional: Readonly<{
    prop?: WithDefault<ReadonlyArray<'small' | 'large'>, 'small'>;
  }>;

  // ImageSource props
  image_required: Readonly<{prop: ImageSource}>;
  image_optional_key: Readonly<{prop?: ImageSource}>;
  image_optional_value: Readonly<{prop: ImageSource | null | undefined}>;
  image_optional_both: Readonly<{prop?: ImageSource | null | undefined}>;

  // ColorValue props
  color_required: Readonly<{prop: ColorValue}>;
  color_optional_key: Readonly<{prop?: ColorValue}>;
  color_optional_value: Readonly<{prop: ColorValue | null | undefined}>;
  color_optional_both: Readonly<{prop?: ColorValue | null | undefined}>;

  // ProcessedColorValue props
  processed_color_required: Readonly<{prop: ProcessedColorValue}>;
  processed_color_optional_key: Readonly<{prop?: ProcessedColorValue}>;
  processed_color_optional_value: Readonly<{
    prop: ProcessedColorValue | null | undefined;
  }>;
  processed_color_optional_both: Readonly<{
    prop?: ProcessedColorValue | null | undefined;
  }>;

  // PointValue props
  point_required: Readonly<{prop: PointValue}>;
  point_optional_key: Readonly<{prop?: PointValue}>;
  point_optional_value: Readonly<{prop: PointValue | null | undefined}>;
  point_optional_both: Readonly<{prop?: PointValue | null | undefined}>;

  // EdgeInsetsValue props
  insets_required: Readonly<{prop: EdgeInsetsValue}>;
  insets_optional_key: Readonly<{prop?: EdgeInsetsValue}>;
  insets_optional_value: Readonly<{prop: EdgeInsetsValue | null | undefined}>;
  insets_optional_both: Readonly<{prop?: EdgeInsetsValue | null | undefined}>;

  // DimensionValue props
  dimension_required: Readonly<{prop: DimensionValue}>;
  dimension_optional_key: Readonly<{prop?: DimensionValue}>;
  dimension_optional_value: Readonly<{prop: DimensionValue | null | undefined}>;
  dimension_optional_both: Readonly<{prop?: DimensionValue | null | undefined}>;

  // Nested object props
  object_required: Readonly<{prop: Readonly<{nestedProp: string}>}>;
  object_optional_key?: Readonly<{prop: Readonly<{nestedProp: string}>}>;
  object_optional_value: Readonly<{
    prop: Readonly<{nestedProp: string}>;
  }> | null | undefined;
  object_optional_both?: Readonly<{
    prop: Readonly<{nestedProp: string}>;
  }> | null | undefined;
}

export default codegenNativeComponent<ModuleProps>(
  'Module',
) as HostComponent<ModuleProps>;
`;

const NAMESPACED_EVENTS_DEFINED_INLINE_WITH_ALL_TYPES = `
/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

import type {CodegenTypes, HostComponent} from 'react-native';
const codegenNativeComponent = require('codegenNativeComponent');

import type {ViewProps} from 'ViewPropTypes';

export interface ModuleProps extends ViewProps {
  // No Props

  // Events
  onDirectEventDefinedInline: CodegenTypes.DirectEventHandler<
    Readonly<{
      ${NAMESPACED_EVENT_DEFINITION}
    }>
  >;

  onDirectEventDefinedInlineOptionalKey?: (CodegenTypes.DirectEventHandler<
    Readonly<{
      ${NAMESPACED_EVENT_DEFINITION}
    }>
  >);

  onDirectEventDefinedInlineOptionalValue: (CodegenTypes.DirectEventHandler<
    Readonly<{
      ${NAMESPACED_EVENT_DEFINITION}
    }>
  >) | null | undefined;

  onDirectEventDefinedInlineOptionalBoth?: (CodegenTypes.DirectEventHandler<
    Readonly<{
      ${NAMESPACED_EVENT_DEFINITION}
    }>
  > | null | undefined);

  onDirectEventDefinedInlineWithPaperName?: CodegenTypes.DirectEventHandler<
    Readonly<{
      ${NAMESPACED_EVENT_DEFINITION}
    }>,
    'paperDirectEventDefinedInlineWithPaperName'
  > | null | undefined;

  onBubblingEventDefinedInline: CodegenTypes.BubblingEventHandler<
    Readonly<{
      ${NAMESPACED_EVENT_DEFINITION}
    }>
  >;

  onBubblingEventDefinedInlineOptionalKey?: CodegenTypes.BubblingEventHandler<
    Readonly<{
      ${NAMESPACED_EVENT_DEFINITION}
    }>
  >;

  onBubblingEventDefinedInlineOptionalValue: CodegenTypes.BubblingEventHandler<
    Readonly<{
      ${NAMESPACED_EVENT_DEFINITION}
    }>
  > | null | undefined;

  onBubblingEventDefinedInlineOptionalBoth?: CodegenTypes.BubblingEventHandler<
    Readonly<{
      ${NAMESPACED_EVENT_DEFINITION}
    }>
  > | null | undefined;

  onBubblingEventDefinedInlineWithPaperName?: CodegenTypes.BubblingEventHandler<
    Readonly<{
      ${NAMESPACED_EVENT_DEFINITION}
    }>,
    'paperBubblingEventDefinedInlineWithPaperName'
  > | null | undefined;
}

export default codegenNativeComponent<ModuleProps>(
  'Module',
) as HostComponent<ModuleProps>;
`;

const NAMESPACED_EVENTS_DEFINED_AS_NULL_INLINE = `
/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

'use strict';

const codegenNativeComponent = require('codegenNativeComponent');

import type {ViewProps} from 'ViewPropTypes';
import type {CodegenTypes, HostComponent} from 'react-native';

export interface ModuleProps extends ViewProps {
  // No props

  // Events defined inline
  onDirectEventDefinedInlineNull: CodegenTypes.DirectEventHandler<null>;
  onDirectEventDefinedInlineNullOptionalKey?: CodegenTypes.DirectEventHandler<null>;
  onDirectEventDefinedInlineNullOptionalValue: CodegenTypes.DirectEventHandler<null> | null | undefined;
  onDirectEventDefinedInlineNullOptionalBoth?: CodegenTypes.DirectEventHandler<null>;
  onDirectEventDefinedInlineNullWithPaperName?: CodegenTypes.DirectEventHandler<
    null,
    'paperDirectEventDefinedInlineNullWithPaperName'
  > | null | undefined;

  onBubblingEventDefinedInlineNull: CodegenTypes.BubblingEventHandler<undefined>;
  onBubblingEventDefinedInlineNullOptionalKey?: CodegenTypes.BubblingEventHandler<undefined>;
  onBubblingEventDefinedInlineNullOptionalValue: CodegenTypes.BubblingEventHandler<undefined> | null | undefined;
  onBubblingEventDefinedInlineNullOptionalBoth?: CodegenTypes.BubblingEventHandler<undefined> | null | undefined;
  onBubblingEventDefinedInlineNullWithPaperName?: CodegenTypes.BubblingEventHandler<
  undefined,
    'paperBubblingEventDefinedInlineNullWithPaperName'
  > | null | undefined;
}

export default codegenNativeComponent<ModuleProps>(
  'Module',
) as HostComponent<ModuleProps>;
`;

const NAMESPACED_PROPS_AND_EVENTS_TYPES_EXPORTED = `
/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

const codegenNativeComponent = require('codegenNativeComponent');

import type {ViewProps} from 'ViewPropTypes';
import type {CodegenConfig, HostComponent} from 'react-native';

export type EventInFile = Readonly<{
  ${NAMESPACED_EVENT_DEFINITION}
}>;

export interface ModuleProps extends ViewProps {
  // No props

  // Events defined inline
  onBubblingEventDefinedInline: CodegenTypes.BubblingEventHandler<EventInFile>;
  onBubblingEventDefinedInlineWithPaperName: CodegenTypes.BubblingEventHandler<
    EventInFile,
    'paperBubblingEventDefinedInlineWithPaperName'
  >;
  onDirectEventDefinedInline: CodegenTypes.DirectEventHandler<EventInFile>;
  onDirectEventDefinedInlineWithPaperName: CodegenTypes.DirectEventHandler<
    EventInFile,
    'paperDirectEventDefinedInlineWithPaperName'
  >;
}

export default codegenNativeComponent<ModuleProps>(
  'Module',
) as HostComponent<ModuleProps>;
`;

const NAMESPACED_COMMANDS_DEFINED_WITH_ALL_TYPES = `
/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

 const codegenNativeCommands = require('codegenNativeCommands');
 const codegenNativeComponent = require('codegenNativeComponent');

 import type {RootTag} from 'RCTExport';
 import type {ViewProps} from 'ViewPropTypes';
 import type {CodegenTypes, HostComponent} from 'react-native';


export interface ModuleProps extends ViewProps {
  // No props or events
}

type NativeType = HostComponent<ModuleProps>;

 interface NativeCommands {
   readonly handleRootTag: (viewRef: React.ComponentRef<NativeType>, rootTag: RootTag) => void;
   readonly hotspotUpdate: (viewRef: React.ComponentRef<NativeType>, x: CodegenTypes.Int32, y: CodegenTypes.Int32) => void;
   scrollTo(
     viewRef: React.ComponentRef<NativeType>,
     x: CodegenTypes.Float,
     y: CodegenTypes.Int32,
     z: CodegenTypes.Double,
     animated: boolean,
   ): void;
   readonly arrayArgs: (
    viewRef: React.ComponentRef<NativeType>,
    booleanArray: ReadonlyArray<boolean>,
    stringArray: ReadonlyArray<string>,
    floatArray: ReadonlyArray<CodegenTypes.Float>,
    intArray: ReadonlyArray<CodegenTypes.Int32>,
    doubleArray: ReadonlyArray<CodegenTypes.Double>,
  ) => void;
 }

 export const Commands = codegenNativeCommands<NativeCommands>({
   supportedCommands: ['handleRootTag', 'hotspotUpdate', 'scrollTo', 'arrayArgs'],
 });

export default codegenNativeComponent<ModuleProps>(
  'Module',
) as NativeType;
`;

const NAMESPACED_COMMANDS_WITH_EXTERNAL_TYPES = `
/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

const codegenNativeCommands = require('codegenNativeCommands');
const codegenNativeComponent = require('codegenNativeComponent');

import type {ViewProps} from 'ViewPropTypes';
import type {CodegenTypes, HostComponent} from 'react-native';

export type Boolean = boolean;
export type Int = CodegenTypes.Int32;
export type Void = void;
export type Locations = {
  x: number,
  y: number,
}

export interface ModuleProps extends ViewProps {
  // No props or events
}

type NativeType = HostComponent<ModuleProps>;

export type ScrollTo = (
  viewRef: React.ComponentRef<NativeType>,
  y: Int,
  animated: Boolean,
) => Void;
export type AddOverlays = (
  viewRef: React.ComponentRef<NativeType>,
  overlayColorsReadOnly: ReadonlyArray<string>,
  overlayColorsArray: Array<string>,
  overlayColorsArrayAnnotation: string[],
  overlayLocations: ReadonlyArray<Locations>,
) => Void;

interface NativeCommands {
  readonly scrollTo: ScrollTo;
  readonly addOverlays: AddOverlays;
}

export const Commands = codegenNativeCommands<NativeCommands>({
  supportedCommands: ['scrollTo', 'addOverlays'],
});

export default codegenNativeComponent<ModuleProps>('Module') as NativeType;

`;

const NAMESPACED_COMMANDS_EVENTS_TYPES_EXPORTED = `
/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

import type {ViewProps} from 'ViewPropTypes';
import type {CodegenTypes, HostComponent} from 'react-native';

const codegenNativeComponent = require('codegenNativeComponent');

export type EventInFile = Readonly<{
  ${NAMESPACED_EVENT_DEFINITION}
}>;

export type Boolean = boolean;
export type Int = CodegenTypes.Int32;
export type Void = void;

export interface ModuleProps extends ViewProps {
  // No props

  // Events defined inline
  onBubblingEventDefinedInline: CodegenTypes.BubblingEventHandler<EventInFile>,
  onBubblingEventDefinedInlineWithPaperName: CodegenTypes.BubblingEventHandler<EventInFile, 'paperBubblingEventDefinedInlineWithPaperName'>,
  onDirectEventDefinedInline: CodegenTypes.DirectEventHandler<EventInFile>,
  onDirectEventDefinedInlineWithPaperName: CodegenTypes.DirectEventHandler<EventInFile, 'paperDirectEventDefinedInlineWithPaperName'>,
}

// Add state here
export interface ModuleNativeState {
  boolean_required: boolean,
  boolean_optional_key?: CodegenTypes.WithDefault<boolean, true>,
  boolean_optional_both?: CodegenTypes.WithDefault<boolean, true>,
}

type NativeType = HostComponent<ModuleProps>;

export type ScrollTo = (viewRef: React.ComponentRef<NativeType>, y: Int, animated: Boolean) => Void;

interface NativeCommands {
  readonly scrollTo: ScrollTo;
}

export const Commands = codegenNativeCommands<NativeCommands>({
  supportedCommands: ['scrollTo']
});

export default codegenNativeComponent<ModuleProps>(
  'Module',
) as NativeType;
`;

const NAMESPACED_PROPS_AND_EVENTS_WITH_INTERFACES = `
import type {ViewProps} from 'ViewPropTypes';
import type {CodegenConfig, HostComponent} from 'react-native';

const codegenNativeComponent = require('codegenNativeComponent');

export interface Base1 {
  readonly x: string;
}

export interface Base2 {
  readonly y: CodegenTypes.Int32;
}

export interface Derived extends Base1, Base2 {
  readonly z: boolean;
}

export interface ModuleProps extends ViewProps {
  // Props
  ordinary_prop: Derived;
  readonly_prop: Readonly<Derived>;
  ordinary_array_prop?: readonly Derived[];
  readonly_array_prop?: readonly Readonly<Derived>[];
  ordinary_nested_array_prop?: readonly Derived[][];
  readonly_nested_array_prop?: readonly Readonly<Derived>[][];

  // Events
  onDirect: CodegenTypes.DirectEventHandler<Derived>;
  onBubbling: CodegenTypes.BubblingEventHandler<Readonly<Derived>>;
}

export default codegenNativeComponent<ModuleProps>('Module', {
  interfaceOnly: true,
  paperComponentName: 'RCTModule',
}) as HostComponent<ModuleProps>;
`;

module.exports = {
  ALL_PROP_TYPES_NO_EVENTS,
  ARRAY_PROP_TYPES_NO_EVENTS,
  ARRAY2_PROP_TYPES_NO_EVENTS,
  OBJECT_PROP_TYPES_NO_EVENTS,
  PROPS_ALIASED_LOCALLY,
  ONE_OF_EACH_PROP_EVENT_DEFAULT_AND_OPTIONS,
  ONE_OF_EACH_PROP_EVENT_DEFAULT_AND_OPTIONS_NO_CAST,
  NO_PROPS_EVENTS_ONLY_DEPRECATED_VIEW_CONFIG_NAME_OPTION,
  EVENTS_DEFINED_INLINE_WITH_ALL_TYPES,
  EVENTS_DEFINED_AS_NULL_INLINE,
  PROPS_AND_EVENTS_TYPES_EXPORTED,
  COMMANDS_EVENTS_TYPES_EXPORTED,
  COMMANDS_DEFINED_WITH_ALL_TYPES,
  PROPS_AS_EXTERNAL_TYPES,
  COMMANDS_WITH_EXTERNAL_TYPES,
  PROPS_AND_EVENTS_WITH_INTERFACES,

  NAMESPACED_ALL_PROP_TYPES_NO_EVENTS,
  NAMESPACED_ARRAY_PROP_TYPES_NO_EVENTS,
  NAMESPACED_ARRAY2_PROP_TYPES_NO_EVENTS,
  NAMESPACED_OBJECT_PROP_TYPES_NO_EVENTS,
  NAMESPACED_ONE_OF_EACH_PROP_EVENT_DEFAULT_AND_OPTIONS,
  NAMESPACED_ONE_OF_EACH_PROP_EVENT_DEFAULT_AND_OPTIONS_NO_CAST,
  NAMESPACED_EVENTS_DEFINED_INLINE_WITH_ALL_TYPES,
  NAMESPACED_EVENTS_DEFINED_AS_NULL_INLINE,
  NAMESPACED_PROPS_AND_EVENTS_TYPES_EXPORTED,
  NAMESPACED_COMMANDS_EVENTS_TYPES_EXPORTED,
  NAMESPACED_COMMANDS_DEFINED_WITH_ALL_TYPES,
  NAMESPACED_COMMANDS_WITH_EXTERNAL_TYPES,
  NAMESPACED_PROPS_AND_EVENTS_WITH_INTERFACES,
};
