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

'use strict';

import type {CheckResult, Finding} from './hostPlatformCheck';

const {Verdict, checkPatch, isCalendarDate} = require('./hostPlatformCheck');
const fs = require('node:fs');
const path = require('node:path');
const {parseArgs} = require('node:util');

const DEFAULT_EXCEPTIONS = path.join(__dirname, 'exceptions.json');

const HELP = `
  Usage: git diff main | node ./scripts/host-platform-check [options]
         node ./scripts/host-platform-check --patch <file> [options]

  Advisory check for new direct host dependencies (host #if checks, host SDK
  or platform-folder includes, native files, per-host build selection) in
  shared renderer code under packages/react-native/ReactCommon/react/renderer.
  It only reports; nothing runs it automatically.

  Options:
    --patch <file>       Unified diff to check (default: stdin)
    --exceptions <file>  Dated exceptions (default: exceptions.json beside this script)
    --as-of <date>       YYYY-MM-DD used to expire exceptions (default: today, UTC)
    --json               Print the full result as JSON
    --help               Show this help

  Exit codes: 0 no new host dependencies or no shared renderer files touched,
  1 new host dependencies reported, 2 the input could not be fully checked.
`;

const EXIT_CODES = {
  [Verdict.CLEAN]: 0,
  [Verdict.NOT_APPLICABLE]: 0,
  [Verdict.NEW_HOST_DEPENDENCIES]: 1,
  [Verdict.UNKNOWN]: 2,
};

function formatFinding(finding: Finding): Array<string> {
  const lines = [
    `  ${finding.rule}  ${finding.path}`,
    `    ${finding.text}`,
    `    ${finding.why}`,
  ];
  if (finding.expiredException != null) {
    lines.push(`    Exception "${finding.expiredException}" has expired.`);
  }
  if (finding.note != null) {
    lines.push(`    ${finding.note}`);
  }
  return lines;
}

function formatResult(result: CheckResult): string {
  const lines = [`host-platform-check: ${result.verdict} (advisory)`];
  if (result.verdict === Verdict.UNKNOWN) {
    lines.push('The input could not be fully checked:');
    lines.push(...result.problems.map(problem => `  ${problem}`));
  }
  if (result.verdict === Verdict.NOT_APPLICABLE) {
    lines.push('No shared renderer files changed.');
  }
  if (result.findings.length > 0) {
    lines.push(
      `${result.findings.length} new host dependenc${result.findings.length === 1 ? 'y' : 'ies'} in shared renderer code:`,
    );
    for (const finding of result.findings) {
      lines.push(...formatFinding(finding));
    }
  }
  if (result.totalDidNotGrow) {
    lines.push(
      'The total did not grow, but removals elsewhere do not cancel new host dependencies.',
    );
  }
  if (result.removed.length > 0) {
    lines.push(`Removed: ${result.removed.length}.`);
  }
  if (result.excepted.length > 0) {
    lines.push(
      `Covered by an exception: ${result.excepted.map(f => `${f.path} (${f.exception ?? ''})`).join(', ')}.`,
    );
  }
  if (result.info.length > 0) {
    lines.push(
      `Info, not counted: ${result.info.map(f => f.rule).join(', ')}.`,
    );
  }
  for (const {exception, problem} of result.exceptionProblems) {
    lines.push(`Ignored exception "${exception}": ${problem}.`);
  }
  return lines.join('\n');
}

function readExceptions(file: string): ReadonlyArray<unknown> {
  const parsed: unknown = JSON.parse(fs.readFileSync(file, 'utf8'));
  if (
    parsed != null &&
    typeof parsed === 'object' &&
    !Array.isArray(parsed) &&
    Array.isArray(parsed.exceptions)
  ) {
    return parsed.exceptions;
  }
  throw new Error(`${file} must hold {"exceptions": [...]}`);
}

/**
 * Runs the check and returns what to print and the exit code, so it can be
 * tested without spawning a process.
 */
function run(
  argv: ReadonlyArray<string>,
  // Returns null when stdin is a terminal, so there is no diff to read.
  readStdin: () => ?string,
): {output: string, exitCode: number} {
  const {values} = parseArgs({
    args: [...argv],
    options: {
      patch: {type: 'string'},
      exceptions: {type: 'string'},
      'as-of': {type: 'string'},
      json: {type: 'boolean'},
      help: {type: 'boolean'},
    },
  });
  if (values.help === true) {
    return {output: HELP, exitCode: 0};
  }
  const asOf =
    typeof values['as-of'] === 'string'
      ? values['as-of']
      : new Date().toISOString().slice(0, 10);
  if (!isCalendarDate(asOf)) {
    return {output: '--as-of must be YYYY-MM-DD', exitCode: 2};
  }
  const patchFile = typeof values.patch === 'string' ? values.patch : null;
  const text =
    patchFile != null ? fs.readFileSync(patchFile, 'utf8') : readStdin();
  if (text == null) {
    return {output: HELP, exitCode: 2};
  }
  const exceptionsFile =
    typeof values.exceptions === 'string'
      ? values.exceptions
      : DEFAULT_EXCEPTIONS;
  const result = checkPatch(text, {
    asOf,
    exceptions: readExceptions(exceptionsFile),
  });
  return {
    output:
      values.json === true
        ? JSON.stringify(result, null, 2)
        : formatResult(result),
    exitCode: EXIT_CODES[result.verdict],
  };
}

function main() {
  try {
    const {output, exitCode} = run(process.argv.slice(2), () =>
      require('node:tty').isatty(0) ? null : fs.readFileSync(0, 'utf8'),
    );
    console.log(output);
    process.exitCode = exitCode;
  } catch (error: unknown) {
    console.error(
      `host-platform-check: ${error instanceof Error ? error.message : String(error)}`,
    );
    process.exitCode = 2;
  }
}

module.exports = {main, run};
