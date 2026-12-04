/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 * @noflow
 */

'use strict';

const {
  formatMarkdown,
  parseVariant,
  stats,
  summarize,
} = require('../launchMetrics');

function launch(overrides) {
  return {
    runId: 'run',
    configuration: 'Release',
    device: 'iPhone18,1',
    systemVersion: '26.0',
    firstFrameMs: 260,
    firstContentFrameMs: 300,
    contentStableMs: 320,
    contentInFirstFrame: false,
    firstFrameContentViews: 0,
    finalContentViews: 4,
    marks: {start: 200, bundleLoaded: 240},
    events: [],
    ...overrides,
  };
}

describe('parseVariant', () => {
  it('takes a name alone', () => {
    expect(parseVariant('base')).toEqual({name: 'base', launchArgs: []});
  });

  it('splits the launch arguments', () => {
    expect(parseVariant('fast=-A YES  -B NO')).toEqual({
      name: 'fast',
      launchArgs: ['-A', 'YES', '-B', 'NO'],
    });
  });
});

describe('stats', () => {
  it('ignores missing values', () => {
    expect(stats([4, null, 1, 3, 2, undefined])).toEqual({
      median: 2.5,
      p25: 1.75,
      p75: 3.25,
      min: 1,
      max: 4,
    });
  });

  it('is null without values', () => {
    expect(stats([null])).toBeNull();
  });
});

describe('summarize', () => {
  it('reports times after the probe started', () => {
    const summary = summarize('base', [
      launch(),
      launch({
        firstContentFrameMs: 260,
        contentInFirstFrame: true,
        marks: {start: 210, bundleLoaded: 250, custom: 300},
      }),
    ]);
    expect(summary.launches).toBe(2);
    expect(summary.contentInFirstFrame).toBe(1);
    expect(summary.metrics.firstFrame?.median).toBe(55);
    expect(summary.metrics.firstContentFrame?.median).toBe(75);
    expect(summary.metrics.bundleLoaded?.median).toBe(40);
    expect(summary.metrics.beforeStart?.median).toBe(205);
    // Marks that only some launches have are kept, after the default ones.
    expect(Object.keys(summary.metrics)).toEqual([
      'firstFrame',
      'firstContentFrame',
      'contentStable',
      'bundleLoaded',
      'custom',
      'beforeStart',
    ]);
  });

  it('formats a Markdown table with one column for each variant', () => {
    const markdown = formatMarkdown([
      summarize('a', [launch()]),
      summarize('b', [launch({firstFrameMs: 250})]),
    ]);
    expect(markdown).toContain('| | a | b |');
    expect(markdown).toContain(
      '| firstFrame | 60.0 (60.0–60.0) | 50.0 (50.0–50.0) |',
    );
  });
});
