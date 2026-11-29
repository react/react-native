/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @fantom_flags enableSetNativePropsBatching:* enableFabricCommitBranching:*
 * @fantom_flags enableResizeObserverByDefault:true useSharedAnimatedBackend:true
 * @flow strict-local
 * @format
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import type ResizeObserverType from '../../../webapis/resizeobserver/ResizeObserver';
import type {Root} from '@react-native/fantom';
import type {HostInstance} from 'react-native';

import {getFabricUIManager} from '../../../../../Libraries/ReactNative/FabricUIManager';
import {getNativeElementReference} from '../../../webapis/dom/nodes/internals/NodeInternals';
import * as Fantom from '@react-native/fantom';
import nullthrows from 'nullthrows';
import * as React from 'react';
import {useLayoutEffect, useState} from 'react';
import {AccessibilityInfo, Animated, LayoutAnimation, View} from 'react-native';
import {
  ReactNativeFeatureFlags,
  getInternalInstanceHandleFromPublicInstance,
  getNodeFromPublicInstance,
} from 'react-native/react-private-interface';

declare const ResizeObserver: Class<ResizeObserverType>;

const UIManager = nullthrows(getFabricUIManager());

function renderSiblings(
  root: Root,
  refs: ReadonlyArray<React.RefSetter<HostInstance>>,
) {
  Fantom.runTask(() => {
    root.render(
      <View nativeID="parent">
        {refs.map((ref, index) => (
          <View key={index} nativeID={`child-${index}`} ref={ref} />
        ))}
      </View>,
    );
  });
}

describe('setNativeProps', () => {
  test('applies the props from every call in a task', () => {
    const root = Fantom.createRoot();
    const refs = [
      React.createRef<HostInstance>(),
      React.createRef<HostInstance>(),
      React.createRef<HostInstance>(),
    ];
    renderSiblings(root, refs);

    Fantom.runTask(() => {
      refs.forEach((ref, index) => {
        nullthrows(ref.current).setNativeProps({testID: `test-${index}`});
      });
    });

    expect(
      root.getRenderedOutput({props: ['nativeID', 'testID']}).toJSX(),
    ).toEqual(
      <rn-view nativeID="parent">
        <rn-view nativeID="child-0" testID="test-0" key="0" />
        <rn-view nativeID="child-1" testID="test-1" key="1" />
        <rn-view nativeID="child-2" testID="test-2" key="2" />
      </rn-view>,
    );
  });

  test('applies calls on one node in order', () => {
    const root = Fantom.createRoot();
    const ref = React.createRef<HostInstance>();
    renderSiblings(root, [ref]);

    Fantom.runTask(() => {
      const element = nullthrows(ref.current);
      element.setNativeProps({testID: 'first', accessibilityLabel: 'label'});
      element.setNativeProps({testID: 'second'});
    });

    expect(
      root.getRenderedOutput({props: ['testID', 'accessibilityLabel']}).toJSX(),
    ).toEqual(
      <rn-view>
        <rn-view testID="second" accessibilityLabel="label" />
      </rn-view>,
    );
  });

  test('applies only the props it sets', () => {
    const root = Fantom.createRoot();
    const ref = React.createRef<HostInstance>();
    const marginLeft = new Animated.Value(0);

    Fantom.runTask(() => {
      root.render(<Animated.View ref={ref} style={{marginLeft}} />);
    });
    Fantom.runTask(() => {
      nullthrows(ref.current).setNativeProps({style: {marginLeft: 0}});
    });

    // A native-driven animation changes the prop without `setNativeProps`.
    Fantom.runTask(() => {
      Animated.timing(marginLeft, {
        toValue: 100,
        duration: 200,
        useNativeDriver: true,
      }).start();
    });
    Fantom.unstable_produceFramesForDuration(100);

    Fantom.runTask(() => {
      nullthrows(ref.current).setNativeProps({testID: 'native'});
    });

    expect(
      root.getRenderedOutput({props: ['marginLeft', 'testID']}).toJSX(),
    ).toEqual(<rn-view marginLeft="50" testID="native" />);
    // The animation is left running: when it ends with commit branching on,
    // `AnimationBackend`'s end-of-animation commit fails an assertion.
  });

  describe('is visible to reads later in the task', () => {
    function renderHalfWidthChild(root: Root) {
      const parentRef = React.createRef<HostInstance>();
      const childRef = React.createRef<HostInstance>();
      Fantom.runTask(() => {
        root.render(
          <View
            nativeID="parent"
            ref={parentRef}
            style={{width: 100, height: 100}}>
            <View
              nativeID="child"
              ref={childRef}
              style={{width: 50, height: 100}}
            />
          </View>,
        );
      });
      return [nullthrows(parentRef.current), nullthrows(childRef.current)];
    }

    test('getBoundingClientRect', () => {
      const root = Fantom.createRoot();
      const [, child] = renderHalfWidthChild(root);

      let width: ?number = null;
      Fantom.runTask(() => {
        child.setNativeProps({style: {width: 100}});
        width = child.getBoundingClientRect().width;
      });

      expect(width).toBe(100);
    });

    // These read the tree through the Fabric UI manager directly, as the
    // inspector and legacy UIManager APIs do.
    test('findNodeAtPoint', () => {
      const root = Fantom.createRoot();
      const [parent, child] = renderHalfWidthChild(root);

      let hit = null;
      Fantom.runTask(() => {
        child.setNativeProps({style: {width: 100}});
        UIManager.findNodeAtPoint(
          nullthrows(getNodeFromPublicInstance(parent)),
          75,
          50,
          instanceHandle => {
            hit = instanceHandle;
          },
        );
      });

      expect(hit).toBe(getInternalInstanceHandleFromPublicInstance(child));
    });

    test('getRelativeLayoutMetrics', () => {
      const root = Fantom.createRoot();
      const [parent, child] = renderHalfWidthChild(root);

      let width: ?number = null;
      Fantom.runTask(() => {
        child.setNativeProps({style: {width: 100}});
        width = UIManager.getRelativeLayoutMetrics(
          nullthrows(getNodeFromPublicInstance(child)),
          nullthrows(getNodeFromPublicInstance(parent)),
        ).width;
      });

      expect(width).toBe(100);
    });
  });

  test('is visible to ResizeObserver in the same task', () => {
    const root = Fantom.createRoot();
    const ref = React.createRef<HostInstance>();
    const log: Array<string> = [];

    Fantom.runTask(() => {
      root.render(<View ref={ref} style={{width: 100, height: 100}} />);
    });
    Fantom.runTask(() => {
      new ResizeObserver(entries => {
        log.push(`observed ${entries[0].contentRect.width}`);
      }).observe(nullthrows(ref.current));
    });
    log.length = 0;

    Fantom.runTask(() => {
      Fantom.scheduleTask(() => {
        log.push('next task');
      });
      nullthrows(ref.current).setNativeProps({style: {width: 50}});
    });

    expect(log).toEqual(['observed 50', 'next task']);
  });

  describe('with a React update in the same event handler', () => {
    // A discrete event makes React commit in the same task as the handler,
    // which sets the label and calls `setNativeProps` on `ref`.
    function renderAndClick(
      {updateFirst}: {updateFirst: boolean},
      ref: {readonly current: ?HostInstance},
      renderChildren: (label: string) => React.Node,
    ) {
      const root = Fantom.createRoot();
      const containerRef = React.createRef<HostInstance>();

      function TestComponent() {
        const [label, setLabel] = useState('first');
        return (
          <View
            nativeID="parent"
            ref={containerRef}
            onClick={() => {
              if (updateFirst) {
                setLabel('second');
              }
              nullthrows(ref.current).setNativeProps({testID: 'native'});
              if (!updateFirst) {
                setLabel('second');
              }
            }}>
            {renderChildren(label)}
          </View>
        );
      }

      Fantom.runTask(() => {
        root.render(<TestComponent />);
      });
      Fantom.dispatchNativeEvent(nullthrows(containerRef.current), 'click');
      return root;
    }

    for (const updateFirst of [false, true]) {
      const order = updateFirst ? 'before' : 'after';
      test(`keeps the props when React updates another subtree ${order} the call`, () => {
        const ref = React.createRef<HostInstance>();
        const root = renderAndClick({updateFirst}, ref, label => [
          <View key="a" nativeID="a">
            <View nativeID="target" ref={ref} />
          </View>,
          <View key="b" nativeID="b">
            <View nativeID={`label-${label}`} />
          </View>,
        ]);

        expect(
          root.getRenderedOutput({props: ['nativeID', 'testID']}).toJSX(),
        ).toEqual(
          <rn-view nativeID="parent">
            <rn-view nativeID="a" key="0">
              <rn-view nativeID="target" testID="native" />
            </rn-view>
            <rn-view nativeID="b" key="1">
              <rn-view nativeID="label-second" />
            </rn-view>
          </rn-view>,
        );
      });

      test(`lets React override the props when it updates ${order} the call`, () => {
        const ref = React.createRef<HostInstance>();
        const root = renderAndClick({updateFirst}, ref, label => (
          <View nativeID="target" ref={ref} testID={label} />
        ));

        expect(
          root.getRenderedOutput({props: ['nativeID', 'testID']}).toJSX(),
        ).toEqual(
          <rn-view nativeID="parent">
            <rn-view nativeID="target" testID="second" />
          </rn-view>,
        );
      });
    }
  });

  test('applies the props from a task that throws, and later calls', () => {
    const root = Fantom.createRoot();
    const ref = React.createRef<HostInstance>();
    renderSiblings(root, [ref]);

    expect(() =>
      Fantom.runTask(() => {
        nullthrows(ref.current).setNativeProps({testID: 'before-throw'});
        throw new Error('Task error');
      }),
    ).toThrow('Task error');

    expect(root.getRenderedOutput({props: ['testID']}).toJSX()).toEqual(
      <rn-view>
        <rn-view testID="before-throw" />
      </rn-view>,
    );

    Fantom.runTask(() => {
      nullthrows(ref.current).setNativeProps({testID: 'next-task'});
    });

    expect(root.getRenderedOutput({props: ['testID']}).toJSX()).toEqual(
      <rn-view>
        <rn-view testID="next-task" />
      </rn-view>,
    );
  });

  test("doesn't commit a call on the root node", () => {
    const root = Fantom.createRoot({viewportWidth: 200, viewportHeight: 300});
    const ref = React.createRef<HostInstance>();
    Fantom.runTask(() => {
      root.render(<View ref={ref} style={{flex: 1}} />);
    });
    const element = nullthrows(ref.current);

    Fantom.runTask(() => {
      UIManager.setNativeProps(
        nullthrows(
          getNativeElementReference(
            nullthrows(element.ownerDocument).documentElement,
          ),
        ),
        {testID: 'root'},
      );
    });

    const {width, height} = element.getBoundingClientRect();
    expect([width, height]).toEqual([200, 300]);
  });

  test('commits before an accessibility event or layout animation', () => {
    const root = Fantom.createRoot();
    const ref = React.createRef<HostInstance>();
    renderSiblings(root, [ref]);
    const element = nullthrows(ref.current);
    const getRevision = Fantom.createShadowNodeRevisionGetter(element);
    const before = nullthrows(getRevision());

    const revisions: Array<?number> = [];
    Fantom.runTask(() => {
      element.setNativeProps({testID: 'first'});
      AccessibilityInfo.sendAccessibilityEvent(element, 'focus');
      revisions.push(getRevision());

      element.setNativeProps({testID: 'second'});
      LayoutAnimation.configureNext(LayoutAnimation.Presets.easeInEaseOut);
      revisions.push(getRevision());
    });

    expect(revisions).toEqual([before + 1, before + 2]);
  });

  test('commits calls from a ResizeObserver callback that disconnects', () => {
    const root = Fantom.createRoot();
    const observedRef = React.createRef<HostInstance>();
    const targetRef = React.createRef<HostInstance>();
    Fantom.runTask(() => {
      root.render(
        <>
          <View
            nativeID="observed"
            ref={observedRef}
            style={{width: 50, height: 50}}
          />
          <View nativeID="target" ref={targetRef} />
        </>,
      );
    });
    const target = nullthrows(targetRef.current);
    const getRevision = Fantom.createShadowNodeRevisionGetter(target);
    const before = nullthrows(getRevision());

    let revision: ?number = null;
    Fantom.runTask(() => {
      const observer: ResizeObserverType = new ResizeObserver(() => {
        target.setNativeProps({testID: 'native'});
        observer.disconnect();
        Fantom.scheduleTask(() => {
          revision = getRevision();
        });
      });
      observer.observe(nullthrows(observedRef.current));
    });

    expect(revision).toBe(before + 1);
  });

  if (ReactNativeFeatureFlags.enableSetNativePropsBatching()) {
    describe('when `enableSetNativePropsBatching` is on', () => {
      test('clones each node once per task', () => {
        const root = Fantom.createRoot();
        const refs = [
          React.createRef<HostInstance>(),
          React.createRef<HostInstance>(),
        ];
        renderSiblings(root, refs);
        const getRevision = Fantom.createShadowNodeRevisionGetter(
          nullthrows(refs[0].current),
        );
        const before = nullthrows(getRevision());

        Fantom.runTask(() => {
          for (const ref of refs) {
            nullthrows(ref.current).setNativeProps({testID: 'native'});
          }
        });

        // A commit per call would clone the first node again, as a sibling of
        // the second.
        expect(getRevision()).toBe(before + 1);
      });

      // With the flag off, these reads see the tree from the task's first read
      // or React commit.
      test('is visible to reads after an earlier read in the task', () => {
        const root = Fantom.createRoot();
        const ref = React.createRef<HostInstance>();
        Fantom.runTask(() => {
          root.render(<View ref={ref} style={{width: 50, height: 100}} />);
        });
        const element = nullthrows(ref.current);

        let width: ?number = null;
        Fantom.runTask(() => {
          element.getBoundingClientRect();
          element.setNativeProps({style: {width: 100}});
          width = element.getBoundingClientRect().width;
        });

        expect(width).toBe(100);
      });

      test('is visible to reads in a layout effect', () => {
        const root = Fantom.createRoot();
        const ref = React.createRef<HostInstance>();
        const widths: Array<number> = [];

        function TestComponent({width}: {width: number}) {
          useLayoutEffect(() => {
            const element = nullthrows(ref.current);
            element.setNativeProps({style: {width}});
            widths.push(element.getBoundingClientRect().width);
          }, [width]);
          return (
            <View
              nativeID="target"
              ref={ref}
              style={{width: 50, height: 100}}
              testID={`width-${width}`}
            />
          );
        }

        Fantom.runTask(() => {
          root.render(<TestComponent width={70} />);
        });
        Fantom.runTask(() => {
          root.render(<TestComponent width={100} />);
        });

        expect(widths).toEqual([70, 100]);
        expect(
          root.getRenderedOutput({props: ['nativeID', 'width']}).toJSX(),
        ).toEqual(<rn-view nativeID="target" width="100" />);
      });

      // With the flag off, the inner observer misses the change.
      test("is visible to ResizeObserver from another observer's callback", () => {
        const root = Fantom.createRoot();
        const outerRef = React.createRef<HostInstance>();
        const innerRef = React.createRef<HostInstance>();
        Fantom.runTask(() => {
          root.render(
            <View ref={outerRef} style={{width: 100, height: 100}}>
              <View ref={innerRef} style={{width: 50, height: 50}} />
            </View>,
          );
        });
        const inner = nullthrows(innerRef.current);
        const log: Array<string> = [];
        Fantom.runTask(() => {
          new ResizeObserver(entries => {
            log.push(`inner ${entries[0].contentRect.width}`);
          }).observe(inner);
        });
        log.length = 0;

        Fantom.runTask(() => {
          new ResizeObserver(() => {
            log.push('outer');
            Fantom.scheduleTask(() => {
              log.push('next task');
            });
            inner.setNativeProps({style: {width: 100}});
          }).observe(nullthrows(outerRef.current));
        });

        expect(log).toEqual(['outer', 'inner 100', 'next task']);
      });
    });
  }
});
