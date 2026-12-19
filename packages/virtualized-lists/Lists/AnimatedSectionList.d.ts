/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

import {Animated} from 'react-native';
import {
  DefaultSectionT,
  SectionListComponent,
  SectionListProps,
} from './SectionList';

/**
 * AnimatedSectionList infers its generic types from its `sections` prop.
 */
export class AnimatedSectionList<
  ItemT = any,
  SectionT = DefaultSectionT,
> extends SectionListComponent<
  Animated.AnimatedProps<SectionListProps<ItemT, SectionT>>
> {}
