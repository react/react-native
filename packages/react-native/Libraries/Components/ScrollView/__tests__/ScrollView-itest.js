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

import type {HostInstance} from 'react-native';

import useMergeRefs from '../../../Utilities/useMergeRefs';
import * as Fantom from '@react-native/fantom';
import nullthrows from 'nullthrows';
import * as React from 'react';
import {createRef} from 'react';
import {ScrollView, Text, View} from 'react-native';

describe('<ScrollView>', () => {
  describe('rendering', () => {
    it('renders its children', () => {
      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(
          <ScrollView>
            <View>
              <Text>Hello World!</Text>
            </View>
          </ScrollView>,
        );
      });

      expect(root.getRenderedOutput({props: []}).toJSX()).toEqual(
        <rn-scrollView>
          <rn-view>
            <rn-paragraph>Hello World!</rn-paragraph>
          </rn-view>
        </rn-scrollView>,
      );
    });

    it('returns persistentScrollbar to its default once the prop is removed', () => {
      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(<ScrollView persistentScrollbar={true} />);
      });

      expect(
        root.getRenderedOutput({props: ['persistentScrollbar']}).toJSX(),
      ).toEqual(
        <rn-scrollView persistentScrollbar="true">
          <rn-view />
        </rn-scrollView>,
      );

      Fantom.runTask(() => {
        root.render(<ScrollView />);
      });

      expect(
        root.getRenderedOutput({props: ['persistentScrollbar']}).toJSX(),
      ).toEqual(
        <rn-scrollView>
          <rn-view />
        </rn-scrollView>,
      );
    });
  });

  describe('web-style accessibility props', () => {
    it('maps aria-label to accessibilityLabel', () => {
      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(<ScrollView aria-label="Photos" />);
      });

      expect(
        root.getRenderedOutput({props: ['accessibilityLabel']}).toJSX(),
      ).toEqual(
        <rn-scrollView accessibilityLabel="Photos">
          <rn-view />
        </rn-scrollView>,
      );
    });

    it('maps id to nativeID', () => {
      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(<ScrollView id="feed" />);
      });

      expect(root.getRenderedOutput({props: ['nativeID']}).toJSX()).toEqual(
        <rn-scrollView nativeID="feed">
          <rn-view />
        </rn-scrollView>,
      );
    });

    it('maps aria-hidden to importantForAccessibility', () => {
      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(<ScrollView aria-hidden={true} />);
      });

      expect(
        root.getRenderedOutput({props: ['importantForAccessibility']}).toJSX(),
      ).toEqual(
        <rn-scrollView importantForAccessibility="no-hide-descendants">
          <rn-view />
        </rn-scrollView>,
      );
    });

    it('resets importantForAccessibility when aria-hidden is removed', () => {
      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(<ScrollView aria-hidden={true} />);
      });

      expect(
        root.getRenderedOutput({props: ['importantForAccessibility']}).toJSX(),
      ).toEqual(
        <rn-scrollView importantForAccessibility="no-hide-descendants">
          <rn-view />
        </rn-scrollView>,
      );

      Fantom.runTask(() => {
        root.render(<ScrollView />);
      });

      expect(
        root.getRenderedOutput({props: ['importantForAccessibility']}).toJSX(),
      ).toEqual(
        <rn-scrollView>
          <rn-view />
        </rn-scrollView>,
      );
    });

    it('keeps an explicit importantForAccessibility when aria-hidden is absent', () => {
      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(<ScrollView importantForAccessibility="no" />);
      });

      expect(
        root.getRenderedOutput({props: ['importantForAccessibility']}).toJSX(),
      ).toEqual(
        <rn-scrollView importantForAccessibility="no">
          <rn-view />
        </rn-scrollView>,
      );
    });

    it('keeps an explicit importantForAccessibility when aria-hidden is false', () => {
      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(
          <ScrollView aria-hidden={false} importantForAccessibility="yes" />,
        );
      });

      expect(
        root.getRenderedOutput({props: ['importantForAccessibility']}).toJSX(),
      ).toEqual(
        <rn-scrollView importantForAccessibility="yes">
          <rn-view />
        </rn-scrollView>,
      );
    });
  });

  describe('hitSlop', () => {
    it('widens parent overflowInset when hitSlop extends past parent', () => {
      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(
          <View collapsable={false} style={{width: 100, height: 100}}>
            <ScrollView
              hitSlop={{top: 10, left: 20, bottom: 70, right: 80}}
              style={{width: 40, height: 40, flexGrow: 0}}
            />
          </View>,
        );
      });

      const parent = root
        .getRenderedOutput({
          includeLayoutMetrics: true,
          props: ['^layoutMetrics-overflowInset$'],
        })
        .toJSONObject();

      expect(parent.props['layoutMetrics-overflowInset']).toBe(
        '{top:-10,right:-20,bottom:-10,left:-20}',
      );
    });
  });

  describe('ref', () => {
    it('receives an instance or null', () => {
      const root = Fantom.createRoot();
      const ref = jest.fn();

      Fantom.runTask(() => {
        root.render(<ScrollView ref={ref} />);
      });

      expect(ref).toHaveBeenCalledTimes(1);
      expect(ref.mock.calls[0][0]).not.toBe(null);

      Fantom.runTask(() => {
        root.render(<></>);
      });

      expect(ref.mock.lastCall[0]).toBe(null);
    });

    it('transitions between refs', () => {
      const root = Fantom.createRoot();
      const refA = jest.fn();
      const refB = jest.fn();

      Fantom.runTask(() => {
        root.render(<ScrollView ref={refA} />);
      });

      expect(refA.mock.lastCall[0]).not.toBe(null);

      Fantom.runTask(() => {
        root.render(<ScrollView ref={refB} />);
      });

      expect(refA.mock.lastCall[0]).toBe(null);
      expect(refB.mock.lastCall[0]).not.toBe(null);
    });
  });

  describe('innerViewRef', () => {
    it('receives an instance or null', () => {
      const root = Fantom.createRoot();
      const ref = jest.fn();

      Fantom.runTask(() => {
        root.render(<ScrollView innerViewRef={ref} />);
      });

      expect(ref.mock.lastCall[0]).toBeInstanceOf(HTMLElement);

      Fantom.runTask(() => {
        root.render(<></>);
      });

      expect(ref.mock.lastCall[0]).toBe(null);
    });

    it('transitions between refs', () => {
      const root = Fantom.createRoot();
      const refA = jest.fn();
      const refB = jest.fn();

      Fantom.runTask(() => {
        root.render(<ScrollView innerViewRef={refA} />);
      });

      expect(refA.mock.lastCall[0]).toBeInstanceOf(HTMLElement);

      Fantom.runTask(() => {
        root.render(<ScrollView innerViewRef={refB} />);
      });

      expect(refA.mock.lastCall[0]).toBe(null);
      expect(refB.mock.lastCall[0]).toBeInstanceOf(HTMLElement);
    });
  });

  describe('React 19 ref cleanup', () => {
    for (const refProp of ['ref', 'innerViewRef']) {
      it(`calls the ${refProp} cleanup instead of passing null on unmount`, () => {
        const root = Fantom.createRoot();
        const cleanup = jest.fn();
        const ref = jest.fn((_instance: HostInstance | null) => cleanup);

        Fantom.runTask(() => {
          root.render(
            refProp === 'ref' ? (
              <ScrollView ref={ref} />
            ) : (
              <ScrollView innerViewRef={ref} />
            ),
          );
        });

        expect(ref).toHaveBeenCalledTimes(1);
        expect(ref.mock.calls[0][0]).not.toBe(null);
        expect(cleanup).not.toHaveBeenCalled();

        Fantom.runTask(() => {
          root.render(<></>);
        });

        expect(cleanup).toHaveBeenCalledTimes(1);
        expect(ref).toHaveBeenCalledTimes(1);
      });

      it(`composes cleanup, legacy and object refs through ${refProp}`, () => {
        const root = Fantom.createRoot();
        const cleanup = jest.fn();
        const cleanupRef = jest.fn((_instance: HostInstance | null) => cleanup);
        const legacyRef = jest.fn();
        const objectRef = createRef<HostInstance>();
        function Example(): React.Node {
          const ref = useMergeRefs(cleanupRef, legacyRef, objectRef);
          return refProp === 'ref' ? (
            <ScrollView ref={ref} />
          ) : (
            <ScrollView innerViewRef={ref} />
          );
        }

        Fantom.runTask(() => root.render(<Example />));
        const instance = objectRef.current;
        expect(instance).not.toBe(null);
        expect(cleanupRef.mock.lastCall[0]).toBe(instance);
        expect(legacyRef.mock.lastCall[0]).toBe(instance);

        Fantom.runTask(() => root.render(<Example />));
        expect(cleanupRef).toHaveBeenCalledTimes(1);
        expect(legacyRef).toHaveBeenCalledTimes(1);
        expect(cleanup).not.toHaveBeenCalled();

        Fantom.runTask(() => root.render(<></>));
        expect(cleanup).toHaveBeenCalledTimes(1);
        expect(cleanupRef).toHaveBeenCalledTimes(1);
        expect(legacyRef).toHaveBeenCalledTimes(2);
        expect(legacyRef.mock.lastCall[0]).toBe(null);
        expect(objectRef.current).toBe(null);
      });

      it(`cleans up the previous ${refProp} before attaching its replacement`, () => {
        const root = Fantom.createRoot();
        const calls = [];
        const refA = jest.fn((_instance: HostInstance | null) => {
          calls.push('attach A');
          return () => {
            calls.push('cleanup A');
          };
        });
        const refB = jest.fn((_instance: HostInstance | null) => {
          calls.push('attach B');
          return () => {
            calls.push('cleanup B');
          };
        });
        const renderScrollView = (ref: React.RefSetter<HostInstance>) => {
          root.render(
            refProp === 'ref' ? (
              <ScrollView ref={ref} />
            ) : (
              <ScrollView innerViewRef={ref} />
            ),
          );
        };

        Fantom.runTask(() => renderScrollView(refA));
        Fantom.runTask(() => renderScrollView(refB));
        expect(calls).toEqual(['attach A', 'cleanup A', 'attach B']);
        expect(refA).toHaveBeenCalledTimes(1);
        expect(refB).toHaveBeenCalledTimes(1);

        Fantom.runTask(() => renderScrollView(refA));
        expect(calls).toEqual([
          'attach A',
          'cleanup A',
          'attach B',
          'cleanup B',
          'attach A',
        ]);
        expect(refA).toHaveBeenCalledTimes(2);

        Fantom.runTask(() => root.render(<></>));
        expect(calls).toEqual([
          'attach A',
          'cleanup A',
          'attach B',
          'cleanup B',
          'attach A',
          'cleanup A',
        ]);
      });
    }
  });

  describe('getInnerViewRef', () => {
    it('returns a host instance', () => {
      const ref = createRef<React.ElementRef<typeof ScrollView>>();
      const root = Fantom.createRoot();

      Fantom.runTask(() => {
        root.render(<ScrollView ref={ref} />);
      });

      const innerView = nullthrows(nullthrows(ref.current).getInnerViewRef());
      expect(innerView.tagName).toBe('RN:View');
    });
  });
});

describe('onScroll', () => {
  it('delivers onScroll event', () => {
    const root = Fantom.createRoot();
    const scrollViewRef = createRef<HostInstance>();
    const onScroll = jest.fn();

    Fantom.runTask(() => {
      root.render(
        <ScrollView
          onScroll={event => {
            onScroll(event.nativeEvent);
          }}
          ref={scrollViewRef}
        />,
      );
    });

    Fantom.runOnUIThread(() => {
      Fantom.enqueueNativeEvent(
        scrollViewRef,
        'scroll',
        {
          contentOffset: {
            x: 0,
            y: 1,
          },
        },
        {
          isUnique: true,
        },
      );
    });

    Fantom.runWorkLoop();

    expect(onScroll).toHaveBeenCalledTimes(1);
    const [entry] = onScroll.mock.lastCall;
    expect(entry.contentOffset).toEqual({
      x: 0,
      y: 1,
    });
  });

  it('batches onScroll event per UI tick', () => {
    const root = Fantom.createRoot();
    const scrollViewRef = createRef<HostInstance>();
    const onScroll = jest.fn();

    Fantom.runTask(() => {
      root.render(
        <ScrollView
          onScroll={event => {
            onScroll(event.nativeEvent);
          }}
          ref={scrollViewRef}
        />,
      );
    });

    Fantom.runOnUIThread(() => {
      Fantom.enqueueNativeEvent(
        scrollViewRef,
        'scroll',
        {
          contentOffset: {
            x: 0,
            y: 1,
          },
        },
        {
          isUnique: true,
        },
      );
      Fantom.enqueueNativeEvent(
        scrollViewRef,
        'scroll',
        {
          contentOffset: {
            x: 0,
            y: 2,
          },
        },
        {
          isUnique: true,
        },
      );
    });

    Fantom.runWorkLoop();

    expect(onScroll).toHaveBeenCalledTimes(1);
    const [entry] = onScroll.mock.lastCall;
    expect(entry.contentOffset).toEqual({
      x: 0,
      y: 2,
    });
  });
});

describe('horizontal ScrollView in RTL', () => {
  it('agrees on the scroll offset in onScroll, scrollLeft and child positions', () => {
    const root = Fantom.createRoot({viewportWidth: 100, viewportHeight: 100});
    const scrollViewRef = createRef<HostInstance>();
    const childRef = createRef<HostInstance>();
    const onScroll = jest.fn();

    Fantom.runTask(() => {
      root.render(
        <ScrollView
          horizontal={true}
          onScroll={event => {
            onScroll(event.nativeEvent);
          }}
          ref={scrollViewRef}
          style={{direction: 'rtl', height: 100, width: 100}}>
          <View style={{height: 100, width: 100}} />
          <View ref={childRef} style={{height: 100, width: 100}} />
          <View style={{height: 100, width: 100}} />
        </ScrollView>,
      );
    });

    Fantom.scrollTo(scrollViewRef, {x: 50, y: 0});

    const [entry] = onScroll.mock.lastCall;
    expect(entry.contentOffset).toEqual({x: 50, y: 0});
    expect(nullthrows(scrollViewRef.current).scrollLeft).toBe(50);
    expect(nullthrows(childRef.current).getBoundingClientRect().x).toBe(50);
  });
});
