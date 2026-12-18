/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @fantom_flags fabricCommitOnlyAnimatedProps:* useSharedAnimatedBackend:*
 * @flow strict-local
 * @format
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import type {HostInstance} from 'react-native';

import * as ReactNativeFeatureFlags from '../../../src/private/featureflags/ReactNativeFeatureFlags';
import {useSharedAnimatedBackend as getUseSharedAnimatedBackend} from '../../../src/private/featureflags/ReactNativeFeatureFlags';
import * as Fantom from '@react-native/fantom';
import nullthrows from 'nullthrows';
import * as React from 'react';
import {createRef} from 'react';
import {Animated, Text, View, useAnimatedValue} from 'react-native';

const COMMIT_ONLY = ReactNativeFeatureFlags.fabricCommitOnlyAnimatedProps();
const SHARED_BACKEND = getUseSharedAnimatedBackend();

const RED = 'rgba(255, 0, 0, 1)';
const BLUE_HALF = 'rgba(0, 0, 255, 0.5)';

type Handle = {
  root: Fantom.Root,
  textElement: HostInstance,
  progress: Animated.Value,
};

type RenderOptions = {
  animateColor?: boolean,
  withBackgroundColor?: boolean,
};

/**
 * `<Animated.Text>` whose `color` interpolates RED -> BLUE_HALF as `progress`
 * goes 0 -> 1, optionally animating `backgroundColor` on the same node so a
 * single animation touches both a commit-only prop and a directly manipulable
 * one.
 */
function renderAnimatedText({
  animateColor = true,
  withBackgroundColor = false,
}: RenderOptions = {}): Handle {
  let progress;
  const textRef = createRef<HostInstance>();

  function MyApp() {
    const value = useAnimatedValue(0);
    progress = value;
    const color = value.interpolate({
      inputRange: [0, 1],
      outputRange: [RED, BLUE_HALF],
    });
    const backgroundColor = value.interpolate({
      inputRange: [0, 1],
      outputRange: ['rgba(0, 255, 0, 1)', 'rgba(255, 255, 0, 1)'],
    });
    return (
      <View>
        <Animated.Text
          ref={textRef}
          style={
            withBackgroundColor
              ? {color: animateColor ? color : RED, backgroundColor}
              : {color: animateColor ? color : RED}
          }>
          Hello
        </Animated.Text>
      </View>
    );
  }

  const root = Fantom.createRoot();
  Fantom.runTask(() => {
    root.render(<MyApp />);
  });

  return {
    root,
    textElement: nullthrows(textRef.current),
    progress: nullthrows(progress),
  };
}

function startTiming(progress: Animated.Value, toValue: number) {
  Fantom.runTask(() => {
    Animated.timing(progress, {
      toValue,
      duration: 1000,
      useNativeDriver: true,
    }).start();
  });
}

// Both accessors throw when nothing has been recorded for the view on that
// path, which for these tests is the interesting answer ("nothing went this
// way"), not an error.
function directProps(
  element: HostInstance,
): Readonly<{[key: string]: unknown}> {
  try {
    return Fantom.unstable_getDirectManipulationProps(element) ?? {};
  } catch {
    return {};
  }
}

function fabricProps(
  element: HostInstance,
): Readonly<{[key: string]: unknown}> {
  try {
    return Fantom.unstable_getFabricUpdateProps(element) ?? {};
  } catch {
    return {};
  }
}

function renderedJSON(root: Fantom.Root, props: Array<string>): string {
  return JSON.stringify(root.getRenderedOutput({props}).toJSONObject());
}

describe(`Animated <Text> color (fabricCommitOnlyAnimatedProps: ${String(
  COMMIT_ONLY,
)}, useSharedAnimatedBackend: ${String(SHARED_BACKEND)})`, () => {
  // The headline case. A `<Text>` paints from the attributed string its
  // ParagraphShadowNode publishes as component state, so only a commit can
  // change its colour. Before this change, every intermediate frame of an
  // interpolated colour animation was written with direct manipulation alone
  // and painted nothing.
  test('interpolated color reaches the commit path mid-animation', () => {
    const {root, textElement, progress} = renderAnimatedText();
    const before = root.takeScreenshot();
    startTiming(progress, 1);

    Fantom.unstable_produceFramesForDuration(500);
    Fantom.runWorkLoop();

    expect(before.isEqual(root.takeScreenshot())).toBe(!COMMIT_ONLY);
    if (!SHARED_BACKEND) {
      if (COMMIT_ONLY) {
        expect(fabricProps(textElement).color).toBeDefined();
        expect(directProps(textElement).color).toBeUndefined();
      } else {
        // Pins the bug: the value only ever went somewhere a text view ignores.
        expect(directProps(textElement).color).toBeDefined();
        expect(fabricProps(textElement).color).toBeUndefined();
      }
    }
  });

  // Duration 0, the focus-state case: one update, and with the fix it does not
  // also leave a direct-manipulation value behind for mounting to merge back.
  test('duration 0 color change commits', () => {
    const {root, textElement, progress} = renderAnimatedText();
    const before = root.takeScreenshot();

    Fantom.runTask(() => {
      Animated.timing(progress, {
        toValue: 1,
        duration: 0,
        useNativeDriver: true,
      }).start();
    });
    Fantom.unstable_produceFramesForDuration(32);
    Fantom.runWorkLoop();

    expect(before.isEqual(root.takeScreenshot())).toBe(false);
    if (!SHARED_BACKEND) {
      expect(fabricProps(textElement).color).toBeDefined();
      if (COMMIT_ONLY) {
        expect(directProps(textElement).color).toBeUndefined();
      }
    }
  });

  // `backgroundColor` is a real view prop on both platforms, `color` is not.
  // Animating them together used to split them across the synchronous and the
  // committed path, so the background moved before the text did.
  test('color and backgroundColor animate on a single path', () => {
    const animated = renderAnimatedText({withBackgroundColor: true});
    const backgroundOnly = renderAnimatedText({
      animateColor: false,
      withBackgroundColor: true,
    });

    expect(
      animated.root
        .takeScreenshot()
        .isEqual(backgroundOnly.root.takeScreenshot()),
    ).toBe(true);
    startTiming(animated.progress, 1);
    startTiming(backgroundOnly.progress, 1);

    Fantom.unstable_produceFramesForDuration(500);
    Fantom.runWorkLoop();

    expect(
      animated.root
        .takeScreenshot()
        .isEqual(backgroundOnly.root.takeScreenshot()),
    ).toBe(!COMMIT_ONLY);

    const direct = directProps(animated.textElement);
    const fabric = fabricProps(animated.textElement);

    if (!SHARED_BACKEND) {
      if (COMMIT_ONLY) {
        expect(fabric.color).toBeDefined();
        expect(fabric.backgroundColor).toBeDefined();
        expect(direct.color).toBeUndefined();
        expect(direct.backgroundColor).toBeUndefined();
      } else {
        // Pins the tearing: backgroundColor applied synchronously, color did not.
        expect(direct.backgroundColor).toBeDefined();
      }
    }
  });

  // Rapid focus/unfocus must not strand an intermediate value.
  test('repeated toggling settles on the last target', () => {
    const {textElement, progress} = renderAnimatedText();

    for (let i = 0; i < 4; i++) {
      startTiming(progress, i % 2 === 0 ? 1 : 0);
      Fantom.unstable_produceFramesForDuration(100);
    }
    startTiming(progress, 1);
    Fantom.unstable_produceFramesForDuration(1200);
    Fantom.runWorkLoop();

    expect(progress.__getValue()).toBe(1);
    if (COMMIT_ONLY && !SHARED_BACKEND) {
      expect(fabricProps(textElement).color).toBeDefined();
    }
  });

  // A React re-render in the middle of the animation must not resurrect the
  // colour React last committed, and must not stop the animation from
  // continuing to own the prop.
  test('a React rerender mid-animation does not take the color back', () => {
    let setLabel;
    const textRef = createRef<HostInstance>();
    let progress;

    function MyApp() {
      const value = useAnimatedValue(0);
      progress = value;
      const [label, updateLabel] = React.useState('one');
      setLabel = updateLabel;
      const color = value.interpolate({
        inputRange: [0, 1],
        outputRange: [RED, BLUE_HALF],
      });
      return (
        <Animated.Text ref={textRef} style={{color}}>
          {label}
        </Animated.Text>
      );
    }

    const root = Fantom.createRoot();
    Fantom.runTask(() => {
      root.render(<MyApp />);
    });
    const textElement = nullthrows(textRef.current);

    startTiming(nullthrows(progress), 1);
    Fantom.unstable_produceFramesForDuration(400);

    Fantom.runTask(() => {
      nullthrows(setLabel)('two');
    });
    Fantom.unstable_produceFramesForDuration(400);
    Fantom.runWorkLoop();

    if (COMMIT_ONLY && !SHARED_BACKEND) {
      expect(fabricProps(textElement).color).toBeDefined();
    }
    expect(renderedJSON(root, [])).toContain('two');
  });

  // Once the animation is gone, it must stop writing to the view on either
  // path, so React's next render is the one that stands. (The paragraph's
  // colour itself is not in its mounted props - it is baked into the
  // attributed string the shadow node publishes as state, which is the whole
  // reason direct manipulation cannot move it.)
  test('a removed animation stops writing to the view', () => {
    let setAnimating;
    const textRef = createRef<HostInstance>();

    function MyApp() {
      const value = useAnimatedValue(0);
      const [animating, updateAnimating] = React.useState(true);
      setAnimating = updateAnimating;
      const color = value.interpolate({
        inputRange: [0, 1],
        outputRange: [RED, BLUE_HALF],
      });
      React.useEffect(() => {
        if (animating) {
          Animated.timing(value, {
            toValue: 1,
            duration: 1000,
            useNativeDriver: true,
          }).start();
        }
      }, [animating, value]);
      return animating ? (
        <Animated.Text ref={textRef} style={{color}}>
          Hello
        </Animated.Text>
      ) : (
        <Text ref={textRef} style={{color: 'rgba(0, 128, 0, 1)'}}>
          Hello
        </Text>
      );
    }

    const root = Fantom.createRoot();
    Fantom.runTask(() => {
      root.render(<MyApp />);
    });

    Fantom.unstable_produceFramesForDuration(200);
    Fantom.runTask(() => {
      nullthrows(setAnimating)(false);
    });
    Fantom.runWorkLoop();

    const atSwap = root.takeScreenshot();
    Fantom.unstable_produceFramesForDuration(600);
    Fantom.runWorkLoop();

    expect(atSwap.isEqual(root.takeScreenshot())).toBe(true);
    expect(renderedJSON(root, [])).toContain('Hello');
  });

  // Nested <Text> is flattened into the parent paragraph, so the colour of an
  // inner run only ever reaches the screen through the paragraph's state.
  test('nested Text animates through the enclosing paragraph', () => {
    let progress;
    const outerRef = createRef<HostInstance>();

    function MyApp() {
      const value = useAnimatedValue(0);
      progress = value;
      const color = value.interpolate({
        inputRange: [0, 1],
        outputRange: [RED, BLUE_HALF],
      });
      return (
        <Animated.Text ref={outerRef} style={{color}}>
          outer
          <Text>inner</Text>
        </Animated.Text>
      );
    }

    const root = Fantom.createRoot();
    Fantom.runTask(() => {
      root.render(<MyApp />);
    });
    const outerElement = nullthrows(outerRef.current);
    const before = root.takeScreenshot();

    startTiming(nullthrows(progress), 1);
    Fantom.unstable_produceFramesForDuration(500);
    Fantom.runWorkLoop();

    expect(before.isEqual(root.takeScreenshot())).toBe(!COMMIT_ONLY);
    if (COMMIT_ONLY && !SHARED_BACKEND) {
      expect(fabricProps(outerElement).color).toBeDefined();
      expect(directProps(outerElement).color).toBeUndefined();
    }
  });

  // A JS-driven animation never goes through the C++ routing at all: it sets
  // props with ordinary React renders, so it was never the broken case.
  test('JS driver colors the text through ordinary renders', () => {
    let progress;
    const root = Fantom.createRoot();

    function MyApp() {
      const value = useAnimatedValue(0);
      progress = value;
      const color = value.interpolate({
        inputRange: [0, 1],
        outputRange: [RED, BLUE_HALF],
      });
      return <Animated.Text style={{color}}>Hello</Animated.Text>;
    }

    Fantom.runTask(() => {
      root.render(<MyApp />);
    });
    const before = root.takeScreenshot();

    Fantom.runTask(() => {
      Animated.timing(nullthrows(progress), {
        toValue: 1,
        duration: 0,
        useNativeDriver: false,
      }).start();
    });
    Fantom.runWorkLoop();

    expect(nullthrows(progress).__getValue()).toBe(1);
    expect(before.isEqual(root.takeScreenshot())).toBe(false);
  });
});
