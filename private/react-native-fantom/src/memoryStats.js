/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

export function getJSAllocatedBytes(): number {
  global.gc();
  const allocatedBytes =
    global.HermesInternal?.getInstrumentedStats?.().js_allocatedBytes;
  if (typeof allocatedBytes !== 'number') {
    throw new Error('Expected Hermes to report numeric js_allocatedBytes');
  }
  return allocatedBytes;
}

// The generated entrypoint imports this module before loading Fantom setup.
// The startup sample took under 2 ms in dev and opt on x86_64, so it is cheap
// enough to take once per bundle without an opt-in.
const allocatedBytesBeforeFantomSetup = getJSAllocatedBytes();

export function getJSAllocatedBytesBeforeFantomSetup(): number {
  return allocatedBytesBeforeFantomSetup;
}
