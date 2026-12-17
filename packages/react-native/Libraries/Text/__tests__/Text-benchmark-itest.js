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

import * as Fantom from '@react-native/fantom';
import * as React from 'react';
import {Text} from 'react-native';

let root;
let testElements: React.MixedElement;
let rerenderTreeA: React.MixedElement;
let rerenderTreeB: React.MixedElement;

const sharedTextStyle = {
  fontSize: 14,
  lineHeight: 20,
  color: '#222222',
  paddingHorizontal: 8,
};
const extraTextStyle = {
  letterSpacing: 0.2,
  marginBottom: 4,
};

Fantom.unstable_benchmark
  .suite('Text')
  .test.each(
    [100, 1000],
    n =>
      `render ${n.toString()} text component instances with no explicit props`,
    () => {
      Fantom.runTask(() => root.render(testElements));
    },
    n => ({
      beforeAll: () => {
        testElements = (
          <>
            {[...Array(n).keys()].map(i => (
              <Text />
            ))}
          </>
        );
      },
      beforeEach: () => {
        root = Fantom.createRoot();
      },
      afterEach: () => {
        root.destroy();
      },
    }),
  )
  .test.each(
    [100, 1000],
    n => `render ${n.toString()} text component instances`,
    () => {
      Fantom.runTask(() => root.render(testElements));
    },
    n => ({
      beforeAll: () => {
        testElements = (
          <>
            {[...Array(n).keys()].map(i => (
              <Text
                id={String(i)}
                nativeID={String(i)}
                style={{
                  width: i + 1,
                  height: i + 1,
                }}>{`Text instance ${i}`}</Text>
            ))}
          </>
        );
      },
      beforeEach: () => {
        root = Fantom.createRoot();
      },
      afterEach: () => {
        root.destroy();
      },
    }),
  )
  .test(
    're-render 500 text components with style array',
    () => {
      testElements =
        testElements === rerenderTreeA ? rerenderTreeB : rerenderTreeA;
      Fantom.runTask(() => root.render(testElements));
    },
    {
      beforeAll: () => {
        const styleArr = [sharedTextStyle, extraTextStyle];
        const build = (tick: number) => (
          <>
            {Array.from({length: 500}, (_, i) => (
              <Text key={i} style={styleArr}>
                {`Item ${i} (${tick})`}
              </Text>
            ))}
          </>
        );
        rerenderTreeA = build(0);
        rerenderTreeB = build(1);
        root = Fantom.createRoot();
        testElements = rerenderTreeA;
        Fantom.runTask(() => root.render(rerenderTreeA));
      },
      afterAll: () => {
        root.destroy();
      },
    },
  )
  .test(
    're-render 500 text components with no style',
    () => {
      testElements =
        testElements === rerenderTreeA ? rerenderTreeB : rerenderTreeA;
      Fantom.runTask(() => root.render(testElements));
    },
    {
      beforeAll: () => {
        const build = (tick: number) => (
          <>
            {Array.from({length: 500}, (_, i) => (
              <Text key={i}>{`Item ${i} (${tick})`}</Text>
            ))}
          </>
        );
        rerenderTreeA = build(0);
        rerenderTreeB = build(1);
        root = Fantom.createRoot();
        testElements = rerenderTreeA;
        Fantom.runTask(() => root.render(rerenderTreeA));
      },
      afterAll: () => {
        root.destroy();
      },
    },
  );
