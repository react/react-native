/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import {polyfillGlobal} from '../../../Libraries/Utilities/PolyfillFunctions';

let initialized = false;

export default function setUpPerformance() {
  if (initialized) {
    return;
  }

  initialized = true;

  const {
    createPerformance,
    default: Performance,
  } = require('../webapis/performance/Performance');

  // $FlowExpectedError[cannot-write]
  global.performance = createPerformance();

  // Creating `performance` already loads these modules.
  const {
    EventCounts,
    PerformanceEventTiming,
  } = require('../webapis/performance/EventTiming');
  const PerformanceEntry =
    require('../webapis/performance/PerformanceEntry').default;
  for (const [name, value] of Object.entries({
    EventCounts,
    Performance,
    PerformanceEntry,
    PerformanceEventTiming,
  })) {
    Object.defineProperty(globalThis, name, {
      value,
      configurable: true,
      enumerable: true,
      writable: true,
    });
  }

  polyfillGlobal(
    'PerformanceLongTaskTiming',
    () => require('../webapis/performance/LongTasks').PerformanceLongTaskTiming,
  );

  polyfillGlobal(
    'PerformanceMark',
    () => require('../webapis/performance/UserTiming').PerformanceMark,
  );

  polyfillGlobal(
    'PerformanceMeasure',
    () => require('../webapis/performance/UserTiming').PerformanceMeasure,
  );

  polyfillGlobal(
    'PerformanceObserver',
    () =>
      require('../webapis/performance/PerformanceObserver').PerformanceObserver,
  );

  polyfillGlobal(
    'PerformanceObserverEntryList',
    () =>
      require('../webapis/performance/PerformanceObserver')
        .PerformanceObserverEntryList,
  );

  polyfillGlobal(
    'PerformanceResourceTiming',
    () => require('../webapis/performance/ResourceTiming').default,
  );

  polyfillGlobal(
    'TaskAttributionTiming',
    () => require('../webapis/performance/LongTasks').TaskAttributionTiming,
  );
}
