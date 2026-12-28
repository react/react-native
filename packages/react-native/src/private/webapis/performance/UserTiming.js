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
  DOMHighResTimeStamp,
  PerformanceEntryInit,
} from './PerformanceEntry';
import type {
  ExtensionMarkerPayload,
  ExtensionTrackEntryPayload,
} from './UserTimingExtensibility';

import setWebInterfaceToStringTag from '../webidl/setWebInterfaceToStringTag';
import withIllegalConstructor, {
  getInternalConstructor,
} from '../webidl/withIllegalConstructor';
import PerformanceEntry from './PerformanceEntry';
import NativePerformance from './specs/NativePerformance';

const PerformanceEntryBase: typeof PerformanceEntry =
  getInternalConstructor(PerformanceEntry);

const {now} = NativePerformance;

export type DetailType =
  | unknown
  // This will effectively ignored by Flow (mixed | anything = mixed)
  // but we'll use it as documentation for how to use the extensibility API.
  | {devtools?: ExtensionMarkerPayload | ExtensionTrackEntryPayload, ...};

export interface PerformanceMarkOptions {
  readonly detail?: DetailType;
  readonly startTime?: DOMHighResTimeStamp;
}

export type TimeStampOrName = DOMHighResTimeStamp | string;

export interface PerformanceMeasureInit extends PerformanceEntryInit {
  readonly detail?: DetailType;
}

class PerformanceMarkTemplate extends PerformanceEntryBase {
  // We don't use private fields because they're significantly slower to
  // initialize on construction and to access.
  __detail: DetailType;

  // This constructor isn't really used. See `PerformanceMark` below.
  constructor(markName: string, markOptions?: PerformanceMarkOptions) {
    super('mark', {
      name: markName,
      startTime: markOptions?.startTime ?? now(),
      duration: 0,
    });

    this.__detail = markOptions?.detail ?? null;
  }

  // $FlowFixMe[unsafe-getters-setters]
  get detail(): DetailType {
    return this.__detail;
  }
}

// This is the real value we're exporting where we define the class a function
// so we don't need to call `super()` and we can avoid the performance penalty
// of the current code transpiled with Babel.
// We should remove this when we have built-in support for classes in the
// runtime.
export const PerformanceMark: typeof PerformanceMarkTemplate =
  // $FlowExpectedError[incompatible-type]
  function PerformanceMark(
    this: PerformanceMarkTemplate,
    markName: string,
    markOptions?: PerformanceMarkOptions,
  ) {
    this.__entryType = 'mark';
    this.__name = markName;
    this.__startTime = markOptions?.startTime ?? now();
    this.__duration = 0;

    this.__detail = markOptions?.detail ?? null;
  };

PerformanceMark.prototype = PerformanceMarkTemplate.prototype;
Object.defineProperty(PerformanceMark.prototype, 'constructor', {
  value: PerformanceMark,
  configurable: true,
  writable: true,
});

class PerformanceMeasureTemplate extends PerformanceEntryBase {
  // We don't use private fields because they're significantly slower to
  // initialize on construction and to access.
  __detail: DetailType;

  // This constructor isn't really used. See `PerformanceMeasure` below.
  constructor(init: PerformanceMeasureInit) {
    super('measure', init);

    this.__detail = init?.detail ?? null;
  }

  // $FlowFixMe[unsafe-getters-setters]
  get detail(): DetailType {
    return this.__detail;
  }
}

// We do the same here as we do for `PerformanceMark` for performance reasons.
const PerformanceMeasure: typeof PerformanceMeasureTemplate =
  // $FlowExpectedError[incompatible-type]
  function PerformanceMeasure(
    this: PerformanceMeasureTemplate,
    init: PerformanceMeasureInit,
  ) {
    this.__entryType = 'measure';
    this.__name = init.name;
    this.__startTime = init.startTime;
    this.__duration = init.duration;

    this.__detail = init.detail ?? null;
  };

PerformanceMeasure.prototype = PerformanceMeasureTemplate.prototype;

export function createPerformanceMeasure(
  init: PerformanceMeasureInit,
): PerformanceMeasureTemplate {
  return new PerformanceMeasure(init);
}

const PublicPerformanceMeasure: typeof PerformanceMeasure =
  withIllegalConstructor(PerformanceMeasure);
export {PublicPerformanceMeasure as PerformanceMeasure};

setWebInterfaceToStringTag(PerformanceMark.prototype, 'PerformanceMark');
setWebInterfaceToStringTag(PerformanceMeasure.prototype, 'PerformanceMeasure');
