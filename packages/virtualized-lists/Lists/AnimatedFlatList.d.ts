/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

import {Animated} from 'react-native';
import {FlatListComponent, FlatListProps} from './FlatList';

/**
 * AnimatedFlatList infers its generic type from its `data` prop.
 */
export class AnimatedFlatList<ItemT = any> extends FlatListComponent<
  ItemT,
  Animated.AnimatedProps<FlatListProps<ItemT>>
> {}
