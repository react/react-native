/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict
 * @format
 */

import type {
  PerformanceEntryInit,
  PerformanceEntryJSON,
} from './PerformanceEntry';

import setWebInterfaceToStringTag from '../webidl/setWebInterfaceToStringTag';
import withIllegalConstructor, {
  getInternalConstructor,
} from '../webidl/withIllegalConstructor';
import PerformanceEntry from './PerformanceEntry';

const PerformanceEntryBase: typeof PerformanceEntry =
  getInternalConstructor(PerformanceEntry);

export type PerformanceLongTaskTimingJSON = {
  ...PerformanceEntryJSON,
  attribution: ReadonlyArray<TaskAttributionTiming>,
  ...
};

class TaskAttributionTiming extends PerformanceEntryBase {}

export function createTaskAttributionTiming(
  init: PerformanceEntryInit,
): TaskAttributionTiming {
  return new TaskAttributionTiming('longtask', init);
}

const PublicTaskAttributionTiming: typeof TaskAttributionTiming =
  withIllegalConstructor(TaskAttributionTiming);
export {PublicTaskAttributionTiming as TaskAttributionTiming};

const EMPTY_ATTRIBUTION: ReadonlyArray<TaskAttributionTiming> =
  Object.preventExtensions([]);

export interface PerformanceLongTaskTimingInit extends PerformanceEntryInit {}

class PerformanceLongTaskTiming extends PerformanceEntryBase {
  constructor(init: PerformanceEntryInit) {
    super('longtask', init);
  }

  // $FlowFixMe[unsafe-getters-setters]
  get attribution(): ReadonlyArray<TaskAttributionTiming> {
    return EMPTY_ATTRIBUTION;
  }

  toJSON(): PerformanceLongTaskTimingJSON {
    return {
      ...super.toJSON(),
      attribution: this.attribution,
    };
  }
}

export function createPerformanceLongTaskTiming(
  init: PerformanceEntryInit,
): PerformanceLongTaskTiming {
  return new PerformanceLongTaskTiming(init);
}

const PublicPerformanceLongTaskTiming: typeof PerformanceLongTaskTiming =
  withIllegalConstructor(PerformanceLongTaskTiming);
export {PublicPerformanceLongTaskTiming as PerformanceLongTaskTiming};

setWebInterfaceToStringTag(
  TaskAttributionTiming.prototype,
  'TaskAttributionTiming',
);
setWebInterfaceToStringTag(
  PerformanceLongTaskTiming.prototype,
  'PerformanceLongTaskTiming',
);
