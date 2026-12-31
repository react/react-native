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

import type {ModalLayer} from '../ModalLayer';

import {useModalLayer} from '../ModalLayer';
import * as Fantom from '@react-native/fantom';
import * as React from 'react';
import {Modal} from 'react-native';

describe('useModalLayer', () => {
  let root: Fantom.Root;

  beforeEach(() => {
    root = Fantom.createRoot();
  });

  afterEach(() => {
    root.destroy();
    // Flush passive effects scheduled by AppContainer in __DEV__ so the global
    // check for an empty message queue passes
    Fantom.runWorkLoop();
  });

  it('returns the same layer exactly when the same Modal, or none, encloses each component', () => {
    const layers = new Map<string, ModalLayer>();
    function Probe({name}: {name: string}): React.Node {
      layers.set(name, useModalLayer());
      return null;
    }

    Fantom.runTask(() => {
      root.render(
        <>
          <Probe name="root A" />
          <Probe name="root B" />
          <Modal>
            <Probe name="first Modal A" />
            <Probe name="first Modal B" />
            <Modal>
              <Probe name="nested Modal" />
            </Modal>
          </Modal>
          <Modal>
            <Probe name="second Modal" />
          </Modal>
        </>,
      );
    });

    expect(layers.size).toBe(6);
    expect(layers.get('root A')).toBe(layers.get('root B'));
    expect(layers.get('first Modal A')).toBe(layers.get('first Modal B'));
    const distinctLayers = new Set([
      layers.get('root A'),
      layers.get('first Modal A'),
      layers.get('nested Modal'),
      layers.get('second Modal'),
    ]);
    expect(distinctLayers.size).toBe(4);
  });

  it('keeps the layer and re-renders no reader when the Modal re-renders', () => {
    const layers: Array<ModalLayer> = [];
    function Probe(): React.Node {
      layers.push(useModalLayer());
      return null;
    }
    // Reuse one element so only a change of context could re-render the probe
    const probe = <Probe />;

    Fantom.runTask(() => {
      root.render(<Modal animationType="none">{probe}</Modal>);
    });
    Fantom.runTask(() => {
      root.render(<Modal animationType="fade">{probe}</Modal>);
    });

    expect(layers).toHaveLength(1);
  });
});
