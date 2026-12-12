/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {ViewProps} from '../../../../../Libraries/Components/View/ViewPropTypes';
import type {
  Int32,
  WithDefault,
} from '../../../../../Libraries/Types/CodegenTypes';
import type {HostComponent} from '../../../types/HostComponent';

import codegenNativeComponent from '../../../../../Libraries/Utilities/codegenNativeComponent';

export type RNVirtualListSlotNativeProps = Readonly<{
  ...ViewProps,
  slotIndex?: WithDefault<Int32, -1>,
  boundItemIndex?: WithDefault<Int32, -1>,
  horizontal?: WithDefault<boolean, false>,
}>;

export default codegenNativeComponent<RNVirtualListSlotNativeProps>(
  'RNVirtualListSlot',
  {
    interfaceOnly: true,
  },
) as HostComponent<RNVirtualListSlotNativeProps>;
