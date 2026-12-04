/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

/**
 * Launches HelloWorld on an iOS simulator several times and reads what its
 * launch probe (ios/HelloWorld/LaunchMetrics.m) recorded. See
 * scripts/measure-launch.md.
 */

import execa from 'execa';
import fs from 'node:fs';
import path from 'node:path';

const RESULTS_FILE = 'Documents/LaunchMetrics.jsonl';

export type LaunchResult = {
  runId: ?string,
  configuration: string,
  device: string,
  systemVersion: string,
  firstFrameMs: ?number,
  firstContentFrameMs: ?number,
  contentStableMs: ?number,
  contentInFirstFrame: boolean,
  firstFrameContentViews: number,
  finalContentViews: number,
  marks: {[name: string]: ?number},
  // [ms since process start, views in the windows, React views on screen,
  //  React views changed (0 or 1), what committed (0: run loop, 1: UIKit UI update)]
  events: Array<[number, number, number, number, number]>,
};

export type Stats = {
  median: number,
  p25: number,
  p75: number,
  min: number,
  max: number,
};

export type Summary = {
  label: string,
  launches: number,
  configuration: ?string,
  device: ?string,
  systemVersion: ?string,
  contentInFirstFrame: number,
  // Milliseconds since the probe started, before `main()`.
  metrics: {[name: string]: ?Stats},
};

export type Variant = {
  name: string,
  // Passed to the app on launch, like `-SomeDefault YES`.
  launchArgs: Array<string>,
};

export type MeasureOptions = {
  udid: string,
  bundleId: string,
  runs: number,
  warmup: number,
  durationMs: number,
  variants: Array<Variant>,
  // Notification names that the probe records as marks.
  marks: Array<string>,
  onLaunch?: (launch: number, total: number, variant: string) => void,
};

export type Measurement = {
  summaries: Array<Summary>,
  launches: {[variant: string]: Array<LaunchResult>},
  missing: number,
};

// The default metrics, in display order. Other marks follow them.
const METRICS = [
  'firstFrame',
  'firstContentFrame',
  'contentStable',
  'didFinishLaunching',
  'sceneWillConnect',
  'bundleLoaded',
  'contentDidAppear',
];

export function parseVariant(spec: string): Variant {
  const separator = spec.indexOf('=');
  if (separator === -1) {
    return {name: spec, launchArgs: []};
  }
  return {
    name: spec.slice(0, separator),
    launchArgs: spec
      .slice(separator + 1)
      .split(' ')
      .filter(arg => arg !== ''),
  };
}

function quantile(sorted: ReadonlyArray<number>, q: number): number {
  const position = (sorted.length - 1) * q;
  const lower = Math.floor(position);
  const upper = Math.ceil(position);
  return sorted[lower] + (sorted[upper] - sorted[lower]) * (position - lower);
}

export function stats(values: ReadonlyArray<?number>): ?Stats {
  const sorted: Array<number> = [];
  for (const value of values) {
    if (value != null) {
      sorted.push(value);
    }
  }
  sorted.sort((a, b) => a - b);
  if (sorted.length === 0) {
    return null;
  }
  return {
    median: quantile(sorted, 0.5),
    p25: quantile(sorted, 0.25),
    p75: quantile(sorted, 0.75),
    min: sorted[0],
    max: sorted[sorted.length - 1],
  };
}

// Times are from the probe's start, which is just before `main()`. The time
// before it is mostly the system loading the app, which is slow and noisy on a
// simulator, and does not depend on React Native.
function sinceStart(result: LaunchResult, ms: ?number): ?number {
  const start = result.marks.start;
  return ms != null && start != null ? ms - start : null;
}

export function summarize(
  label: string,
  results: ReadonlyArray<LaunchResult>,
): Summary {
  const metrics: {[name: string]: ?Stats} = {
    firstFrame: stats(results.map(r => sinceStart(r, r.firstFrameMs))),
    firstContentFrame: stats(
      results.map(r => sinceStart(r, r.firstContentFrameMs)),
    ),
    contentStable: stats(results.map(r => sinceStart(r, r.contentStableMs))),
  };
  const markNames = new Set<string>();
  for (const result of results) {
    for (const name of Object.keys(result.marks)) {
      if (name !== 'start') {
        markNames.add(name);
      }
    }
  }
  const ordered = [
    ...METRICS.filter(name => markNames.has(name)),
    ...[...markNames].filter(name => !METRICS.includes(name)).sort(),
  ];
  for (const name of ordered) {
    metrics[name] = stats(results.map(r => sinceStart(r, r.marks[name])));
  }
  metrics.beforeStart = stats(results.map(r => r.marks.start));
  return {
    label,
    launches: results.length,
    configuration: results[0]?.configuration,
    device: results[0]?.device,
    systemVersion: results[0]?.systemVersion,
    contentInFirstFrame: results.filter(r => r.contentInFirstFrame).length,
    metrics,
  };
}

function metricNames(summaries: ReadonlyArray<Summary>): Array<string> {
  const names: Array<string> = [];
  for (const summary of summaries) {
    for (const name of Object.keys(summary.metrics)) {
      if (!names.includes(name)) {
        names.push(name);
      }
    }
  }
  return names;
}

function formatStats(value: ?Stats): string {
  return value == null
    ? '-'
    : `${value.median.toFixed(1)} (${value.p25.toFixed(1)}–${value.p75.toFixed(1)})`;
}

function header(summaries: ReadonlyArray<Summary>): string {
  const first = summaries[0];
  return (
    `${first?.configuration ?? '?'}, ${first?.device ?? '?'}, ` +
    `iOS ${first?.systemVersion ?? '?'}. Medians (p25–p75), ms after the ` +
    'probe started (just before main()); beforeStart is from process start.'
  );
}

export function formatTable(summaries: ReadonlyArray<Summary>): string {
  const rows = [
    ['', ...summaries.map(s => s.label)],
    [
      'contentInFirstFrame',
      ...summaries.map(s => `${s.contentInFirstFrame}/${s.launches}`),
    ],
    ...metricNames(summaries).map(name => [
      name,
      ...summaries.map(s => formatStats(s.metrics[name])),
    ]),
  ];
  const widths = rows[0].map((_, column) =>
    Math.max(...rows.map(row => row[column].length)),
  );
  return [
    header(summaries),
    '',
    ...rows.map(row =>
      row
        .map((cell, column) =>
          column === 0
            ? cell.padEnd(widths[column])
            : cell.padStart(widths[column] + 2),
        )
        .join(''),
    ),
  ].join('\n');
}

export function formatMarkdown(summaries: ReadonlyArray<Summary>): string {
  const rows = [
    `| | ${summaries.map(s => s.label).join(' | ')} |`,
    `|---|${summaries.map(() => '---:').join('|')}|`,
    `| contentInFirstFrame | ${summaries.map(s => `${s.contentInFirstFrame}/${s.launches}`).join(' | ')} |`,
    ...metricNames(summaries).map(
      name =>
        `| ${name} | ${summaries.map(s => formatStats(s.metrics[name])).join(' | ')} |`,
    ),
  ];
  return ['### HelloWorld launch', '', header(summaries), '', ...rows].join(
    '\n',
  );
}

function simctl(args: Array<string>): string {
  return execa.sync('xcrun', ['simctl', ...args]).stdout.trim();
}

function terminate(udid: string, bundleId: string) {
  try {
    execa.sync('xcrun', ['simctl', 'terminate', udid, bundleId]);
  } catch {
    // The app is not running.
  }
}

function sleep(ms: number): Promise<void> {
  return new Promise(resolve => setTimeout(resolve, ms));
}

function readResults(udid: string, bundleId: string): Array<LaunchResult> {
  const container = simctl(['get_app_container', udid, bundleId, 'data']);
  const file = path.join(container, RESULTS_FILE);
  if (!fs.existsSync(file)) {
    return [];
  }
  return fs
    .readFileSync(file, 'utf8')
    .split('\n')
    .filter(line => line.trim() !== '')
    .map(line => JSON.parse(line));
}

/**
 * Returns the UDID of a booted simulator. With `simulator`, it uses the booted
 * iPhone simulator, or else boots the iPhone with the newest iOS version.
 */
export function bootSimulator(nameOrUDID: string): string {
  const json = JSON.parse(
    simctl(['list', 'devices', 'iPhone', 'available', '--json']),
  );
  // Keys are runtimes, such as com.apple.CoreSimulator.SimRuntime.iOS-18-4.
  const runtimes = Object.keys(json.devices).sort((a, b) =>
    b.localeCompare(a, 'en', {numeric: true}),
  );
  const devices: Array<{udid: string, name: string, state: string}> =
    runtimes.flatMap(runtime => json.devices[runtime]);
  const device =
    nameOrUDID === 'simulator'
      ? (devices.find(d => d.state === 'Booted') ?? devices[0])
      : devices.find(d => d.udid === nameOrUDID || d.name === nameOrUDID);
  if (device == null) {
    throw new Error(`No available iPhone simulator matches '${nameOrUDID}'.`);
  }
  // Boots the simulator if it is not booted, and waits until it has booted.
  simctl(['bootstatus', device.udid, '-b']);
  return device.udid;
}

export function installApp(udid: string, appPath: string) {
  simctl(['install', udid, appPath]);
}

/**
 * Launches the app `warmup + runs` times for each variant. The launches of the
 * variants are interleaved, so that they share the state of the machine.
 */
export async function measureLaunch(
  options: MeasureOptions,
): Promise<Measurement> {
  const {udid, bundleId, runs, warmup, durationMs, variants} = options;
  const runId = `launch-${Date.now()}`;
  const total = warmup + runs;
  for (let i = 0; i < total; i++) {
    for (const variant of variants) {
      options.onLaunch?.(i + 1, total, variant.name);
      terminate(udid, bundleId);
      // Let the simulator settle after the previous launch.
      await sleep(500);
      simctl([
        'launch',
        udid,
        bundleId,
        '-LaunchMetrics',
        'YES',
        '-LaunchMetricsRunId',
        `${runId}-${variant.name}-${i}`,
        '-LaunchMetricsDurationMs',
        String(durationMs),
        ...(options.marks.length > 0
          ? ['-LaunchMetricsMarks', options.marks.join(',')]
          : []),
        ...variant.launchArgs,
      ]);
      // The app writes its result `durationMs` after the process started.
      await sleep(durationMs + 700);
    }
  }
  terminate(udid, bundleId);

  const byRunId = new Map<?string, LaunchResult>(
    readResults(udid, bundleId).map(result => [result.runId, result]),
  );
  const summaries: Array<Summary> = [];
  const launches: {[variant: string]: Array<LaunchResult>} = {};
  let missing = 0;
  for (const variant of variants) {
    const results: Array<LaunchResult> = [];
    for (let i = warmup; i < total; i++) {
      const result = byRunId.get(`${runId}-${variant.name}-${i}`);
      if (result != null) {
        results.push(result);
      }
    }
    missing += runs - results.length;
    launches[variant.name] = results;
    summaries.push(summarize(variant.name, results));
  }
  return {summaries, launches, missing};
}
