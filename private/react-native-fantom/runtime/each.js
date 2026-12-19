/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import {format} from 'pretty-format';

type Declaration = (title: string, implementation: () => unknown) => void;

type RowImplementation = (...args: ReadonlyArray<unknown>) => unknown;

export type EachDeclaration = (
  table: unknown,
  ...templateValues: ReadonlyArray<unknown>
) => (title: string, implementation: RowImplementation) => void;

type Row = {
  title: string,
  arguments: ReadonlyArray<unknown>,
};

const ESCAPED_PERCENT = '%%';
const PERCENT_ESCAPE = '@@__FANTOM_EACH_PERCENT_ESCAPE__@@';
const INDEX_PLACEHOLDER = '%#';
const NUMBER_PLACEHOLDER = '%$';
const PLACEHOLDER = /%[#Odfijops]/;
const VALUE_PLACEHOLDER = /%[Odfijops]/;
const TEMPLATE_HEADINGS = /^\n\s*[^\s]+\s*(\|\s*[^\s]+\s*)*\n/;

/**
 * Creates the `each` of a test or suite declaration, as `jest-each` documents
 * it: https://jestjs.io/docs/api#testeachtablename-fn-timeout
 */
export default function createEach(declare: Declaration): EachDeclaration {
  return (table, ...templateValues) =>
    function declareRows(title, implementation) {
      let rows;
      try {
        rows =
          templateValues.length === 0
            ? arrayTableRows(title, table)
            : templateTableRows(title, table, templateValues);
      } catch (error: unknown) {
        if (error instanceof Error) {
          Error.captureStackTrace(error, declareRows);
        }
        declare(title, () => {
          throw error;
        });
        return;
      }
      for (const row of rows) {
        declare(row.title, () => implementation(...row.arguments));
      }
    };
}

function arrayTableRows(title: string, table: unknown): Array<Row> {
  if (!Array.isArray(table)) {
    throw new TypeError(
      '`.each` must be called with an Array or Tagged Template Literal.\n\n' +
        `Instead was called with: ${prettyValue(table)}\n`,
    );
  }
  if (Object.hasOwn(table, 'raw')) {
    const [headingsLine] = table;
    if (typeof headingsLine === 'string' && headingsLine.trim() === '') {
      throw new Error(
        'Error: `.each` called with an empty Tagged Template Literal of table data.\n',
      );
    }
    throw new Error(
      'Error: `.each` called with a Tagged Template Literal with no data, ' +
        'remember to interpolate with ${expression} syntax.\n',
    );
  }
  if (table.length === 0) {
    throw new Error(
      'Error: `.each` called with an empty Array of table data.\n',
    );
  }

  const isTableOfArrays = table.every(row => Array.isArray(row));
  const objectRows = isTableOfArrays ? null : objectRowsOf(table);
  if (
    objectRows != null &&
    !PLACEHOLDER.test(title.replaceAll(ESCAPED_PERCENT, PERCENT_ESCAPE))
  ) {
    return objectRows.map((row, index) => ({
      title: interpolateVariables(title, row, index).replaceAll(
        ESCAPED_PERCENT,
        '%',
      ),
      arguments: [row],
    }));
  }

  return table.map((row, index) => {
    const values = isTableOfArrays && Array.isArray(row) ? row : [row];
    return {title: formatTitle(title, values, index), arguments: values};
  });
}

function objectRowsOf(table: ReadonlyArray<unknown>): ?Array<interface {}> {
  const rows: Array<interface {}> = [];
  for (const row of table) {
    if (row == null || typeof row !== 'object') {
      return null;
    }
    rows.push(row);
  }
  return rows;
}

function templateTableRows(
  title: string,
  table: unknown,
  values: ReadonlyArray<unknown>,
): Array<Row> {
  const headingsLine = Array.isArray(table) ? table[0] : undefined;
  const headingsMatch =
    typeof headingsLine === 'string'
      ? headingsLine.match(TEMPLATE_HEADINGS)
      : null;
  if (headingsMatch == null) {
    throw new Error(
      'Table headings do not conform to expected format:\n\n' +
        `heading1 | headingN\n\nReceived:\n\n${format(headingsLine)}`,
    );
  }
  const headings = headingsMatch[0].replaceAll(/\s/g, '').split('|');

  const incompleteRowLength = values.length % headings.length;
  if (incompleteRowLength > 0) {
    const missing = headings.length - incompleteRowLength;
    throw new Error(
      `Not enough arguments supplied for given headings:\n${headings.join(' | ')}\n\n` +
        `Received:\n${format(values)}\n\n` +
        `Missing ${missing} ${missing === 1 ? 'argument' : 'arguments'}`,
    );
  }

  const rows: Array<Row> = [];
  for (let start = 0; start < values.length; start += headings.length) {
    const row = Object.fromEntries(
      headings.map((heading, offset) => [heading, values[start + offset]]),
    );
    rows.push({
      title: interpolateVariables(title, row, rows.length),
      arguments: [row],
    });
  }
  return rows;
}

function formatTitle(
  title: string,
  values: ReadonlyArray<unknown>,
  index: number,
): string {
  let formatted = title
    .replaceAll(ESCAPED_PERCENT, PERCENT_ESCAPE)
    .replace(INDEX_PLACEHOLDER, String(index))
    .replace(NUMBER_PLACEHOLDER, String(index + 1));
  let searchFrom = 0;
  for (const value of values) {
    const placeholder = VALUE_PLACEHOLDER.exec(formatted.slice(searchFrom));
    if (placeholder == null) {
      break;
    }
    const start = searchFrom + placeholder.index;
    const text = formatPlaceholder(placeholder[0], value);
    formatted =
      formatted.slice(0, start) +
      text +
      formatted.slice(start + placeholder[0].length);
    searchFrom = start + text.length;
  }
  return formatted.replaceAll(PERCENT_ESCAPE, '%');
}

// jest-each formats with Node's `util.format` and `util.inspect`, which Hermes
// cannot load, so `%o`, `%O` and an object under `%s` whose `toString` is a
// built-in one print as `%p` does.
function formatPlaceholder(placeholder: string, value: unknown): string {
  switch (placeholder) {
    case '%s':
      return formatString(value);
    case '%d':
      return typeof value === 'bigint'
        ? `${String(value)}n`
        : typeof value === 'symbol'
          ? 'NaN'
          : formatNumber(Number(value));
    case '%i':
      return formatInteger(value);
    case '%f':
      return typeof value === 'symbol'
        ? 'NaN'
        : formatNumber(parseFloat(String(value)));
    case '%j':
      return stringifyJson(value);
    default:
      return prettyValue(value);
  }
}

// Node's `util.format` prints an object whose `toString` the code defines with
// that `toString`; a built-in one is native code.
function hasDefinedToString(value: interface {}): boolean {
  const toString = Reflect.get(value, 'toString');
  return (
    typeof toString === 'function' &&
    !Reflect.apply(Function.prototype.toString, toString, []).includes(
      '[native code]',
    )
  );
}

function formatString(value: unknown): string {
  if (
    typeof value === 'object' &&
    value != null &&
    !hasDefinedToString(value)
  ) {
    return prettyValue(value);
  }
  if (typeof value === 'bigint') {
    return `${String(value)}n`;
  }
  if (typeof value === 'number') {
    return formatNumber(value);
  }
  return String(value);
}

function formatInteger(value: unknown): string {
  if (typeof value === 'bigint') {
    return `${String(value)}n`;
  }
  if (typeof value === 'symbol') {
    return 'NaN';
  }
  // `util.format` parses `%i` with no radix, so `'0x1A'` gives 26.
  // eslint-disable-next-line radix
  return formatNumber(parseInt(String(value)));
}

function formatNumber(value: number): string {
  return Object.is(value, -0) ? '-0' : String(value);
}

function stringifyJson(value: unknown): string {
  if (isCyclic(value, [])) {
    return '[Circular]';
  }
  return String(
    JSON.stringify(value, (_key, entry: unknown) =>
      typeof entry === 'bigint' ? `${String(entry)}n` : entry,
    ),
  );
}

function isCyclic(value: unknown, ancestors: ReadonlyArray<unknown>): boolean {
  if (value == null || typeof value !== 'object') {
    return false;
  }
  if (ancestors.includes(value)) {
    return true;
  }
  const nested = [...ancestors, value];
  return Object.values(value).some(entry => isCyclic(entry, nested));
}

function interpolateVariables(
  title: string,
  row: interface {},
  index: number,
): string {
  const keys = Object.keys(row)
    .filter(key => key.length > 0)
    .sort((a, b) => b.length - a.length);
  if (keys.length === 0) {
    return title.replace('$#', String(index));
  }
  const variable = new RegExp(
    `\\$(${keys.map(escapeRegExp).join('|')})[.\\w]*`,
    'g',
  );
  return title
    .replaceAll(variable, match => {
      const value = getPath(row, match.slice(1).split('.'));
      return isPrimitive(value) ? String(value) : prettyValue(value);
    })
    .replace('$#', String(index));
}

function getPath(value: unknown, path: ReadonlyArray<string>): unknown {
  if (value === null) {
    return 'null';
  }
  if (value === undefined) {
    return 'undefined';
  }
  const [head, ...tail] = path;
  if (head == null || head === '') {
    return value;
  }
  // jest-each follows an own property of any value: a string's `length`, a
  // function's `name`.
  const property = Object.getOwnPropertyDescriptor(value, head);
  if (property == null) {
    return value;
  }
  return getPath(
    property.get != null
      ? Reflect.apply(property.get, value, [])
      : property.value,
    tail,
  );
}

function isPrimitive(value: unknown): boolean {
  return (
    value === null || (typeof value !== 'object' && typeof value !== 'function')
  );
}

function escapeRegExp(text: string): string {
  return text.replaceAll(/[$()*+.?[\\\]^{|}]/g, '\\$&');
}

function prettyValue(value: unknown): string {
  return format(value, {maxDepth: 1, min: true});
}
