/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

// $FlowFixMe[untyped-import]
import BlueskyFeedRepro from './examples/BlueskyFeed/BlueskyFeedRepro';
import RNTesterApp from './RNTesterAppShared';
import * as React from 'react';
import {AppRegistry} from 'react-native';

// $FlowFixMe[unclear-type]
function RNTesterAppRoot(props: any): React.Node {
  if (
    props?.exampleFromAppetizeParams === 'rntester://example/BlueskyFeedExample'
  ) {
    return <BlueskyFeedRepro />;
  }
  return <RNTesterApp {...props} />;
}

AppRegistry.registerComponent('RNTesterApp', () => RNTesterAppRoot);

module.exports = RNTesterApp;
