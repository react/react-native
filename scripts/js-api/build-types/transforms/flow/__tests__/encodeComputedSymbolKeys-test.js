/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

const translateSourceFile = require('../../../translateSourceFile');
const encodeComputedSymbolKeys = require('../encodeComputedSymbolKeys');
const {parse, print} = require('flow-transform');

const prettierOptions = {parser: 'babel'};

async function translate(code: string): Promise<string> {
  const parsed = await parse(code);
  const result = await encodeComputedSymbolKeys(parsed);
  return print(result.ast, result.mutatedCode, prettierOptions);
}

describe('encodeComputedSymbolKeys', () => {
  test('encodes computed [Symbol.*] members on declare class, interface, and object types', async () => {
    const code = `
declare export default class Foo<out T> {
  [Symbol.iterator](): IteratorObject<T>;
  static get [Symbol.species](): typeof Foo;
  readonly [Symbol.toStringTag]: string;
}
export interface Bar<T> {
  [Symbol.asyncIterator](): AsyncIterator<T>;
  readonly [Symbol.toStringTag]?: string;
}
export type Baz = {
  [Symbol.dispose](): void,
};
`;
    const result = await translate(code);
    expect(result).toContain('$$SYMBOL_KEY__iterator$$(): IteratorObject<T>;');
    expect(result).toContain(
      'static get $$SYMBOL_KEY__species$$(): typeof Foo;',
    );
    expect(result).toContain('readonly $$SYMBOL_KEY__toStringTag$$: string;');
    expect(result).toContain(
      '$$SYMBOL_KEY__asyncIterator$$(): AsyncIterator<T>;',
    );
    expect(result).toContain('readonly $$SYMBOL_KEY__toStringTag$$?: string;');
    expect(result).toContain('$$SYMBOL_KEY__dispose$$(): void,');
  });

  test('round-trips through translateSourceFile to TypeScript [Symbol.*] keys', async () => {
    const code = `
declare export default class Collection<out T> implements Iterable<T> {
  [index: number]: T;
  readonly length: number;
  [Symbol.iterator](): IteratorObject<T>;
  static get [Symbol.species](): typeof Collection;
  readonly [Symbol.toStringTag]: string;
}
`;
    const {result} = await translateSourceFile(code, 'Collection.js.flow');
    expect(result).toContain('[Symbol.iterator](): IteratorObject<T>;');
    expect(result).toContain(
      'static get [Symbol.species](): typeof Collection;',
    );
    expect(result).toContain('readonly [Symbol.toStringTag]: string;');
    expect(result).not.toContain('$$SYMBOL_KEY__');
  });
});
