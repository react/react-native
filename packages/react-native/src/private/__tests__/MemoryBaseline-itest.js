/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @fantom_mode *
 * @fantom_disable_coverage
 * @flow strict-local
 * @format
 */

import type {Root} from '@react-native/fantom';

import memoryBaselinesKB, {BASELINE_TOLERANCE_PERCENT} from './memoryBaselines';
import {
  getJSAllocatedBytes,
  getJSAllocatedBytesBeforeFantomSetup,
} from '@react-native/fantom/src/memoryStats';
import nullthrows from 'nullthrows';

function expectWithinBaseline(
  scenario: keyof typeof memoryBaselinesKB,
  actualKB: number,
): void {
  const mode = __DEV__ ? 'dev' : 'opt';
  const expectedKB = nullthrows(
    memoryBaselinesKB[scenario][mode],
    `No measured memory baseline for ${scenario} (${mode}).`,
  );
  const toleranceKB = (expectedKB * BASELINE_TOLERANCE_PERCENT) / 100;
  if (
    actualKB >= expectedKB - toleranceKB &&
    actualKB <= expectedKB + toleranceKB
  ) {
    return;
  }
  const guidance = Number.isFinite(actualKB)
    ? actualKB < expectedKB
      ? `Memory decreased by more than ${BASELINE_TOLERANCE_PERCENT}% (possible optimization). Confirm the improvement and lower the baseline to capture it.`
      : `Memory increased by more than ${BASELINE_TOLERANCE_PERCENT}% (possible regression). Investigate the increase before raising the baseline.`
    : 'The memory measurement is not finite.';
  throw new Error(
    `${scenario} (${mode}): measured ${actualKB.toFixed(2)} KB, expected ${expectedKB} KB ±${BASELINE_TOLERANCE_PERCENT}%. ${guidance}`,
  );
}

const BYTES_PER_KB = 1024;

function getJSMemoryKB(): number {
  return getJSAllocatedBytes() / BYTES_PER_KB;
}

describe('Memory baseline', () => {
  it('keeps startup and rendering within their heap budgets', () => {
    const heapBeforeFantomSetupKB =
      getJSAllocatedBytesBeforeFantomSetup() / BYTES_PER_KB;
    const heapAfterFantomSetup = getJSMemoryKB();
    require('../setup/setUpDefaultReactNativeEnvironment').default(false);
    const heapAfterEnvironmentSetup = getJSMemoryKB();

    // Include the rendering helpers and first-use modules in the render delta.
    require('@react-native/fantom/src/setUpDefaultReactNativeEnvironment');
    const Fantom = require('@react-native/fantom');
    let root: ?Root = Fantom.createRoot();

    const View = require('react-native').View;
    const Text = require('react-native').Text;

    Fantom.runTask(() => {
      nullthrows(root).render(
        <View>
          <Text>Hello!</Text>
        </View>,
      );
    });

    const heapAfterBasicRender = getJSMemoryKB();

    Fantom.runTask(() => {
      nullthrows(root).destroy();
    });

    root = null;

    const heapAfterDestroy = getJSMemoryKB();
    const renderDelta = heapAfterBasicRender - heapAfterEnvironmentSetup;
    const retainedDelta = heapAfterDestroy - heapAfterEnvironmentSetup;

    for (let i = 0; i < 100; i++) {
      root = Fantom.createRoot();

      Fantom.runTask(() => {
        nullthrows(root).render(
          <View>
            <Text>Hello!</Text>
          </View>,
        );
      });

      Fantom.runTask(() => {
        nullthrows(root).destroy();
      });

      root = null;
    }

    const valueAfterSubsequentRenders = getJSMemoryKB();
    const fantomSetupDelta = heapAfterFantomSetup - heapBeforeFantomSetupKB;
    const environmentSetupDelta =
      heapAfterEnvironmentSetup - heapAfterFantomSetup;

    console.info(
      `FANTOM_MEMORY_BASELINE_KB ${JSON.stringify({
        mode: __DEV__ ? 'dev' : 'opt',
        beforeFantomSetup: heapBeforeFantomSetupKB,
        fantomSetupDelta,
        environmentSetupDelta,
        basicSurfaceRenderDelta: renderDelta,
        basicSurfaceRetainedDelta: retainedDelta,
        afterBasicDestroy: heapAfterDestroy,
        afterRepeatedRenders: valueAfterSubsequentRenders,
      })}`,
    );

    expectWithinBaseline('beforeFantomSetup', heapBeforeFantomSetupKB);
    expectWithinBaseline('fantomSetupDelta', fantomSetupDelta);
    expectWithinBaseline('environmentSetupDelta', environmentSetupDelta);
    expectWithinBaseline('basicSurfaceRenderDelta', renderDelta);
    expectWithinBaseline('basicSurfaceRetainedDelta', retainedDelta);

    // All these additional renders that go through the same paths shouldn't
    // increase memory usage by more than 5%, or there's probably a leak.
    expect(valueAfterSubsequentRenders).toBeLessThanOrEqual(
      heapAfterDestroy * 1.05,
    );
  });

  it('explains non-finite memory measurements', () => {
    let errorMessage = '';
    try {
      expectWithinBaseline('beforeFantomSetup', Number.NaN);
    } catch (error: unknown) {
      errorMessage = error instanceof Error ? error.message : String(error);
    }
    expect(errorMessage).toContain('The memory measurement is not finite.');
  });

  it('keeps the first feed screen render within its heap budget', () => {
    require('@react-native/fantom/src/setUpDefaultReactNativeEnvironment');
    const Fantom = require('@react-native/fantom');
    // The basic case runs first. Measure only what the feed adds to that heap.
    const heapBeforeFeedRender = getJSMemoryKB();
    const FeedScreen =
      require('@react-native/fantom/src/__tests__/fixtures/FeedScreen').default;
    const root = Fantom.createRoot({
      viewportWidth: 402,
      viewportHeight: 874,
      devicePixelRatio: 3,
    });
    Fantom.runTask(() => root.render(<FeedScreen />));
    const feedRenderDelta = getJSMemoryKB() - heapBeforeFeedRender;
    Fantom.runTask(() => root.destroy());

    console.info(
      `FANTOM_MEMORY_BASELINE_KB ${JSON.stringify({
        mode: __DEV__ ? 'dev' : 'opt',
        feedScreenRenderDelta: feedRenderDelta,
      })}`,
    );
    expectWithinBaseline('feedScreenRenderDelta', feedRenderDelta);
  });
});
