/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {FlatListProps} from './FlatList';

import {FlatList} from './FlatList';
import * as React from 'react';
import {Animated} from 'react-native';

export const AnimatedFlatList: component<
  // $FlowExpectedError[unclear-type]
  ItemT = any,
>(
  ref?: React.RefSetter<FlatList<ItemT>>,
  ...props: Animated.AnimatedProps<FlatListProps<ItemT>>
) = Animated.createAnimatedComponent(FlatList) as $FlowFixMe;
