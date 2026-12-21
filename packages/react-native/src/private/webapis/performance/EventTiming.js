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
  PerformanceEntryJSON,
} from './PerformanceEntry';

import setWebInterfaceToStringTag from '../webidl/setWebInterfaceToStringTag';
import withIllegalConstructor, {
  getInternalConstructor,
} from '../webidl/withIllegalConstructor';
import PerformanceEntry from './PerformanceEntry';
import NativePerformance from './specs/NativePerformance';

const PerformanceEntryBase: typeof PerformanceEntry =
  getInternalConstructor(PerformanceEntry);

export type PerformanceEventTimingJSON = {
  ...PerformanceEntryJSON,
  processingStart: DOMHighResTimeStamp,
  processingEnd: DOMHighResTimeStamp,
  interactionId: number,
  ...
};

export interface PerformanceEventTimingInit extends PerformanceEntryInit {
  readonly processingStart?: DOMHighResTimeStamp;
  readonly processingEnd?: DOMHighResTimeStamp;
  readonly interactionId?: number;
}

class PerformanceEventTiming extends PerformanceEntryBase {
  #processingStart: DOMHighResTimeStamp;
  #processingEnd: DOMHighResTimeStamp;
  #interactionId: number;

  constructor(init: PerformanceEventTimingInit) {
    super('event', init);

    this.#processingStart = init.processingStart ?? 0;
    this.#processingEnd = init.processingEnd ?? 0;
    this.#interactionId = init.interactionId ?? 0;
  }

  // $FlowFixMe[unsafe-getters-setters]
  get processingStart(): DOMHighResTimeStamp {
    return this.#processingStart;
  }

  // $FlowFixMe[unsafe-getters-setters]
  get processingEnd(): DOMHighResTimeStamp {
    return this.#processingEnd;
  }

  // $FlowFixMe[unsafe-getters-setters]
  get interactionId(): number {
    return this.#interactionId;
  }

  toJSON(): PerformanceEventTimingJSON {
    return {
      ...super.toJSON(),
      processingStart: this.#processingStart,
      processingEnd: this.#processingEnd,
      interactionId: this.#interactionId,
    };
  }
}

export function createPerformanceEventTiming(
  init: PerformanceEventTimingInit,
): PerformanceEventTiming {
  return new PerformanceEventTiming(init);
}

const PublicPerformanceEventTiming: typeof PerformanceEventTiming =
  withIllegalConstructor(PerformanceEventTiming);
export {PublicPerformanceEventTiming as PerformanceEventTiming};

type EventCountsForEachCallbackType =
  | (() => void)
  | ((value: number) => void)
  | ((value: number, key: string) => void)
  | ((value: number, key: string, map: Map<string, number>) => void);

let cachedEventCounts: ?Map<string, number>;

function getCachedEventCounts(): Map<string, number> {
  if (cachedEventCounts) {
    return cachedEventCounts;
  }

  const eventCounts = new Map<string, number>(
    NativePerformance.getEventCounts() ?? [],
  );
  cachedEventCounts = eventCounts;

  global.queueMicrotask(() => {
    // To be consistent with the calls to the API from the same task,
    // but also not to refetch the data from native too often,
    // schedule to invalidate the cache later,
    // after the current task is guaranteed to have finished.
    cachedEventCounts = null;
  });

  return eventCounts;
}

/**
 * Implementation of the EventCounts Web Performance API
 * corresponding to the standard in
 * https://www.w3.org/TR/event-timing/#eventcounts
 */
class EventCounts {
  // $FlowFixMe[unsafe-getters-setters]
  get size(): number {
    return getCachedEventCounts().size;
  }

  entries(): IteratorObject<[string, number]> {
    return getCachedEventCounts().entries();
  }

  forEach(callback: EventCountsForEachCallbackType): void {
    return getCachedEventCounts().forEach(callback);
  }

  get(key: string): ?number {
    return getCachedEventCounts().get(key);
  }

  has(key: string): boolean {
    return getCachedEventCounts().has(key);
  }

  keys(): Iterator<string> {
    return getCachedEventCounts().keys();
  }

  values(): Iterator<number> {
    return getCachedEventCounts().values();
  }
}

export function createEventCounts(): EventCounts {
  return new EventCounts();
}

const PublicEventCounts: typeof EventCounts =
  withIllegalConstructor(EventCounts);
export {PublicEventCounts as EventCounts};

setWebInterfaceToStringTag(
  PerformanceEventTiming.prototype,
  'PerformanceEventTiming',
);
setWebInterfaceToStringTag(EventCounts.prototype, 'EventCounts');
