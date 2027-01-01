/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @noflow
 * @format
 */

const {
  collectFlows,
  collectScreenshots,
  failedFlowsFromJUnit,
  flowsMissingScreenshots,
  maestroArgs,
} = require('../visual/capture');
const {environmentKey} = require('../visual/manifest');
const {ANDROID_ENVIRONMENT} = require('./__fixtures__/visual');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');

describe('visual capture', () => {
  let directory;

  beforeEach(() => {
    directory = fs.mkdtempSync(path.join(os.tmpdir(), 'visual-test-'));
  });

  afterEach(() => {
    fs.rmSync(directory, {recursive: true, force: true});
  });

  describe('environmentKey', () => {
    test('is readable and stable', () => {
      expect(environmentKey('android', ANDROID_ENVIRONMENT)).toMatch(
        /^android-api35-x86-64-1080x2400-420dpi-[0-9a-f]{8}$/,
      );
      expect(environmentKey('android', {...ANDROID_ENVIRONMENT})).toBe(
        environmentKey('android', ANDROID_ENVIRONMENT),
      );
    });

    test.each([
      ['fontScale', '1.15'],
      ['emulatorVersion', '37.3.1'],
    ])('changes when %s drifts', (property, value) => {
      expect(
        environmentKey('android', {...ANDROID_ENVIRONMENT, [property]: value}),
      ).not.toBe(environmentKey('android', ANDROID_ENVIRONMENT));
    });

    test('ignores properties that are only recorded', () => {
      expect(
        environmentKey('ios', {
          runtime: 'iOS-26-2',
          deviceType: 'iPhone-17-Pro',
          appearance: 'light',
          contentSizeCategory: 'large',
          locale: 'en_US',
          xcode: 'Xcode 26.2',
        }),
      ).toBe(
        environmentKey('ios', {
          runtime: 'iOS-26-2',
          deviceType: 'iPhone-17-Pro',
          appearance: 'light',
          contentSizeCategory: 'large',
          locale: 'en_US',
          xcode: 'Xcode 26.3',
        }),
      );
    });
    test('names iOS keys by runtime and device', () => {
      expect(
        environmentKey('ios', {
          runtime: 'iOS-26-2',
          deviceType: 'iPhone-17-Pro',
        }),
      ).toMatch(/^ios-26-2-iphone-17-pro-[0-9a-f]{8}$/);
    });
  });

  describe('capture', () => {
    test('collects top-level flows in order and ignores other files', () => {
      fs.writeFileSync(path.join(directory, 'b.yml'), '');
      fs.writeFileSync(path.join(directory, 'a.yaml'), '');
      fs.writeFileSync(path.join(directory, 'notes.md'), '');
      fs.mkdirSync(path.join(directory, 'helpers'));
      fs.writeFileSync(path.join(directory, 'helpers/open.yml'), '');
      expect(collectFlows(directory)).toEqual([
        path.join(directory, 'a.yaml'),
        path.join(directory, 'b.yml'),
      ]);
    });

    test('rejects flows Maestro would report under the same name', () => {
      fs.writeFileSync(path.join(directory, 'a.yml'), '');
      fs.writeFileSync(path.join(directory, 'a.yaml'), '');
      expect(() => collectFlows(directory)).toThrow("both report as 'a'");
    });

    test('reads failed flows from a Maestro JUnit report', () => {
      const flows = ['/flows/text-a.yml', '/flows/text-b.yml', '/flows/c.yml'];
      const report = [
        '<testcase id="text-b" name="text-b" file="/flows/text-b.yml" status="ERROR">',
        '<testcase id="text-a" name="text-a" file="/flows/text-a.yml" status="SUCCESS"/>',
        '<testcase id="c" name="c" status="ERROR">',
      ].join('\n');
      expect(failedFlowsFromJUnit(report, flows)).toEqual([
        '/flows/text-b.yml',
        '/flows/c.yml',
      ]);
      expect(() =>
        failedFlowsFromJUnit('<testcase name="other" status="ERROR">', flows),
      ).toThrow("unknown flow 'other'");
      expect(failedFlowsFromJUnit('', flows)).toEqual([]);
    });

    test.each([
      [1, undefined, false],
      [2, 'UDID', true],
    ])('builds Maestro arguments for attempt %d', (attempt, udid, reuse) => {
      const args = maestroArgs({
        flows: ['/f/a.yml', '/f/b.yml'],
        appId: 'com.example',
        runDir: '/runs/attempt',
        reportPath: '/r.xml',
        udid,
        attempt,
      });
      expect(
        args.slice(args.indexOf('test'), args.indexOf('test') + 3),
      ).toEqual(['test', '/f/a.yml', '/f/b.yml']);
      expect(args).toEqual(
        expect.arrayContaining([
          '--format=junit',
          '--output=/r.xml',
          '--test-output-dir=/runs/attempt',
          'APP_ID=com.example',
          'VISUAL_OUTPUT_DIR=visual',
        ]),
      );
      expect(args.includes('--no-reinstall-driver')).toBe(reuse);
      expect(args.includes('--udid=UDID')).toBe(udid != null);
    });
  });

  describe('collectScreenshots', () => {
    const write = (file, contents) => {
      fs.mkdirSync(path.dirname(file), {recursive: true});
      fs.writeFileSync(file, contents);
    };

    test("copies each flow's screenshots from Maestro's run folder", () => {
      const runDir = path.join(directory, 'run');
      const outputDir = path.join(directory, 'out');
      const run = path.join(runDir, '2026-12-09_151233');
      write(
        path.join(run, 'border/takeScreenshot/visual/border/a/default.png'),
        'a',
      );
      write(
        path.join(run, 'switch/takeScreenshot/visual/switch/b/toggled.png'),
        'b',
      );
      write(path.join(run, 'switch/takeScreenshot/other/ignored.png'), 'x');
      write(path.join(run, 'switch/logs/maestro.log'), 'log');
      write(path.join(outputDir, 'border/a/default.png'), 'earlier attempt');

      collectScreenshots(runDir, outputDir);

      expect(
        fs.readFileSync(path.join(outputDir, 'border/a/default.png'), 'utf8'),
      ).toBe('a');
      expect(
        fs.readFileSync(path.join(outputDir, 'switch/b/toggled.png'), 'utf8'),
      ).toBe('b');
      expect(fs.existsSync(path.join(outputDir, 'ignored.png'))).toBe(false);
    });

    test('does nothing when Maestro wrote no run folder', () => {
      expect(() =>
        collectScreenshots(path.join(directory, 'missing'), directory),
      ).not.toThrow();
    });
  });

  describe('flowsMissingScreenshots', () => {
    test('finds flows with none of their screenshots in the output', () => {
      const outputDir = path.join(directory, 'out');
      const flow = (name, ids) => {
        const file = path.join(directory, `${name}.yml`);
        fs.writeFileSync(
          file,
          ids
            .map(id => `- takeScreenshot: \${VISUAL_OUTPUT_DIR}/${id}\n`)
            .join(''),
        );
        return file;
      };
      const captured = flow('captured', ['a/b/one', 'a/b/ios-only']);
      const missing = flow('missing', ['c/d/one']);
      const noScreenshots = flow('none', []);
      fs.mkdirSync(path.join(outputDir, 'a/b'), {recursive: true});
      fs.writeFileSync(path.join(outputDir, 'a/b/one.png'), '');

      expect(
        flowsMissingScreenshots([captured, missing, noScreenshots], outputDir),
      ).toEqual([missing]);
    });
  });
});
