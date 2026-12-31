/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import measureRenderTime from '../../../../src/private/__tests__/utilities/measureRenderTime';
import ViewNativeComponent from '../../View/ViewNativeComponent';
import ElementNativeComponent from '../ElementNativeComponent';
import * as Fantom from '@react-native/fantom';
import * as React from 'react';

let root;
let testViews: React.MixedElement;

const NUMBER_OF_VIEWS = 100;
const NUMBER_OF_ITERATIONS = 1000;

type Style = {height: number, width: number};

// Each case builds host elements directly, called while building the tree,
// so the cases differ only in the component and in `nodeName`
const cases: Array<
  [string, (style: Style, children: React.Node) => React.Node],
> = [
  [
    'ViewNativeComponent',
    (style, children) => (
      <ViewNativeComponent style={style}>{children}</ViewNativeComponent>
    ),
  ],
  [
    'element',
    (style, children) => (
      <ElementNativeComponent style={style}>{children}</ElementNativeComponent>
    ),
  ],
  [
    'element, nodeName="div"',
    (style, children) => (
      <ElementNativeComponent nodeName="div" style={style}>
        {children}
      </ElementNativeComponent>
    ),
  ],
];

Fantom.unstable_benchmark
  .suite('ViewNativeComponent vs. element', {
    minIterations: NUMBER_OF_ITERATIONS,
  })
  .test.each(
    cases,
    ([label]) => `render ${NUMBER_OF_VIEWS} views (${label})`,
    () => {
      return {
        overriddenDuration: measureRenderTime(root, testViews),
      };
    },
    ([, renderBox]) => ({
      beforeAll: () => {
        let views: React.Node = null;
        for (let i = 0; i < NUMBER_OF_VIEWS; i++) {
          views = renderBox({width: i + 1, height: i + 1}, views);
        }
        // $FlowExpectedError[incompatible-type]
        testViews = views;
      },
      beforeEach: () => {
        root = Fantom.createRoot();
      },
      afterEach: () => {
        root.destroy();
      },
    }),
  );
