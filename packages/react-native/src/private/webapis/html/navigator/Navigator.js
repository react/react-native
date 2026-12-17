/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import setWebInterfaceToStringTag from '../../webidl/setWebInterfaceToStringTag';
import withIllegalConstructor from '../../webidl/withIllegalConstructor';

class Navigator {
  product: 'ReactNative' = 'ReactNative';
}

setWebInterfaceToStringTag(Navigator.prototype, 'Navigator');

export function createNavigator(): Navigator {
  return new Navigator();
}

export default withIllegalConstructor(Navigator) as typeof Navigator;
