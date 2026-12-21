/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @fantom_flags enableIntersectionObserverByDefault:true
 * @flow strict-local
 * @format
 * @oncall react_native
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import type {HostInstance} from 'react-native';

import * as Fantom from '@react-native/fantom';
import nullthrows from 'nullthrows';
import * as React from 'react';
import {Fragment, createRef, useEffect, useRef} from 'react';
import {Text, View} from 'react-native';

describe('Fragment Refs', () => {
  describe('observers', () => {
    it('attaches intersection observers to children', () => {
      let logs: Array<string> = [];
      const root = Fantom.createRoot({
        viewportHeight: 1000,
        viewportWidth: 1000,
      });
      const observer = new IntersectionObserver(entries => {
        entries.forEach(entry => {
          if (entry.isIntersecting) {
            logs.push(`show:${entry.target.id}`);
          } else {
            logs.push(`hide:${entry.target.id}`);
          }
        });
      });
      function Test({showB}: {showB: boolean}) {
        const fragmentRef = useRef<null | React.FragmentInstance>(null);
        useEffect(() => {
          const fragmentInstance = nullthrows(fragmentRef.current);
          fragmentInstance.observeUsing(observer);
          return () => {
            fragmentInstance.unobserveUsing(observer);
          };
        }, []);
        return (
          <View nativeID="parent">
            <Fragment ref={fragmentRef}>
              <View style={{width: 100, height: 100}} nativeID="childA" />
              {showB && (
                <View style={{width: 100, height: 100}} nativeID="childB" />
              )}
            </Fragment>
          </View>
        );
      }

      Fantom.runTask(() => {
        root.render(<Test showB={false} />);
      });
      expect(logs).toEqual(['show:childA']);

      // Reveal child and expect it to be observed and intersecting
      logs = [];
      Fantom.runTask(() => {
        root.render(<Test showB={true} />);
      });
      expect(logs).toEqual(['show:childB']);

      // Hide child and expect it to still be observed, no longer intersecting
      logs = [];
      Fantom.runTask(() => {
        root.render(<Test showB={false} />);
      });
      expect(logs).toEqual(['hide:childB']);
    });
  });

  describe('compareDocumentPosition', () => {
    function expectPosition(
      position: number,
      spec: {
        preceding: boolean,
        following: boolean,
        contains: boolean,
        containedBy: boolean,
        disconnected: boolean,
        implementationSpecific: boolean,
      },
    ) {
      const positionResult = {
        // eslint-disable-next-line no-bitwise
        following: (position & Node.DOCUMENT_POSITION_FOLLOWING) !== 0,
        // eslint-disable-next-line no-bitwise
        preceding: (position & Node.DOCUMENT_POSITION_PRECEDING) !== 0,
        // eslint-disable-next-line no-bitwise
        contains: (position & Node.DOCUMENT_POSITION_CONTAINS) !== 0,
        // eslint-disable-next-line no-bitwise
        containedBy: (position & Node.DOCUMENT_POSITION_CONTAINED_BY) !== 0,
        // eslint-disable-next-line no-bitwise
        disconnected: (position & Node.DOCUMENT_POSITION_DISCONNECTED) !== 0,
        implementationSpecific:
          // eslint-disable-next-line no-bitwise
          (position & Node.DOCUMENT_POSITION_IMPLEMENTATION_SPECIFIC) !== 0,
      };
      expect(positionResult).toEqual(spec);
    }

    it('returns the relationship between the fragment instance and a given node', () => {
      const fragmentRef = createRef<React.FragmentInstance>();
      const beforeRef = createRef<HostInstance>();
      const afterRef = createRef<HostInstance>();
      const middleChildRef = createRef<HostInstance>();
      const firstChildRef = createRef<HostInstance>();
      const lastChildRef = createRef<HostInstance>();
      const containerRef = createRef<HostInstance>();
      const disconnectedRef = createRef<HostInstance>();
      const root = Fantom.createRoot({});
      const disconnectedRoot = Fantom.createRoot({});

      function Test() {
        return (
          <View ref={containerRef} id="container">
            <View ref={beforeRef} id="before" />
            <Fragment ref={fragmentRef}>
              <View ref={firstChildRef} id="first" />
              <View ref={middleChildRef} id="middle" />
              <View ref={lastChildRef} id="last" />
            </Fragment>
            <View ref={afterRef} id="after" />
          </View>
        );
      }

      Fantom.runTask(() => root.render(<Test />));

      const fragmentInstance = fragmentRef.current;
      if (fragmentInstance == null) {
        throw new Error('Expected fragment instance to be non-null');
      }

      // root node is preceding and contains the fragment
      expectPosition(
        fragmentInstance.compareDocumentPosition(
          nullthrows(containerRef.current).getRootNode(),
        ),
        {
          preceding: true,
          following: false,
          contains: true,
          containedBy: false,
          disconnected: false,
          implementationSpecific: false,
        },
      );

      // beforeRef is preceding the fragment
      expectPosition(
        fragmentInstance.compareDocumentPosition(nullthrows(beforeRef.current)),
        {
          preceding: true,
          following: false,
          contains: false,
          containedBy: false,
          disconnected: false,
          implementationSpecific: false,
        },
      );

      // afterRef is following the fragment
      expectPosition(
        fragmentInstance.compareDocumentPosition(nullthrows(afterRef.current)),
        {
          preceding: false,
          following: true,
          contains: false,
          containedBy: false,
          disconnected: false,
          implementationSpecific: false,
        },
      );

      // firstChildRef is contained by the fragment
      expectPosition(
        fragmentInstance.compareDocumentPosition(
          nullthrows(firstChildRef.current),
        ),
        {
          preceding: false,
          following: false,
          contains: false,
          containedBy: true,
          disconnected: false,
          implementationSpecific: false,
        },
      );

      // middleChildRef is contained by the fragment
      expectPosition(
        fragmentInstance.compareDocumentPosition(
          nullthrows(middleChildRef.current),
        ),
        {
          preceding: false,
          following: false,
          contains: false,
          containedBy: true,
          disconnected: false,
          implementationSpecific: false,
        },
      );

      // lastChildRef is contained by the fragment
      expectPosition(
        fragmentInstance.compareDocumentPosition(
          nullthrows(lastChildRef.current),
        ),
        {
          preceding: false,
          following: false,
          contains: false,
          containedBy: true,
          disconnected: false,
          implementationSpecific: false,
        },
      );

      // containerRef precedes and contains the fragment
      expectPosition(
        fragmentInstance.compareDocumentPosition(
          nullthrows(containerRef.current),
        ),
        {
          preceding: true,
          following: false,
          contains: true,
          containedBy: false,
          disconnected: false,
          implementationSpecific: false,
        },
      );

      Fantom.runTask(() =>
        disconnectedRoot.render(<View ref={disconnectedRef} />),
      );

      expectPosition(
        fragmentInstance.compareDocumentPosition(
          nullthrows(disconnectedRef.current),
        ),
        {
          preceding: false,
          following: false,
          contains: false,
          containedBy: false,
          disconnected: true,
          implementationSpecific: false,
        },
      );
    });

    it('handles fragment instances with one child', () => {
      const fragmentRef = createRef<React.FragmentInstance>();
      const beforeRef = createRef<HostInstance>();
      const afterRef = createRef<HostInstance>();
      const containerRef = createRef<HostInstance>();
      const onlyChildRef = createRef<HostInstance>();
      const disconnectedRef = createRef<HostInstance>();
      const root = Fantom.createRoot({});
      const disconnectedRoot = Fantom.createRoot({});

      function Test() {
        return (
          <View id="container" ref={containerRef}>
            <View id="innercontainer">
              <View ref={beforeRef} id="before" />
              <Fragment ref={fragmentRef}>
                <View ref={onlyChildRef} id="within" />
              </Fragment>
              <View id="after" ref={afterRef} />
            </View>
          </View>
        );
      }

      Fantom.runTask(() => root.render(<Test />));

      const fragmentInstance = fragmentRef.current;
      if (fragmentInstance == null) {
        throw new Error('Expected fragment instance to be non-null');
      }

      expectPosition(
        fragmentInstance.compareDocumentPosition(nullthrows(beforeRef.current)),
        {
          preceding: true,
          following: false,
          contains: false,
          containedBy: false,
          disconnected: false,
          implementationSpecific: false,
        },
      );
      expectPosition(
        fragmentInstance.compareDocumentPosition(nullthrows(afterRef.current)),
        {
          preceding: false,
          following: true,
          contains: false,
          containedBy: false,
          disconnected: false,
          implementationSpecific: false,
        },
      );
      expectPosition(
        fragmentInstance.compareDocumentPosition(
          nullthrows(onlyChildRef.current),
        ),
        {
          preceding: false,
          following: false,
          contains: false,
          containedBy: true,
          disconnected: false,
          implementationSpecific: false,
        },
      );
      expectPosition(
        fragmentInstance.compareDocumentPosition(
          nullthrows(containerRef.current),
        ),
        {
          preceding: true,
          following: false,
          contains: true,
          containedBy: false,
          disconnected: false,
          implementationSpecific: false,
        },
      );

      Fantom.runTask(() =>
        disconnectedRoot.render(<View ref={disconnectedRef} />),
      );

      expectPosition(
        fragmentInstance.compareDocumentPosition(
          nullthrows(disconnectedRef.current),
        ),
        {
          preceding: false,
          following: false,
          contains: false,
          containedBy: false,
          disconnected: true,
          implementationSpecific: false,
        },
      );
    });

    it('handles empty fragment instances', () => {
      const fragmentRef = createRef<React.FragmentInstance>();
      const beforeParentRef = createRef<HostInstance>();
      const beforeRef = createRef<HostInstance>();
      const afterRef = createRef<HostInstance>();
      const afterParentRef = createRef<HostInstance>();
      const containerRef = createRef<HostInstance>();
      const root = Fantom.createRoot({});

      function Test() {
        return (
          <>
            <View id="before-container" ref={beforeParentRef} />
            <View id="container" ref={containerRef}>
              <View id="before" ref={beforeRef} />
              <Fragment ref={fragmentRef} />
              <View id="after" ref={afterRef} />
            </View>
            <View id="after-container" ref={afterParentRef} />
          </>
        );
      }

      Fantom.runTask(() => root.render(<Test />));

      const fragmentInstance = fragmentRef.current;
      if (fragmentInstance == null) {
        throw new Error('Expected fragment instance to be non-null');
      }

      expectPosition(
        fragmentInstance.compareDocumentPosition(nullthrows(beforeRef.current)),
        {
          preceding: true,
          following: false,
          contains: false,
          containedBy: false,
          disconnected: false,
          implementationSpecific: true,
        },
      );
      expectPosition(
        fragmentInstance.compareDocumentPosition(
          nullthrows(beforeParentRef.current),
        ),
        {
          preceding: true,
          following: false,
          contains: false,
          containedBy: false,
          disconnected: false,
          implementationSpecific: true,
        },
      );
      expectPosition(
        fragmentInstance.compareDocumentPosition(nullthrows(afterRef.current)),
        {
          preceding: false,
          following: true,
          contains: false,
          containedBy: false,
          disconnected: false,
          implementationSpecific: true,
        },
      );
      expectPosition(
        fragmentInstance.compareDocumentPosition(
          nullthrows(afterParentRef.current),
        ),
        {
          preceding: false,
          following: true,
          contains: false,
          containedBy: false,
          disconnected: false,
          implementationSpecific: true,
        },
      );
      expectPosition(
        fragmentInstance.compareDocumentPosition(
          nullthrows(containerRef.current),
        ),
        {
          preceding: false,
          following: false,
          contains: true,
          containedBy: false,
          disconnected: false,
          implementationSpecific: true,
        },
      );
    });

    it('handles nested children', () => {
      const fragmentRef = createRef<React.FragmentInstance>();
      const nestedFragmentRef = createRef<React.FragmentInstance>();
      const childARef = createRef<HostInstance>();
      const childBRef = createRef<HostInstance>();
      const childCRef = createRef<HostInstance>();
      const root = Fantom.createRoot({});

      function Child() {
        return (
          <View ref={childCRef} id="C">
            <Text>C</Text>
          </View>
        );
      }

      function Test() {
        return (
          <View>
            <Fragment ref={fragmentRef}>
              <View ref={childARef} id="A">
                <Text>A</Text>
              </View>
              <Fragment ref={nestedFragmentRef}>
                <View ref={childBRef} id="B">
                  <Text>B</Text>
                </View>
              </Fragment>
              <Child />
            </Fragment>
          </View>
        );
      }

      Fantom.runTask(() => root.render(<Test />));

      const fragmentInstance = fragmentRef.current;
      if (fragmentInstance == null) {
        throw new Error('Expected fragment instance to be non-null');
      }

      expectPosition(
        fragmentInstance.compareDocumentPosition(nullthrows(childARef.current)),
        {
          preceding: false,
          following: false,
          contains: false,
          containedBy: true,
          disconnected: false,
          implementationSpecific: false,
        },
      );
      expectPosition(
        fragmentInstance.compareDocumentPosition(nullthrows(childBRef.current)),
        {
          preceding: false,
          following: false,
          contains: false,
          containedBy: true,
          disconnected: false,
          implementationSpecific: false,
        },
      );
      expectPosition(
        fragmentInstance.compareDocumentPosition(nullthrows(childCRef.current)),
        {
          preceding: false,
          following: false,
          contains: false,
          containedBy: true,
          disconnected: false,
          implementationSpecific: false,
        },
      );
    });

    it('returns disconnected for comparison with an unmounted fragment instance', () => {
      const fragmentRef = createRef<React.FragmentInstance>();
      const containerRef = createRef<HostInstance>();
      const root = Fantom.createRoot({});

      function Test({mount}: {mount: boolean}) {
        return (
          <View ref={containerRef}>
            {mount && (
              <Fragment ref={fragmentRef}>
                <View />
              </Fragment>
            )}
          </View>
        );
      }

      Fantom.runTask(() => root.render(<Test mount={true} />));

      const fragmentInstance = fragmentRef.current;
      if (fragmentInstance == null) {
        throw new Error('Expected fragment instance to be non-null');
      }

      expectPosition(
        fragmentInstance.compareDocumentPosition(
          nullthrows(containerRef.current),
        ),
        {
          preceding: true,
          following: false,
          contains: true,
          containedBy: false,
          disconnected: false,
          implementationSpecific: false,
        },
      );

      Fantom.runTask(() => {
        root.render(<Test mount={false} />);
      });

      expectPosition(
        fragmentInstance.compareDocumentPosition(
          nullthrows(containerRef.current),
        ),
        {
          preceding: false,
          following: false,
          contains: false,
          containedBy: false,
          disconnected: true,
          implementationSpecific: false,
        },
      );
    });

    it('compares a root-level Fragment', () => {
      const fragmentRef = createRef<React.FragmentInstance>();
      const emptyFragmentRef = createRef<React.FragmentInstance>();
      const childRef = createRef<HostInstance>();
      const siblingPrecedingRef = createRef<HostInstance>();
      const siblingFollowingRef = createRef<HostInstance>();
      const disconnectedRef = createRef<HostInstance>();
      const root = Fantom.createRoot({});
      const disconnectedRoot = Fantom.createRoot({});

      function Test() {
        return (
          <Fragment>
            <View ref={siblingPrecedingRef} />
            <Fragment ref={fragmentRef}>
              <View ref={childRef} />
            </Fragment>
            <Fragment ref={emptyFragmentRef} />
            <View ref={siblingFollowingRef} />
          </Fragment>
        );
      }

      function DisconnectedTest() {
        return <View ref={disconnectedRef} />;
      }

      Fantom.runTask(() => root.render(<Test />));

      Fantom.runTask(() => disconnectedRoot.render(<DisconnectedTest />));

      const fragmentInstance = fragmentRef.current;
      const emptyFragmentInstance = emptyFragmentRef.current;
      if (fragmentInstance == null) {
        throw new Error('Expected fragment instance to be non-null');
      }
      if (emptyFragmentInstance == null) {
        throw new Error('Expected fragment instance to be non-null');
      }

      expectPosition(
        fragmentInstance.compareDocumentPosition(nullthrows(childRef.current)),
        {
          preceding: false,
          following: false,
          contains: false,
          containedBy: true,
          disconnected: false,
          implementationSpecific: false,
        },
      );

      expectPosition(
        fragmentInstance.compareDocumentPosition(
          nullthrows(siblingPrecedingRef.current),
        ),
        {
          preceding: true,
          following: false,
          contains: false,
          containedBy: false,
          disconnected: false,
          implementationSpecific: false,
        },
      );

      expectPosition(
        fragmentInstance.compareDocumentPosition(
          nullthrows(siblingFollowingRef.current),
        ),
        {
          preceding: false,
          following: true,
          contains: false,
          containedBy: false,
          disconnected: false,
          implementationSpecific: false,
        },
      );

      expectPosition(
        emptyFragmentInstance.compareDocumentPosition(
          nullthrows(childRef.current),
        ),
        {
          preceding: true,
          following: false,
          contains: false,
          containedBy: false,
          disconnected: false,
          implementationSpecific: true,
        },
      );

      expectPosition(
        emptyFragmentInstance.compareDocumentPosition(
          nullthrows(siblingPrecedingRef.current),
        ),
        {
          preceding: true,
          following: false,
          contains: false,
          containedBy: false,
          disconnected: false,
          implementationSpecific: true,
        },
      );

      expectPosition(
        emptyFragmentInstance.compareDocumentPosition(
          nullthrows(siblingFollowingRef.current),
        ),
        {
          preceding: false,
          following: true,
          contains: false,
          containedBy: false,
          disconnected: false,
          implementationSpecific: true,
        },
      );

      expectPosition(
        fragmentInstance.compareDocumentPosition(
          nullthrows(disconnectedRef.current),
        ),
        {
          preceding: false,
          following: false,
          contains: false,
          containedBy: false,
          disconnected: true,
          implementationSpecific: false,
        },
      );

      expectPosition(
        emptyFragmentInstance.compareDocumentPosition(
          nullthrows(disconnectedRef.current),
        ),
        {
          preceding: false,
          following: false,
          contains: false,
          containedBy: false,
          disconnected: true,
          implementationSpecific: true,
        },
      );
    });
  });

  describe('getRootNode', () => {
    it('returns the root node of the parent', () => {
      const fragmentRef = createRef<React.FragmentInstance>();
      const childRef = createRef<HostInstance>();
      const root = Fantom.createRoot({});
      function Test() {
        return (
          <View>
            <React.Fragment ref={fragmentRef}>
              <View ref={childRef} />
            </React.Fragment>
          </View>
        );
      }

      Fantom.runTask(() => root.render(<Test />));

      const document = nullthrows(childRef.current).getRootNode();
      expect(nullthrows(fragmentRef.current).getRootNode()).toBe(document);
    });

    it('returns self when only the fragment was unmounted', () => {
      const fragmentRef = createRef<React.FragmentInstance>();
      const parentRef = createRef<HostInstance>();
      const root = Fantom.createRoot({});

      function Test({mounted}: {mounted: boolean}) {
        return (
          <View ref={parentRef} id="parent">
            {mounted && (
              <React.Fragment ref={fragmentRef}>
                <View />
              </React.Fragment>
            )}
          </View>
        );
      }

      Fantom.runTask(() => root.render(<Test mounted={true} />));
      expect(nullthrows(fragmentRef.current).getRootNode()).toBe(
        nullthrows(parentRef.current).getRootNode(),
      );
      const fragmentHandle = nullthrows(fragmentRef.current);
      Fantom.runTask(() => root.render(<Test mounted={false} />));
      expect(fragmentHandle.getRootNode()).toBe(fragmentHandle);
    });

    it('handles root level fragment', () => {
      const fragmentRef = createRef<React.FragmentInstance>();
      const childRef = createRef<HostInstance>();
      const root = Fantom.createRoot({});

      function Test() {
        return (
          <React.Fragment>
            <React.Fragment ref={fragmentRef} />
            <View ref={childRef} />
          </React.Fragment>
        );
      }

      Fantom.runTask(() => root.render(<Test />));
      const document = nullthrows(childRef.current).getRootNode();
      expect(nullthrows(fragmentRef.current).getRootNode()).toBe(document);
    });
  });

  describe('getClientRects', () => {
    it('returns the bounding client rects of all children', () => {
      const fragmentRef = createRef<React.FragmentInstance>();
      const childARef = createRef<HostInstance>();
      const childBRef = createRef<HostInstance>();
      const root = Fantom.createRoot({});

      function Test() {
        return (
          <React.Fragment ref={fragmentRef}>
            <View
              ref={childARef}
              style={{
                position: 'absolute',
                left: 5,
                top: 10,
                width: 50,
                height: 100,
              }}
            />
            <View
              ref={childBRef}
              style={{
                position: 'absolute',
                left: 50,
                top: 100,
                width: 500,
                height: 1000,
              }}
            />
            <Text
              style={{
                position: 'absolute',
                left: 100,
                top: 200,
                width: 10,
                height: 20,
              }}>
              Hello world
            </Text>
          </React.Fragment>
        );
      }

      Fantom.runTask(() => root.render(<Test />));
      const fragmentInstance = fragmentRef.current;
      if (fragmentInstance == null) {
        throw new Error('Fragment ref should be defined');
      }
      const clientRects = fragmentInstance.getClientRects();

      expect(
        Array.from(
          clientRects,
          ({left, top, right, bottom, width, height, x, y}) => ({
            left,
            top,
            right,
            bottom,
            width,
            height,
            x,
            y,
          }),
        ),
      ).toEqual([
        {
          left: 5,
          top: 10,
          right: 55,
          bottom: 110,
          width: 50,
          height: 100,
          x: 5,
          y: 10,
        },
        {
          left: 50,
          top: 100,
          right: 550,
          bottom: 1100,
          width: 500,
          height: 1000,
          x: 50,
          y: 100,
        },
        {
          left: 100,
          top: 200,
          right: 110,
          bottom: 220,
          width: 10,
          height: 20,
          x: 100,
          y: 200,
        },
      ]);
    });
  });

  describe('fragment child relationships', () => {
    it('relates the returned fragment instance to its rendered child', () => {
      const fragmentRef = createRef<React.FragmentInstance>();
      const childRef = createRef<HostInstance>();
      const root = Fantom.createRoot({});

      function Test() {
        return (
          <React.Fragment ref={fragmentRef}>
            <View ref={childRef} />
          </React.Fragment>
        );
      }

      Fantom.runTask(() => root.render(<Test />));

      const fragmentInstance = fragmentRef.current;
      if (fragmentInstance == null) {
        throw new Error('Expected fragment instance to be non-null');
      }

      expect(
        fragmentInstance.compareDocumentPosition(nullthrows(childRef.current)),
      ).toBe(Node.DOCUMENT_POSITION_CONTAINED_BY);
    });
  });
});
