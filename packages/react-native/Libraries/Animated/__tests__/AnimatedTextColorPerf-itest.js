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

import * as ReactNativeFeatureFlags from '../../../src/private/featureflags/ReactNativeFeatureFlags';
import {useSharedAnimatedBackend as getUseSharedAnimatedBackend} from '../../../src/private/featureflags/ReactNativeFeatureFlags';
import * as Fantom from '@react-native/fantom';
import nullthrows from 'nullthrows';
import * as React from 'react';
import {Animated, useAnimatedValue} from 'react-native';

const COMMIT_ONLY = ReactNativeFeatureFlags.fabricCommitOnlyAnimatedProps();
const SHARED_BACKEND = getUseSharedAnimatedBackend();

const FLUSHES = 10;
const FRAMES_PER_FLUSH = 6;

// Routing `color` to the commit path means an animated colour now costs mount
// work it did not cost before. Pin the cost at each backend's expected ceiling:
// the legacy path coalesces to one mount operation per JS queue drain, while the
// shared backend commits on each native frame.
test('animated text color stays within the backend mount-operation ceiling', () => {
  let progress;
  function MyApp() {
    const value = useAnimatedValue(0);
    progress = value;
    const color = value.interpolate({
      inputRange: [0, 1],
      outputRange: ['rgba(255, 0, 0, 1)', 'rgba(0, 0, 255, 0.5)'],
    });
    return <Animated.Text style={{color}}>Hello</Animated.Text>;
  }

  const root = Fantom.createRoot();
  Fantom.runTask(() => {
    root.render(<MyApp />);
  });
  root.takeMountingManagerLogs();

  Fantom.runTask(() => {
    Animated.timing(nullthrows(progress), {
      toValue: 1,
      duration: 1000,
      useNativeDriver: true,
    }).start();
  });

  const counts: {[key: string]: number} = {};
  let total = 0;
  for (let i = 0; i < FLUSHES; i++) {
    Fantom.unstable_produceFramesForDuration(FRAMES_PER_FLUSH * 16);
    Fantom.runWorkLoop();
    for (const line of root.takeMountingManagerLogs()) {
      const op = line.split(' ')[0];
      counts[op] = (counts[op] ?? 0) + 1;
      total++;
    }
  }

  console.log(
    `[PERF] fabricCommitOnlyAnimatedProps=${String(COMMIT_ONLY)} ` +
      `useSharedAnimatedBackend=${String(SHARED_BACKEND)} ` +
      `flushes=${FLUSHES} framesPerFlush=${FRAMES_PER_FLUSH} ` +
      `mountOps=${total} byOp=${JSON.stringify(counts)}`,
  );

  if (!COMMIT_ONLY) {
    expect(total).toBe(0);
  } else {
    expect(total).toBeGreaterThan(0);
    expect(total).toBeLessThanOrEqual(
      SHARED_BACKEND ? FLUSHES * FRAMES_PER_FLUSH + 1 : FLUSHES,
    );
  }
});
