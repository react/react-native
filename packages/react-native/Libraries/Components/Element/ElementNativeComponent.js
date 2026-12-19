/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {HostComponent} from '../../../src/private/types/HostComponent';
import type {ViewProps} from '../View/ViewPropTypes';

import * as NativeComponentRegistry from '../../NativeComponent/NativeComponentRegistry';

export type ElementProps = Readonly<{
  ...ViewProps,
  /**
   * The tag name the element was authored with, which `tagName` and
   * `nodeName` report as given. Without it, they report an empty string.
   * Native code keeps each distinct name for the life of the process, so names
   * should come from a bounded set, such as a catalog of tags.
   */
  nodeName?: ?string,
}>;

/**
 * The `element` host component: a `View` that reports its `nodeName` prop as
 * its tag name, and an empty tag name when the prop is unset. It has a static
 * view config only.
 */
const ElementNativeComponent: HostComponent<ElementProps> =
  NativeComponentRegistry.get<ElementProps>('element', () => ({
    uiViewClassName: 'element',
    validAttributes: {
      nodeName: true,
    },
  }));

export default ElementNativeComponent;
