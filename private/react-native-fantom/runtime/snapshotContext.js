/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type Screenshot from '../src/Screenshot';
import type {ScreenshotConfig} from './ScreenshotContext';

import {screenshotContext} from './ScreenshotContext';
import {diff} from 'jest-diff';

export type SnapshotConfig = {
  updateSnapshot: 'all' | 'new' | 'none',
  data: {[key: string]: string},
  screenshots?: ScreenshotConfig,
};

export type TestSnapshotResults = {
  [key: string]:
    | {
        pass: true,
      }
    | {
        pass: false,
        value: string,
      },
};

export type InlineSnapshotResult =
  | {pass: true}
  | {pass: false, isNew: boolean, value: string, stackTrace: string};

export type TestInlineSnapshotResults = Array<InlineSnapshotResult>;

const INDENTATION_REGEX: RegExp = /^([^\S\n]*)\S/m;

let snapshotConfig: ?SnapshotConfig;

// Add extra line breaks at beginning and end of multiline snapshot
// to make the content easier to read.
const addExtraLineBreaks = (string: string): string =>
  string.includes('\n') ? `\n${string}\n` : string;

// Strips source-code indentation from inline snapshot template literals.
// Matches jest-snapshot's stripAddedIndentation implementation.
function stripAddedIndentation(inlineSnapshot: string): string {
  const match = inlineSnapshot.match(INDENTATION_REGEX);
  if (!match || !match[1]) {
    return inlineSnapshot;
  }

  const indentation = match[1];
  const lines = inlineSnapshot.split('\n');

  if (lines.length <= 2) {
    return inlineSnapshot;
  }

  if (lines[0].trim() !== '' || lines[lines.length - 1].trim() !== '') {
    return inlineSnapshot;
  }

  for (let i = 1; i < lines.length - 1; i++) {
    if (lines[i] !== '') {
      if (lines[i].indexOf(indentation) !== 0) {
        return inlineSnapshot;
      }
      lines[i] = lines[i].substring(indentation.length);
    }
  }

  lines[lines.length - 1] = '';
  return lines.join('\n');
}

type SnapshotState = {
  testFullName: string,
  snapshotResults: TestSnapshotResults,
  inlineSnapshotResults: TestInlineSnapshotResults,
};

class SnapshotContext {
  #snapshotState: ?SnapshotState = null;
  // Like Jest, count `toMatchSnapshot` calls per test full name across the
  // whole test file, so tests that share a full name get distinct keys.
  #callCounts: Map<string, number> = new Map();

  resetCallCounts() {
    this.#callCounts = new Map();
  }

  setTargetTest(testFullName: string) {
    this.#snapshotState = {
      testFullName,
      snapshotResults: {},
      inlineSnapshotResults: [],
    };
  }

  toMatchSnapshot(
    received: string,
    label: ?string,
    screenshot?: Screenshot,
  ): void {
    const snapshotState = this.#snapshotState;
    if (snapshotState == null) {
      throw new Error(
        'Snapshot state is not set, call `setTargetTest()` first',
      );
    }
    const config = snapshotConfig;
    if (config == null) {
      throw new Error(
        'Snapshot config is not set. Did you forget to call `setupSnapshotConfig`?',
      );
    }
    const callCount =
      (this.#callCounts.get(snapshotState.testFullName) ?? 0) + 1;
    this.#callCounts.set(snapshotState.testFullName, callCount);
    const key = `${snapshotState.testFullName}${label != null ? `: ${label}` : ''} ${callCount}`;
    const snapshot = config.data[key];
    const isNew = snapshot == null;
    let pass = snapshot === received;
    if (screenshot != null) {
      pass = screenshotContext.record(screenshot, key, pass, isNew);
    }
    snapshotState.snapshotResults[key] = pass
      ? {pass: true}
      : {pass: false, value: received};
    if (
      pass ||
      config.updateSnapshot === 'all' ||
      (isNew && config.updateSnapshot === 'new')
    ) {
      return;
    }
    const message = isNew
      ? `Expected to have snapshot \`${key}\` but it was not found.`
      : `Expected to match snapshot.\n${diff(snapshot, received) ?? 'Failed to compare output'}`;
    if (screenshot != null) {
      throw new ScreenshotSnapshotError(
        `${message}\n${screenshotContext.getFailureMessage()}`,
        isNew
          ? `Expected to have screenshot snapshot \`${key}\` but it was not found.`
          : 'Expected to match screenshot snapshot.',
      );
    }
    throw new Error(message);
  }

  toMatchInlineSnapshot(
    received: string,
    inlineSnapshot: string | void,
    stackTrace: string,
  ): void {
    const snapshotState = this.#snapshotState;
    if (snapshotState == null) {
      throw new Error(
        'Snapshot state is not set, call `setTargetTest()` first',
      );
    }

    if (snapshotConfig == null) {
      throw new Error(
        'Snapshot config is not set. Did you forget to call `setupSnapshotConfig`?',
      );
    }

    const updateSnapshot = snapshotConfig.updateSnapshot;
    const receivedSerialized = addExtraLineBreaks(received);

    if (inlineSnapshot === undefined) {
      // First run - no inline snapshot yet
      snapshotState.inlineSnapshotResults.push({
        pass: false,
        isNew: true,
        value: receivedSerialized,
        stackTrace,
      });

      if (updateSnapshot === 'none') {
        throw new Error(
          'New inline snapshot was not written. The update flag must be explicitly passed to write a new snapshot.\n\nThis is likely because this test is run in a continuous integration (CI) environment in which snapshots are not written by default.',
        );
      }

      return;
    }

    const expected = stripAddedIndentation(inlineSnapshot);

    if (receivedSerialized === expected) {
      snapshotState.inlineSnapshotResults.push({pass: true});
      return;
    }

    // Mismatch
    snapshotState.inlineSnapshotResults.push({
      pass: false,
      isNew: false,
      value: receivedSerialized,
      stackTrace,
    });

    if (updateSnapshot !== 'all') {
      const diffResult =
        diff(expected, receivedSerialized) ?? 'Failed to compare output';
      throw new Error(`Expected to match inline snapshot.\n${diffResult}`);
    }
  }

  getSnapshotResults(): TestSnapshotResults {
    return {...this.#snapshotState?.snapshotResults};
  }

  getInlineSnapshotResults(): TestInlineSnapshotResults {
    return [...(this.#snapshotState?.inlineSnapshotResults ?? [])];
  }
}

export class ScreenshotSnapshotError extends Error {
  previewError: Error;

  constructor(message: string, previewMessage: string) {
    super(message);
    this.previewError = new Error(previewMessage);
  }

  getPreviewMessage(): string {
    return this.previewError.stack ?? this.previewError.message;
  }
}

export const snapshotContext: SnapshotContext = new SnapshotContext();

export function setupSnapshotConfig(config: SnapshotConfig) {
  snapshotConfig = config;
  snapshotContext.resetCallCounts();
  screenshotContext.configure(config.screenshots);
}
