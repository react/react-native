/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @fantom_flags enableFixForAccessibilityEventRace:true
 * @fantom_flags enableFabricCommitBranching:*
 * @flow strict-local
 * @format
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import type {HostInstance} from 'react-native';

import * as Fantom from '@react-native/fantom';
import nullthrows from 'nullthrows';
import * as React from 'react';
import {useLayoutEffect, useRef} from 'react';
import {AccessibilityInfo, View} from 'react-native';

describe('AccessibilityInfo', () => {
  describe('sendAccessibilityEvent', () => {
    it('delivers an event sent from a layout effect after the view it targets mounts', () => {
      const root = Fantom.createRoot();

      function Test(): React.Node {
        const ref = useRef<?HostInstance>(null);
        useLayoutEffect(() => {
          AccessibilityInfo.sendAccessibilityEvent(
            nullthrows(ref.current),
            'focus',
          );
        }, []);
        return <View ref={ref} nativeID="target" />;
      }

      Fantom.runTask(() => {
        root.render(<Test />);
      });

      expect(root.takeMountingManagerLogs()).toEqual([
        'Update {type: "RootView", nativeID: (root)}',
        'Create {type: "View", nativeID: "target"}',
        'Insert {type: "View", parentNativeID: (root), index: 0, nativeID: "target"}',
        'AccessibilityEvent {type: "View", nativeID: "target", eventType: "focus"}',
      ]);
    });

    it('delivers an event sent from a ref callback after the view it targets mounts', () => {
      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(
          <View
            ref={instance => {
              if (instance != null) {
                AccessibilityInfo.sendAccessibilityEvent(instance, 'focus');
              }
            }}
            nativeID="target"
          />,
        );
      });

      expect(root.takeMountingManagerLogs()).toEqual([
        'Update {type: "RootView", nativeID: (root)}',
        'Create {type: "View", nativeID: "target"}',
        'Insert {type: "View", parentNativeID: (root), index: 0, nativeID: "target"}',
        'AccessibilityEvent {type: "View", nativeID: "target", eventType: "focus"}',
      ]);
    });

    it('delivers an event to a mounted view', () => {
      const root = Fantom.createRoot();
      const ref = React.createRef<HostInstance>();

      Fantom.runTask(() => {
        root.render(<View ref={ref} nativeID="target" />);
      });
      root.takeMountingManagerLogs();

      Fantom.runTask(() => {
        AccessibilityInfo.sendAccessibilityEvent(
          nullthrows(ref.current),
          'focus',
        );
      });

      expect(root.takeMountingManagerLogs()).toEqual([
        'AccessibilityEvent {type: "View", nativeID: "target", eventType: "focus"}',
      ]);
    });
  });
});
