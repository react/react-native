/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @fantom_flags useSharedAnimatedBackend:true enableAnimatedEventEndOnIdleFrame:*
 * @flow strict-local
 * @format
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import type {HostInstance} from 'react-native';

import * as Fantom from '@react-native/fantom';
import nullthrows from 'nullthrows';
import * as React from 'react';
import {createRef, useState} from 'react';
import {Animated, View, useAnimatedValue} from 'react-native';

const FRAME_MS = 16;

let setLabel: ?(label: string) => void;

function ScrollDrivenView({
  scrollViewRef,
  viewRef,
}: {
  scrollViewRef: React.RefSetter<HostInstance>,
  viewRef: React.RefSetter<HostInstance>,
}): React.Node {
  const scrollY = useAnimatedValue(0);
  const [label, _setLabel] = useState('a');
  setLabel = _setLabel;
  return (
    <View style={{flex: 1}}>
      <Animated.View
        ref={viewRef}
        nativeID={label}
        style={{
          position: 'absolute',
          width: 10,
          height: 10,
          transform: [{translateY: scrollY}],
        }}
      />
      <Animated.ScrollView
        ref={scrollViewRef}
        onScroll={Animated.event(
          [{nativeEvent: {contentOffset: {y: scrollY}}}],
          {useNativeDriver: true},
        )}>
        <View style={{height: 2000, width: 100}} />
      </Animated.ScrollView>
    </View>
  );
}

function render(): {scrollView: HostInstance, view: HostInstance} {
  const scrollViewRef = createRef<HostInstance>();
  const viewRef = createRef<HostInstance>();
  const root = Fantom.createRoot();
  Fantom.runTask(() => {
    root.render(
      <ScrollDrivenView scrollViewRef={scrollViewRef} viewRef={viewRef} />,
    );
  });
  return {
    scrollView: nullthrows(scrollViewRef.current),
    view: nullthrows(viewRef.current),
  };
}

function mountedTranslateY(view: HostInstance): number {
  // $FlowFixMe[incompatible-use]
  return Fantom.unstable_getDirectManipulationProps(view).transform[0]
    .translateY;
}

// One scroll event per frame, as during a drag or a fling.
function scrollThrough(scrollView: HostInstance, offsets: Array<number>) {
  for (const y of offsets) {
    Fantom.scrollTo(scrollView, {x: 0, y});
    Fantom.unstable_produceFramesForDuration(FRAME_MS);
  }
}

test('the committed position follows the scroll once it stops', () => {
  const {scrollView, view} = render();

  scrollThrough(scrollView, [100, 200, 300]);
  expect(mountedTranslateY(view)).toBeCloseTo(300, 0.001);

  // A frame without an event ends the event-driven animation, which syncs the
  // last value to the ShadowTree.
  Fantom.unstable_produceFramesForDuration(FRAME_MS * 2);
  Fantom.runWorkLoop();
  expect(view.getBoundingClientRect().y).toBe(300);
});

test('a React commit during a scroll keeps the scroll-driven props', () => {
  const {scrollView, view} = render();

  scrollThrough(scrollView, [100, 200]);

  // Re-render the component that owns the animated view while the scroll is
  // still going.
  Fantom.runTask(() => {
    nullthrows(setLabel)('b');
  });
  expect(mountedTranslateY(view)).toBeCloseTo(200, 0.001);

  scrollThrough(scrollView, [300]);
  expect(mountedTranslateY(view)).toBeCloseTo(300, 0.001);

  Fantom.unstable_produceFramesForDuration(FRAME_MS * 2);
  Fantom.runWorkLoop();
  expect(view.getBoundingClientRect().y).toBe(300);
  expect(mountedTranslateY(view)).toBeCloseTo(300, 0.001);
});
