/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @fantom_flags enableResizeObserverByDefault:true enableFabricCommitBranching:* enableFlushSync:true
 * @flow strict-local
 * @format
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import type ResizeObserverType from '../ResizeObserver';
import type {ResizeObserverCallback} from '../ResizeObserver';
import type ResizeObserverEntryType from '../ResizeObserverEntry';
import type ResizeObserverSizeType from '../ResizeObserverSize';
import type {HostInstance} from 'react-native';

import {createShadowNodeReferenceCountingRef} from '../../../__tests__/utilities/ShadowNodeReferenceCounter';
// Queue-idle assertions have no public Fantom wrapper.
import NativeFantom from '../../../testing/fantom/specs/NativeFantom';
import * as Fantom from '@react-native/fantom';
import nullthrows from 'nullthrows';
import * as React from 'react';
import {createRef, useLayoutEffect, useState} from 'react';
import {View, flushSync} from 'react-native';

declare const ResizeObserver: Class<ResizeObserverType>;
declare const ResizeObserverEntry: Class<ResizeObserverEntryType>;
declare const ResizeObserverSize: Class<ResizeObserverSizeType>;

type ResizeObserverMockCallback = JestMockFn<
  [ReadonlyArray<ResizeObserverEntry>, ResizeObserver],
  unknown,
>;

function expectEntrySizes(
  entry: ResizeObserverEntry,
  expected: {
    contentWidth: number,
    contentHeight: number,
    borderWidth: number,
    borderHeight: number,
    contentX?: number,
    contentY?: number,
    devicePixelWidth?: number,
    devicePixelHeight?: number,
  },
): void {
  expect(entry.contentRect).toBeInstanceOf(DOMRectReadOnly);
  expect(entry.contentRect.x).toBe(expected.contentX ?? 0);
  expect(entry.contentRect.y).toBe(expected.contentY ?? 0);
  expect(entry.contentRect.width).toBe(expected.contentWidth);
  expect(entry.contentRect.height).toBe(expected.contentHeight);

  expect(entry.contentBoxSize).toHaveLength(1);
  expect(entry.contentBoxSize[0].inlineSize).toBe(expected.contentWidth);
  expect(entry.contentBoxSize[0].blockSize).toBe(expected.contentHeight);

  expect(entry.borderBoxSize).toHaveLength(1);
  expect(entry.borderBoxSize[0].inlineSize).toBe(expected.borderWidth);
  expect(entry.borderBoxSize[0].blockSize).toBe(expected.borderHeight);

  if (expected.devicePixelWidth != null && expected.devicePixelHeight != null) {
    expect(entry.devicePixelContentBoxSize).toHaveLength(1);
    expect(entry.devicePixelContentBoxSize[0].inlineSize).toBe(
      expected.devicePixelWidth,
    );
    expect(entry.devicePixelContentBoxSize[0].blockSize).toBe(
      expected.devicePixelHeight,
    );
  }
}

function trackAdditionalObservers() {
  const observers: Array<ResizeObserver> = [];

  return {
    createAdditionalObserver(callback: ResizeObserverCallback): ResizeObserver {
      const observer = new ResizeObserver(callback);
      observers.push(observer);
      return observer;
    },

    disconnectAdditionalObservers(): void {
      if (observers.length === 0) {
        return;
      }
      const activeObservers = observers.splice(0);
      Fantom.runTask(() => {
        for (const observer of activeObservers) {
          observer.disconnect();
        }
      });
    },
  };
}

describe('ResizeObserver', () => {
  let observer: ResizeObserver;

  afterEach(() => {
    Fantom.runTask(() => {
      if (observer != null) {
        observer.disconnect();
      }
    });
  });

  describe('constructor', () => {
    describe('when the callback is invalid', () => {
      it('throws if no callback is provided', () => {
        expect(() => {
          // $FlowExpectedError[incompatible-type]
          return new ResizeObserver();
        }).toThrow(
          "Failed to construct 'ResizeObserver': 1 argument required, but only 0 present.",
        );
      });

      it('throws if the callback is not a function', () => {
        expect(() => {
          // $FlowExpectedError[incompatible-type]
          return new ResizeObserver('not a function!');
        }).toThrow(
          "Failed to construct 'ResizeObserver': parameter 1 is not of type 'Function'.",
        );
      });
    });
  });

  describe('observe', () => {
    it('should throw if `target` is null or undefined', () => {
      observer = new ResizeObserver(() => {});

      expect(() => {
        // $FlowExpectedError[incompatible-type]
        observer.observe(null);
      }).toThrow(
        "Failed to execute 'observe' on 'ResizeObserver': parameter 1 is null or undefined.",
      );

      expect(() => {
        // $FlowExpectedError[incompatible-type]
        observer.observe(undefined);
      }).toThrow(
        "Failed to execute 'observe' on 'ResizeObserver': parameter 1 is null or undefined.",
      );
    });

    it('should throw if `target` is not a `ReactNativeElement`', () => {
      observer = new ResizeObserver(() => {});
      expect(() => {
        // $FlowExpectedError[incompatible-type]
        observer.observe('something');
      }).toThrow(
        "Failed to execute 'observe' on 'ResizeObserver': parameter 1 is not of type 'ReactNativeElement'.",
      );
    });

    it('should throw if `box` is not a valid enum value', () => {
      const nodeRef = createRef<HostInstance>();
      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(<View style={{width: 10, height: 10}} ref={nodeRef} />);
      });
      const node = nullthrows(nodeRef.current);

      observer = new ResizeObserver(() => {});
      expect(() => {
        // $FlowExpectedError[incompatible-type]
        observer.observe(node, {box: 'margin-box'});
      }).toThrow(
        "Failed to execute 'observe' on 'ResizeObserver': Failed to read the 'box' property from 'ResizeObserverOptions': The provided value 'margin-box' is not a valid enum value of type ResizeObserverBoxOptions.",
      );
    });

    it('should accept valid `box` option values', () => {
      const nodeRef = createRef<HostInstance>();
      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(<View style={{width: 10, height: 10}} ref={nodeRef} />);
      });
      const node = nullthrows(nodeRef.current);

      expect(() => {
        observer = new ResizeObserver(() => {});
        observer.observe(node, {box: 'content-box'});
        observer.unobserve(node);
        observer.observe(node, {box: 'border-box'});
        observer.unobserve(node);
        observer.observe(node, {box: 'device-pixel-content-box'});
      }).not.toThrow();
    });

    it('should ignore calls to observe disconnected targets', () => {
      const nodeRef = createRef<HostInstance>();
      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(<View style={{width: 10, height: 10}} ref={nodeRef} />);
      });

      const node = nullthrows(nodeRef.current);

      Fantom.runTask(() => {
        root.render(<></>);
      });
      expect(node.isConnected).toBe(false);

      const callback = jest.fn();
      Fantom.runTask(() => {
        observer = new ResizeObserver(callback);
        expect(() => {
          observer.observe(node);
        }).not.toThrow();
      });

      expect(callback).not.toHaveBeenCalled();
    });

    describe('when observing a target for the first time', () => {
      it('reports the initial size of a sized target', () => {
        const nodeRef = createRef<HostInstance>();
        const root = Fantom.createRoot({devicePixelRatio: 2});

        Fantom.runTask(() => {
          root.render(<View style={{width: 100, height: 50}} ref={nodeRef} />);
        });

        const node = nullthrows(nodeRef.current);
        const callback = jest.fn();

        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);
          observer.observe(node);
        });

        expect(callback).toHaveBeenCalledTimes(1);
        const [entries, reportedObserver] = callback.mock.lastCall;
        expect(entries).toHaveLength(1);
        expect(entries[0]).toBeInstanceOf(ResizeObserverEntry);
        expect(entries[0].target).toBe(node);
        expect(reportedObserver).toBe(observer);
        expectEntrySizes(entries[0], {
          contentWidth: 100,
          contentHeight: 50,
          borderWidth: 100,
          borderHeight: 50,
          devicePixelWidth: 200,
          devicePixelHeight: 100,
        });
      });

      it('reports the initial size of a zero-sized target', () => {
        const nodeRef = createRef<HostInstance>();
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<View style={{width: 0, height: 0}} ref={nodeRef} />);
        });

        const node = nullthrows(nodeRef.current);
        const callback = jest.fn();

        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);
          observer.observe(node);
        });

        expect(callback).toHaveBeenCalledTimes(1);
        const [entries] = callback.mock.lastCall;
        expectEntrySizes(entries[0], {
          contentWidth: 0,
          contentHeight: 0,
          borderWidth: 0,
          borderHeight: 0,
        });
      });
    });

    it('should report content and border box sizes with padding and border', () => {
      const nodeRef = createRef<HostInstance>();
      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(
          <View
            style={{
              width: 100,
              height: 80,
              padding: 10,
              borderWidth: 5,
            }}
            ref={nodeRef}
          />,
        );
      });

      const node = nullthrows(nodeRef.current);
      const callback = jest.fn();

      Fantom.runTask(() => {
        observer = new ResizeObserver(callback);
        observer.observe(node);
      });

      expect(callback).toHaveBeenCalledTimes(1);
      const [entries] = callback.mock.lastCall;
      // border-box: 100x80
      // content insets = padding(10) + border(5) on each side → content 70x50
      // contentRect origin is padding only → (10, 10)
      expectEntrySizes(entries[0], {
        contentWidth: 70,
        contentHeight: 50,
        borderWidth: 100,
        borderHeight: 80,
        contentX: 10,
        contentY: 10,
      });
    });

    it('should report device-pixel-content-box observations using the root pixel ratio', () => {
      const nodeRef = createRef<HostInstance>();
      const root = Fantom.createRoot({devicePixelRatio: 3});

      Fantom.runTask(() => {
        root.render(<View style={{width: 10.4, height: 10.6}} ref={nodeRef} />);
      });

      const node = nullthrows(nodeRef.current);
      const callback = jest.fn();

      Fantom.runTask(() => {
        observer = new ResizeObserver(callback);
        observer.observe(node, {box: 'device-pixel-content-box'});
      });

      expect(callback).toHaveBeenCalledTimes(1);
      const [entries] = callback.mock.lastCall;
      expect(entries[0].devicePixelContentBoxSize[0].inlineSize).toBe(
        Math.round(10.4 * 3),
      );
      expect(entries[0].devicePixelContentBoxSize[0].blockSize).toBe(
        Math.round(10.6 * 3),
      );
    });

    describe('when observing the same target again', () => {
      it('ignores a repeated observation of the same box', () => {
        const nodeRef = createRef<HostInstance>();
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<View style={{width: 100, height: 50}} ref={nodeRef} />);
        });

        const node = nullthrows(nodeRef.current);
        const callback = jest.fn();

        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);
          observer.observe(node);
        });
        expect(callback).toHaveBeenCalledTimes(1);

        Fantom.runTask(() => {
          observer.observe(node);
          observer.observe(node, {box: 'content-box'});
        });
        expect(callback).toHaveBeenCalledTimes(1);
      });

      it('re-delivers if the box changes', () => {
        const nodeRef = createRef<HostInstance>();
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(
            <View
              style={{width: 100, height: 80, padding: 10, borderWidth: 5}}
              ref={nodeRef}
            />,
          );
        });

        const node = nullthrows(nodeRef.current);
        const callback = jest.fn();

        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);
          observer.observe(node, {box: 'content-box'});
        });
        expect(callback).toHaveBeenCalledTimes(1);

        Fantom.runTask(() => {
          observer.observe(node, {box: 'border-box'});
        });
        expect(callback).toHaveBeenCalledTimes(2);

        const [entries] = callback.mock.lastCall;
        expect(entries[0].borderBoxSize[0].inlineSize).toBe(100);
        expect(entries[0].borderBoxSize[0].blockSize).toBe(80);
        expect(entries[0].contentBoxSize[0].inlineSize).toBe(70);
        expect(entries[0].contentBoxSize[0].blockSize).toBe(50);
      });
    });

    it('should report size updates for the observed target', () => {
      const nodeRef = createRef<HostInstance>();
      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(
          <View key="target" style={{width: 100, height: 50}} ref={nodeRef} />,
        );
      });

      const node = nullthrows(nodeRef.current);
      const callback = jest.fn();

      Fantom.runTask(() => {
        observer = new ResizeObserver(callback);
        observer.observe(node);
      });
      expect(callback).toHaveBeenCalledTimes(1);

      Fantom.runTask(() => {
        root.render(
          <View key="target" style={{width: 200, height: 75}} ref={nodeRef} />,
        );
      });

      expect(callback).toHaveBeenCalledTimes(2);
      const [entries] = callback.mock.lastCall;
      expectEntrySizes(entries[0], {
        contentWidth: 200,
        contentHeight: 75,
        borderWidth: 200,
        borderHeight: 75,
      });
    });

    it('should not report updates that do not change the observed box', () => {
      const nodeRef = createRef<HostInstance>();
      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(
          <View
            key="target"
            style={{width: 100, height: 80, backgroundColor: 'red'}}
            ref={nodeRef}
          />,
        );
      });

      const node = nullthrows(nodeRef.current);
      const callback = jest.fn();

      Fantom.runTask(() => {
        observer = new ResizeObserver(callback);
        observer.observe(node, {box: 'border-box'});
      });
      expect(callback).toHaveBeenCalledTimes(1);

      // Non-layout style change should not notify.
      Fantom.runTask(() => {
        root.render(
          <View
            key="target"
            style={{width: 100, height: 80, backgroundColor: 'blue'}}
            ref={nodeRef}
          />,
        );
      });
      expect(callback).toHaveBeenCalledTimes(1);

      // Padding changes content-box but not border-box.
      Fantom.runTask(() => {
        root.render(
          <View
            key="target"
            style={{
              width: 100,
              height: 80,
              padding: 10,
              backgroundColor: 'blue',
            }}
            ref={nodeRef}
          />,
        );
      });
      expect(callback).toHaveBeenCalledTimes(1);
    });

    it('should treat the default (no `box` option) observation as content-box, not border-box', () => {
      const nodeRef = createRef<HostInstance>();
      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(
          <View
            key="target"
            style={{width: 100, height: 80, padding: 10, borderWidth: 5}}
            ref={nodeRef}
          />,
        );
      });

      const node = nullthrows(nodeRef.current);
      const callback = jest.fn();

      Fantom.runTask(() => {
        observer = new ResizeObserver(callback);
        observer.observe(node);
      });
      expect(callback).toHaveBeenCalledTimes(1);
      expectEntrySizes(callback.mock.lastCall[0][0], {
        contentWidth: 70,
        contentHeight: 50,
        borderWidth: 100,
        borderHeight: 80,
        contentX: 10,
        contentY: 10,
      });

      // Grow the border-box while growing the border by the same amount
      // (padding unchanged), so the content box stays exactly the same:
      // border-box goes 100x80 -> 110x90, but content-box stays 70x50. If
      // the default box were border-box, this would fire.
      Fantom.runTask(() => {
        root.render(
          <View
            key="target"
            style={{width: 110, height: 90, padding: 10, borderWidth: 10}}
            ref={nodeRef}
          />,
        );
      });
      expect(callback).toHaveBeenCalledTimes(1);

      // A genuine content-box change still fires, confirming the observer
      // is live and this isn't merely stuck.
      Fantom.runTask(() => {
        root.render(
          <View
            key="target"
            style={{width: 130, height: 90, padding: 10, borderWidth: 10}}
            ref={nodeRef}
          />,
        );
      });
      expect(callback).toHaveBeenCalledTimes(2);
      expectEntrySizes(callback.mock.lastCall[0][0], {
        contentWidth: 90,
        contentHeight: 50,
        borderWidth: 130,
        borderHeight: 90,
        contentX: 10,
        contentY: 10,
      });
    });

    it('should report zero sizes when the target becomes hidden', () => {
      const nodeRef = createRef<HostInstance>();
      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(
          <View key="target" style={{width: 100, height: 50}} ref={nodeRef} />,
        );
      });

      const node = nullthrows(nodeRef.current);
      const callback = jest.fn();

      Fantom.runTask(() => {
        observer = new ResizeObserver(callback);
        observer.observe(node);
      });
      expect(callback).toHaveBeenCalledTimes(1);

      Fantom.runTask(() => {
        root.render(
          <View
            key="target"
            style={{width: 100, height: 50, display: 'none'}}
            ref={nodeRef}
          />,
        );
      });

      expect(callback).toHaveBeenCalledTimes(2);
      const [entries] = callback.mock.lastCall;
      expectEntrySizes(entries[0], {
        contentWidth: 0,
        contentHeight: 0,
        borderWidth: 0,
        borderHeight: 0,
      });
    });

    it('should report a content-box change when padding is added', () => {
      const nodeRef = createRef<HostInstance>();
      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(
          <View key="target" style={{width: 100, height: 80}} ref={nodeRef} />,
        );
      });

      const node = nullthrows(nodeRef.current);
      const callback = jest.fn();

      Fantom.runTask(() => {
        observer = new ResizeObserver(callback);
        observer.observe(node, {box: 'content-box'});
      });
      expect(callback).toHaveBeenCalledTimes(1);

      // Adding padding shrinks the content box (border box is unchanged), so a
      // content-box observation must fire. This is the complement of the
      // border-box case, where the same padding change does not fire.
      Fantom.runTask(() => {
        root.render(
          <View
            key="target"
            style={{width: 100, height: 80, padding: 10}}
            ref={nodeRef}
          />,
        );
      });

      expect(callback).toHaveBeenCalledTimes(2);
      expectEntrySizes(callback.mock.lastCall[0][0], {
        contentWidth: 80,
        contentHeight: 60,
        borderWidth: 100,
        borderHeight: 80,
        contentX: 10,
        contentY: 10,
      });
    });

    it('should report border-box changes when observing the border box', () => {
      const nodeRef = createRef<HostInstance>();
      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(
          <View
            key="target"
            style={{width: 100, height: 80, borderWidth: 5}}
            ref={nodeRef}
          />,
        );
      });

      const node = nullthrows(nodeRef.current);
      const callback = jest.fn();

      Fantom.runTask(() => {
        observer = new ResizeObserver(callback);
        observer.observe(node, {box: 'border-box'});
      });
      expect(callback).toHaveBeenCalledTimes(1);

      Fantom.runTask(() => {
        root.render(
          <View
            key="target"
            style={{width: 140, height: 80, borderWidth: 5}}
            ref={nodeRef}
          />,
        );
      });

      expect(callback).toHaveBeenCalledTimes(2);
      expectEntrySizes(callback.mock.lastCall[0][0], {
        contentWidth: 130, // 140 - 2 * 5
        contentHeight: 70, // 80 - 2 * 5
        borderWidth: 140,
        borderHeight: 80,
      });
    });

    it('should not deliver a callback for transforms (layout size unchanged)', () => {
      const nodeRef = createRef<HostInstance>();
      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(
          <View key="target" style={{width: 100, height: 100}} ref={nodeRef} />,
        );
      });

      const node = nullthrows(nodeRef.current);
      const callback = jest.fn();

      Fantom.runTask(() => {
        observer = new ResizeObserver(callback);
        observer.observe(node);
      });
      expect(callback).toHaveBeenCalledTimes(1);

      // A CSS transform does not change the layout box, so no observation
      // fires (matches the spec: observations are not triggered by transforms).
      Fantom.runTask(() => {
        root.render(
          <View
            key="target"
            style={{width: 100, height: 100, transform: [{scale: 1.5}]}}
            ref={nodeRef}
          />,
        );
      });

      expect(callback).toHaveBeenCalledTimes(1);
    });

    it('should re-deliver the size when a hidden target is shown again', () => {
      const nodeRef = createRef<HostInstance>();
      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(
          <View key="target" style={{width: 100, height: 50}} ref={nodeRef} />,
        );
      });

      const node = nullthrows(nodeRef.current);
      const callback = jest.fn();

      Fantom.runTask(() => {
        observer = new ResizeObserver(callback);
        observer.observe(node);
      });
      expect(callback).toHaveBeenCalledTimes(1);

      Fantom.runTask(() => {
        root.render(
          <View
            key="target"
            style={{width: 100, height: 50, display: 'none'}}
            ref={nodeRef}
          />,
        );
      });
      expect(callback).toHaveBeenCalledTimes(2);
      expectEntrySizes(callback.mock.lastCall[0][0], {
        contentWidth: 0,
        contentHeight: 0,
        borderWidth: 0,
        borderHeight: 0,
      });

      Fantom.runTask(() => {
        root.render(
          <View key="target" style={{width: 100, height: 50}} ref={nodeRef} />,
        );
      });
      expect(callback).toHaveBeenCalledTimes(3);
      expectEntrySizes(callback.mock.lastCall[0][0], {
        contentWidth: 100,
        contentHeight: 50,
        borderWidth: 100,
        borderHeight: 50,
      });
    });

    // Covers the hidden-ancestor path: per spec, a target under a
    // display:none ancestor is "not being rendered", which reports the same
    // 0x0 box as the target itself being display:none.
    describe('when an ancestor hides the target', () => {
      it('should deliver a 0x0 entry when observing a target under a display:none ancestor, then the real size when shown', () => {
        const childRef = createRef<HostInstance>();
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(
            <View key="parent" style={{display: 'none'}}>
              <View
                key="child"
                style={{width: 100, height: 50}}
                ref={childRef}
              />
            </View>,
          );
        });

        const child = nullthrows(childRef.current);
        const callback = jest.fn();

        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);
          observer.observe(child);
        });

        // Hidden ancestor: not being rendered — initial delivery is 0x0, same
        // as the target itself being display:none.
        expect(callback).toHaveBeenCalledTimes(1);
        expectEntrySizes(callback.mock.lastCall[0][0], {
          contentWidth: 0,
          contentHeight: 0,
          borderWidth: 0,
          borderHeight: 0,
        });

        Fantom.runTask(() => {
          root.render(
            <View key="parent">
              <View
                key="child"
                style={{width: 100, height: 50}}
                ref={childRef}
              />
            </View>,
          );
        });

        expect(callback).toHaveBeenCalledTimes(2);
        expectEntrySizes(callback.mock.lastCall[0][0], {
          contentWidth: 100,
          contentHeight: 50,
          borderWidth: 100,
          borderHeight: 50,
        });
      });

      it('should deliver a 0x0 entry when an already-observed target is hidden via an ancestor, then the real size again once shown', () => {
        const childRef = createRef<HostInstance>();
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(
            <View key="parent">
              <View
                key="child"
                style={{width: 100, height: 50}}
                ref={childRef}
              />
            </View>,
          );
        });

        const child = nullthrows(childRef.current);
        const callback = jest.fn();

        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);
          observer.observe(child);
        });

        expect(callback).toHaveBeenCalledTimes(1);
        expectEntrySizes(callback.mock.lastCall[0][0], {
          contentWidth: 100,
          contentHeight: 50,
          borderWidth: 100,
          borderHeight: 50,
        });

        // Hide the parent: the target is no longer being rendered, so it
        // reports 0x0, same as the target itself going display:none.
        Fantom.runTask(() => {
          root.render(
            <View key="parent" style={{display: 'none'}}>
              <View
                key="child"
                style={{width: 100, height: 50}}
                ref={childRef}
              />
            </View>,
          );
        });

        expect(callback).toHaveBeenCalledTimes(2);
        expectEntrySizes(callback.mock.lastCall[0][0], {
          contentWidth: 0,
          contentHeight: 0,
          borderWidth: 0,
          borderHeight: 0,
        });

        // Show the parent again: the box differs from the 0x0 last reported
        // while hidden, so it redelivers the real size.
        Fantom.runTask(() => {
          root.render(
            <View key="parent">
              <View
                key="child"
                style={{width: 100, height: 50}}
                ref={childRef}
              />
            </View>,
          );
        });

        expect(callback).toHaveBeenCalledTimes(3);
        expectEntrySizes(callback.mock.lastCall[0][0], {
          contentWidth: 100,
          contentHeight: 50,
          borderWidth: 100,
          borderHeight: 50,
        });
      });
    });

    it('should deliver to multiple observers watching the same target', () => {
      const nodeRef = createRef<HostInstance>();
      let observer1: ResizeObserver;
      let observer2: ResizeObserver;
      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(
          <View key="target" style={{width: 120, height: 60}} ref={nodeRef} />,
        );
      });

      const node = nullthrows(nodeRef.current);
      const callback1 = jest.fn();
      const callback2 = jest.fn();

      Fantom.runTask(() => {
        observer1 = new ResizeObserver(callback1);
        observer2 = new ResizeObserver(callback2);
        observer1.observe(node);
        observer2.observe(node);
      });

      expect(callback1).toHaveBeenCalledTimes(1);
      expect(callback2).toHaveBeenCalledTimes(1);
      expect(callback1.mock.lastCall[0][0].target).toBe(node);
      expect(callback2.mock.lastCall[0][0].target).toBe(node);

      Fantom.runTask(() => {
        root.render(
          <View key="target" style={{width: 200, height: 60}} ref={nodeRef} />,
        );
      });

      expect(callback1).toHaveBeenCalledTimes(2);
      expect(callback2).toHaveBeenCalledTimes(2);

      Fantom.runTask(() => {
        observer1.disconnect();
        observer2.disconnect();
      });
    });

    describe('when a target is removed', () => {
      it('should deliver a final 0x0 observation when the target is removed from the tree', () => {
        const nodeRef = createRef<HostInstance>();
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(
            <View
              key="target"
              style={{width: 100, height: 50}}
              ref={nodeRef}
            />,
          );
        });

        const node = nullthrows(nodeRef.current);
        const callback = jest.fn();

        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);
          observer.observe(node);
        });
        expect(callback).toHaveBeenCalledTimes(1);

        // Unmount the observed target *without* calling `unobserve`.
        Fantom.runTask(() => {
          root.render(<></>);
        });

        // Matches the Web: removal from the tree fires one final notification
        // with a 0x0 box.
        expect(callback).toHaveBeenCalledTimes(2);
        const [entries] = callback.mock.lastCall;
        expect(entries).toHaveLength(1);
        expect(entries[0].target).toBe(node);
        expectEntrySizes(entries[0], {
          contentWidth: 0,
          contentHeight: 0,
          borderWidth: 0,
          borderHeight: 0,
        });

        // No further notifications while it stays detached.
        Fantom.runTask(() => {
          root.render(<View key="other" style={{width: 10, height: 10}} />);
        });
        expect(callback).toHaveBeenCalledTimes(2);
      });

      it('should not re-deliver on the original observation when a removed target is remounted as a new host instance', () => {
        const nodeRef = createRef<HostInstance>();
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(
            <View
              key="target"
              style={{width: 100, height: 50}}
              ref={nodeRef}
            />,
          );
        });

        const node = nullthrows(nodeRef.current);
        const callback = jest.fn();

        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);
          observer.observe(node);
        });
        expect(callback).toHaveBeenCalledTimes(1);

        Fantom.runTask(() => {
          root.render(<></>);
        });
        expect(callback).toHaveBeenCalledTimes(2);
        expectEntrySizes(callback.mock.lastCall[0][0], {
          contentWidth: 0,
          contentHeight: 0,
          borderWidth: 0,
          borderHeight: 0,
        });

        Fantom.runTask(() => {
          root.render(
            <View
              key="target"
              style={{width: 120, height: 60}}
              ref={nodeRef}
            />,
          );
        });

        // React remount allocates a new ShadowNodeFamily. Observations are keyed
        // by family, so the original observation stays detached — unlike
        // `display: 'none'`, which keeps the same family and re-delivers when
        // shown again. Web-style reinsertion of the *same* Element is not
        // expressible via React remount.
        expect(callback).toHaveBeenCalledTimes(2);
        const remountedNode = nullthrows(nodeRef.current);
        expect(remountedNode).not.toBe(node);

        Fantom.runTask(() => {
          observer.observe(remountedNode);
        });
        expect(callback).toHaveBeenCalledTimes(3);
        const [entries] = callback.mock.lastCall;
        expect(entries).toHaveLength(1);
        expect(entries[0].target).toBe(remountedNode);
        expectEntrySizes(entries[0], {
          contentWidth: 120,
          contentHeight: 60,
          borderWidth: 120,
          borderHeight: 60,
        });
      });
    });

    it('should not notify when only an ancestor layout changes but the observed box is unchanged', () => {
      const childRef = createRef<HostInstance>();
      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(
          <View key="parent" style={{width: 200, height: 200}}>
            <View key="child" style={{width: 50, height: 50}} ref={childRef} />
          </View>,
        );
      });

      const child = nullthrows(childRef.current);
      const callback = jest.fn();

      Fantom.runTask(() => {
        observer = new ResizeObserver(callback);
        observer.observe(child, {box: 'border-box'});
      });
      expect(callback).toHaveBeenCalledTimes(1);

      Fantom.runTask(() => {
        root.render(
          <View key="parent" style={{width: 300, height: 200}}>
            <View key="child" style={{width: 50, height: 50}} ref={childRef} />
          </View>,
        );
      });

      expect(callback).toHaveBeenCalledTimes(1);
    });

    it('should deliver initial observation for a target observed inside another observer callback in the same tick when it is deeper', () => {
      const nodeARef = createRef<HostInstance>();
      const nodeBRef = createRef<HostInstance>();
      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(
          <View key="a" style={{width: 100, height: 50}} ref={nodeARef}>
            <View key="b" style={{width: 80, height: 40}} ref={nodeBRef} />
          </View>,
        );
      });

      const nodeA = nullthrows(nodeARef.current);
      const nodeB = nullthrows(nodeBRef.current);
      const callbackB = jest.fn();
      let observerB: ResizeObserver;

      const callbackA: ResizeObserverMockCallback = jest.fn(() => {
        expect(callbackB).not.toHaveBeenCalled();
        observerB = new ResizeObserver(callbackB);
        observerB.observe(nodeB);
        expect(callbackB).not.toHaveBeenCalled();
      });

      Fantom.runTask(() => {
        observer = new ResizeObserver(callbackA);
        observer.observe(nodeA);
      });

      expect(callbackA).toHaveBeenCalledTimes(1);
      expect(callbackB).toHaveBeenCalledTimes(1);
      expectEntrySizes(callbackB.mock.lastCall[0][0], {
        contentWidth: 80,
        contentHeight: 40,
        borderWidth: 80,
        borderHeight: 40,
      });

      Fantom.runTask(() => {
        observerB.disconnect();
      });
    });

    describe('multiple surfaces', () => {
      it('should deliver resize observations independently per surface', () => {
        const node1Ref = createRef<HostInstance>();
        const node2Ref = createRef<HostInstance>();
        const root1 = Fantom.createRoot();
        const root2 = Fantom.createRoot();
        const callback1 = jest.fn();
        const callback2 = jest.fn();
        let observer1: ResizeObserver;
        let observer2: ResizeObserver;

        Fantom.runTask(() => {
          root1.render(
            <View style={{width: 100, height: 50}} ref={node1Ref} />,
          );
          root2.render(
            <View style={{width: 200, height: 80}} ref={node2Ref} />,
          );
        });

        const node1 = nullthrows(node1Ref.current);
        const node2 = nullthrows(node2Ref.current);

        Fantom.runTask(() => {
          observer1 = new ResizeObserver(callback1);
          observer2 = new ResizeObserver(callback2);
          observer1.observe(node1);
          observer2.observe(node2);
        });

        expect(callback1).toHaveBeenCalledTimes(1);
        expect(callback2).toHaveBeenCalledTimes(1);
        expectEntrySizes(callback1.mock.lastCall[0][0], {
          contentWidth: 100,
          contentHeight: 50,
          borderWidth: 100,
          borderHeight: 50,
        });
        expectEntrySizes(callback2.mock.lastCall[0][0], {
          contentWidth: 200,
          contentHeight: 80,
          borderWidth: 200,
          borderHeight: 80,
        });

        Fantom.runTask(() => {
          root1.render(
            <View style={{width: 150, height: 50}} ref={node1Ref} />,
          );
          root2.render(
            <View style={{width: 200, height: 120}} ref={node2Ref} />,
          );
        });

        expect(callback1).toHaveBeenCalledTimes(2);
        expect(callback2).toHaveBeenCalledTimes(2);
        expect(callback1.mock.lastCall[0][0].contentRect.width).toBe(150);
        expect(callback2.mock.lastCall[0][0].contentRect.height).toBe(120);

        Fantom.runTask(() => {
          observer1.disconnect();
          observer2.disconnect();
        });
      });
    });

    describe('multiple commits within a single tick', () => {
      it('should coalesce multiple commits to the same target into a single callback reporting the final size', () => {
        const nodeRef = createRef<HostInstance>();
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<View style={{width: 100, height: 50}} ref={nodeRef} />);
        });

        const node = nullthrows(nodeRef.current);
        const callback = jest.fn();

        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);
          observer.observe(node);
        });
        expect(callback).toHaveBeenCalledTimes(1);

        // Two commits land in this single tick, before the resize-observer
        // step runs (which happens once per tick, not once per commit).
        Fantom.runTask(() => {
          root.render(<View style={{width: 150, height: 60}} ref={nodeRef} />);
          root.render(<View style={{width: 200, height: 80}} ref={nodeRef} />);
        });

        expect(callback).toHaveBeenCalledTimes(2);
        const [entries] = callback.mock.lastCall;
        expect(entries).toHaveLength(1);
        expectEntrySizes(entries[0], {
          contentWidth: 200,
          contentHeight: 80,
          borderWidth: 200,
          borderHeight: 80,
        });
      });

      it('should coalesce commits to two different observed targets into a single callback carrying both entries in observation order', () => {
        const node1Ref = createRef<HostInstance>();
        const node2Ref = createRef<HostInstance>();
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(
            <>
              <View
                key="node1"
                style={{width: 40, height: 40}}
                ref={node1Ref}
              />
              <View
                key="node2"
                style={{width: 80, height: 80}}
                ref={node2Ref}
              />
            </>,
          );
        });

        const node1 = nullthrows(node1Ref.current);
        const node2 = nullthrows(node2Ref.current);
        const callback = jest.fn();

        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);
          observer.observe(node1);
          observer.observe(node2);
        });
        expect(callback).toHaveBeenCalledTimes(1);

        // First commit resizes node1, second (separate) commit resizes
        // node2, both within the same tick.
        Fantom.runTask(() => {
          root.render(
            <>
              <View
                key="node1"
                style={{width: 60, height: 40}}
                ref={node1Ref}
              />
              <View
                key="node2"
                style={{width: 80, height: 80}}
                ref={node2Ref}
              />
            </>,
          );
          root.render(
            <>
              <View
                key="node1"
                style={{width: 60, height: 40}}
                ref={node1Ref}
              />
              <View
                key="node2"
                style={{width: 100, height: 80}}
                ref={node2Ref}
              />
            </>,
          );
        });

        expect(callback).toHaveBeenCalledTimes(2);
        const [entries] = callback.mock.lastCall;
        expect(entries).toHaveLength(2);
        // Observation order (node1 observed before node2), not commit order.
        expect(entries[0].target).toBe(node1);
        expect(entries[0].contentRect.width).toBe(60);
        expect(entries[1].target).toBe(node2);
        expect(entries[1].contentRect.width).toBe(100);
      });
    });

    it('should report updates to the right observers', () => {
      const node1Ref = createRef<HostInstance>();
      const node2Ref = createRef<HostInstance>();
      let observer1: ResizeObserver;
      let observer2: ResizeObserver;

      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(
          <>
            <View key="node1" style={{width: 50, height: 50}} ref={node1Ref} />
            <View
              key="node2"
              style={{width: 200, height: 100}}
              ref={node2Ref}
            />
          </>,
        );
      });

      const node1 = nullthrows(node1Ref.current);
      const node2 = nullthrows(node2Ref.current);
      const callback1 = jest.fn();
      const callback2 = jest.fn();

      Fantom.runTask(() => {
        observer1 = new ResizeObserver(callback1);
        observer1.observe(node1);
        observer1.observe(node2);

        observer2 = new ResizeObserver(callback2);
        observer2.observe(node2);
      });

      expect(callback1).toHaveBeenCalledTimes(1);
      expect(callback2).toHaveBeenCalledTimes(1);

      const [entries1, reportedObserver1] = callback1.mock.lastCall;
      expect(reportedObserver1).toBe(observer1);
      expect(entries1).toHaveLength(2);
      expect(entries1[0].target).toBe(node1);
      expect(entries1[1].target).toBe(node2);

      const [entries2, reportedObserver2] = callback2.mock.lastCall;
      expect(reportedObserver2).toBe(observer2);
      expect(entries2).toHaveLength(1);
      expect(entries2[0].target).toBe(node2);

      Fantom.runTask(() => {
        root.render(
          <>
            <View key="node1" style={{width: 60, height: 50}} ref={node1Ref} />
            <View
              key="node2"
              style={{width: 200, height: 100}}
              ref={node2Ref}
            />
          </>,
        );
      });

      expect(callback1).toHaveBeenCalledTimes(2);
      expect(callback2).toHaveBeenCalledTimes(1);
      const [updateEntries] = callback1.mock.lastCall;
      expect(updateEntries).toHaveLength(1);
      expect(updateEntries[0].target).toBe(node1);
      expect(updateEntries[0].contentRect.width).toBe(60);

      Fantom.runTask(() => {
        observer1.disconnect();
        observer2.disconnect();
      });
    });

    describe('observing multiple targets in the same observer', () => {
      it('should report changes for disjoint observations in observation order', () => {
        const node1Ref = createRef<HostInstance>();
        const node2Ref = createRef<HostInstance>();
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(
            <>
              <View
                key="node1"
                style={{width: 40, height: 40}}
                ref={node1Ref}
              />
              <View
                key="node2"
                style={{width: 80, height: 80}}
                ref={node2Ref}
              />
            </>,
          );
        });

        const node1 = nullthrows(node1Ref.current);
        const node2 = nullthrows(node2Ref.current);
        const callback = jest.fn();

        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);
          observer.observe(node2);
          observer.observe(node1);
        });

        expect(callback).toHaveBeenCalledTimes(1);
        const [entries] = callback.mock.lastCall;
        expect(entries.map(entry => entry.target)).toEqual([node2, node1]);

        Fantom.runTask(() => {
          root.render(
            <>
              <View
                key="node1"
                style={{width: 40, height: 40}}
                ref={node1Ref}
              />
              <View
                key="node2"
                style={{width: 90, height: 80}}
                ref={node2Ref}
              />
            </>,
          );
        });

        expect(callback).toHaveBeenCalledTimes(2);
        const [updateEntries] = callback.mock.lastCall;
        expect(updateEntries).toHaveLength(1);
        expect(updateEntries[0].target).toBe(node2);
        expect(updateEntries[0].contentRect.width).toBe(90);
      });
    });

    describe('cross-observer callback ordering', () => {
      it('should invoke callbacks in observe() order across different observers', () => {
        const node1Ref = createRef<HostInstance>();
        const node2Ref = createRef<HostInstance>();
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(
            <>
              <View
                key="node1"
                style={{width: 40, height: 40}}
                ref={node1Ref}
              />
              <View
                key="node2"
                style={{width: 80, height: 80}}
                ref={node2Ref}
              />
            </>,
          );
        });

        const node1 = nullthrows(node1Ref.current);
        const node2 = nullthrows(node2Ref.current);

        const callOrder: Array<string> = [];
        const callbackA: ResizeObserverMockCallback = jest.fn(() =>
          callOrder.push('A'),
        );
        const callbackB: ResizeObserverMockCallback = jest.fn(() =>
          callOrder.push('B'),
        );
        let observerA: ResizeObserver;
        let observerB: ResizeObserver;

        Fantom.runTask(() => {
          observerA = new ResizeObserver(callbackA);
          observerB = new ResizeObserver(callbackB);
          observerA.observe(node1);
          observerB.observe(node2);
        });

        expect(callOrder).toEqual(['A', 'B']);
        callOrder.length = 0;

        Fantom.runTask(() => {
          root.render(
            <>
              <View
                key="node1"
                style={{width: 50, height: 40}}
                ref={node1Ref}
              />
              <View
                key="node2"
                style={{width: 90, height: 80}}
                ref={node2Ref}
              />
            </>,
          );
        });

        expect(callOrder).toEqual(['A', 'B']);

        Fantom.runTask(() => {
          observerA.disconnect();
          observerB.disconnect();
        });
      });

      it('should order callbacks by first-observe() order, not construction order', () => {
        const node1Ref = createRef<HostInstance>();
        const node2Ref = createRef<HostInstance>();
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(
            <>
              <View
                key="node1"
                style={{width: 40, height: 40}}
                ref={node1Ref}
              />
              <View
                key="node2"
                style={{width: 80, height: 80}}
                ref={node2Ref}
              />
            </>,
          );
        });

        const node1 = nullthrows(node1Ref.current);
        const node2 = nullthrows(node2Ref.current);

        const callOrder: Array<string> = [];
        const callbackA: ResizeObserverMockCallback = jest.fn(() =>
          callOrder.push('A'),
        );
        const callbackB: ResizeObserverMockCallback = jest.fn(() =>
          callOrder.push('B'),
        );
        let observerA: ResizeObserver;
        let observerB: ResizeObserver;

        Fantom.runTask(() => {
          // `observerA` is constructed first, but `observerB` calls
          // `observe()` (and so registers with the manager) first.
          // Cross-observer ordering is keyed off registration order, which
          // happens lazily at the first `observe()` call, not at
          // construction time — so B is expected to run before A.
          observerA = new ResizeObserver(callbackA);
          observerB = new ResizeObserver(callbackB);
          observerB.observe(node2);
          observerA.observe(node1);
        });

        expect(callOrder).toEqual(['B', 'A']);

        Fantom.runTask(() => {
          observerA.disconnect();
          observerB.disconnect();
        });
      });
    });

    describe('memory handling', () => {
      it('should not retain initial children of observed targets', () => {
        const root = Fantom.createRoot();
        observer = new ResizeObserver(() => {});

        const [getReferenceCount, ref] = createShadowNodeReferenceCountingRef();

        const observeRef: React.RefSetter<
          React.ElementRef<typeof View>,
        > = instance => {
          const element = nullthrows(instance);
          observer.observe(element);
          return () => {
            observer.unobserve(element);
          };
        };

        function Observe({children}: Readonly<{children?: React.Node}>) {
          return (
            <View style={{width: 100, height: 100}} ref={observeRef}>
              {children}
            </View>
          );
        }

        Fantom.runTask(() => {
          root.render(
            <Observe>
              <View ref={ref} />
            </Observe>,
          );
        });

        expect(getReferenceCount()).toBeGreaterThan(0);

        Fantom.runTask(() => {
          root.render(<Observe />);
        });

        expect(getReferenceCount()).toBe(0);
      });
    });
  });

  describe('native layout updates', () => {
    describe('when a native update leaves the observed box unchanged', () => {
      it('should not enqueue a wake when a native commit has no dirty observed family', () => {
        const nodeRef = createRef<HostInstance>();
        const root = Fantom.createRoot({
          viewportWidth: 100,
          viewportHeight: 80,
        });
        const callback = jest.fn();
        Fantom.runTask(() => {
          root.render(
            <View style={{width: 50, height: 40}}>
              <View style={{width: 50, height: 40}} ref={nodeRef} />
            </View>,
          );
        });
        const node = nullthrows(nodeRef.current);
        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);
          observer.observe(node);
        });
        NativeFantom.validateEmptyMessageQueue();

        Fantom.runOnUIThread(() => root.updateSurfaceConstraints(200, 160));
        NativeFantom.validateEmptyMessageQueue();
        expect(callback).toHaveBeenCalledTimes(1);
        Fantom.runTask(() => {
          const rect = node.getBoundingClientRect();
          expect([rect.x, rect.y, rect.width, rect.height]).toEqual([
            0, 0, 50, 40,
          ]);
        });
      });

      it('should not notify when only the observed target position changes', () => {
        const nodeRef = createRef<HostInstance>();
        const root = Fantom.createRoot({
          viewportWidth: 100,
          viewportHeight: 80,
        });
        const callback = jest.fn();
        Fantom.runTask(() => {
          root.render(
            <View
              style={{
                flex: 1,
                alignItems: 'flex-end',
                justifyContent: 'flex-end',
              }}>
              <View style={{width: 50, height: 40}} ref={nodeRef} />
            </View>,
          );
        });
        const node = nullthrows(nodeRef.current);
        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);
          observer.observe(node);
        });
        NativeFantom.validateEmptyMessageQueue();
        Fantom.runOnUIThread(() => root.updateSurfaceConstraints(200, 160));
        Fantom.runWorkLoop();
        expect(callback).toHaveBeenCalledTimes(1);
        Fantom.runTask(() => {
          const rect = node.getBoundingClientRect();
          expect([rect.x, rect.y, rect.width, rect.height]).toEqual([
            150, 120, 50, 40,
          ]);
        });
      });

      it('should not notify when a native padding change preserves the observed border box', () => {
        const nodeRef = createRef<HostInstance>();
        const root = Fantom.createRoot({
          viewportWidth: 100,
          viewportHeight: 80,
        });
        const callback = jest.fn();
        Fantom.runTask(() => {
          root.render(
            <View
              style={{width: 100, height: 60, padding: '10%'}}
              ref={nodeRef}
            />,
          );
        });
        const node = nullthrows(nodeRef.current);
        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);
          observer.observe(node, {box: 'border-box'});
        });
        NativeFantom.validateEmptyMessageQueue();
        Fantom.runOnUIThread(() => root.updateSurfaceConstraints(200, 160));
        Fantom.runWorkLoop();
        expect(callback).toHaveBeenCalledTimes(1);
      });
    });

    it('should wake when a native padding change resizes the observed content box', () => {
      const nodeRef = createRef<HostInstance>();
      const root = Fantom.createRoot({viewportWidth: 100, viewportHeight: 80});
      const widths: Array<number> = [];
      Fantom.runTask(() => {
        root.render(
          <View
            style={{width: 100, height: 60, padding: '10%'}}
            ref={nodeRef}
          />,
        );
      });
      const node = nullthrows(nodeRef.current);
      Fantom.runTask(() => {
        observer = new ResizeObserver(entries =>
          widths.push(entries[0].contentRect.width),
        );
        observer.observe(node);
      });
      expect(widths).toEqual([80]);
      Fantom.runOnUIThread(() => root.updateSurfaceConstraints(200, 160));
      expect(widths).toEqual([80]);
      Fantom.runWorkLoop();
      expect(widths).toEqual([80, 60]);
    });

    it('should deliver a native resize without onLayout or an unrelated JS task', () => {
      const nodeRef = createRef<HostInstance>();
      const root = Fantom.createRoot({viewportWidth: 100, viewportHeight: 80});
      const sizes: Array<[number, number]> = [];

      Fantom.runTask(() => {
        root.render(
          <View style={{width: '100%', height: '100%'}} ref={nodeRef} />,
        );
      });
      const node = nullthrows(nodeRef.current);
      Fantom.runTask(() => {
        observer = new ResizeObserver(entries => {
          sizes.push([
            entries[0].contentRect.width,
            entries[0].contentRect.height,
          ]);
        });
        observer.observe(node);
      });

      Fantom.runOnUIThread(() => {
        root.updateSurfaceConstraints(200, 160);
      });
      expect(sizes).toEqual([[100, 80]]);
      Fantom.runWorkLoop();
      expect(sizes).toEqual([
        [100, 80],
        [200, 160],
      ]);
    });

    it('should dispatch ResizeObserver before onLayout for a native resize', () => {
      const nodeRef = createRef<HostInstance>();
      const root = Fantom.createRoot({viewportWidth: 100, viewportHeight: 80});
      const events: Array<string> = [];

      Fantom.runTask(() => {
        root.render(
          <View
            style={{width: '100%', height: '100%'}}
            ref={nodeRef}
            onLayout={event =>
              events.push(`layout:${event.nativeEvent.layout.width}`)
            }
          />,
        );
      });
      const node = nullthrows(nodeRef.current);
      Fantom.runTask(() => {
        observer = new ResizeObserver(entries => {
          events.push(`resize:${entries[0].contentRect.width}`);
        });
        observer.observe(node);
      });
      events.length = 0;

      Fantom.runOnUIThread(() => {
        root.updateSurfaceConstraints(200, 160);
      });
      expect(events).toEqual([]);
      Fantom.runWorkLoop();
      expect(events).toEqual(['resize:200', 'layout:200']);
    });

    it('should preserve an onLayout task queued before observation starts', () => {
      const nodeRef = createRef<HostInstance>();
      const root = Fantom.createRoot({viewportWidth: 100, viewportHeight: 80});
      const events: Array<string> = [];
      Fantom.runTask(() => {
        root.render(
          <View
            style={{width: '100%', height: '100%'}}
            ref={nodeRef}
            onLayout={event => {
              events.push(`layout:${event.nativeEvent.layout.width}`);
            }}
          />,
        );
      });
      events.length = 0;
      const node = nullthrows(nodeRef.current);

      Fantom.runOnUIThread(() => {
        root.updateSurfaceConstraints(200, 160);
      });
      // Register without flushing the already queued native event task.
      observer = new ResizeObserver(entries => {
        events.push(`resize:${entries[0].contentRect.width}`);
      });
      observer.observe(node);
      Fantom.runOnUIThread(() => {
        root.updateSurfaceConstraints(300, 240);
      });
      expect(events).toEqual([]);
      Fantom.runWorkLoop();
      // Events queued before observe() retain their place in the task queue.
      expect(events).toEqual(['layout:300', 'resize:300']);
    });

    it('should coalesce native resizes before dispatching onLayout', () => {
      const nodeRef = createRef<HostInstance>();
      const root = Fantom.createRoot({viewportWidth: 100, viewportHeight: 80});
      const events: Array<string> = [];

      Fantom.runTask(() => {
        root.render(
          <View
            style={{width: '100%', height: '100%'}}
            ref={nodeRef}
            onLayout={event =>
              events.push(`layout:${event.nativeEvent.layout.width}`)
            }
          />,
        );
      });
      const node = nullthrows(nodeRef.current);
      Fantom.runTask(() => {
        observer = new ResizeObserver(entries => {
          events.push(`resize:${entries[0].contentRect.width}`);
        });
        observer.observe(node);
      });
      events.length = 0;

      Fantom.runOnUIThread(() => {
        root.updateSurfaceConstraints(200, 160);
        root.updateSurfaceConstraints(300, 240);
      });
      expect(events).toEqual([]);
      Fantom.runWorkLoop();
      expect(events).toEqual(['resize:300', 'layout:300']);
    });

    it('should not schedule a resize notification for an unobserved surface', () => {
      const observedRef = createRef<HostInstance>();
      const observedRoot = Fantom.createRoot();
      const otherRoot = Fantom.createRoot();
      const callback = jest.fn();

      Fantom.runTask(() => {
        observedRoot.render(<View ref={observedRef} />);
        otherRoot.render(<View style={{width: '100%', height: '100%'}} />);
      });
      Fantom.runTask(() => {
        observer = new ResizeObserver(callback);
        observer.observe(nullthrows(observedRef.current));
      });
      expect(callback).toHaveBeenCalledTimes(1);
      NativeFantom.validateEmptyMessageQueue();

      Fantom.runOnUIThread(() => {
        otherRoot.updateSurfaceConstraints(200, 160);
      });
      NativeFantom.validateEmptyMessageQueue();
      expect(callback).toHaveBeenCalledTimes(1);
    });

    it('should handle reconnecting before a disconnected wake is drained', () => {
      const nodeRef = createRef<HostInstance>();
      const root = Fantom.createRoot({viewportWidth: 100, viewportHeight: 80});
      const firstCallback = jest.fn();
      const secondCallback = jest.fn();
      Fantom.runTask(() => {
        root.render(
          <View style={{width: '100%', height: '100%'}} ref={nodeRef} />,
        );
      });
      const node = nullthrows(nodeRef.current);
      Fantom.runTask(() => {
        observer = new ResizeObserver(firstCallback);
        observer.observe(node);
      });
      Fantom.runOnUIThread(() => {
        root.updateSurfaceConstraints(200, 160);
      });
      observer.disconnect();
      // Reconnect while the previous connection's wake is still queued.
      observer = new ResizeObserver(secondCallback);
      observer.observe(node);
      Fantom.runOnUIThread(() => {
        root.updateSurfaceConstraints(300, 240);
      });
      Fantom.runWorkLoop();
      expect(firstCallback).toHaveBeenCalledTimes(1);
      expect(secondCallback).toHaveBeenCalledTimes(1);
      expect(secondCallback.mock.lastCall[0][0].contentRect.width).toBe(300);
    });

    it('should discard a queued resize after disconnect and allow reconnecting', () => {
      const nodeRef = createRef<HostInstance>();
      const root = Fantom.createRoot({viewportWidth: 100, viewportHeight: 80});
      const sizes: Array<number> = [];

      Fantom.runTask(() => {
        root.render(
          <View style={{width: '100%', height: '100%'}} ref={nodeRef} />,
        );
      });
      const node = nullthrows(nodeRef.current);
      Fantom.runTask(() => {
        observer = new ResizeObserver(entries =>
          sizes.push(entries[0].contentRect.width),
        );
        observer.observe(node);
      });
      Fantom.runOnUIThread(() => {
        root.updateSurfaceConstraints(200, 160);
      });
      observer.disconnect();
      Fantom.runWorkLoop();
      expect(sizes).toEqual([100]);

      Fantom.runTask(() => observer.observe(node));
      expect(sizes).toEqual([100, 200]);
      Fantom.runOnUIThread(() => {
        root.updateSurfaceConstraints(300, 240);
      });
      Fantom.runWorkLoop();
      expect(sizes).toEqual([100, 200, 300]);
    });
  });

  describe('callback', () => {
    describe('delivery timing', () => {
      it('should report the committed size when observing from a ref callback', () => {
        const root = Fantom.createRoot();
        const sizes: Array<[number, number]> = [];
        Fantom.runTask(() => {
          observer = new ResizeObserver(entries => {
            const entry = entries[0];
            sizes.push([
              entry.contentRect.width,
              entry.target.getBoundingClientRect().width,
            ]);
          });
          root.render(
            <View
              style={{width: 100, height: 50}}
              ref={node => {
                if (node != null) {
                  observer.observe(node);
                }
              }}
            />,
          );
        });
        expect(sizes).toEqual([[100, 100]]);
      });

      it('should report the committed size when observing from a layout effect', () => {
        const root = Fantom.createRoot();
        const nodeRef = createRef<HostInstance>();
        const sizes: Array<[number, number]> = [];
        component Box(width: number) {
          useLayoutEffect(() => {
            const node = nullthrows(nodeRef.current);
            observer.observe(node);
            return () => observer.unobserve(node);
          }, []);
          return <View ref={nodeRef} style={{width, height: 50}} />;
        }
        Fantom.runTask(() => {
          observer = new ResizeObserver(entries => {
            const entry = entries[0];
            sizes.push([
              entry.contentRect.width,
              entry.target.getBoundingClientRect().width,
            ]);
          });
          root.render(<Box width={100} />);
        });
        expect(sizes).toEqual([[100, 100]]);
        Fantom.runTask(() => root.render(<Box width={200} />));
        expect(sizes).toEqual([
          [100, 100],
          [200, 200],
        ]);
      });

      it('should deliver observations before a task scheduled from the same tick', () => {
        const nodeRef = createRef<HostInstance>();
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<View style={{width: 100, height: 50}} ref={nodeRef} />);
        });

        const node = nullthrows(nodeRef.current);
        const events: Array<string> = [];
        const callback: ResizeObserverMockCallback = jest.fn(() => {
          events.push('callback');
        });

        // Observations are broadcast synchronously in the "update the rendering"
        // step of the tick that observed the target, so they run before any task
        // scheduled from that same tick. Asynchronous delivery inverts this.
        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);
          observer.observe(node);
          Fantom.scheduleTask(() => {
            events.push('task');
          });
        });

        expect(events).toEqual(['callback', 'task']);
      });

      it('should drain callback microtasks without requiring another task', () => {
        const nodeRef = createRef<HostInstance>();
        const root = Fantom.createRoot();
        const events: Array<string> = [];

        Fantom.runTask(() => {
          root.render(<View ref={nodeRef} style={{width: 100, height: 50}} />);
        });

        Fantom.runTask(() => {
          observer = new ResizeObserver(async () => {
            events.push('callback:start');
            queueMicrotask(() => {
              events.push('microtask');
              queueMicrotask(() => events.push('nested microtask'));
            });
            const reaction = Promise.resolve().then(() => {
              events.push('promise reaction');
            });
            events.push('callback:end');
            await Promise.resolve();
            events.push('await continuation');
            await reaction;
          });
          observer.observe(nullthrows(nodeRef.current));
        });

        expect(events).toEqual([
          'callback:start',
          'callback:end',
          'microtask',
          'promise reaction',
          'await continuation',
          'nested microtask',
        ]);
      });

      it('should not drain microtasks inside a synchronous measure callback', () => {
        const nodeRef = createRef<HostInstance>();
        const root = Fantom.createRoot();
        const events: Array<string> = [];
        Fantom.runTask(() => {
          root.render(<View ref={nodeRef} style={{width: 100, height: 50}} />);
        });

        Fantom.runTask(() => {
          events.push('task:start');
          queueMicrotask(() => events.push('task microtask'));
          nullthrows(nodeRef.current).measure(() => {
            events.push('measure callback');
            queueMicrotask(() => events.push('measure microtask'));
          });
          events.push('task:end');
        });

        expect(events).toEqual([
          'task:start',
          'measure callback',
          'task:end',
          'task microtask',
          'measure microtask',
        ]);
      });

      describe('when multiple observers are notified in the same broadcast', () => {
        const {createAdditionalObserver, disconnectAdditionalObservers} =
          trackAdditionalObservers();

        afterEach(disconnectAdditionalObservers);

        it('drains microtasks between callbacks', () => {
          const nodeRef = createRef<HostInstance>();
          const root = Fantom.createRoot();
          const events: Array<string> = [];

          Fantom.runTask(() => {
            root.render(
              <View ref={nodeRef} style={{width: 100, height: 50}} />,
            );
          });

          observer = new ResizeObserver(() => {
            events.push('first callback');
            queueMicrotask(() => events.push('microtask'));
            return Promise.resolve().then(() => {
              events.push('promise reaction');
            });
          });
          const secondObserver = createAdditionalObserver(() => {
            events.push('second callback');
          });

          Fantom.runTask(() => {
            const node = nullthrows(nodeRef.current);
            observer.observe(node);
            secondObserver.observe(node);
            Fantom.scheduleTask(() => {
              events.push('task');
            });
          });

          expect(events).toEqual([
            'first callback',
            'microtask',
            'promise reaction',
            'second callback',
            'task',
          ]);
        });

        it('should finish nested native callbacks and the current microtask before draining more jobs', () => {
          const nodeRef = createRef<HostInstance>();
          const root = Fantom.createRoot();
          const events: Array<string> = [];
          Fantom.runTask(() => {
            root.render(
              <View ref={nodeRef} style={{width: 100, height: 50}} />,
            );
          });
          const node = nullthrows(nodeRef.current);

          observer = new ResizeObserver(() => {
            events.push('observer:start');
            queueMicrotask(() => {
              events.push('first microtask:start');
              node.measure(() => {
                events.push('microtask measure callback');
                queueMicrotask(() => events.push('nested microtask'));
              });
              events.push('first microtask:end');
            });
            node.measure(() => {
              events.push('observer measure callback');
              queueMicrotask(() => events.push('second microtask'));
            });
            events.push('observer:end');
          });
          const secondObserver = createAdditionalObserver(() => {
            events.push('second observer');
          });

          Fantom.runTask(() => {
            observer.observe(node);
            secondObserver.observe(node);
          });
          expect(events).toEqual([
            'observer:start',
            'observer measure callback',
            'observer:end',
            'first microtask:start',
            'microtask measure callback',
            'first microtask:end',
            'second microtask',
            'nested microtask',
            'second observer',
          ]);
        });

        it('should let a microtask disconnect a later observer before its callback', () => {
          const nodeRef = createRef<HostInstance>();
          const root = Fantom.createRoot();
          const events: Array<string> = [];
          Fantom.runTask(() => {
            root.render(
              <View ref={nodeRef} style={{width: 100, height: 50}} />,
            );
          });

          observer = new ResizeObserver(() => {
            events.push('first observer');
            queueMicrotask(() => {
              events.push('disconnect');
              secondObserver.disconnect();
            });
          });
          const secondObserver = createAdditionalObserver(() => {
            events.push('second observer');
          });
          Fantom.runTask(() => {
            const node = nullthrows(nodeRef.current);
            observer.observe(node);
            secondObserver.observe(node);
          });
          expect(events).toEqual(['first observer', 'disconnect']);
        });

        it('should retain a later observer target across removal and garbage collection in a checkpoint', () => {
          const firstRef = createRef<HostInstance>();
          const removedRef = createRef<HostInstance>();
          const remainingRef = createRef<HostInstance>();
          const root = Fantom.createRoot();
          const events: Array<string> = [];
          Fantom.runTask(() => {
            root.render(
              <>
                <View
                  key="first"
                  ref={firstRef}
                  style={{width: 50, height: 10}}
                />
                <View
                  key="removed"
                  ref={removedRef}
                  style={{width: 70, height: 10}}
                />
                <View
                  key="remaining"
                  ref={remainingRef}
                  style={{width: 80, height: 10}}
                />
              </>,
            );
          });
          let removedTarget: ?HostInstance = nullthrows(removedRef.current);
          let weakTarget: ?WeakRef<HostInstance> = null;
          let deliveredTarget: ?HostInstance = null;
          observer = new ResizeObserver(entries => {
            if (entries[0].contentRect.width === 0) {
              events.push('first observer');
              secondObserver.unobserve(nullthrows(removedTarget));
              removedTarget = null;
              queueMicrotask(() => {
                global.gc();
                events.push('gc');
              });
            }
          });
          const secondObserver = createAdditionalObserver(entries => {
            if (entries[0].contentRect.width === 0) {
              events.push('second observer');
              expect(entries).toHaveLength(1);
              deliveredTarget = entries[0].target;
            }
          });

          Fantom.runTask(() => {
            weakTarget = new WeakRef(nullthrows(removedTarget));
            observer.observe(nullthrows(firstRef.current));
            secondObserver.observe(nullthrows(removedTarget));
            secondObserver.observe(nullthrows(remainingRef.current));
          });
          Fantom.runTask(() => {
            root.render(
              <View
                key="remaining"
                ref={remainingRef}
                style={{width: 80, height: 10}}
              />,
            );
          });
          expect(events).toEqual(['first observer', 'gc', 'second observer']);
          Fantom.runTask(() => {
            expect(deliveredTarget).toBe(
              nullthrows(nullthrows(weakTarget).deref()),
            );
          });
          expect(nullthrows(deliveredTarget).isConnected).toBe(false);
        });

        it('should retain fatal cleanup for an uncaught observer microtask error', () => {
          const nodeRef = createRef<HostInstance>();
          const root = Fantom.createRoot();
          const events: Array<string> = [];
          Fantom.runTask(() => {
            root.render(
              <View
                collapsable={false}
                ref={nodeRef}
                style={{width: 100, height: 50}}
              />,
            );
          });

          observer = new ResizeObserver(entries => {
            if (entries[0].contentRect.width === 200) {
              events.push('first observer');
              queueMicrotask(() => {
                events.push('throwing microtask');
                throw new Error('resize microtask failed');
              });
              queueMicrotask(() => events.push('later microtask'));
              Fantom.scheduleTask(() => {
                events.push('later task');
              });
            }
          });
          const secondObserver = createAdditionalObserver(entries => {
            if (entries[0].contentRect.width === 200) {
              events.push('second observer');
            }
          });

          Fantom.runTask(() => {
            const node = nullthrows(nodeRef.current);
            observer.observe(node);
            secondObserver.observe(node);
          });
          expect(() => {
            Fantom.runTask(() => {
              root.render(
                <View
                  collapsable={false}
                  ref={nodeRef}
                  style={{width: 200, height: 50}}
                />,
              );
            });
          }).toThrow('resize microtask failed');
          expect(events).toEqual(['first observer', 'throwing microtask']);
          expect(
            root
              .getRenderedOutput({
                includeLayoutMetrics: true,
                props: ['layoutMetrics-frame'],
              })
              .toJSX(),
          ).toEqual(
            <rn-view layoutMetrics-frame="{x:0,y:0,width:100,height:50}" />,
          );
        });
      });

      it('should run callback microtasks before mounting the reported resize', () => {
        const nodeRef = createRef<HostInstance>();
        const root = Fantom.createRoot();
        const events: Array<[string, React.Node]> = [];
        const readMountedOutput = () =>
          root
            .getRenderedOutput({
              includeLayoutMetrics: true,
              props: ['layoutMetrics-frame'],
            })
            .toJSX();

        Fantom.runTask(() => {
          root.render(
            <View
              collapsable={false}
              ref={nodeRef}
              style={{width: 100, height: 50}}
            />,
          );
        });
        Fantom.runTask(() => {
          observer = new ResizeObserver(entries => {
            if (entries[0].contentRect.width !== 200) {
              return;
            }
            events.push(['callback', readMountedOutput()]);
            queueMicrotask(() => {
              events.push(['microtask', readMountedOutput()]);
            });
            Fantom.scheduleTask(() => {
              events.push(['task', readMountedOutput()]);
            });
          });
          observer.observe(nullthrows(nodeRef.current));
        });

        Fantom.runTask(() => {
          root.render(
            <View
              collapsable={false}
              ref={nodeRef}
              style={{width: 200, height: 50}}
            />,
          );
        });

        // Fantom exposes mounting, not a physical display's paint boundary.
        expect(events).toEqual([
          [
            'callback',
            <rn-view layoutMetrics-frame="{x:0,y:0,width:100,height:50}" />,
          ],
          [
            'microtask',
            <rn-view layoutMetrics-frame="{x:0,y:0,width:100,height:50}" />,
          ],
          [
            'task',
            <rn-view layoutMetrics-frame="{x:0,y:0,width:200,height:50}" />,
          ],
        ]);
        expect(readMountedOutput()).toEqual(
          <rn-view layoutMetrics-frame="{x:0,y:0,width:200,height:50}" />,
        );
      });

      it('should gather a deeper target observed in a microtask before the next task', () => {
        const parentRef = createRef<HostInstance>();
        const childRef = createRef<HostInstance>();
        const root = Fantom.createRoot();
        const events: Array<string> = [];

        Fantom.runTask(() => {
          root.render(
            <View ref={parentRef} style={{width: 100, height: 50}}>
              <View ref={childRef} style={{width: 80, height: 40}} />
            </View>,
          );
        });

        Fantom.runTask(() => {
          const parent = nullthrows(parentRef.current);
          const child = nullthrows(childRef.current);
          observer = new ResizeObserver(entries => {
            if (entries[0].target === parent) {
              events.push('parent callback');
              queueMicrotask(() => {
                events.push('microtask');
                observer.observe(child);
              });
            } else {
              events.push('child callback');
            }
          });
          observer.observe(parent);
          Fantom.scheduleTask(() => {
            events.push('task');
          });
        });

        expect(events).toEqual([
          'parent callback',
          'microtask',
          'child callback',
          'task',
        ]);
      });

      it('should let a callback read the committed layout it is reporting on', () => {
        const nodeRef = createRef<HostInstance>();
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(
            <View
              key="target"
              style={{width: 100, height: 50}}
              ref={nodeRef}
            />,
          );
        });

        const node = nullthrows(nodeRef.current);
        const observed: Array<string> = [];
        const callback: ResizeObserverMockCallback = jest.fn(entries => {
          observed.push(
            `${entries[0].contentRect.width}:${node.getBoundingClientRect().width}`,
          );
        });

        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);
          observer.observe(node);
        });

        Fantom.runTask(() => {
          root.render(
            <View
              key="target"
              style={{width: 200, height: 50}}
              ref={nodeRef}
            />,
          );
        });

        // The callback now runs earlier in the tick than the mounting step, so
        // its layout reads must still resolve to the commit it reports on.
        expect(observed).toEqual(['100:100', '200:200']);
      });

      describe('updates from the callback', () => {
        function renderBoxReactingToResize(
          updateChild: (update: () => void) => void,
        ): {
          root: Fantom.Root,
          resizeAndGetMountedLogsAfterPaint: () => ReadonlyArray<string>,
        } {
          const root = Fantom.createRoot();
          const nodeRef = createRef<HostInstance>();
          let setShowChild: (showChild: boolean) => void = () => {};

          component Box(width: number) {
            const [showChild, _setShowChild] = useState(false);
            setShowChild = _setShowChild;
            return (
              <View ref={nodeRef} nativeID="box" style={{width, height: 50}}>
                {showChild ? <View nativeID="child" /> : null}
              </View>
            );
          }

          Fantom.runTask(() => {
            root.render(<Box width={100} />);
          });

          let logsAfterPaint: ?ReadonlyArray<string> = null;
          Fantom.runTask(() => {
            observer = new ResizeObserver(entries => {
              if (entries[0].contentRect.width !== 200) {
                return;
              }
              // Scheduled before the update, so it runs right after the paint
              // for this layout pass (and before any React task it schedules).
              Fantom.scheduleTask(() => {
                logsAfterPaint = root.takeMountingManagerLogs();
              });
              updateChild(() => setShowChild(true));
            });
            observer.observe(nullthrows(nodeRef.current));
          });
          root.takeMountingManagerLogs();

          return {
            root,
            resizeAndGetMountedLogsAfterPaint: () => {
              Fantom.runTask(() => {
                root.render(<Box width={200} />);
              });
              return nullthrows(logsAfterPaint);
            },
          };
        }

        it('should paint updates flushed with flushSync in the same layout pass', () => {
          const {root, resizeAndGetMountedLogsAfterPaint} =
            renderBoxReactingToResize(update => nullthrows(flushSync)(update));

          const logsAfterPaint = resizeAndGetMountedLogsAfterPaint();

          expect(logsAfterPaint).toContain(
            'Create {type: "View", nativeID: "child"}',
          );
          expect(root.takeMountingManagerLogs()).toEqual([]);
        });

        it('should paint updates not flushed with flushSync in a later layout pass', () => {
          const {root, resizeAndGetMountedLogsAfterPaint} =
            renderBoxReactingToResize(update => update());

          const logsAfterPaint = resizeAndGetMountedLogsAfterPaint();

          expect(logsAfterPaint).not.toContain(
            'Create {type: "View", nativeID: "child"}',
          );
          expect(root.takeMountingManagerLogs()).toContain(
            'Create {type: "View", nativeID: "child"}',
          );
        });
      });
    });

    describe('callback error handling', () => {
      const {createAdditionalObserver, disconnectAdditionalObservers} =
        trackAdditionalObservers();
      const originalConsoleError = console.error;

      afterEach(() => {
        Object.defineProperty(console, 'error', {value: originalConsoleError});
        disconnectAdditionalObservers();
      });

      it('should not prevent other observers from receiving entries when a callback throws', () => {
        const nodeRef = createRef<HostInstance>();
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<View style={{width: 100, height: 50}} ref={nodeRef} />);
        });

        const node = nullthrows(nodeRef.current);
        const events: Array<string> = [];
        const error = new Error('observer 1 failed');
        const callback1: ResizeObserverMockCallback = jest.fn(() => {
          events.push('throwing observer');
          queueMicrotask(() => events.push('microtask'));
          throw error;
        });
        const callback2 = jest.fn(() => events.push('second observer'));

        const errorSpy = jest.fn();
        Object.defineProperty(console, 'error', {value: errorSpy});

        Fantom.runTask(() => {
          const observer1 = createAdditionalObserver(callback1);
          const observer2 = createAdditionalObserver(callback2);
          observer1.observe(node);
          observer2.observe(node);
        });

        expect(callback1).toHaveBeenCalledTimes(1);
        expect(callback2).toHaveBeenCalledTimes(1);
        expect(events).toEqual([
          'throwing observer',
          'microtask',
          'second observer',
        ]);
        expect(errorSpy).toHaveBeenCalledTimes(1);
        expect(errorSpy.mock.lastCall[0]).toBe(error);
      });

      it('should abort pending work when reporting an observer error throws', () => {
        const firstRef = createRef<HostInstance>();
        const childRef = createRef<HostInstance>();
        const secondRef = createRef<HostInstance>();
        const root = Fantom.createRoot();
        const events: Array<string> = [];

        component Boxes(width: number) {
          return (
            <>
              <View
                collapsable={false}
                ref={firstRef}
                style={{width, height: 50}}>
                <View
                  collapsable={false}
                  ref={childRef}
                  style={{width: 40, height: 20}}
                />
              </View>
              <View
                collapsable={false}
                ref={secondRef}
                style={{width, height: 50}}
              />
            </>
          );
        }

        Fantom.runTask(() => root.render(<Boxes width={100} />));
        const child = nullthrows(childRef.current);
        observer = new ResizeObserver(entries => {
          const entry = entries[0];
          if (entry.target === child) {
            events.push('child delivery');
            return;
          }
          if (entry.contentRect.width !== 200) {
            return;
          }
          events.push('first observer');
          queueMicrotask(() => {
            events.push('microtask');
            observer.observe(child);
          });
          Fantom.scheduleTask(() => {
            events.push('later task');
          });
          throw new Error('observer callback failed');
        });
        const secondObserver = createAdditionalObserver(entries => {
          if (entries[0].contentRect.width === 200) {
            events.push('second observer');
          }
        });
        Fantom.runTask(() => {
          observer.observe(nullthrows(firstRef.current));
          secondObserver.observe(nullthrows(secondRef.current));
        });
        Object.defineProperty(console, 'error', {
          value: () => {
            throw new Error('observer error reporter failed');
          },
        });

        expect(() => {
          Fantom.runTask(() => root.render(<Boxes width={200} />));
        }).toThrow('observer error reporter failed');
        expect(events).toEqual(['first observer']);
        expect(
          root
            .getRenderedOutput({
              includeLayoutMetrics: true,
              props: ['layoutMetrics-frame'],
            })
            .toJSON(),
        ).toEqual([
          {
            type: 'View',
            props: {'layoutMetrics-frame': '{x:0,y:0,width:100,height:50}'},
            children: [
              {
                type: 'View',
                props: {'layoutMetrics-frame': '{x:0,y:0,width:40,height:20}'},
                children: [],
              },
            ],
          },
          {
            type: 'View',
            props: {'layoutMetrics-frame': '{x:0,y:50,width:100,height:50}'},
            children: [],
          },
        ]);
      });

      it('should keep delivering later resizes to an observer whose callback always throws', () => {
        const nodeRef = createRef<HostInstance>();
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(
            <View
              key="target"
              style={{width: 100, height: 50}}
              ref={nodeRef}
            />,
          );
        });

        const node = nullthrows(nodeRef.current);
        const callback: ResizeObserverMockCallback = jest.fn(() => {
          throw new Error('observer failed');
        });

        const errorSpy = jest.fn();
        Object.defineProperty(console, 'error', {value: errorSpy});

        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);
          observer.observe(node);
        });
        expect(callback).toHaveBeenCalledTimes(1);

        // The callback now runs inside the observation pass, so a throw must
        // not wedge it (e.g. by leaving the re-entrancy guard set), which
        // would silently stop every later delivery instead of just this one.
        Fantom.runTask(() => {
          root.render(
            <View
              key="target"
              style={{width: 200, height: 50}}
              ref={nodeRef}
            />,
          );
        });
        expect(callback).toHaveBeenCalledTimes(2);

        Fantom.runTask(() => {
          root.render(
            <View
              key="target"
              style={{width: 300, height: 50}}
              ref={nodeRef}
            />,
          );
        });
        expect(callback).toHaveBeenCalledTimes(3);
        expect(errorSpy).toHaveBeenCalledTimes(3);
      });
    });

    describe('callback re-entrancy', () => {
      it('should allow an observer to disconnect itself from within its own callback without throwing, and not be re-notified afterwards', () => {
        const nodeRef = createRef<HostInstance>();
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<View style={{width: 100, height: 50}} ref={nodeRef} />);
        });

        const node = nullthrows(nodeRef.current);
        let selfObserver: ResizeObserver;
        const callback: ResizeObserverMockCallback = jest.fn(() => {
          selfObserver.disconnect();
        });

        Fantom.runTask(() => {
          selfObserver = new ResizeObserver(callback);
          selfObserver.observe(node);
        });
        expect(callback).toHaveBeenCalledTimes(1);

        expect(() => {
          Fantom.runTask(() => {
            root.render(
              <View style={{width: 200, height: 60}} ref={nodeRef} />,
            );
          });
        }).not.toThrow();

        // The observer disconnected itself during the initial delivery, so the
        // subsequent resize is never reported.
        expect(callback).toHaveBeenCalledTimes(1);
      });

      it("should drop a not-yet-invoked observer's entries without error when an earlier callback disconnects it in the same batch", () => {
        const node1Ref = createRef<HostInstance>();
        const node2Ref = createRef<HostInstance>();
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(
            <>
              <View
                key="node1"
                style={{width: 40, height: 40}}
                ref={node1Ref}
              />
              <View
                key="node2"
                style={{width: 80, height: 80}}
                ref={node2Ref}
              />
            </>,
          );
        });

        const node1 = nullthrows(node1Ref.current);
        const node2 = nullthrows(node2Ref.current);

        let observerA: ResizeObserver;
        let observerB: ResizeObserver;
        const callbackB = jest.fn();
        const callbackA: ResizeObserverMockCallback = jest.fn(() => {
          // A is invoked before B (per observe() order); disconnect B before
          // its own turn in this same delivery batch.
          observerB.disconnect();
        });

        expect(() => {
          Fantom.runTask(() => {
            observerA = new ResizeObserver(callbackA);
            observerB = new ResizeObserver(callbackB);
            observerA.observe(node1);
            observerB.observe(node2);
          });
        }).not.toThrow();

        expect(callbackA).toHaveBeenCalledTimes(1);
        // B's entries were already computed for this batch, but its
        // registration was removed before its turn — doNotifyResizeObservers
        // must skip it silently rather than throw or invoke a stale callback.
        expect(callbackB).not.toHaveBeenCalled();

        Fantom.runTask(() => {
          observerA.disconnect();
        });
      });

      it('should still deliver a batch to an observer whose other target an earlier callback unobserved', () => {
        const node1Ref = createRef<HostInstance>();
        const node2Ref = createRef<HostInstance>();
        const node3Ref = createRef<HostInstance>();
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(
            <>
              <View
                key="node1"
                style={{width: 40, height: 40}}
                ref={node1Ref}
              />
              <View
                key="node2"
                style={{width: 60, height: 60}}
                ref={node2Ref}
              />
              <View
                key="node3"
                style={{width: 80, height: 80}}
                ref={node3Ref}
              />
            </>,
          );
        });

        const node1 = nullthrows(node1Ref.current);
        const node2 = nullthrows(node2Ref.current);
        const node3 = nullthrows(node3Ref.current);

        let observerA: ResizeObserver;
        let observerB: ResizeObserver;
        const callbackB = jest.fn();
        // A runs before B (observe() order), so this mutates the manager's
        // observations while B's entries for this batch are still undelivered.
        // Unlike `disconnect()`, B keeps its registration here.
        const callbackA: ResizeObserverMockCallback = jest.fn(() => {
          observerB.unobserve(node2);
        });

        expect(() => {
          Fantom.runTask(() => {
            observerA = new ResizeObserver(callbackA);
            observerB = new ResizeObserver(callbackB);
            observerA.observe(node1);
            observerB.observe(node2);
            observerB.observe(node3);
          });
        }).not.toThrow();

        expect(callbackA).toHaveBeenCalledTimes(1);
        // The batch was snapshotted before any callback ran, so B still receives
        // the entry for the target that is no longer observed.
        expect(callbackB).toHaveBeenCalledTimes(1);
        const [entries] = callbackB.mock.lastCall;
        expect(entries.map(entry => entry.target)).toEqual([node2, node3]);

        // From the next tick on, the unobserve is in effect: only node3 reports.
        Fantom.runTask(() => {
          root.render(
            <>
              <View
                key="node1"
                style={{width: 40, height: 40}}
                ref={node1Ref}
              />
              <View
                key="node2"
                style={{width: 70, height: 60}}
                ref={node2Ref}
              />
              <View
                key="node3"
                style={{width: 90, height: 80}}
                ref={node3Ref}
              />
            </>,
          );
        });

        expect(callbackA).toHaveBeenCalledTimes(1);
        expect(callbackB).toHaveBeenCalledTimes(2);
        const [updateEntries] = callbackB.mock.lastCall;
        expect(updateEntries.map(entry => entry.target)).toEqual([node3]);

        Fantom.runTask(() => {
          observerA.disconnect();
          observerB.disconnect();
        });
      });

      it('should reconnect and keep observing after a callback disconnects the last remaining observer', () => {
        const nodeRef = createRef<HostInstance>();
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(
            <View
              key="target"
              style={{width: 100, height: 50}}
              ref={nodeRef}
            />,
          );
        });

        const node = nullthrows(nodeRef.current);
        let firstObserver: ResizeObserver;
        // Disconnecting the only observer tears down the whole native
        // connection (commit hook, event-loop delegate, notification callback)
        // while the notification invoking us is still on the stack.
        const firstCallback: ResizeObserverMockCallback = jest.fn(() => {
          firstObserver.disconnect();
        });

        expect(() => {
          Fantom.runTask(() => {
            firstObserver = new ResizeObserver(firstCallback);
            firstObserver.observe(node);
          });
        }).not.toThrow();
        expect(firstCallback).toHaveBeenCalledTimes(1);

        // A later observation must reconnect: the initial delivery *and*
        // subsequent resizes (which need the commit hook back) still work.
        const callback = jest.fn();
        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);
          observer.observe(node);
        });
        expect(callback).toHaveBeenCalledTimes(1);

        Fantom.runTask(() => {
          root.render(
            <View
              key="target"
              style={{width: 200, height: 50}}
              ref={nodeRef}
            />,
          );
        });

        expect(callback).toHaveBeenCalledTimes(2);
        expectEntrySizes(callback.mock.lastCall[0][0], {
          contentWidth: 200,
          contentHeight: 50,
          borderWidth: 200,
          borderHeight: 50,
        });
        expect(firstCallback).toHaveBeenCalledTimes(1);
      });

      it('should deliver a deeper target observed from within the same observer callback on a follow-up loop round, without re-delivering the first target', () => {
        const nodeARef = createRef<HostInstance>();
        const nodeBRef = createRef<HostInstance>();
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(
            <View key="a" style={{width: 100, height: 50}} ref={nodeARef}>
              <View key="b" style={{width: 80, height: 40}} ref={nodeBRef} />
            </View>,
          );
        });

        const nodeA = nullthrows(nodeARef.current);
        const nodeB = nullthrows(nodeBRef.current);

        // Re-enters `observe()` on the very observer being notified. Re-observing
        // an already-observed target with the same box is a no-op, so this
        // settles after a single follow-up loop round instead of looping.
        const callback: ResizeObserverMockCallback = jest.fn(() => {
          observer.observe(nodeB);
        });

        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);
          observer.observe(nodeA);
        });

        expect(callback).toHaveBeenCalledTimes(2);
        const [firstEntries] = callback.mock.calls[0];
        expect(firstEntries.map(entry => entry.target)).toEqual([nodeA]);
        // The follow-up loop round reports only the newly observed target: nodeA
        // was already delivered and did not change.
        const [secondEntries] = callback.mock.calls[1];
        expect(secondEntries.map(entry => entry.target)).toEqual([nodeB]);
      });
    });

    describe('resize loop error', () => {
      let originalConsoleError;
      let consoleErrorMock;

      // Fantom's mock functions have no `mockClear`, so "clearing" installs a
      // fresh mock.
      function resetConsoleErrorMock() {
        consoleErrorMock = jest.fn();
        // $FlowExpectedError[cannot-write]
        console.error = consoleErrorMock;
      }

      beforeEach(() => {
        originalConsoleError = console.error;
        resetConsoleErrorMock();
      });

      afterEach(() => {
        // $FlowExpectedError[cannot-write]
        console.error = originalConsoleError;
      });

      function expectNoResizeLoopError() {
        expect(consoleErrorMock).not.toHaveBeenCalled();
      }

      // A React update from a callback is not applied synchronously, so this
      // cascade resolves in a later tick rather than in a later loop round. The
      // loop rounds only apply to work that reaches native synchronously, such as
      // `observe()`.
      it('should report a loop error and deliver a shallower target observed from a callback on a later pass', () => {
        const nodeARef = createRef<HostInstance>();
        const nodeBRef = createRef<HostInstance>();
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(
            <View key="a" style={{width: 100, height: 50}} ref={nodeARef}>
              <View key="b" style={{width: 80, height: 40}} ref={nodeBRef} />
            </View>,
          );
        });

        const nodeA = nullthrows(nodeARef.current);
        const nodeB = nullthrows(nodeBRef.current);
        const callback: ResizeObserverMockCallback = jest.fn(() => {
          observer.observe(nodeA);
        });

        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);
          observer.observe(nodeB);
        });

        // Only the deeper target was delivered; the shallower one was skipped.
        expect(callback).toHaveBeenCalledTimes(1);
        expect(callback.mock.lastCall[0].map(entry => entry.target)).toEqual([
          nodeB,
        ]);
        expect(consoleErrorMock).toHaveBeenCalledTimes(1);
        expect(consoleErrorMock.mock.lastCall[0]).toBe(
          'ResizeObserver loop completed with undelivered notifications.',
        );

        resetConsoleErrorMock();

        // The skipped observation is retried on the next pass, where the depth is
        // back to 0, and settles without another error.
        Fantom.runTask(() => {});

        expect(callback).toHaveBeenCalledTimes(2);
        expect(callback.mock.lastCall[0].map(entry => entry.target)).toEqual([
          nodeA,
        ]);
        expectNoResizeLoopError();

        Fantom.runTask(() => {});

        expect(callback).toHaveBeenCalledTimes(2);
        expectNoResizeLoopError();
      });
    });

    describe('when a callback schedules React updates', () => {
      it('should process a state update scheduled from a callback in a separate task, after the callback returns', () => {
        const nodeRef = createRef<HostInstance>();
        const setWidthRef: {current: ?(v: number) => void} = {current: null};
        const events: Array<string> = [];
        const root = Fantom.createRoot();

        function Box() {
          const [width, setWidth] = React.useState(100);
          setWidthRef.current = setWidth;
          events.push(`render:${width}`);
          return <View style={{width, height: 50}} ref={nodeRef} />;
        }

        Fantom.runTask(() => {
          root.render(<Box />);
        });

        const node = nullthrows(nodeRef.current);

        const callback: ResizeObserverMockCallback = jest.fn(entries => {
          events.push(`callback:${entries[0].contentRect.width}`);
          const setWidth = setWidthRef.current;
          if (setWidth != null) {
            setWidth(200);
          }
          events.push('afterSetState');
          if (entries[0].contentRect.width === 100) {
            Fantom.scheduleTask(() => {
              events.push('task before React render');
            });
          }
        });

        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);
          observer.observe(node);
        });

        expect(callback).toHaveBeenCalledTimes(2);
        expect(callback.mock.calls[0][0][0].contentRect.width).toBe(100);

        Fantom.runTask(() => {});

        expect(callback).toHaveBeenCalledTimes(2);
        expect(callback.mock.calls[1][0][0].contentRect.width).toBe(200);

        expect(events.indexOf('callback:100')).toBeLessThan(
          events.indexOf('render:200'),
        );
        expect(events.indexOf('afterSetState')).toBeLessThan(
          events.indexOf('render:200'),
        );
        expect(events).toContain('task before React render');
        expect(events.indexOf('task before React render')).toBeLessThan(
          events.indexOf('render:200'),
        );
      });

      // Without `flushSync` the update is not visible to the callback that
      // scheduled it: the layout it can measure is still the one it was notified
      // about. This is the gap that prevents same-frame reactions.
      it('should not apply a state update before the callback that scheduled it returns', () => {
        const nodeRef = createRef<HostInstance>();
        const setWidthRef: {current: ?(v: number) => void} = {current: null};
        const root = Fantom.createRoot();
        let widthMeasuredAfterSetState = -1;

        function Box() {
          const [width, setWidth] = React.useState(100);
          setWidthRef.current = setWidth;
          return <View style={{width, height: 50}} ref={nodeRef} />;
        }

        Fantom.runTask(() => {
          root.render(<Box />);
        });

        const node = nullthrows(nodeRef.current);
        const callback: ResizeObserverMockCallback = jest.fn(() => {
          const setWidth = setWidthRef.current;
          if (setWidth != null && widthMeasuredAfterSetState === -1) {
            setWidth(200);
            widthMeasuredAfterSetState = node.getBoundingClientRect().width;
          }
        });

        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);
          observer.observe(node);
        });

        expect(widthMeasuredAfterSetState).toBe(100);
      });

      // React batches updates scheduled from a callback, so several `setState`
      // calls produce one re-render and therefore one follow-up observation.
      it('should batch multiple state updates from a single callback into one re-render', () => {
        const nodeRef = createRef<HostInstance>();
        const setSizeRef: {
          current: ?(v: {width: number, height: number}) => void,
        } = {
          current: null,
        };
        const root = Fantom.createRoot();
        let renderCount = 0;

        function Box() {
          const [size, setSize] = React.useState({width: 100, height: 50});
          setSizeRef.current = setSize;
          renderCount++;
          return <View style={size} ref={nodeRef} />;
        }

        Fantom.runTask(() => {
          root.render(<Box />);
        });

        const node = nullthrows(nodeRef.current);
        const callback: ResizeObserverMockCallback = jest.fn(() => {
          const setSize = setSizeRef.current;
          if (setSize != null && renderCount < 2) {
            setSize({width: 200, height: 50});
            setSize({width: 200, height: 80});
          }
        });

        const renderCountBeforeObserving = renderCount;
        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);
          observer.observe(node);
        });

        Fantom.runTask(() => {});

        // One extra render for both updates, and one extra delivery reporting the
        // final size.
        expect(renderCount).toBe(renderCountBeforeObserving + 1);
        expect(callback).toHaveBeenCalledTimes(2);
        expectEntrySizes(callback.mock.lastCall[0][0], {
          contentWidth: 200,
          contentHeight: 80,
          borderWidth: 200,
          borderHeight: 80,
        });
      });

      it('should batch state updates scheduled from different observer callbacks', () => {
        const nodeARef = createRef<HostInstance>();
        const nodeBRef = createRef<HostInstance>();
        const setWidthARef: {current: ?(v: number) => void} = {current: null};
        const setWidthBRef: {current: ?(v: number) => void} = {current: null};
        const root = Fantom.createRoot();
        let renderCount = 0;

        function Boxes() {
          const [widthA, setWidthA] = React.useState(100);
          const [widthB, setWidthB] = React.useState(80);
          setWidthARef.current = setWidthA;
          setWidthBRef.current = setWidthB;
          renderCount++;
          return (
            <>
              <View
                key="a"
                style={{width: widthA, height: 50}}
                ref={nodeARef}
              />
              <View
                key="b"
                style={{width: widthB, height: 40}}
                ref={nodeBRef}
              />
            </>
          );
        }

        Fantom.runTask(() => {
          root.render(<Boxes />);
        });

        const nodeA = nullthrows(nodeARef.current);
        const nodeB = nullthrows(nodeBRef.current);
        let scheduled = false;
        const callbackA: ResizeObserverMockCallback = jest.fn(() => {
          if (!scheduled) {
            setWidthARef.current?.(150);
          }
        });
        const callbackB: ResizeObserverMockCallback = jest.fn(() => {
          if (!scheduled) {
            setWidthBRef.current?.(120);
            scheduled = true;
          }
        });
        let observerA: ResizeObserver;
        let observerB: ResizeObserver;

        const renderCountBeforeObserving = renderCount;
        Fantom.runTask(() => {
          observerA = new ResizeObserver(callbackA);
          observerB = new ResizeObserver(callbackB);
          observerA.observe(nodeA);
          observerB.observe(nodeB);
        });

        Fantom.runTask(() => {});

        // Both callbacks schedule default-priority work before React renders.
        expect(renderCount).toBe(renderCountBeforeObserving + 1);
        expect(callbackA).toHaveBeenCalledTimes(2);
        expect(callbackB).toHaveBeenCalledTimes(2);

        Fantom.runTask(() => {
          observerA.disconnect();
          observerB.disconnect();
        });
      });
    });
    it('should deliver a deeper target resized from a callback once the update commits', () => {
      const nodeARef = createRef<HostInstance>();
      const nodeBRef = createRef<HostInstance>();
      const sizesRef = {a: 100, b: 80};
      const root = Fantom.createRoot();

      function Boxes() {
        return (
          <View key="a" style={{width: sizesRef.a, height: 50}} ref={nodeARef}>
            <View
              key="b"
              style={{width: sizesRef.b, height: 40}}
              ref={nodeBRef}
            />
          </View>
        );
      }

      Fantom.runTask(() => {
        root.render(<Boxes />);
      });

      const nodeA = nullthrows(nodeARef.current);
      const nodeB = nullthrows(nodeBRef.current);
      let resizedBInCallback = false;
      const callbackA: ResizeObserverMockCallback = jest.fn(() => {
        if (!resizedBInCallback) {
          resizedBInCallback = true;
          sizesRef.b = 120;
          root.render(<Boxes />);
        }
      });
      const callbackB = jest.fn();
      let observerA: ResizeObserver;
      let observerB: ResizeObserver;

      Fantom.runTask(() => {
        observerA = new ResizeObserver(callbackA);
        observerB = new ResizeObserver(callbackB);
        observerA.observe(nodeA);
        observerB.observe(nodeB);
      });

      expect(callbackA).toHaveBeenCalledTimes(1);
      expect(callbackB).toHaveBeenCalledTimes(2);

      Fantom.runTask(() => {
        sizesRef.a = 110;
        root.render(<Boxes />);
      });

      expect(callbackA).toHaveBeenCalledTimes(2);
      expect(callbackB).toHaveBeenCalledTimes(2);
      expect(callbackB.mock.lastCall[0][0].contentRect.width).toBe(120);

      Fantom.runTask(() => {
        observerA.disconnect();
        observerB.disconnect();
      });
    });

    it('should deliver the ancestor before the descendant it resizes in its callback', () => {
      const nodeARef = createRef<HostInstance>();
      const nodeBRef = createRef<HostInstance>();
      const sizesRef = {a: 100, b: 80};
      const root = Fantom.createRoot();
      const deliveryOrder: Array<string> = [];

      function Boxes() {
        return (
          <View key="a" style={{width: sizesRef.a, height: 50}} ref={nodeARef}>
            <View
              key="b"
              style={{width: sizesRef.b, height: 40}}
              ref={nodeBRef}
            />
          </View>
        );
      }

      Fantom.runTask(() => {
        root.render(<Boxes />);
      });

      const nodeA = nullthrows(nodeARef.current);
      const nodeB = nullthrows(nodeBRef.current);

      const callbackA: ResizeObserverMockCallback = jest.fn(() => {
        deliveryOrder.push('A');
        sizesRef.b = sizesRef.a - 10;
        root.render(<Boxes />);
      });
      const callbackB: ResizeObserverMockCallback = jest.fn(() => {
        deliveryOrder.push('B');
      });

      let observerA: ResizeObserver;
      let observerB: ResizeObserver;
      Fantom.runTask(() => {
        observerA = new ResizeObserver(callbackA);
        observerB = new ResizeObserver(callbackB);
        observerA.observe(nodeA);
        observerB.observe(nodeB);
      });

      deliveryOrder.length = 0;

      Fantom.runTask(() => {
        sizesRef.a = 110;
        root.render(<Boxes />);
      });

      expect(deliveryOrder).toEqual(['A', 'B']);
      expect(callbackB.mock.lastCall[0][0].contentRect.width).toBe(100);

      Fantom.runTask(() => {
        observerA.disconnect();
        observerB.disconnect();
      });
    });

    it('should settle an A/B resize feedback loop instead of spinning forever', () => {
      const nodeARef = createRef<HostInstance>();
      const nodeBRef = createRef<HostInstance>();
      const sizesRef = {a: 100, b: 80};
      const root = Fantom.createRoot();

      function Boxes() {
        return (
          <View key="a" style={{width: sizesRef.a, height: 50}} ref={nodeARef}>
            <View
              key="b"
              style={{width: sizesRef.b, height: 40}}
              ref={nodeBRef}
            />
          </View>
        );
      }

      Fantom.runTask(() => {
        root.render(<Boxes />);
      });

      const nodeA = nullthrows(nodeARef.current);
      const nodeB = nullthrows(nodeBRef.current);

      // Each callback grows the other target every time it is notified, with no
      // guard to stop the cycle. It settles only because the sizes converge on
      // the shared maximum, not because the test avoids the feedback.
      const callbackA: ResizeObserverMockCallback = jest.fn(() => {
        const target = Math.max(sizesRef.a, sizesRef.b);
        if (sizesRef.b < target) {
          sizesRef.b = target;
          root.render(<Boxes />);
        }
      });
      const callbackB: ResizeObserverMockCallback = jest.fn(() => {
        const target = Math.max(sizesRef.a, sizesRef.b);
        if (sizesRef.a < target) {
          sizesRef.a = target;
          root.render(<Boxes />);
        }
      });

      let observerA: ResizeObserver;
      let observerB: ResizeObserver;
      Fantom.runTask(() => {
        observerA = new ResizeObserver(callbackA);
        observerB = new ResizeObserver(callbackB);
        observerA.observe(nodeA);
        observerB.observe(nodeB);
      });

      expect(callbackA).toHaveBeenCalledTimes(1);
      expect(callbackB).toHaveBeenCalledTimes(2);

      Fantom.runTask(() => {
        sizesRef.a = 110;
        root.render(<Boxes />);
      });

      // A is notified once more for its own resize; B once more as it follows A
      // up to 110. Then neither side has anything left to change, so the cycle
      // ends with both boxes at 110 rather than growing forever.
      expect(callbackA).toHaveBeenCalledTimes(2);
      expect(callbackB).toHaveBeenCalledTimes(3);
      expect(sizesRef.a).toBe(110);
      expect(sizesRef.b).toBe(110);
      expect(callbackB.mock.lastCall[0][0].contentRect.width).toBe(110);

      Fantom.runTask(() => {
        observerA.disconnect();
        observerB.disconnect();
      });
    });
  });

  describe('unobserve', () => {
    it('should throw if `target` is not a `ReactNativeElement`', () => {
      observer = new ResizeObserver(() => {});
      expect(() => {
        // $FlowExpectedError[incompatible-type]
        observer.unobserve('something');
      }).toThrow(
        "Failed to execute 'unobserve' on 'ResizeObserver': parameter 1 is not of type 'ReactNativeElement'.",
      );
    });

    it('should ignore the call if `target` was not observed (not fail)', () => {
      const nodeRef = createRef<HostInstance>();
      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(<View style={{width: 10, height: 10}} ref={nodeRef} />);
      });

      const node = nullthrows(nodeRef.current);
      const callback = jest.fn();

      Fantom.runTask(() => {
        observer = new ResizeObserver(callback);
        observer.unobserve(node);
      });

      expect(callback).not.toHaveBeenCalled();
    });

    describe('when the target was observed', () => {
      it('stops observing an attached target', () => {
        const nodeRef = createRef<HostInstance>();
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(
            <View
              key="target"
              style={{width: 100, height: 50}}
              ref={nodeRef}
            />,
          );
        });

        const node = nullthrows(nodeRef.current);
        const callback = jest.fn();

        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);
          observer.observe(node);
        });
        expect(callback).toHaveBeenCalledTimes(1);

        Fantom.runTask(() => {
          observer.unobserve(node);
        });

        Fantom.runTask(() => {
          root.render(
            <View
              key="target"
              style={{width: 200, height: 50}}
              ref={nodeRef}
            />,
          );
        });

        expect(callback).toHaveBeenCalledTimes(1);
      });

      it('stops observing a detached target', () => {
        const nodeRef = createRef<HostInstance>();
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<View style={{width: 100, height: 50}} ref={nodeRef} />);
        });

        const node = nullthrows(nodeRef.current);
        const callback = jest.fn();

        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);
          observer.observe(node);
        });
        expect(callback).toHaveBeenCalledTimes(1);

        Fantom.runTask(() => {
          root.render(<></>);
        });
        expect(node.isConnected).toBe(false);
        // Removal from the tree delivers one final 0x0 observation (Web parity).
        expect(callback).toHaveBeenCalledTimes(2);

        Fantom.runTask(() => {
          expect(() => {
            observer.unobserve(node);
          }).not.toThrow();
        });
        // No further deliveries after unobserve.
        expect(callback).toHaveBeenCalledTimes(2);
      });
    });

    describe('when an entry is still pending', () => {
      it('should not report the initial state if the target is unobserved before it is delivered', () => {
        const nodeRef = createRef<HostInstance>();
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<View style={{width: 100, height: 50}} ref={nodeRef} />);
        });

        const node = nullthrows(nodeRef.current);
        const callback = jest.fn();

        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);
          observer.observe(node);
          observer.unobserve(node);
        });

        expect(callback).not.toHaveBeenCalled();
      });

      it('should not deliver a stale entry when the target is unobserved after being dirtied but before delivery', () => {
        const nodeRef = createRef<HostInstance>();
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(
            <View
              key="target"
              style={{width: 100, height: 50}}
              ref={nodeRef}
            />,
          );
        });

        const node = nullthrows(nodeRef.current);
        const callback = jest.fn();

        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);
          observer.observe(node);
        });
        expect(callback).toHaveBeenCalledTimes(1);

        // The commit inside this task dirties the target's family (recorded
        // as a raw pointer in `dirtyFamiliesBySurfaceId_`), and `unobserve`
        // runs before `runResizeObservations` drains that map at the end of
        // the event-loop tick. This must not crash and must not deliver a
        // second (stale) entry.
        Fantom.runTask(() => {
          root.render(
            <View
              key="target"
              style={{width: 200, height: 75}}
              ref={nodeRef}
            />,
          );
          observer.unobserve(node);
        });

        expect(callback).toHaveBeenCalledTimes(1);
      });
    });

    it('should stop only the observer that unobserved a shared target', () => {
      const nodeRef = createRef<HostInstance>();
      let observer1: ResizeObserver;
      let observer2: ResizeObserver;
      const callback1 = jest.fn();
      const callback2 = jest.fn();

      const root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(<View style={{width: 100, height: 50}} ref={nodeRef} />);
      });

      const node = nullthrows(nodeRef.current);

      Fantom.runTask(() => {
        observer1 = new ResizeObserver(callback1);
        observer2 = new ResizeObserver(callback2);
        observer1.observe(node);
        observer2.observe(node);
      });

      expect(callback1).toHaveBeenCalledTimes(1);
      expect(callback2).toHaveBeenCalledTimes(1);

      Fantom.runTask(() => {
        observer1.unobserve(node);
      });

      Fantom.runTask(() => {
        root.render(<View style={{width: 140, height: 50}} ref={nodeRef} />);
      });

      expect(callback1).toHaveBeenCalledTimes(1);
      expect(callback2).toHaveBeenCalledTimes(2);

      // Unobserving the last observer of the target must also be safe.
      Fantom.runTask(() => {
        observer2.unobserve(node);
      });

      Fantom.runTask(() => {
        root.render(<View style={{width: 180, height: 50}} ref={nodeRef} />);
      });

      expect(callback2).toHaveBeenCalledTimes(2);
    });
  });

  describe('disconnect', () => {
    it('should do nothing if no targets are observed (not fail)', () => {
      const callback = jest.fn();

      Fantom.runTask(() => {
        observer = new ResizeObserver(callback);
        observer.disconnect();
      });

      expect(callback).not.toHaveBeenCalled();
    });

    it('should stop observing all observed targets', () => {
      const node1Ref = createRef<HostInstance>();
      const node2Ref = createRef<HostInstance>();
      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(
          <>
            <View key="node1" style={{width: 50, height: 50}} ref={node1Ref} />
            <View
              key="node2"
              style={{width: 200, height: 200}}
              ref={node2Ref}
            />
          </>,
        );
      });

      const node1 = nullthrows(node1Ref.current);
      const node2 = nullthrows(node2Ref.current);
      const callback = jest.fn();

      Fantom.runTask(() => {
        observer = new ResizeObserver(callback);
        observer.observe(node1);
        observer.observe(node2);
      });
      expect(callback).toHaveBeenCalledTimes(1);

      Fantom.runTask(() => {
        observer.disconnect();
      });

      Fantom.runTask(() => {
        root.render(
          <>
            <View key="node1" style={{width: 60, height: 50}} ref={node1Ref} />
            <View
              key="node2"
              style={{width: 220, height: 200}}
              ref={node2Ref}
            />
          </>,
        );
      });

      expect(callback).toHaveBeenCalledTimes(1);
    });

    describe('when disconnecting before or after the initial delivery', () => {
      it('should not dispatch the initial observation when disconnecting in the same task', () => {
        const nodeRef = createRef<HostInstance>();
        const root = Fantom.createRoot();
        const callback = jest.fn();

        Fantom.runTask(() => {
          root.render(<View style={{width: 100, height: 50}} ref={nodeRef} />);
        });

        const node = nullthrows(nodeRef.current);

        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);
          observer.observe(node);
          observer.disconnect();
        });

        expect(callback).not.toHaveBeenCalled();

        Fantom.runTask(() => {});

        expect(callback).not.toHaveBeenCalled();
      });

      it('should not dispatch further entries when disconnecting in a later task', () => {
        const nodeRef = createRef<HostInstance>();
        const root = Fantom.createRoot();

        Fantom.runTask(() => {
          root.render(<View style={{width: 100, height: 50}} ref={nodeRef} />);
        });

        const node = nullthrows(nodeRef.current);
        const callback = jest.fn();

        Fantom.runTask(() => {
          observer = new ResizeObserver(callback);

          observer.observe(node);

          // Per spec, observations are broadcast synchronously in the "update the
          // rendering" step, so the initial observation is already delivered by
          // the time this task runs. There is no window in which a queued entry
          // can be cancelled from a separate task anymore.
          Fantom.scheduleTask(() => {
            expect(callback).toHaveBeenCalledTimes(1);

            observer.disconnect();
          });
        });

        expect(callback).toHaveBeenCalledTimes(1);

        // Nothing is delivered after disconnecting.
        Fantom.runTask(() => {
          root.render(<View style={{width: 200, height: 60}} ref={nodeRef} />);
        });

        expect(callback).toHaveBeenCalledTimes(1);
      });
    });

    it('should not throw when disconnecting after the target was detached', () => {
      const nodeRef = createRef<HostInstance>();
      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(<View style={{width: 100, height: 50}} ref={nodeRef} />);
      });

      const node = nullthrows(nodeRef.current);

      Fantom.runTask(() => {
        observer = new ResizeObserver(() => {});
        observer.observe(node);
      });

      Fantom.runTask(() => {
        root.render(<></>);
      });
      expect(node.isConnected).toBe(false);

      expect(() => {
        observer.disconnect();
      }).not.toThrow();
    });
  });

  describe('large observation sets', () => {
    it('preserves target order and hidden/removal deliveries for many siblings', () => {
      const root = Fantom.createRoot();
      const refs = Array.from({length: 64}, () => createRef<HostInstance>());
      const callback = jest.fn();
      const render = (hidden: boolean) => (
        <View style={{display: hidden ? 'none' : 'flex'}}>
          {refs.map((ref, index) => (
            <View key={index} ref={ref} style={{width: 100, height: 10}} />
          ))}
        </View>
      );
      Fantom.runTask(() => root.render(render(false)));
      const targets = refs.map(ref => nullthrows(ref.current)).reverse();
      Fantom.runTask(() => {
        observer = new ResizeObserver(callback);
        for (const target of targets) {
          observer.observe(target);
        }
      });
      const expectDelivery = (width: number) => {
        const [entries] = callback.mock.lastCall;
        expect(entries.map(entry => entry.target)).toEqual(targets);
        expect(
          entries.map(entry => entry.contentBoxSize[0].inlineSize),
        ).toEqual(targets.map(() => width));
      };
      expectDelivery(100);
      Fantom.runTask(() => root.render(render(true)));
      expectDelivery(0);
      Fantom.runTask(() => root.render(render(false)));
      expectDelivery(100);
      Fantom.runTask(() => root.render(<></>));
      expectDelivery(0);
      expect(callback).toHaveBeenCalledTimes(4);
      Fantom.runTask(() => {});
      expect(callback).toHaveBeenCalledTimes(4);
      observer.disconnect();
      root.destroy();
    });

    it('can disconnect and re-observe many targets inside the callback', () => {
      const root = Fantom.createRoot();
      const refs = Array.from({length: 64}, () => createRef<HostInstance>());
      Fantom.runTask(() => {
        root.render(
          <View>
            {refs.map((ref, index) => (
              <View key={index} ref={ref} style={{width: 100, height: 10}} />
            ))}
          </View>,
        );
      });
      const targets = refs.map(ref => nullthrows(ref.current));
      let deliveries = 0;
      Fantom.runTask(() => {
        observer = new ResizeObserver(entries => {
          deliveries++;
          expect(entries.map(entry => entry.target)).toEqual(targets);
          if (deliveries === 1) {
            observer.disconnect();
            for (const target of targets) {
              observer.observe(target);
            }
            // Same-depth observations are delivered in a later rendering tick.
            Fantom.scheduleTask(() => {});
          }
        });
        for (const target of targets) {
          observer.observe(target);
        }
      });
      expect(deliveries).toBe(2);
      Fantom.runTask(() => {});
      expect(deliveries).toBe(2);
      observer.disconnect();
      root.destroy();
    });

    it('disconnects all targets of the last observer and permits re-observation', () => {
      const root = Fantom.createRoot({viewportWidth: 200});
      const refs = Array.from({length: 64}, () => createRef<HostInstance>());
      const callback = jest.fn();
      Fantom.runTask(() => {
        root.render(
          <View>
            {refs.map((ref, index) => (
              <View key={index} ref={ref} style={{width: '50%', height: 10}} />
            ))}
          </View>,
        );
      });
      const targets = refs.map(ref => nullthrows(ref.current));
      Fantom.runTask(() => {
        observer = new ResizeObserver(callback);
        for (const target of targets) {
          observer.observe(target);
        }
      });
      expect(callback).toHaveBeenCalledTimes(1);
      Fantom.runTask(() => observer.disconnect());
      Fantom.runTask(() => root.updateSurfaceConstraints(400, 200));
      expect(callback).toHaveBeenCalledTimes(1);
      Fantom.runTask(() => {
        for (const target of targets) {
          observer.observe(target);
        }
      });
      expect(callback).toHaveBeenCalledTimes(2);
      const [entries] = callback.mock.lastCall;
      expect(entries.map(entry => entry.target)).toEqual(targets);
      expect(entries.map(entry => entry.contentBoxSize[0].inlineSize)).toEqual(
        targets.map(() => 200),
      );
      observer.disconnect();
      root.destroy();
    });
  });

  describe('surface teardown', () => {
    it('should stop delivering and not fail when the observed surface is stopped', () => {
      const nodeRef = createRef<HostInstance>();
      const root = Fantom.createRoot();
      const callback = jest.fn();

      Fantom.runTask(() => {
        root.render(<View style={{width: 100, height: 50}} ref={nodeRef} />);
      });

      const node = nullthrows(nodeRef.current);

      Fantom.runTask(() => {
        observer = new ResizeObserver(callback);
        observer.observe(node);
      });

      expect(callback).toHaveBeenCalledTimes(1);

      // Stopping the surface drops its observations in native. Nothing is
      // delivered for it afterwards, and later ticks must not fail.
      root.destroy();

      Fantom.runTask(() => {});

      expect(callback).toHaveBeenCalledTimes(1);

      // `unobserve`/`disconnect` after teardown must also be safe.
      Fantom.runTask(() => {
        observer.disconnect();
      });

      expect(callback).toHaveBeenCalledTimes(1);
    });
  });

  describe('ResizeObserverEntry', () => {
    it('should freeze size arrays and keep stable getter identities', () => {
      const nodeRef = createRef<HostInstance>();
      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(<View style={{width: 100, height: 50}} ref={nodeRef} />);
      });

      const node = nullthrows(nodeRef.current);
      const callback = jest.fn();

      Fantom.runTask(() => {
        observer = new ResizeObserver(callback);
        observer.observe(node);
      });

      const [entries] = callback.mock.lastCall;
      const entry = entries[0];

      expect(Object.isFrozen(entry.contentBoxSize)).toBe(true);
      expect(Object.isFrozen(entry.borderBoxSize)).toBe(true);
      expect(Object.isFrozen(entry.devicePixelContentBoxSize)).toBe(true);
      expect(entry.contentBoxSize).toBe(entry.contentBoxSize);
      expect(entry.borderBoxSize).toBe(entry.borderBoxSize);
      expect(entry.devicePixelContentBoxSize).toBe(
        entry.devicePixelContentBoxSize,
      );
      expect(entry.contentRect).toBe(entry.contentRect);
    });
  });

  describe('ResizeObserverEntry global constructor', () => {
    it('throws when called', () => {
      expect(
        () =>
          // The public stub throws regardless of arguments; the real class
          // requires two so Flow needs a suppression here.
          // $FlowExpectedError[incompatible-type]
          new ResizeObserverEntry(),
      ).toThrow(
        "Failed to construct 'ResizeObserverEntry': Illegal constructor",
      );
    });
  });

  describe('ResizeObserverSize global constructor', () => {
    it('throws when called', () => {
      expect(
        () =>
          // The public stub throws regardless of arguments; the real class
          // requires two so Flow needs a suppression here.
          // $FlowExpectedError[incompatible-type]
          new ResizeObserverSize(),
      ).toThrow(
        "Failed to construct 'ResizeObserverSize': Illegal constructor",
      );
    });
  });
});
