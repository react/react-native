/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 * @oncall react_native
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import type {TestOptions} from '@react-native/fantom/src/Benchmark';

import NativeFantomTestSpecificMethods from '../../../testing/fantom/specs/NativeFantomTestSpecificMethods';
import * as Fantom from '@react-native/fantom';

const NUMBER_OF_TASKS_TO_SCHEDULE = 100;
const noop = () => {};
const takeFunctionAndNoop = NativeFantomTestSpecificMethods.takeFunctionAndNoop;

Fantom.unstable_benchmark
  .suite('RuntimeScheduler', {
    minIterations: 100000,
  })
  .test(`call ${NUMBER_OF_TASKS_TO_SCHEDULE} noop JSI methods`, () => {
    for (let i = 0; i < NUMBER_OF_TASKS_TO_SCHEDULE; i++) {
      takeFunctionAndNoop(noop);
    }
  })
  .test(
    `schedule ${NUMBER_OF_TASKS_TO_SCHEDULE} tasks`,
    () => {
      for (let i = 0; i < NUMBER_OF_TASKS_TO_SCHEDULE; i++) {
        Fantom.scheduleTask(noop);
      }
    },
    {
      afterEach: () => {
        // Will flush the queue
        Fantom.runWorkLoop();
      },
    },
  )
  .test(
    `run ${NUMBER_OF_TASKS_TO_SCHEDULE} scheduled tasks`,
    () => {
      // Will flush the queue
      Fantom.runWorkLoop();
    },
    {
      beforeEach: () => {
        for (let i = 0; i < NUMBER_OF_TASKS_TO_SCHEDULE; i++) {
          Fantom.scheduleTask(noop);
        }
      },
    },
  )
  .test(`schedule and run ${NUMBER_OF_TASKS_TO_SCHEDULE} tasks`, () => {
    for (let i = 0; i < NUMBER_OF_TASKS_TO_SCHEDULE; i++) {
      Fantom.runTask(noop);
    }
  });

for (const count of [100, 1000]) {
  let completed = 0;
  let resolvedValues: Array<number> = [];
  const expectedValues = Array.from({length: count}, (_, i) => i + 1);
  const verifyCompleted = () => {
    expect(completed).toBe(count);
  };
  const options: TestOptions = {
    beforeAll: () => {
      expect(global.HermesInternal?.hasPromise?.()).toBe(true);
    },
    beforeEach: () => {
      completed = 0;
    },
    afterEach: verifyCompleted,
  };

  Fantom.unstable_benchmark
    .suite(`Promise microtasks (${count} operations)`, {
      minTestExecutionTimeMs: 1000,
      minWarmupIterations: 100,
    })
    .test(
      'Promise.then chain',
      () => {
        Fantom.runTask(() => {
          let promise = Promise.resolve(0);
          for (let i = 0; i < count; i++) {
            promise = promise.then(value => value + 1);
          }
          void promise.then(value => {
            completed = value;
          });
        });
      },
      options,
    )
    .test(
      'Promise.all fan-out',
      () => {
        Fantom.runTask(() => {
          const promises = [];
          for (let i = 0; i < count; i++) {
            promises.push(Promise.resolve(i).then(value => value + 1));
          }
          void Promise.all(promises).then(values => {
            resolvedValues = values;
            completed = values.length;
          });
        });
      },
      {
        ...options,
        afterEach: () => {
          verifyCompleted();
          expect(resolvedValues).toEqual(expectedValues);
        },
      },
    )
    .test(
      'serial async/await',
      () => {
        Fantom.runTask(() => {
          async function run() {
            let value = 0;
            for (let i = 0; i < count; i++) {
              value += await Promise.resolve(1);
            }
            completed = value;
          }
          void run();
        });
      },
      options,
    )
    .test(
      'queueMicrotask control',
      () => {
        Fantom.runTask(() => {
          for (let i = 0; i < count; i++) {
            queueMicrotask(() => {
              completed++;
            });
          }
        });
      },
      options,
    );
}
