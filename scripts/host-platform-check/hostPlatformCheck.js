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

import type {Lang, Rule, Scope} from './rules';

const {DEFAULT_RULES, SHARED_RENDERER} = require('./rules');

const Verdict = Object.freeze({
  CLEAN: 'CLEAN',
  NEW_HOST_DEPENDENCIES: 'NEW_HOST_DEPENDENCIES',
  NOT_APPLICABLE: 'NOT_APPLICABLE',
  UNKNOWN: 'UNKNOWN',
});

export type VerdictValue = Values<typeof Verdict>;

export type Exception = Readonly<{
  id: string,
  rule: string,
  // Path relative to the repository root; `*` matches any characters.
  path: string,
  // Regular expression matched against the normalized line.
  match: string,
  rationale: string,
  owner: string,
  // YYYY-MM-DD. On and after this date the exception no longer applies.
  reviewBy: string,
}>;

export type Finding = {
  rule: string,
  path: string,
  text: string,
  why: string,
  note?: string,
  exception?: string,
  expiredException?: string,
};

export type RemovedSignal = Readonly<{
  rule: string,
  path: string,
  text: string,
}>;

export type CheckResult = {
  verdict: VerdictValue,
  findings: Array<Finding>,
  info: Array<Finding>,
  excepted: Array<Finding>,
  removed: Array<RemovedSignal>,
  netChange: number,
  // New host dependencies were added although the total did not grow.
  totalDidNotGrow: boolean,
  problems: Array<string>,
  exceptionProblems: Array<{exception: string, problem: string}>,
  filesInScope: number,
};

export type CheckOptions = Readonly<{
  asOf: string,
  exceptions: ReadonlyArray<unknown>,
  rules?: ReadonlyArray<Rule>,
  // Folder names inside the renderer (`core`, `components`, `view`, ...), to
  // notice a diff taken from below the package root. Default: read from the
  // checkout this script is in.
  rendererFolders?: ReadonlySet<string>,
}>;

type Hunk = {
  // [old index, new index] of each unchanged line, to notice a line whose
  // meaning changed because a comment around it opened or closed.
  contextPairs: Array<[number, number]>,
  oldLines: Array<string>,
  oldTouched: Set<number>,
  newLines: Array<string>,
  newTouched: Set<number>,
};

type FileSection = {
  oldPath: string,
  newPath: string,
  status: 'modify' | 'add' | 'delete' | 'rename' | 'copy',
  binary: boolean,
  modeOnly: boolean,
  // Saw `---`/`+++` lines, so hunks must follow.
  hasFileLines: boolean,
  // Saw an `index <old>..<new>` line naming different contents.
  contentChanged: boolean,
  hunks: Array<Hunk>,
};

type Signal = Readonly<{
  rule: string,
  path: string,
  // Shown to people.
  text: string,
  // Compared: `text` without any whitespace, so respacing adds nothing.
  key: string,
  // `file` for a whole-file signal; otherwise the file section, hunk, side
  // and line, so line signals never cancel each other (alignLines already
  // paired up the lines that are the same).
  site: string,
}>;

const HUNK_HEADER = /^@@ -(\d+)(?:,(\d+))? \+(\d+)(?:,(\d+))? @@/;
const PACKAGE_ROOT = 'packages/react-native/';
const MAX_CMAKE_COMMAND_LINES = 20;
// Above this many line pairs in one hunk, lines are not aligned and every
// changed host line is reported (more findings, never fewer).
const MAX_ALIGNED_PAIRS = 4_000_000;

/**
 * Diffs may carry a prefix before the package (a monorepo checkout) or start
 * at it (`git diff --relative` from `packages/react-native`). Normalize both
 * to start at `packages/react-native/`. A `ReactCommon/` deeper in some other
 * tree is that tree's own copy, so it is left alone.
 */
function normalizePath(path: string): string {
  const index = path.indexOf(PACKAGE_ROOT);
  if (index >= 0) {
    return path.slice(index);
  }
  if (path.startsWith('ReactCommon/')) {
    return PACKAGE_ROOT + path;
  }
  return path;
}

/**
 * Git quotes paths with unusual characters as C strings ("a/Caf\303\251.h").
 */
function unquotePath(path: string): string {
  if (!path.startsWith('"') || !path.endsWith('"')) {
    return path;
  }
  const bytes: Array<number> = [];
  const body = path.slice(1, -1);
  const escapes: {[escape: string]: number} = {
    n: 10,
    t: 9,
    r: 13,
    '"': 34,
    '\\': 92,
  };
  for (let i = 0; i < body.length; i++) {
    const ch = body[i];
    if (ch !== '\\' || i + 1 >= body.length) {
      bytes.push(...Buffer.from(ch, 'utf8'));
      continue;
    }
    const octal = /^[0-7]{3}/.exec(body.slice(i + 1));
    if (octal != null) {
      bytes.push(parseInt(octal[0], 8));
      i += 3;
    } else {
      bytes.push(escapes[body[i + 1]] ?? body.charCodeAt(i + 1));
      i += 1;
    }
  }
  return Buffer.from(bytes).toString('utf8');
}

const QUOTED = '"(?:[^"\\\\]|\\\\.)*"';
const GIT_HEADER_QUOTED = new RegExp(
  `^diff --git (${QUOTED}|[^"\\s]\\S*) (${QUOTED}|[^"\\s]\\S*)$`,
);

function parseGitHeader(line: string): ?{oldPath: string, newPath: string} {
  // Default `a/`/`b/` prefixes allow spaces in paths; `diff.mnemonicPrefix`
  // (c/, i/, o/, w/) and `diff.noprefix` headers are read when paths have none.
  const match = line.includes('"')
    ? GIT_HEADER_QUOTED.exec(line)
    : (/^diff --git (a\/.*) (b\/.*)$/.exec(line) ??
      /^diff --git (\S+) (\S+)$/.exec(line));
  if (match == null) {
    return null;
  }
  const strip = (raw: string) => unquotePath(raw).replace(/^[abciow]\//, '');
  return {oldPath: strip(match[1]), newPath: strip(match[2])};
}

function langOf(path: string): ?Lang {
  if (/\.(h|hh|hpp|hxx|inl|ipp|c|cc|cpp|cxx|m|mm)$/.test(path)) {
    return 'c';
  }
  if (/(^|\/)CMakeLists\.txt$|\.(cmake|podspec)$/.test(path)) {
    return 'build';
  }
  return null;
}

type Normalized = {text: string, code: string};

/**
 * Remove a CMake or Ruby `#` comment. A `#` inside quotes is not a comment
 * (Ruby `"#{x}"` interpolation, CMake `"#"` strings).
 */
function stripBuildComment(line: string): string {
  let quote: ?string = null;
  for (let i = 0; i < line.length; i++) {
    const ch = line[i];
    if (quote != null) {
      if (ch === '\\') {
        i++;
      } else if (ch === quote) {
        quote = null;
      }
    } else if (ch === '"' || ch === "'") {
      quote = ch;
    } else if (ch === '#') {
      return line.slice(0, i);
    }
  }
  return line;
}

/**
 * Remove comments (tracking `/* ... *\/` across lines in `state`) and collapse
 * whitespace, so that reformatting a line does not make it look new. `text`
 * keeps string contents (include paths); `code` empties them, so a host name
 * inside a string is not mistaken for a check.
 */
function normalizeLine(
  line: string,
  lang: Lang,
  state: {inComment: boolean},
): Normalized {
  if (lang === 'build') {
    const text = stripBuildComment(line).trim().split(/\s+/).join(' ');
    return {text, code: text};
  }
  const isDirective = !state.inComment && line.trimStart().startsWith('#');
  let text = '';
  let code = '';
  let quote: ?string = null;
  for (let i = 0; i < line.length; i++) {
    const ch = line[i];
    if (state.inComment) {
      if (line.startsWith('*/', i)) {
        state.inComment = false;
        text += ' ';
        code += ' ';
        i++;
      }
    } else if (quote != null) {
      text += ch;
      if (ch === '\\' && i + 1 < line.length) {
        text += line[i + 1];
        i++;
      } else if (ch === quote) {
        quote = null;
        code += ch;
      }
    } else if (ch === '"' || (ch === "'" && !isDirective)) {
      quote = ch;
      text += ch;
      code += ch;
    } else if (line.startsWith('//', i)) {
      break;
    } else if (line.startsWith('/*', i)) {
      state.inComment = true;
      i++;
    } else {
      text += ch;
      code += ch;
    }
  }
  const collapse = (s: string) =>
    s
      .trim()
      .replace(/^#\s+/, '#')
      .replace(/\(\s+/g, '(')
      .replace(/\s+\)/g, ')')
      .replace(/\bdefined\s+\(/g, 'defined(')
      .split(/\s+/)
      .join(' ');
  return {text: collapse(text), code: collapse(code)};
}

/**
 * Splice C line continuations the way the preprocessor does (no space is
 * inserted), so a host token split across lines is still found.
 */
function logicalLines(
  lines: ReadonlyArray<string>,
  lang: Lang,
): Array<{indexes: Array<number>, text: string}> {
  const out: Array<{indexes: Array<number>, text: string}> = [];
  for (let i = 0; i < lines.length; i++) {
    const indexes = [i];
    let text = lang === 'build' ? stripBuildComment(lines[i]) : lines[i];
    while (lang === 'c' && /\\\s*$/.test(text) && i + 1 < lines.length) {
      i++;
      indexes.push(i);
      text = text.replace(/\\\s*$/, '') + lines[i];
    }
    // A CMake command can span lines until its parentheses close. Comments
    // come off first, so a parenthesis in one can't join or end a command.
    while (
      lang === 'build' &&
      (text.match(/\(/g) ?? []).length > (text.match(/\)/g) ?? []).length &&
      i + 1 < lines.length &&
      indexes.length < MAX_CMAKE_COMMAND_LINES
    ) {
      i++;
      indexes.push(i);
      text = `${text} ${stripBuildComment(lines[i])}`;
    }
    out.push({indexes, text});
  }
  return out;
}

function inScope(path: string, scope: Scope): boolean {
  return scope.include.test(path) && !scope.exclude.some(re => re.test(path));
}

type Side = {
  logical: Array<{indexes: Array<number>, normalized: Normalized}>,
  byIndex: Map<number, string>,
};

function normalizeSide(lang: Lang, lines: ReadonlyArray<string>): Side {
  const state = {inComment: false};
  const logical = logicalLines(lines, lang).map(({indexes, text}) => ({
    indexes,
    normalized: normalizeLine(text, lang, state),
  }));
  const byIndex = new Map<number, string>();
  for (const {indexes, normalized} of logical) {
    for (const index of indexes) {
      byIndex.set(index, normalized.text);
    }
  }
  return {logical, byIndex};
}

function lineSignals(
  path: string,
  lang: Lang,
  side: Side,
  touched: ReadonlySet<number>,
  aligned: ReadonlySet<number>,
  site: string,
  rules: ReadonlyArray<Rule>,
): Array<Signal> {
  const out: Array<Signal> = [];
  for (const [index, {indexes, normalized}] of side.logical.entries()) {
    if (
      aligned.has(index) ||
      !indexes.some(line => touched.has(line)) ||
      normalized.text === ''
    ) {
      continue;
    }
    for (const rule of rules) {
      if (rule.kind !== 'line' || !rule.langs.includes(lang)) {
        continue;
      }
      const subject =
        rule.ignoreStrings === true ? normalized.code : normalized.text;
      if (rule.linePrefix != null && !rule.linePrefix.test(subject)) {
        continue;
      }
      if (rule.pattern.test(subject)) {
        out.push({
          rule: rule.id,
          path,
          text: normalized.text,
          key: normalized.text.replace(/\s+/g, ''),
          site: `${site}:${index}`,
        });
      }
    }
  }
  return out;
}

function fileSignals(path: string, rules: ReadonlyArray<Rule>): Array<Signal> {
  return rules
    .filter(rule => rule.kind === 'file' && rule.pattern.test(path))
    .map(rule => ({
      rule: rule.id,
      path,
      text: '<new file>',
      key: '<new file>',
      site: 'file',
    }));
}

function newSection(oldPath: string, newPath: string): FileSection {
  return {
    oldPath,
    newPath,
    status: 'modify',
    binary: false,
    modeOnly: false,
    hasFileLines: false,
    contentChanged: false,
    hunks: [],
  };
}

/**
 * The path from a `--- a/x` or `+++ b/x` line, without its prefix or the
 * timestamp some tools append after a tab.
 */
function fileLinePath(line: string): string {
  const raw = unquotePath(line.slice(4).split('\t')[0].trim());
  return raw === '/dev/null' ? raw : raw.replace(/^[ab]\//, '');
}

function parsePatch(text: string): {
  files: Array<FileSection>,
  problems: Array<string>,
} {
  const files: Array<FileSection> = [];
  const problems: Array<string> = [];
  const lines = text.replace(/\r\n/g, '\n').split('\n');
  if (lines[lines.length - 1] === '') {
    lines.pop();
  }
  let current: ?FileSection = null;
  let i = 0;
  while (i < lines.length) {
    const line = lines[i];
    if (line.startsWith('diff --git ')) {
      const header = parseGitHeader(line);
      if (header == null) {
        problems.push(`Unparseable file header: ${line.slice(0, 120)}`);
        current = null;
      } else {
        current = newSection(header.oldPath, header.newPath);
        files.push(current);
      }
      i++;
      continue;
    }
    if (
      line.startsWith('--- ') &&
      i + 1 < lines.length &&
      lines[i + 1].startsWith('+++ ') &&
      (current == null || current.hasFileLines || current.hunks.length > 0)
    ) {
      // A plain unified diff (no `diff --git` line) starts a file here.
      const oldPath = fileLinePath(line);
      const newPath = fileLinePath(lines[i + 1]);
      current = newSection(
        oldPath === '/dev/null' ? newPath : oldPath,
        newPath === '/dev/null' ? oldPath : newPath,
      );
      files.push(current);
    }
    if (line === '-- ') {
      // `git format-patch` ends each patch with a signature.
      current = null;
    }
    if (current == null) {
      // Text before the first file section (commit message, signature).
      i++;
      continue;
    }
    const isFileLine =
      current.hunks.length === 0 &&
      ((line.startsWith('--- ') && !current.hasFileLines) ||
        (line.startsWith('+++ ') && lines[i - 1]?.startsWith('--- ')));
    if (!isFileLine && /^[-+ ]/.test(line)) {
      problems.push(
        `Changed lines outside any hunk in ${normalizePath(current.newPath)}`,
      );
    } else if (line.startsWith('--- ') && isFileLine) {
      current.hasFileLines = true;
      if (fileLinePath(line) === '/dev/null') {
        current.status = 'add';
      }
    } else if (line.startsWith('+++ ') && isFileLine) {
      current.hasFileLines = true;
      if (fileLinePath(line) === '/dev/null') {
        current.status = 'delete';
      }
    } else if (line.startsWith('rename from ')) {
      current.oldPath = unquotePath(line.slice('rename from '.length));
      current.status = 'rename';
    } else if (line.startsWith('rename to ')) {
      current.newPath = unquotePath(line.slice('rename to '.length));
    } else if (line.startsWith('copy from ')) {
      current.oldPath = unquotePath(line.slice('copy from '.length));
      current.status = 'copy';
    } else if (line.startsWith('copy to ')) {
      current.newPath = unquotePath(line.slice('copy to '.length));
    } else if (line.startsWith('new file mode')) {
      current.status = 'add';
    } else if (line.startsWith('deleted file mode')) {
      current.status = 'delete';
    } else if (line.startsWith('old mode') || line.startsWith('new mode')) {
      current.modeOnly = true;
    } else if (line.startsWith('Binary files') || line === 'GIT binary patch') {
      current.binary = true;
    } else if (line.startsWith('@@')) {
      const match = HUNK_HEADER.exec(line);
      if (match == null) {
        problems.push(`Unparseable hunk header: ${line.slice(0, 80)}`);
        i++;
        continue;
      }
      const oldCount = match[2] == null ? 1 : Number(match[2]);
      const newCount = match[4] == null ? 1 : Number(match[4]);
      const hunk: Hunk = {
        contextPairs: [],
        oldLines: [],
        oldTouched: new Set(),
        newLines: [],
        newTouched: new Set(),
      };
      i++;
      while (
        i < lines.length &&
        (hunk.oldLines.length < oldCount || hunk.newLines.length < newCount)
      ) {
        const body = lines[i];
        if (body.startsWith('\\')) {
          i++;
          continue;
        }
        const tag = body === '' ? ' ' : body[0];
        const rest = body.slice(1);
        if (tag === ' ') {
          hunk.contextPairs.push([hunk.oldLines.length, hunk.newLines.length]);
          hunk.oldLines.push(rest);
          hunk.newLines.push(rest);
        } else if (tag === '-') {
          hunk.oldTouched.add(hunk.oldLines.length);
          hunk.oldLines.push(rest);
        } else if (tag === '+') {
          hunk.newTouched.add(hunk.newLines.length);
          hunk.newLines.push(rest);
        } else {
          break;
        }
        i++;
      }
      if (
        hunk.oldLines.length !== oldCount ||
        hunk.newLines.length !== newCount
      ) {
        problems.push(`Truncated hunk in ${normalizePath(current.newPath)}`);
      }
      current.hunks.push(hunk);
      continue;
    } else if (/^index [0-9a-f]+\.\.[0-9a-f]+/.test(line)) {
      const [oldBlob, newBlob] = line.slice(6).split(/[ .]+/);
      // e69de29 is the empty blob: an empty new or deleted file has no hunks.
      const emptyDelete = oldBlob.startsWith('e69de29') && /^0+$/.test(newBlob);
      current.contentChanged =
        oldBlob !== newBlob && !newBlob.startsWith('e69de29') && !emptyDelete;
    }
    i++;
  }
  for (const file of files) {
    file.oldPath = normalizePath(file.oldPath);
    file.newPath = normalizePath(file.newPath);
  }
  if (files.length === 0) {
    problems.push('No file sections in the input: is it a unified diff?');
  }
  return {files, problems};
}

function globToRegExp(glob: string): RegExp {
  const escaped = glob
    .split('*')
    .map(part => part.replace(/[.+?^${}()|[\]\\]/g, '\\$&'))
    .join('.*');
  return new RegExp(`^${escaped}$`);
}

type ValidException = Readonly<{
  id: string,
  rule: string,
  pathRe: RegExp,
  matchRe: RegExp,
  expired: boolean,
}>;

const EXCEPTION_FIELDS = [
  'id',
  'rule',
  'path',
  'match',
  'rationale',
  'owner',
  'reviewBy',
];

function isCalendarDate(value: string): boolean {
  if (!/^\d{4}-\d{2}-\d{2}$/.test(value)) {
    return false;
  }
  const date = new Date(`${value}T00:00:00Z`);
  return !Number.isNaN(date.getTime()) && date.toISOString().startsWith(value);
}

function stringField(entry: unknown, key: string): ?string {
  if (entry == null || typeof entry !== 'object' || Array.isArray(entry)) {
    return null;
  }
  const value = entry[key];
  return typeof value === 'string' && value.trim() !== '' ? value : null;
}

function validateExceptions(
  raw: ReadonlyArray<unknown>,
  asOf: string,
  ruleIds: ReadonlySet<string>,
): {
  valid: Array<ValidException>,
  problems: Array<{exception: string, problem: string}>,
} {
  const valid: Array<ValidException> = [];
  const problems: Array<{exception: string, problem: string}> = [];
  for (const entry of raw) {
    const id = stringField(entry, 'id') ?? '?';
    const missing = EXCEPTION_FIELDS.filter(
      key => stringField(entry, key) == null,
    );
    const rule = stringField(entry, 'rule');
    const path = stringField(entry, 'path');
    const match = stringField(entry, 'match');
    const reviewBy = stringField(entry, 'reviewBy');
    if (
      missing.length > 0 ||
      rule == null ||
      path == null ||
      match == null ||
      reviewBy == null
    ) {
      problems.push({exception: id, problem: `missing ${missing.join(', ')}`});
      continue;
    }
    if (!ruleIds.has(rule)) {
      problems.push({exception: id, problem: `unknown rule "${rule}"`});
      continue;
    }
    if (!isCalendarDate(reviewBy)) {
      problems.push({exception: id, problem: 'reviewBy is not YYYY-MM-DD'});
      continue;
    }
    let matchRe;
    try {
      matchRe = new RegExp(match);
    } catch (error: unknown) {
      problems.push({exception: id, problem: 'match is not a valid regex'});
      continue;
    }
    valid.push({
      id,
      rule,
      pathRe: globToRegExp(path),
      matchRe,
      expired: reviewBy <= asOf,
    });
  }
  return {valid, problems};
}

function signalKeyWithoutSite(signal: Signal): string {
  return [signal.rule, signal.path, signal.key].join('\u0000');
}

function signalKey(signal: Signal): string {
  return [signal.rule, signal.path, signal.key, signal.site].join('\u0000');
}

/**
 * Signals in `a` that are not matched one-for-one in `b`. Only whole-file
 * signals can match (a native file renamed within shared code); line signals
 * carry their own line in `site`.
 */
function subtract(
  a: ReadonlyArray<Signal>,
  b: ReadonlyArray<Signal>,
): Array<Signal> {
  const remaining = new Map<string, number>();
  for (const signal of b) {
    const key = signalKey(signal);
    remaining.set(key, (remaining.get(key) ?? 0) + 1);
  }
  const out: Array<Signal> = [];
  for (const signal of a) {
    const key = signalKey(signal);
    const count = remaining.get(key) ?? 0;
    if (count > 0) {
      remaining.set(key, count - 1);
    } else {
      out.push(signal);
    }
  }
  return out;
}

/**
 * Segment of each physical line on one side of a hunk. Unchanged line k is
 * segment 2k + 1; the changed lines just before it are segment 2k. Both sides
 * number their segments the same way, because unchanged lines are shared.
 */
function segments(
  count: number,
  unchanged: ReadonlyArray<number>,
): Array<number> {
  const out: Array<number> = [];
  let k = 0;
  for (let i = 0; i < count; i++) {
    if (k < unchanged.length && unchanged[k] === i) {
      out.push(2 * k + 1);
      k++;
    } else {
      out.push(2 * k);
    }
  }
  return out;
}

/**
 * Align the old and new lines of a hunk the way a diff does: the longest run
 * of lines, in order, that read the same once comments and whitespace are
 * gone. Unchanged lines stay fixed, so lines align only within the same run
 * of changed lines. An aligned pair is the same line, reformatted or moved
 * past added or removed lines in that run; it adds nothing. A check removed
 * above unchanged code and added below it can never align, and neither can an
 * added copy of an unchanged line.
 */
function alignLines(
  oldSide: Side,
  newSide: Side,
  contextPairs: ReadonlyArray<[number, number]>,
): {oldAligned: Set<number>, newAligned: Set<number>} {
  const key = (entry: {normalized: Normalized, ...}) =>
    entry.normalized.text.replace(/\s+/g, '');
  const oldKeys = oldSide.logical.map(key);
  const newKeys = newSide.logical.map(key);
  const oldAligned = new Set<number>();
  const newAligned = new Set<number>();
  const n = oldKeys.length;
  const m = newKeys.length;
  if (n * m > MAX_ALIGNED_PAIRS) {
    return {oldAligned, newAligned};
  }
  // A side's physical line count is one past its last logical line's index.
  const lineCount = (side: Side): number => {
    const last = side.logical[side.logical.length - 1];
    return last == null ? 0 : last.indexes[last.indexes.length - 1] + 1;
  };
  const oldSegments = segments(
    lineCount(oldSide),
    contextPairs.map(([oldIndex]) => oldIndex),
  );
  const newSegments = segments(
    lineCount(newSide),
    contextPairs.map(([, newIndex]) => newIndex),
  );
  const weight = (i: number, j: number): number =>
    oldKeys[i] === newKeys[j] &&
    oldSegments[oldSide.logical[i].indexes[0]] ===
      newSegments[newSide.logical[j].indexes[0]]
      ? 1
      : 0;
  const width = m + 1;
  // best[i * width + j]: heaviest alignment of oldKeys[i:] and newKeys[j:].
  const best = new Uint32Array((n + 1) * width);
  for (let i = n - 1; i >= 0; i--) {
    for (let j = m - 1; j >= 0; j--) {
      const w = weight(i, j);
      best[i * width + j] = Math.max(
        w > 0 ? best[(i + 1) * width + j + 1] + w : 0,
        best[(i + 1) * width + j],
        best[i * width + j + 1],
      );
    }
  }
  let i = 0;
  let j = 0;
  while (i < n && j < m) {
    const w = weight(i, j);
    if (w > 0 && best[i * width + j] === best[(i + 1) * width + j + 1] + w) {
      oldAligned.add(i++);
      newAligned.add(j++);
    } else if (best[(i + 1) * width + j] >= best[i * width + j + 1]) {
      i++;
    } else {
      j++;
    }
  }
  return {oldAligned, newAligned};
}

let cachedRendererFolders: ?ReadonlySet<string> = null;

/**
 * The folder names inside packages/react-native/ReactCommon/react/renderer
 * and its components folder, read from the checkout this script is in.
 */
function readRendererFolders(): ReadonlySet<string> {
  if (cachedRendererFolders != null) {
    return cachedRendererFolders;
  }
  const fs = require('node:fs');
  const path = require('node:path');
  const renderer = path.join(
    __dirname,
    '../../packages/react-native/ReactCommon/react/renderer',
  );
  const folders = new Set<string>(['react', 'renderer']);
  for (const dir of [renderer, path.join(renderer, 'components')]) {
    try {
      for (const entry of fs.readdirSync(dir, {withFileTypes: true})) {
        if (entry.isDirectory()) {
          folders.add(String(entry.name));
        }
      }
    } catch (error: unknown) {
      // Not in a React Native checkout: rely on the built-in names above.
    }
  }
  cachedRendererFolders = folders;
  return folders;
}

/**
 * A C or build file whose path is a bare file name or starts with a renderer
 * folder came from a diff taken below the package root, so its scope cannot
 * be known.
 */
function isBelowPackageRoot(
  filePath: string,
  rendererFolders: ReadonlySet<string>,
): boolean {
  if (langOf(filePath) == null || filePath.startsWith(PACKAGE_ROOT)) {
    return false;
  }
  const slash = filePath.indexOf('/');
  return slash < 0 || rendererFolders.has(filePath.slice(0, slash));
}

/**
 * Check a unified diff for new direct host dependencies in shared renderer
 * code. Advisory: it reports, it never blocks.
 */
function checkPatch(text: string, options: CheckOptions): CheckResult {
  const rules = options.rules ?? DEFAULT_RULES;
  const scope = SHARED_RENDERER;
  const rendererFolders = options.rendererFolders ?? readRendererFolders();
  const ruleById = new Map(rules.map(rule => [rule.id, rule]));
  const {files, problems} = parsePatch(text);
  const exceptions = validateExceptions(
    options.exceptions,
    options.asOf,
    new Set(rules.map(rule => rule.id)),
  );

  const before: Array<Signal> = [];
  const after: Array<Signal> = [];
  let filesInScope = 0;
  files.forEach((file, fileIndex) => {
    const newInScope = inScope(file.newPath, scope);
    const oldInScope = inScope(file.oldPath, scope);
    if (newInScope || oldInScope) {
      filesInScope++;
      if (file.binary) {
        problems.push(`Binary change not scanned: ${file.newPath}`);
      } else if (
        file.hunks.length === 0 &&
        (file.hasFileLines ||
          file.contentChanged ||
          (file.status === 'modify' && !file.modeOnly))
      ) {
        problems.push(`File section without hunks: ${file.newPath}`);
      }
    }
    for (const path of new Set([file.oldPath, file.newPath])) {
      if (isBelowPackageRoot(path, rendererFolders)) {
        problems.push(
          `Path looks relative to a folder inside the package, so its scope is unknown (diff from the repository root or packages/react-native): ${path}`,
        );
      }
    }
    if (file.oldPath !== file.newPath && newInScope) {
      if (!oldInScope || file.status === 'copy') {
        // Moving or copying a file into shared code brings all of its
        // content with it, and the diff shows only the lines that changed.
        problems.push(
          `File ${file.status === 'copy' ? 'copied' : 'renamed'} into shared code; its unchanged lines are not in the diff: ${file.oldPath} -> ${file.newPath}`,
        );
      } else {
        before.push(
          ...fileSignals(file.oldPath, rules).map(signal => ({
            ...signal,
            path: file.newPath,
          })),
        );
      }
      after.push(...fileSignals(file.newPath, rules));
    }
    if (file.status === 'add' && newInScope) {
      after.push(...fileSignals(file.newPath, rules));
    }
    if (file.status === 'delete' && oldInScope) {
      before.push(...fileSignals(file.oldPath, rules));
    }
    const lang = langOf(file.newPath) ?? langOf(file.oldPath);
    if (lang == null || !(oldInScope || newInScope)) {
      return;
    }
    file.hunks.forEach((hunk, index) => {
      // Both sides are keyed by the new path and hunk, so a rename inside
      // shared code moves signals without adding them.
      const site = `${fileIndex}:${index}`;
      const oldSide = normalizeSide(lang, hunk.oldLines);
      const newSide = normalizeSide(lang, hunk.newLines);
      const oldTouched = new Set(hunk.oldTouched);
      const newTouched = new Set(hunk.newTouched);
      for (const [oldIndex, newIndex] of hunk.contextPairs) {
        if (oldSide.byIndex.get(oldIndex) !== newSide.byIndex.get(newIndex)) {
          oldTouched.add(oldIndex);
          newTouched.add(newIndex);
        }
      }
      const {oldAligned, newAligned} = alignLines(
        oldSide,
        newSide,
        hunk.contextPairs,
      );
      if (oldInScope) {
        before.push(
          ...lineSignals(
            newInScope ? file.newPath : file.oldPath,
            lang,
            oldSide,
            oldTouched,
            oldAligned,
            `${site}:old`,
            rules,
          ),
        );
      }
      if (newInScope) {
        after.push(
          ...lineSignals(
            file.newPath,
            lang,
            newSide,
            newTouched,
            newAligned,
            `${site}:new`,
            rules,
          ),
        );
      }
    });
  });

  const added = subtract(after, before);
  const removedSignals = subtract(before, after);
  const removedHere = new Set(removedSignals.map(signalKeyWithoutSite));

  const findings: Array<Finding> = [];
  const info: Array<Finding> = [];
  const excepted: Array<Finding> = [];
  for (const signal of added) {
    const rule = ruleById.get(signal.rule);
    const finding: Finding = {
      rule: signal.rule,
      path: signal.path,
      text: signal.text,
      why: rule?.why ?? '',
    };
    if (rule?.severity === 'info') {
      info.push(finding);
      continue;
    }
    if (removedHere.has(signalKeyWithoutSite(signal))) {
      finding.note =
        'The same check was removed elsewhere in this file; confirm it guards the same code.';
    }
    const matches = (e: ValidException) =>
      e.rule === signal.rule &&
      e.pathRe.test(signal.path) &&
      e.matchRe.test(signal.text);
    // A current exception covers the site even when an expired one for it
    // comes first; the expired one only names the finding.
    const exception =
      exceptions.valid.find(e => !e.expired && matches(e)) ??
      exceptions.valid.find(e => matches(e));
    if (exception != null && !exception.expired) {
      excepted.push({...finding, exception: exception.id});
      continue;
    }
    if (exception != null) {
      finding.expiredException = exception.id;
    }
    findings.push(finding);
  }

  const isFinding = (s: Signal) => ruleById.get(s.rule)?.severity !== 'info';
  const netChange =
    after.filter(isFinding).length - before.filter(isFinding).length;

  let verdict: VerdictValue = Verdict.CLEAN;
  if (problems.length > 0) {
    verdict = Verdict.UNKNOWN;
  } else if (filesInScope === 0) {
    verdict = Verdict.NOT_APPLICABLE;
  } else if (findings.length > 0) {
    verdict = Verdict.NEW_HOST_DEPENDENCIES;
  }

  return {
    verdict,
    findings,
    info,
    excepted,
    removed: removedSignals.filter(isFinding).map(signal => ({
      rule: signal.rule,
      path: signal.path,
      text: signal.text,
    })),
    netChange,
    totalDidNotGrow: findings.length > 0 && netChange <= 0,
    problems,
    exceptionProblems: exceptions.problems,
    filesInScope,
  };
}

module.exports = {Verdict, checkPatch, isCalendarDate};
