/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import RNTesterApp from './RNTesterAppShared';
import {AppRegistry} from 'react-native';

AppRegistry.registerComponent(
  'SkiaSurfaceExample',
  () => require('./examples/SkiaSurface/SkiaSurfaceExample').default,
);
AppRegistry.registerComponent('RNTesterApp', () => RNTesterApp);

module.exports = RNTesterApp;
