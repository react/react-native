/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {SectionListProps} from './SectionList';

import {SectionList} from './SectionList';
import * as React from 'react';
import {Animated} from 'react-native';

export const AnimatedSectionList: component<
  // $FlowExpectedError[unclear-type]
  ItemT = any,
  // $FlowExpectedError[unclear-type]
  SectionT = any,
>(
  ref?: React.RefSetter<SectionList<ItemT, SectionT>>,
  ...props: Animated.AnimatedProps<SectionListProps<ItemT, SectionT>>
) = Animated.createAnimatedComponent(SectionList) as $FlowFixMe;
