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

import {
  getJSAllocatedBytes,
  getJSAllocatedBytesBeforeFantomSetup,
} from '@react-native/fantom/src/memoryStats';
import nullthrows from 'nullthrows';

/**
 * These memory limits are set arbitrarily based on the current memory usage,
 * and should be very stable.
 *
 * If you're seeing this test failing after a change, please evaluate whether
 * the memory increase is justified. If it is, you can just update the limits
 * and set a new baseline. Otherwise, please try to optimize your code.
 */
const MEMORY_LIMITS_KB = {
  beforeFantomSetup: {
    dev: 610,
    opt: 290,
  },
  fantomSetupDelta: {
    dev: 70,
    opt: 30,
  },
  environmentSetupDelta: {
    dev: 130,
    opt: 80,
  },
  basicSurfaceRenderDelta: {
    dev: 420,
    opt: 220,
  },
  feedScreenRenderDelta: {
    dev: 690,
    opt: 360,
  },
};

function limitFor(scenario: keyof typeof MEMORY_LIMITS_KB): number {
  return MEMORY_LIMITS_KB[scenario][__DEV__ ? 'dev' : 'opt'];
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
      `Fantom startup heap (${__DEV__ ? 'dev' : 'opt'}, KB): ${JSON.stringify({
        beforeFantomSetup: heapBeforeFantomSetupKB,
        afterFantomSetup: heapAfterFantomSetup,
        afterEnvironmentSetup: heapAfterEnvironmentSetup,
        afterBasicRender: heapAfterBasicRender,
        fantomSetupDelta,
        environmentSetupDelta,
        renderDelta,
        retainedDelta,
      })}`,
    );

    expect(heapBeforeFantomSetupKB).toBeGreaterThan(0);
    expect(heapBeforeFantomSetupKB).toBeLessThanOrEqual(
      limitFor('beforeFantomSetup'),
    );
    expect(fantomSetupDelta).toBeGreaterThan(0);
    expect(fantomSetupDelta).toBeLessThanOrEqual(limitFor('fantomSetupDelta'));
    expect(environmentSetupDelta).toBeGreaterThan(0);
    expect(environmentSetupDelta).toBeLessThanOrEqual(
      limitFor('environmentSetupDelta'),
    );
    expect(renderDelta).toBeLessThanOrEqual(
      limitFor('basicSurfaceRenderDelta'),
    );
    expect(retainedDelta).toBeLessThanOrEqual(
      limitFor('basicSurfaceRenderDelta'),
    );

    // All these additional renders that go through the same paths shouldn't
    // increase memory usage by more than 5%, or there's probably a leak.
    expect(valueAfterSubsequentRenders).toBeLessThanOrEqual(
      heapAfterDestroy * 1.05,
    );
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

    expect(feedRenderDelta).toBeLessThanOrEqual(
      limitFor('feedScreenRenderDelta'),
    );
  });
});
